#!/usr/bin/env python3
"""List pointer bindings that could carry a top-level ``const`` (``T *const p``).

clang-tidy's ``misc-const-correctness`` reports nothing on C, so this check walks
the AST of every first-party translation unit with libclang (``python3-clang``) and
counts the writes to each pointer binding itself: ``=``, a compound assignment,
``++``/``--``, and taking its address (``&p``, which lets a callee repoint it).
Writes through the pointer (``*p = x``, ``p[i] = x``, ``p->f = x``) do not count.

It prints one line per candidate, grouped by category:

- ``table``: a file-scope array of pointers whose elements are not ``const``
  (``const char *names[]``); a second ``const`` moves it to read-only memory.
- ``local``: a local initialized at its declaration and never written again.
- ``assigned-once``: a local declared without an initializer and assigned exactly
  once; ``const`` needs the declaration moved to the assignment.
- ``parameter``: a parameter never reassigned. Counted only: the C coding standard
  keeps top-level ``const`` off parameters.

A table is reported when its own translation unit never assigns an element
(``names[i] = ...``); writes from other translation units are not seen, so check
each ``table`` line by grep before changing it, and change its ``extern``
declaration with it. The check is advisory: it always exits 0.

Usage::

    python3 tools/check_toplevel_const.py BUILD_DIR [--prefix DIR ...]

``BUILD_DIR`` holds a ``compile_commands.json`` (configure with
``-DCMAKE_EXPORT_COMPILE_COMMANDS=ON``; a clang build parses most cleanly).
``--prefix`` limits the report to files under those directories, relative to the
source root (default: ``src`` and ``nebu``).
"""

import argparse
import collections
import dataclasses
import pathlib
import subprocess
import sys
from collections.abc import Iterator, Sequence

import clang.cindex as ci

# The expression kinds libclang puts between an operator and the variable it acts
# on (implicit casts, parentheses) and that do not change which object is meant.
TRANSPARENT_KINDS: frozenset[ci.CursorKind] = frozenset(
    {
        ci.CursorKind.UNEXPOSED_EXPR,
        ci.CursorKind.PAREN_EXPR,
    },
)

# Operators that store a new value into their left operand.
ASSIGNING_OPERATORS: frozenset[str] = frozenset(
    {"=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>="},
)


@dataclasses.dataclass(frozen=True)
class Binding:
    """One pointer binding the walk found.

    Attributes:
        category: ``local``, ``assigned-once``, ``parameter`` or ``table``.
        location: ``path:line:column`` of the declaration.
        function: the enclosing function, or ``<file scope>``.
        text: the declaration's source text, on one line.
    """

    category: str
    location: str
    function: str
    text: str


def strip_transparent(cursor: ci.Cursor) -> ci.Cursor:
    """Step through implicit casts and parentheses to the expression they wrap.

    Args:
        cursor: an expression cursor.

    Returns:
        ci.Cursor: the first child that is not an implicit cast or parentheses.
    """
    current: ci.Cursor = cursor
    while current.kind in TRANSPARENT_KINDS:
        children: list[ci.Cursor] = list(current.get_children())
        if len(children) != 1:
            return current
        current = children[0]
    return current


def subscripted_variable(cursor: ci.Cursor) -> ci.Cursor | None:
    """The array an operand indexes, when it is ``name[i]`` for a plain name.

    Args:
        cursor: an operand cursor.

    Returns:
        ci.Cursor | None: the array's declaration, or None for any other operand.
    """
    inner: ci.Cursor = strip_transparent(cursor)
    if inner.kind != ci.CursorKind.ARRAY_SUBSCRIPT_EXPR:
        return None
    return referenced_variable(next(inner.get_children()))


def referenced_variable(cursor: ci.Cursor) -> ci.Cursor | None:
    """The variable an operand names directly, if it is a plain variable reference.

    Args:
        cursor: an operand cursor.

    Returns:
        ci.Cursor | None: the declaration referenced, or None when the operand is
        anything other than a bare name (``p->next``, ``*p``, ``a[i]``).
    """
    inner: ci.Cursor = strip_transparent(cursor)
    if inner.kind == ci.CursorKind.DECL_REF_EXPR and inner.referenced is not None:
        return inner.referenced
    return None


def operator_spelling(cursor: ci.Cursor) -> str:
    """The operator token of a unary or binary operator cursor.

    A binary operator's token is the first one after its left operand; a unary
    operator's is its first token (prefix) or its last (postfix ``++``/``--``).

    Args:
        cursor: a ``BINARY_OPERATOR``, ``COMPOUND_ASSIGNMENT_OPERATOR`` or
            ``UNARY_OPERATOR`` cursor.

    Returns:
        str: the operator's spelling, or "" when the tokens are unavailable.
    """
    tokens: list[str] = [token.spelling for token in cursor.get_tokens()]
    if not tokens:
        return ""
    match cursor.kind:
        case ci.CursorKind.UNARY_OPERATOR:
            if tokens[-1] in ("++", "--"):
                return tokens[-1]
            return tokens[0]
        case ci.CursorKind.BINARY_OPERATOR | ci.CursorKind.COMPOUND_ASSIGNMENT_OPERATOR:
            left: ci.Cursor = next(cursor.get_children())
            left_length: int = len(list(left.get_tokens()))
            return tokens[left_length] if left_length < len(tokens) else ""
        case _:
            return ""


def count_writes(
    root: ci.Cursor,
    counts: collections.Counter[str],
    element_counts: collections.Counter[str],
) -> None:
    """Count the writes to each variable, and to each array's elements, under ``root``.

    Args:
        root: the subtree to walk (a function body or a translation unit).
        counts: write counts keyed by each variable's USR, updated in place.
        element_counts: counts of ``name[i] = ...`` writes, keyed by the array's
            USR, updated in place.
    """
    for node in root.walk_preorder():
        target: ci.Cursor | None = None
        match node.kind:
            case (
                ci.CursorKind.BINARY_OPERATOR
                | ci.CursorKind.COMPOUND_ASSIGNMENT_OPERATOR
            ):
                if operator_spelling(node) in ASSIGNING_OPERATORS:
                    left: ci.Cursor = next(node.get_children())
                    target = referenced_variable(left)
                    array: ci.Cursor | None = subscripted_variable(left)
                    if array is not None:
                        element_counts[array.get_usr()] += 1
            case ci.CursorKind.UNARY_OPERATOR:
                if operator_spelling(node) in ("++", "--", "&"):
                    target = referenced_variable(next(node.get_children()))
            case _:
                pass
        if target is not None:
            counts[target.get_usr()] += 1


def is_mutable_pointer(type_: ci.Type) -> bool:
    """Whether a type is a pointer that is not itself ``const``.

    Args:
        type_: the declared type.

    Returns:
        bool: True for ``T *`` and ``const T *``; False for ``T *const`` and for
        anything that is not a pointer.
    """
    return (
        type_.get_canonical().kind == ci.TypeKind.POINTER
        and not type_.is_const_qualified()
    )


def is_pointer_table(type_: ci.Type) -> bool:
    """Whether a type is an array whose elements are non-``const`` pointers.

    Args:
        type_: the declared type.

    Returns:
        bool: True for ``const char *names[]``; False for ``const char *const
        names[]`` and for any other type.
    """
    canonical: ci.Type = type_.get_canonical()
    if canonical.kind not in (ci.TypeKind.CONSTANTARRAY, ci.TypeKind.INCOMPLETEARRAY):
        return False
    # clang keeps an element's own qualifiers on the array type itself, so
    # `T *const names[]` is a const-qualified array of `T *`.
    if canonical.is_const_qualified() or type_.is_const_qualified():
        return False
    return is_mutable_pointer(canonical.element_type)


def has_initializer(cursor: ci.Cursor) -> bool:
    """Whether a variable declaration carries an initializer (``= ...``).

    Args:
        cursor: a ``VAR_DECL`` cursor.

    Returns:
        bool: True when an ``=`` token follows the declared name.
    """
    return "=" in [token.spelling for token in cursor.get_tokens()]


def declaration_text(cursor: ci.Cursor) -> str:
    """A declaration's source text, joined onto one line.

    Args:
        cursor: a declaration cursor.

    Returns:
        str: its tokens joined by single spaces, cut to 100 characters.
    """
    return " ".join(token.spelling for token in cursor.get_tokens())[:100]


def bindings_in_function(
    function: ci.Cursor,
    root: pathlib.Path,
) -> Iterator[Binding]:
    """The candidate locals and parameters of one function definition.

    Args:
        function: a function definition cursor.
        root: the source root, for relative paths.

    Yields:
        Binding: each local or parameter pointer the function never repoints.
    """
    counts: collections.Counter[str] = collections.Counter()
    count_writes(function, counts, collections.Counter())
    for node in function.walk_preorder():
        if node.kind not in (ci.CursorKind.VAR_DECL, ci.CursorKind.PARM_DECL):
            continue
        if not is_mutable_pointer(node.type):
            continue
        if (
            node.kind == ci.CursorKind.VAR_DECL
            and node.storage_class == ci.StorageClass.STATIC
        ):
            continue
        writes: int = counts[node.get_usr()]
        category: str = ""
        match node.kind:
            case ci.CursorKind.PARM_DECL:
                category = "parameter" if writes == 0 and node.spelling else ""
            case ci.CursorKind.VAR_DECL if has_initializer(node):
                category = "local" if writes == 0 else ""
            case ci.CursorKind.VAR_DECL:
                category = "assigned-once" if writes == 1 else ""
            case _:
                category = ""
        location: ci.SourceLocation = node.location
        # A declaration spelled inside a system header's macro has no
        # first-party location to report.
        path: pathlib.Path = pathlib.Path(location.file.name).resolve()
        if category and path.is_relative_to(root):
            yield Binding(
                category=category,
                location=f"{path.relative_to(root)}:{location.line}:{location.column}",
                function=function.spelling,
                text=declaration_text(node),
            )


def bindings_in_unit(
    unit: ci.TranslationUnit,
    root: pathlib.Path,
    prefixes: Sequence[str],
) -> Iterator[Binding]:
    """The candidates in one translation unit, in first-party files only.

    Args:
        unit: the parsed translation unit.
        root: the source root.
        prefixes: directories, relative to ``root``, whose files are reported.

    Yields:
        Binding: each candidate declared in a first-party file.
    """
    first_party: list[ci.Cursor] = []
    for top in unit.cursor.get_children():
        if top.location.file is None:
            continue
        path: pathlib.Path = pathlib.Path(top.location.file.name).resolve()
        if path.is_relative_to(root) and path.relative_to(root).parts[0] in prefixes:
            first_party.append(top)
    element_counts: collections.Counter[str] = collections.Counter()
    for top in first_party:
        count_writes(top, collections.Counter(), element_counts)
    for top in first_party:
        for node in top.walk_preorder():
            match node.kind:
                case (
                    ci.CursorKind.FUNCTION_DECL
                    | ci.CursorKind.CXX_METHOD
                    | ci.CursorKind.CONSTRUCTOR
                ) if node.is_definition():
                    yield from bindings_in_function(node, root)
                case ci.CursorKind.VAR_DECL if (
                    node.is_definition()
                    and node.semantic_parent is not None
                    and node.semantic_parent.kind == ci.CursorKind.TRANSLATION_UNIT
                    and is_pointer_table(node.type)
                    and element_counts[node.get_usr()] == 0
                ):
                    path: pathlib.Path = pathlib.Path(node.location.file.name).resolve()
                    yield Binding(
                        category="table",
                        location=f"{path.relative_to(root)}:{node.location.line}:{node.location.column}",
                        function="<file scope>",
                        text=declaration_text(node),
                    )
                case _:
                    pass


def parse_arguments(command: ci.CompileCommand) -> list[str]:
    """The compiler arguments libclang needs, without the compiler, ``-c`` and ``-o``.

    Args:
        command: one compile database entry.

    Returns:
        list[str]: the flags, ready for ``Index.parse``.
    """
    arguments: list[str] = list(command.arguments)[1:]
    kept: list[str] = []
    skip_next: bool = False
    for argument in arguments:
        if skip_next:
            skip_next = False
            continue
        if argument == "-o":
            skip_next = True
            continue
        if argument in ("-c", command.filename):
            continue
        kept.append(argument)
    return kept


def main(argv: Sequence[str]) -> int:
    """Parse every unit in the compile database and print the candidates.

    Args:
        argv: the command-line arguments, without the program name.

    Returns:
        int: always 0; the check is advisory.
    """
    parser: argparse.ArgumentParser = argparse.ArgumentParser(
        description=__doc__.splitlines()[0]
    )
    parser.add_argument("build_dir", type=pathlib.Path)
    parser.add_argument("--prefix", action="append", default=None)
    arguments: argparse.Namespace = parser.parse_args(argv)
    prefixes: list[str] = arguments.prefix or ["src", "nebu"]
    root: pathlib.Path = pathlib.Path(__file__).resolve().parents[1]
    resource_dir: str = subprocess.run(
        ["clang", "-print-resource-dir"],
        capture_output=True,
        text=True,
        check=True,
    ).stdout.strip()
    database: ci.CompilationDatabase = ci.CompilationDatabase.fromDirectory(
        str(arguments.build_dir)
    )
    index: ci.Index = ci.Index.create()
    found: dict[str, Binding] = {}
    for command in database.getAllCompileCommands():
        source: pathlib.Path = (
            pathlib.Path(command.directory) / command.filename
        ).resolve()
        if not source.is_relative_to(root):
            continue
        unit: ci.TranslationUnit = index.parse(
            str(source),
            args=[*parse_arguments(command), "-resource-dir", resource_dir],
        )
        for binding in bindings_in_unit(unit, root, prefixes):
            found[binding.location] = binding
    by_category: dict[str, list[Binding]] = collections.defaultdict(list)
    for binding in found.values():
        by_category[binding.category].append(binding)
    for category in ("table", "local", "assigned-once", "parameter"):
        rows: list[Binding] = sorted(
            by_category[category], key=lambda row: row.location
        )
        print(f"== {category}: {len(rows)}")
        if category == "parameter":
            continue
        for row in rows:
            print(f"{row.location}\t{row.function}\t{row.text}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

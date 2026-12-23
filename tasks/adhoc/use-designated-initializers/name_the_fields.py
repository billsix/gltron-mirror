#!/usr/bin/env python3
"""Rewrite positional C struct and union initializers as designated ones.

Reads clang's JSON AST for each translation unit of a compile database, so the field
names come from the struct definitions and the element positions from the parser. An
anonymous struct inside a union (HandmadeMath's vector types) loses its own braces:
``{{0, 0, 1}}`` becomes ``{.X = 0, .Y = 0, .Z = 1}``.

Run in the project's container, from the repository root::

    python3 tasks/adhoc/use-designated-initializers/name_the_fields.py BUILDDIR

A second run changes nothing, because a designated initializer is skipped. C++ files are
skipped: they need C++20 for this syntax.
"""

import argparse
import json
import pathlib
import sys
import typing

ROOT: pathlib.Path = pathlib.Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools"))

import c_designated_init_check as checker  # noqa: E402  (needs the path above)

Json: typing.TypeAlias = typing.Any
Edit: typing.TypeAlias = tuple[int, int, str]
SCOPES: tuple[pathlib.Path, ...] = (ROOT / "src", ROOT / "nebu")


def offset_of(location: Json) -> int | None:
    """The byte offset where a location is written, outside any macro.

    Args:
        location: a ``begin`` or ``end`` object of the AST.

    Returns:
        int | None: the offset, or None when clang gives none.
    """
    return location.get("expansionLoc", location).get("offset")


def field_names(tree: Json) -> dict[str, list[str]]:
    """Map each record type's spelling to its field names, in order.

    Args:
        tree: a translation unit's AST.

    Returns:
        dict[str, list[str]]: by typedef name, by ``struct tag``, and by ``line:column``
        for an unnamed struct. An anonymous member has the name ``""``.
    """
    by_id: dict[str, list[str]] = {}
    by_name: dict[str, list[str]] = {}

    def record_id(node: Json) -> str | None:
        match node:
            case {"decl": {"id": str(found), "kind": "RecordDecl"}}:
                return found
            case {"ownedTagDecl": {"id": str(found)}}:
                return found
            case {"inner": [first, *_]}:
                return record_id(first)
            case _:
                return None

    def visit(node: Json) -> None:
        match node:
            case {"kind": "RecordDecl", "completeDefinition": True}:
                names: list[str] = [
                    child.get("name", "")
                    for child in node.get("inner", [])
                    if child["kind"] == "FieldDecl"
                ]
                by_id[node["id"]] = names
                if "name" in node:
                    by_name[f"{node['tagUsed']} {node['name']}"] = names
                column: int | None = node["loc"].get("col")
                if column is not None:
                    by_name[f"{node['loc'].get('line', line[0])}:{column}"] = names
            case {"kind": "TypedefDecl", "name": str(name)}:
                found: str | None = record_id(node)
                if found in by_id:
                    by_name[name] = by_id[found]
            case _:
                pass
        if isinstance(node, dict):
            line[0] = node.get("loc", {}).get("line", line[0])
            child: Json
            for child in node.get("inner", []):
                visit(child)

    line: list[int] = [0]
    visit(tree)
    return by_name


def edits_for(
    node: Json,
    source: bytes,
    names_of: dict[str, list[str]],
) -> list[Edit]:
    """The insertions and deletions that name the fields of one initializer.

    Args:
        node: an ``InitListExpr`` of a struct or union type, written positionally.
        source: the file's bytes.
        names_of: the result of :func:`field_names`.

    Returns:
        list[Edit]: (start, end, replacement) byte ranges.

    Raises:
        LookupError: if the type's fields are unknown, or a member's braces are left out.
    """
    children: list[Json] = [
        child
        for child in node.get("inner", [])
        if child["kind"] != "ImplicitValueInitExpr"
    ]
    spelled: str = node["type"]["qualType"].removeprefix("const ")
    if "unnamed at" in spelled or "anonymous at" in spelled:
        spelled = ":".join(spelled.rstrip(")").rsplit(":", 2)[1:])
    if "field" in node:
        names: list[str] = [node["field"].get("name", "")]
    elif spelled in names_of:
        names = names_of[spelled]
    else:
        raise LookupError(f"fields of {node['type']} are unknown")
    edits: list[Edit] = []
    child: Json
    name: str
    for child, name in zip(children, names, strict=False):
        begin: int | None = offset_of(child["range"]["begin"])
        end: int | None = offset_of(child["range"]["end"])
        if begin is None or end is None:
            raise LookupError(f"no position for {name}")
        is_list: bool = child["kind"] == "InitListExpr"
        if is_list and source[begin : begin + 1] != b"{":
            raise LookupError(f"braces left out for {name}")
        if name:
            edits.append((begin, begin, f".{name} = "))
        else:
            # An anonymous member: its fields are named directly in the outer braces.
            edits += [(begin, begin + 1, ""), (end, end + 1, "")]
            edits += edits_for(child, source, names_of)
    return edits


def main(arguments: argparse.Namespace) -> int:
    """Rewrite every C file the compile database names.

    Args:
        arguments: the parsed command line.

    Returns:
        int: 0 if every site was rewritten, 1 if any was left for a person.
    """
    database: pathlib.Path = pathlib.Path(arguments.builddir) / "compile_commands.json"
    edits: dict[pathlib.Path, set[Edit]] = {}
    skipped: int = 0
    entry: dict[str, Json]
    for entry in json.loads(database.read_text()):
        if not entry["file"].endswith(".c"):
            continue
        tree: Json = checker.ast_of(entry)
        names_of: dict[str, list[str]] = field_names(tree)
        current: list[pathlib.Path] = [pathlib.Path()]

        def visit(node: Json, inside_anonymous: bool) -> int:
            missed: int = 0
            match node:
                case {"offset": int()}:
                    if "file" in node:
                        current[0] = (
                            pathlib.Path(entry["directory"]) / node["file"]
                        ).resolve()
                case {"kind": "InitListExpr", "range": {"begin": begin}}:
                    visit(begin, False)
                    path: pathlib.Path = current[0]
                    offset: int | None = offset_of(begin)
                    if (
                        offset is not None
                        and not inside_anonymous
                        and any(path.is_relative_to(scope) for scope in SCOPES)
                        and checker.is_record(node["type"])
                    ):
                        source: bytes = path.read_bytes()
                        if checker.spelling_after_brace(source, offset) == "positional":
                            try:
                                edits.setdefault(path, set()).update(
                                    edits_for(node, source, names_of),
                                )
                            except LookupError as problem:
                                sys.stderr.write(f"{path}:{offset}: {problem}\n")
                                missed += 1
                    anonymous: bool = (
                        "field" in node and "name" not in node["field"]
                    )
                    child: Json
                    for child in node.get("inner", []):
                        missed += visit(child, anonymous)
                case dict():
                    value: Json
                    for value in node.values():
                        missed += visit(value, False)
                case list():
                    item: Json
                    for item in node:
                        missed += visit(item, False)
                case _:
                    pass
            return missed

        skipped += visit(tree, False)
    path: pathlib.Path
    changes: set[Edit]
    for path, changes in edits.items():
        text: bytes = path.read_bytes()
        start: int
        end: int
        replacement: str
        # Last first, so that earlier offsets stay right.
        for start, end, replacement in sorted(changes, reverse=True):
            text = text[:start] + replacement.encode() + text[end:]
        path.write_bytes(text)
        sys.stdout.write(f"{path.relative_to(ROOT)}\t{len(changes)} edits\n")
    return 1 if skipped else 0


if __name__ == "__main__":
    parser: argparse.ArgumentParser = argparse.ArgumentParser(
        description="Name the fields in positional struct initializers.",
    )
    parser.add_argument("builddir", help="a build dir with compile_commands.json")
    sys.exit(main(parser.parse_args()))

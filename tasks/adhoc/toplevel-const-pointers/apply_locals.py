#!/usr/bin/env python3
"""Add a top-level ``const`` to every ``local`` candidate the finder reports.

Runs ``tools/check_toplevel_const.py``'s walk on a fresh compile database, so the
locations are always those of the tree being edited, and inserts ``const `` before
each candidate's name (``Data* data`` becomes ``Data* const data``). Idempotent: a
second run finds no candidates and edits nothing.

Usage::

    python3 tasks/adhoc/toplevel-const-pointers/apply_locals.py BUILD_DIR
"""

import collections
import pathlib
import sys

ROOT: pathlib.Path = pathlib.Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools"))

import check_toplevel_const as finder  # noqa: E402
import clang.cindex as ci  # noqa: E402


def main(build_dir: str) -> int:
    """Find the candidates and edit each file bottom-up.

    Args:
        build_dir: a directory holding ``compile_commands.json``.

    Returns:
        int: 0.
    """
    resource_dir: str = finder.subprocess.run(
        ["clang", "-print-resource-dir"],
        capture_output=True,
        text=True,
        check=True,
    ).stdout.strip()
    database: ci.CompilationDatabase = ci.CompilationDatabase.fromDirectory(build_dir)
    index: ci.Index = ci.Index.create()
    found: dict[str, finder.Binding] = {}
    for command in database.getAllCompileCommands():
        source: pathlib.Path = (
            pathlib.Path(command.directory) / command.filename
        ).resolve()
        if not source.is_relative_to(ROOT):
            continue
        unit: ci.TranslationUnit = index.parse(
            str(source),
            args=[*finder.parse_arguments(command), "-resource-dir", resource_dir],
        )
        for binding in finder.bindings_in_unit(unit, ROOT, ["src", "nebu"]):
            if binding.category == "local":
                found[binding.location] = binding
    by_file: dict[str, list[tuple[int, int]]] = collections.defaultdict(list)
    for location in found:
        path, line, column = location.rsplit(":", 2)
        by_file[path].append((int(line), int(column)))
    for path, places in sorted(by_file.items()):
        file: pathlib.Path = ROOT / path
        lines: list[str] = file.read_text(newline="").splitlines(keepends=True)
        for line, column in sorted(places, reverse=True):
            text: str = lines[line - 1]
            lines[line - 1] = text[: column - 1] + "const " + text[column - 1 :]
            print(f"{path}:{line}: {lines[line - 1].strip()}")
        file.write_text("".join(lines), newline="")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))

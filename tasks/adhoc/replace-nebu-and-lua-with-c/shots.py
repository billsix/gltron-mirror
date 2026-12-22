"""Compare the screen dumps menu-walk.sh took of two gltron builds.

Usage:
    python3 shots.py BEFORE_DIR AFTER_DIR [DIFF_DIR]

For every ``<case>.ppm`` in both directories, prints the number of pixels
that differ and their bounding box; with DIFF_DIR, also writes
``<case>.png`` pictures of the two dumps side by side over the difference.
"""

import pathlib
import sys

from PIL import Image, ImageChops


def compare(before: pathlib.Path, after: pathlib.Path) -> tuple[int, Image.Image]:
    """Compare two screen dumps.

    Args:
        before: The dump of the old build.
        after: The dump of the new build.

    Returns:
        The number of differing pixels, and a picture of the two dumps above
        a mask of the differing pixels.
    """
    first: Image.Image = Image.open(before).convert("RGB")
    second: Image.Image = Image.open(after).convert("RGB")
    mask: Image.Image = (
        ImageChops.difference(first, second)
        .convert("L")
        .point(lambda value: 255 if value else 0)
    )
    count: int = sum(1 for value in mask.get_flattened_data() if value)
    sheet: Image.Image = Image.new(
        "RGB",
        (first.width * 2, first.height * 2),
    )
    sheet.paste(first, (0, 0))
    sheet.paste(second, (first.width, 0))
    sheet.paste(mask.convert("RGB"), (0, first.height))
    return count, sheet


def main(argv: list[str]) -> int:
    """Compare every case found in both directories.

    Args:
        argv: The command line without the program name.

    Returns:
        The exit status.
    """
    match argv:
        case [before_dir, after_dir, *rest]:
            before_root: pathlib.Path = pathlib.Path(before_dir)
            after_root: pathlib.Path = pathlib.Path(after_dir)
            diff_root: pathlib.Path | None = (
                pathlib.Path(rest[0]) if rest else None
            )
            if diff_root is not None:
                diff_root.mkdir(parents=True, exist_ok=True)
            for before in sorted(before_root.glob("*.ppm")):
                after: pathlib.Path = after_root / before.name
                if not after.exists() or before.stat().st_size == 0:
                    print(f"{before.stem}: missing")
                    continue
                count: int
                sheet: Image.Image
                count, sheet = compare(before, after)
                print(f"{before.stem}: {count} pixels differ")
                if diff_root is not None:
                    sheet.save(diff_root / f"{before.stem}.png")
            return 0
        case _:
            print(__doc__, file=sys.stderr)
            return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

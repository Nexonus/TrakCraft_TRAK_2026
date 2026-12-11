import argparse
from pathlib import Path
import matplotlib.pyplot as plt
import numpy as np


def render_preview(npy_path: Path, out_path: Path) -> None:
    patch = np.load(npy_path)
    delta = patch[0] - patch[1]

    channels = [patch[0], patch[1], patch[2], patch[3], delta]
    names = [
        "topY (surface)",
        "offset (spline+detail)",
        "carveFloor",
        "rugged",
        "topY - offset",
    ]

    fig, axes = plt.subplots(1, 5, figsize=(20, 4))
    for ax, ch, name in zip(axes, channels, names):
        cmap = "RdBu_r" if name == "topY - offset" else "terrain"
        im = ax.imshow(ch, origin="lower", cmap=cmap)
        ax.set_title(f"{name}\n[{ch.min():.2f}, {ch.max():.2f}]")
        plt.colorbar(im, ax=ax, fraction=0.046)

    plt.tight_layout()
    plt.savefig(out_path, dpi=150)
    plt.close(fig)
    print(f"Saved {out_path}")


def main() -> None:
    parser = argparse.ArgumentParser(description="Preview exported terrain .npy channels.")
    parser.add_argument(
        "npy_path",
        nargs="?",
        type=Path,
        default=None,
        help="Path to a single .npy patch file (e.g. exports/patch_1337.npy)",
    )
    parser.add_argument(
        "-d", "--dir",
        type=Path,
        default=None,
        help="Directory containing .npy files to preview in batch",
    )
    parser.add_argument(
        "-o", "--out",
        type=Path,
        default=None,
        help="Output PNG path (single file mode) or output directory (batch --dir mode)",
    )
    args = parser.parse_args()

    if args.dir is not None:
        if not args.dir.is_dir():
            parser.error(f"Directory does not exist: {args.dir}")

        npy_files = sorted(args.dir.glob("*.npy"))
        if not npy_files:
            print(f"No .npy files found in {args.dir}")
            return

        out_dir = args.out if args.out is not None else args.dir
        out_dir.mkdir(parents=True, exist_ok=True)

        for npy_file in npy_files:
            render_preview(npy_file, out_dir / f"{npy_file.stem}.png")
        return

    if args.npy_path is None:
        parser.error("Provide either npy_path or --dir <folder>.")

    out_path = args.out if args.out is not None else Path(f"{args.npy_path.stem}.png")
    out_path.parent.mkdir(parents=True, exist_ok=True)
    render_preview(args.npy_path, out_path)

if __name__ == "__main__":
    main()
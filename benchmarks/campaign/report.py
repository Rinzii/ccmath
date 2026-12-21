import argparse
from pathlib import Path

from report_data import generate


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Render paired CCMath results as one PDF.")
    parser.add_argument("--evidence", type=Path, action="append", required=True)
    destination = parser.add_mutually_exclusive_group(required=True)
    destination.add_argument("--output", type=Path)
    destination.add_argument("--package", type=Path)
    parser.add_argument("--snapshot", type=Path)
    parser.add_argument("--preview", type=Path)
    parser.add_argument("--readme", type=Path)
    parser.add_argument("--previous", type=Path)
    parser.add_argument("--history", type=Path)
    args = parser.parse_args()
    if args.package:
        if args.snapshot or args.history or args.preview:
            parser.error("--package writes the snapshot, history and preview in the package directory")

        args.package.mkdir(parents=True)
        args.output = args.package / "ccmath-benchmarks.pdf"
        args.snapshot = args.package / "summary.json"
        args.history = args.package / "history.json"
        args.preview = args.package / "comparison.svg"

    generate(args.evidence, args.output, args.snapshot, args.previous, args.history, args.readme, args.preview)
    if args.package:
        from artifact import package_report

        package_report(args.package, args.evidence)

import argparse
from pathlib import Path

from report_data import generate


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Render paired CCMath results as one PDF.")
    parser.add_argument("--evidence", type=Path, action="append", required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--snapshot", type=Path)
    parser.add_argument("--preview", type=Path)
    parser.add_argument("--readme", type=Path)
    parser.add_argument("--previous", type=Path)
    parser.add_argument("--history", type=Path)
    args = parser.parse_args()
    generate(args.evidence, args.output, args.snapshot, args.previous, args.history, args.readme, args.preview)

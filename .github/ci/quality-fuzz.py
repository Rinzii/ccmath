from pathlib import Path
import sys
import xml.etree.ElementTree as ET

drivers = Path(__file__).resolve().parents[2] / "fuzzing/src/math"
expected = {f"ccmath-fuzz-{path.name.removesuffix('_fuzz.cpp')}-smoke" for path in drivers.glob("*_fuzz.cpp")}

if not expected:
    sys.exit(f"No fuzz drivers found in {drivers}")

cases = ET.parse(sys.argv[1]).getroot().findall(".//testcase")
passed = {
    case.attrib["name"]
    for case in cases
    if case.get("status") == "run" and all(case.find(tag) is None for tag in ("failure", "error", "skipped"))
}

if len(cases) != len(expected) or passed != expected:
    sys.exit(
        f"Expected {len(expected)} fuzz drivers, found {len(cases)} tests. "
        f"Missing or failed {sorted(expected - passed)}, unexpected {sorted(passed - expected)}"
    )

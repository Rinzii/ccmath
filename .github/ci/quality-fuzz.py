import sys
import xml.etree.ElementTree as ET

modules = ("basic", "compare", "expo", "fmanip", "nearest", "power", "trig", "misc")
expected = {f"ccmath-fuzz-{module}-smoke" for module in modules}
cases = ET.parse(sys.argv[1]).getroot().findall(".//testcase")
passed = {
    case.attrib["name"]
    for case in cases
    if case.get("status") == "run" and all(case.find(tag) is None for tag in ("failure", "error", "skipped"))
}

if len(cases) != len(expected) or passed != expected:
    sys.exit(f"Expected exactly eight executed fuzz drivers. Missing {sorted(expected - passed)}, unexpected {sorted(passed - expected)}")

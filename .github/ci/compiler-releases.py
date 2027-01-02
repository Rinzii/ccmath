from concurrent.futures import ThreadPoolExecutor
import gzip
from html.parser import HTMLParser
import json
import os
import runpy
from pathlib import Path
from urllib.request import Request, urlopen
from xml.etree import ElementTree


def fetch(url):
    request = Request(url, headers={"User-Agent": "ccmath-ci"})
    token = os.environ.get("GH_TOKEN")
    if token and request.type == "https" and request.host == "api.github.com":
        request.add_unredirected_header("Authorization", f"Bearer {token}")

    with urlopen(request, timeout=45) as response:
        return response.read()


def newest(versions):
    return max((version for version in versions if version and all(
        part.isdecimal() for part in version.split("."))), key=lambda value: tuple(map(int, value.split("."))))


def release_number(version):
    parts = tuple(map(int, version.split(".")))

    return parts + (0,) * (3 - len(parts))


class GCCReleases(HTMLParser):
    def __init__(self):
        super().__init__()
        self.versions = []

    def handle_data(self, text):
        if text.startswith("GCC "):
            self.versions.append(text[4:].strip())


def gcc_release():
    releases = GCCReleases()
    releases.feed(fetch("https://gcc.gnu.org/releases.html").decode())

    return newest(releases.versions)


def package_release(url, target):
    versions = []

    for stanza in gzip.decompress(fetch(url)).decode().split("\n\n"):
        fields = dict(line.split(": ", 1) for line in stanza.splitlines() if ": " in line and not line.startswith(" "))
        name = fields.get("Package", "")

        if name == target or (target == "nvhpc" and name.startswith("nvhpc-")
                              and all(part.isdecimal() for part in name[6:].split("-"))):
            versions.append(fields["Version"].partition("-")[0])

    return newest(versions)


def amd_release():
    page = fetch("https://www.amd.com/en/developer/aocc.html").decode()

    return newest(part.partition("_")[0] for part in page.split("aocc-compiler-")[1:] if "_1_amd64.deb" in part[:30])


def xcode_release():
    feed = ElementTree.fromstring(fetch("https://developer.apple.com/news/releases/rss/releases.rss"))

    return newest(title[6:].partition(" (")[0] for title in
                  (item.text or "" for item in feed.findall(".//item/title")) if title.startswith("Xcode "))


def visual_studio_release():
    metadata = json.loads(fetch("https://aka.ms/vs/stable/channel"))["info"]

    if metadata["productMilestoneIsPreRelease"].lower() != "false":
        raise ValueError("Visual Studio stable channel points to a prerelease")

    return metadata["productDisplayVersion"]


feeds = {
    "gcc": gcc_release,
    "clang": lambda: json.loads(fetch("https://api.github.com/repos/llvm/llvm-project/releases/latest"))["tag_name"].removeprefix("llvmorg-"),
    "edg-gnu": lambda: newest(item["name"] for item in json.loads(fetch("https://api.github.com/repos/edgcpp/compiler/tags"))),
    "aocc": amd_release,
    "icx": lambda: package_release("https://apt.repos.intel.com/oneapi/dists/all/main/binary-amd64/Packages.gz",
                                  "intel-oneapi-compiler-dpcpp-cpp"),
    "nvhpc": lambda: package_release("https://developer.download.nvidia.com/hpc-sdk/ubuntu/amd64/Packages.gz", "nvhpc"),
    "Xcode": xcode_release,
    "Visual Studio": visual_studio_release,
}

if __name__ == "__main__":
    matrix = runpy.run_path(str(Path(__file__).with_name("compiler-matrix.py")))["LINUX"]
    pins = {family: version for family, version, profile, _ in matrix if profile == "current"}
    assert pins["edg-gnu"] == pins["edg-default"]
    pins.update({"Xcode": "27.3", "Visual Studio": "18.13.2"})
    hosted = Path(__file__).with_name("compiler-visual-studio-version.txt").read_text().strip()

    if hosted != pins["Visual Studio"]:
        print(f"::notice::windows-2025-vs2026 pins Visual Studio {hosted}, stable pin is {pins['Visual Studio']}", flush=True)

    failed = False

    with ThreadPoolExecutor(max_workers=len(feeds)) as pool:
        futures = {family: pool.submit(feed) for family, feed in feeds.items()}

        for family, future in futures.items():
            try:
                latest = future.result()
                print(f"{family}: pinned {pins[family]}, upstream {latest}", flush=True)

                if release_number(latest) != release_number(pins[family]):
                    raise ValueError("Update and qualify the current compiler row")
            except Exception as error:
                print(f"::error::{family}: {error}", flush=True)
                failed = True

    raise SystemExit(int(failed))

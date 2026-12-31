from base64 import b64decode
import gzip
from hashlib import sha256
from pathlib import Path
import tarfile
from tempfile import TemporaryDirectory
import unittest
from zipfile import ZipFile

from artifact import offline_explorer, package_report
from environment import write_json
from explorer import write_json as add_records


class PackageTests(unittest.TestCase):
    def setUp(self):
        scratch = TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)
        self.cases = [{"family": "trig"}, {"family": "power"}]
        self.build = {"cases": self.cases, "name": "</script> & C++"}
        self.folder = self.root / "report"
        self.folder.mkdir()
        self.summary = self.folder / "summary.json"
        write_json(self.summary, {"runs": [self.build]})

    def observations(self):
        catalog = {"runs": [self.build], "summarySha256": sha256(self.summary.read_bytes().strip()).hexdigest()}

        with ZipFile(self.folder / "observations.zip", "w") as archive:
            add_records(archive, "index.json", catalog)
            add_records(archive, "0/draws.json", [[0, 1, 1], [1, 0, 0]])
            add_records(archive, "0/trig.json", {"sin": [21, 22]})
            add_records(archive, "0/power.json", {"pow": [33, 31]})

    def test_download_contains_only_the_selected_build_and_all_its_workers(self):
        self.observations()

        for name in ("build", "build-part-1", "build-part-2", "other"):
            path = self.root / name
            path.mkdir()
            write_json(path / "manifest.json", {"parts": 2} if name == "build" else {"host": name})

        package_report(self.folder, [self.root / "build"])

        with tarfile.open(self.folder / "evidence.tar.gz") as archive:
            members = {member.name: archive.extractfile(member).read() for member in archive if member.isfile()}
            self.assertEqual(set(members), {f"{name}/manifest.json" for name in ("build", "build-part-1", "build-part-2")})

            for name, contents in members.items():
                self.assertEqual(contents, (self.root / name).read_bytes())

        page = (self.folder / "explorer.html").read_text(encoding="utf-8")
        self.assertIn('id="bench-explorer"', page)
        self.assertNotIn(self.build["name"], page)
        blocks = {}

        for section in page.split('id="records-')[1:]:
            key, _, body = section.partition('">')
            blocks[key] = body.partition("</script>")[0]

        self.assertEqual(set(blocks), {"0/draws", "0/trig", "0/power"})

        with ZipFile(self.folder / "observations.zip") as archive:
            for key, encoded in blocks.items():
                self.assertEqual(gzip.decompress(b64decode(encoded)), archive.read(key + ".json"))

    def test_reject_unrelated_summary(self):
        self.observations()
        write_json(self.summary, {"runs": []})

        with self.assertRaisesRegex(ValueError, "different runs"):
            offline_explorer(self.folder)

    def test_reject_invalid_family(self):
        self.cases.append({"family": "../trig"})
        self.observations()

        with self.assertRaisesRegex(ValueError, "Invalid benchmark family"):
            offline_explorer(self.folder)

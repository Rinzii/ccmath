import tarfile
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

from codspeed import bundle_runtime, commands, inventory, inventory_digest, main, partition, shard_count


class CodSpeedShards(unittest.TestCase):
    def test_bundle_preserves_runtime_paths_links_and_permissions(self):
        with TemporaryDirectory() as tmp:
            directory = Path(tmp, "benchmarks")
            library = directory / "libms/openlibm/lib"
            corpus = directory / "pow/corpus"
            library.mkdir(parents=True)
            corpus.mkdir(parents=True)
            (library / "libopenlibm.so.4").touch()
            (library / "libopenlibm.so").symlink_to("libopenlibm.so.4")
            (corpus / "ordinary.bin").touch()
            (directory / "build.ninja").touch()
            binary = directory / "ccm_benchmark_pow"
            binary.touch(mode=0o755)

            archive = Path(tmp, "runtime.tar")
            bundle_runtime(directory, [binary, binary], archive)
            with tarfile.open(archive) as tar:
                names = [member.name for member in tar if not member.isdir()]
                self.assertCountEqual(names, ["ccm_benchmark_pow", "pow/corpus/ordinary.bin",
                                              "libms/openlibm/lib/libopenlibm.so.4", "libms/openlibm/lib/libopenlibm.so"])
                self.assertEqual(tar.getmember(binary.name).mode & 0o777, binary.stat().st_mode & 0o777)
                link = tar.getmember("libms/openlibm/lib/libopenlibm.so")
                self.assertTrue(link.issym())
                self.assertEqual(link.linkname, "libopenlibm.so.4")

    def test_focused_inventory_ignores_other_binaries_in_reused_builds(self):
        with TemporaryDirectory() as tmp:
            directory = Path(tmp)
            standard = directory / "ccm_benchmark_standard"
            power = directory / "ccm_benchmark_pow_study"
            for binary in (standard, power):
                binary.touch(mode=0o755)

            with patch("codspeed.list_cases", side_effect=lambda binary: [binary.name]) as listed:
                self.assertEqual(inventory(directory, "standard"), {standard.name: standard})
                listed.assert_called_once_with(standard)

    def test_only_multiple_shards_need_a_transfer_archive(self):
        binary = Path("ccm_benchmark_standard")
        for count in (999, 1000):
            owners = {f"case-{i}": binary for i in range(count)}
            with self.subTest(count=count), patch("sys.argv", ["codspeed", ".", "plan", "--archive", "runtime.tar"]), \
                    patch("codspeed.inventory", return_value=owners), patch("codspeed.bundle_runtime") as bundle, \
                    patch("builtins.print"):
                main()
                self.assertEqual(bundle.call_count, int(count > 999))

    def test_each_registration_appears_once_at_the_upload_limit(self):
        for count, expected in ((1, [1]), (999, [999]), (1000, [500, 500]), (3996, [999] * 4),
                                (3997, [799, 799, 800, 799, 800])):
            names = [f"workload/{i}" for i in range(count)]
            shards = [partition(names if i % 2 else names[::-1], i) for i in range(1, shard_count(count) + 1)]
            self.assertEqual([len(shard) for shard in shards], expected)
            self.assertEqual(sum(shards, []), sorted(names))

        for count, shard in ((0, 1), (999, 2), (12, 0)):
            with self.subTest(count=count, shard=shard), self.assertRaises(ValueError):
                partition(range(count), shard)

    def test_inventory_change_aborts_before_running_benchmarks(self):
        binary = Path("ccm_benchmark_pow")
        planned = {"pow": binary}

        for actual in ({"pow2": binary}, {"pow": Path("ccm_benchmark_standard")}, planned | {"pow2": binary}):
            with patch("sys.argv", ["codspeed", ".", "run", "1", inventory_digest(planned)]), \
                    patch("codspeed.inventory", return_value=actual), patch("codspeed.commands") as run:
                with self.assertRaisesRegex(ValueError, "inventory changed"):
                    main()
                run.assert_not_called()

    def test_duplicate_cloud_identity_across_executables(self):
        with TemporaryDirectory() as directory:
            for suffix in ("abs", "new"):
                binary = Path(directory, f"ccm_benchmark_{suffix}")
                binary.touch(mode=0o755)

            with patch("codspeed.list_cases", return_value=["same.cpp::workload"]), self.assertRaisesRegex(ValueError, "Duplicate"):
                inventory(Path(directory))

    def test_exact_filter_rejects_missing_extra_and_duplicate_matches(self):
        names = ["pow.bench.cpp::pow[8]", "pow.bench.cpp::pow[16]"]
        owners = dict.fromkeys(names, Path("ccm_benchmark_pow"))
        with patch("codspeed.list_cases", return_value=names[::-1]):
            self.assertEqual(len(commands(owners, names)), 1)

        for actual in ([], names[:1], names + ["pow"], names + names):
            with self.subTest(actual=actual), patch("codspeed.list_cases", return_value=actual), self.assertRaises(ValueError):
                commands(owners, names)

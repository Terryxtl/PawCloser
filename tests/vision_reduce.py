"""Offline tests using the two pinned local models and the official CPU SDK."""
from contextlib import redirect_stdout
from io import StringIO
import json
import shutil
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import vision_reduce as reduce


class PackageTest(unittest.TestCase):
    def test_pair_requires_both_workers_to_pass(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            stage = root / "vision"
            stage.mkdir()
            (stage / reduce.WORKER).write_bytes(b"worker")
            (stage / "model").write_bytes(b"model")
            args = SimpleNamespace(stage=stage, full=root / "a.dll", reduced=root / "b.dll",
                                   replay_image=None, case=[])
            args.full.write_bytes(b"full")
            args.reduced.write_bytes(b"full")
            archive = root / "full.zip"
            archive.write_bytes(b"old")
            with patch.object(reduce, "OUT", root), patch.object(
                    reduce, "MODELS", {"model": reduce.digest(stage / "model")}), patch.object(
                    reduce, "check_blank") as check:
                with self.assertRaisesRegex(ValueError, "Identical runtime"):
                    reduce.compare(args, root / "same")
                args.reduced.write_bytes(b"r")
                check.side_effect = [None, None, None, ValueError("failed check")]
                with self.assertRaisesRegex(ValueError, "failed check"):
                    reduce.compare(args, root / "failed")
                self.assertEqual(archive.read_bytes(), b"old")
                self.assertFalse((root / "reduced.zip").exists())
                check.side_effect = None
                with redirect_stdout(StringIO()) as output:
                    reduce.compare(args, root / "success")
                report = json.loads(output.getvalue())
                self.assertEqual(report["saved_bytes"]["dll_bytes"], 3)
                for label in ("full", "reduced"):
                    self.assertEqual(report[label]["zip_sha256"], reduce.digest(root / f"{label}.zip"))

    def test_blank_protocol(self):
        def packet(score=0, aspect=640/480, point=0):
            return reduce.PACKET.pack(123, score, aspect, point, *([0] * 62))

        with patch.object(reduce.subprocess, "run") as run:
            run.return_value.stdout = packet()
            reduce.check_blank(Path("vision"), 2)
            self.assertEqual(run.call_args.kwargs["env"]["PAWCLOSER_VISION_THREADS"], "2")
            for data in (b"", packet()[:-1], packet() * 2, packet(score=1),
                         packet(aspect=float("nan")), packet(aspect=1), packet(point=.1)):
                run.return_value.stdout = data
                with self.assertRaises(ValueError):
                    reduce.check_blank(Path("vision"), 1)

    def test_payload(self):
        reduce.OUT.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=reduce.OUT) as temp:
            root = Path(temp)
            stage = root / "vision"
            stage.mkdir()
            for name in reduce.MODELS:
                shutil.copyfile(reduce.ROOT / "build/vision" / name, stage / name)
            dll = reduce.ROOT / "build/ort-sdk/onnxruntime-win-x64-1.24.4/lib" / reduce.DLL
            shutil.copyfile(dll, stage / reduce.DLL)
            archive = root / "payload.zip"
            result = reduce.measure(stage, archive)
            self.assertEqual(result, reduce.measure(stage, archive))
            self.assertEqual(result["dll_bytes"], dll.stat().st_size)
            with zipfile.ZipFile(archive) as z:
                self.assertEqual(sum(i.file_size for i in z.infolist()), result["unpacked_bytes"])
                self.assertEqual(z.read("vision/" + reduce.DLL), dll.read_bytes())
            print("DLL and models only", result)
            (stage / name).write_bytes(b"invalid")
            with self.assertRaisesRegex(ValueError, "SHA-256"):
                reduce.measure(stage, archive)


if __name__ == "__main__":
    unittest.main()

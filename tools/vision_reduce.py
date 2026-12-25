"""Generate the pinned CPU kernel list or measure staged native vision packages."""
import argparse
from collections import defaultdict
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/vision-reduce"
CONFIG = ROOT / "tools/vision_cpu/required_operators.config"
MODELS = {
    "palm_detection_mediapipe_2023feb.onnx": "78ff51c38496b7fc8b8ebdb6cc8c1abb02fa6c38427c6848254cdaba57fcce7c",
    "handpose_estimation_mediapipe_2023feb.onnx": "db0898ae717b76b075d9bf563af315b29562e11f8df5027a1ef07b02bef6d81c",
}
DLL = "onnxruntime.dll"
WORKER = "vision_worker.exe"
PACKET = struct.Struct("<Q65f")

EXPORT = r"""
#include <onnxruntime_cxx_api.h>
#include <iostream>
int wmain(int argc, wchar_t** argv) try {
    if (argc != 4 || Ort::GetVersionString() != "1.24.4") return 2;
    Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "reduce");
    env.DisableTelemetryEvents();
    Ort::SessionOptions opts;
    opts.SetExecutionMode(ORT_SEQUENTIAL)
        .SetIntraOpNumThreads(std::stoi(argv[3])).SetInterOpNumThreads(1)
        .AddConfigEntry("session.intra_op.allow_spinning", "0")
        .AddConfigEntry("session.inter_op.allow_spinning", "0")
        .SetGraphOptimizationLevel(ORT_ENABLE_EXTENDED)
        .SetOptimizedModelFilePath(argv[2]);
    Ort::Session session(env, argv[1], opts);
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << std::endl;
    return 1;
}
"""


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify(folder):
    for name, expected in MODELS.items():
        if digest(folder / name) != expected:
            raise ValueError(f"SHA-256 mismatch: {folder / name}")


def operators(path):
    import onnx

    model = onnx.load(str(path), load_external_data=False)
    versions = {v.domain: v.version for v in model.opset_import}
    if model.functions:
        raise ValueError("Local functions require review")
    for node in model.graph.node:
        if any(a.HasField("g") or a.graphs for a in node.attribute):
            raise ValueError("Nested graphs require review")
        yield node.domain or "ai.onnx", versions[node.domain], node.op_type


def generate(args, work):
    verify(args.models)
    shutil.copyfile(args.sdk / "lib" / DLL, work / DLL)
    src = work / "export.cpp"
    src.write_text(EXPORT, encoding="ascii")
    exe = work / "export.exe"
    subprocess.run(["g++", "-std=c++17", "-static", "-municode", "-I", args.sdk / "include",
                    src, work / DLL, "-o", exe], check=True)
    ops = defaultdict(set)
    for name in MODELS:
        model = args.models / name
        raw = set(operators(model))
        for threads in (1, 2):
            dest = work / f"{threads}-{name}"
            subprocess.run([exe, model, dest, str(threads)], check=True)
            optimized = set(operators(dest))
            print(name, threads, "added", sorted(optimized - raw))
            for domain, version, op in raw | optimized:
                ops[domain, version].add(op)
    lines = ["# ORT 1.24.4 CPU x64 / original ONNX + ORT_ENABLE_EXTENDED"]
    lines.extend(f"{d};{v};{','.join(sorted(names))}" for (d, v), names in sorted(ops.items()))
    content = "\n".join(lines) + "\n"
    path = OUT / CONFIG.name
    path.write_bytes(content.encode("ascii"))
    print(path, "SDK DLL SHA-256", digest(work / DLL))
    if args.check and CONFIG.read_text(encoding="ascii") != content:
        raise SystemExit("Kernel list changed")


def measure(folder, archive):
    verify(folder)
    files = sorted(p for p in folder.rglob("*") if p.is_file())
    with zipfile.ZipFile(archive, "w") as z:
        for p in files:
            entry = zipfile.ZipInfo("vision/" + p.relative_to(folder).as_posix())
            z.writestr(entry, p.read_bytes(), zipfile.ZIP_DEFLATED, compresslevel=9)
    return dict(dll_bytes=(folder / DLL).stat().st_size, dll_sha256=digest(folder / DLL),
                zip_bytes=archive.stat().st_size, unpacked_bytes=sum(p.stat().st_size for p in files),
                zip_sha256=digest(archive))


def check_blank(folder, threads):
    env = dict(os.environ, PAWCLOSER_VISION="native", PAWCLOSER_VISION_THREADS=str(threads))
    result = subprocess.run([folder / WORKER, "--check"], cwd=folder, env=env,
                            stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, timeout=60, check=True)
    if len(result.stdout) != PACKET.size:
        raise ValueError(f"Expected one {PACKET.size}-byte check packet")
    _, score, aspect, *points = PACKET.unpack(result.stdout)
    if score or any(points) or not math.isclose(aspect, 640 / 480, abs_tol=1e-6):
        raise ValueError("Invalid 640x480 blank check packet")


def compare(args, work):
    benchmark = getattr(args, "benchmark", False)
    if (args.case or benchmark) and not args.replay_image:
        raise ValueError("--case and --benchmark require --replay-image")
    if work.is_relative_to(args.stage.resolve()):
        raise ValueError("Stage must be the standalone vision directory")
    verify(args.stage)
    files = [WORKER, *MODELS]
    if {p.name for p in args.stage.iterdir()} - {*files, DLL}:
        raise ValueError("Use a standalone native stage without unrelated files")
    report = {}
    workers = []
    for label, dll in (("full", args.full), ("reduced", args.reduced)):
        if dll is None:
            continue
        if label == "reduced" and digest(dll) == digest(workers[0].parent / DLL):
            raise ValueError("Identical runtime binaries")
        folder = work / label / "vision"
        folder.mkdir(parents=True)
        for name in files:
            shutil.copyfile(args.stage / name, folder / name)
        shutil.copyfile(dll, folder / DLL)
        workers.append(folder / WORKER)
        report[label] = {"worker_sha256": digest(folder / WORKER)}
        for n in (1, 2):
            check_blank(folder, n)
            report[label][f"check_{n}"] = "blank packet OK"
    if args.replay_image:
        probe = args.stage.resolve().parent / "gesture_probe.exe"
        cases = [arg for action, path in args.case for arg in ("--case", action, path)]
        subprocess.run([sys.executable, "-B", ROOT / "tests/vision_native.py",
                        workers[0], args.replay_image, *workers[1:], "--probe", probe, *cases],
                       stdout=sys.stderr, check=True, timeout=180)
        for result in report.values():
            result["pointing_replay"] = "passed"
            result["external_trials_passed"] = [action for action, _ in args.case]
        if benchmark:
            # Measure these exact staged binaries before the temporary folders disappear.
            run = subprocess.run([sys.executable, "-B", ROOT / "tests/vision_benchmark.py",
                                  workers[0], args.replay_image, *workers[1:]],
                                 stdout=subprocess.PIPE, check=True, timeout=600)
            rows = [json.loads(line) for line in run.stdout.splitlines()]
            for letter, (label, result) in zip("AB", report.items()):
                samples = [r for r in rows if r["package"] == letter]
                if ([r["threads"] for r in samples] != [1, 2] or
                        any(r["dll_sha256"] != digest(work / label / "vision" / DLL) or
                            r["worker_sha256"] != result["worker_sha256"] for r in samples)):
                    raise ValueError(f"Invalid {label} benchmark identity or thread counts")
                result["offline_benchmark"] = samples
    # A failed worker or replay must not replace a previously checked package.
    for label in report:
        report[label].update(measure(work / label / "vision", work / f"{label}.zip"))
    output = getattr(args, "output", OUT)
    for label in report:
        (work / f"{label}.zip").replace(output / f"{label}.zip")
    if "reduced" in report:
        report["saved_bytes"] = {k: v - report["reduced"][k] for k, v in report["full"].items()
                                 if k.endswith("_bytes")}
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(required=True)
    gen = commands.add_parser("generate")
    gen.set_defaults(run=generate)
    gen.add_argument("--models", type=Path, default=ROOT / "build/vision")
    gen.add_argument("--sdk", type=Path, default=ROOT / "build/ort-sdk/onnxruntime-win-x64-1.24.4")
    gen.add_argument("--check", action="store_true")
    cmp = commands.add_parser("compare")
    cmp.set_defaults(run=compare)
    cmp.add_argument("--stage", type=Path, required=True)
    cmp.add_argument("--output", type=Path, default=OUT, help="Directory for the checked ZIPs")
    cmp.add_argument("--full", type=Path, required=True)
    cmp.add_argument("--reduced", type=Path)
    cmp.add_argument("--replay-image", type=Path,
                     help="Also run tests/vision_native.py on the staged workers with pointing_up.jpg")
    cmp.add_argument("--benchmark", action="store_true",
                     help="Include offline CPU, memory and inference timings for the staged workers")
    cmp.add_argument("--case", nargs=2, action="append", default=[], metavar=("ACTION", "DIR"),
                     help="Repeat with --replay-image to test labeled frame sequences before packaging")
    args = parser.parse_args()
    output = getattr(args, "output", OUT).resolve()
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as temp:
        args.run(args, Path(temp))

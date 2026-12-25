"""Offline CPU comparison using the public pointing_up.jpg from docs/VISION.md.

Run with the vision Python environment:
  python -B tests/vision_benchmark.py WORKER build/vision-test-pointing_up.jpg [SECOND_WORKER]

The worker takes --replay --benchmark WARMUP_FRAMES and still sends one
268-byte packet per frame. Only the aggregate JSON goes to worker stderr.
One JSON line per package/thread count. Nearest-rank milliseconds time detect()
only, including crop and postprocessing. miss = no crop, no hand (blank here),
acquire = palm + landmarks, track = crop reused, lost = crop rejected on blank.
CPU sums kernel and user time across worker threads. CPU and wall span the first
measured detect through EOF including pipe overhead. Peak working set includes
startup and warmup. Unpaced replay does not measure live latency or idle load.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

import cv2
import numpy as np


PACKET = struct.Struct('<Q65f')
PRESENT = (False, True, True, True, False)
POINTING_SHA256 = 'ecf8ca2611d08fa25948a4fc10710af9120e88243a54da6356bacea17ff3e36e'


def feed(fd, image, cycles):
    # Stream instead of materializing hundreds of copies of the input.
    with os.fdopen(fd, 'wb') as pipe:
        header = struct.pack('<II', *image.shape[1::-1])
        blank, hand = header + bytes(image.nbytes), header + image.tobytes()
        for _ in range(cycles):
            for present in PRESENT:
                pipe.write(hand if present else blank)


def measure(worker, threads, image, warmup, cycles):
    skip = warmup * len(PRESENT)
    frames = cycles * len(PRESENT)
    with ThreadPoolExecutor(1) as pool:
        read, write = os.pipe()
        with os.fdopen(read, 'rb') as source:
            writer = pool.submit(feed, write, image, warmup + cycles)
            result = subprocess.run(
                [worker, '--replay', '--benchmark', str(skip)], stdin=source,
                env=dict(os.environ, PAWCLOSER_VISION_THREADS=str(threads)),
                capture_output=True, check=True, timeout=30 + (skip + frames) * .2)
        writer.result()

    # Check the binary stream (including warmup) without logging any packet.
    if len(result.stdout) != (skip + frames) * PACKET.size:
        raise ValueError('invalid packet count')
    ratio = np.float32(image.shape[1]/image.shape[0])
    for i, (stamp, score, aspect, *points) in enumerate(PACKET.iter_unpack(result.stdout)):
        present = PRESENT[i % len(PRESENT)]
        if (stamp != 10000 + 67*i or aspect != ratio
                or not np.isfinite(points).all()
                or (present and not .70 <= abs(score) <= 1)
                or (not present and (score or any(points)))):
            raise ValueError('unexpected replay packet')
    stats = json.loads(result.stderr)
    if stats['warmup_frames'] != skip or stats['frames'] != frames:
        raise ValueError('invalid sample count')
    for phase, count in dict(miss=1, acquire=1, track=2, lost=1).items():
        s = stats[phase]
        if s['n'] != cycles * count or not 0 <= s['p50_ms'] <= s['p95_ms'] <= s['p99_ms']:
            raise ValueError('invalid phase statistics')
    stats['cpu_ms_per_frame'] = round(stats['cpu_ms'] / frames, 4)
    return stats


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('worker', type=Path)
    parser.add_argument('pointing_up', type=Path)
    parser.add_argument('second_worker', type=Path, nargs='?')
    parser.add_argument('--warmup', type=int, default=5, help='discarded five-frame cycles (default 5)')
    parser.add_argument('--cycles', type=int, default=100, help='measured five-frame cycles (default 100)')
    args = parser.parse_args()
    if args.warmup < 0 or args.cycles < 1 or (args.warmup + args.cycles)*len(PRESENT) > 100000:
        parser.error('require warmup >= 0, cycles >= 1 and at most 100000 total frames')
    data = args.pointing_up.read_bytes()
    if hashlib.sha256(data).hexdigest() != POINTING_SHA256:
        parser.error('use the exact public pointing_up.jpg from docs/VISION.md')
    image = cv2.imdecode(np.frombuffer(data, np.uint8), cv2.IMREAD_COLOR)
    if image is None:
        parser.error('expected the public pointing_up.jpg')
    for label, path in [('A', args.worker), ('B', args.second_worker)]:
        if path is None:
            continue
        worker = path.resolve(strict=True)
        package = dict(package=label, worker_sha256=hashlib.sha256(worker.read_bytes()).hexdigest(),
                       dll_sha256=hashlib.sha256((worker.parent / 'onnxruntime.dll').read_bytes()).hexdigest())
        for threads in (1, 2):
            stats = measure(worker, threads, image, args.warmup, args.cycles)
            print(json.dumps(dict(**package, threads=threads, **stats)), flush=True)


if __name__ == '__main__':
    main()

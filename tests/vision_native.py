"""Compare native CPU workers offline, using full/1 as the frame-by-frame baseline.

Optional --case ACTION DIR reads sorted JPG/PNG frames at the worker's fixed
67 ms interval. Use zero-padded filenames, one trial per directory. For example:
  vision_native.py FULL pointing_up.jpg REDUCED --case pet frames/pet --case push frames/push
Pet and push start at the rim. Each discrete action must be accepted exactly
once. Track may repeat. Loss expects pointing, absence, then pointing again
at the same resolution. No-hand expects zero detections and zero cues.
Use short clips: the entire BGR sequence is buffered in memory.
"""
import argparse
from collections import Counter
import hashlib
from io import BytesIO
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

import cv2
import numpy as np
import onnxruntime as ort

import vision_gestures as gestures

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import vision


def run(worker, mode, data=b'', threads=1, success=True, pair=False):
    command = [worker, mode] + (['--pair'] if pair else [])
    result = subprocess.run(command, input=data, capture_output=True, timeout=30,
                            env=dict(os.environ, PAWCLOSER_VISION_THREADS=str(threads)))
    if success:
        result.check_returncode()
    else:
        assert result.returncode in (1, 2) and not result.stdout
    return result.stdout


def failures(worker):
    run(worker, '--replay', b'\1', success=False)
    run(worker, '--replay', struct.pack('<II', 640, 480) + b'x', success=False)
    run(worker, '--replay', struct.pack('<II', 0xffffffff, 2), success=False)
    run(worker, '--check', threads=3, success=False)
    # Work on isolated copies. No installed model is mutated.
    scratch = Path(__file__).resolve().parents[1] / 'build/gesture-comparison'
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=scratch) as directory:
        root = Path(directory)
        for name in (worker.name, 'onnxruntime.dll'):
            shutil.copyfile(worker.parent / name, root / name)
        isolated = root / worker.name
        for name in (vision.PALM, vision.HAND):
            run(isolated, '--check', success=False)
            data = (worker.parent / name).read_bytes()
            (root / name).write_bytes(data[:-1] + bytes([data[-1] ^ 1]))
            run(isolated, '--check', success=False)
            (root / name).write_bytes(data)
        assert len(run(isolated, '--check')) == vision.PACKET.size


def public_frames(worker, image):
    ort.disable_telemetry_events()
    opts = ort.SessionOptions()
    opts.intra_op_num_threads = 1
    opts.graph_optimization_level = ort.GraphOptimizationLevel.ORT_ENABLE_EXTENDED
    cpu = vision.ZooTracker(worker.parent, lambda data: ort.InferenceSession(
        data, opts, providers=['CPUExecutionProvider']))
    frames, expected = [], []
    for frame in (image, cv2.flip(image, 1), cv2.rotate(image, cv2.ROTATE_90_CLOCKWISE)):
        blank = np.zeros_like(frame)
        for sample in (blank, frame, frame, frame, blank):
            hand = cpu.detect(sample)
            assert (hand is not None) == (sample is not blank)
            score, points = hand or (0., [0.] * 63)
            expected.append((score, points))
            frames.append(sample)
    return frames, expected


def image_sequence(directory):
    paths = sorted(p for p in directory.iterdir()
                   if p.suffix.lower() in ('.jpg', '.jpeg', '.png') and p.is_file())
    if not paths:
        raise ValueError(f'No JPG or PNG frames in {directory}')
    for path in paths:
        frame = cv2.imread(str(path))
        if frame is None:
            raise ValueError(f'Unreadable frame: {path}')
        yield frame


def check_expected(label, case, packets, results):
    present = [bool(p[1]) for p in packets]
    idle, track = ('none', False), ('track', True)
    if case == 'no-hand':
        if any(present):
            raise AssertionError(f'{label}: unexpected hand at frame {present.index(True)}')
        gestures.compare_results(label, results, [idle] * len(results))
    elif case == 'loss':
        hits = [i for i, detected in enumerate(present) if detected]
        if not any(b > a + 1 for a, b in zip(hits, hits[1:])):
            raise AssertionError(f'{label}: missing hand -> absent -> hand')
        gestures.compare_results(label, results, [track if p else idle for p in present])
    else:
        for i, result in enumerate(results):
            allowed = (idle, track, (case, True)) if present[i] else (idle,)
            if result not in allowed:
                raise AssertionError(f'{label} frame {i}: unexpected action/accepted {result}')
        count = results.count((case, True))
        if not count or (case != 'track' and count != 1):
            raise AssertionError(f'{label}: expected accepted {case}, got {count}')


def check_packets(label, packets, sizes, baseline):
    for i, (stamp, side, ratio, *points) in enumerate(packets):
        w, h = sizes[i]
        valid_hand = .5 <= abs(side) <= 1 if side else not any(points)
        if len(points) > 63:
            second = points[63]
            valid_hand &= .5 <= abs(second) <= 1 if second else not any(points[64:])
        if (stamp != gestures.stamp(i) or ratio != np.float32(w / h)
                or not np.isfinite(points).all() or not valid_hand):
            raise AssertionError(f'{label} frame {i}: invalid packet')
        # Keep coordinates out of failure logs.
        delta = np.abs(np.subtract(packets[i][1:], baseline[i][1:]))
        if delta.max() > .005:
            raise AssertionError(f'{label} frame {i}: packet differs from full/1 by {delta.max()}')


def check_public(label, packets, results, reference):
    error = 0
    expected = []
    for i, (signed, ref) in enumerate(reference):
        _, side, _, *points = packets[i]
        if signed:
            assert side * signed > 0 and abs(side) >= .70, (label, i)
            delta = np.subtract(points, ref).reshape(21, 3)
            error = max(error, np.max(np.abs(delta[:, :2])))
            expected.append(('track', True))
        else:
            assert not side, (label, i)
            expected.append(('none', False))
    assert error < .005, (label, error)
    assert packets[1][1] * packets[6][1] < 0, label
    gestures.compare_results(label, results, expected)
    return error


def compare(workers, probe, case, frames, reference=None, expected_presence=None):
    # Decode once. Every run starts a fresh tracker and workbench on identical input.
    data, sizes = BytesIO(), []
    for frame in frames:
        w, h = frame.shape[1::-1]
        if not (0 < w <= 4096 and 0 < h <= 4096):
            raise ValueError(f'Invalid replay dimensions: {w}x{h}')
        if case == 'loss' and sizes and sizes[-1] != (w, h):
            raise ValueError('Resolution changes reset the tracker; use fixed dimensions for loss')
        sizes.append((w, h))
        data.write(struct.pack('<II', w, h))
        data.write(frame.tobytes())
    payload = data.getvalue()
    baseline = None
    for kind, exe in workers:
        for threads in (1, 2):
            label = f'{case} {kind}/{threads}'
            pair = case in ('heart', 'public-pair')
            packet = gestures.PAIR if pair else vision.PACKET
            raw = run(exe, '--replay', payload, threads, pair=pair)
            if len(raw) != len(sizes) * packet.size:
                raise AssertionError(f'{label}: {len(raw)} bytes for {len(sizes)} frames')
            packets = list(packet.iter_unpack(raw))
            results = gestures.probe_results(probe, raw, near=case in ('pet', 'push'), pair=pair)
            if baseline is None:
                baseline, expected = packets, results
            else:
                gestures.compare_results(label, results, expected)
            check_packets(label, packets, sizes, baseline)
            if expected_presence is not None and [bool(p[1]) for p in packets] != expected_presence:
                raise AssertionError(f'{label}: unexpected detection or loss frame')
            detail = ''
            if case == 'public-pair':
                for p in packets[:2]:
                    assert p[1] * p[66] < 0 and abs(p[3] - p[67]) > .2
                assert not any(packets[2][3:]) and not packets[2][1]
                assert not any(action == 'heart' for action, _ in results)
            elif reference is not None:
                error = check_public(label, packets, results, reference)
                detail = f' max normalized XY difference vs Python ONNX: {error:.6f}'
            else:
                check_expected(label, case, packets, results)
            accepted = Counter(name for name, ok in results if ok)
            print(f'PASS model {label} frames: {len(packets)} accepted: {dict(accepted)}{detail}')


def late_pair(workers, image):
    # The second hand arrives late, drops out for two frames, then returns.
    both = np.hstack((image, cv2.flip(image, 1)))
    alone = both.copy()
    alone[:, image.shape[1]:] = 0
    clip = [alone] * 8 + [both] * 9 + [alone] * 2 + [both] * 3
    data = b''.join(struct.pack('<II', *f.shape[1::-1]) + f.tobytes() for f in clip)
    opts = ort.SessionOptions()
    opts.intra_op_num_threads = 1
    opts.graph_optimization_level = ort.GraphOptimizationLevel.ORT_ENABLE_EXTENDED
    cpu = vision.ZooTracker(workers[0][1].parent, lambda model: ort.InferenceSession(
        model, opts, providers=['CPUExecutionProvider']))
    searches = []
    locate = cpu.locate
    cpu.locate = lambda *args: searches.append(now) or locate(*args)
    expected = []
    for now, frame in enumerate(clip):
        expected.append(len(cpu.detect_pair(frame, gestures.stamp(now))))
    # Every sixth frame while one hand is alone, then on each frame after the loss.
    assert searches == [0, 6, 12, 18, 19], searches
    for kind, exe in workers:
        packets = list(gestures.PAIR.iter_unpack(run(exe, '--replay', data, pair=True)))
        seen = [bool(p[1]) + bool(p[66]) for p in packets]
        assert seen == expected == [1] * 12 + [2] * 5 + [1] * 2 + [2] * 3, (kind, seen, expected)
        print(f'PASS late second hand {kind}: {(12 - 8) * 67} ms to find, recovered on the first frame back')


def check(worker, image, reduced=None, probe=None, cases=()):
    if image is None:
        raise ValueError('Unreadable pointing image')
    probe = probe or worker.parent.parent / 'gesture_probe.exe'
    if not reduced:
        print('SKIP reduced worker: not supplied')
    workers = []
    full_hash = None
    for kind, exe in (('full', worker), ('reduced', reduced)):
        if not exe:
            continue
        digest = hashlib.sha256((exe.parent / 'onnxruntime.dll').read_bytes()).hexdigest()
        if kind == 'full':
            full_hash = digest
        elif digest == full_hash:
            print('SKIP reduced-build evidence: identical DLLs, testing second worker as repeat')
            kind = 'repeat'
        print(kind, exe, 'DLL SHA-256:', digest)
        workers.append((kind, exe))
    failures(worker)
    frames, reference = public_frames(worker, image)
    compare(workers, probe, 'public-pointing', frames, reference)
    blank = np.zeros_like(image)
    compare(workers, probe, 'loss', [image, image, blank, blank, image, image],
            expected_presence=[True, True, False, False, True, True])
    compare(workers, probe, 'no-hand', [blank] * 10)
    both = np.hstack((image, cv2.flip(image, 1)))
    compare(workers, probe, 'public-pair', [both, both, np.zeros_like(both)])
    late_pair(workers, image)
    for i, (case, directory) in enumerate(cases, 1):
        print(f'External frame sequence #{i}: {case} (source unverified)')
        compare(workers, probe, case, image_sequence(Path(directory)))
    for action in gestures.ACTIONS[1:]:
        if not any(case == action for case, _ in cases):
            print(f'SKIP {action} sequence: no external trial supplied')
    print('Built-ins use a static pointing image and blanks. No live or real-motion validation implied.')
    gestures.synthetic(probe)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('worker', type=Path)
    parser.add_argument('pointing_up')
    parser.add_argument('reduced', nargs='?', type=Path)
    parser.add_argument('--probe', type=Path, help='Shared gesture_probe.exe (default: beside full vision/)')
    names = (*gestures.ACTIONS[1:], 'loss', 'no-hand')
    parser.add_argument('--case', nargs=2, action='append', default=[], metavar=('ACTION', 'DIR'),
                        help='Repeat for labeled frame directories: ' + ', '.join(names))
    args = parser.parse_args()
    for name, _ in args.case:
        if name not in names:
            parser.error(f'Unknown case {name}, expected one of {names}')
    check(args.worker.resolve(), cv2.imread(args.pointing_up),
          args.reduced.resolve() if args.reduced else None,
          args.probe.resolve() if args.probe else None, args.case)

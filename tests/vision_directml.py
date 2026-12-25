"""Opt-in DirectML check with MediaPipe's public pointing_up.jpg. No device access."""
import os
from pathlib import Path
import sys
from unittest.mock import patch

import cv2
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import vision


def check(directory, image):
    task = directory / 'hand_landmarker.task'
    blank = np.zeros_like(image)
    os.environ['PAWCLOSER_VISION'] = 'auto'
    with vision.HandModel(task) as gpu, vision.cpu_model(task.read_bytes()) as cpu:
        assert gpu.backend == 'DirectML', 'DirectML is unavailable or fell back to CPU'
        stamp = 10000
        for frame in (image, cv2.flip(image, 1), cv2.rotate(image, cv2.ROTATE_90_CLOCKWISE)):
            # Lose and reacquire the hand, then exercise the tracked crop.
            for sample in (blank, frame, frame, frame):
                stamp += 67
                data, found = gpu.infer(sample, stamp)
                ref, detected = vision.infer(cpu, sample, stamp)
                assert gpu.backend == 'DirectML' and len(data) == 268
                assert found == detected == (sample is not blank)
                ms, side, aspect, *points = vision.PACKET.unpack(data)
                _, expected, ratio, *reference = vision.PACKET.unpack(ref)
                assert ms == stamp and aspect == ratio and np.isfinite(points).all()
                if found:
                    assert side * expected > 0 and abs(side) >= .70
                    delta = np.subtract(points, reference).reshape(21, 3)
                    assert np.max(np.abs(delta[:, :2])) < .05
                else:
                    assert not side and not any(points)
        with patch.object(gpu.gpu, 'detect', side_effect=RuntimeError('simulated device loss')):
            data, found = gpu.infer(blank, stamp + 67)
            assert gpu.backend == 'MediaPipe CPU' and not found and len(data) == 268
    with patch.object(vision, 'DirectML', side_effect=RuntimeError('simulated unsupported driver')):
        with vision.HandModel(task) as fallback:
            assert fallback.backend == 'MediaPipe CPU' and not fallback.infer(blank, stamp)[1]
    both = np.hstack((image, cv2.flip(image, 1)))
    with vision.HandModel(task, pair=True) as model:
        for backend in ('DirectML', 'MediaPipe CPU'):
            for frame in (both, both, np.zeros_like(both)):
                stamp += 67
                data, found = model.infer(frame, stamp)
                assert model.backend == backend and len(data) == 524
                first = vision.PACKET.unpack_from(data)
                second = vision.SECOND.unpack_from(data, 268)
                if frame is both:
                    assert found and first[1] * second[0] < 0
                    assert abs(first[3] - second[1]) > .2
                else:
                    assert not found and not any(second)
            if backend == 'DirectML':
                with patch.object(model.gpu, 'detect_pair', side_effect=RuntimeError('device loss')):
                    stamp += 67
                    assert len(model.infer(blank, stamp)[0]) == 524
    print('DirectML detection, tracking, packet and CPU fallback checks passed')


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit('Usage: vision_directml.py <vision directory> <pointing_up.jpg>')
    check(Path(sys.argv[1]), cv2.imread(sys.argv[2]))

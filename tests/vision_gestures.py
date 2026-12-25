"""Offline gesture_probe checks. Synthetic packets bypass both ONNX models."""
import argparse
import json
from pathlib import Path
import struct
import subprocess


# src/gestures.hpp: Gesture, HandFrame. Match tools/vision_worker.cpp: replay.
ACTIONS = ('none', 'beckon', 'track', 'five', 'pet', 'push',
           'wave', 'pinch', 'thumbs_up', 'peace', 'fist', 'heart', 'pounce')
PACKET = struct.Struct('<Q65f')
PAIR = struct.Struct('<Q129f')


def stamp(index):
    return 10000 + 67 * index


def probe_results(probe, data, near=False, pair=False):
    packet = PAIR if pair else PACKET
    if not data or len(data) % packet.size:
        raise ValueError(f'Expected complete {packet.size}-byte hand packets')
    output = subprocess.run([probe, '1', str(int(near)), *(['--pair'] if pair else [])], input=data, capture_output=True,
                            timeout=10, check=True)
    lines = output.stdout.splitlines()
    if len(lines) != len(data) // packet.size:
        raise AssertionError(f'Expected {len(data) // packet.size} probe results, got {len(lines)}')
    results = []
    for i, line in enumerate(lines):
        row = json.loads(line)
        action, accepted = row['action'], row['accepted']
        if (type(action) is not int or not 0 <= action < len(ACTIONS)
                or type(accepted) not in (int, bool) or accepted not in (0, 1)):
            raise ValueError(f'Invalid probe result at frame {i}')
        results.append((ACTIONS[action], bool(accepted)))
    return results


def followed(present):
    """Pointing frames 67 ms apart that count as tracking, after 300 ms of it."""
    run, out = 0, []
    for seen in present:
        run = run + 1 if seen else 0
        out.append(('track', True) if run > 5 else ('none', False))
    return out


def compare_results(label, results, expected):
    if len(results) != len(expected):
        raise AssertionError(f'{label}: {len(results)} results, expected {len(expected)}')
    for i, (actual, wanted) in enumerate(zip(results, expected)):
        if actual != wanted:
            raise AssertionError(f'{label} frame {i} ({stamp(i)} ms): action/accepted '
                                 f'{actual}, expected {wanted}')


def hand(shape, side, x=.4, width=.15):
    # Geometry from tests/gestures.cpp: hand. Base fixtures leave the thumb unset.
    def place(a, b, z=0):
        if shape == 'down':
            return x + a * width * side, .32 - z * width, b * width
        return x + a * width * side, .50 + b * width, z * width

    if shape == 'absent':
        return (0., 1., *([0.] * 63))
    points = [*place(0, .5), *([0.] * 12)]
    for i in range(4):
        lane = .5 - i / 3
        bent = shape == 'curl' or (shape == 'point' and i > 0)
        points.extend(place(lane, -.5))
        points.extend(place(lane, -.92))
        points.extend(place(lane, -.86, -.21) if bent else place(lane, -1.18))
        points.extend(place(lane, -.51, -.28) if bent else place(lane, -1.45))
    return (.95 * side, 1., *points)


def synthetic(probe):
    idle, track = ('none', False), ('track', True)  # tracking comes last
    for side in (-1, 1):
        point, curl, opened, absent = (hand(s, side) for s in ('point', 'curl', 'open', 'absent'))

        def check(name, frames, expected, near=False):
            data = b''.join(PACKET.pack(stamp(i), *frame) for i, frame in enumerate(frames))
            compare_results(f'synthetic {name} side={side}', probe_results(probe, data, near), expected)

        check('track', [hand('point', side, .3 + .01 * i) for i in range(8)], [idle] * 5 + [track] * 3)
        cycle = [point, point, curl, curl]
        check('beckon', cycle * 2 + [point], [idle] * 8 + [('beckon', True)])
        check('five', [opened] * 12, [idle] * 8 + [('five', True)] + [idle] * 3)
        # With 67 ms samples, cross the reversal threshold at 402 ms, not 335 ms.
        stroke = [hand('down', side, .59 - .04 * abs(i - 3)) for i in range(7)]
        check('pet', stroke, [idle] * 6 + [('pet', True)], near=True)
        check('pet at desk', stroke, [idle] * 7)
        push = [hand('open', side, width=.15 + .015 * i) for i in range(5)]
        for near in (True, False):
            check(f'push near={near}', push, [idle] * 3 + [('push', near), idle], near)
        check('no-hand', [absent] * 12, [idle] * 12)
        # Carry a call over a missing sample, but never over a lasting loss.
        for lost, last in ((1, ('beckon', True)), (4, idle)):
            check(f'loss {lost}', cycle + [absent] * lost + cycle + [point],
                  [idle] * (8 + lost) + [last])
        def actions(frames, paired=False):
            packet = PAIR if paired else PACKET
            data = b''.join(packet.pack(stamp(i), *frame) for i, frame in enumerate(frames))
            return [name for name, _ in probe_results(probe, data, pair=paired)
                    if name not in ('none', 'track')]

        def joint(frame, index, xyz):
            start = 2 + index * 3
            frame[start:start + 3] = xyz

        peace = list(point)
        peace[29:41] = opened[29:41]
        assert not actions([peace] * 16)  # parallel fingers
        joint(peace, 8, (.4 + side * .13, .28, 0))
        pinch = peace.copy()
        for j, y in enumerate((.41, .36, .30), 2):
            joint(pinch, j, (.4 + side * .13, y, 0))
        up = list(curl)
        for j, y in enumerate((.51, .42, .34), 2):
            joint(up, j, (.4 + side * .1, y, 0))
        for frame, name in ((peace, 'peace'), (pinch, 'pinch'), (up, 'thumbs_up'), (curl, 'fist')):
            assert actions([frame] * 30) == [name], name
        assert actions([pinch] * 4 + [absent] + [peace] * 7) == ['pinch']
        assert actions([pinch] * 4 + [point] * 14 + [pinch] * 4) == ['pinch', 'pinch']
        for shape, name in (('point', 'pounce'), ('open', 'wave')):
            frames = [hand(shape, side, .4 + .08 * i) for i in (0, 1, 2, 1, 0)]
            assert actions(frames) == [name]
            assert not actions(frames[:3] + [absent] * 4 + frames[3:])
        assert not actions([hand('point', side, .4 + .02 * abs(i - 10)) for i in range(21)])

        first = list(hand('open', side, .5 - .15 * side))
        other = list(hand('open', -side, .5 + .15 * side))
        for frame in (first, other):
            joint(frame, 4, (.5, .5, 0))
            joint(frame, 8, (.5, .36, 0))

        def pair(second, confidence):
            return first + [confidence] + second[2:]

        valid = pair(other, other[0])
        assert actions([valid] * 30, True) == ['heart']
        shifted = valid.copy()
        for j in (4, 8):
            shifted[2 + 3*j] += .075
            shifted[66 + 3*j] += .075
        assert not actions([valid, shifted] * 7, True)
        for confidence in (0., first[0], -.45 * side, float('nan')):
            bad = pair(other, confidence)
            assert not actions([valid] * 5 + [bad] + [valid] * 5, True)
        for x in (.65, float('nan')):
            broken = other.copy()
            joint(broken, 8, (x, .36, 0))
            assert 'heart' not in actions([pair(broken, other[0])] * 15, True)
    print('PASS synthetic landmarks -> gesture_probe only (no model inference):',
          *ACTIONS[1:], 'both hands, loss, no-hand, desk/near acceptance')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('probe', type=Path)
    synthetic(parser.parse_args().probe.resolve())

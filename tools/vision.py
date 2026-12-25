"""Optional PawCloser worker. stdout is a private binary pipe, never a log."""
import ctypes
import hashlib
import os
from pathlib import Path
import struct
import sys
import threading

import cv2
import numpy as np

MODEL = "fbc2a30080c3c557093b5ddfc334698132eb341044ccee322ccf8bcf3607cde1"
PACKET = struct.Struct("<Q65f")
PALM = 'palm_detection_mediapipe_2023feb.onnx'
HAND = 'handpose_estimation_mediapipe_2023feb.onnx'
DETECTION, PRESENCE = .65, .40


def verified(path, digest):
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f'Unexpected model: {path.name}')
    return data


def cpu_model(model, pair=False):
    import mediapipe as mp
    v = mp.tasks.vision
    options = v.HandLandmarkerOptions(
        base_options=mp.tasks.BaseOptions(model_asset_buffer=model),
        running_mode=v.RunningMode.VIDEO, num_hands=2 if pair else 1,
        # Retain a partially occluded hand through a curl. Keep acquisition stricter.
        min_hand_detection_confidence=DETECTION, min_hand_presence_confidence=PRESENCE,
        min_tracking_confidence=.6)
    return v.HandLandmarker.create_from_options(options)


SECOND = struct.Struct("<64f")


def encode(hands, stamp, aspect, pair):
    empty = (0., [0.] * 63)
    score, points = hands[0] if hands else empty
    data = PACKET.pack(stamp, score, aspect, *points)
    if pair:
        score, points = hands[1] if len(hands) > 1 else empty
        data += SECOND.pack(score, *points)
    return data


def packet(result, stamp, aspect, pair=False):
    hands = []
    for i, landmarks in enumerate(result.hand_landmarks[:2 if pair else 1]):
        hand = result.handedness[i][0]
        score = hand.score if hand.category_name == "Right" else -hand.score
        hands.append((score, [c for p in landmarks for c in (p.x, p.y, p.z)]))
    return encode(hands, stamp, aspect, pair)


def infer(model, frame, stamp, pair=False):
    import mediapipe as mp
    rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
    result = model.detect_for_video(mp.Image(image_format=mp.ImageFormat.SRGB, data=rgb), stamp)
    return packet(result, stamp, frame.shape[1] / frame.shape[0], pair), bool(result.hand_landmarks)


def rotation(direction):
    # Map an upright crop back to the frame, with the fingers pointing up in the crop.
    length = np.linalg.norm(direction)
    if not np.isfinite(length) or length == 0:
        raise ValueError('Invalid hand direction')
    x, y = direction / length
    return np.array([[-y, -x], [x, -y]])


def tensor(image):
    return image[None, :, :, ::-1].astype(np.float32, order='C') / 255


class ZooTracker:
    def __init__(self, directory, session):
        palm = verified(directory / PALM, '78ff51c38496b7fc8b8ebdb6cc8c1abb02fa6c38427c6848254cdaba57fcce7c')
        hand = verified(directory / HAND, 'db0898ae717b76b075d9bf563af315b29562e11f8df5027a1ef07b02bef6d81c')
        self.palm, self.hand = session(palm), session(hand)
        self.roi = None
        self.pair_rois = []
        self.next_search, self.last_pair = 0, float('-inf')
        # MediaPipe palm SSD has two anchors per stride-8 cell and six per stride-16 cell.
        self.anchors = np.array([((x + .5) / n, (y + .5) / n)
                                 for n, count in ((24, 2), (12, 6))
                                 for y in range(n) for x in range(n) for _ in range(count)])

    def locate(self, frame, pair=False):
        h, w = frame.shape[:2]
        side = max(h, w)
        pad = (side - np.array([w, h])) / 2
        scale = 192 / side
        square = cv2.warpAffine(frame, np.array([[1, 0, pad[0]], [0, 1, pad[1]]]) * scale, (192, 192))
        boxes, logits = self.palm.run(None, {'input_1': tensor(square)})
        scores = 1 / (1 + np.exp(-logits[0, :, 0].clip(-80, 80)))
        keep = scores >= DETECTION
        if not keep.any():
            return [] if pair else None
        det = boxes[0, keep].reshape(-1, 9, 2) / scale
        origin = self.anchors[keep] * side - pad
        det[:, 0] += origin
        det[:, 2:] += origin[:, None]
        weights = scores[keep]
        rois = []
        while len(weights) and len(rois) < (2 if pair else 1):
            best = weights.argmax()
            lo, hi = det[:, 0] - det[:, 1] / 2, det[:, 0] + det[:, 1] / 2
            overlap = (np.minimum(hi, hi[best]) - np.maximum(lo, lo[best])).clip(0).prod(axis=1)
            areas = det[:, 1].prod(axis=1)
            same = overlap > .3 * (areas + areas[best] - overlap)
            palm = np.average(det[same], weights=weights[same], axis=0)
            axes = rotation(palm[4] - palm[2])
            rois.append((palm[0] - axes[:, 1] * palm[1, 1] * .5, max(palm[1]) * 2.6, axes))
            det, weights = det[~same], weights[~same]
        return rois if pair else rois[0]

    # Same schedule as src/vision_tracker.hpp: PairSearch.
    SEARCH, RECOVER = 400, 250

    def detect_pair(self, frame, stamp):
        rois = self.pair_rois
        if not rois or len(rois) < 2 and (stamp >= self.next_search or stamp - self.last_pair <= self.RECOVER):
            self.next_search = stamp + self.SEARCH
            candidates = self.locate(frame, True)
            if len(candidates) > len(rois):
                rois = candidates
        self.pair_rois = []
        hands = []
        for self.roi in rois:
            result = self.detect(frame)
            if result:
                hands.append(result)
                self.pair_rois.append(self.roi)
        self.roi = None
        if len(hands) == 2:
            self.last_pair = stamp
        return hands

    def detect(self, frame):
        roi = self.roi or self.locate(frame)
        if roi is None:
            return None
        center, side, axes = roi
        transform = np.column_stack((axes * (side / 224), center - axes.sum(axis=1) * (side / 2)))
        crop = cv2.warpAffine(frame, transform, (224, 224), flags=cv2.INTER_LINEAR | cv2.WARP_INVERSE_MAP,
                              borderMode=cv2.BORDER_REPLICATE)
        raw, presence, right, _ = self.hand.run(None, {'input_1': tensor(crop)})
        if not (np.isfinite(raw).all() and 0 <= presence.item() <= 1 and 0 <= right.item() <= 1):
            raise ValueError('Invalid DirectML hand prediction')
        if presence.item() < PRESENCE:
            self.roi = None
            return None
        points = raw.reshape(21, 3) * (side / 224)
        xy = points[:, :2]
        xy[:] = (xy - side / 2) @ axes.T + center
        # Reuse the palm and proximal joints for the next crop, even as fingers curl.
        axes = rotation((xy[5] + 2 * xy[9] + xy[13]) / 4 - xy[0])
        local = xy[[0, 1, 2, 3, 5, 6, 9, 10, 13, 14, 17, 18]] @ axes
        lo, hi = local.min(axis=0), local.max(axis=0)
        self.roi = ((lo + (hi - lo) * [.5, .4]) @ axes.T, 2 * max(hi - lo), axes)
        h, w = frame.shape[:2]
        # MediaPipe normalizes landmark depth by the input width times 0.4.
        points /= [w, h, w * .4]
        p = right.item()
        return (p if p >= .5 else p - 1), points.ravel()


class DirectML(ZooTracker):
    def __init__(self, directory):
        import onnxruntime as ort
        ort.disable_telemetry_events()
        if 'DmlExecutionProvider' not in ort.get_available_providers():
            raise RuntimeError('DirectML unavailable')
        opts = ort.SessionOptions()
        opts.enable_mem_pattern = False
        opts.execution_mode = ort.ExecutionMode.ORT_SEQUENTIAL
        opts.intra_op_num_threads = 1
        opts.add_session_config_entry('session.disable_cpu_ep_fallback', '1')
        providers = [('DmlExecutionProvider', {'device_filter': 'gpu', 'performance_preference': 'minimum_power'})]
        # ORT's own fallback prints to stdout, which is reserved for binary packets.
        super().__init__(directory, lambda data: ort.InferenceSession(data, opts, providers=providers, enable_fallback=0))


class HandModel:
    def __init__(self, path, pair=False):
        self.pair = pair
        self.task = verified(path, MODEL)
        self.gpu = self.cpu = None
        if os.getenv('PAWCLOSER_VISION') != 'cpu' and (path.parent / PALM).is_file():
            try:
                self.gpu = DirectML(path.parent)
            except Exception as exc:
                print('DirectML initialization failed:', exc, file=sys.stderr)
        if self.gpu is None:
            self.cpu = cpu_model(self.task, self.pair)

    @property
    def backend(self):
        return 'DirectML' if self.gpu else 'MediaPipe CPU'

    def __enter__(self):
        return self

    def __exit__(self, *args):
        self.gpu = None
        if self.cpu:
            self.cpu.close()

    def infer(self, frame, stamp):
        if self.gpu:
            try:
                if self.pair:
                    hands = self.gpu.detect_pair(frame, stamp)
                    return encode(hands, stamp, frame.shape[1] / frame.shape[0], True), bool(hands)
                result = self.gpu.detect(frame)
                score, points = result or (0., [0.] * 63)
                return PACKET.pack(stamp, score, frame.shape[1] / frame.shape[0], *points), result is not None
            except Exception as exc:
                print('DirectML inference failed:', exc, file=sys.stderr)
                self.gpu = None
            self.cpu = cpu_model(self.task, self.pair)
        return infer(self.cpu, frame, stamp, self.pair)


# Same schedule as src/vision_tracker.hpp: Sampling.
def next_sample(stamp, found, active_until):
    if found:
        active_until = stamp + 900
    return active_until, stamp + (20 if stamp < active_until else 250)


def open_camera(device):
    camera = cv2.VideoCapture(int(device), cv2.CAP_MSMF)
    if camera.isOpened():
        camera.set(cv2.CAP_PROP_FRAME_WIDTH, 640)
        camera.set(cv2.CAP_PROP_FRAME_HEIGHT, 480)
        camera.set(cv2.CAP_PROP_FPS, 30)
    return camera


def run(device, pair=False):
    tick = ctypes.windll.kernel32.GetTickCount64
    tick.restype = ctypes.c_ulonglong
    with HandModel(Path(__file__).with_name("hand_landmarker.task"), pair) as model:
        def detect(frame, stamp):
            data, found = model.infer(frame, stamp)
            sys.stdout.buffer.write(data)
            sys.stdout.buffer.flush()
            return found

        if device == "--check":  # No device access, including enumeration.
            found = detect(np.zeros((480, 640, 3), dtype=np.uint8), tick())
            print(model.backend, file=sys.stderr)
            return int(found)

        latest = None
        ready = threading.Condition()

        def capture():
            nonlocal latest
            camera = open_camera(device)
            try:
                if not camera.isOpened():
                    return
                while True:
                    ok, frame = camera.read()
                    if not ok:
                        return
                    with ready:
                        latest = tick(), frame
                        ready.notify()
            finally:
                camera.release()
                os._exit(3)  # Revoke even if inference is stuck.

        threading.Thread(target=capture, daemon=True).start()
        active_until = due = 0
        while True:
            with ready:
                ready.wait_for(lambda: latest is not None and latest[0] >= due)
                stamp, frame = latest
                latest = None
            active_until, due = next_sample(stamp, detect(frame, stamp), active_until)
            del frame


if __name__ == "__main__":
    args = sys.argv[1:]
    pair = "--pair" in args
    if pair:
        args.remove("--pair")
    if len(args) != 1 or args[0] not in ("--check", "0", "1", "2", "3"):
        sys.exit(1)
    sys.exit(run(args[0], pair))

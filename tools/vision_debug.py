"""Local development viewer. No camera access until the page requests a stream."""
import argparse
import base64
from contextlib import ExitStack
from concurrent.futures import ThreadPoolExecutor, TimeoutError as WorkerTimeout
import hashlib
import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import struct
import subprocess
import threading
import time
import webbrowser

import cv2
import numpy as np
import vision
import vision_models

ROOT = Path(__file__).resolve().parents[1]
PAGE = Path(__file__).with_name('vision_debug.html')


class NativeModel:
    """Feed the native detector via its pipe. The viewer owns capture and timing."""
    def __init__(self, directory, pair=False):
        self.worker = directory / 'vision_worker.exe'
        self.pair = pair
        self.size = vision.PACKET.size + (vision.SECOND.size if pair else 0)
        fingerprint = hashlib.sha256((directory / 'onnxruntime.dll').read_bytes()).hexdigest()[:12]
        threads = os.environ.get('PAWCLOSER_VISION_THREADS') or '2'
        if threads not in ('1', '2'):
            raise RuntimeError('原生推理线程数只能为 1 或 2。')
        self.backend = f'原生 CPU · {threads} 线程 · DLL {fingerprint}'

    def __enter__(self):
        command = [self.worker, '--replay']
        if self.pair:
            command.append('--pair')
        self.process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.pool = ThreadPoolExecutor(1)
        try:
            # Load and validate both pinned models before opening the camera.
            self.infer(np.zeros((480, 640, 3), dtype=np.uint8), 1, timeout=15)
        except BaseException:
            self.close()
            raise
        return self

    def exchange(self, image):
        h, w, channels = image.shape
        if channels != 3 or image.dtype != np.uint8 or not (0 < w <= 4096 and 0 < h <= 4096):
            raise ValueError('Invalid BGR frame')
        self.process.stdin.write(struct.pack('<II', w, h))
        self.process.stdin.write(image.tobytes())
        self.process.stdin.flush()
        return self.process.stdout.read(self.size)

    def infer(self, image, stamp, timeout=2.5):
        try:
            data = self.pool.submit(self.exchange, image).result(timeout)
        except (WorkerTimeout, OSError) as exc:
            raise RuntimeError('原生视觉进程未响应，请检查运行库和模型。') from exc
        if len(data) != self.size:
            raise RuntimeError('原生视觉进程意外停止。')
        # --replay generates 67 ms timestamps. Use the viewer's actual sample clock.
        packet = struct.pack('<Q', stamp) + data[8:]
        return packet, bool(struct.unpack_from('<f', packet, 8)[0])

    def close(self):
        self.process.kill()
        self.pool.shutdown()
        self.process.wait()
        self.process.stdout.close()
        self.process.stdin.close()

    def __exit__(self, *args):
        self.close()


def available(options):
    """Model choices of the page, best comparison last."""
    folder = options.bin / 'vision'
    names = ['pet']
    if (folder / 'hand_landmarker.task').is_file():
        names += ['lite'] * vision_models.lite_available(folder) + ['full']
    return names + ['compare'] * (len(names) > 1)


class Recognizer:
    """One model with its own gesture rules and simulated workbench."""
    def __init__(self, options, name, sensitivity, near):
        folder = options.bin / 'vision'
        native = options.native_dir or folder
        self.pair = options.pair
        if name != 'pet':
            self.model = vision_models.TaskModel(folder, name == 'lite', options.pair)
        elif (native / 'vision_worker.exe').is_file():
            self.model = NativeModel(native, options.pair)
        else:
            self.model = vision.HandModel(folder / 'hand_landmarker.task', pair=options.pair)
        self.name = name
        command = [str(options.bin / 'gesture_probe.exe'), str(sensitivity), str(int(near))]
        self.command = command + ['--pair'] * options.pair

    def __enter__(self):
        self.model.__enter__()
        try:
            self.probe = subprocess.Popen(self.command, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        except BaseException:
            self.model.__exit__(None, None, None)
            raise
        return self

    def __exit__(self, *args):
        self.probe.stdin.close()
        self.probe.wait()
        self.probe.stdout.close()
        self.model.__exit__(*args)

    def __call__(self, image, stamp):
        before = time.perf_counter()
        data, found = self.model.infer(image, stamp)
        elapsed = round((time.perf_counter() - before) * 1000, 1)
        self.probe.stdin.write(data)
        self.probe.stdin.flush()
        state = json.loads(self.probe.stdout.readline())
        _, score, _, *points = vision.PACKET.unpack_from(data)
        second = []
        if self.pair:
            other_score, *other = vision.SECOND.unpack_from(data, vision.PACKET.size)
            if other_score:
                second = other
        return dict(state, model=self.name, backend=self.model.backend, inference=elapsed, score=score,
                    points=points if found else [], second=second)


def samples(options, replay, sensitivity, near, choice='pet'):
    names = [n for n in available(options) if n != 'compare'] if choice == 'compare' else [choice]
    with ExitStack() as stack:
        # Load every model before opening the camera.
        recognizers = [stack.enter_context(Recognizer(options, n, sensitivity, near)) for n in names]
        pool = stack.enter_context(ThreadPoolExecutor(len(recognizers)))
        camera = cv2.VideoCapture(str(options.replay)) if replay else vision.open_camera(options.device)
        stack.callback(camera.release)
        fps = camera.get(cv2.CAP_PROP_FPS) or 30
        start = time.monotonic()
        active = due = n = sequence = 0
        while True:
            ok, image = camera.read()
            if not ok:
                if replay and n:
                    return
                raise RuntimeError('无法读取视频。请先停止桌宠摄像头，检查设备和相机权限。')
            ms = round(n * 1000 / fps) if replay else round((time.monotonic() - start) * 1000)
            n += 1
            if ms < due:
                continue
            if replay:
                time.sleep(max(0, start + ms / 1000 - time.monotonic()))
            # Every model sees the same frame at the same time stamp.
            results = list(pool.map(lambda r: r(image, 10000 + ms), recognizers))
            active, due = vision.next_sample(ms, any(r['points'] for r in results), active)
            ok, jpeg = cv2.imencode('.jpg', image, [cv2.IMWRITE_JPEG_QUALITY, 82])
            if not ok:
                raise RuntimeError('预览编码失败')
            yield dict(results[0], ms=ms, source='replay' if replay else 'live', pair=options.pair,
                       sequence=sequence, interval=due-ms, models=results if len(results) > 1 else [],
                       image=base64.b64encode(jpeg).decode('ascii'))
            sequence += 1


class Viewer(BaseHTTPRequestHandler):
    # Only this loopback page may start a stream. Never serve arbitrary files.
    def allowed(self):
        return self.headers.get('Host') == self.server.host

    def headers_for(self, kind):
        self.send_response(200)
        self.send_header('Content-Type', kind)
        self.send_header('Cache-Control', 'no-store')
        self.send_header('Content-Security-Policy', "default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; img-src data:; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'")
        self.end_headers()

    def do_GET(self):
        if not self.allowed() or self.path != '/':
            return self.send_error(404)
        self.headers_for('text/html; charset=utf-8')
        page = PAGE.read_text(encoding='utf-8')
        if self.server.options.replay:
            page = page.replace('value="replay" disabled', 'value="replay"')
        for name in available(self.server.options):
            page = page.replace(f'value="{name}" disabled', f'value="{name}"')
        self.wfile.write(page.encode('utf-8'))

    def do_POST(self):
        if (not self.allowed() or self.path not in ('/stream', '/quit') or
                self.headers.get('Origin') != 'http://' + self.server.host or
                self.headers.get('X-PawCloser') != 'preview'):
            return self.send_error(403)
        if self.path == '/quit':
            self.send_response(204)
            self.end_headers()
            self.server.shutdown()
            return
        options = self.server.options
        try:
            size = int(self.headers['Content-Length'])
            if not 0 < size < 256:
                raise ValueError()
            body = json.loads(self.rfile.read(size))
            replay = body['source'] == 'replay'
            sensitivity = int(body['sensitivity'])
            near = body['near'] is True
            choice = body['model']
            if choice not in available(options):
                raise ValueError()
            if sensitivity not in (0, 1, 2) or (replay and not options.replay) or body['source'] not in ('replay', 'live'):
                raise ValueError()
        except (ValueError, KeyError, TypeError):
            return self.send_error(400)
        if not self.server.capture.acquire(timeout=1):
            return self.send_error(409)
        try:
            self.connection.settimeout(3)
            self.headers_for('application/x-ndjson')
            def push(row):
                self.wfile.write(json.dumps(row, allow_nan=False).encode('utf-8') + b'\n')
            try:
                for sample in samples(options, replay, sensitivity, near, choice):
                    push(sample)
            except (ConnectionError, TimeoutError):
                pass
            except (OSError, ValueError, RuntimeError, cv2.error) as exc:
                push({'error': str(exc) if type(exc) is RuntimeError else '无法启动识别。请检查视觉包和 gesture_probe。'})
        finally:
            self.server.capture.release()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bin', type=Path, default=ROOT / 'build')
    parser.add_argument('--device', type=int, choices=range(4), default=0)
    parser.add_argument('--native-dir', type=Path, help='Use a local native vision package for inference')
    parser.add_argument('--replay', type=Path, help='Optional local video for offline comparison')
    parser.add_argument('--pair', action='store_true', help='Two hands for heart trials')
    parser.add_argument('--port', type=int, default=0)
    parser.add_argument('--no-browser', action='store_true')
    options = parser.parse_args()
    options.bin = options.bin.resolve()
    if options.native_dir:
        options.native_dir = options.native_dir.resolve()
        if not (options.native_dir / 'vision_worker.exe').is_file():
            parser.error('Native vision worker missing.')
    if not (options.bin / 'gesture_probe.exe').is_file():
        parser.error('Build the gesture_probe target first.')
    if options.replay and not options.replay.is_file():
        parser.error('Replay file missing.')
    with ThreadingHTTPServer(('127.0.0.1', options.port), Viewer) as app:
        app.options = options
        app.capture = threading.Lock()
        app.host = '127.0.0.1:' + str(app.server_port)
        url = 'http://' + app.host + '/'
        print(url, flush=True)
        if not options.no_browser:
            webbrowser.open(url)
        try:
            app.serve_forever()
        except KeyboardInterrupt:
            pass

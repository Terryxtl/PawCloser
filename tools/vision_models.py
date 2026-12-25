"""MediaPipe hand models for the debugging page. Only Lite and Full exist, there is no Heavy.

The official task bundle holds Full. Lite is published as bare TFLite files with the
same inputs and outputs but no metadata, which the task API needs for normalization.
"""
import io
import zipfile

import vision

LITE = {
    'hand_detector.tflite': ('palm_detection_lite.tflite',
                             'e9a4aaddf90dda56a87235303cf00e4c2d3fb28725f68fd88772997dac905c18'),
    'hand_landmarks_detector.tflite': ('hand_landmark_lite.tflite',
                                       'd7fde8ac11f8ce03f8663775bfc323f4fc9f2a38062b4f4efa142874ef5b2a48'),
}
METADATA = b'TFLITE_METADATA'


def with_metadata(lite, full):
    """Copy the metadata of a model onto another with the same signature."""
    import flatbuffers
    from mediapipe.tasks.metadata import schema_py_generated as schema

    def parse(data):
        return schema.ModelT.InitFromObj(schema.Model.GetRootAsModel(data, 0))

    def signature(model):
        graph = model.subgraphs[0]
        return [(graph.tensors[i].name, list(graph.tensors[i].shape), graph.tensors[i].type)
                for i in (*graph.inputs, *graph.outputs)]

    source, target = parse(full), parse(lite)
    if signature(source) != signature(target):
        raise ValueError('Hand models differ in inputs or outputs')
    entry = next(m for m in source.metadata if m.name == METADATA)
    target.metadata = [m for m in target.metadata or [] if m.name != METADATA]
    target.buffers.append(source.buffers[entry.buffer])
    entry.buffer = len(target.buffers) - 1
    target.metadata.append(entry)
    builder = flatbuffers.Builder(len(lite) + 4096)
    builder.Finish(target.Pack(builder), b'TFL3')
    return bytes(builder.Output())


def lite_available(directory):
    return all((directory / name).is_file() for name, _ in LITE.values())


def task(directory, lite=False):
    full = vision.verified(directory / 'hand_landmarker.task', vision.MODEL)
    if not lite:
        return full
    out = io.BytesIO()
    with zipfile.ZipFile(io.BytesIO(full)) as source, zipfile.ZipFile(out, 'w', zipfile.ZIP_STORED) as target:
        for part, (name, digest) in LITE.items():
            target.writestr(part, with_metadata(vision.verified(directory / name, digest), source.read(part)))
    return out.getvalue()


class TaskModel:
    def __init__(self, directory, lite=False, pair=False):
        self.pair = pair
        self.backend = f'MediaPipe {"Lite" if lite else "Full"}'
        self.model = vision.cpu_model(task(directory, lite), pair)

    def __enter__(self):
        return self

    def __exit__(self, *args):
        self.model.close()

    def infer(self, image, stamp):
        return vision.infer(self.model, image, stamp, self.pair)

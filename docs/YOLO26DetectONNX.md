# YOLO26DetectONNX Setup

`w_YOLO26DetectONNX` runs Ultralytics YOLO26 detection ONNX models with ONNX Runtime for inference and OpenCV for image preprocessing and NMS fallback. It supports the default YOLO26 end-to-end output `(N, 300, 6)` and the traditional one-to-many export output `(N, nc + 4, predictions)`.

## Dependencies

From the repository root, install the [OpenCV prerequisites](opencv.md)
and the tools to download ONNX Runtime.

```bash
./okApt.sh --opencv --onnxruntime
```

OpenKAI fetches OpenCV from Git. ONNX Runtime uses a separate Linux binary
release. If its C++ headers and library are already installed, skip this
download. Otherwise, extract the archive locally.

```bash
ORT_ARCH=x64  # Use aarch64 on 64-bit Raspberry Pi OS or Ubuntu ARM64.
archive="onnxruntime-linux-${ORT_ARCH}-1.26.0.tgz"
mkdir -p 3rdparty/onnxruntime
wget "https://github.com/microsoft/onnxruntime/releases/download/v1.26.0/$archive" \
    -O "3rdparty/$archive"
tar -xzf "3rdparty/$archive" -C 3rdparty/onnxruntime --strip-components=1
```

## Build OpenKAI

Enable OpenCV, detectors, vision, and ONNX Runtime.

```bash
cmake -S . -B build -DBUILD_EXECUTABLE=ON \
  -DUSE_OPENCV=ON -DUSE_ONNXRUNTIME=ON \
  -DWITH_DETECTOR=ON -DWITH_VISION=ON
cmake --build build --parallel 4
```

## Export A YOLO26 ONNX Model

Download one of the COCO detection `.pt` weights:

```bash
mkdir -p ~/dev/models
cd ~/dev/models

wget https://github.com/ultralytics/assets/releases/download/v8.4.0/yolo26n.pt
wget https://github.com/ultralytics/assets/releases/download/v8.4.0/yolo26s.pt
wget https://github.com/ultralytics/assets/releases/download/v8.4.0/yolo26m.pt
wget https://github.com/ultralytics/assets/releases/download/v8.4.0/yolo26l.pt
wget https://github.com/ultralytics/assets/releases/download/v8.4.0/yolo26x.pt
```

For Raspberry Pi, start with `yolo26n.pt` or `yolo26s.pt`.

```bash
sudo apt install -y python3-full python3-venv

python3 -m venv ~/venv/ultralytics
source ~/venv/ultralytics/bin/activate
python3 -m pip install -U pip
python3 -m pip install -U ultralytics

python3 - <<'PY'
from ultralytics import YOLO
model = YOLO("/home/kai/dev/models/yolo26n.pt")
model.export(format="onnx", imgsz=640)
PY
```

Ubuntu 24.04 and newer protect the system Python environment. If `pip install` shows `externally-managed-environment`, use the virtual environment commands above instead of `--break-system-packages`.

The default YOLO26 export uses end-to-end detection, so `w_YOLO26DetectONNX` filters detections by `confidence` and does not run external NMS. If you export with `end2end=False`, `w_YOLO26DetectONNX` will parse the traditional output and apply OpenCV NMS using `score` and `nms`.

## Config Example

Declare `camRGB` as `{ "type": "dataObject", "class": "d_RGBFrame" }` and set the
camera's `d_RGBFrameOut` output to `camRGB`. Declare a `d_BBoxStream` DataObject for
`d_BBoxStreamOut`; consumers such as `w_APMavFollow` read it through `d_BBoxStreamIn`.
The detector keeps a local image copy while inference runs and appends detected
objects to the stream's bounded history. Empty results preserve existing history;
consumers filter each object's timestamp to discard stale targets. Boxes use
pixel coordinates and capture timestamps. Container dimensions are separate
stream metadata and assume a consistent image source for the retained history;
see [DataObject interfaces](DataStreamGeometry.md#bounding-box-and-target-streams).

```json
{
  "camRGB": { "type": "dataObject", "class": "d_RGBFrame" },
  "detections": { "type": "dataObject", "class": "d_BBoxStream" },
  "YOLO26detectONNX": {
    "class": "w_YOLO26DetectONNX",
    "bON": true,
    "thread": { "fps": 30 },
    "bLog": true,
    "d_RGBFrameIn": "camRGB",
    "d_BBoxStreamOut": "detections",
    "fModel": "/home/kai/dev/models/yolo26n.onnx",
    "confidence": 0.25,
    "score": 0.45,
    "nms": 0.5,
    "bLetterBoxForSquare": true,
    "vModelInputSize": [640, 640],
    "bSwapRB": true,
    "scale": 0.003921568627,
    "nThread": 1
  }
}
```

## Notes

- `confidence` is used for the default YOLO26 end-to-end output.
- `score` and `nms` are used for one-to-many exports with external NMS.
- `vModelInputSize` must match the ONNX export image size unless the model was exported with dynamic input shapes.
- On Raspberry Pi, start with `yolo26n.onnx` and keep `nThread` low; increasing it can help throughput on some boards but can also starve the camera pipeline.

References: [Ultralytics YOLO26](https://docs.ultralytics.com/models/yolo26/), [Ultralytics end-to-end detection guide](https://docs.ultralytics.com/guides/end2end-detection/), [ONNX Runtime install](https://onnxruntime.ai/docs/install/).

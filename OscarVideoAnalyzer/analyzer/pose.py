"""Body pose of every person in a video, with a colour signature per person.

Saved per analysed frame: the time (from the frame pts) and, for each person,
the box, the detector confidence, the mean BGR colour of the upper body and of
the legs, and the 17 COCO keypoints. 62 floats per person.
"""
import os
import time

import cv2
import numpy as np

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MODEL = os.path.join(HERE, ".venv", "models", "yolo11m-pose.pt")
COLS = 62

_model = None


def model():
    global _model
    if _model is None:
        from ultralytics import YOLO
        os.makedirs(os.path.dirname(MODEL), exist_ok=True)
        _model = YOLO(MODEL)
    return _model


def device():
    import torch
    return "mps" if torch.backends.mps.is_available() else "cpu"


def signature(frame, box):
    """Mean colour of the upper body and of the legs inside a person box."""
    x1, y1, x2, y2 = [int(round(v)) for v in box]
    h = max(y2 - y1, 1)
    x1, x2 = max(x1, 0), max(x2, x1 + 1)
    top = frame[max(y1 + h // 5, 0): y1 + h // 2, x1:x2]
    low = frame[y1 + h // 2: max(y2 - h // 10, y1 + h // 2 + 1), x1:x2]
    t = top.reshape(-1, 3).mean(0) if top.size else np.zeros(3)
    lo = low.reshape(-1, 3).mean(0) if low.size else np.zeros(3)
    return np.concatenate([t, lo]).astype(np.float32)


def people(frame, imgsz):
    r = model().predict(frame, imgsz=imgsz, conf=0.25, verbose=False, device=device())[0]
    rows = []
    if r.keypoints is not None and len(r.boxes):
        for b, k, c in zip(r.boxes.xyxy.cpu().numpy(), r.keypoints.data.cpu().numpy(),
                           r.boxes.conf.cpu().numpy()):
            rows.append(np.concatenate([b, [c], signature(frame, b), k.reshape(-1)]))
    return np.array(rows, dtype=np.float32).reshape(-1, COLS)


def frame_at(video, t):
    cap = cv2.VideoCapture(video)
    cap.set(cv2.CAP_PROP_POS_MSEC, max(0.0, t) * 1000)
    ok, frame = cap.read()
    cap.release()
    return frame if ok else None


def run(video, out, fps=30.0, progress=None, cancelled=None):
    """Pose on `fps` frames per second of video. Returns False if cancelled."""
    cap = cv2.VideoCapture(video)
    src_fps = cap.get(cv2.CAP_PROP_FPS) or 120.0
    total_src = cap.get(cv2.CAP_PROP_FRAME_COUNT) or 0
    step = max(1, int(round(src_fps / fps)))
    imgsz = int(max(cap.get(cv2.CAP_PROP_FRAME_WIDTH), cap.get(cv2.CAP_PROP_FRAME_HEIGHT)))
    imgsz = int(np.ceil(imgsz / 32) * 32)
    total = max(1, int(total_src // step))
    model()
    times, rows = [], []
    n = 0
    t0 = time.time()
    while cap.grab():
        n += 1
        if (n - 1) % step:
            continue
        if cancelled and cancelled():
            cap.release()
            return False
        t = cap.get(cv2.CAP_PROP_POS_MSEC) / 1000.0
        ok, frame = cap.retrieve()
        if not ok:
            break
        times.append(t)
        rows.append(people(frame, imgsz))
        if progress and len(times) % 10 == 0:
            el = time.time() - t0
            rate = len(times) / el
            progress(len(times) / total, (total - len(times)) / rate if rate else 0, t)
    cap.release()
    lens = np.array([len(r) for r in rows])
    flat = np.concatenate(rows) if lens.sum() else np.zeros((0, COLS), np.float32)
    tmp = out + ".tmp.npz"
    np.savez_compressed(tmp, t=np.array(times), lens=lens, rows=flat)
    os.replace(tmp, out)
    return True

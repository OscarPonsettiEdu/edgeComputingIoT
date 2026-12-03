"""Signals of the metrics engine, in numpy, for plots.

Same filters and constants as lib/icesense_metrics (config.h, engine.cpp):
|a|, |w| without the gyro bias, the 50 Hz high-pass of |a|, the blade
envelope, gravity at 1 Hz, the learnt up direction and the tilt.
It is a plotting aid, not the engine: counts and events come from the engine.
"""

from __future__ import annotations

import struct
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from scipy.signal import butter, sosfilt

FS = 500
BIAS = np.array([-13.2, -12.2, -15.0])  # kBiasX/Y/Z, dps


@dataclass
class Signals:
    t: np.ndarray       # s
    acc: np.ndarray     # g, N x 3
    gyro: np.ndarray    # dps, N x 3, bias removed
    a: np.ndarray       # |a|, g
    w: np.ndarray       # |w|, dps
    hp: np.ndarray      # 50 Hz high-pass of |a|, g
    env: np.ndarray     # blade envelope, g
    grav: np.ndarray    # 1 Hz low-pass of a, N x 3
    up: np.ndarray      # learnt up, N x 3
    cos_tilt: np.ndarray


def load(path: Path) -> tuple[np.ndarray, np.ndarray]:
    blob = path.read_bytes()
    odr, gyro_fs, acc_fs = struct.unpack_from("<3H", blob, 12)
    raw = np.frombuffer(blob[64: 64 + (len(blob) - 64) // 12 * 12], dtype="<i2").reshape(-1, 6)
    raw = raw[:: 2 if odr == 1000 else 1].astype(float)
    return raw[:, :3] * acc_fs / 32768.0, raw[:, 3:] * gyro_fs / 32768.0


def one_pole(x: np.ndarray, alpha: float) -> np.ndarray:
    out = np.empty_like(x)
    acc = x[0]
    for i, v in enumerate(x):
        acc = acc + alpha * (v - acc)
        out[i] = acc
    return out


def signals(path: Path) -> Signals:
    acc, gyro = load(path)
    gyro = gyro - BIAS
    a = np.linalg.norm(acc, axis=1)
    w = np.linalg.norm(gyro, axis=1)
    hp = sosfilt(butter(4, 50, "highpass", fs=FS, output="sos"), a)
    env = one_pole(np.abs(hp), 0.05)
    grav = np.column_stack([one_pole(acc[:, k], 0.0125) for k in range(3)])
    up = np.zeros_like(acc)
    u = np.zeros(3)
    n = 0
    calm = (a > 0.8) & (a < 1.2) & (w < 100)
    for i in range(len(a)):
        if calm[i]:
            k = 1.0 / (n + 1) if n < 2 * FS else 1.0 / (15 * FS)
            u = u + k * (acc[i] - u)
            n = min(n + 1, 2 * FS)
        up[i] = u
    gn = np.linalg.norm(grav, axis=1)
    un = np.linalg.norm(up, axis=1)
    cos_tilt = np.where(un > 0.3, np.einsum("ij,ij->i", grav, up) / np.maximum(gn * un, 1e-9), np.nan)
    t = np.arange(len(a)) / FS
    return Signals(t, acc, gyro, a, w, hp, env, grav, up, cos_tilt)


def rotation_deg(s: Signals, i0: int, i1: int) -> float:
    """|sum of w dt| over samples i0..i1-1, in degrees."""
    return float(np.linalg.norm(s.gyro[i0:i1].sum(axis=0) / FS))


def moving_mean(x: np.ndarray, n: int) -> np.ndarray:
    c = np.cumsum(np.insert(x, 0, 0.0))
    out = np.empty_like(x)
    out[n - 1:] = (c[n:] - c[:-n]) / n
    out[: n - 1] = c[1:n] / np.arange(1, n)
    return out

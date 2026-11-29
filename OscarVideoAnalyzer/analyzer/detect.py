"""Candidate events from the pose: spins, jumps, still periods.

Spins are reliable: the apparent width of shoulders and hips swings fast and
regularly. Jumps are candidates only: the lower foot rises above its own ice
line while the body turns. With the skater small in the frame many are false,
and the review is where they are kept or dropped.
"""
import numpy as np


def _interp(x, maxgap=6):
    ok = ~np.isnan(x)
    if ok.sum() < 2:
        return x.copy()
    idx = np.arange(len(x))
    full = np.interp(idx, idx[ok], x[ok])
    i = 0
    while i < len(x):
        if not ok[i]:
            j = i
            while j < len(x) and not ok[j]:
                j += 1
            if j - i > maxgap:
                full[i:j] = np.nan
            i = j
        else:
            i += 1
    return full


def _smooth(x, n):
    k = np.ones(n) / n
    y = np.convolve(np.nan_to_num(x), k, "same")
    w = np.convolve((~np.isnan(x)).astype(float), k, "same")
    out = y / np.where(w > 0, w, np.nan)
    out[np.isnan(x)] = np.nan
    return out


def _segments(mask, min_len):
    out, i = [], 0
    while i < len(mask):
        if mask[i]:
            j = i
            while j < len(mask) and mask[j]:
                j += 1
            if j - i >= min_len:
                out.append((i, j))
            i = j
        else:
            i += 1
    return out


def track(npz, sig=None):
    """Keypoints and box of the skater in every frame.

    sig: colour signature (6 floats) of the skater picked by the user. Without
    it the largest person starts the track.
    """
    d = np.load(npz)
    T, L, R = d["t"], d["lens"], d["rows"]
    off = np.concatenate([[0], np.cumsum(L)])
    N = len(T)
    dt = float(np.median(np.diff(T))) if N > 1 else 1 / 30
    K = np.full((N, 17, 3), np.nan, np.float32)
    B = np.full((N, 4), np.nan, np.float32)
    sig = None if sig is None else np.asarray(sig, np.float32)
    prev, prev_i = None, -10**9
    for i in range(N):
        best, best_s = None, -1e9
        for r in R[off[i]:off[i + 1]]:
            b = r[:4]
            cx, cy, h = (b[0] + b[2]) / 2, (b[1] + b[3]) / 2, b[3] - b[1]
            s = 40 * r[4]
            if sig is not None:
                s -= np.linalg.norm(r[5:11] - sig) / 2
            else:
                s += h / 4
            if prev is not None and (i - prev_i) * dt < 1.0:
                s -= 40 * np.hypot(cx - prev[0], cy - prev[1]) / max(prev[2], 20)
            if s > best_s:
                best, best_s = r, s
        if best is None:
            continue
        if sig is not None and np.linalg.norm(best[5:11] - sig) > 90:
            continue
        b = best[:4]
        B[i], K[i] = b, best[11:].reshape(17, 3)
        prev, prev_i = ((b[0] + b[2]) / 2, (b[1] + b[3]) / 2, b[3] - b[1]), i
    return T, dt, K, B


def detect(npz, sig=None):
    T, dt, K, B = track(npz, sig)
    N = len(T)
    present = ~np.isnan(B[:, 0])

    def kp(j):
        p = K[:, j, :2].copy()
        p[K[:, j, 2] < 0.3] = np.nan
        return p

    Lsh, Rsh, Lhip, Rhip, Lank, Rank = kp(5), kp(6), kp(11), kp(12), kp(15), kp(16)
    sh_mid, hip_mid = (Lsh + Rsh) / 2, (Lhip + Rhip) / 2
    ank_low = np.fmax(Lank[:, 1], Rank[:, 1])
    torso = _interp(_smooth(hip_mid[:, 1] - sh_mid[:, 1], 9), 30)
    rot = _smooth((_interp((Lsh[:, 0] - Rsh[:, 0]) / torso)
                   + _interp((Lhip[:, 0] - Rhip[:, 0]) / torso)) / 2, 2)
    cx, cy = _interp(hip_mid[:, 0]), _interp(hip_mid[:, 1])
    speed = np.hypot(np.gradient(cx), np.gradient(cy)) / dt / torso
    leg = _interp(_smooth((ank_low - hip_mid[:, 1]) / torso, 5))

    # spins: at least 5 sign changes of the width, each within 0.6 s
    cross, state = [], 0
    for k, v in enumerate(rot):
        if np.isnan(v):
            continue
        s = 1 if v > 0.15 else (-1 if v < -0.15 else 0)
        if s and state and s != state:
            cross.append(k)
        if s:
            state = s
    cross = np.array(cross, int)
    ct = T[cross] if len(cross) else np.array([])
    spins, i = [], 0
    while i < len(cross):
        j = i
        while j + 1 < len(cross) and ct[j + 1] - ct[j] < 0.6:
            j += 1
        if j - i + 1 >= 5:
            half = float(np.median(np.diff(ct[i:j + 1])))
            dur = float(ct[j] - ct[i] + half)
            if dur >= 1.2:
                revs = (j - i + 2) / 2
                sit = float(np.nanpercentile(leg[cross[i]:cross[j] + 1], 10))
                spins.append({"t0": float(ct[i]), "t1": float(ct[i] + dur), "revs": revs,
                              "rpm": 60 * revs / dur,
                              "element": "Sit spin" if sit < 1.4 else "Upright spin"})
        i = j + 1

    in_spin = np.zeros(N, bool)
    for s in spins:
        in_spin[np.searchsorted(T, s["t0"] - 0.5):np.searchsorted(T, s["t1"] + 0.5)] = True

    # jumps: the lower foot above its own ice line, with the body turning
    base = np.full(N, np.nan)
    hw = int(round(0.6 / dt))
    for i in range(N):
        seg = ank_low[max(0, i - hw):i + hw]
        if len(seg) and np.isnan(seg).mean() < 0.6:
            base[i] = np.nanpercentile(seg, 80)
    lift = _smooth((base - ank_low) / torso, 2)

    def turns(a, b, amp=0.1):
        n, st = 0, 0
        for v in rot[a:b]:
            if np.isnan(v):
                continue
            s = 1 if v > amp else (-1 if v < -amp else 0)
            if s and st and s != st:
                n += 1
            if s:
                st = s
        return n

    jumps = []
    for a, b in _segments((lift > 0.12) & ~in_spin, 2):
        if (b - a) * dt > 0.7:
            continue
        pk = a + int(np.nanargmax(lift[a:b]))
        zc = turns(max(0, a - int(0.3 / dt)), min(N, b + int(0.3 / dt)))
        j = {"t": float(T[pk]), "t0": float(T[a]), "t1": float(T[b - 1] + dt),
             "lift": float(np.nanmax(lift[a:b])), "zc": zc}
        if jumps and j["t0"] - jumps[-1]["t1"] < 0.4:
            m = jumps[-1]
            m["t1"] = j["t1"]
            if j["lift"] > m["lift"]:
                m["lift"], m["t"] = j["lift"], j["t"]
            m["zc"] = max(m["zc"], zc)
        else:
            jumps.append(j)
    jumps = [j for j in jumps if j["zc"] >= 1]

    # still: the hips barely move for 3 s
    still = present & (_smooth(speed, 15) < 0.4)
    stills = [(float(T[a]), float(T[b - 1])) for a, b in _segments(still, int(3 / dt))]

    events = []
    for s in spins:
        events.append({"t": s["t0"], "t0": s["t0"], "t1": s["t1"], "kind": "spin",
                       "guess": s["element"],
                       "info": f"{s['revs']:.1f} revolutions, {s['t1'] - s['t0']:.1f} s, {s['rpm']:.0f} rpm (estimate)"})
    for j in jumps:
        events.append({"t": j["t"], "t0": j["t0"], "t1": j["t1"], "kind": "jump", "guess": "Jump?",
                       "info": f"foot raised {j['lift']:.2f} torso lengths, {j['zc']} turns of the body"})
    for a, b in stills:
        events.append({"t": a, "t0": a, "t1": b, "kind": "still", "guess": "Still?",
                       "info": f"{b - a:.1f} s without moving"})
    events.sort(key=lambda e: e["t"])
    for k, e in enumerate(events):
        e["id"] = k + 1
    return {"skater_in_frame": float(present.mean()), "events": events}

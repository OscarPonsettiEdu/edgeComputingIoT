#!/usr/bin/env python3
"""Draw the figures of code/app/README.md from the real logs.

    python3 tools/readme_figures.py      # writes code/app/figures/*.png

Signals come from icesense_signals.py (same filters as the engine).
Event times are the video references of tools/session3.json.
"""

from __future__ import annotations

import sys
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
from icesense_signals import FS, moving_mean, signals  # noqa: E402

ROOT = Path(__file__).resolve().parents[3]
LOGS = ROOT / "log/RealLogs/TestSession1/session3"
OUT = Path(__file__).resolve().parents[1] / "figures"

INK, INK2, GRID = "#191919", "#666666", "#e6e6e6"
BLUE, ORANGE, AQUA, VIOLET = "#257de0", "#f47230", "#00b894", "#6a4ce2"

plt.rcParams.update({
    "figure.dpi": 150, "savefig.dpi": 150, "font.size": 9, "font.family": "DejaVu Sans",
    "axes.edgecolor": GRID, "axes.labelcolor": INK2, "axes.titlesize": 10, "axes.titleweight": "bold",
    "axes.titlecolor": INK, "axes.titlelocation": "left", "axes.grid": True, "grid.color": GRID,
    "grid.linewidth": 0.6, "xtick.color": INK2, "ytick.color": INK2, "axes.spines.top": False,
    "axes.spines.right": False, "lines.linewidth": 1.3, "legend.frameon": False,
})

_cache: dict[str, object] = {}


def sig(name: str):
    if name not in _cache:
        _cache[name] = signals(LOGS / name)
    return _cache[name]


def window(s, t0, t1):
    i0, i1 = int(t0 * FS), int(t1 * FS)
    return slice(i0, i1)


def hline(ax, y, text, color=INK2, side="right"):
    ax.axhline(y, color=color, lw=0.9, ls=(0, (4, 3)))
    x = 0.995 if side == "right" else 0.005
    ax.text(x, y, text, transform=ax.get_yaxis_transform(), color=color, fontsize=8,
            ha="right" if side == "right" else "left", va="center", zorder=5,
            bbox={"boxstyle": "round,pad=0.2", "fc": "white", "ec": "none", "alpha": 0.9})


def span(ax, t0, t1, color, text=None, y=0.92):
    ax.axvspan(t0, t1, color=color, alpha=0.12, lw=0)
    if text:
        ax.text((t0 + t1) / 2, y, text, transform=ax.get_xaxis_transform(), ha="center", va="top",
                fontsize=8, color=INK)


def save(fig, name):
    OUT.mkdir(exist_ok=True)
    fig.savefig(OUT / name, bbox_inches="tight", facecolor="white")
    plt.close(fig)
    print("wrote", OUT / name)


def landing(s, t_ref):
    """Impact near t_ref, landing (start of |a| > 3 g) and skate airtime, as the engine."""
    c = int(t_ref * FS)
    imp = c - 60 + int(np.argmax(s.a[c - 60: c + 60]))
    land = imp
    while s.a[land - 1] > 3:
        land -= 1
    e20 = moving_mean(np.abs(s.hp), 10)
    air = land - 15
    while air > land - 700 and e20[air] <= 0.5:
        air -= 1
    return imp, land, air + 1


# 1. Anatomy of a jump ---------------------------------------------------------
def fig_jump():
    s = sig("session7.bin")
    imp, land, air = landing(s, 37.98)
    t0, t1 = imp / FS - 1.6, imp / FS + 0.5
    w = window(s, t0, t1)
    t = s.t[w] - imp / FS
    fig, axs = plt.subplots(3, 1, figsize=(7.5, 6.2), sharex=True, gridspec_kw={"hspace": 0.35})
    ta, tl = (air - imp) / FS, (land - imp) / FS
    span(axs[0], ta, tl, ORANGE)
    span(axs[1], -0.8, 0, VIOLET)
    span(axs[2], ta, tl, ORANGE)
    axs[0].plot(t, s.env[w], color=BLUE)
    axs[0].set_title("Blade vibration envelope e: the skate is in the air when the blade is silent")
    axs[0].set_ylabel("e  [g]")
    hline(axs[0], 0.35, "on the ice ≥ 0.35 g")
    hline(axs[0], 0.11, "lifted < 0.11 g", side="left")
    axs[0].text((ta + tl) / 2, 0.96, f"skate airtime {tl - ta:.2f} s", transform=axs[0].get_xaxis_transform(),
                ha="center", va="top", fontsize=8, color=INK)
    axs[1].plot(t, s.w[w], color=AQUA)
    axs[1].set_title("Rotation |ω|: the body turns into the jump")
    axs[1].set_ylabel("|ω|  [°/s]")
    th = s.w[imp - 400: imp].sum() / FS
    axs[1].text(-1.2, 0.85, f"θ₀.₈ = Σ|ω|Δt = {th:.0f}°", transform=axs[1].get_xaxis_transform(),
                ha="center", va="top", fontsize=8, color=INK)
    axs[2].plot(t, s.a[w], color=INK)
    axs[2].set_title("Acceleration |a|: the landing is a sharp impact")
    axs[2].set_ylabel("|a|  [g]")
    hline(axs[2], 6, "impact > 6 g")
    axs[2].annotate(f"landing {s.a[imp]:.0f} g", (0, s.a[imp]), xytext=(0.12, s.a[imp] - 3), fontsize=8,
                    color=INK, arrowprops={"arrowstyle": "-", "color": INK2, "lw": 0.7})
    axs[2].set_xlabel("time from the landing  [s]")
    axs[2].set_xlim(t[0], t[-1])
    fig.text(0.13, 0.005, "Loop, session 3 log 7 at 37.98 s.  Orange: skate in the air.  "
             "Violet: the 0.8 s whose rotation is checked.", fontsize=8, color=INK2)
    save(fig, "jump-anatomy.png")


# 2. The four jumps --------------------------------------------------------------
def fig_jump_types():
    cases = [("session7.bin", 29.28, "loop", "case A"), ("session7.bin", 48.55, "toe loop", "case A"),
             ("session8.bin", 23.17, "waltz", "case B"), ("session8.bin", 41.77, "salchow", "case B")]
    fig, axs = plt.subplots(4, 2, figsize=(9, 7), sharex=True, gridspec_kw={"hspace": 0.55, "wspace": 0.3})
    for row, (log, tr, name, case) in enumerate(cases):
        s = sig(log)
        imp, land, air = landing(s, tr)
        w = window(s, imp / FS - 1.8, imp / FS + 0.3)
        t = s.t[w] - imp / FS
        ta, tl = (air - imp) / FS, (land - imp) / FS
        th = s.w[imp - 400: imp].sum() / FS
        a0, a1 = axs[row]
        span(a0, ta, tl, ORANGE)
        a0.plot(t, s.env[w], color=BLUE)
        a0.set_ylim(0, max(1.2, s.env[w].max() * 1.05))
        a0.set_title(f"{name} ({case}): skate airtime {tl - ta:.2f} s")
        a0.set_ylabel("e  [g]")
        span(a1, -0.8, 0, VIOLET)
        a1.plot(t, s.w[w], color=AQUA)
        a1.set_title(f"θ₀.₈ = {th:.0f}°")
        a1.set_ylabel("|ω|  [°/s]")
        a1.set_ylim(0, 1300)
    for ax in axs[-1]:
        ax.set_xlabel("time from the landing  [s]")
        ax.set_xlim(-1.8, 0.3)
    fig.text(0.1, 0.01, "Left: blade envelope e, orange = skate in the air (loop < 0.31 s ≤ toe loop ≤ 0.65 s < case B).\n"
             "Right: rotation |ω|, violet = the 0.8 s before the impact (waltz < 326° ≤ salchow).",
             fontsize=8, color=INK2)
    save(fig, "jump-types.png")


# 3. Where the thresholds sit ---------------------------------------------------
def fig_thresholds():
    panels = [
        ("Skate airtime  [s]: which skate left the ice last", [
            ("loop", 0.18, 0.26, BLUE), ("toe loop", 0.37, 0.49, AQUA), ("waltz / salchow", 0.8, 1.4, ORANGE)],
         [(0.31, "0.31"), (0.65, "0.65   A | B")], (0, 1.5)),
        ("θ₀.₈  [°]: rotation in the 0.8 s before a case B landing", [
            ("waltz", 227, 305, ORANGE), ("salchow", 348, 370, VIOLET)], [(326, "326")], (180, 400)),
        ("Mean cos θ of the free foot during a spin", [
            ("upright", 0.30, 0.67, BLUE), ("sit", 0.71, 0.88, AQUA)], [(0.69, "0.69")], (0.2, 1.0)),
    ]
    fig, axs = plt.subplots(3, 1, figsize=(7.5, 4.2), gridspec_kw={"hspace": 1.0})
    for ax, (title, bars, lines, lim) in zip(axs, panels):
        for k, (label, lo, hi, color) in enumerate(bars):
            ax.barh(0, hi - lo, left=lo, height=0.5, color=color, alpha=0.85)
            ax.text((lo + hi) / 2, 0.42, label, ha="center", va="bottom", fontsize=8, color=INK)
        for x, label in lines:
            ax.axvline(x, color=INK, lw=1, ls=(0, (4, 3)))
            ax.text(x, -0.52, label, ha="center", va="bottom", fontsize=8, color=INK, zorder=5,
                    bbox={"boxstyle": "round,pad=0.2", "fc": "white", "ec": "none"})
        ax.set_xlim(*lim)
        ax.set_ylim(-0.6, 0.9)
        ax.set_yticks([])
        ax.grid(axis="y", visible=False)
        ax.spines["left"].set_visible(False)
        ax.set_title(title)
    fig.text(0.125, -0.02, "Bars: range measured on the annotated logs (sessions 1, 2, 3).  "
             "Dashed: the threshold, in the middle of the gap.", fontsize=8, color=INK2)
    save(fig, "thresholds.png")


# 4. Spins ------------------------------------------------------------------------
def spin_span(s, t_ref):
    wm = moving_mean(s.w, FS // 5)
    c = int(t_ref * FS)
    i = c
    while wm[i] < 415:
        i += 1
    start = i
    while wm[start - 1] > 360:
        start -= 1
    end = i
    low = 0
    while low < 3 * FS // 10:
        end += 1
        low = low + 1 if wm[end] < 290 else 0
    return wm, start, end - 3 * FS // 10


def fig_spins():
    cases = [("session6.bin", 19.8, "Upright spin"), ("session12.bin", 18.3, "Sit spin")]
    fig, axs = plt.subplots(2, 2, figsize=(9, 4.8), sharey="row", sharex="col", gridspec_kw={"hspace": 0.5, "wspace": 0.08})
    for col, (log, tr, name) in enumerate(cases):
        s = sig(log)
        wm, a, b = spin_span(s, tr)
        w = window(s, a / FS - 2, b / FS + 2)
        t = s.t[w] - a / FS
        T = (b - a) / FS
        ct = np.nanmean(s.cos_tilt[a:b])
        for ax in axs[:, col]:
            span(ax, 0, T, BLUE)
        axs[0, col].plot(t, wm[w], color=AQUA)
        axs[0, col].set_title(f"{name}: {T:.1f} s")
        hline(axs[0, col], 415, "confirm 415 for 1 s")
        hline(axs[0, col], 360, "start 360", side="left")
        hline(axs[0, col], 290, "end 290 for 0.3 s")
        axs[1, col].plot(t, s.cos_tilt[w], color=VIOLET)
        hline(axs[1, col], 0.69, "0.69")
        axs[1, col].set_title(f"free foot: mean cos θ = {ct:.2f} → {'sit' if ct >= 0.69 else 'upright'}")
        axs[1, col].set_xlabel("time from the spin start  [s]")
        axs[1, col].set_xlim(t[0], t[-1])
    axs[0, 0].set_ylabel("ω̄ (0.2 s mean)  [°/s]")
    axs[1, 0].set_ylabel("cos θ = ĝ·û")
    axs[1, 0].set_ylim(0, 1.05)
    fig.text(0.1, -0.03, "Session 3 logs 6 and 12.  Blue: the spin as the engine closes it.", fontsize=8, color=INK2)
    save(fig, "spins.png")


# 5. Strides ----------------------------------------------------------------------
def strides(s):
    out = []
    on, start, low, lift = False, 0, 0, 0
    for i, e in enumerate(s.env):
        if on:
            low = 0 if e >= 0.11 else low + 1
            if low == FS // 5:
                on, lift = False, i - FS // 5 + 1
                contact = lift - start
        elif e >= 0.35:
            if lift and contact >= FS // 2 and i - lift <= 5 * FS // 2 and s.w[lift:i].max() >= 120:
                out.append((start, lift, i))
            on, start, low = True, i, 0
    return out


def fig_strides():
    s = sig("session3-4-5.bin")
    st = strides(s)
    times = np.array([x[2] for x in st]) / FS
    best = max(range(len(times)), key=lambda k: np.sum((times >= times[k]) & (times < times[k] + 12)))
    t0 = times[best] - 2.5
    t1 = t0 + 14
    w = window(s, t0, t1)
    fig, ax = plt.subplots(figsize=(9, 2.8))
    for a, lift, down in st:
        if t0 <= a / FS and down / FS <= t1:
            span(ax, a / FS - t0, lift / FS - t0, BLUE)
            span(ax, lift / FS - t0, down / FS - t0, ORANGE)
    n = sum(1 for a, _, d in st if t0 <= a / FS and d / FS <= t1)
    ax.plot(s.t[w] - t0, s.env[w], color=INK, lw=1)
    hline(ax, 0.35, "on ≥ 0.35 g")
    hline(ax, 0.11, "off < 0.11 g")
    ax.set_title(f"Strides: contact ≥ 0.5 s (blue), then air ≤ 2.5 s with the leg swinging (orange). {n} strides here")
    ax.set_ylabel("e  [g]")
    ax.set_xlabel("time  [s]")
    ax.set_xlim(0, t1 - t0)
    fig.text(0.1, -0.06, "Session 3 log 3-4-5, the fast stretch. The right skate leaves no trace: "
             "these are the strides of the left skate only.", fontsize=8, color=INK2)
    save(fig, "strides.png")


# 6. Activity ---------------------------------------------------------------------
def fig_activity():
    s = sig("session 1-2.bin")
    n = len(s.a) // (2 * FS)
    a = s.a[: n * 2 * FS].reshape(n, -1)
    w = s.w[: n * 2 * FS].reshape(n, -1)
    sd, mw = a.std(axis=1), w.mean(axis=1)
    still = (sd < 0.05) & (mw < 11)
    x = np.arange(n) * 2 + 1
    fig, axs = plt.subplots(2, 1, figsize=(9, 3.8), sharex=True, gridspec_kw={"hspace": 0.45})
    for ax, v, lim, label, color in [(axs[0], sd, 0.05, "σ(|a|)  [g]", BLUE), (axs[1], mw, 11, "mean |ω|  [°/s]", AQUA)]:
        ax.bar(x, v, width=1.6, color=[INK2 if k else color for k in still])
        ax.set_yscale("log")
        hline(ax, lim, f"still < {lim:g}")
        ax.set_ylabel(label)
    axs[0].set_title("Activity: every 2 s window is still (grey) or active. Five still windows in a row = a pause")
    axs[1].set_xlabel("time  [s]")
    axs[1].set_xlim(0, n * 2)
    fig.text(0.1, -0.04, "Session 3 log 1-2. The still step of the on-ice checklist is the grey run at 38-54 s.",
             fontsize=8, color=INK2)
    save(fig, "activity.png")


# 7. Toe taps ---------------------------------------------------------------------
def fig_taps():
    s = sig("session 1-2.bin")
    taps = [36.12, 36.65, 37.14]
    w = window(s, 35.3, 38.2)
    fig, ax = plt.subplots(figsize=(9, 2.8))
    span(ax, taps[0] - 0.5, taps[0], AQUA, "calm 0.5 s")
    span(ax, taps[2] + 0.06, taps[2] + 0.56, AQUA, "calm 0.5 s")
    ax.plot(s.t[w], s.a[w], color=INK, lw=1)
    hline(ax, 12, "tap ≥ 12 g", side="left")
    hline(ax, 6, "calm < 6 g", side="left")
    for k in range(2):
        g = taps[k + 1] - taps[k]
        ax.annotate("", (taps[k + 1], 19), (taps[k], 19), arrowprops={"arrowstyle": "<->", "color": INK2, "lw": 0.8})
        ax.text((taps[k] + taps[k + 1]) / 2, 19.5, f"{g:.2f} s", ha="center", fontsize=8, color=INK)
    ax.axvline(taps[2] + 0.56, color=BLUE, lw=1.2)
    ax.text(taps[2] + 0.58, 25, "training starts\n0.56 s after tap 3", color=BLUE, fontsize=8, va="top")
    ax.set_title("Start signal: three toe taps 0.3-0.9 s apart, regular (longest gap ≤ 1.4 × shortest)")
    ax.set_ylabel("|a|  [g]")
    ax.set_xlabel("log time  [s]")
    ax.set_xlim(35.3, 38.2)
    fig.text(0.1, -0.06, "Session 3 log 1-2, confirmed on video at 0:05.", fontsize=8, color=INK2)
    save(fig, "taps.png")


# 8. Fall -------------------------------------------------------------------------
def fig_fall():
    s = sig("session6.bin")
    c = int(88.78 * FS)
    imp = c - 500 + int(np.argmax(s.a[c - 500: c + 500]))
    w = window(s, imp / FS - 1.5, imp / FS + 3)
    t = s.t[w] - imp / FS
    fig, axs = plt.subplots(2, 1, figsize=(9, 4), sharex=True, gridspec_kw={"hspace": 0.45})
    for ax in axs:
        span(ax, 0.5, 2.0, ORANGE)
    axs[0].plot(t, s.a[w], color=INK, lw=1)
    hline(axs[0], 10, "impact ≥ 10 g")
    axs[0].set_title("Fall: a hard impact ...")
    axs[0].set_ylabel("|a|  [g]")
    ct = s.cos_tilt[w]
    axs[1].plot(t, ct, color=VIOLET)
    hline(axs[1], 0.574, "cos 55° = 0.574")
    frac = np.mean(s.cos_tilt[imp + FS // 2: imp + 2 * FS] < 0.574)
    axs[1].set_title(f"... then the skate lies on its side: tilted > 55° for {frac:.0%} of the window (≥ 60 % needed)")
    axs[1].set_ylabel("cos θ")
    axs[1].set_xlabel("time from the impact  [s]")
    axs[1].set_xlim(t[0], t[-1])
    fig.text(0.1, -0.03, "Session 3 log 6, fall at 88.8 s.  Orange: the window checked, 0.5-2.0 s after the impact.",
             fontsize=8, color=INK2)
    save(fig, "fall.png")


# 9. One example per metric, for the root README --------------------------------
def note(ax, x, y, text, ha="left"):
    ax.text(x, y, text, transform=ax.transAxes, ha=ha, va="top", fontsize=8, color=INK, zorder=6,
            bbox={"boxstyle": "round,pad=0.3", "fc": "white", "ec": GRID, "alpha": 0.95})


def fig_overview():
    fig, axs = plt.subplots(4, 2, figsize=(10, 11.5), gridspec_kw={"hspace": 0.75, "wspace": 0.22})
    axs = axs.ravel()

    def head(ax, title, rule):
        ax.set_title(title, pad=16)
        ax.text(0, 1.02, rule, transform=ax.transAxes, fontsize=8, color=INK2, va="bottom")

    # Active and still
    ax = axs[0]
    s = sig("session 1-2.bin")
    n = len(s.a) // (2 * FS)
    mw = s.w[: n * 2 * FS].reshape(n, -1).mean(axis=1)
    sd = s.a[: n * 2 * FS].reshape(n, -1).std(axis=1)
    still = (sd < 0.05) & (mw < 11)
    ax.bar(np.arange(n) * 2 + 1, mw, width=1.6, color=[INK2 if k else AQUA for k in still])
    ax.set_yscale("log")
    hline(ax, 11, "still < 11 °/s")
    head(ax, "Active and still time", "each 2 s window: no impacts and no rotation = still (grey)")
    ax.set_ylabel("mean |ω|  [°/s]")
    ax.set_xlabel("time  [s]")
    ax.set_xlim(0, n * 2)
    note(ax, 0.36, 0.97, "pause 38–54 s")

    # Strides
    ax = axs[1]
    s = sig("session3-4-5.bin")
    st = strides(s)
    times = np.array([x[2] for x in st]) / FS
    best = max(range(len(times)), key=lambda k: np.sum((times >= times[k]) & (times < times[k] + 12)))
    t0 = times[best] - 2.5
    t1 = t0 + 10
    w = window(s, t0, t1)
    k = 0
    for a, lift, down in st:
        if t0 <= a / FS and down / FS <= t1:
            span(ax, a / FS - t0, lift / FS - t0, BLUE)
            span(ax, lift / FS - t0, down / FS - t0, ORANGE)
            k += 1
    ax.plot(s.t[w] - t0, s.env[w], color=INK, lw=0.9)
    head(ax, "Strides", "blade on the ice ≥ 0.5 s (blue), then lifted (orange), then set down")
    ax.set_ylabel("blade vibration e  [g]")
    ax.set_xlabel("time  [s]")
    ax.set_xlim(0, t1 - t0)
    note(ax, 0.99, 0.97, f"{k} strides in 10 s", ha="right")

    # Spins
    ax = axs[2]
    s = sig("session6.bin")
    wm, a, b = spin_span(s, 19.8)
    w = window(s, a / FS - 1.5, b / FS + 1.5)
    T = (b - a) / FS
    N = sum(np.linalg.norm(s.gyro[i:min(i + FS, b)].sum(0) / FS) for i in range(a, b, FS)) / 360
    ct = np.nanmean(s.cos_tilt[a:b])
    span(ax, 0, T, BLUE)
    ax.plot(s.t[w] - a / FS, wm[w], color=AQUA)
    hline(ax, 415, "415 °/s for 1 s")
    head(ax, "Spins", "fast rotation held for more than 1 s")
    ax.set_ylabel("|ω|  [°/s]")
    ax.set_xlabel("time  [s]")
    ax.set_xlim(-1.5, T + 1.5)
    ax.set_ylim(0, 1250)
    note(ax, 0.02, 0.97, f"{T:.1f} s · {N:.1f} turns · {60 * N / T:.0f} rpm\n"
         f"free foot tilted (cos θ = {ct:.2f}) → upright")

    # Jumps
    ax = axs[3]
    s = sig("session7.bin")
    imp, land, air = landing(s, 37.98)
    w = window(s, imp / FS - 1.0, imp / FS + 0.4)
    span(ax, (air - imp) / FS, (land - imp) / FS, ORANGE)
    span(ax, -0.8, (air - imp) / FS, VIOLET)
    ax.plot(s.t[w] - imp / FS, s.a[w], color=INK, lw=0.9)
    hline(ax, 6, "impact > 6 g", side="left")
    head(ax, "Jumps", "body turns (violet), skate in the air (orange), sharp landing")
    ax.set_ylabel("|a|  [g]")
    ax.set_xlabel("time from the landing  [s]")
    ax.set_xlim(-1.0, 0.4)
    th = s.w[imp - 400: imp].sum() / FS
    note(ax, 0.99, 0.97, f"loop: in the air {(land - air) / FS:.2f} s\nturned {th:.0f}° · landing {s.a[imp]:.0f} g",
         ha="right")

    # Jump type
    ax = axs[4]
    cases = [("session7.bin", 29.28, "loop", BLUE), ("session7.bin", 48.55, "toe loop", AQUA),
             ("session8.bin", 23.17, "waltz", ORANGE), ("session8.bin", 41.77, "salchow", VIOLET)]
    for row, (log, tr, name, color) in enumerate(cases):
        s = sig(log)
        imp, land, air = landing(s, tr)
        v = (land - air) / FS
        th = s.w[imp - 400: imp].sum() / FS
        ax.barh(row, v, height=0.55, color=color)
        ax.text(v + 0.03, row, f"{v:.2f} s · {th:.0f}°", va="center", fontsize=8, color=INK, zorder=6,
                bbox={"boxstyle": "round,pad=0.15", "fc": "white", "ec": "none"})
    for x, label in [(0.31, "0.31"), (0.65, "0.65")]:
        ax.axvline(x, color=INK, lw=0.9, ls=(0, (4, 3)))
        ax.text(x, 3.75, label, ha="center", va="bottom", fontsize=8, color=INK, zorder=6,
                bbox={"boxstyle": "round,pad=0.15", "fc": "white", "ec": "none"})
    ax.set_yticks(range(4), [c[2] for c in cases])
    ax.tick_params(axis="y", length=0, labelcolor=INK)
    ax.grid(axis="y", visible=False)
    ax.set_ylim(3.9, -0.5)
    ax.set_xlim(0, 2.0)
    head(ax, "Jump type", "time the skate stays in the air, then rotation (waltz < 326° ≤ salchow)")
    ax.set_xlabel("skate airtime  [s]")

    # Flight and height
    ax = axs[5]
    g, tf = 9.81, 0.30
    tt = np.linspace(0, tf, 200)
    h = (g * tf / 2 * tt - g * tt ** 2 / 2) * 100
    ax.plot(tt * 1000, h, color=BLUE, lw=2)
    ax.fill_between(tt * 1000, h, color=BLUE, alpha=0.08, lw=0)
    hm = g * tf ** 2 / 8 * 100
    ax.annotate("", (tf * 500, hm), (tf * 500, 0), arrowprops={"arrowstyle": "<->", "color": INK2, "lw": 0.8})
    ax.text(tf * 500 + 6, hm / 2, f"h = g·t²/8 = {hm:.0f} cm", fontsize=8, color=INK, va="center")
    head(ax, "Flight and height", "loop and toe loop: ballistic flight of the centre of mass")
    ax.set_ylabel("height  [cm]")
    ax.set_xlabel("time in the air  [ms]")
    ax.set_xlim(0, tf * 1000)
    ax.set_ylim(0, hm * 1.35)
    note(ax, 0.99, 0.97, f"flight t = {tf:.2f} s", ha="right")

    # Falls
    ax = axs[6]
    s = sig("session6.bin")
    c = int(88.78 * FS)
    imp = c - 500 + int(np.argmax(s.a[c - 500: c + 500]))
    w = window(s, imp / FS - 1.0, imp / FS + 2.5)
    span(ax, 0.5, 2.0, ORANGE)
    ax.plot(s.t[w] - imp / FS, s.cos_tilt[w], color=VIOLET)
    ax.axvline(0, color=INK, lw=1)
    ax.text(0.03, 1.0, f"impact {s.a[imp]:.0f} g", fontsize=8, color=INK, va="top")
    hline(ax, 0.574, "55°")
    head(ax, "Falls", "hard impact, then the skate lies on its side (tilted > 55°)")
    ax.set_ylabel("cos θ  (1 = upright skate)")
    ax.set_xlabel("time from the impact  [s]")
    ax.set_xlim(-1.0, 2.5)
    ax.set_ylim(-0.15, 1.1)

    # Toe taps
    ax = axs[7]
    s = sig("session 1-2.bin")
    taps = [36.12, 36.65, 37.14]
    w = window(s, 35.6, 37.9)
    ax.plot(s.t[w] - taps[0], s.a[w], color=INK, lw=0.9)
    hline(ax, 12, "tap ≥ 12 g", side="left")
    for k in range(2):
        ax.annotate("", (taps[k + 1] - taps[0], 30), (taps[k] - taps[0], 30),
                    arrowprops={"arrowstyle": "<->", "color": INK2, "lw": 0.8})
        ax.text((taps[k] + taps[k + 1]) / 2 - taps[0], 31, f"{taps[k + 1] - taps[k]:.2f} s", ha="center",
                fontsize=8, color=INK)
    ax.axvline(taps[2] + 0.56 - taps[0], color=BLUE, lw=1.2)
    ax.text(taps[2] + 0.59 - taps[0], 22, "start", color=BLUE, fontsize=8)
    head(ax, "Toe taps", "three regular taps 0.3–0.9 s apart start and end the training")
    ax.set_ylabel("|a|  [g]")
    ax.set_xlabel("time from the first tap  [s]")
    ax.set_xlim(35.6 - taps[0], 37.9 - taps[0])
    ax.set_ylim(0, 36)

    fig.text(0.125, 0.06, "Real logs of TestSession1, session 3 (logs 1-2, 3-4-5, 6, 7, 8); the height panel is the formula.",
             fontsize=8, color=INK2)
    save(fig, "overview.png")


if __name__ == "__main__":
    for f in (fig_jump, fig_jump_types, fig_thresholds, fig_spins, fig_strides, fig_activity, fig_taps, fig_fall, fig_overview):
        f()

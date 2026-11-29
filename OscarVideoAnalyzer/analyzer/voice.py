"""Spoken element names in the video audio.

The person filming says the element just before the skater does it ("loop",
"toe loop", "trottola seduta"). Whisper transcribes the audio with word times,
and only the skating words are kept: on rink noise and music Whisper also
invents sentences, and those never contain them.
"""
import os
import re
import subprocess
import tempfile

MODEL = "mlx-community/whisper-large-v3-turbo"
VOCAB = ("Pattinaggio: loop, toe loop, waltz, salchow, flip, lutz, axel, "
         "trottola in piedi, trottola seduta, trottola larga, stretta. Ok.")

JUMP_WORDS = [
    (r"toe ?-?loop|tulup|toloop|tow ?loop|to loop|tou loop", "Toe loop"),
    (r"loop|lup|lùp", "Loop"),
    (r"waltz|walz|valzer|valz", "Waltz"),
    (r"salchow|salcow|salkow|salko|salco|salcov|salchov|salcof", "Salchow"),
]
OTHER_JUMPS = [(r"flip", "Flip"), (r"lutz|luz", "Lutz"), (r"axel|axl|aksel", "Axel")]
SPIN = r"trottola|trottole|spin"
SIT = r"seduta|sit|seduto"
UPRIGHT = r"piedi|upright|alta|dritta"
SHAPE = r"larga|stretta|wide|narrow"
FALL = r"caduta|fall|cade|caduto"
COMBO = r"combinazione|combo|combination"


def available():
    try:
        import mlx_whisper  # noqa: F401
        return True
    except ImportError:
        return False


def _read_wav(path):
    import wave
    import numpy as np
    with wave.open(path) as w:
        return np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(np.float32) / 32768.0


def voice_segments(x, sr=16000, max_n=400):
    """Short stretches where a voice near the microphone stands above the rink.

    Energy in the speech band (300-3400 Hz) per 30 ms, against the running
    background (median of the last 10 s). A stretch is 0.2-4 s and at least
    8 dB above the background.
    """
    import numpy as np
    n = int(0.03 * sr)
    spec_lo, spec_hi = int(300 * n / sr), int(3400 * n / sr) + 1
    frames = len(x) // n
    if frames < 10:
        return []
    f = x[:frames * n].reshape(frames, n) * np.hanning(n)
    e = (np.abs(np.fft.rfft(f, axis=1))[:, spec_lo:spec_hi] ** 2).sum(1) + 1e-9
    db = 10 * np.log10(e)
    win = int(10 / 0.03)
    bgr = np.array([np.median(db[max(0, i - win):i + 1]) for i in range(0, frames, 10)])
    bg = np.repeat(bgr, 10)[:frames]
    on = db > bg + 8
    # close gaps shorter than 0.25 s, then keep 0.2-4 s
    gap = int(0.25 / 0.03)
    segs, i = [], 0
    while i < frames:
        if on[i]:
            j = i
            while j < frames and (on[j] or (j + gap < frames and on[j:j + gap].any())):
                j += 1
            d = (j - i) * 0.03
            if 0.2 <= d <= 4.0:
                segs.append((i * 0.03, j * 0.03, float((db[i:j] - bg[i:j]).mean())))
            i = j
        else:
            i += 1
    segs.sort(key=lambda s: -s[2])
    return sorted(segs[:max_n])


def listen(media, progress=None):
    """Spoken skating names [{t, text, element, kind, note}] from the loud speech stretches."""
    import numpy as np
    import mlx_whisper
    with tempfile.TemporaryDirectory() as tmp:
        wav = os.path.join(tmp, "a.wav")
        r = subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", media, "-vn", "-ac", "1", "-ar", "16000", wav],
                           capture_output=True)
        if r.returncode != 0 or not os.path.exists(wav):
            return []
        x = _read_wav(wav)
    sr = 16000
    segs = voice_segments(x, sr)
    said = []
    for k, (a, b, _) in enumerate(segs):
        a0, b0 = max(0.0, a - 0.4), min(len(x) / sr, b + 0.4)
        clip = np.concatenate([x[int(a0 * sr):int(b0 * sr)], np.zeros(int(0.5 * sr), np.float32)])
        # plain first; the vocabulary prompt only when nothing was found, and
        # only if it gives one or two names: on chatter it repeats the prompt
        found = keywords(_words(mlx_whisper, clip, a0, None))
        if not found:
            again = keywords(_words(mlx_whisper, clip, a0, VOCAB))
            # with the prompt Whisper may echo its words: a fall is never taken from there
            again = [f for f in again if f["kind"] != "other"]
            if 1 <= len(again) <= 2:
                for f in again:
                    f["unsure"] = True
                found = again
        said += found
        if progress:
            progress((k + 1) / max(1, len(segs)))
    return dedupe(said)


def _words(mlx_whisper, clip, a0, prompt):
    res = mlx_whisper.transcribe(clip, path_or_hf_repo=MODEL, word_timestamps=True, initial_prompt=prompt,
                                 language=None, condition_on_previous_text=False, temperature=0.0)
    return [{"w": w["word"], "t0": a0 + float(w["start"]), "t1": a0 + float(w["end"]),
             "p": float(w.get("probability", 0))}
            for seg in res.get("segments", []) for w in seg.get("words", [])]


def dedupe(said):
    """One name per element within 2 s: "trottola" then "seduta" is one spin."""
    out = []
    for k in sorted(said, key=lambda k: k["t"]):
        if out and k["t"] - out[-1]["t"] < 2.0 and (k["element"] == out[-1]["element"]
                                                      or {k["kind"], out[-1]["kind"]} == {"spin"}):
            prev = out[-1]
            if k["element"] == "Sit spin":
                prev["element"] = "Sit spin"
            prev["text"] = (prev["text"] + " " + k["text"]).strip()
            prev["note"] = prev["note"] or k["note"]
            continue
        out.append(k)
    return out


VOCAB_WORDS = ["loop", "toe", "waltz", "valzer", "salchow", "flip", "lutz", "axel", "trottola", "trottole",
               "seduta", "piedi", "larga", "stretta", "caduta", "combinazione", "spin"]


def _norm(w):
    w = re.sub(r"[^a-zàèéìòù\-]", "", w.lower())
    if len(w) >= 4 and w not in VOCAB_WORDS:
        import difflib
        m = difflib.get_close_matches(w, VOCAB_WORDS, n=1, cutoff=0.75)
        if m:
            return m[0]
    return w


def keywords(words):
    """Skating words with their time: [{t, text, element, kind, note}]."""
    toks = [_norm(w["w"]) for w in words]
    out = []
    i = 0
    while i < len(toks):
        tok, nxt = toks[i], toks[i + 1] if i + 1 < len(toks) else ""
        two = f"{tok} {nxt}".strip()
        hit = None
        # two-word names first: "toe loop"
        for pat, el in JUMP_WORDS:
            if re.fullmatch(pat, two):
                hit = (el, "jump", 2)
                break
            if re.fullmatch(pat, tok):
                hit = (el, "jump", 1)
                break
        if not hit:
            for pat, el in OTHER_JUMPS:
                if re.fullmatch(pat, tok):
                    hit = ("Other", "jump", 1, el)
                    break
        if not hit and (re.fullmatch(SPIN, tok) or re.fullmatch(SIT, tok)):
            ahead = toks[i:i + 4]
            if any(re.fullmatch(SIT, a) for a in ahead):
                el = "Sit spin"
            else:
                el = "Upright spin"
            shape = next((a for a in ahead if re.fullmatch(SHAPE, a)), "")
            used = 1
            for a in ahead[1:]:
                if re.fullmatch(SIT + "|" + UPRIGHT + "|" + SHAPE + "|in|a|la|di", a):
                    used += 1
                else:
                    break
            hit = (el, "spin", used, shape)
        if not hit and re.fullmatch(FALL, tok):
            hit = ("Fall", "other", 1)
        if not hit and re.fullmatch(COMBO, tok):
            hit = ("", "combo", 1)
        if hit:
            n = hit[2]
            text = " ".join(w["w"].strip() for w in words[i:i + n])
            out.append({"t": words[i]["t0"], "text": text, "element": hit[0], "kind": hit[1],
                        "note": hit[3] if len(hit) > 3 else "", "p": words[i]["p"]})
            i += n
        else:
            i += 1
    return out


def link(events, said, max_after=8.0):
    """Give each spoken name to the first matching candidate after it.

    A name with no candidate after it becomes a point of its own, so a jump
    the pose did not see still gets looked at.
    """
    used = set()
    extra = []
    for k in said:
        if k["kind"] == "combo":
            continue
        want = {"jump": ("jump",), "spin": ("spin",), "other": ("jump", "spin", "still")}[k["kind"]]
        cands = [e for e in events if e["kind"] in want and e["id"] not in used
                 and k["t"] - 1.0 <= e["t0"] <= k["t"] + max_after]
        label = k["element"] or "Element"
        extra_note = (k["note"] + " " if k["note"] else "")
        if cands:
            e = min(cands, key=lambda e: e["t0"])
            used.add(e["id"])
            e["suggest"] = k["element"]
            e["guess"] = (k["note"] if k["element"] == "Other" and k["note"] else label) + "?"
            e["said"] = f"Voice at {k['t']:.1f} s: “{k['text']}”"
            if k["note"] and k["element"] != "Other":
                e["note_hint"] = extra_note.strip()
        else:
            extra.append({"t": k["t"], "t0": k["t"], "t1": k["t"] + 4.0, "kind": "voice",
                          "guess": (k["note"] if k["element"] == "Other" and k["note"] else label) + "?",
                          "suggest": k["element"],
                          "info": f"“{k['text']}” was said here, but nothing was detected in the next "
                                  f"{max_after:.0f} s. Look for it."})
    return extra

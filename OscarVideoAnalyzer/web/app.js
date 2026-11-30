"use strict";
const $ = (id) => document.getElementById(id);
const css = (n) => getComputedStyle(document.documentElement).getPropertyValue(n).trim();
const JUMPS = ["Loop", "Toe loop", "Waltz", "Salchow"];
const SPINS = ["Upright spin", "Sit spin"];

async function api(path, body) {
  const r = await fetch(path, body === undefined ? {} : { method: "POST", body: JSON.stringify(body) });
  return r.json();
}
function mmss(t, dec = 3) {
  if (t == null || isNaN(t)) return "—";
  const m = Math.floor(t / 60), s = t - 60 * m;
  return `${m}:${s.toFixed(dec).padStart(dec ? 3 + dec : 2, "0")}`;
}
function toast(msg) {
  const el = $("toast"); el.textContent = msg; el.classList.add("show");
  clearTimeout(toast.t); toast.t = setTimeout(() => el.classList.remove("show"), 2600);
}
function show(id) {
  document.querySelectorAll(".screen").forEach((s) => s.classList.toggle("active", s.id === id));
  if (id !== "review") $("v").pause();
  if (id !== "pick") $("pv").pause();
}

// ================================================================== home
async function goHome() {
  await api("/api/close", {});
  $("v").removeAttribute("src"); $("v").load();
  $("pv").removeAttribute("src"); $("pv").load();
  show("home");
  const h = await api("/api/home");
  const box = $("recent"); box.innerHTML = "";
  $("recentBox").style.display = h.recent.length ? "" : "none";
  for (const r of h.recent) {
    const d = document.createElement("div");
    d.className = "card";
    const name = r.video.split("/").pop();
    const pill = !r.analysed ? `<span class="pill">not analysed</span>`
      : `<span class="pill ${r.reviewed === r.points && r.points ? "ok" : ""}">${r.reviewed} of ${r.points} reviewed</span>`;
    d.innerHTML = `<div style="flex:1;min-width:0"><div class="nm"></div><div class="pt"></div></div>${pill}`;
    d.querySelector(".nm").textContent = name;
    d.querySelector(".pt").textContent = r.video;
    d.onclick = () => openVideo(r.video);
    box.appendChild(d);
  }
  if (h.job && ["pose", "detect"].includes(h.job.stage) && h.job.video) {
    toast("An analysis is running: opening it");
    openVideo(h.job.video);
  }
}
$("chooseBtn").onclick = async () => {
  $("homeErr").textContent = "";
  $("chooseBtn").disabled = true;
  const r = await api("/api/choose", {});
  $("chooseBtn").disabled = false;
  if (r.path) openVideo(r.path);
  else if (r.error) $("homeErr").textContent = r.error;
};
$("pathBtn").onclick = () => $("pathInput").value.trim() && openVideo($("pathInput").value);
$("pathInput").onkeydown = (e) => { if (e.key === "Enter") $("pathBtn").click(); };
document.querySelectorAll("[data-home]").forEach((el) => (el.onclick = (e) => { e.preventDefault(); goHome(); }));

let INFO = null;
async function openVideo(path) {
  $("homeErr").textContent = "";
  const slow = setTimeout(() => { $("homeErr").className = "dim"; $("homeErr").style.marginTop = "12px";
    $("homeErr").textContent = "Opening… a slow-motion video is first brought to real time, about a minute for a long one."; }, 700);
  const r = await api("/api/open", { path });
  clearTimeout(slow); $("homeErr").className = "err"; $("homeErr").textContent = "";
  if (r.error) { show("home"); $("homeErr").textContent = r.error; return; }
  INFO = r.info;
  if (r.stage === "review") return startReview();
  if (r.stage === "analyzing") return startAnalyzing();
  startPick(r.skater);
}

// ================================================================== pick skater
const pv = $("pv");
let pickBoxes = [], pickChosen = -1;
function startPick(skater) {
  show("pick");
  $("pickName").textContent = INFO.name;
  $("pickMsg").textContent = "";
  $("startBtn").disabled = true;
  pickBoxes = []; pickChosen = -1;
  pv.src = "/video?" + Date.now();
  pv.onloadedmetadata = () => {
    pv.currentTime = skater ? skater.t : Math.min(10, INFO.duration / 4);
    if (skater) { pickBoxes = [skater.box]; pickChosen = 0; $("startBtn").disabled = false;
      $("pickMsg").textContent = "Skater already picked. Click again to change."; }
  };
  drawPick();
}
pv.addEventListener("timeupdate", () => {
  $("pvRange").value = Math.round((pv.currentTime / INFO.duration) * 1000);
  $("pvClock").textContent = mmss(pv.currentTime, 0);
});
pv.addEventListener("seeked", drawPick);
$("pvRange").oninput = () => {
  pv.pause(); pickBoxes = []; pickChosen = -1; drawPick();
  const t = ($("pvRange").value / 1000) * INFO.duration;
  if (pv.fastSeek) pv.fastSeek(t); else pv.currentTime = t;
};
$("pvPlay").onclick = () => { if (pv.paused) { pickBoxes = []; drawPick(); pv.play(); } else pv.pause(); };
pv.addEventListener("play", () => ($("pvPlay").textContent = "❚❚"));
pv.addEventListener("pause", () => ($("pvPlay").textContent = "▶︎"));

function videoRect(video, box) {
  const vw = video.videoWidth || INFO.width, vh = video.videoHeight || INFO.height;
  const bw = box.clientWidth, bh = box.clientHeight;
  const s = Math.min(bw / vw, bh / vh);
  return { x: (bw - vw * s) / 2, y: (bh - vh * s) / 2, s };
}
function drawPick() {
  const c = $("pickOverlay"), box = c.parentElement;
  c.width = box.clientWidth * devicePixelRatio; c.height = box.clientHeight * devicePixelRatio;
  const g = c.getContext("2d");
  g.setTransform(devicePixelRatio, 0, 0, devicePixelRatio, 0, 0);
  g.clearRect(0, 0, box.clientWidth, box.clientHeight);
  if (!INFO) return;
  const R = videoRect(pv, box);
  pickBoxes.forEach((b, i) => {
    const x = R.x + b[0] * R.s, y = R.y + b[1] * R.s, w = (b[2] - b[0]) * R.s, h = (b[3] - b[1]) * R.s;
    g.lineWidth = i === pickChosen ? 3 : 1.5;
    g.strokeStyle = i === pickChosen ? css("--yes") : "rgba(255,255,255,.6)";
    g.strokeRect(x, y, w, h);
    if (i === pickChosen) {
      g.fillStyle = css("--yes"); g.font = "600 13px system-ui";
      g.fillText("Skater", x, y - 6);
    }
  });
}
$("pickOverlay").onclick = async (ev) => {
  pv.pause();
  const box = $("pickOverlay").parentElement, rect = box.getBoundingClientRect();
  const R = videoRect(pv, box);
  const x = (ev.clientX - rect.left - R.x) / R.s, y = (ev.clientY - rect.top - R.y) / R.s;
  $("pickMsg").textContent = "Looking for people in this frame…";
  const r = await api("/api/pick", { t: pv.currentTime, x, y });
  if (r.error && !(r.boxes || []).length) { $("pickMsg").textContent = r.error; return; }
  pickBoxes = r.boxes; pickChosen = r.chosen;
  drawPick();
  $("pickMsg").textContent = "Is the green box the skater? If not, click on her again.";
  $("startBtn").disabled = false;
};
window.addEventListener("resize", () => { drawPick(); drawAll(); });
$("startBtn").onclick = async () => { await api("/api/analyze", {}); startAnalyzing(); };
$("autoBtn").onclick = async () => { await api("/api/analyze", {}); startAnalyzing(); };

// ================================================================== analyzing
let pollTimer = null;
function startAnalyzing() {
  show("analyzing");
  $("anaName").textContent = INFO.name;
  $("anaErr").textContent = "";
  clearInterval(pollTimer);
  pollTimer = setInterval(poll, 1000);
  poll();
}
async function poll() {
  const j = await api("/api/status");
  const p = Math.round((j.progress || 0) * 100);
  $("anaPct").textContent = `${p}%`;
  $("anaBar").style.width = `${p}%`;
  $("anaMsg").textContent = j.msg || "";
  $("anaEta").textContent = j.stage === "pose" && j.eta > 0
    ? `About ${j.eta > 90 ? Math.round(j.eta / 60) + " min" : Math.round(j.eta) + " s"} left` : "";
  if (j.stage === "ready") { clearInterval(pollTimer); startReview(); }
  else if (j.stage === "error") { clearInterval(pollTimer); $("anaErr").textContent = j.error; $("cancelBtn").textContent = "Back"; }
  else if (j.stage === "cancelled") { clearInterval(pollTimer); goHome(); }
}
$("cancelBtn").onclick = async () => {
  if ($("cancelBtn").textContent === "Back") { $("cancelBtn").textContent = "Cancel"; return goHome(); }
  await api("/api/cancel", {});
  $("anaMsg").textContent = "Stopping…";
};

// ================================================================== review
const v = $("v");
let S = null, fps = 120, dur = 1, sel = null, curT = 0, rate = 0.5, loop = false, windowEnd = null, zoom = 1;

async function startReview() {
  S = await api("/api/state");
  fps = S.fps; dur = S.duration;
  show("review");
  $("revName").textContent = S.name;
  v.src = "/video?" + Date.now();
  v.playbackRate = rate;
  zoom = 1; applyZoom();
  const first = S.items.find((x) => x.status == null) || S.items[0];
  sel = first ? first.id : null;
  v.onloadedmetadata = () => { if (first) select(first.id, false); };
  render();
  if (S.slow > 1) toast(`Slow-motion video (×${S.slow}): shown and measured in real time, ${Math.round(fps)} fps`);
  else if (S.skater_in_frame != null && S.skater_in_frame < 0.4)
    toast(`The skater was found in only ${Math.round(S.skater_in_frame * 100)}% of the frames`);
}

let saveTimer = null;
function save() {
  $("saved").textContent = "saving…";
  clearTimeout(saveTimer);
  saveTimer = setTimeout(async () => {
    const r = await api("/api/save", { items: S.items });
    $("saved").textContent = r.ok ? "saved ✓" : "NOT SAVED";
  }, 250);
}

const item = () => S && S.items.find((x) => x.id === sel);
const kindOf = (it) => (JUMPS.includes(it.element) ? "jump" : SPINS.includes(it.element) ? "spin" : it.element ? "other" : it.kind);
const frameOf = (t) => Math.round(t * fps);
const nameOf = (it) => it.element || it.guess;

function select(id, play = true) {
  sel = id;
  const it = item();
  render();
  if (!it) return;
  const a = Math.max(0, (it.start ?? it.t0) - 1.0);
  windowEnd = (it.end ?? it.t1) + 1.0;
  seekExact(a);
  if (play) { v.playbackRate = rate; v.play(); }
  const row = document.querySelector(`.it[data-id="${id}"]`);
  if (row) row.scrollIntoView({ block: "nearest" });
}
const replay = () => sel != null && select(sel, true);
function visibleItems() {
  return $("onlyPending").checked ? S.items.filter((x) => x.status == null || x.id === sel) : S.items;
}
function move(d) {
  const list = visibleItems();
  if (!list.length) return;
  let i = list.findIndex((x) => x.id === sel);
  if (i < 0) { i = list.findIndex((x) => x.t > curT); if (i < 0) i = list.length; if (d > 0) i -= 1; }
  select(list[Math.min(list.length - 1, Math.max(0, i + d))].id);
}
function setStatus(s) {
  const it = item(); if (!it) return;
  it.status = it.status === s ? null : s;
  if (it.status === "yes" && !it.element && it.suggest) {
    it.element = it.suggest;
    const said = it.guess.replace("?", "");
    if (it.suggest === "Other" && !it.note) it.note = said;
  }
  save(); render();
  if (it.status === "no") setTimeout(() => move(1), 150);
}
function mark(k) {
  const it = item(); if (!it) return;
  it[k] = curT;
  if (it.status == null) it.status = "yes";
  save(); render();
}

// ------------------------------------------------------------ seeking
let seekBusy = false, seekWant = null, scrubbing = false;
function seekExact(t) {
  t = Math.min(Math.max(0, t), dur);
  curT = t; seekWant = null; seekBusy = true;
  v.currentTime = t;
  drawAll();
}
function scrubTo(t) {
  t = Math.min(Math.max(0, t), dur);
  curT = t; drawAll(); clock();
  seekWant = t;
  if (!seekBusy) pumpSeek();
}
function pumpSeek() {
  if (seekWant == null) return;
  const t = seekWant; seekWant = null; seekBusy = true;
  if (scrubbing && v.fastSeek) v.fastSeek(t); else v.currentTime = t;
}
v.addEventListener("seeked", () => {
  seekBusy = false;
  if (seekWant != null) pumpSeek();
  if (!hasRVFC) { curT = v.currentTime; clock(); drawAll(); }
});
function step(n) { v.pause(); windowEnd = null; seekExact(curT + n / fps + 0.1 / fps); }

const hasRVFC = "requestVideoFrameCallback" in HTMLVideoElement.prototype;
function onFrame(_, meta) {
  if (!scrubbing) curT = meta.mediaTime;
  tick();
  v.requestVideoFrameCallback(onFrame);
}
if (hasRVFC) v.requestVideoFrameCallback(onFrame);
else setInterval(() => { if (!v.paused && !scrubbing) { curT = v.currentTime; tick(); } }, 33);
v.addEventListener("play", () => ($("play").textContent = "❚❚"));
v.addEventListener("pause", () => ($("play").textContent = "▶︎"));
function clock() { $("clock").textContent = `${mmss(curT)} · frame ${frameOf(curT)}`; }
function tick() {
  clock();
  if (windowEnd != null && !v.paused && curT >= windowEnd) {
    if (loop) replay(); else { v.pause(); windowEnd = null; }
  }
  drawAll();
}

// ------------------------------------------------------------ drawing
function fit(c) {
  const w = Math.round(c.clientWidth * devicePixelRatio), h = Math.round(c.clientHeight * devicePixelRatio);
  if (c.width !== w || c.height !== h) { c.width = w; c.height = h; }
  const g = c.getContext("2d");
  g.setTransform(devicePixelRatio, 0, 0, devicePixelRatio, 0, 0);
  return [g, c.clientWidth, c.clientHeight];
}
const LANES = ["voice", "jump", "spin", "still", "added"];
const LANE_NAME = { voice: "Voice", jump: "Jumps?", spin: "Spins", still: "Still", added: "Added" };
const LANE_COLOR = { voice: "--voice", jump: "--jump", spin: "--spin", still: "--still", added: "--added" };
const laneOf = (it) => (it.added ? "added" : it.kind);
const colorOf = (it) => (it.status === "yes" ? css("--yes") : it.status === "no" ? css("--no") : css(LANE_COLOR[laneOf(it)]));
const TL_LEFT = 62;

// The block of a point is its marked span once it has one, the detected window before.
const span = (it) => [it.start ?? it.t0, it.end ?? it.t1];
let stripFreeze = null;               // strip centre held still while a block is dragged on it
const STRIP_SPANS = [0.25, 0.5, 1, 2, 4, 8], EDGE_PX = 7, BAR_Y0 = 5, BAR_H = 24;
let stripSpan = 2;                   // the strip shows ±stripSpan s around the playhead
function zoomStrip(d) {
  const i = Math.min(STRIP_SPANS.length - 1, Math.max(0, STRIP_SPANS.indexOf(stripSpan) + d));
  stripSpan = STRIP_SPANS[i]; drawAll();
}

function drawAll() { if (S && $("review").classList.contains("active")) { drawTimeline(); drawStrip(); } }
function tlGeom(W, H) {
  const w = W - TL_LEFT - 10, laneH = (H - 18) / LANES.length;
  return { laneH, x: (t) => TL_LEFT + (t / dur) * w, t: (px) => ((px - TL_LEFT) / w) * dur,
           laneY: (it) => 6 + laneH * LANES.indexOf(laneOf(it)) };
}
function stripGeom(W) {
  const a = (stripFreeze ?? curT) - stripSpan;
  return { a, x: (t) => ((t - a) / (2 * stripSpan)) * W, t: (px) => a + (px / W) * 2 * stripSpan };
}
function grips(g, x0, x1, y, h) {
  g.fillStyle = "#fff";
  for (const gx of [x0, x1]) g.fillRect(gx - 2, y + 3, 4, h - 6);
}
function drawTimeline() {
  const [g, W, H] = fit($("timeline"));
  g.clearRect(0, 0, W, H);
  const G = tlGeom(W, H), x = G.x, laneH = G.laneH;
  g.font = "11px system-ui"; g.textBaseline = "middle";
  LANES.forEach((ln, k) => { g.fillStyle = css("--dim"); g.fillText(LANE_NAME[ln], 8, 6 + laneH * (k + 0.5)); });
  const stepS = dur > 900 ? 60 : 30;
  for (let m = 0; m <= dur; m += stepS) {
    g.fillStyle = css("--line"); g.fillRect(x(m), 0, 1, H - 14);
    g.fillStyle = css("--dim"); g.fillText(mmss(m, 0), x(m) + 3, H - 7);
  }
  const vy = 6 + laneH * LANES.indexOf("voice");
  g.fillStyle = css("--voice");
  for (const w of S.voice || []) g.fillRect(x(w.t) - 1, vy + 2, 2, laneH - 4);
  for (const it of S.items) {
    const y = G.laneY(it) + 3, h = laneH - 6, [s0, s1] = span(it);
    const x0 = x(s0), x1 = Math.max(x(s1), x0 + 3);
    g.globalAlpha = it.status === "no" ? 0.3 : 1;
    g.fillStyle = g.strokeStyle = colorOf(it);
    if (it.status == null) { g.lineWidth = 1.5; g.strokeRect(x0, y, x1 - x0, h); } else g.fillRect(x0, y, x1 - x0, h);
    g.globalAlpha = 1;
    if (it.id === sel) {
      g.strokeStyle = "#fff"; g.lineWidth = 2; g.strokeRect(x0 - 2.5, y - 2.5, x1 - x0 + 5, h + 5);
      if (x1 - x0 >= 3 * EDGE_PX) grips(g, x0, x1, y, h);
    }
  }
  g.fillStyle = "#ff4d4d"; g.fillRect(x(curT) - 1, 0, 2, H - 14);
}
function drawStrip() {
  const [g, W, H] = fit($("zoomStrip"));
  g.clearRect(0, 0, W, H);
  const { a, x } = stripGeom(W);
  g.font = "11px system-ui"; g.textBaseline = "top";
  // frame ticks when they are far enough apart
  const pxPerFrame = W / (2 * stripSpan * fps);
  if (pxPerFrame > 3) {
    g.fillStyle = "rgba(255,255,255,.08)";
    for (let f = Math.ceil(a * fps); f < (a + 2 * stripSpan) * fps; f++) g.fillRect(x(f / fps), H - 8, 1, 8);
  }
  for (let s = Math.ceil(a * 10) / 10; s < a + 2 * stripSpan; s += 0.1) {
    const whole = Math.abs(s - Math.round(s)) < 1e-6;
    g.fillStyle = css("--line"); g.fillRect(x(s), whole ? 0 : H - 14, 1, whole ? H : 6);
    if (s < 0) continue;
    g.fillStyle = css("--dim");
    if (whole) g.fillText(mmss(Math.round(s), 0), x(s) + 3, H - 14);
    else if (stripSpan <= 1) g.fillText((s % 1).toFixed(1).slice(1), x(s) + 2, H - 14);
  }
  g.textAlign = "right"; g.fillStyle = css("--dim");
  g.fillText(`±${stripSpan} s  ·  pinch or + − to zoom`, W - 6, 4);
  g.textAlign = "left";
  for (const w of S.voice || []) {
    if (w.t < a || w.t > a + 2 * stripSpan) continue;
    g.fillStyle = css("--voice"); g.fillRect(x(w.t) - 1, 0, 2, H - 16);
    g.fillText(`\u{1F5E3} ${w.text}`, x(w.t) + 4, H - 30);
  }
  const order = [...S.items].sort((p, q) => (p.id === sel) - (q.id === sel));   // selected drawn last, on top
  for (const it of order) {
    const [s0, s1] = span(it);
    if (s1 < a || s0 > a + 2 * stripSpan) continue;
    const x0 = x(s0), x1 = Math.max(x(s1), x0 + 3), on = it.id === sel;
    g.globalAlpha = it.status === "no" ? 0.25 : on ? 0.65 : 0.4;
    g.fillStyle = colorOf(it);
    g.fillRect(x0, BAR_Y0, x1 - x0, BAR_H);
    g.globalAlpha = 1;
    if (on) {
      g.strokeStyle = "#fff"; g.lineWidth = 1.5; g.strokeRect(x0 + 0.75, BAR_Y0 + 0.75, x1 - x0 - 1.5, BAR_H - 1.5);
      grips(g, x0, x1, BAR_Y0, BAR_H);
    }
    g.fillStyle = css("--text");
    g.fillText(`#${it.id} ${nameOf(it)}`, x0 + 6, BAR_Y0 + 5);
    const jump = kindOf(it) === "jump";
    for (const k of ["start", "end"]) {
      if (it[k] == null) continue;
      g.fillStyle = k === "start" ? css("--yes") : css("--gold");
      g.fillRect(x(it[k]) - 1, 2, 2, H - 18);
      g.textAlign = k === "start" ? "right" : "left";        // takeoff label left of its line, landing right
      g.fillText(jump ? (k === "start" ? "takeoff" : "landing") : k, x(it[k]) + (k === "start" ? -4 : 4), BAR_Y0 + BAR_H + 2);
      g.textAlign = "left";
    }
  }
  g.fillStyle = "#ff4d4d"; g.fillRect(x(curT) - 1, 0, 2, H);
}

// ------------------------------------------------------------ the timelines: scrub, select, resize and move blocks
// Which block part is under the pointer: the strip works on every block, the overview on the selected one.
function hitBlock(kind, px, py, W, H) {
  const G = kind === "timeline" ? tlGeom(W, H) : stripGeom(W);
  const cands = kind === "timeline" ? S.items.filter((x) => x.id === sel)
    : [...S.items].sort((p, q) => (q.id === sel) - (p.id === sel));
  for (const it of cands) {
    const y0 = kind === "timeline" ? G.laneY(it) : BAR_Y0 - 2, y1 = kind === "timeline" ? y0 + G.laneH : BAR_Y0 + BAR_H + 2;
    if (py < y0 || py > y1) continue;
    const [s0, s1] = span(it), x0 = G.x(s0), x1 = Math.max(G.x(s1), x0 + 3);
    if (px < x0 - EDGE_PX || px > x1 + EDGE_PX) continue;
    if (x1 - x0 < 3 * EDGE_PX)
      return { it, part: kind === "timeline" ? "body" : px < (x0 + x1) / 2 ? "start" : "end" };
    if (Math.abs(px - x0) <= EDGE_PX) return { it, part: "start" };
    if (Math.abs(px - x1) <= EDGE_PX) return { it, part: "end" };
    if (px > x0 && px < x1) return { it, part: "body" };
  }
  return null;
}
function selectQuiet(id) {
  if (sel === id) return;
  sel = id; render();
  const row = document.querySelector(`.it[data-id="${id}"]`);
  if (row) row.scrollIntoView({ block: "nearest" });
}
// Drag one block: an edge resizes it, the body moves it. Both edges become the marks, snapped to frames,
// and the video shows the frame under the edge being dragged.
function dragBlock(d, t) {
  const f = 1 / fps, snap = (x) => Math.round(x * fps) / fps;
  let s = d.s0, e = d.s1;
  if (d.part === "start") s = Math.min(Math.max(0, t), d.s1 - f);
  else if (d.part === "end") e = Math.max(Math.min(dur, t), d.s0 + f);
  else { const len = d.s1 - d.s0; s = Math.min(Math.max(0, d.s0 + t - d.t), dur - len); e = s + len; }
  d.it.start = snap(s); d.it.end = snap(e);
  scrubTo(d.part === "end" ? d.it.end : d.it.start);
  render();
}
function endDrag(d) {
  const it = d.it;
  if (it.status == null) it.status = "yes";
  if (it.added) { it.t0 = it.start; it.t1 = it.end; it.t = it.start; S.items.sort((p, q) => p.t - q.t); }
  save();
}
function bindScrub(canvas, kind) {
  let down = null;
  const pos = (e) => { const r = canvas.getBoundingClientRect(); return [e.clientX - r.left, e.clientY - r.top, r.width, r.height]; };
  const tAt = (px, W) => (kind === "timeline" ? tlGeom(W, canvas.clientHeight).t(px) : stripGeom(W).t(px));
  const idle = kind === "timeline" ? "pointer" : "ew-resize";
  canvas.addEventListener("pointerdown", (e) => {
    canvas.setPointerCapture(e.pointerId);
    const [px, py, W, H] = pos(e);
    v.pause(); windowEnd = null;
    const hit = hitBlock(kind, px, py, W, H);
    down = { x: e.clientX, t: curT, moved: false, px, w: W, hit };
    if (hit) {
      const [s0, s1] = span(hit.it);
      Object.assign(hit, { s0, s1, t: tAt(px, W) });
      if (kind === "strip") stripFreeze = curT;
      canvas.style.cursor = hit.part === "body" ? "grabbing" : "col-resize";
      return;
    }
    scrubbing = true;
    if (kind === "timeline") scrubTo(tAt(px, W));
  });
  canvas.addEventListener("pointermove", (e) => {
    const [px, py, W, H] = pos(e);
    if (!down) {
      const h = S && hitBlock(kind, px, py, W, H);
      canvas.style.cursor = !h ? idle : h.part === "body" ? "grab" : "col-resize";
      return;
    }
    const dx = e.clientX - down.x;
    if (Math.abs(dx) > 3 && !down.moved) {
      down.moved = true;
      if (down.hit) { scrubbing = true; selectQuiet(down.hit.it.id); }
    }
    if (down.hit) { if (down.moved) dragBlock(down.hit, tAt(px, W)); return; }
    if (kind === "timeline") scrubTo(tAt(down.px + dx, W));
    else if (down.moved) scrubTo(down.t - (dx / down.w) * 2 * stripSpan);
  });
  const up = () => {
    if (!down) return;
    const d = down; down = null;
    scrubbing = false;
    if (d.hit) {
      stripFreeze = null;
      canvas.style.cursor = d.hit.part === "body" ? "grab" : "col-resize";
      if (d.moved) { endDrag(d.hit); seekExact(curT); render(); }
      else if (kind === "timeline") select(d.hit.it.id);
      else { selectQuiet(d.hit.it.id); drawAll(); }
      return;
    }
    if (!d.moved) {
      const t = kind === "timeline" ? tAt(d.px, d.w) : d.t - stripSpan + (d.px / d.w) * 2 * stripSpan;
      const hit = kind === "timeline" && S.items.find((x) => { const [s0, s1] = span(x); return t >= s0 - 0.004 * dur && t <= s1 + 0.004 * dur; });
      if (hit) return select(hit.id);
      seekExact(t);
    } else seekExact(curT);
  };
  canvas.addEventListener("pointerup", up);
  canvas.addEventListener("pointercancel", up);
  canvas.addEventListener("wheel", (e) => {
    e.preventDefault();
    if (kind === "strip" && (e.ctrlKey || e.metaKey)) {        // trackpad pinch arrives as ctrl + wheel
      canvas._zoom = (canvas._zoom || 0) + e.deltaY;
      if (Math.abs(canvas._zoom) > 30) { zoomStrip(Math.sign(canvas._zoom)); canvas._zoom = 0; }
      return;
    }
    const d = Math.abs(e.deltaX) > Math.abs(e.deltaY) ? e.deltaX : e.deltaY;
    canvas._acc = (canvas._acc || 0) + d;
    const unit = kind === "timeline" ? 40 : 25;
    const n = Math.trunc(canvas._acc / unit);
    if (!n) return;
    canvas._acc -= n * unit;
    if (kind === "timeline") { v.pause(); windowEnd = null; seekExact(curT + n * Math.max(0.5, dur / 400)); }
    else step(n * (e.shiftKey ? 10 : 1));
  }, { passive: false });
}
bindScrub($("timeline"), "timeline");
bindScrub($("zoomStrip"), "strip");

// ------------------------------------------------------------ side panel
function hint(it) {
  if (!it) return "Press <kbd>↓</kbd> to go to the first point.";
  const k = kindOf(it);
  if (it.status == null && it.suggest) {
    const said = it.guess.replace("?", "");
    return `The voice said <b>${said}</b> here. Press <kbd>Y</kbd> to confirm ${said}, or <kbd>N</kbd> if nothing happened. <kbd>R</kbd> replays it.`;
  }
  if (it.status == null) {
    const q = it.kind === "jump" ? "Is this a real jump?" : it.kind === "spin" ? "Is this a real spin?"
      : it.kind === "still" ? "Is the skater standing still here?" : "Is this point real?";
    return `${q} Press <kbd>Y</kbd> real or <kbd>N</kbd> not real. <kbd>R</kbd> replays it.`;
  }
  if (it.status === "no") return "Rejected. Press <kbd>↓</kbd> for the next point.";
  if (!it.element) return "Choose the element in the list below.";
  if (k === "jump") {
    if (it.start == null) return "Step to the <b>last frame on the ice</b> with <kbd>←</kbd><kbd>→</kbd>, then press <kbd>S</kbd> (takeoff). Or drag the edges of the block on the strip.";
    if (it.end == null) return "Step to the <b>first frame back on the ice</b>, then press <kbd>D</kbd> (landing).";
    return "Done. Press <kbd>↓</kbd> for the next point.";
  }
  if (k === "spin") {
    if (it.start == null) return "Go to the first frame of the spin and press <kbd>S</kbd>.";
    if (it.end == null) return "Go to the last frame of the spin and press <kbd>D</kbd>.";
    if (!it.revs) return "Count the revolutions and type them below.";
    return "Done. Press <kbd>↓</kbd> for the next point.";
  }
  return "Optional: mark start <kbd>S</kbd> and end <kbd>D</kbd>, or drag the edges of the block. Press <kbd>↓</kbd> for the next point.";
}
function render() {
  if (!S) return;
  const it = item();
  const k = it ? kindOf(it) : "jump";
  $("title").textContent = it ? `#${it.id} · ${mmss(it.t)} · ${nameOf(it)}` : "No point selected";
  $("info").textContent = it ? (it.added ? "Added by hand" : (it.kind === "voice" ? it.info : `Detected: ${it.info}`) + (it.said ? ` · ${it.said}` : "")) : "";
  $("hint").innerHTML = hint(it);
  $("bYes").classList.toggle("on", it?.status === "yes");
  $("bNo").classList.toggle("on", it?.status === "no");
  $("element").value = it?.element || "";
  if (document.activeElement !== $("note")) $("note").value = it?.note || "";
  if (document.activeElement !== $("revs")) $("revs").value = it?.revs ?? "";
  $("lStart").textContent = k === "jump" ? "Takeoff (last frame on the ice)" : k === "spin" ? "Spin start" : "Start";
  $("lEnd").textContent = k === "jump" ? "Landing (first frame on the ice)" : k === "spin" ? "Spin end" : "End";
  $("vStart").textContent = it?.start != null ? `${mmss(it.start)} · frame ${frameOf(it.start)}` : "—";
  $("vEnd").textContent = it?.end != null ? `${mmss(it.end)} · frame ${frameOf(it.end)}` : "—";
  $("revsRow").style.display = k === "spin" ? "" : "none";
  let m = "";
  if (it?.start != null && it?.end != null && it.end > it.start) {
    const d = it.end - it.start;
    m = k === "jump" ? `Flight ${d.toFixed(3)} s · ${frameOf(it.end) - frameOf(it.start)} frames · height ${(100 * 9.81 * d * d / 8).toFixed(1)} cm`
      : `Duration ${d.toFixed(2)} s` + (k === "spin" && it.revs ? ` · ${(60 * it.revs / d).toFixed(0)} rpm` : "");
  }
  $("measure").textContent = m;
  $("bDel").style.visibility = it?.added ? "visible" : "hidden";
  const done = S.items.filter((x) => x.status != null).length;
  $("progress").textContent = `${done} of ${S.items.length} reviewed`;
  $("count").textContent = `${S.items.length} points · ${S.items.filter((x) => x.status === "yes").length} real`;
  const list = $("list"); list.innerHTML = "";
  for (const x of visibleItems()) {
    const d = document.createElement("div");
    d.className = "it" + (x.id === sel ? " sel" : ""); d.dataset.id = x.id;
    const col = colorOf(x);
    d.innerHTML = `<span class="dot" style="border-color:${col};background:${x.status ? col : "transparent"}"></span>` +
      `<span class="t">${mmss(x.t, 2)}</span><span></span>` + (x.note ? `<span class="n"></span>` : "");
    d.children[2].textContent = nameOf(x) + (x.status === "no" ? "  ✕" : "");
    if (x.note) d.children[3].textContent = x.note;
    d.onclick = () => select(x.id);
    list.appendChild(d);
  }
  drawAll();
}

// ------------------------------------------------------------ controls
$("play").onclick = () => (v.paused ? (windowEnd = null, v.playbackRate = rate, v.play()) : v.pause());
document.querySelectorAll("[data-step]").forEach((b) => (b.onclick = () => step(+b.dataset.step)));
document.querySelectorAll("[data-rate]").forEach((b) => (b.onclick = () => {
  rate = +b.dataset.rate; v.playbackRate = rate;
  document.querySelectorAll("[data-rate]").forEach((x) => x.classList.toggle("on", x === b));
}));
$("loopBtn").onclick = () => { loop = !loop; $("loopBtn").classList.toggle("on", loop); };
$("bYes").onclick = () => setStatus("yes");
$("bNo").onclick = () => setStatus("no");
$("element").onchange = () => {
  const it = item(); if (!it) return;
  it.element = $("element").value;
  if (it.element && it.status == null) it.status = "yes";
  save(); render(); $("element").blur();
};
$("note").oninput = () => { const it = item(); if (!it) return; it.note = $("note").value; save(); render(); };
$("revs").oninput = () => { const it = item(); if (!it) return; it.revs = $("revs").value === "" ? null : +$("revs").value; save(); render(); };
$("bStart").onclick = () => mark("start");
$("bEnd").onclick = () => mark("end");
$("gStart").onclick = () => { const it = item(); if (it?.start != null) { v.pause(); windowEnd = null; seekExact(it.start); } };
$("gEnd").onclick = () => { const it = item(); if (it?.end != null) { v.pause(); windowEnd = null; seekExact(it.end); } };
$("bAdd").onclick = addHere;
$("bDel").onclick = () => {
  const it = item(); if (!it?.added) return;
  S.items = S.items.filter((x) => x.id !== it.id); sel = null; save(); render();
};
$("onlyPending").onchange = render;
function addHere() {
  const id = Math.max(1000, ...S.items.map((x) => x.id)) + 1;
  S.items.push({ id, t: curT, t0: curT - 0.5, t1: curT + 0.5, kind: "added", guess: "Added point", info: "",
                 status: "yes", element: "", note: "", start: null, end: null, revs: null, added: true });
  S.items.sort((a, b) => a.t - b.t);
  sel = id; v.pause(); windowEnd = null; save(); render();
  toast("Point added: choose the element, drag its edges to fit");
}
function download(fmt) {
  const a = document.createElement("a");
  a.href = `/api/export?fmt=${fmt}&_=${Date.now()}`;
  a.download = "";
  document.body.appendChild(a); a.click(); a.remove();
  toast(`Analysis exported (${fmt.toUpperCase()}), also saved in OscarVideoAnalyzer/videos`);
}
$("exportBtn").onclick = () => download("txt");
$("exportJson").onclick = () => download("json");

// zoom on the video
function applyZoom() {
  v.style.transform = `scale(${zoom})`;
  v.style.cursor = zoom > 1 ? "zoom-out" : "zoom-in";
  $("zoomBtn").textContent = `Zoom ${zoom}×`;
  $("zoomBtn").classList.toggle("on", zoom > 1);
}
v.addEventListener("click", (ev) => {
  if (zoom > 1) { zoom = 1; return applyZoom(); }
  const r = v.getBoundingClientRect();
  v.style.transformOrigin = `${((ev.clientX - r.left) / r.width) * 100}% ${((ev.clientY - r.top) / r.height) * 100}%`;
  zoom = 2; applyZoom();
});
$("zoomBtn").onclick = () => { zoom = zoom >= 3 ? 1 : zoom + 1; applyZoom(); };

document.addEventListener("keydown", (e) => {
  if (!$("review").classList.contains("active")) return;
  const typing = ["TEXTAREA", "SELECT", "INPUT"].includes(document.activeElement.tagName);
  if (e.key === "Escape") { document.activeElement.blur(); return; }
  if (typing || e.metaKey || e.ctrlKey) return;
  const k = e.key.toLowerCase();
  const n = e.shiftKey ? 10 : 1;
  if (e.key === " ") { e.preventDefault(); $("play").click(); }
  else if (e.key === "ArrowRight") { e.preventDefault(); step(n); }
  else if (e.key === "ArrowLeft") { e.preventDefault(); step(-n); }
  else if (e.key === "ArrowDown") { e.preventDefault(); move(1); }
  else if (e.key === "ArrowUp") { e.preventDefault(); move(-1); }
  else if (k === "y") setStatus("yes");
  else if (k === "n") setStatus("no");
  else if (k === "s") mark("start");
  else if (k === "d") mark("end");
  else if (k === "a") addHere();
  else if (k === "r") replay();
  else if (k === "l") $("loopBtn").click();
  else if (k === "z") $("zoomBtn").click();
  else if (e.key === "+" || e.key === "=") zoomStrip(-1);
  else if (e.key === "-" || e.key === "_") zoomStrip(1);
});

goHome();

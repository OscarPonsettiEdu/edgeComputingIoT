#include "page.h"

const char kPage[] = R"page(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="theme-color" content="#091017">
<title>IceSense</title>
<style>
:root { --bg:#091017; --card:#111a23; --ink:#eaf3f8; --muted:#8fa3b4; --line:rgba(232,241,246,.09); --ice:#7cc8f5; --ice-2:#d8f3ff; --ok:#8fe0bc; --warn:#ffd08a; --danger:#ff9b8e; }
* { box-sizing:border-box; }
body { margin:0; min-height:100vh; color:var(--ink); background-color:var(--bg); background-image:radial-gradient(130% 55% at 50% -12%,#173a52 0%,rgba(9,16,23,0) 62%); background-repeat:no-repeat; font:15px/1.45 -apple-system,"SF Pro Text","Avenir Next","Segoe UI",Roboto,sans-serif; -webkit-tap-highlight-color:transparent; }
main { max-width:460px; margin:0 auto; padding:16px 16px 56px; }
.num { font-variant-numeric:tabular-nums; }
.top { display:flex; align-items:center; justify-content:space-between; gap:12px; padding:4px 0 8px; }
.brand { display:flex; align-items:center; gap:10px; }
.brand svg { width:40px; height:40px; flex:none; filter:drop-shadow(0 6px 16px rgba(124,200,245,.32)); }
.word { margin:0; font-size:21px; font-weight:700; letter-spacing:-.03em; line-height:1.1; }
.word b { color:var(--ice); font-weight:800; }
.word small { display:block; margin-top:1px; color:var(--muted); font-size:10.5px; font-weight:650; letter-spacing:.14em; text-transform:uppercase; }
.chip { display:inline-flex; align-items:center; gap:7px; margin:0; padding:7px 11px; border-radius:999px; border:1px solid var(--line); color:var(--muted); font-size:12.5px; font-weight:700; white-space:nowrap; }
.chip i { width:8px; height:8px; border-radius:99px; background:currentColor; }
.chip.ready { color:var(--ice-2); }
.chip.live { color:var(--ok); background:rgba(143,224,188,.1); }
.chip.live i { animation:pulse 1.4s ease-in-out infinite; }
.chip.done { color:var(--ok); }
.chip.bad { color:var(--danger); }
@keyframes pulse { 50% { opacity:.2; } }
@media (prefers-reduced-motion:reduce) { .chip.live i { animation:none; } }
.banner { margin:10px 0 0; padding:11px 14px; border-radius:14px; background:rgba(124,200,245,.12); color:var(--ice-2); font-size:14px; }
.banner.bad { background:rgba(255,155,142,.12); color:var(--danger); }
.hero { margin-top:8px; padding:20px 18px 18px; border-radius:22px; border:1px solid rgba(124,200,245,.18); background:linear-gradient(160deg,#18354b 0%,#111a23 70%); }
.hero h1 { margin:0; color:var(--ice); font-size:12px; font-weight:750; letter-spacing:.13em; text-transform:uppercase; }
.big { margin:6px 0 0; font-size:48px; line-height:1; font-weight:750; letter-spacing:-.045em; }
.sub { margin:8px 0 0; color:var(--muted); font-size:14px; }
.sub b { color:var(--ink); font-weight:650; }
.tiles { display:grid; grid-template-columns:repeat(4,1fr); gap:8px; margin-top:16px; }
.tile { min-width:0; padding:10px 4px 9px; border-radius:14px; background:rgba(9,16,23,.5); border:1px solid var(--line); text-align:center; }
.tile b { display:block; font-size:23px; font-weight:720; letter-spacing:-.03em; line-height:1.15; }
.tile span { display:block; color:var(--muted); font-size:11.5px; }
.best { display:grid; gap:6px; margin:14px 0 0; padding:0; list-style:none; font-size:13.5px; }
.best li { display:flex; justify-content:space-between; gap:10px; padding-top:6px; border-top:1px solid var(--line); color:var(--muted); }
.best li b { color:var(--ink); font-weight:650; }
.steps { margin:14px 0 0; padding:0; list-style:none; counter-reset:s; }
.steps li { position:relative; padding:0 0 12px 38px; color:var(--muted); font-size:14px; counter-increment:s; }
.steps li b { display:block; color:var(--ink); font-size:15px; }
.steps li::before { content:counter(s); position:absolute; left:0; top:1px; width:26px; height:26px; border-radius:99px; background:rgba(124,200,245,.16); color:var(--ice); font-weight:750; font-size:13px; line-height:26px; text-align:center; }
button { font:inherit; color:var(--ink); cursor:pointer; }
.primary, .secondary { display:block; width:100%; min-height:52px; margin-top:12px; border-radius:16px; font-size:16px; font-weight:720; }
.primary { border:0; color:#04202f; background:linear-gradient(180deg,#a6e0ff,#5fb4ec); box-shadow:0 10px 26px rgba(95,180,236,.28); }
.secondary { border:1px solid rgba(124,200,245,.35); background:transparent; color:var(--ice-2); }
.stop { border:0; color:#2a0d08; background:linear-gradient(180deg,#ffc2b8,#f08a7c); box-shadow:0 10px 26px rgba(240,138,124,.25); }
.sec { display:flex; align-items:baseline; justify-content:space-between; gap:10px; margin:30px 4px 0; }
.sec h2 { margin:0; font-size:21px; letter-spacing:-.025em; }
.sec span { color:var(--muted); font-size:13px; }
.card { margin-top:12px; padding:16px; border-radius:18px; background:var(--card); border:1px solid var(--line); }
.card h3 { display:flex; align-items:center; gap:8px; margin:0; font-size:15.5px; font-weight:680; }
.tag { margin-left:auto; padding:2px 8px; border-radius:99px; background:rgba(255,208,138,.1); color:var(--warn); font-size:10.5px; font-weight:750; letter-spacing:.06em; text-transform:uppercase; }
.hint { margin:6px 0 0; color:var(--muted); font-size:13px; }
.empty { margin:12px 0 0; color:var(--muted); font-size:13.5px; }
.chart { margin-top:12px; }
.chart svg { display:block; width:100%; height:auto; font:12px -apple-system,"SF Pro Text","Avenir Next","Segoe UI",Roboto,sans-serif; }
.chart text { fill:var(--muted); font-variant-numeric:tabular-nums; }
.chart text.ink { fill:var(--ink); }
.chart [data-k] { cursor:pointer; }
.readout { margin:10px 0 0; min-height:2.9em; padding:9px 11px; border-radius:12px; background:rgba(9,16,23,.55); border:1px solid var(--line); font-size:13px; }
.readout b { font-weight:680; }
.legend { display:flex; flex-wrap:wrap; gap:6px 14px; margin:10px 0 0; color:var(--muted); font-size:12px; }
.legend i { display:inline-block; width:10px; height:10px; margin-right:5px; border-radius:3px; vertical-align:-1px; }
.pill { display:inline-block; min-width:22px; padding:1px 6px; border-radius:7px; font-size:11.5px; font-weight:800; font-style:normal; text-align:center; color:#071510; }
.pill.A { background:#2a9d74; }
.pill.B { background:#c97d33; }
.cases { display:grid; gap:8px; margin:12px 0 0; padding:0; list-style:none; font-size:13px; color:var(--muted); }
.cases li { display:grid; grid-template-columns:34px 1fr; align-items:start; }
.cases b { color:var(--ink); font-weight:650; }
.jrow { display:grid; grid-template-columns:20px 38px 74px 1fr 58px; align-items:center; gap:8px; width:100%; min-height:46px; padding:6px 2px; border:0; border-top:1px solid var(--line); background:transparent; text-align:left; font-size:13.5px; }
.jrow:first-of-type { border-top:0; }
.jrow .n { color:var(--muted); font-weight:700; }
.jrow .v { text-align:right; font-weight:680; line-height:1.15; }
.jrow .v small { display:block; color:var(--muted); font-size:11.5px; font-weight:500; }
.jrow.on { background:rgba(124,200,245,.06); }
.ty { display:flex; align-items:center; gap:6px; min-width:0; font-size:13px; font-weight:600; white-space:nowrap; }
.dot { flex:none; width:8px; height:8px; border-radius:99px; }
.dot.A { background:#2a9d74; }
.dot.B { background:#c97d33; }
.types { margin-top:12px; font-size:13.5px; }
.types p { display:grid; grid-template-columns:1fr 40px 72px 64px; gap:8px; align-items:center; margin:0; padding:9px 0; border-top:1px solid var(--line); }
.types p.h { color:var(--muted); font-size:11px; font-weight:700; border-top:0; padding-top:0; }
.types p > :not(:first-child) { text-align:right; }
.types b { font-weight:700; }
.bar { height:8px; border-radius:99px; background:rgba(232,241,246,.07); overflow:hidden; }
.bar i { display:block; height:100%; border-radius:99px; background:#2a9d74; }
.muted { color:var(--muted); font-size:12.5px; }
.detail { display:grid; grid-template-columns:1fr 1fr; gap:8px; padding:4px 0 12px; }
.detail p { min-width:0; margin:0; padding:9px 11px; border-radius:12px; background:rgba(9,16,23,.5); border:1px solid var(--line); }
.detail p.wide { grid-column:1 / -1; }
.detail span { display:block; color:var(--muted); font-size:11.5px; line-height:1.3; }
.detail b { display:block; margin-top:2px; font-size:16px; font-weight:680; }
.detail em { font-style:normal; color:var(--warn); font-size:10px; font-weight:750; letter-spacing:.06em; text-transform:uppercase; }
.split { display:flex; gap:2px; height:14px; margin-top:14px; border-radius:99px; overflow:hidden; }
.split i { display:block; height:100%; }
.pair { display:flex; justify-content:space-between; gap:12px; margin-top:8px; font-size:13.5px; color:var(--muted); }
.pair b { color:var(--ink); font-size:17px; font-weight:700; margin-right:4px; }
.rows { margin-top:12px; font-size:13px; }
.rows p { display:grid; grid-template-columns:24px 1fr 1fr 1fr; gap:8px; margin:0; padding:7px 0; border-top:1px solid var(--line); }
.rows.spin p { grid-template-columns:18px 64px 1fr 1fr 1fr 1fr; }
.rows.spin b { font-weight:700; }
.rows p.h { color:var(--muted); font-size:11px; font-weight:700; border-top:0; }
details.board { padding:0; }
details.board summary { display:flex; align-items:center; justify-content:space-between; gap:10px; padding:15px 16px; font-weight:680; cursor:pointer; list-style:none; }
details.board summary::-webkit-details-marker { display:none; }
details.board summary span { color:var(--muted); font-size:13px; font-weight:500; }
details.board summary::after { content:"›"; color:var(--muted); font-size:20px; line-height:1; transition:transform .2s; }
details.board[open] summary::after { transform:rotate(90deg); }
.board .in { padding:0 16px 16px; }
.cores { display:flex; flex-wrap:wrap; gap:8px; }
.cores .chip.on { color:var(--ok); }
.cores .chip.off { color:var(--danger); }
.gyro { display:grid; grid-template-columns:repeat(3,1fr); gap:8px; margin-top:12px; }
.gyro p { margin:0; padding:8px 10px; border-radius:12px; background:rgba(9,16,23,.5); border:1px solid var(--line); }
.gyro span { display:block; color:var(--muted); font-size:11px; }
.gyro b { font-size:15px; font-weight:650; }
.btns { display:grid; grid-template-columns:1fr 1fr; gap:8px; margin-top:12px; }
.btns button { min-height:42px; border-radius:12px; border:1px solid var(--line); background:rgba(9,16,23,.5); font-size:14px; font-weight:650; }
#power { color:var(--danger); }
a { color:var(--ice); }
.foot { margin:12px 2px 0; color:var(--muted); font-size:12px; }
</style>
</head>
<body>
<main>
  <header class="top">
    <div class="brand">
      <svg viewBox="0 0 40 40" aria-hidden="true">
        <defs>
          <linearGradient id="lg" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#c4efff"/><stop offset="1" stop-color="#3d93d8"/></linearGradient>
        </defs>
        <rect x="1" y="1" width="38" height="38" rx="12" fill="url(#lg)"/>
        <path d="M7 19A13 8 0 0 1 28.5 9.5" fill="none" stroke="#06253a" stroke-width="2.2" stroke-linecap="round" opacity=".55"/>
        <circle cx="29.6" cy="10.4" r="2.7" fill="#06253a"/>
        <path d="M11.5 26.5V15.5Q11.5 14 13 14H17.5Q19 14 19 15.5V19.5L26.5 22.2Q29 23.1 29 25.4V26.5Z" fill="#06253a"/>
        <path d="M7.5 30H28.5C31 30 32.5 28.6 32.5 26.8" fill="none" stroke="#06253a" stroke-width="2.4" stroke-linecap="round"/>
        <path d="M13.5 26.5V30M26 26.5V30" stroke="#06253a" stroke-width="2"/>
      </svg>
      <p class="word"><b>Ice</b>Sense<small>skate coach</small></p>
    </div>
    <p class="chip" id="chip"><i></i><span>Connecting…</span></p>
  </header>
  <p class="banner" id="banner" hidden></p>
  <div id="hero"></div>
  <div id="metrics"></div>
  <details class="card board" id="board">
    <summary>Board <span id="boardSum">–</span></summary>
    <div class="in">
      <div class="cores">
        <p class="chip off" id="coreM4"><i></i><span>M4</span></p>
        <p class="chip off" id="coreM7"><i></i><span>M7</span></p>
        <p class="chip off" id="coreIMU"><i></i><span>Sensor</span></p>
      </div>
      <div class="gyro">
        <p><span>Gyro X</span><b class="num" id="gx">–</b></p>
        <p><span>Gyro Y</span><b class="num" id="gy">–</b></p>
        <p><span>Gyro Z</span><b class="num" id="gz">–</b></p>
      </div>
      <div class="btns">
        <button id="reboot" type="button">Reboot</button>
        <button id="power" type="button">Power off</button>
      </div>
      <p class="foot"><a id="rawlog" hidden href="/raw">Download raw log</a></p>
    </div>
  </details>
</main>
<script>
// Chart colors pass the palette check on the card surface. Case A and B also
// carry their letter, so color is never the only cue.
const C = { A:"#2a9d74", B:"#c97d33", pre:"#5d6f80", push:"#3987e5", spin:"#9085e9", move:"#3987e5", fall:"#eaf3f8" };
let snap = {}, report = {}, reportText = "", pick = {}, drawn = "", linkOk = true;
// The board sends the report without its events, and the events apart, from
// flash, a page at a time. Only the new ones are fetched, so any length works.
let summary = {}, sumText = "", sid = null, evN = 0;
let ev = { pauses:[], spins:[], jumps:[], falls:[] };
const $ = id => document.getElementById(id);
function lines(text) {
  const out = {};
  text.split("\n").forEach(line => { const i = line.indexOf("="); if (i > 0) out[line.slice(0, i)] = line.slice(i + 1); });
  return out;
}
const N = v => Number(v) || 0;
function num(v, d) { return N(v).toFixed(d); }
function mmss(t) {
  const s = Math.max(0, Math.round(N(t)));
  return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0");
}
function span(s) { return N(s) < 60 ? num(s, 1) + " s" : mmss(s); }
function niceMax(v, step) { return Math.max(step, Math.ceil(v / step) * step); }
function vbar(x, y, w, h, fill) {
  if (h <= 0 || w <= 0) return "";
  const r = Math.min(3, w / 2, h);
  return `<path d="M${x},${y + h}V${y + r}Q${x},${y} ${x + r},${y}H${x + w - r}Q${x + w},${y} ${x + w},${y + r}V${y + h}Z" fill="${fill}"/>`;
}
function hbar(x, y, w, h, fill, extra) {
  if (w <= 0) return "";
  const r = Math.min(3, w, h / 2);
  return `<path d="M${x},${y}H${x + w - r}Q${x + w},${y} ${x + w},${y + r}V${y + h - r}Q${x + w},${y + h} ${x + w - r},${y + h}H${x}Z" fill="${fill}" ${extra || ""}/>`;
}
function svg(w, h, label, body) { return `<div class="chart"><svg viewBox="0 0 ${w} ${h}" role="img" aria-label="${label}">${body}</svg></div>`; }
function readout(key, texts, idle) {
  const i = pick[key];
  return "<p class='readout num'>" + (i != null && texts[i] ? texts[i] : idle) + "</p>";
}
function card(title, body, beta) {
  return "<section class='card'><h3>" + title + (beta ? "<span class='tag'>experimental</span>" : "") + "</h3>" + body + "</section>";
}
function section(title, note, body) {
  return "<div class='sec'><h2>" + title + "</h2><span>" + note + "</span></div>" + body;
}
function caseOf(j) { return j.case === "A" ? "A" : "B"; }
// Jump and spin types come from the board: loop and toe loop by how long the
// sensor skate stays in the air, waltz and salchow by the rotation before the
// landing, upright and sit by the tilt of the free skate.
const TYPES = [["loop", "Loop", "Loop"], ["toe_loop", "Toe loop", "Toe"], ["waltz", "Waltz", "Waltz"], ["salchow", "Salchow", "Salchow"]];
function typeName(j) { const t = TYPES.find(t => t[0] === j.type); return t ? t[1] : "Case " + caseOf(j); }
function typeShort(j) { const t = TYPES.find(t => t[0] === j.type); return t ? t[2] : caseOf(j); }
function typeChip(j) { return `<span class="ty"><i class="dot ${caseOf(j)}"></i>${typeName(j)}</span>`; }
function spinName(p) { return p.type === "sit" ? "Sit" : p.type === "upright" ? "Upright" : "–"; }
function typeCounts(jumps) {
  return TYPES.map(t => [t[1].toLowerCase(), jumps.filter(j => j.type === t[0]).length]).filter(t => t[1]).map(t => t[1] + " " + t[0]).join(" · ");
}
function pl(n, one, many) { return n + " " + (n === 1 ? one : many); }

function heroBody(state, r, elapsed) {
  const live = snap.live === "1", usb = snap.usb === "1";
  if (state === "ready") {
    const taps = ["Three toe taps to start", "On the ice, stand still and tap the toe pick three times. The training starts after the third tap."];
    const steps = usb
      ? [["Tap Start training", "The board waits for the three toe taps in the log the computer sends, as on the ice. The sender can also start a training at once."],
         ["Skate", "Jumps, spins and pushes appear here as they happen, read from the log."],
         ["Three toe taps to finish", "Three more taps in the log, or Stop training here. The report stays on the board until the next training."]]
      : live
      ? [["Tap Start training", "The board waits for the skater. The Wi-Fi stays on, so this page follows the training live."],
         taps,
         ["Skate", "Jumps, spins and pushes appear here as they happen, read from the skate with the sensor."],
         ["Three toe taps to finish", "Stand still and tap three times, or tap Stop training here. The report stays on the board until the next training."]]
      : [["Tap Start training", "The Wi-Fi turns off and the board waits for the skater."],
         taps,
         ["Skate", "Jumps, spins and pushes are read from the skate with the sensor."],
         ["Three toe taps to finish", "Stand still, tap three times, then join the IceSense Wi-Fi again for the results."]];
    return "<section class='hero'><h1>Ready</h1><p class='big'>Let's skate</p><ol class='steps'>" +
      steps.map(t => "<li><b>" + t[0] + "</b>" + t[1] + "</li>").join("") + "</ol>" +
      "<button class='primary' id='start' type='button'>Start training</button></section>";
  }
  const jumps = r.jumps || [], spins = r.spins || [], falls = r.falls || [];
  const c = r.counts || {};
  const tiles = "<div class='tiles'>" +
    [[N(c.jumps), "jumps"], [N(c.spins), "spins"], [N(r.pushes), "pushes"], [N(c.falls), "falls"]]
      .map(t => "<div class='tile'><b class='num'>" + t[0] + "</b><span>" + t[1] + "</span></div>").join("") + "</div>";
  if (state === "training" && snap.waiting === "1") {
    return "<section class='hero'><h1>Ready on the ice</h1><p class='big'>Three toe taps</p>" +
      "<p class='sub'>Stand still and tap the toe pick three times. The training starts after the third tap.</p>" +
      "<p class='hint'>Keep this page open with the screen on: the phone speaks and vibrates when the taps arrive.</p>" +
      (live ? "<button class='primary stop' id='stop' type='button'>Cancel</button>" : "") + "</section>";
  }
  if (state === "training") {
    return "<section class='hero'><h1>Training</h1><p class='big num'>" + mmss(elapsed) + "</p>" +
      "<p class='sub'>" + (!elapsed ? "Waiting for the first samples." : live ? "Measuring live. Three toe taps or Stop training end it." : "Measuring. Three toe taps end the training.") + "</p>" + tiles +
      (live ? "<button class='primary stop' id='stop' type='button'>Stop training</button>" : "") + "</section>";
  }
  const best = [];
  const tall = jumps.filter(j => j.case === "A" && j.height_ok).sort((a, b) => N(b.height_cm) - N(a.height_cm))[0];
  if (tall) best.push(["Highest jump", typeName(tall).toLowerCase() + ", " + num(tall.height_cm, 1) + " cm"]);
  const longSpin = spins.slice().sort((a, b) => N(b.dur) - N(a.dur))[0];
  if (longSpin) best.push(["Longest spin", spinName(longSpin).toLowerCase() + ", " + num(longSpin.dur, 1) + " s, " + num(longSpin.turns, 1) + " turns"]);
  const fast = spins.slice().sort((a, b) => N(b.rpm_peak) - N(a.rpm_peak))[0];
  if (fast) best.push(["Fastest spin", num(fast.rpm_peak, 0) + " rpm at its peak"]);
  return "<section class='hero'><h1>" + (state === "interrupted" ? "Partial results" : "Training results") + "</h1>" +
    "<p class='big num'>" + mmss(r.dur_s) + "</p>" +
    "<p class='sub num'><b>" + mmss(r.active_s) + "</b> moving · <b>" + mmss(r.still_s) + "</b> still</p>" + tiles +
    (best.length ? "<ul class='best num'>" + best.map(b => "<li>" + b[0] + "<b>" + b[1] + "</b></li>").join("") + "</ul>" : "") +
    "<button class='secondary' id='newer' type='button'>New training session</button></section>";
}

// The whole training on one time axis: when the skater moved, spun, jumped, fell.
function timelineBody(r) {
  const dur = Math.max(N(r.dur_s), 1);
  const W = 340, L = 54, R = 8, T = 4, LH = 26, H = T + 3 * LH + 20;
  const x = t => L + (W - L - R) * Math.min(Math.max(N(t), 0), dur) / dur;
  const steps = [15, 30, 60, 120, 300, 600, 900, 1800, 3600];
  const tick = steps.find(s => dur / s <= 5) || 3600;
  let s = "";
  for (let t = 0; t <= dur + 1e-6; t += tick) {
    s += `<line x1="${x(t)}" x2="${x(t)}" y1="${T}" y2="${T + 3 * LH}" stroke="rgba(232,241,246,${t ? .06 : .2})"/><text x="${x(t)}" y="${H - 4}" text-anchor="${t ? "middle" : "start"}">${mmss(t)}</text>`;
  }
  ["Moving", "Spins", "Jumps"].forEach((name, i) => { s += `<text x="0" y="${T + i * LH + LH / 2 + 4}">${name}</text>`; });
  const tips = [];
  const lane = i => T + i * LH + LH / 2;
  const pauses = (r.pauses || []).slice().sort((a, b) => N(a.t) - N(b.t));
  let from = 0;
  const moving = [];
  pauses.forEach(p => { if (N(p.t) > from) moving.push([from, N(p.t)]); from = N(p.t) + N(p.dur); });
  if (from < dur) moving.push([from, dur]);
  moving.forEach(m => { s += `<rect x="${x(m[0])}" y="${lane(0) - 5}" width="${Math.max(x(m[1]) - x(m[0]) - 1, 1)}" height="10" rx="5" fill="${C.move}"/>`; });
  pauses.forEach(p => {
    tips.push(`<b>Pause</b> ${mmss(p.t)}–${mmss(N(p.t) + N(p.dur))}, ${num(p.dur, 0)} s still.`);
    s += `<rect data-k="tl" data-i="${tips.length - 1}" x="${x(p.t)}" y="${lane(0) - 12}" width="${Math.max(x(N(p.t) + N(p.dur)) - x(p.t), 14)}" height="24" fill="transparent"/>`;
  });
  (r.spins || []).forEach((p, i) => {
    tips.push(`<b>Spin ${i + 1}</b>, ${spinName(p).toLowerCase()}, at ${mmss(p.t)}: ${num(p.dur, 1)} s, ${num(p.turns, 1)} turns, ${num(p.rpm, 0)} rpm on average, ${num(p.rpm_peak, 0)} at the peak.`);
    const w = Math.max(x(N(p.t) + N(p.dur)) - x(p.t), 5);
    s += `<rect x="${x(p.t)}" y="${lane(1) - 5}" width="${w}" height="10" rx="5" fill="${C.spin}"/>`;
    s += `<rect data-k="tl" data-i="${tips.length - 1}" x="${x(p.t) - 4}" y="${lane(1) - 12}" width="${w + 8}" height="24" fill="transparent"/>`;
  });
  (r.jumps || []).forEach((j, i) => {
    const c = caseOf(j);
    tips.push(`<b>Jump ${i + 1}</b>, ${typeName(j).toLowerCase()}, at ${mmss(j.t)}` + (c === "A" && j.height_ok ? `: ${num(j.height_cm, 1)} cm, ${num(j.flight_s, 2)} s in the air.` : ", not measured: it takes off from the other skate."));
    s += `<circle cx="${x(j.t)}" cy="${lane(2)}" r="5" fill="${C[c]}" stroke="#111a23" stroke-width="2"/>`;
    s += `<rect data-k="tl" data-i="${tips.length - 1}" x="${x(j.t) - 7}" y="${lane(2) - 12}" width="14" height="24" fill="transparent"/>`;
  });
  (r.falls || []).forEach(f => {
    tips.push(`<b>Fall</b> at ${mmss(f.t)}. Not counted as a jump.`);
    const cx = x(f.t), cy = lane(2);
    s += `<path d="M${cx - 5},${cy - 5}l10,10m0,-10l-10,10" stroke="${C.fall}" stroke-width="2.4" stroke-linecap="round"/>`;
    s += `<rect data-k="tl" data-i="${tips.length - 1}" x="${cx - 7}" y="${cy - 12}" width="14" height="24" fill="transparent"/>`;
  });
  const jumps = r.jumps || [];
  const legend = "<p class='legend'>" +
    ["A", "B"].filter(c => jumps.some(j => caseOf(j) === c)).map(c => `<span><i style="background:${C[c]};border-radius:99px"></i>jump ${c}</span>`).join("") +
    ((r.falls || []).length ? `<span><i style="background:${C.fall}"></i>fall</span>` : "") +
    (pauses.length ? "<span>gaps in Moving are pauses</span>" : "") + "</p>";
  return card("Timeline", svg(W, H, "Training timeline", s) + legend + readout("tl", tips, "Tap a spin, a jump or a pause."));
}

function jumpsSection(r) {
  const jumps = r.jumps || [], falls = r.falls || [];
  const intro = "<ul class='cases'><li><i class='pill A'>A</i><span><b>Takeoff from the sensor skate</b> (loop, toe loop). Flight, height and turns are measured.</span></li>" +
    "<li><i class='pill B'>B</i><span><b>Takeoff from the other skate</b> (waltz, salchow). Counted, but flight, height and turns cannot be measured.</span></li></ul>";
  const tallest = jumps.reduce((m, j) => j.case === "A" && j.height_ok ? Math.max(m, N(j.height_cm)) : m, 0);
  const rows = jumps.map((j, i) => {
    const c = caseOf(j), on = pick.jump === i;
    const ok = c === "A" && j.height_ok;
    const bar = ok ? `<div class="bar"><i style="width:${(100 * N(j.height_cm) / Math.max(tallest, 1)).toFixed(1)}%"></i></div>`
      : `<span class="muted">${c === "A" ? "out of range" : "not measured"}</span>`;
    const val = ok ? `${num(j.height_cm, 1)} cm<small>${num(j.flight_s, 2)} s</small>` : "–";
    let out = `<button class="jrow${on ? " on" : ""}" type="button" data-k="jump" data-i="${i}" aria-expanded="${on}"><span class="n">${i + 1}</span><span class="num">${mmss(j.t)}</span>${typeChip(j)}${bar}<span class="v num">${val}</span></button>`;
    if (on) {
      const f = (v, label, beta, wide) => `<p${wide ? " class='wide'" : ""}><span>${label}${beta ? " <em>exp.</em>" : ""}</span><b class="num">${v}</b></p>`;
      out += "<div class='detail'>" +
        f((j.air_cap ? "≥ " : "") + num(j.skate_air_s, 2) + " s", "Sensor skate off the ice") +
        (c === "A" ? f(num(j.flight_s, 3) + " s", "Flight") + f(j.height_ok ? num(j.height_cm, 1) + " cm" : "–", "Height") +
          f(num(j.turns, 2), "Turns in flight", 1) + f(num(j.turns_pre, 2), "Turns before takeoff", 1) : "") +
        (j.sat ? f("yes", "Gyro at full scale, turns are a lower bound", 0, 1) : "") + "</div>";
    }
    return out;
  }).join("");
  const fallNote = falls.length ? "<p class='hint num'>" + pl(falls.length, "fall", "falls") + " at " + falls.map(f => mmss(f.t)).join(", ") + ", not counted as jumps.</p>" : "";
  const list = card("Every jump", "<p class='hint'>Bar: height against the highest jump. Tap a jump for its details.</p>" +
    (rows ? "<div style='margin-top:8px'>" + rows + "</div>" : "<p class='empty'>No jumps.</p>") + fallNote);
  const note = jumps.length ? typeCounts(jumps) + (falls.length ? " · " + pl(falls.length, "fall", "falls") : "") : "none yet";
  return section("Jumps", note, (jumps.length ? typesBody(jumps, intro) : "") + list + (jumps.length ? trendBody(r) + turnsBody(jumps) : ""));
}

// One row per jump type: how many, and for case A the mean and best height.
function typesBody(jumps, intro) {
  const rows = TYPES.map(t => {
    const list = jumps.filter(j => j.type === t[0]);
    if (!list.length) return "";
    const h = list.filter(j => j.case === "A" && j.height_ok).map(j => N(j.height_cm));
    const mean = h.length ? num(h.reduce((m, v) => m + v, 0) / h.length, 1) + " cm" : "–";
    const best = h.length ? num(Math.max(...h), 1) + " cm" : "–";
    return `<p>${typeChip(list[0])}<b class="num">${list.length}</b><span class="num">${mean}</span><span class="num">${best}</span></p>`;
  }).join("");
  const other = jumps.filter(j => !TYPES.some(t => t[0] === j.type)).length;
  return card("By type", "<p class='hint'>The type comes from the skate data. On 38 jumps of the session notes all types are right. Height only for loop and toe loop.</p>" +
    "<div class='types'><p class='h'><span>Type</span><span>Jumps</span><span>Mean height</span><span>Best</span></p>" + rows + "</div>" +
    (other ? "<p class='hint num'>" + pl(other, "jump", "jumps") + " without a type.</p>" : "") + intro);
}

// Height of the case A jumps over the training: does the skater jump lower
// at the end? First third against last third, and a straight trend line.
function trendBody(r) {
  const a = (r.jumps || []).filter(j => j.case === "A" && j.height_ok);
  const head = "<p class='hint'>Loop and toe loop only: their height is measured. Do the last jumps go lower than the first ones?</p>";
  if (a.length < 6) return card("Height over the training", head + `<p class='empty'>Needs at least 6 loops or toe loops; this training has ${a.length}.</p>`, 1);
  const hs = a.map(j => N(j.height_cm)), ts = a.map(j => N(j.t));
  const n = hs.length, k = Math.floor(n / 3);
  const avg = v => v.reduce((m, x) => m + x, 0) / v.length;
  const first = avg(hs.slice(0, k)), last = avg(hs.slice(n - k));
  const mean = avg(hs);
  const spread = Math.sqrt(hs.reduce((m, h) => m + (h - mean) * (h - mean), 0) / (n - 1));
  const tm = avg(ts);
  const den = ts.reduce((m, t) => m + (t - tm) * (t - tm), 0);
  const slope = den > 0 ? ts.reduce((m, t, i) => m + (t - tm) * (hs[i] - mean), 0) / den : 0;
  const dur = Math.max(N(r.dur_s), ts[n - 1], 1);
  const W = 340, L = 30, R = 8, T = 8, PH = 110, H = T + PH + 22;
  const top = niceMax(Math.max(...hs), 5);
  const x = t => L + (W - L - R) * Math.min(Math.max(t, 0), dur) / dur;
  const y = v => T + PH - PH * Math.min(v, top) / top;
  let s = "";
  for (let v = 0; v <= top; v += top > 20 ? 10 : 5) {
    s += `<line x1="${L}" x2="${W - R}" y1="${y(v)}" y2="${y(v)}" stroke="rgba(232,241,246,${v ? .06 : .25})"/><text x="${L - 5}" y="${y(v) + 4}" text-anchor="end">${v}</text>`;
  }
  const y0 = mean + slope * (0 - tm), y1 = mean + slope * (dur - tm);
  s += `<line x1="${x(0)}" x2="${x(dur)}" y1="${y(y0)}" y2="${y(y1)}" stroke="#eaf3f8" stroke-opacity=".55" stroke-width="2" stroke-dasharray="5 4"/>`;
  const tips = [];
  a.forEach((j, i) => {
    const toe = j.type === "toe_loop";
    s += `<circle cx="${x(ts[i])}" cy="${y(hs[i])}" r="4.5" fill="${toe ? "#111a23" : C.A}" stroke="${C.A}" stroke-width="2"/>`;
    s += `<rect data-k="ht" data-i="${i}" x="${x(ts[i]) - 8}" y="${T}" width="16" height="${PH}" fill="transparent"/>`;
    tips.push(`<b>${typeName(j)}</b> at ${mmss(j.t)}: ${num(hs[i], 1)} cm, ${num(j.flight_s, 2)} s in the air.`);
  });
  s += `<text x="${L}" y="${H - 4}">0:00</text><text x="${W - R}" y="${H - 4}" text-anchor="end">${mmss(dur)}</text>`;
  const change = last - first, pct = first > 0 ? 100 * change / first : 0;
  const verdict = Math.abs(change) < spread / 2 ? "About the same height from start to end."
    : change < 0 ? `The last jumps are ${num(-change, 1)} cm lower (${num(pct, 0)}%).` : `The last jumps are ${num(change, 1)} cm higher (+${num(pct, 0)}%).`;
  return card("Height over the training", head + svg(W, H, "Height of each loop and toe loop over the training", s) +
    "<p class='legend'><span><i style='background:" + C.A + ";border-radius:99px'></i>loop</span><span><i style='border:2px solid " + C.A + ";border-radius:99px;width:10px;height:10px;box-sizing:border-box'></i>toe loop</span><span>dashed: trend</span></p>" +
    `<div class="pair num"><span><b>${num(first, 1)}</b>cm, first ${k}</span><span><b>${num(last, 1)}</b>cm, last ${k}</span></div>` +
    `<p class="hint num">${verdict} Trend ${slope >= 0 ? "+" : "−"}${num(Math.abs(slope * 600), 1)} cm per 10 min. One jump differs from the next by about ±${num(spread, 1)} cm, so smaller changes are noise.</p>` +
    readout("ht", tips, "Tap a jump for its height."), 1);
}

function turnsBody(jumps) {
  // "n": the jump number. "k" is taken: it is the event kind from /events.
  const all = jumps.map((j, i) => Object.assign({}, j, { n: i + 1 }));
  const a = all.filter(j => j.case === "A");
  const head = "<p class='hint'>Loop and toe loop only. Green: turns in the air. Grey: the 0.8 s on the ice before takeoff, entry included. The dashed line is one turn.</p>";
  if (!a.length) return card("Turns per jump", head + "<p class='empty'>No case A jumps.</p>", 1);
  const W = 340, L = 100, R = 78, RH = 24, T = 4;
  const H = T + a.length * RH + 18;
  const top = niceMax(Math.max(1.5, ...a.map(j => N(j.turns) + N(j.turns_pre))), 0.5);
  const x = v => L + (W - L - R) * Math.min(v, top) / top;
  let s = "";
  for (let v = 0; v <= top + 1e-6; v += 0.5) {
    s += `<line x1="${x(v)}" x2="${x(v)}" y1="${T}" y2="${H - 16}" stroke="rgba(232,241,246,${v === 1 ? .45 : v ? .06 : .25})"${v === 1 ? " stroke-dasharray='3 3'" : ""}/><text x="${x(v)}" y="${H - 3}" text-anchor="middle">${v}</text>`;
  }
  const tips = [];
  a.forEach((j, i) => {
    const fl = N(j.turns), pre = N(j.turns_pre), yy = T + i * RH;
    s += hbar(L, yy + 7, x(fl) - L, RH - 14, C.A);
    if (pre > 0) s += hbar(x(fl) + 2, yy + 7, x(fl + pre) - x(fl) - 2, RH - 14, C.pre);
    s += `<text x="4" y="${yy + RH / 2 + 4}" class="ink">${j.n}</text><text x="22" y="${yy + RH / 2 + 4}">${typeShort(j)} · ${mmss(j.t)}</text>`;
    s += `<text x="${W - 2}" y="${yy + RH / 2 + 4}" text-anchor="end"><tspan class="ink">${num(fl, 2)}</tspan> + ${num(pre, 2)}</text>`;
    s += `<rect data-k="turn" data-i="${i}" x="0" y="${yy}" width="${W}" height="${RH}" fill="transparent"/>`;
    tips.push(`<b>Jump ${j.n}</b>, ${typeName(j).toLowerCase()}, at ${mmss(j.t)}: ${num(fl, 2)} turns in ${num(j.flight_s, 2)} s of flight, ${num(fl * 60 / Math.max(N(j.flight_s), 0.01), 0)} rpm. ${num(pre, 2)} turns in the 0.8 s before takeoff.` +
      (j.sat ? " The gyroscope hit full scale: lower bound." : ""));
  });
  const b = all.filter(j => j.case !== "A");
  return card("Turns per jump", head + svg(W, H, "Turns per case A jump", s) +
    "<p class='legend'><span>values: in the air + before takeoff</span></p>" + readout("turn", tips, "Tap a jump for its turns.") +
    (b.length ? "<p class='hint num'>Waltz and salchow, not measured: jump " + b.map(j => j.n).join(", ") + ".</p>" : ""), 1);
}

function spinsSection(r) {
  const spins = r.spins || [];
  if (!spins.length) return section("Spins", "none yet", card("Every spin", "<p class='empty'>No spins.</p>"));
  const W = 340, L = 62, R = 64, RH = 26, T = 4;
  const H = T + spins.length * RH + 18;
  const top = niceMax(Math.max(...spins.map(p => N(p.turns))), 2);
  const x = v => L + (W - L - R) * Math.min(v, top) / top;
  let s = "";
  const stepV = top > 10 ? 5 : 2;
  for (let v = 0; v <= top; v += stepV) {
    s += `<line x1="${x(v)}" x2="${x(v)}" y1="${T}" y2="${H - 16}" stroke="rgba(232,241,246,${v ? .06 : .25})"/><text x="${x(v)}" y="${H - 3}" text-anchor="middle">${v}</text>`;
  }
  spins.forEach((p, i) => {
    const yy = T + i * RH;
    s += hbar(L, yy + 7, x(N(p.turns)) - L, RH - 14, C.spin);
    s += `<text x="4" y="${yy + RH / 2 + 4}" class="ink">${i + 1}</text><text x="20" y="${yy + RH / 2 + 4}">${mmss(p.t)}</text>`;
    s += `<text x="${W - 2}" y="${yy + RH / 2 + 4}" text-anchor="end"><tspan class="ink">${num(p.turns, 1)}</tspan> · ${num(p.dur, 1)} s</text>`;
  });
  const total = spins.reduce((m, p) => m + N(p.turns), 0);
  const up = spins.filter(p => p.type === "upright").length, sit = spins.filter(p => p.type === "sit").length;
  return section("Spins", (up ? up + " upright · " : "") + (sit ? sit + " sit · " : "") + num(total, 0) + " turns",
    card("Every spin", "<p class='hint'>Bar: turns. Right: turns · duration. Checked on 21 spins with counted turns, mean error about half a turn. Upright or sit comes from the tilt of the free skate: 20 of 21 right on the session notes. A wide upright spin with the free foot held out level can read as sit.</p>" +
      svg(W, H, "Turns per spin", s) +
      "<div class='rows spin num'><p class='h'><span>#</span><span>Type</span><span>Time</span><span>Turns</span><span>rpm</span><span>Peak</span></p>" +
      spins.map((p, i) => `<p><span>${i + 1}</span><span>${spinName(p)}</span><span>${num(p.dur, 1)} s</span><span>${num(p.turns, 1)}${p.sat ? "+" : ""}</span><b>${num(p.rpm, 0)}</b><span>${num(p.rpm_peak, 0)}</span></p>`).join("") +
      "</div><p class='hint'>rpm: average turns per minute over the spin. Peak: the fastest second." +
      (spins.some(p => p.sat) ? " +: the gyroscope hit full scale, a lower bound." : "") + "</p>"));
}

function skatingSection(r) {
  const act = N(r.active_s), still = N(r.still_s), tot = Math.max(act + still, 1);
  const pauses = r.pauses || [];
  const move = card("Moving and still",
    "<p class='hint'>Every 2 s of the training is moving or still. Ten still seconds in a row make a pause.</p>" +
    `<div class="split"><i style="width:${(100 * act / tot).toFixed(1)}%;background:${C.move}"></i><i style="flex:1;background:rgba(232,241,246,.16)"></i></div>` +
    `<div class="pair num"><span><b>${mmss(act)}</b>moving</span><span><b>${mmss(still)}</b>still</span></div>` +
    (pauses.length ? "<div class='rows num'><p class='h'><span>#</span><span>From</span><span>To</span><span>Length</span></p>" +
      pauses.map((p, i) => `<p><span>${i + 1}</span><span>${mmss(p.t)}</span><span>${mmss(N(p.t) + N(p.dur))}</span><span>${num(p.dur, 0)} s</span></p>`).join("") + "</div>"
      : "<p class='empty'>No pauses.</p>"));
  return section("Skating", pl(N(r.pushes), "push", "pushes"), move + pushBody(r));
}

function pushBody(r) {
  const c = r.cadence || {};
  const n = c.n || [];
  const step = N(c.s) || 10;
  const dur = Math.max(N(r.dur_s) || n.length * step, 1);
  const head = "<p class='hint'>Only the skate with the sensor: the other skate's pushes are not seen, and doubling is not reliable. Not counted in spins and for 2 s after a landing.</p>" +
    `<div class="pair num"><span><b>${N(r.pushes)}</b>pushes</span><span><b>${num(r.push_per_min, 1)}</b>per minute moving</span></div>`;
  if (!n.length) return card("Pushes", head + "<p class='empty'>No pushes yet.</p>", 1);
  const W = 340, L = 28, R = 6, T = 8, PH = 96, H = T + PH + 20;
  const x = t => L + (W - L - R) * Math.min(t, dur) / dur;
  const len = i => i < n.length - 1 ? step : Math.max(dur - i * step, 1);
  const rate = n.map((v, i) => v * 60 / len(i));
  const top = niceMax(Math.max(...rate), 10);
  const y = v => T + PH - PH * v / top;
  let s = "";
  (r.pauses || []).forEach(p => {
    s += `<rect x="${x(p.t)}" y="${T}" width="${Math.max(x(N(p.t) + N(p.dur)) - x(p.t), 1)}" height="${PH}" fill="rgba(232,241,246,.06)"/>`;
  });
  [0, top / 2, top].forEach(v => {
    s += `<line x1="${L}" x2="${W - R}" y1="${y(v)}" y2="${y(v)}" stroke="rgba(232,241,246,${v ? .08 : .25})"/><text x="${L - 5}" y="${y(v) + 4}" text-anchor="end">${v}</text>`;
  });
  const tips = [];
  n.forEach((v, i) => {
    const x0 = x(i * step), x1 = x(i * step + len(i));
    s += vbar(x0 + 1, y(rate[i]), Math.max(x1 - x0 - 2, 1), T + PH - y(rate[i]), C.push);
    s += `<rect data-k="cad" data-i="${i}" x="${x0}" y="${T}" width="${x1 - x0}" height="${PH}" fill="transparent"/>`;
    tips.push(`<b>${mmss(i * step)}–${mmss(i * step + len(i))}</b>: ${pl(v, "push", "pushes")}, ${num(rate[i], 0)} per minute.`);
  });
  s += `<text x="${L}" y="${H - 4}">0:00</text><text x="${(L + W - R) / 2}" y="${H - 4}" text-anchor="middle">${mmss(dur / 2)}</text><text x="${W - R}" y="${H - 4}" text-anchor="end">${mmss(dur)}</text>`;
  return card("Pushes", head + svg(W, H, "Pushes per minute over the training", s) +
    "<p class='legend'><span><i style='background:" + C.push + "'></i>pushes per minute, " + step + " s steps</span>" +
    ((r.pauses || []).length ? "<span><i style='background:rgba(232,241,246,.18)'></i>pause</span>" : "") + "</p>" +
    readout("cad", tips, "Tap a bar for its pushes."), 1);
}

function draw() {
  const state = linkOk ? snap.state || "ready" : "nolink";
  const elapsed = snap.fed ? Math.round(N(snap.fed) / 500) : 0;
  const chip = $("chip");
  chip.className = "chip " + ({ ready:"ready", training:"live", results:"done", interrupted:"bad", nolink:"bad" }[state] || "");
  chip.querySelector("span").textContent = { ready:"Ready", training:snap.waiting === "1" ? "Waiting for taps" : "Training " + mmss(elapsed), results:"Results", interrupted:"Interrupted", nolink:"No link" }[state] || state;
  const m4 = snap.m4 === "1", m7 = snap.m7 === "1", imu = snap.sensor === "1";
  [["coreM4", m4], ["coreM7", m7], ["coreIMU", imu]].forEach(c => { $(c[0]).className = "chip " + (c[1] ? "on" : "off"); });
  $("boardSum").textContent = linkOk ? [m4 ? "M4 on" : "M4 off", m7 ? "M7 on" : "M7 off", imu ? "sensor ok" : "no sensor"].join(" · ") : "no link";
  $("rawlog").hidden = snap.raw !== "1" || !(N(snap.raw_bytes) > 0);
  if (state === "nolink") return;
  const key = state + "|" + (state === "training" ? elapsed + "|" + snap.waiting : "") + "|" + reportText + "|" + JSON.stringify(pick);
  if (key === drawn) return;
  drawn = key;
  const r = report || {};
  $("hero").innerHTML = heroBody(state, r, elapsed);
  const has = state !== "ready" && N(r.dur_s) > 0;
  $("metrics").innerHTML = has ? timelineBody(r) + jumpsSection(r) + spinsSection(r) + skatingSection(r) : "";
  if ($("start")) $("start").onclick = () => { unlockVoice(); post("/start"); };
  if ($("stop")) $("stop").onclick = () => { if (confirm("Stop the training and close the report?")) post("/stop"); };
  if ($("newer")) $("newer").onclick = () => { unlockVoice(); if (confirm("Start a new training session? This report is deleted.")) post("/new"); };
}
// When three toe taps start or end the training the phone beeps, says it and
// vibrates. Browsers play sound only after a touch on the page, so Start and
// New training session unlock it, and the page must stay open with the screen
// on. iPhones do not vibrate from a web page. The board has no internet, so
// only voices installed on the phone are used.
let wasWaiting = false, audio = null;
function unlockVoice() {
  try {
    if (!audio) audio = new (window.AudioContext || window.webkitAudioContext)();
    audio.resume();
  } catch (err) {}
  if ("speechSynthesis" in window) {
    const u = new SpeechSynthesisUtterance(" ");
    u.volume = 0;
    speechSynthesis.speak(u);
  }
}
function beep() {
  if (!audio) return;
  try {
    [0, 0.22].forEach(at => {
      const o = audio.createOscillator(), g = audio.createGain(), t = audio.currentTime + at;
      o.frequency.value = 880;
      g.gain.setValueAtTime(0.0001, t);
      g.gain.exponentialRampToValueAtTime(0.4, t + 0.02);
      g.gain.exponentialRampToValueAtTime(0.0001, t + 0.16);
      o.connect(g).connect(audio.destination);
      o.start(t);
      o.stop(t + 0.18);
    });
  } catch (err) {}
}
function announce(text) {
  if (navigator.vibrate) navigator.vibrate([300, 120, 300]);
  beep();
  if (!("speechSynthesis" in window)) return;
  const voices = speechSynthesis.getVoices();
  const u = new SpeechSynthesisUtterance(text);
  u.lang = "en-US";
  u.voice = voices.find(v => v.localService && /^en/i.test(v.lang)) || voices.find(v => v.localService) || null;
  speechSynthesis.cancel();
  setTimeout(() => speechSynthesis.speak(u), 450);
}
// Start: the board stops waiting. End: a training seen here closes and the
// board says the toe taps closed it, not Stop on the page or the sender.
let wasTraining = false;
function watchTaps() {
  const waiting = snap.state === "training" && snap.waiting === "1";
  const training = snap.state === "training" && !waiting;
  if (wasWaiting && training) announce("Start training signal received");
  if (wasTraining && snap.state === "results" && snap.tap_end === "1") announce("Stop training signal received");
  wasWaiting = waiting;
  wasTraining = training;
}
async function post(path) {
  const banner = $("banner");
  try {
    const res = await fetch(path, { method:"POST" });
    banner.className = "banner";
    banner.textContent = await res.text();
  } catch (err) {
    banner.className = "banner bad";
    banner.textContent = "The board did not answer.";
  }
  banner.hidden = false;
}
async function tick() {
  try {
    snap = lines(await (await fetch("/status")).text());
    watchTaps();
    const body = await (await fetch("/report")).text();
    if (body !== sumText) { try { summary = JSON.parse(body); sumText = body; } catch (err) {} }
    if (summary.sid !== sid) {
      sid = summary.sid;
      ev = { pauses:[], spins:[], jumps:[], falls:[] };
      evN = 0;
      pick = {};
    }
    for (let k = 0; k < 20 && evN < N(summary.events); ++k) {
      const page = JSON.parse(await (await fetch("/events?from=" + evN)).text());
      if (page.sid !== sid || !page.ev || !page.ev.length) break;
      page.ev.forEach(e => { const list = { p:ev.pauses, s:ev.spins, j:ev.jumps, f:ev.falls }[e.k]; if (list) list.push(e); });
      evN += page.ev.length;
    }
    report = Object.assign({}, summary, ev);
    reportText = sumText + "|" + evN;
    const preview = lines(await (await fetch("/preview")).text());
    $("gx").textContent = preview.gx || "–";
    $("gy").textContent = preview.gy || "–";
    $("gz").textContent = preview.gz || "–";
    linkOk = true;
    if (snap.state === "interrupted") {
      $("banner").hidden = false;
      $("banner").className = "banner bad";
      $("banner").textContent = "The previous session was cut off, so this report is partial. A new training session replaces it.";
    }
  } catch (err) {
    linkOk = false;
  }
  draw();
}
$("metrics").addEventListener("click", e => {
  const hit = e.target.closest("[data-k]");
  if (!hit) return;
  const k = hit.dataset.k, i = Number(hit.dataset.i);
  if (pick[k] === i && k === "jump") delete pick[k]; else pick[k] = i;
  draw();
});
$("reboot").onclick = () => { if (confirm("Reboot the board?")) post("/reboot"); };
$("power").onclick = () => { if (confirm("Power the board off?")) post("/poweroff"); };
draw();
setInterval(tick, 1000);
tick();
</script>
</body>
</html>
)page";

const char* icesPage() { return kPage; }

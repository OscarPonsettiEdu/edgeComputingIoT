#include "page.h"

const char kPage[] = R"page(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>IceSense</title>
<style>
:root { --bg:#0c1218; --card:rgba(20,30,40,.92); --ink:#e7f2f8; --muted:#8ea3b5; --ice:#8fd4ff; --ice-2:#d8f3ff; --line:rgba(232,241,246,.1); --danger:#ff9b8e; --ok:#9ee6c3; }
* { box-sizing:border-box; }
body { margin:0; color:var(--ink); font:16px/1.45 "Avenir Next","Segoe UI",sans-serif; background:radial-gradient(900px 420px at 50% -80px,#1c3c52 0%,rgba(12,18,24,0) 70%),var(--bg); }
main { max-width:440px; margin:0 auto; padding:28px 20px 48px; }
.top { display:flex; align-items:center; justify-content:space-between; gap:12px; }
.tools { display:flex; align-items:center; justify-content:flex-end; flex-wrap:wrap; gap:8px; }
.brand { display:flex; align-items:center; gap:8px; }
.brand svg { width:30px; height:30px; }
.brand p { margin:0; font-size:22px; font-weight:650; letter-spacing:-.045em; }
.brand span { color:var(--ice); }
.core, .activity { display:inline-flex; align-items:center; gap:6px; margin:0; padding:7px 9px; border-radius:999px; border:1px solid var(--line); color:var(--muted); font-size:12px; font-weight:700; }
.core i, .activity i { width:7px; height:7px; border-radius:99px; background:currentColor; }
.core.on, .activity.ready { color:var(--ok); background:rgba(158,230,195,.12); }
.core.off, .activity.bad { color:var(--danger); }
.activity.live { color:var(--ice-2); background:rgba(143,212,255,.16); }
button { font:inherit; border-radius:14px; border:1px solid var(--line); background:transparent; color:var(--ink); min-height:48px; }
#reboot, #power { min-height:36px; border:0; border-radius:999px; padding:8px 12px; font-size:13px; font-weight:700; }
#reboot { background:#ffd400; color:#241c04; }
#power { background:#ffb4a8; color:#2a1210; }
.card { margin-top:14px; padding:16px; background:var(--card); border:1px solid var(--line); border-radius:18px; }
.tag { display:inline-block; margin-left:0; padding:2px 8px; border-radius:99px; font-size:11px; font-weight:700; color:var(--muted); border:1px solid var(--line); }
.tag.ok { color:var(--ok); }
.tag.try { color:#ffe0b0; }
h2 { display:flex; align-items:center; flex-wrap:wrap; gap:8px; margin:0 0 8px; font-size:15px; }
.num { font-variant-numeric:tabular-nums; }
.hint, .empty { margin:0; color:var(--muted); font-size:13px; }
.empty { margin-top:12px; }
.stats, .fields { display:grid; grid-template-columns:1fr 1fr; gap:8px; margin-top:12px; }
.stats .stat:only-child, .fields p:last-child:nth-child(odd) { grid-column:1 / -1; }
.stat, .fields p { min-width:0; margin:0; padding:10px 12px; border-radius:14px; background:rgba(143,212,255,.08); border:1px solid var(--line); }
.stat b, .fields b { display:block; font-size:18px; font-weight:650; letter-spacing:-.03em; overflow-wrap:anywhere; }
.stat span, .fields span { display:block; margin-top:2px; color:var(--muted); font-size:12px; line-height:1.3; }
.event { margin-top:12px; padding:12px; border-radius:14px; border:1px solid var(--line); background:rgba(7,14,20,.45); }
.event header { display:flex; align-items:center; justify-content:space-between; gap:8px; }
.event header b { font-size:14px; }
.when { margin:6px 0 0; color:var(--muted); font-size:13px; }
.pill { font-style:normal; padding:3px 8px; border-radius:99px; font-size:11px; font-weight:700; }
.pill.a { color:#08202c; background:var(--ok); }
.pill.b { color:#2a2110; background:#ffe0b0; }
.sheet { margin-top:12px; }
.row { display:grid; grid-template-columns:28px 1fr 1fr 1fr; gap:8px; align-items:baseline; padding:8px 0; border-bottom:1px solid var(--line); font-size:13px; }
.row.head { color:var(--muted); font-size:11px; font-weight:700; }
.track { height:8px; margin-top:10px; border-radius:99px; background:rgba(232,241,246,.08); }
.track i { display:block; height:100%; border-radius:99px; background:var(--ice); }
.track i.b { background:#ffe0b0; }
.actions { display:grid; gap:10px; margin-top:18px; }
#start, #newer { background:var(--ice); color:#08202c; border-color:var(--ice); font-weight:650; }
.banner { margin-top:14px; padding:12px 14px; border-radius:12px; background:rgba(143,212,255,.12); color:var(--ice-2); }
.axis { display:grid; grid-template-columns:18px 1fr; gap:8px; margin-top:6px; }
.axis b { font-variant-numeric:tabular-nums; }
a { color:var(--ice); }
.group { margin:22px 4px 0; font-size:12px; letter-spacing:.12em; text-transform:uppercase; color:var(--muted); }
.chart { margin-top:12px; }
.chart svg { display:block; width:100%; height:auto; font:12px "Avenir Next","Segoe UI",sans-serif; }
.chart text { fill:var(--muted); font-variant-numeric:tabular-nums; }
.chart text.ink { fill:var(--ink); }
.chart [data-k] { cursor:pointer; }
.readout { margin:8px 0 0; min-height:2.9em; padding:8px 10px; border-radius:12px; background:rgba(7,14,20,.45); border:1px solid var(--line); font-size:13px; }
.legend { display:flex; flex-wrap:wrap; gap:6px 14px; margin:8px 0 0; color:var(--muted); font-size:12px; }
.legend i { display:inline-block; width:10px; height:10px; margin-right:5px; border-radius:3px; vertical-align:-1px; }
</style>
</head>
<body>
<main>
  <header class="top">
    <div class="brand">
      <svg viewBox="0 0 32 32" aria-hidden="true">
        <path d="M16 2.5 L28 9.4 V22.6 L16 29.5 L4 22.6 V9.4 Z" fill="rgba(143,212,255,.14)" stroke="#8fd4ff" stroke-width="1.6"/>
        <path d="M16 7.5 V24.5 M9 12.2 L23 19.8 M23 12.2 L9 19.8" stroke="#d8f3ff" stroke-width="1.35" stroke-linecap="round"/>
      </svg>
      <p><span>Ice</span> Sense</p>
    </div>
    <div class="tools">
      <p class="core off" id="coreM4"><i></i><span>M4 Off</span></p>
      <p class="core off" id="coreM7"><i></i><span>M7 Off</span></p>
      <button id="reboot" type="button">reboot</button>
      <button id="power" type="button">power off</button>
      <p class="activity" id="activity"><i></i><span>Connecting…</span></p>
    </div>
  </header>
  <p class="banner" id="banner" hidden></p>
  <div class="actions">
    <button id="start" type="button">Start training</button>
    <button id="newer" type="button" hidden>New training session</button>
  </div>
  <p class="banner" id="live" hidden></p>
  <div id="metrics"></div>
  <section class="card">
    <h2>Gyroscope</h2>
    <div class="axis"><span>X</span><b id="gx">–</b></div>
    <div class="axis"><span>Y</span><b id="gy">–</b></div>
    <div class="axis"><span>Z</span><b id="gz">–</b></div>
  </section>
  <p><a id="rawlog" hidden href="/raw">Download raw log</a></p>
</main>
<script>
const specs = [
  [0, "1 Active and still", "ok"],
  [2, "3 Spins", "ok"],
  [3, "4 Jumps", "ok"],
  [6, "6 Flight and height", "ok"],
  [1, "2 Push cadence, instrumented skate", "try"],
  [4, "5 Landing", "try"],
  [7, "7 Turns per jump", "try"]
];
let snap = {};
let report = null;
function lines(text) {
  const out = {};
  text.split("\n").forEach(line => { const i = line.indexOf("="); if (i > 0) out[line.slice(0, i)] = line.slice(i + 1); });
  return out;
}
function tag(kind) { return kind === "ok" ? "reliable" : "experimental"; }
function num(v, d) { return (Number(v) || 0).toFixed(d); }
function card(title, kind, body) {
  return "<section class='card'><h2>" + title + "<span class='tag " + kind + "'>" + tag(kind) + "</span></h2>" + body + "</section>";
}
function stat(value, label) {
  return "<div class='stat'><b class='num'>" + value + "</b><span>" + label + "</span></div>";
}
function field(value, label) {
  return "<p><span>" + label + "</span><b class='num'>" + value + "</b></p>";
}
function activeBody(r) {
  const pauses = r.pauses || [];
  const rows = pauses.map((p, i) => {
    const start = Number(p.t) || 0;
    const dur = Number(p.dur) || 0;
    return "<div class='row'><b>" + (i + 1) + "</b><span class='num'>" + num(start, 2) + " s</span><span class='num'>" + num(start + dur, 2) + " s</span><span class='num'>" + num(dur, 2) + " s</span></div>";
  }).join("");
  const list = pauses.length
    ? "<div class='sheet'><div class='row head'><b>#</b><span>Start</span><span>End</span><span>Duration</span></div>" + rows + "</div>"
    : "<p class='empty'>No pauses.</p>";
  return "<p class='hint'>Seconds the skate was moving, seconds it was still, and every pause from start to end.</p><div class='stats'>" +
    stat(num(r.active_s, 2) + " s", "Active") + stat(num(r.still_s, 2) + " s", "Still") + "</div>" + list;
}
function spinBody(r) {
  const spins = r.spins || [];
  const items = spins.map((s, i) => {
    return "<article class='event'><header><b>Spin " + (i + 1) + "</b><span class='num'>start " + num(s.t, 2) + " s</span></header><div class='fields'>" +
      field(num(s.dur, 2) + " s", "Duration") +
      field(num(s.turns, 2), "Turns") +
      field(num(s.rpm, 0), "Average rpm") +
      field(num(s.rpm_peak, 0), "Peak rpm") +
      field(num(s.w_max, 0) + " dps", "Peak rotation") +
      field(s.sat ? "yes, turns are a lower bound" : "no", "Gyro at full scale") +
      "</div></article>";
  }).join("");
  return "<p class='hint'>One box per spin. Turns and rpm are checked on 21 spins with counted turns, mean error 0.6 turns. Duration stays valid when the gyroscope saturates.</p><div class='stats'>" +
    stat(String(spins.length), "Spins") + "</div>" + (items || "<p class='empty'>No spins.</p>");
}
function jumpBody(r) {
  const jumps = r.jumps || [];
  const falls = r.falls || [];
  const items = jumps.map((j, i) => {
    const caseA = j.case === "A";
    const measured = caseA
      ? field(num(j.flight_s, 3) + " s", "Flight") +
        field(num(j.height_cm, 1) + " cm", j.height_ok ? "Height, case A" : "Height out of range, not reliable") +
        field(num(j.turns, 2), "Turns in flight") +
        field(num(j.turns_pre, 2), "Turns in the 0.8 s before takeoff")
      : field("–", "Flight, height and turns: not measured in case B");
    return "<article class='event'><header><b>Jump " + (i + 1) + "</b><i class='pill " + (caseA ? "a" : "b") + "'>case " + (j.case || "?") + "</i></header>" +
      "<p class='when num'>Landing at " + num(j.t, 2) + " s</p><div class='fields'>" +
      field((j.air_cap ? "≥ " : "") + num(j.skate_air_s, 2) + " s", j.air_cap ? "Instrumented skate off the ice, at the 1.4 s search limit" : "Instrumented skate off the ice") +
      measured +
      field(j.sat ? "yes, turns are a lower bound" : "no", "Gyro at full scale") +
      field(num(j.land_index, 1) + " dps", "Landing index: rotation spread after the landing, lower is cleaner") +
      field(num(j.land_energy, 4) + " g²", "Vibration in the first second, 5–20 Hz") +
      field(num(j.land_peaks, 0), "Extra impacts above 6 g") +
      "</div></article>";
  }).join("");
  const fallList = falls.length
    ? "<p class='num'>Falls at " + falls.map(f => num(f.t, 2) + " s").join(", ") + ". A fall is not counted as a jump.</p>"
    : "";
  return "<p class='hint'>One box per jump. Case A: the instrumented skate left the ice last, so its time off the ice is the flight. Case B (waltz, salchow): that skate was already in the air at the takeoff, so flight, height and turns cannot be measured from it.</p><div class='stats'>" +
    stat(String(jumps.length), "Jumps") + stat(String(falls.length), "Falls") + "</div>" + fallList + (items || "<p class='empty'>No jumps.</p>");
}
function flightBody(r) {
  const jumps = r.jumps || [];
  const maxFlight = jumps.reduce((m, j) => j.case === "A" ? Math.max(m, Number(j.flight_s) || 0) : m, 0);
  const rows = jumps.map((j, i) => {
    const caseA = j.case === "A";
    const flight = caseA ? Number(j.flight_s) || 0 : 0;
    const pct = maxFlight > 0 ? (100 * flight / maxFlight) : 0;
    const values = caseA
      ? field(num(j.flight_s, 3) + " s", "Flight") +
        field(num(j.height_cm, 1) + " cm", j.height_ok ? "Height, case A" : "Height out of range, not reliable")
      : field("–", "Not measured: the instrumented skate did not take off");
    return "<article class='event'><header><b>Jump " + (i + 1) + "</b><span class='num'>" + num(j.t, 2) + " s</span></header>" +
      "<div class='track'><i class='" + (caseA ? "a" : "b") + "' style='width:" + pct.toFixed(1) + "%'></i></div><div class='fields'>" +
      values +
      field(caseA ? "A, blade left last" : "B, skate already in the air", "Takeoff") +
      "</div></article>";
  }).join("");
  return "<p class='hint'>Flight time and height of every case A jump. Bar length is flight time compared with the longest case A jump in this session. Case B jumps are listed without a value.</p>" +
    (rows || "<p class='empty'>No jumps.</p>");
}
// Experimental charts. Colors pass the palette check on the card surface;
// case A and B also carry their letter, so color is never the only cue.
const caseColor = { A: "#2a9d74", B: "#c97d33" };
const preColor = "#5d6f80";
// Landing index of clean landings in sessions 1-3, in dps: single jumps,
// outside combinations, without the two annotated bad landings (200 and 328 dps).
// Case B settles about twice as high as case A, so each case has its own range.
const cleanBand = { A: [30, 74], B: [36, 139] };
// A combination cuts the window before the next takeoff. Under this it is not
// comparable with a full 0.6 s window.
const fullWindowS = 0.55;
let pick = {};
function mmss(t) {
  const s = Math.max(0, Math.round(Number(t) || 0));
  return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0");
}
function niceMax(v, step) { return Math.max(step, Math.ceil(v / step) * step); }
// Bar with a rounded data end and a square end on the baseline.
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
function readout(key, texts, idle) {
  const i = pick[key];
  return "<p class='readout num'>" + (i != null && texts[i] ? texts[i] : idle) + "</p>";
}
function pushBody(r) {
  const c = r.cadence || {};
  const n = c.n || [];
  const step = Number(c.s) || 10;
  const dur = Math.max(Number(r.dur_s) || n.length * step, 1);
  const head = "<p class='hint'>Pushes of the instrumented skate only: the other skate is not seen. Doubling the count is not reliable, feet do not always alternate. Pushes are not counted during spins and for 2 s after a landing.</p><div class='stats'>" +
    stat(String(r.pushes || 0), "Pushes, instrumented skate") + stat(num(r.push_per_min, 1), "Per minute of active time") + "</div>";
  if (!n.length) return head + "<p class='empty'>No cadence yet.</p>";
  const W = 340, L = 28, R = 6, T = 8, PH = 96, strip = T + PH + 10, H = strip + 30;
  const x = t => L + (W - L - R) * Math.min(t, dur) / dur;
  const span = i => i < n.length - 1 ? step : Math.max(dur - i * step, 1);
  const rate = n.map((v, i) => v * 60 / span(i));
  const top = niceMax(Math.max(...rate), 10);
  const y = v => T + PH - PH * v / top;
  let svg = "";
  (r.pauses || []).forEach(p => {
    svg += `<rect x="${x(p.t)}" y="${T}" width="${Math.max(x(p.t + p.dur) - x(p.t), 1)}" height="${PH}" fill="rgba(232,241,246,.06)"/>`;
  });
  [0, top / 2, top].forEach(v => {
    svg += `<line x1="${L}" x2="${W - R}" y1="${y(v)}" y2="${y(v)}" stroke="rgba(232,241,246,${v ? .08 : .25})"/>` +
      `<text x="${L - 5}" y="${y(v) + 4}" text-anchor="end">${v}</text>`;
  });
  const tips = [];
  n.forEach((v, i) => {
    const x0 = x(i * step), x1 = x(i * step + span(i));
    svg += vbar(x0 + 1, y(rate[i]), Math.max(x1 - x0 - 2, 1), T + PH - y(rate[i]), "#4fa3d9");
    svg += `<rect data-k="cad" data-i="${i}" x="${x0}" y="${T}" width="${x1 - x0}" height="${PH + 22}" fill="transparent"><title>${mmss(i * step)}: ${v} push${v === 1 ? "" : "es"}</title></rect>`;
    tips.push(`${mmss(i * step)}–${mmss(i * step + span(i))}: ${v} push${v === 1 ? "" : "es"}, ${num(rate[i], 0)} per minute.`);
  });
  (r.spins || []).forEach(s => {
    svg += `<rect x="${x(s.t)}" y="${strip - 3}" width="${Math.max(x(s.t + s.dur) - x(s.t), 3)}" height="6" rx="3" fill="#a9b8c6"/>`;
  });
  (r.jumps || []).forEach(j => {
    svg += `<circle cx="${x(j.t)}" cy="${strip}" r="4" fill="${caseColor[j.case] || preColor}" stroke="#141e28" stroke-width="2"/>`;
  });
  (r.falls || []).forEach(f => {
    svg += `<path d="M${x(f.t) - 4},${strip - 4}l8,8m0,-8l-8,8" stroke="#ff9b8e" stroke-width="2"/>`;
  });
  svg += `<text x="${L}" y="${H - 4}">0:00</text><text x="${(L + W - R) / 2}" y="${H - 4}" text-anchor="middle">${mmss(dur / 2)}</text><text x="${W - R}" y="${H - 4}" text-anchor="end">${mmss(dur)}</text>`;
  return head + `<div class="chart"><svg viewBox="0 0 ${W} ${H}" role="img" aria-label="Pushes per minute in ${step} s steps over the training">${svg}</svg></div>` +
    "<p class='legend'><span><i style='background:#4fa3d9'></i>pushes / min, " + step + " s steps</span>" +
    ((r.spins || []).length ? "<span><i style='background:#a9b8c6'></i>spin</span>" : "") +
    ["A", "B"].filter(c => (r.jumps || []).some(j => (j.case === "A" ? "A" : "B") === c))
      .map(c => "<span><i style='background:" + caseColor[c] + ";border-radius:99px'></i>jump " + c + "</span>").join("") +
    ((r.falls || []).length ? "<span><i style='background:#ff9b8e'></i>fall</span>" : "") +
    ((r.pauses || []).length ? "<span><i style='background:rgba(232,241,246,.18)'></i>pause</span>" : "") + "</p>" +
    readout("cad", tips, "Tap a bar for its pushes.");
}
function landBody(r) {
  const jumps = r.jumps || [];
  const head = "<p class='hint'>Rotation spread 0.4–1 s after the landing, in dps: how much the body still swings once the blade is down. Lower is cleaner. Compare a jump only with its own case: clean case B landings settle about twice as high as case A. The grey band is the range of clean landings in sessions 1–3. No threshold yet.</p>";
  if (!jumps.length) return head + "<p class='empty'>No jumps.</p>";
  const W = 340, L = 80, R = 40, RH = 24, T = 4;
  const H = T + jumps.length * RH + 18;
  const top = niceMax(Math.max(200, ...jumps.map(j => Number(j.land_index) || 0)), 50);
  const x = v => L + (W - L - R) * Math.min(v, top) / top;
  let svg = "";
  for (let v = 0; v <= top; v += top > 300 ? 100 : 50) {
    svg += `<line x1="${x(v)}" x2="${x(v)}" y1="${T}" y2="${H - 16}" stroke="rgba(232,241,246,${v ? .06 : .25})"/><text x="${x(v)}" y="${H - 3}" text-anchor="middle">${v}</text>`;
  }
  const tips = [];
  jumps.forEach((j, i) => {
    const c = j.case === "A" ? "A" : "B";
    const band = cleanBand[c];
    const v = Number(j.land_index) || 0;
    const win = j.land_win_s == null ? 0.6 : Number(j.land_win_s);
    const short = win < fullWindowS;
    const yy = T + i * RH;
    svg += `<rect x="${x(band[0])}" y="${yy + 4}" width="${x(band[1]) - x(band[0])}" height="${RH - 8}" rx="3" fill="rgba(232,241,246,.09)"/>`;
    svg += hbar(L, yy + 8, x(v) - L, RH - 16, caseColor[c], short ? "fill-opacity='.4'" : "");
    svg += `<text x="4" y="${yy + RH / 2 + 4}" class="ink">${i + 1}</text><text x="22" y="${yy + RH / 2 + 4}">${c} · ${mmss(j.t)}</text>`;
    svg += `<text x="${W - 2}" y="${yy + RH / 2 + 4}" text-anchor="end" class="ink">${num(v, 0)}${v > band[1] ? " ↑" : ""}${short ? "*" : ""}</text>`;
    svg += `<rect data-k="land" data-i="${i}" x="0" y="${yy}" width="${W}" height="${RH}" fill="transparent"><title>Jump ${i + 1}: ${num(v, 0)} dps</title></rect>`;
    tips.push(`Jump ${i + 1}, case ${c}, landing at ${mmss(j.t)}: ${num(v, 0)} dps. Clean case ${c} landings: ${band[0]}–${band[1]} dps.` +
      (v > band[1] ? " Above that range." : "") +
      (short ? ` Window ${num(win, 2)} s, cut by the next takeoff of a combination: not comparable.` : ""));
  });
  const anyShort = jumps.some(j => j.land_win_s != null && Number(j.land_win_s) < fullWindowS);
  return head + `<div class="chart"><svg viewBox="0 0 ${W} ${H}" role="img" aria-label="Landing index per jump">${svg}</svg></div>` +
    "<p class='legend'><span><i style='background:" + caseColor.A + "'></i>case A</span><span><i style='background:" + caseColor.B + "'></i>case B</span><span><i style='background:rgba(232,241,246,.18)'></i>clean range of the case</span><span>↑ above it</span>" +
    (anyShort ? "<span>* faded: window cut by a combination</span>" : "") + "</p>" +
    readout("land", tips, "Tap a jump for its landing.");
}
function turnsBody(r) {
  const jumps = (r.jumps || []).map((j, i) => Object.assign({ k: i + 1 }, j));
  const a = jumps.filter(j => j.case === "A");
  const b = jumps.filter(j => j.case !== "A");
  const head = "<p class='hint'>Case A jumps only. In flight: rotation from takeoff to landing. Before takeoff: the 0.8 s on the ice before the blade leaves, entry and wind-up included. The line marks one turn, a single.</p>";
  const rest = b.length ? "<p class='hint num' style='margin-top:8px'>Case B, not measured: jump " + b.map(j => j.k).join(", ") + ".</p>" : "";
  if (!a.length) return head + "<p class='empty'>No case A jumps.</p>" + rest;
  const W = 340, L = 80, R = 76, RH = 24, T = 4;
  const H = T + a.length * RH + 18;
  const top = niceMax(Math.max(1.5, ...a.map(j => (Number(j.turns) || 0) + (Number(j.turns_pre) || 0))), 0.5);
  const x = v => L + (W - L - R) * Math.min(v, top) / top;
  let svg = "";
  for (let v = 0; v <= top + 1e-6; v += 0.5) {
    svg += `<line x1="${x(v)}" x2="${x(v)}" y1="${T}" y2="${H - 16}" stroke="rgba(232,241,246,${v === 1 ? .45 : v ? .06 : .25})"${v === 1 ? " stroke-dasharray='3 3'" : ""}/><text x="${x(v)}" y="${H - 3}" text-anchor="middle">${v}</text>`;
  }
  const tips = [];
  a.forEach((j, i) => {
    const fl = Number(j.turns) || 0, pre = Number(j.turns_pre) || 0;
    const yy = T + i * RH;
    svg += hbar(L, yy + 7, x(fl) - L, RH - 14, caseColor.A);
    if (pre > 0) svg += hbar(x(fl) + 2, yy + 7, x(fl + pre) - x(fl) - 2, RH - 14, preColor);
    svg += `<text x="4" y="${yy + RH / 2 + 4}" class="ink">${j.k}</text><text x="22" y="${yy + RH / 2 + 4}">A · ${mmss(j.t)}</text>`;
    svg += `<text x="${W - 2}" y="${yy + RH / 2 + 4}" text-anchor="end"><tspan class="ink">${num(fl, 2)}</tspan> + ${num(pre, 2)}</text>`;
    svg += `<rect data-k="turn" data-i="${i}" x="0" y="${yy}" width="${W}" height="${RH}" fill="transparent"><title>Jump ${j.k}: ${num(fl, 2)} turns in flight</title></rect>`;
    tips.push(`Jump ${j.k} at ${mmss(j.t)}: ${num(fl, 2)} turns in ${num(j.flight_s, 2)} s of flight, ${num(fl * 60 / Math.max(Number(j.flight_s) || 1, 0.01), 0)} rpm. ${num(pre, 2)} turns in the 0.8 s before takeoff.` +
      (j.sat ? " The gyroscope hit full scale: lower bound." : ""));
  });
  return head + `<div class="chart"><svg viewBox="0 0 ${W} ${H}" role="img" aria-label="Turns per case A jump">${svg}</svg></div>` +
    "<p class='legend'><span><i style='background:" + caseColor.A + "'></i>in flight</span><span><i style='background:" + preColor + "'></i>0.8 s before takeoff</span><span>values: flight + before</span></p>" +
    readout("turn", tips, "Tap a jump for its turns.") + rest;
}
function draw() {
  const state = snap.state || "ready";
  const banner = document.getElementById("banner");
  if (state === "interrupted" && banner.hidden) {
    banner.hidden = false;
    banner.textContent = "The previous session was cut off. This report is partial. New training session replaces it.";
  }
  const act = document.getElementById("activity");
  act.className = "activity " + (state === "training" ? "live" : state === "results" || state === "interrupted" ? "ready" : "");
  const elapsed = snap.fed ? Math.round(Number(snap.fed) / 500) : 0;
  act.querySelector("span").textContent = state === "training" ? "training " + elapsed + " s" : state;
  const live = document.getElementById("live");
  if (state === "training") {
    live.hidden = false;
    live.textContent = elapsed ? "Receiving samples, " + elapsed + " s" : "Training is on. Waiting for the first samples.";
  } else {
    live.hidden = true;
  }
  ["M4", "M7"].forEach(name => {
    const on = snap[name.toLowerCase()] === "1";
    const el = document.getElementById("core" + name);
    el.className = "core " + (on ? "on" : "off");
    el.querySelector("span").textContent = name + (on ? " On" : " Off");
  });
  const raw = document.getElementById("rawlog");
  raw.hidden = snap.raw !== "1" || !(Number(snap.raw_bytes) > 0);
  document.getElementById("start").hidden = state === "training" || state === "results" || state === "interrupted";
  document.getElementById("newer").hidden = state !== "results" && state !== "interrupted";
  const r = report || {};
  const body = { 0: activeBody, 1: pushBody, 2: spinBody, 3: jumpBody, 4: landBody, 6: flightBody, 7: turnsBody };
  const cards = kind => specs.filter(spec => (spec[2] === "ok") === (kind === "ok")).map(spec => card(spec[1], spec[2], body[spec[0]](r))).join("");
  const reliable = cards("ok");
  const experimental = cards("try");
  document.getElementById("metrics").innerHTML =
    "<h2 class='group'>Reliable</h2>" + reliable + "<h2 class='group'>Experimental</h2>" + experimental;
}
async function post(path) {
  const res = await fetch(path, {method: "POST"});
  const text = await res.text();
  const banner = document.getElementById("banner");
  banner.hidden = false;
  banner.textContent = text;
}
async function tick() {
  try {
    const status = await fetch("/status");
    snap = lines(await status.text());
    const body = await (await fetch("/report")).text();
    try { report = JSON.parse(body); } catch (err) { report = report || {}; }
    const preview = lines(await (await fetch("/preview")).text());
    document.getElementById("gx").textContent = preview.gx || "–";
    document.getElementById("gy").textContent = preview.gy || "–";
    document.getElementById("gz").textContent = preview.gz || "–";
    draw();
  } catch (err) {
    document.getElementById("activity").querySelector("span").textContent = "No link";
  }
}
document.getElementById("metrics").addEventListener("click", e => {
  const hit = e.target.closest("[data-k]");
  if (!hit) return;
  pick[hit.dataset.k] = Number(hit.dataset.i);
  draw();
});
document.getElementById("start").onclick = () => post("/start");
document.getElementById("newer").onclick = () => post("/new");
document.getElementById("reboot").onclick = () => post("/reboot");
document.getElementById("power").onclick = () => post("/poweroff");
draw();
setInterval(tick, 1000);
tick();
</script>
</body>
</html>
)page";

const char* icesPage() { return kPage; }

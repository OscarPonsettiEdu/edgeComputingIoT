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
.bins { display:grid; grid-template-columns:repeat(auto-fill,minmax(76px,1fr)); gap:6px; margin:10px 0 0; padding:0; list-style:none; }
.bins li { min-width:0; padding:6px 7px; border-radius:10px; background:rgba(143,212,255,.06); border:1px solid var(--line); }
.bins b { display:block; font-size:13px; }
.bins span { display:block; color:var(--muted); font-size:10px; line-height:1.25; }
.scale { display:flex; justify-content:space-between; gap:8px; margin-top:4px; color:var(--muted); font-size:11px; }
.actions { display:grid; gap:10px; margin-top:18px; }
#start, #newer { background:var(--ice); color:#08202c; border-color:var(--ice); font-weight:650; }
.banner { margin-top:14px; padding:12px 14px; border-radius:12px; background:rgba(143,212,255,.12); color:var(--ice-2); }
.axis { display:grid; grid-template-columns:18px 1fr; gap:8px; margin-top:6px; }
.axis b { font-variant-numeric:tabular-nums; }
.hist { display:flex; align-items:flex-end; gap:2px; height:72px; margin-top:12px; padding-top:4px; border-bottom:1px solid var(--line); }
.hist i { flex:1 1 0; min-width:0; display:block; background:linear-gradient(#d8f3ff,#8fd4ff); border-radius:2px 2px 0 0; }
a { color:var(--ice); }
.group { margin:22px 4px 0; font-size:12px; letter-spacing:.12em; text-transform:uppercase; color:var(--muted); }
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
  [5, "6 Chatter", "ok"],
  [6, "7 Flight and height", "ok"],
  [1, "2 Push cadence", "try"],
  [4, "5 Landing", "try"],
  [7, "8 Turns and rpm", "try"],
  [8, "9 Consistency", "try"]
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
  return "<p class='hint'>One box per spin. Duration stays valid when the gyroscope saturates.</p><div class='stats'>" +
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
      field(num(j.skate_air_s, 3) + " s", "Instrumented skate off the ice") +
      measured +
      field(j.sat ? "yes, turns are a lower bound" : "no", "Gyro at full scale") +
      field(num(j.land_std_w, 2) + " dps", "Rotation in the first second, std") +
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
function chatterBody(r) {
  const c = r.chatter || {};
  const hist = c.hist || [];
  const peak = hist.reduce((m, v) => Math.max(m, Number(v) || 0), 0);
  const bars = hist.map(v => {
    const h = peak > 0 ? Math.round(64 * (Number(v) || 0) / peak) : 0;
    return "<i style='height:" + h + "px'></i>";
  }).join("");
  const bins = hist.map((v, i) => {
    const lo = (i * 0.05).toFixed(2);
    const label = i === hist.length - 1 ? "≥ " + lo + " g" : lo + "–" + ((i + 1) * 0.05).toFixed(2) + " g";
    return "<li><b class='num'>" + (Number(v) || 0) + "</b><span>" + label + "</span></li>";
  }).join("");
  const chart = hist.length
    ? "<div class='hist'>" + bars + "</div><div class='scale'><span>0 g</span><span>0.80 g</span><span>≥ 1.55 g</span></div><ul class='bins'>" + bins + "</ul>"
    : "<p class='empty'>No glide windows.</p>";
  return "<p class='hint'>Blade chatter on glides. Median and quartiles, then every 0.05 g bin of high-pass RMS. The last bin collects 1.55 g and above. The count is the number of 0.5 s windows.</p><div class='stats'>" +
    stat(String(c.windows || 0), "Glide windows") +
    stat(num(c.median, 4) + " g", "Median RMS") +
    stat(num(c.p25, 4) + " g", "25th percentile") +
    stat(num(c.p75, 4) + " g", "75th percentile") +
    "</div>" + chart;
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
  const k = r.consistency || {};
  function trend(name, n, mean, std, slope, unit) {
    const count = Number(n) || 0;
    const head = name + " n=" + count + " mean " + num(mean, 2) + " " + unit + ", std " + num(std, 2);
    const line = num(slope, 3) + " " + unit + " per jump";
    if (count <= 6) {
      return head + ". Line " + line + " is not a trend: six or fewer jumps are moved by one short one";
    }
    return head + ", slope " + line;
  }
  const blocks = {
    1: (r.pushes || 0) + " pushes, " + num(r.push_per_min, 1) + " / min on active time, last 10 s " + num(r.push_last_per_min, 1),
    4: "Extra impacts above 6 g between 0.4 s and 1 s after the landing. Later strokes are not counted.",
    7: "Turns in flight run from takeoff to landing, case A jumps only. Turns before takeoff are the 0.8 s on the ice before the blade leaves, and they do not include the flight. Spin turns are on each spin row.",
    8: trend("Height", k.height_n, k.height_mean, k.height_std, k.height_slope, "cm") + ". " + trend("Landing", k.quality_n, k.quality_mean, k.quality_std, k.quality_slope, "extra impacts")
  };
  const reliableBody = { 0: activeBody, 2: spinBody, 3: jumpBody, 5: chatterBody, 6: flightBody };
  function textCard(spec) {
    return card(spec[1], spec[2], "<p class='num'>" + blocks[spec[0]] + "</p>");
  }
  const reliable = specs.filter(spec => spec[2] === "ok").map(spec => card(spec[1], spec[2], reliableBody[spec[0]](r))).join("");
  const experimental = specs.filter(spec => spec[2] !== "ok").map(textCard).join("");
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

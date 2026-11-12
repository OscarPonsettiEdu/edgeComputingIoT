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
.tag { display:inline-block; margin-left:8px; padding:2px 8px; border-radius:99px; font-size:11px; font-weight:700; color:var(--muted); border:1px solid var(--line); }
.tag.ok { color:var(--ok); }
.tag.try { color:#ffe0b0; }
h2 { margin:0 0 8px; font-size:15px; }
.num { font-variant-numeric:tabular-nums; }
table { width:100%; border-collapse:collapse; font-size:13px; }
td, th { text-align:left; padding:4px 0; border-bottom:1px solid var(--line); }
.actions { display:grid; gap:10px; margin-top:18px; }
#start, #newer { background:var(--ice); color:#08202c; border-color:var(--ice); font-weight:650; }
.banner { margin-top:14px; padding:12px 14px; border-radius:12px; background:rgba(143,212,255,.12); color:var(--ice-2); }
.axis { display:grid; grid-template-columns:18px 1fr; gap:8px; margin-top:6px; }
.axis b { font-variant-numeric:tabular-nums; }
.hist { display:flex; align-items:flex-end; gap:2px; height:36px; margin-top:8px; }
.hist i { flex:1; display:block; background:var(--ice); }
a { color:var(--ice); }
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
  <section class="card" id="metrics"></section>
  <section class="card">
    <h2>Gyroscope</h2>
    <div class="axis"><span>X</span><b id="gx">–</b></div>
    <div class="axis"><span>Y</span><b id="gy">–</b></div>
    <div class="axis"><span>Z</span><b id="gz">–</b></div>
  </section>
  <p><a id="rawlog" hidden href="/raw">Download raw log</a></p>
</main>
<script>
const labels = [
  ["1 Active and still", "ok"],
  ["2 Push cadence", "try"],
  ["3 Spins", "ok"],
  ["4 Jumps", "ok"],
  ["5 Landing", "try"],
  ["6 Chatter", "ok"],
  ["7 Flight and height", "ok"],
  ["8 Turns and rpm", "try"],
  ["9 Consistency", "try"]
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
function draw() {
  const state = snap.state || "ready";
  const banner = document.getElementById("banner");
  if (state === "interrupted" && banner.hidden) {
    banner.hidden = false;
    banner.textContent = "The previous session was cut off. This report is partial. New training session replaces it.";
  }
  const act = document.getElementById("activity");
  act.className = "activity " + (state === "training" ? "live" : state === "results" || state === "interrupted" ? "ready" : "");
  act.querySelector("span").textContent = state;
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
  const pauses = (r.pauses || []).map(p => num(p.t, 0) + "–" + num(p.t + p.dur, 0) + " s").join(", ") || "none";
  const spins = (r.spins || []).map(s => num(s.t, 1) + " s, " + num(s.dur, 1) + " s, " + num(s.turns, 1) + " turns, " + num(s.rpm, 0) + " rpm").join("<br>") || "none";
  const jumps = (r.jumps || []).map(j => {
    const height = j.height_ok ? num(j.height_cm, 0) + " cm" : "height hidden";
    return num(j.t, 1) + " s " + j.case + " " + num(j.flight_s, 2) + " s " + height + ", " + num(j.turns, 2) + " turns, landing " + num(j.land_index, 2);
  }).join("<br>") || "none";
  const c = r.chatter || {};
  const k = r.consistency || {};
  const hist = c.hist || [];
  const peak = hist.reduce((m, v) => Math.max(m, v), 1);
  const bars = "<span class='hist'>" + hist.map(v => "<i style='height:" + Math.max(2, Math.round(32 * v / peak)) + "px'></i>").join("") + "</span>";
  const blocks = [
    "Active " + num(r.active_s, 0) + " s, still " + num(r.still_s, 0) + " s. Pauses: " + pauses,
    (r.pushes || 0) + " pushes, " + num(r.push_per_min, 0) + " / min on active time, last 10 s " + num(r.push_last_per_min, 0),
    spins,
    jumps,
    "Index is per jump, z-score inside case A and case B.",
    "Windows " + (c.windows || 0) + ", median " + num(c.median, 3) + " g (p25 " + num(c.p25, 3) + ", p75 " + num(c.p75, 3) + ")" + bars,
    "Case A height is shown. Case B is stored and marked not reliable.",
    "Jump turns use the takeoff of metric 7. Spin turns are on each spin row.",
    "Height n=" + (k.height_n || 0) + " mean " + num(k.height_mean, 1) + " slope " + num(k.height_slope, 2) + ". Landing n=" + (k.quality_n || 0) + " mean " + num(k.quality_mean, 2) + " slope " + num(k.quality_slope, 2)
  ];
  document.getElementById("metrics").innerHTML = labels.map((item, i) =>
    "<h2>" + item[0] + "<span class='tag " + item[1] + "'>" + tag(item[1]) + "</span></h2><p class='num'>" + blocks[i] + "</p>").join("");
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
    if (snap.state !== "training") {
      const body = await (await fetch("/report")).text();
      report = JSON.parse(body);
      const preview = lines(await (await fetch("/preview")).text());
      document.getElementById("gx").textContent = preview.gx || "–";
      document.getElementById("gy").textContent = preview.gy || "–";
      document.getElementById("gz").textContent = preview.gz || "–";
    }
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

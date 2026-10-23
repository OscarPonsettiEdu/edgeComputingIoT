#include "page.h"

const char kIcesPage[] = R"page(<!DOCTYPE html>
<html lang="it">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>IceSense</title>
<style>
:root {
  --bg: #0c1218;
  --card: rgba(20, 30, 40, 0.92);
  --ink: #e7f2f8;
  --muted: #8ea3b5;
  --ice: #8fd4ff;
  --ice-2: #d8f3ff;
  --line: rgba(232, 241, 246, 0.1);
  --danger: #ff9b8e;
  --ok: #9ee6c3;
}
* { box-sizing: border-box; }
html, body { margin: 0; background: #0c1218; color: var(--ink); }
body {
  font: 16px/1.45 "Avenir Next", "Segoe UI", sans-serif;
  background:
    radial-gradient(900px 420px at 50% -80px, #1c3c52 0%, rgba(12, 18, 24, 0) 70%),
    var(--bg);
}
main { max-width: 440px; margin: 0 auto; padding: 28px 20px 48px; }
.eyebrow {
  margin: 0;
  color: var(--ice);
  letter-spacing: 0.16em;
  text-transform: uppercase;
  font-size: 12px;
}
h1 {
  margin: 4px 0 0;
  font-size: 72px;
  line-height: 0.9;
  font-weight: 600;
  letter-spacing: -0.045em;
  font-variant-numeric: tabular-nums;
}
.unit { margin: 6px 0 0; color: var(--muted); }
.card {
  margin-top: 18px;
  padding: 16px;
  background: var(--card);
  border: 1px solid var(--line);
  border-radius: 18px;
}
.row { display: flex; justify-content: space-between; gap: 12px; align-items: baseline; }
.row span { color: var(--muted); }
.hint { margin: 10px 0 0; color: var(--muted); font-size: 14px; }
.bar {
  margin-top: 12px;
  height: 8px;
  border-radius: 99px;
  background: rgba(143, 212, 255, 0.12);
  overflow: hidden;
}
.bar div {
  height: 100%;
  width: 0;
  background: linear-gradient(90deg, var(--ice), var(--ice-2));
  border-radius: 99px;
}
.rates { display: grid; grid-template-columns: repeat(4, 1fr); gap: 8px; }
.rates button, .actions button, .actions a {
  font: inherit;
  border-radius: 14px;
  border: 1px solid var(--line);
  background: transparent;
  color: var(--ink);
  min-height: 48px;
}
.rates button { padding: 10px 0; }
.rates button.on { background: var(--ice); color: #08202c; border-color: var(--ice); font-weight: 650; }
.rates button:disabled { opacity: 0.45; }
h2 { margin: 0 0 8px; font-size: 15px; font-weight: 600; }
h2.sub { margin-top: 16px; color: var(--muted); font-weight: 500; }
.axis { display: grid; grid-template-columns: 18px 72px 1fr; gap: 8px; align-items: center; margin-top: 8px; }
.axis b { font-variant-numeric: tabular-nums; font-weight: 560; }
.axis svg { width: 100%; height: 36px; display: block; }
.accel { display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px; }
.accel div {
  padding: 10px;
  border-radius: 12px;
  background: rgba(255, 255, 255, 0.03);
}
.accel span { display: block; color: var(--muted); font-size: 12px; }
.accel strong { font-variant-numeric: tabular-nums; font-size: 18px; }
.banner {
  margin: 16px 0 0;
  padding: 12px 14px;
  border-radius: 12px;
  background: rgba(255, 155, 142, 0.12);
  color: var(--danger);
}
.actions { display: grid; gap: 10px; margin-top: 18px; }
.actions button, .actions a {
  display: grid;
  place-items: center;
  text-decoration: none;
  min-height: 52px;
}
#start { background: var(--ice); color: #08202c; border-color: var(--ice); font-weight: 650; }
#stop { color: var(--ice-2); }
#download { background: var(--ok); color: #08202c; border-color: var(--ok); font-weight: 650; }
#erase { color: var(--muted); }
.actions .off { opacity: 0.35; pointer-events: none; }
.meta { color: var(--muted); font-size: 13px; min-height: 1.2em; }
.link {
  display: flex;
  align-items: center;
  gap: 8px;
  margin: 16px 0 0;
  font-size: 15px;
  font-weight: 650;
  font-variant-numeric: tabular-nums;
  color: var(--muted);
}
.link i {
  width: 10px;
  height: 10px;
  border-radius: 99px;
  background: currentColor;
}
.link.on { color: var(--ok); }
.link.on i { box-shadow: 0 0 0 4px rgba(158, 230, 195, 0.18); }
.link.off { color: var(--danger); }
</style>
</head>
<body>
<main>
  <p class="eyebrow">IceSense</p>
  <p class="link" id="link"><i></i><span>Connessione…</span></p>
  <h1 id="minutes">–</h1>
  <p class="unit">minuti di log</p>
  <section class="card">
    <div class="row"><span>Partizione</span><strong id="space">–</strong></div>
    <div class="bar" aria-hidden="true"><div id="fill"></div></div>
    <p class="hint" id="ifDelete"></p>
  </section>
  <section class="card">
    <div class="rates" id="rates"></div>
  </section>
  <section class="card">
    <h2>Giroscopio</h2>
    <div id="gyro"></div>
    <h2 class="sub">Accelerometro</h2>
    <div class="accel" id="accel"></div>
  </section>
  <p class="banner" id="banner" hidden></p>
  <div class="actions">
    <button id="start" type="button">Avvia</button>
    <button id="stop" class="off" type="button">Stop</button>
    <a id="download" class="off" href="/session.bin">Scarica</a>
    <button id="erase" class="off" type="button">Cancella</button>
  </div>
  <p class="meta" id="meta"></p>
</main>
<script>
const rates = [1000, 500, 250, 100];
let selected = 1000;
let snap = null;
let lastOk = 0;
const hist = {x: [], y: [], z: []};

function clock(total) {
  total = Math.max(0, Math.floor(Number(total) || 0));
  const h = Math.floor(total / 3600);
  const m = Math.floor((total % 3600) / 60);
  const s = total % 60;
  const p = (n) => String(n).padStart(2, "0");
  return h + " h " + p(m) + " min " + p(s) + " s";
}
function setLink(online) {
  const el = document.getElementById("link");
  const label = el.querySelector("span");
  el.className = "link" + (online ? " on" : " off");
  if (!online) {
    label.textContent = "Offline";
    return;
  }
  const up = Number((snap && snap.up) || 0);
  label.textContent = "Online · " + clock(up);
}

function it(n, d) {
  return Number(n).toFixed(d).replace(".", ",");
}
function mb(bytes) {
  return it(bytes / 1048576, 1) + " MB";
}
function minutes(bytes, hz) {
  if (!hz) return 0;
  return bytes / (12 * hz) / 60;
}
function keep(arr, value) {
  arr.push(value);
  if (arr.length > 30) arr.shift();
}
function spark(values) {
  let peak = 20;
  values.forEach((v) => { peak = Math.max(peak, Math.abs(v)); });
  const w = 160, h = 36;
  const pts = values.map((v, i) => {
    const x = values.length === 1 ? 0 : (i / (values.length - 1)) * w;
    const y = h / 2 - (v / peak) * (h / 2 - 3);
    return x.toFixed(1) + "," + y.toFixed(1);
  }).join(" ");
  return '<svg viewBox="0 0 ' + w + " " + h + '" preserveAspectRatio="none">' +
    '<line x1="0" y1="' + (h / 2) + '" x2="' + w + '" y2="' + (h / 2) + '" stroke="rgba(232,241,246,0.15)"/>' +
    '<polyline fill="none" stroke="#8fd4ff" stroke-width="2" points="' + pts + '"/></svg>';
}
function axisRow(name, value, values) {
  return '<div class="axis"><span>' + name + "</span><b>" + it(value, 1) + "</b>" + spark(values) + "</div>";
}

const rateBox = document.getElementById("rates");
rates.forEach((hz) => {
  const b = document.createElement("button");
  b.type = "button";
  b.textContent = hz;
  b.dataset.hz = hz;
  if (hz === selected) b.className = "on";
  b.addEventListener("click", () => {
    if (snap && snap.logging === "1") return;
    selected = hz;
    document.querySelectorAll("#rates button").forEach((el) => el.classList.toggle("on", el.dataset.hz === String(hz)));
    paint();
  });
  rateBox.appendChild(b);
});

function paint() {
  if (!snap) return;
  const logging = snap.logging === "1";
  const ready = snap.ready === "1";
  const free = Number(snap.free || 0);
  const total = Number(snap.total || 0);
  const file = Number(snap.file || 0);
  const hz = logging ? Number(snap.odr) : selected;
  document.getElementById("minutes").textContent = it(minutes(free, hz), 1);
  document.getElementById("space").textContent = mb(free) + " liberi di " + mb(total);
  const used = total > 0 ? Math.max(0, Math.min(100, (1 - free / total) * 100)) : 0;
  document.getElementById("fill").style.width = used.toFixed(1) + "%";
  const extra = document.getElementById("ifDelete");
  if (!logging && file > 0) {
    extra.textContent = "Se cancelli il log: " + it(minutes(free + file, selected), 1) + " min";
  } else {
    extra.textContent = logging ? "Frequenza bloccata per questa sessione" : "Partizione utente della QSPI";
  }
  document.querySelectorAll("#rates button").forEach((el) => { el.disabled = logging; });
  document.getElementById("start").classList.toggle("off", logging || snap.sensor !== "1" || snap.mounted !== "1" || ready);
  document.getElementById("stop").classList.toggle("off", !logging);
  document.getElementById("download").classList.toggle("off", !ready);
  document.getElementById("erase").classList.toggle("off", logging || file === 0);
  const banner = document.getElementById("banner");
  if (snap.sensor !== "1") {
    banner.hidden = false;
    banner.textContent = "Sensore non trovato. WHO_AM_I atteso 0x19.";
  } else if (snap.mounted !== "1") {
    banner.hidden = false;
    banner.textContent = snap.error || "Partizione di log non montata.";
  } else if (Number(snap.overflow) > 0) {
    banner.hidden = false;
    banner.textContent = "Buchi nella FIFO: " + snap.overflow;
  } else {
    banner.hidden = true;
  }
  document.getElementById("meta").textContent =
    (logging ? "In registrazione" : (ready ? "File pronto" : "In attesa")) +
    " · " + (snap.samples || 0) + " campioni · " + hz + " Hz";
}

function applyStatus(text) {
  snap = Object.fromEntries(text.trim().split("\n").filter(Boolean).map((line) => line.split("=")));
  if (snap.logging === "1") {
    selected = Number(snap.odr);
    document.querySelectorAll("#rates button").forEach((el) => el.classList.toggle("on", el.dataset.hz === String(selected)));
  }
  paint();
}

function paintPreview(text) {
  const p = Object.fromEntries(text.trim().split("\n").filter(Boolean).map((line) => line.split("=")));
  const gx = Number(p.gx || 0), gy = Number(p.gy || 0), gz = Number(p.gz || 0);
  keep(hist.x, gx); keep(hist.y, gy); keep(hist.z, gz);
  document.getElementById("gyro").innerHTML =
    axisRow("X", gx, hist.x) + axisRow("Y", gy, hist.y) + axisRow("Z", gz, hist.z);
  document.getElementById("accel").innerHTML =
    ["X", "Y", "Z"].map((name, i) => {
      const key = ["ax", "ay", "az"][i];
      return "<div><span>" + name + "</span><strong>" + it(Number(p[key] || 0), 2) + " g</strong></div>";
    }).join("");
}

async function call(url) {
  const res = await fetch(url, {cache: "no-store"});
  const text = await res.text();
  if (!res.ok) {
    const banner = document.getElementById("banner");
    banner.hidden = false;
    banner.textContent = text || "Richiesta rifiutata";
  }
  refresh();
}
document.getElementById("start").addEventListener("click", () => call("/start?hz=" + selected));
document.getElementById("stop").addEventListener("click", () => call("/stop"));
document.getElementById("erase").addEventListener("click", () => {
  if (confirm("Cancellare il log sulla scheda?")) call("/delete");
});

async function refresh() {
  try {
    const response = await fetch("/status", {cache: "no-store"});
    if (!response.ok) throw new Error("status");
    applyStatus(await response.text());
    lastOk = Date.now();
    setLink(true);
  } catch (e) {
    setLink(false);
  }
}
async function preview() {
  try { paintPreview(await (await fetch("/preview", {cache: "no-store"})).text()); } catch (e) {}
}
refresh();
preview();
setInterval(refresh, 1000);
setInterval(preview, 250);
setInterval(() => {
  if (!lastOk || Date.now() - lastOk > 3000) setLink(false);
}, 1000);
</script>
</body>
</html>
)page";

const char* icesPage() { return kIcesPage; }

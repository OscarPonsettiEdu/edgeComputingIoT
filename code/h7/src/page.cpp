#include "page.h"

const char kIcesPage[] = R"page(<!DOCTYPE html>
<html lang="en">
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
.top {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
}
.tools { display: flex; align-items: center; justify-content: flex-end; flex-wrap: wrap; gap: 8px; min-width: 0; }
.cores { display: flex; align-items: center; gap: 6px; }
.core {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  margin: 0;
  padding: 7px 9px;
  border-radius: 999px;
  border: 1px solid var(--line);
  background: rgba(255, 255, 255, 0.04);
  color: var(--muted);
  font-size: 12px;
  font-weight: 700;
  line-height: 1;
  white-space: nowrap;
}
.core i {
  width: 7px;
  height: 7px;
  border-radius: 99px;
  background: currentColor;
  flex: 0 0 auto;
}
.core.on { color: var(--ok); background: rgba(158, 230, 195, 0.12); border-color: rgba(158, 230, 195, 0.35); }
.core.off { color: var(--danger); background: rgba(255, 155, 142, 0.1); border-color: rgba(255, 155, 142, 0.28); }
#reboot {
  margin: 0;
  padding: 8px 12px;
  min-height: 36px;
  border: 0;
  border-radius: 999px;
  background: #ffd400;
  color: #241c04;
  font: inherit;
  font-size: 13px;
  font-weight: 700;
  letter-spacing: 0.01em;
  line-height: 1;
  flex: 0 0 auto;
}
#reboot.spin,
#reboot:disabled { opacity: 0.72; }
.brand {
  display: flex;
  align-items: center;
  gap: 8px;
  flex: 0 0 auto;
  min-width: 0;
}
.brand svg { width: 30px; height: 30px; display: block; flex: 0 0 auto; }
.brand p {
  margin: 0;
  font-size: 22px;
  font-weight: 650;
  letter-spacing: -0.045em;
  line-height: 0.95;
  color: var(--ink);
}
.brand span { color: var(--ice); }
.activity {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  margin: 0;
  padding: 7px 12px 7px 10px;
  border-radius: 999px;
  border: 1px solid var(--line);
  background: rgba(255, 255, 255, 0.04);
  color: var(--muted);
  font-size: 13px;
  font-weight: 650;
  line-height: 1;
  white-space: nowrap;
}
.activity i {
  width: 8px;
  height: 8px;
  border-radius: 99px;
  background: currentColor;
  flex: 0 0 auto;
}
.activity.live {
  color: var(--ice-2);
  background: rgba(143, 212, 255, 0.16);
  border-color: rgba(143, 212, 255, 0.45);
}
.activity.live i {
  background: var(--ice);
  animation: rec 1.25s ease-out infinite;
}
.activity.ready {
  color: var(--ok);
  background: rgba(158, 230, 195, 0.12);
  border-color: rgba(158, 230, 195, 0.35);
}
.activity.bad {
  color: var(--danger);
  background: rgba(255, 155, 142, 0.14);
  border-color: rgba(255, 155, 142, 0.4);
}
.activity.reboot {
  color: #ffe0b0;
  background: rgba(255, 186, 92, 0.16);
  border-color: rgba(255, 186, 92, 0.45);
  font-size: 12px;
}
.activity.reboot i { background: #ffc46a; animation: rec-warm 1.1s ease-out infinite; }
@keyframes rec-warm {
  0% { box-shadow: 0 0 0 0 rgba(255, 196, 106, 0.7); }
  100% { box-shadow: 0 0 0 8px rgba(255, 196, 106, 0); }
}
@keyframes rec {
  0% { box-shadow: 0 0 0 0 rgba(143, 212, 255, 0.7); }
  100% { box-shadow: 0 0 0 8px rgba(143, 212, 255, 0); }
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
#stop:not(.off) {
  background: #ffb4a8;
  color: #2a1210;
  border-color: #ffb4a8;
  font-weight: 700;
}
#download { background: var(--ok); color: #08202c; border-color: var(--ok); font-weight: 650; }
#erase { color: var(--muted); }
.actions .off { opacity: 0.35; pointer-events: none; }
.transfer { margin-top: 12px; }
.transfer strong { font-size: 22px; letter-spacing: -0.03em; font-variant-numeric: tabular-nums; }
.transfer.ok { border-color: rgba(158, 230, 195, 0.45); }
.transfer.ok .bar div { background: linear-gradient(90deg, #7ddec0, var(--ok)); }
.transfer.ok #transferHint { color: var(--ok); }
.transfer.bad { border-color: rgba(255, 155, 142, 0.45); }
.transfer.bad .bar div { background: var(--danger); }
.transfer.bad #transferHint { color: var(--danger); }
.transfer .bar div.unk { width: 36%; animation: slide 1.1s ease-in-out infinite; }
@keyframes slide {
  0% { transform: translateX(-130%); }
  100% { transform: translateX(320%); }
}
#saveFile {
  width: 100%;
  margin-top: 12px;
  min-height: 48px;
  border: 0;
  border-radius: 14px;
  background: var(--ok);
  color: #08202c;
  font: inherit;
  font-weight: 650;
}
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
  <header class="top">
    <div class="brand">
      <svg viewBox="0 0 32 32" aria-hidden="true">
        <path d="M16 2.5 L28 9.4 V22.6 L16 29.5 L4 22.6 V9.4 Z" fill="rgba(143,212,255,0.14)" stroke="#8fd4ff" stroke-width="1.6"/>
        <path d="M16 7.5 V24.5 M9 12.2 L23 19.8 M23 12.2 L9 19.8" stroke="#d8f3ff" stroke-width="1.35" stroke-linecap="round"/>
      </svg>
      <p><span>Ice</span> Sense</p>
    </div>
    <div class="tools">
      <div class="cores">
        <p class="core off" id="coreM4"><i></i><span>M4 Off</span></p>
        <p class="core off" id="coreM7"><i></i><span>M7 Off</span></p>
      </div>
      <button id="reboot" type="button">reboot</button>
      <p class="activity wait" id="activity" aria-live="polite"><i></i><span>Connecting…</span></p>
    </div>
  </header>
  <p class="link" id="link"><i></i><span>Connecting…</span></p>
  <h1 id="minutes">–</h1>
  <p class="unit">minutes of log</p>
  <section class="card">
    <div class="row"><span>Partition</span><strong id="space">–</strong></div>
    <div class="bar" aria-hidden="true"><div id="fill"></div></div>
    <div class="row" style="margin-top:10px"><span>File</span><strong id="stored">–</strong></div>
    <p class="hint" id="ifDelete"></p>
  </section>
  <section class="card">
    <div class="rates" id="rates"></div>
  </section>
  <div class="actions">
    <button id="start" type="button">Start</button>
    <button id="stop" class="off" type="button">Stop</button>
    <button id="download" class="off" type="button">Download</button>
    <button id="erase" class="off" type="button">Delete</button>
  </div>
  <section class="card">
    <h2>Gyroscope</h2>
    <div id="gyro"></div>
    <h2 class="sub">Accelerometer</h2>
    <div class="accel" id="accel"></div>
  </section>
  <p class="banner" id="banner" hidden></p>
  <section class="card transfer" id="transfer" hidden>
    <div class="row"><span id="transferLabel">Download</span><strong id="transferPct">0%</strong></div>
    <div class="bar" aria-hidden="true"><div id="transferFill"></div></div>
    <p class="hint" id="transferHint"></p>
    <button id="saveFile" type="button" hidden>Save on phone</button>
  </section>
  <p class="meta" id="meta"></p>
</main>
<script>
const rates = [1000, 500, 250, 100];
let selected = 1000;
let snap = null;
let lastOk = 0;
let transferring = false;
let receivedFile = null;
let rebooting = false;
let rebootingSawDrop = false;
let notice = "";
let noticeUntil = 0;
const hist = {x: [], y: [], z: []};

function clock(total) {
  total = Math.max(0, Math.floor(Number(total) || 0));
  const h = Math.floor(total / 3600);
  const m = Math.floor((total % 3600) / 60);
  const s = total % 60;
  const p = (n) => String(n).padStart(2, "0");
  return h + " h " + p(m) + " min " + p(s) + " s";
}
function setActivity(kind, label) {
  const el = document.getElementById("activity");
  el.className = "activity " + kind;
  el.querySelector("span").textContent = label;
}
function setCore(id, name, on) {
  const el = document.getElementById(id);
  el.className = "core " + (on ? "on" : "off");
  el.querySelector("span").textContent = name + (on ? " On" : " Off");
}
function setCores(m4, m7) {
  setCore("coreM4", "M4", m4);
  setCore("coreM7", "M7", m7);
}
function setLink(online) {
  const el = document.getElementById("link");
  const label = el.querySelector("span");
  el.className = "link" + (online ? " on" : " off");
  if (!online) {
    label.textContent = "Offline";
    setCores(false, false);
    if (rebooting) {
      rebootingSawDrop = true;
      return;
    }
    setActivity("bad", "Offline");
    return;
  }
  setCores(!!(snap && snap.m4 === "1"), true);
  const up = Number((snap && snap.up) || 0);
  label.textContent = "Online · " + clock(up);
}

function it(n, d) {
  return Number(n).toFixed(d);
}
function mb(bytes) {
  return it(bytes / 1048576, 2) + " MB";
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
  const stopBtn = document.getElementById("stop");
  const logging = snap.logging === "1";
  const remoteStopping = snap.stopping === "1";
  if (stopBtn.dataset.busy === "1" && !logging && !remoteStopping) {
    stopBtn.dataset.busy = "0";
  }
  const stopping = remoteStopping || stopBtn.dataset.busy === "1";
  stopBtn.textContent = stopping ? "Stopping…" : "Stop";
  const ready = snap.ready === "1";
  const free = Number(snap.free || 0);
  const total = Number(snap.total || 0);
  const file = Number(snap.file || 0);
  const exists = snap.exists === "1" || file > 0;
  const hz = logging || stopping ? Number(snap.odr) : selected;
  document.getElementById("minutes").textContent = it(minutes(free, hz), 1);
  document.getElementById("space").textContent = mb(free) + " free of " + mb(total);
  const used = total > 0 ? Math.max(0, Math.min(100, (1 - free / total) * 100)) : 0;
  document.getElementById("fill").style.width = used.toFixed(1) + "%";
  const extra = document.getElementById("ifDelete");
  const usedBytes = total > free ? total - free : 0;
  const stored = document.getElementById("stored");
  if (logging || exists) {
    stored.textContent = "session.bin";
    extra.textContent = stopping
      ? "Closing the file."
      : (logging ? "Rate locked. Stop ends the session and keeps the file." : "");
  } else {
    stored.textContent = "none";
    extra.textContent = "No session.bin. The " + usedBytes + " bytes in use are the partition index, not a log.";
  }
  document.querySelectorAll("#rates button").forEach((el) => { el.disabled = logging || stopping; });
  const sensorReady = snap.sensor === "1" || snap.synthetic === "1";
  document.getElementById("start").classList.toggle("off", logging || stopping || !sensorReady || snap.mounted !== "1");
  stopBtn.classList.toggle("off", !logging && !stopping);
  document.getElementById("download").classList.toggle("off", transferring || stopping || !ready);
  document.getElementById("erase").classList.toggle("off", logging || stopping || !exists);
  const banner = document.getElementById("banner");
  const blocked = !logging && !stopping && exists;
  if (logging) notice = "";
  if (snap.mounted !== "1") {
    banner.hidden = false;
    banner.textContent = snap.error || "Log partition is not mounted.";
  } else if (notice && Date.now() < noticeUntil) {
    banner.hidden = false;
    banner.textContent = notice;
  } else if (blocked) {
    banner.hidden = false;
    banner.textContent = "A log is already stored. Start replaces it and runs the simulation.";
  } else if (stopping || logging) {
    banner.hidden = true;
  } else if (snap.synthetic === "1") {
    banner.hidden = false;
    banner.textContent = "No IMU. Press Start: it simulates the gyroscope and the 1024-byte FIFO.";
  } else if (snap.sensor !== "1") {
    banner.hidden = false;
    banner.textContent = "Sensor not found. Expected WHO_AM_I 0x19.";
  } else if (Number(snap.overflow) > 0) {
    banner.hidden = false;
    banner.textContent = "FIFO gaps: " + snap.overflow;
  } else {
    banner.hidden = true;
  }
  if (!transferring && !rebooting) {
    if (snap.mounted !== "1") setActivity("bad", "Error");
    else if (stopping) setActivity("live", "Stopping");
    else if (logging) setActivity("live", "Logging");
    else if (ready) setActivity("ready", "File ready");
    else setActivity("wait", "Idle");
  }
  document.getElementById("meta").textContent =
    (stopping ? "Stopping" : (logging ? "Recording" : (ready ? "File ready" : "Idle"))) + " · " + hz + " Hz";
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

function holdNotice(text) {
  notice = text || "Request rejected";
  noticeUntil = Date.now() + 6000;
  const banner = document.getElementById("banner");
  banner.hidden = false;
  banner.textContent = notice;
}
async function call(url) {
  const res = await fetch(url, {cache: "no-store"});
  const text = await res.text();
  if (!res.ok) holdNotice(text);
  else notice = "";
  refresh();
}
document.getElementById("start").addEventListener("click", () => {
  if (snap && (snap.exists === "1" || Number(snap.file || 0) > 0) && snap.logging !== "1") {
    if (!confirm("A log is already on the board. Replace it and start the simulation?")) return;
  }
  call("/start?hz=" + selected);
});
document.getElementById("stop").addEventListener("click", () => {
  const btn = document.getElementById("stop");
  if (btn.classList.contains("off") || btn.dataset.busy === "1") return;
  btn.dataset.busy = "1";
  btn.textContent = "Stopping…";
  call("/stop").catch(() => {
    btn.dataset.busy = "0";
    btn.textContent = "Stop";
  });
});
document.getElementById("erase").addEventListener("click", () => {
  if (confirm("Delete the log on the board?")) call("/delete");
});

function saveReceived() {
  if (!receivedFile) return;
  const url = URL.createObjectURL(receivedFile);
  const a = document.createElement("a");
  a.href = url;
  a.download = "session.bin";
  document.body.appendChild(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 2000);
}
function showTransfer(state, pct, label, hint, canSave) {
  const box = document.getElementById("transfer");
  box.hidden = false;
  box.className = "card transfer " + state;
  document.getElementById("transferLabel").textContent = label;
  document.getElementById("transferPct").textContent = Math.round(pct) + "%";
  const fill = document.getElementById("transferFill");
  const known = state !== "run" || pct > 0;
  fill.style.width = (known ? Math.max(0, Math.min(100, pct)) : 36) + "%";
  fill.classList.toggle("unk", !known);
  document.getElementById("transferHint").textContent = hint;
  document.getElementById("saveFile").hidden = !canSave;
}
function downloadLog() {
  if (transferring || !snap || snap.ready !== "1") return;
  transferring = true;
  receivedFile = null;
  document.getElementById("download").classList.add("off");
  setActivity("live", "Download");
  showTransfer("run", 0, "Download", "Connecting to the board…", false);
  document.getElementById("transfer").scrollIntoView({block: "nearest"});
  const expected = Number(snap.file || 0);
  const xhr = new XMLHttpRequest();
  xhr.open("GET", "/session.bin", true);
  xhr.responseType = "blob";
  xhr.onprogress = (ev) => {
    if (ev.lengthComputable && ev.total > 0) {
      showTransfer("run", ev.loaded / ev.total * 100, "Download", mb(ev.loaded) + " of " + mb(ev.total), false);
    } else {
      showTransfer("run", 0, "Download", mb(ev.loaded) + " received", false);
    }
  };
  const finish = () => { transferring = false; refresh(); };
  xhr.onload = () => {
    if (xhr.status !== 200 || !xhr.response) {
      const fail = (msg) => {
        showTransfer("bad", 0, "Failed", msg || "The board rejected the download", false);
        finish();
      };
      if (xhr.response && xhr.response.text) xhr.response.text().then(fail).catch(() => fail(""));
      else fail("");
      return;
    }
    const blob = xhr.response;
    if (expected > 0 && blob.size !== expected) {
      showTransfer("bad", expected ? blob.size / expected * 100 : 0, "Incomplete",
        "Received " + blob.size + " bytes of " + expected, false);
      finish();
      return;
    }
    receivedFile = blob;
    showTransfer("ok", 100, "Done", "session.bin complete, " + mb(blob.size), true);
    saveReceived();
    finish();
  };
  xhr.onerror = () => {
    transferring = false;
    showTransfer("bad", 0, "Interrupted", "The connection dropped during the download", false);
    refresh();
  };
  xhr.send();
}
document.getElementById("download").addEventListener("click", downloadLog);
document.getElementById("saveFile").addEventListener("click", saveReceived);
document.getElementById("reboot").addEventListener("click", () => {
  if (rebooting) return;
  if (!confirm("Reboot the board? The current session will be closed.")) return;
  rebooting = true;
  rebootingSawDrop = false;
  const btn = document.getElementById("reboot");
  btn.classList.add("spin");
  btn.disabled = true;
  setActivity("reboot", "Board rebooting");
  fetch("/reboot", {cache: "no-store"}).catch(() => {});
});

async function refresh() {
  if (transferring) return;
  try {
    const response = await fetch("/status", {cache: "no-store"});
    if (!response.ok) throw new Error("status");
    applyStatus(await response.text());
    lastOk = Date.now();
    if (rebooting && rebootingSawDrop) {
      rebooting = false;
      rebootingSawDrop = false;
      const btn = document.getElementById("reboot");
      btn.classList.remove("spin");
      btn.disabled = false;
      paint();
    }
    setLink(true);
  } catch (e) {
    setLink(false);
  }
}
async function preview() {
  if (transferring) return;
  try { paintPreview(await (await fetch("/preview", {cache: "no-store"})).text()); } catch (e) {}
}
refresh();
preview();
setInterval(refresh, 1000);
setInterval(preview, 250);
setInterval(() => {
  if (transferring) return;
  if (!lastOk || Date.now() - lastOk > 3000) setLink(false);
}, 1000);
</script>
</body>
</html>
)page";

const char* icesPage() { return kIcesPage; }

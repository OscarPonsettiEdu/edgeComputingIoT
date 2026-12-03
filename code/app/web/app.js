// Chart colors pass the palette check on the card surface. Every colored mark
// also has its name next to it, so color is never the only cue.
// Chart colors come from the theme in style.css (light or dark, as the phone
// is set), so they are read again when the system switches.
let C = {}, G = "12,40,70";
function readTheme() {
  const cs = getComputedStyle(document.documentElement);
  const v = name => cs.getPropertyValue(name).trim();
  C = { A:v("--c-a"), B:v("--c-b"), pre:v("--c-pre"), stride:v("--c-stride"), spin:v("--c-spin"), move:v("--c-stride"), fall:v("--ink"), ink:v("--ink"), surface:v("--c-surface") };
  G = v("--grid-rgb") || G;
}
readTheme();
let snap = {}, report = {}, reportText = "", pick = {}, drawn = "", linkOk = true;
// Until the first answer of the board (status, summary and events) the page
// shows neither Ready nor the results: a reload of a finished training used
// to show Start training for a few seconds first.
let loaded = false;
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
// Charts are drawn at the width of their card, so 12 px text stays 12 px on a
// phone and on a computer. Cards pair up from 1200 px.
function chartW(half) {
  const m = $("metrics");
  const w = m && m.clientWidth ? m.clientWidth : 360;
  const card = half && window.innerWidth >= 1200 ? (w - 12) / 2 : w;
  return Math.max(280, Math.round(card - 34));
}
function niceMax(v, step) { return Math.max(step, Math.ceil(v / step) * step); }
function pl(n, one, many) { return n + " " + (n === 1 ? one : many); }
// Line icons, 24 px grid.
const ICON = {
  jump:'<path d="M3 18C6 7 15 5 19 15" stroke-dasharray="2.5 3"/><path d="M15 15l4 1 1-4"/><path d="M15 20h7"/>',
  spin:'<path d="M12 12a1.5 1.5 0 1 1 1.5 1.5A3.5 3.5 0 1 1 15.5 9a6 6 0 1 1-8.2 8.2A8.5 8.5 0 1 1 20.4 10"/>',
  height:'<path d="M12 19V5M7 10l5-5 5 5"/><path d="M5 21h14"/>',
  stride:'<path d="M5 17l5-7M11 19l5-7M17 21l3-4"/>',
  fall:'<path d="M7 7l10 10M17 7L7 17"/>',
  clock:'<circle cx="12" cy="12" r="8"/><path d="M12 8v4l3 2"/>',
  move:'<path d="M3 12h4l3-6 4 12 3-6h4"/>',
  play:'<path d="M8 5l11 7-11 7z"/>',
  tap:'<path d="M5 20h14M8 16l2-9M14 16l2-9"/><circle cx="12" cy="4" r="1.2"/>',
  flag:'<path d="M5 21V4M5 4h11l-2 4 2 4H5"/>',
  trend:'<path d="M3 17l6-6 4 4 8-8"/><path d="M15 7h6v6"/>',
  timeline:'<path d="M4 12h16M7 8v8M12 6v12M17 9v6"/>',
  turns:'<path d="M20 12a8 8 0 1 1-3-6.2"/><path d="M20 4v4h-4"/>',
  list:'<path d="M8 6h12M8 12h12M8 18h12M4 6h.01M4 12h.01M4 18h.01"/>'
};
function icon(name) { return `<svg class="i" viewBox="0 0 24 24" aria-hidden="true">${ICON[name]}</svg>`; }
// Ice rink and blade traces behind the scoreboard.
// The skater behind the scoreboard, one silhouette per state (symbols in index.html).
const SK = { spiral:[362,477], biellmann:[166,516], pose:[113,349], glide:[402,466] };
function skater(name) { return `<svg class="skater" viewBox="0 0 ${SK[name][0]} ${SK[name][1]}" aria-hidden="true"><use href="#sk-${name}"/></svg>`; }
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
function card(ic, title, body, opts) {
  const o = opts || {};
  return "<section class='card'><h3>" + icon(ic) + title + (o.aside ? "<span class='aside num'>" + o.aside + "</span>" : "") +
    (o.beta ? "<span class='tag'>beta</span>" : "") + "</h3>" + body + "</section>";
}
function section(title) { return "<div class='sec'><h2>" + title + "</h2></div>"; }
function caseOf(j) { return j.case === "A" ? "A" : "B"; }
// Types come from the board: loop and toe loop by how long the sensor skate
// stays in the air, waltz and salchow by the rotation before the landing,
// upright and sit by the tilt of the free skate.
const TYPES = [["loop", "Loop", "Loop", "A"], ["toe_loop", "Toe loop", "Toe", "A"], ["waltz", "Waltz", "Waltz", "B"], ["salchow", "Salchow", "Salchow", "B"]];
function typeName(j) { const t = TYPES.find(t => t[0] === j.type); return t ? t[1] : "Jump"; }
function typeShort(j) { const t = TYPES.find(t => t[0] === j.type); return t ? t[2] : "Jump"; }
function typeChip(j) { return `<span class="ty"><i class="dot ${caseOf(j)}"></i>${typeName(j)}</span>`; }
function spinName(p) { return p.type === "sit" ? "Sit" : p.type === "upright" ? "Upright" : "Spin"; }
function measured(j) { return j.case === "A" && j.height_ok; }

// ---------- top of the page ----------
function heroBody(state, r, elapsed) {
  const live = snap.live === "1";
  if (state === "loading") {
    return "<section class='score'>" + skater("pose") + "<p class='kicker'>IceSense</p>" +
      "<p class='big' style='font-size:40px'>Loading…</p><p class='lead soft'>Reading the training from the board.</p></section>";
  }
  if (state === "ready") {
    const end = live ? "Three taps or Stop to finish" : "Three taps to finish, the Wi-Fi comes back with the results";
    return "<section class='score'>" + skater("pose") + "<p class='kicker'>Ready</p><p class='big' style='font-size:44px'>Let's skate</p>" +
      "<ol class='steps'><li><span>" + icon("play") + "</span>Start training</li><li><span>" + icon("tap") + "</span>Three flat taps on the ice</li>" +
      "<li><span>" + icon("jump") + "</span>Skate</li><li><span>" + icon("flag") + "</span>" + end + "</li></ol>" +
      "<button class='primary' id='start' type='button'>" + icon("play") + "Start training</button></section>";
  }
  const c = r.counts || {};
  if (state === "training" && snap.waiting === "1") {
    return "<section class='score'>" + skater("glide") + "<p class='kicker'>On the ice</p><p class='big' style='font-size:40px'>Tap three times</p>" +
      "<div class='taps' aria-hidden='true'><i></i><i></i><i></i></div>" +
      "<p class='lead soft'>Stand still, then tap the blade flat on the ice. The phone beeps when it starts.</p>" +
      (live ? "<button class='secondary' id='stop' type='button'>Cancel</button>" : "") + "</section>";
  }
  if (state === "training") {
    return "<section class='score'>" + skater("spiral") + "<p class='kicker'>Training live</p><p class='big num'>" + mmss(elapsed) + "</p>" +
      "<div class='stats'>" + stat("jump", N(c.jumps), "Jumps") + stat("spin", N(c.spins), "Spins") + stat("stride", N(r.strides), "Strides") + "</div>" +
      (N(c.falls) ? "<div class='minis'>" + mini("fall", N(c.falls), "Falls") + "</div>" : "") +
      (live ? "<button class='primary stop' id='stop' type='button'>Stop training</button>" : "") + "</section>";
  }
  const jumps = r.jumps || [];
  const tall = jumps.filter(measured).reduce((m, j) => Math.max(m, N(j.height_cm)), 0);
  const act = N(r.active_s), still = N(r.still_s);
  const movePct = act + still > 0 ? Math.round(100 * act / (act + still)) : 0;
  return "<section class='score'>" + skater("biellmann") +
    "<p class='kicker'>" + (state === "interrupted" ? "Partial training" : "Training") + "</p>" +
    "<p class='big num'>" + mmss(r.dur_s) + "</p>" +
    "<div class='stats'>" + stat("jump", N(c.jumps), "Jumps") + stat("spin", N(c.spins), "Spins") +
    stat("height", tall ? num(tall, 1) : "–", "Best jump", tall ? "cm" : "") + "</div>" +
    "<div class='minis'>" + mini("stride", N(r.strides), "Strides") + mini("fall", N(c.falls), "Falls") + mini("move", movePct + "%", "Moving") + "</div>" +
    "<button class='secondary' id='newer' type='button'>New training</button></section>";
}
function stat(ic, value, label, unit) {
  return "<div class='stat'>" + icon(ic) + "<b class='num'>" + value + (unit ? "<small>" + unit + "</small>" : "") + "</b><span>" + label + "</span></div>";
}
function mini(ic, value, label) { return "<div class='mini'><div>" + icon(ic) + "<b class='num'>" + value + "</b></div><span>" + label + "</span></div>"; }

function bestBody(r) {
  const jumps = r.jumps || [], spins = r.spins || [];
  const out = [];
  const tall = jumps.filter(measured).sort((a, b) => N(b.height_cm) - N(a.height_cm))[0];
  if (tall) out.push(["height", "Highest jump", typeName(tall), num(tall.height_cm, 1) + " cm · " + num(tall.flight_s, 2) + " s"]);
  const long = spins.slice().sort((a, b) => N(b.dur) - N(a.dur))[0];
  if (long) out.push(["spin", "Longest spin", spinName(long), num(long.turns, 1) + " turns · " + num(long.dur, 1) + " s"]);
  const fast = spins.slice().sort((a, b) => N(b.rpm_peak) - N(a.rpm_peak))[0];
  if (fast) out.push(["turns", "Fastest spin", spinName(fast), num(fast.rpm_peak, 0) + " rpm"]);
  if (!out.length) return "";
  return section("Best of the training") + "<ul class='best'>" +
    out.map(b => `<li><span>${icon(b[0])}</span><div><small>${b[1]}</small><b>${b[2]}</b></div><em class="num">${b[3]}</em></li>`).join("") + "</ul>";
}

// Count per jump type, with the best height of loops and toe loops.
function jumpTypesBody(r) {
  const jumps = r.jumps || [], falls = r.falls || [];
  if (!jumps.length) return card("jump", "Jumps", "<p class='empty'>No jumps yet.</p>");
  const most = Math.max(...TYPES.map(t => jumps.filter(j => j.type === t[0]).length), 1);
  const rows = TYPES.map(t => {
    const list = jumps.filter(j => j.type === t[0]);
    if (!list.length) return "";
    const h = list.filter(measured).map(j => N(j.height_cm));
    return `<div class="kind"><span>${t[1]}</span><div class="track"><i style="width:${(100 * list.length / most).toFixed(1)}%;background:${C[t[3]]}"></i></div><b class="num">${list.length}</b>` +
      (h.length ? `<small class="num">best ${num(Math.max(...h), 1)} cm · mean ${num(h.reduce((m, v) => m + v, 0) / h.length, 1)} cm</small>` : "") + "</div>";
  }).join("");
  return card("jump", "Jumps", "<div class='kinds'>" + rows + "</div>" +
    "<p class='legend'><span><i style='background:" + C.A + "'></i>from the sensor skate: height measured</span><span><i style='background:" + C.B + "'></i>from the other skate</span></p>" +
    (falls.length ? "<p class='note num'>" + pl(falls.length, "fall", "falls") + " at " + falls.map(f => mmss(f.t)).join(", ") + ".</p>" : ""),
    { aside: pl(jumps.length, "jump", "jumps") });
}

function spinsBody(r) {
  const spins = r.spins || [];
  if (!spins.length) return card("spin", "Spins", "<p class='empty'>No spins yet.</p>");
  const most = Math.max(...spins.map(p => N(p.turns)), 1);
  const up = spins.filter(p => p.type === "upright").length, sit = spins.filter(p => p.type === "sit").length;
  const total = spins.reduce((m, p) => m + N(p.turns), 0);
  const rows = spins.map((p, i) => `<div class="srow num"><span class="n">${i + 1}</span><span><i class="pill">${spinName(p)}</i></span>` +
    `<span class="turns"><i style="width:${(60 * N(p.turns) / most).toFixed(0)}%"></i><b>${num(p.turns, 1)}${p.sat ? "+" : ""}</b></span>` +
    `<span>${num(p.dur, 1)} s</span><span>${num(p.rpm, 0)} rpm</span></div>`).join("");
  return card("spin", "Spins", "<div class='spins'><div class='srow h'><span>#</span><span>Type</span><span>Turns</span><span>Time</span><span>Speed</span></div>" + rows + "</div>" +
    (spins.some(p => p.sat) ? "<p class='note'>+ the gyroscope hit full scale: at least this many turns.</p>" : ""),
    { aside: [up ? up + " upright" : "", sit ? sit + " sit" : "", num(total, 0) + " turns"].filter(Boolean).join(" · ") });
}

// The whole training on one time axis. Only the lanes with data are drawn and
// they adapt to how much there is: loops and toe loops in one band, waltzes and
// salchows in another, two rows at most each (then marks overlap a little);
// up to 40 jumps they are dots, more than that thin ticks. Overlapping spins
// take a second row.
function timelineBody(r) {
  const dur = Math.max(N(r.dur_s), 1);
  const W = chartW(false), L = 54, R = 8;
  const x = t => L + (W - L - R) * Math.min(Math.max(N(t), 0), dur) / dur;
  const steps = [15, 30, 60, 120, 300, 600, 900, 1800, 3600];
  const tick = steps.find(s => dur / s <= Math.max(5, Math.floor(W / 70))) || 3600;
  const jumps = (r.jumps || []).slice().sort((a, b) => N(a.t) - N(b.t));
  const spins = (r.spins || []).slice().sort((a, b) => N(a.t) - N(b.t));
  const falls = r.falls || [];
  const pauses = (r.pauses || []).slice().sort((a, b) => N(a.t) - N(b.t));
  // Greedy rows: the first row where the mark fits, else the row that ends
  // first (the least overlap). Returns the row of each item and the row count.
  const stack = (items, gap, maxRows) => {
    const ends = [];
    const rows = items.map(it => {
      let k = ends.findIndex(e => it[0] - e >= gap);
      if (k < 0 && ends.length < maxRows) { k = ends.length; ends.push(-1e9); }
      if (k < 0) k = ends.indexOf(Math.min(...ends));
      ends[k] = it[0] + it[1];
      return k;
    });
    return [rows, Math.max(ends.length, 1)];
  };
  const dots = jumps.length <= 40;
  const rad = jumps.length <= 20 ? 5 : 4;
  const JP = dots ? 2 * rad + 3 : 15;
  const gapJ = dots ? 2 * rad + 1 : 3;
  const bandA = jumps.filter(j => caseOf(j) === "A"), bandB = jumps.filter(j => caseOf(j) === "B");
  const sa = stack(bandA.map(j => [x(j.t), 0]), gapJ, 2), sb = stack(bandB.map(j => [x(j.t), 0]), gapJ, 2);
  const nA = bandA.length ? sa[1] : 0, nB = bandB.length ? sb[1] : 0;
  const sr = stack(spins.map(p => [x(p.t), Math.max(x(N(p.t) + N(p.dur)) - x(p.t), 6)]), 3, 2);
  const SP = 12;
  const lanes = [["Moving", 24]];
  if (spins.length) lanes.push(["Spins", Math.max(24, sr[1] * SP + 12)]);
  if (jumps.length) lanes.push(["Jumps", Math.max(24, (nA + nB) * JP + (nA && nB ? 6 : 0) + 12)]);
  if (falls.length) lanes.push(["Falls", 24]);
  const top = {}, hgt = {};
  let yy = 4;
  lanes.forEach(l => { top[l[0]] = yy; hgt[l[0]] = l[1]; yy += l[1]; });
  const plotB = yy, H = plotB + 20;
  const mid = n => top[n] + hgt[n] / 2;
  let s = "";
  lanes.forEach((l, i) => {
    if (i) s += `<line x1="${L}" x2="${W - R}" y1="${top[l[0]]}" y2="${top[l[0]]}" stroke="rgba(${G},.06)"/>`;
    s += `<text x="0" y="${mid(l[0]) + 4}">${l[0]}</text>`;
  });
  for (let t = 0; t <= dur + 1e-6; t += tick) {
    s += `<line x1="${x(t)}" x2="${x(t)}" y1="4" y2="${plotB}" stroke="rgba(${G},${t ? .06 : .2})"/><text x="${x(t)}" y="${H - 4}" text-anchor="${t ? "middle" : "start"}">${mmss(t)}</text>`;
  }
  const tips = [];
  let from = 0;
  const moving = [];
  pauses.forEach(p => { if (N(p.t) > from) moving.push([from, N(p.t)]); from = N(p.t) + N(p.dur); });
  if (from < dur) moving.push([from, dur]);
  moving.forEach(m => { s += `<rect x="${x(m[0])}" y="${mid("Moving") - 5}" width="${Math.max(x(m[1]) - x(m[0]) - 1, 1)}" height="10" rx="5" fill="${C.move}"/>`; });
  pauses.forEach(p => {
    tips.push(`<b>Pause</b> ${mmss(p.t)}–${mmss(N(p.t) + N(p.dur))}, ${num(p.dur, 0)} s.`);
    s += `<rect data-k="tl" data-i="${tips.length - 1}" x="${x(p.t)}" y="${top.Moving}" width="${Math.max(x(N(p.t) + N(p.dur)) - x(p.t), 14)}" height="${hgt.Moving}" fill="transparent"/>`;
  });
  if (spins.length) {
    const y0 = mid("Spins") - sr[1] * SP / 2;
    spins.forEach((p, i) => {
      tips.push(`<b>${spinName(p)} spin</b> at ${mmss(p.t)}: ${num(p.turns, 1)} turns, ${num(p.dur, 1)} s, ${num(p.rpm, 0)} rpm.`);
      const w = Math.max(x(N(p.t) + N(p.dur)) - x(p.t), 6), y = y0 + sr[0][i] * SP + 2;
      s += `<rect x="${x(p.t)}" y="${y}" width="${w}" height="8" rx="4" fill="${C.spin}" stroke="${C.surface}" stroke-width="1"/>`;
      s += `<rect data-k="tl" data-i="${tips.length - 1}" x="${x(p.t) - 3}" y="${y - 2}" width="${w + 6}" height="12" fill="transparent"/>`;
    });
  }
  if (jumps.length) {
    // Loops and toe loops are full marks, waltzes and salchows rings or
    // hollow ticks: the shape tells them apart without the color.
    const total = (nA + nB) * JP + (nA && nB ? 6 : 0);
    const yA = mid("Jumps") - total / 2, yB = yA + nA * JP + (nA ? 6 : 0);
    const draw = (list, st, y0, a) => list.forEach((j, i) => {
      const cx = x(j.t), cy = y0 + st[0][i] * JP + JP / 2;
      tips.push(`<b>${typeName(j)}</b> at ${mmss(j.t)}` + (measured(j) ? `: ${num(j.height_cm, 1)} cm, ${num(j.flight_s, 2)} s in the air.` : "."));
      if (dots) {
        s += a ? `<circle cx="${cx}" cy="${cy}" r="${rad}" fill="${C.A}" stroke="${C.surface}" stroke-width="1.5"/>`
               : `<circle cx="${cx}" cy="${cy}" r="${rad - 1}" fill="${C.surface}" stroke="${C.B}" stroke-width="2.4"/>`;
      } else {
        s += a ? `<rect x="${cx - 1.25}" y="${cy - 6}" width="2.5" height="12" rx="1.25" fill="${C.A}"/>`
               : `<rect x="${cx - 1.5}" y="${cy - 5.5}" width="3" height="11" rx="1.5" fill="${C.surface}" stroke="${C.B}" stroke-width="1.4"/>`;
      }
      s += `<rect data-k="tl" data-i="${tips.length - 1}" x="${cx - 4}" y="${cy - JP / 2}" width="8" height="${JP}" fill="transparent"/>`;
    });
    draw(bandA, sa, yA, true);
    draw(bandB, sb, yB, false);
  }
  falls.forEach(f => {
    tips.push(`<b>Fall</b> at ${mmss(f.t)}.`);
    const cx = x(f.t), cy = mid("Falls");
    s += `<path d="M${cx - 5},${cy - 5}l10,10m0,-10l-10,10" stroke="${C.fall}" stroke-width="2.4" stroke-linecap="round"/>`;
    s += `<rect data-k="tl" data-i="${tips.length - 1}" x="${cx - 8}" y="${top.Falls}" width="16" height="${hgt.Falls}" fill="transparent"/>`;
  });
  const legend = "<p class='legend'>" +
    (bandA.length ? `<span><i style="background:${C.A};border-radius:99px"></i>loop, toe loop</span>` : "") +
    (bandB.length ? `<span><i style="border:2px solid ${C.B};border-radius:99px;box-sizing:border-box"></i>waltz, salchow</span>` : "") +
    (spins.length ? `<span><i style="background:${C.spin}"></i>spin</span>` : "") + "</p>";
  return card("timeline", "Session", svg(W, H, "Training timeline", s) + legend + readout("tl", tips, "Tap a jump, a spin or a pause."),
    { aside: mmss(dur) });
}

// ---------- details ----------
// Height of loops and toe loops over the training: first third against last
// third, a straight trend line, and the jump to jump spread.
function trendBody(r) {
  const a = (r.jumps || []).filter(measured);
  if (a.length < 6) return card("trend", "Height over time", `<p class='empty'>Shows from 6 loops or toe loops (${a.length} so far).</p>`, { beta: 1 });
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
  const W = chartW(true), L = 30, R = 8, T = 8, PH = 110, H = T + PH + 22;
  const top = niceMax(Math.max(...hs), 5);
  const x = t => L + (W - L - R) * Math.min(Math.max(t, 0), dur) / dur;
  const y = v => T + PH - PH * Math.min(Math.max(v, 0), top) / top;
  let s = "";
  for (let v = 0; v <= top; v += top > 20 ? 10 : 5) {
    s += `<line x1="${L}" x2="${W - R}" y1="${y(v)}" y2="${y(v)}" stroke="rgba(${G},${v ? .06 : .25})"/><text x="${L - 5}" y="${y(v) + 4}" text-anchor="end">${v}</text>`;
  }
  s += `<line x1="${x(0)}" x2="${x(dur)}" y1="${y(mean + slope * (0 - tm))}" y2="${y(mean + slope * (dur - tm))}" stroke="${C.ink}" stroke-opacity=".5" stroke-width="2" stroke-dasharray="5 4"/>`;
  const tips = [];
  a.forEach((j, i) => {
    const toe = j.type === "toe_loop";
    s += `<circle cx="${x(ts[i])}" cy="${y(hs[i])}" r="4.5" fill="${toe ? C.surface : C.A}" stroke="${C.A}" stroke-width="2"/>`;
    s += `<rect data-k="ht" data-i="${i}" x="${x(ts[i]) - 8}" y="${T}" width="16" height="${PH}" fill="transparent"/>`;
    tips.push(`<b>${typeName(j)}</b> at ${mmss(j.t)}: ${num(hs[i], 1)} cm.`);
  });
  s += `<text x="${L}" y="${H - 4}">0:00</text><text x="${W - R}" y="${H - 4}" text-anchor="end">${mmss(dur)}</text>`;
  const change = last - first, pct = first > 0 ? 100 * change / first : 0;
  const steady = Math.abs(change) < spread / 2;
  const verdict = steady ? "Steady height" : change < 0 ? `Down ${num(-change, 1)} cm (${num(pct, 0)}%)` : `Up ${num(change, 1)} cm (+${num(pct, 0)}%)`;
  return card("trend", "Height over time",
    `<p class="verdict${!steady && change < 0 ? " down" : ""}">${verdict}</p>` +
    `<div class="pair num"><span><b>${num(first, 1)}</b>cm first ${k}</span><span><b>${num(last, 1)}</b>cm last ${k}</span></div>` +
    svg(W, H, "Height of each loop and toe loop over the training", s) +
    "<p class='legend'><span><i style='background:" + C.A + ";border-radius:99px'></i>loop</span><span><i style='border:2px solid " + C.A + ";border-radius:99px;width:10px;height:10px;box-sizing:border-box'></i>toe loop</span>" +
    `<span>dashed: trend ${slope >= 0 ? "+" : "−"}${num(Math.abs(slope * 600), 1)} cm / 10 min</span><span>±${num(spread, 1)} cm jump to jump</span></p>` +
    readout("ht", tips, "Tap a jump for its height."), { beta: 1 });
}

function everyJumpBody(r) {
  const jumps = r.jumps || [];
  if (!jumps.length) return "";
  const tallest = jumps.reduce((m, j) => measured(j) ? Math.max(m, N(j.height_cm)) : m, 0);
  const shown = pick.all ? jumps.length : Math.min(jumps.length, 6);
  const rows = jumps.slice(0, shown).map((j, i) => {
    const on = pick.jump === i, ok = measured(j);
    const bar = ok ? `<div class="bar"><i style="width:${(100 * N(j.height_cm) / Math.max(tallest, 1)).toFixed(1)}%"></i></div>`
      : `<span class="muted">${j.case === "A" ? "out of range" : "other skate"}</span>`;
    const val = ok ? `${num(j.height_cm, 1)} cm<small>${num(j.flight_s, 2)} s</small>` : "–";
    let out = `<button class="jrow${on ? " on" : ""}" type="button" data-k="jump" data-i="${i}" aria-expanded="${on}"><span class="n">${i + 1}</span><span class="num">${mmss(j.t)}</span>${typeChip(j)}${bar}<span class="v num">${val}</span></button>`;
    if (on) {
      const f = (v, label, wide) => `<p${wide ? " class='wide'" : ""}><span>${label}</span><b class="num">${v}</b></p>`;
      out += "<div class='detail'>" +
        f((j.air_cap ? "≥ " : "") + num(j.skate_air_s, 2) + " s", "Sensor skate in the air") +
        (j.case === "A" ? f(num(j.flight_s, 3) + " s", "Flight") + f(ok ? num(j.height_cm, 1) + " cm" : "–", "Height") +
          f(num(j.turns, 2), "Turns in the air") : f("other skate", "Takeoff")) +
        (j.sat ? f("at least this many turns", "Gyroscope at full scale", 1) : "") + "</div>";
    }
    return out;
  }).join("");
  const more = jumps.length > 6 ? `<button class="more" type="button" data-k="all" data-i="1">${pick.all ? "Show less" : "Show all " + jumps.length}</button>` : "";
  return card("list", "Every jump", "<div style='margin-top:8px'>" + rows + "</div>" + more, { aside: "tap for details" });
}

function turnsBody(jumps) {
  const all = jumps.map((j, i) => Object.assign({}, j, { n: i + 1 }));
  const a = all.filter(j => j.case === "A");
  if (!a.length) return "";
  const W = chartW(true), L = 100, R = 78, RH = 24, T = 4;
  const H = T + a.length * RH + 18;
  const top = niceMax(Math.max(1.5, ...a.map(j => N(j.turns) + N(j.turns_pre))), 0.5);
  const x = v => L + (W - L - R) * Math.min(v, top) / top;
  let s = "";
  for (let v = 0; v <= top + 1e-6; v += 0.5) {
    s += `<line x1="${x(v)}" x2="${x(v)}" y1="${T}" y2="${H - 16}" stroke="rgba(${G},${v === 1 ? .45 : v ? .06 : .25})"${v === 1 ? " stroke-dasharray='3 3'" : ""}/><text x="${x(v)}" y="${H - 3}" text-anchor="middle">${v}</text>`;
  }
  const tips = [];
  a.forEach((j, i) => {
    const fl = N(j.turns), pre = N(j.turns_pre), yy = T + i * RH;
    s += hbar(L, yy + 7, x(fl) - L, RH - 14, C.A);
    if (pre > 0) s += hbar(x(fl) + 2, yy + 7, x(fl + pre) - x(fl) - 2, RH - 14, C.pre);
    s += `<text x="4" y="${yy + RH / 2 + 4}" class="ink">${j.n}</text><text x="22" y="${yy + RH / 2 + 4}">${typeShort(j)} · ${mmss(j.t)}</text>`;
    s += `<text x="${W - 2}" y="${yy + RH / 2 + 4}" text-anchor="end"><tspan class="ink">${num(fl, 2)}</tspan> + ${num(pre, 2)}</text>`;
    s += `<rect data-k="turn" data-i="${i}" x="0" y="${yy}" width="${W}" height="${RH}" fill="transparent"/>`;
    tips.push(`<b>${typeName(j)}</b> at ${mmss(j.t)}: ${num(fl, 2)} turns in the air, ${num(fl * 60 / Math.max(N(j.flight_s), 0.01), 0)} rpm; ${num(pre, 2)} on the entry.`);
  });
  return card("turns", "Turns per jump", svg(W, H, "Turns per loop and toe loop", s) +
    "<p class='legend'><span><i style='background:" + C.A + "'></i>in the air</span><span><i style='background:" + C.pre + "'></i>entry, last 0.8 s on the ice</span><span>dashed: 1 turn</span></p>" +
    readout("turn", tips, "Tap a jump for its turns."), { beta: 1 });
}

function strideBody(r) {
  const c = r.cadence || {};
  const n = c.n || [];
  const step = N(c.s) || 10;
  const dur = Math.max(N(r.dur_s) || n.length * step, 1);
  const head = `<div class="pair num"><span><b>${N(r.strides)}</b>strides</span><span><b>${num(r.strides_per_min, 1)}</b>per minute</span></div>`;
  if (!n.length) return card("stride", "Strides", head, { beta: 1, aside: "sensor skate" });
  const W = chartW(true), L = 28, R = 6, T = 8, PH = 96, H = T + PH + 20;
  const x = t => L + (W - L - R) * Math.min(t, dur) / dur;
  const len = i => i < n.length - 1 ? step : Math.max(dur - i * step, 1);
  const rate = n.map((v, i) => v * 60 / len(i));
  const top = niceMax(Math.max(...rate), 10);
  const y = v => T + PH - PH * v / top;
  let s = "";
  (r.pauses || []).forEach(p => {
    s += `<rect x="${x(p.t)}" y="${T}" width="${Math.max(x(N(p.t) + N(p.dur)) - x(p.t), 1)}" height="${PH}" fill="rgba(${G},.06)"/>`;
  });
  [0, top / 2, top].forEach(v => {
    s += `<line x1="${L}" x2="${W - R}" y1="${y(v)}" y2="${y(v)}" stroke="rgba(${G},${v ? .08 : .25})"/><text x="${L - 5}" y="${y(v) + 4}" text-anchor="end">${v}</text>`;
  });
  const tips = [];
  n.forEach((v, i) => {
    const x0 = x(i * step), x1 = x(i * step + len(i));
    s += vbar(x0 + 1, y(rate[i]), Math.max(x1 - x0 - 2, 1), T + PH - y(rate[i]), C.stride);
    s += `<rect data-k="cad" data-i="${i}" x="${x0}" y="${T}" width="${x1 - x0}" height="${PH}" fill="transparent"/>`;
    tips.push(`<b>${mmss(i * step)}–${mmss(i * step + len(i))}</b>: ${pl(v, "stride", "strides")}, ${num(rate[i], 0)} per minute.`);
  });
  s += `<text x="${L}" y="${H - 4}">0:00</text><text x="${(L + W - R) / 2}" y="${H - 4}" text-anchor="middle">${mmss(dur / 2)}</text><text x="${W - R}" y="${H - 4}" text-anchor="end">${mmss(dur)}</text>`;
  return card("stride", "Strides", head + svg(W, H, "Strides per minute over the training", s) +
    "<p class='legend'><span><i style='background:" + C.stride + "'></i>per minute, " + step + " s steps</span>" +
    ((r.pauses || []).length ? "<span><i style='background:rgba(" + G + ",.18)'></i>pause</span>" : "") + "</p>" +
    readout("cad", tips, "Tap a bar for its strides."), { beta: 1, aside: "sensor skate" });
}

function movingBody(r) {
  const act = N(r.active_s), still = N(r.still_s), tot = Math.max(act + still, 1);
  const pauses = r.pauses || [];
  return card("move", "Moving and still",
    `<div class="split"><i style="width:${(100 * act / tot).toFixed(1)}%;background:${C.move}"></i><i style="flex:1;background:rgba(${G},.16)"></i></div>` +
    `<div class="pair num"><span><b>${mmss(act)}</b>moving</span><span><b>${mmss(still)}</b>still</span></div>` +
    (pauses.length ? "<div class='rows num'><p class='h'><span>#</span><span>From</span><span>To</span><span>Pause</span></p>" +
      pauses.map((p, i) => `<p><span>${i + 1}</span><span>${mmss(p.t)}</span><span>${mmss(N(p.t) + N(p.dur))}</span><span>${num(p.dur, 0)} s</span></p>`).join("") + "</div>"
      : "<p class='note'>No pauses.</p>"));
}

// Two files: the report the engine made (summary and every event, JSON) and
// the raw log, every 500 Hz sample the engine got, as code/logger writes it.
// The raw log exists only in a firmware flashed with raw, and only once the
// training is closed.
function downloads(state) {
  const waiting = state === "training" && snap.waiting === "1";
  const reportOk = linkOk && (state === "results" || state === "interrupted" || (state === "training" && !waiting));
  const rawOn = snap.raw === "1", rawBytes = N(snap.raw_bytes);
  const rawOk = linkOk && rawOn && (state === "results" || state === "interrupted" || state === "ready") && rawBytes > 64;
  $("dlReport").className = "btn" + (reportOk ? "" : " off");
  $("dlRaw").className = "btn" + (rawOk ? "" : " off");
  $("dlReport").setAttribute("aria-disabled", reportOk ? "false" : "true");
  $("dlRaw").setAttribute("aria-disabled", rawOk ? "false" : "true");
  let note = "";
  if (!linkOk || state === "loading") note = "";
  else if (!rawOn) note = "Raw log off in this firmware: flash it with raw to keep it.";
  else if (state === "training") note = "The raw log is ready when the training ends.";
  else if (rawBytes > 64) note = "Raw log " + (rawBytes / 1048576).toFixed(1) + " MB, " + mmss((rawBytes - 64) / 12 / 500) + " at 500 Hz.";
  else note = "No raw log yet.";
  if (rawOn && snap.raw_note) note += " " + snap.raw_note.charAt(0).toUpperCase() + snap.raw_note.slice(1) + ".";
  $("dlNote").textContent = note;
}

// The splash covers the page until the board has answered once (or did not
// answer at all), and stays at least a moment so it never just flickers.
const splashFrom = Date.now();
let splashGoing = false;
function hideSplash() {
  const splash = $("splash");
  if (!splash || splashGoing) return;
  splashGoing = true;
  const wait = Math.max(0, 700 - (Date.now() - splashFrom));
  setTimeout(() => {
    splash.classList.add("out");
    document.body.classList.remove("booting");
    setTimeout(() => splash.remove(), 700);
  }, wait);
}

// The page is redrawn every second during a live training. Writing innerHTML
// rebuilt every card, icon and chart each time, and the blurred cards flashed.
// patch() keeps the nodes that are already there and changes only the text
// and the attributes that differ; a node is replaced only when its kind changes.
const reduceMotion = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;
const plainNumber = /^-?\d+(\.\d+)?$/;
// A number in a .num element counts from its old value to the new one; the
// clock (m:ss) and any other text change at once.
function setText(node, value) {
  if (node._to === value) return;
  const from = node.nodeValue;
  const parent = node.parentNode;
  node._to = value;
  if (reduceMotion || !parent || !parent.classList || !parent.classList.contains("num") ||
      !plainNumber.test(value) || !plainNumber.test(from)) {
    node.nodeValue = value;
    return;
  }
  const a = parseFloat(from), b = parseFloat(value), dec = (value.split(".")[1] || "").length, t0 = performance.now();
  const step = now => {
    if (node._to !== value) return;
    const k = Math.min(1, (now - t0) / 500), e = 1 - Math.pow(1 - k, 3);
    node.nodeValue = k < 1 ? (a + (b - a) * e).toFixed(dec) : value;
    if (k < 1) requestAnimationFrame(step);
  };
  requestAnimationFrame(step);
}
function patchAttrs(cur, next) {
  for (const at of Array.from(cur.attributes)) if (!next.hasAttribute(at.name)) cur.removeAttribute(at.name);
  for (const at of Array.from(next.attributes)) if (cur.getAttribute(at.name) !== at.value) cur.setAttribute(at.name, at.value);
}
function patchChildren(cur, next) {
  const a = Array.from(cur.childNodes), b = Array.from(next.childNodes);
  b.forEach((n, i) => {
    const o = a[i];
    if (!o) cur.appendChild(n.cloneNode(true));
    else if (o.nodeType !== n.nodeType || o.nodeName !== n.nodeName) cur.replaceChild(n.cloneNode(true), o);
    else if (n.nodeType === 3) { if (o.nodeValue !== n.nodeValue || o._to !== undefined) setText(o, n.nodeValue); }
    else if (n.nodeType === 1) { patchAttrs(o, n); patchChildren(o, n); }
    else if (o.nodeValue !== n.nodeValue) o.nodeValue = n.nodeValue;
  });
  for (let i = a.length - 1; i >= b.length; --i) cur.removeChild(a[i]);
}
function patch(el, html) {
  const next = document.createElement("div");
  next.innerHTML = html;
  patchChildren(el, next);
}

function draw() {
  const state = !linkOk ? "nolink" : loaded ? snap.state || "ready" : "loading";
  const elapsed = snap.fed ? Math.round(N(snap.fed) / 500) : 0;
  const chip = $("chip");
  chip.className = "chip " + ({ ready:"ready", training:"live", results:"done", interrupted:"bad", nolink:"bad" }[state] || "");
  chip.querySelector("span").textContent = { loading:"Connecting…", ready:"Ready", training:snap.waiting === "1" ? "Waiting for taps" : "Live " + mmss(elapsed), results:"Results", interrupted:"Partial", nolink:"No link" }[state] || state;
  const m4 = snap.m4 === "1", m7 = snap.m7 === "1", imu = snap.sensor === "1";
  [["coreM4", m4], ["coreM7", m7], ["coreIMU", imu]].forEach(c => { $(c[0]).className = "chip " + (c[1] ? "on" : "off"); });
  $("boardSum").textContent = linkOk ? [m4 ? "M4 on" : "M4 off", m7 ? "M7 on" : "M7 off", imu ? "sensor ok" : "no sensor"].join(" · ") : "no link";
  downloads(state);
  if (state !== "loading") hideSplash();
  if (state === "nolink") return;
  const key = state + "|" + (state === "training" ? elapsed + "|" + snap.waiting : "") + "|" + reportText + "|" + JSON.stringify(pick);
  if (key === drawn) return;
  drawn = key;
  const r = report || {};
  patch($("hero"), heroBody(state, r, elapsed));
  const has = state !== "ready" && !(state === "training" && snap.waiting === "1") && N(r.dur_s) > 0;
  patch($("best"), has ? bestBody(r) : "");
  patch($("metrics"), has
    ? section("Overview") + "<div class='grid2'>" + jumpTypesBody(r) + spinsBody(r) + "</div>" + timelineBody(r) +
      section("Details") + "<div class='grid2'>" + trendBody(r) + turnsBody(r.jumps || []) + strideBody(r) + movingBody(r) + "</div>" + everyJumpBody(r)
    : "");
  if ($("start")) $("start").onclick = () => { unlockVoice(); post("/start"); };
  if ($("stop")) $("stop").onclick = () => { if (confirm(snap.waiting === "1" ? "Cancel the training?" : "Stop the training?")) post("/stop"); };
  if ($("newer")) $("newer").onclick = () => { unlockVoice(); if (confirm("Start a new training? This one is deleted.")) post("/new"); };
}
// When three toe taps start or end the training the phone beeps, says it and
// vibrates. Browsers play sound only after a touch on the page, so Start and
// New training unlock it, and the page must stay open with the screen on.
// iPhones do not vibrate from a web page. The board has no internet, so only
// voices installed on the phone are used.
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
  setTimeout(() => { banner.hidden = true; }, 4000);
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
    loaded = true;
    const preview = lines(await (await fetch("/preview")).text());
    $("gx").textContent = preview.gx || "–";
    $("gy").textContent = preview.gy || "–";
    $("gz").textContent = preview.gz || "–";
    linkOk = true;
    if (snap.state === "interrupted") {
      $("banner").hidden = false;
      $("banner").className = "banner bad";
      $("banner").textContent = "The last training was cut off: partial results.";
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
  if (k === "all") pick.all = !pick.all;
  else if (pick[k] === i && k === "jump") delete pick[k];
  else pick[k] = i;
  draw();
});
if (window.matchMedia) {
  const dark = window.matchMedia("(prefers-color-scheme: dark)");
  const swap = () => { readTheme(); drawn = ""; draw(); };
  if (dark.addEventListener) dark.addEventListener("change", swap); else if (dark.addListener) dark.addListener(swap);
}
let resizeAt = 0;
window.addEventListener("resize", () => {
  clearTimeout(resizeAt);
  resizeAt = setTimeout(() => { drawn = ""; draw(); }, 150);
});
$("reboot").onclick = () => { if (confirm("Reboot the board?")) post("/reboot"); };
$("power").onclick = () => { if (confirm("Power the board off?")) post("/poweroff"); };
draw();
setInterval(tick, 1000);
tick();

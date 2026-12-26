"use strict";

const VERSION = "2", APPRENTICE = 11;
const $ = (s, el = document) => el.querySelector(s);
const view = $("#view");
const esc = s => String(s).replace(/[&<>"]/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));
const sleep = ms => new Promise(r => setTimeout(r, ms));
const number = n => Number(n).toLocaleString("en");

const settings = {
  get(k, d) { try { const v = localStorage.getItem("market-" + k); return v === null ? d : v; } catch (e) { return d; } },
  set(k, v) { try { localStorage.setItem("market-" + k, v); } catch (e) { return; } }
};

const ZH = window.MARKET_ZH;
const asked = new URLSearchParams(location.search).get("lang");
if (asked === "zh" || asked === "en") settings.set("lang", asked);
let lang = settings.get("lang", (navigator.language || "en").toLowerCase().startsWith("zh") ? "zh" : "en");
const fill = (text, values) => text.replace(/\{(\d)\}/g, (all, i) => values[i]);
function tr(text) {
  if (lang !== "zh" || typeof text !== "string") return text;
  if (ZH.text[text]) return ZH.text[text];
  const values = [], key = text.replace(/\d+/g, n => `{${values.push(n) - 1}}`);
  return ZH.text[key] ? fill(ZH.text[key], values) : text;
}
function T(parts, ...values) {
  const key = parts.reduce((all, part, i) => `${all}{${i - 1}}${part}`);
  return fill(lang === "zh" && ZH.text[key] || key, values);
}
const localDay = at => new Date(at.replace(" ", "T") + "Z").toLocaleDateString("sv-SE");
const lower = s => lang === "zh" ? s : s.toLowerCase();
const plural = (n, w) => lang === "zh" ? fill(ZH.unit[w], [number(n)]) : `${number(n)} ${n === 1 ? w : w === "loss" ? "losses" : w === "level" ? "levels" : w + "s"}`;
const join = (...parts) => parts.filter(Boolean).join(lang === "zh" ? "" : " ");

let native = false, worker = null, waiting = new Map(), counter = 0, warned = false;

function post(message) {
  return new Promise((resolve, reject) => {
    const id = ++counter;
    waiting.set(id, { resolve, reject });
    worker.postMessage({ id, ...message });
  });
}
async function boot() {
  if (/^(localhost|127\.0\.0\.1)$/.test(location.hostname)) {
    try {
      const r = await fetch("/api/state", { method: "POST", headers: { "X-Market": "1" } });
      if (r.ok) { native = true; return; }
    } catch (e) { native = false; }
  }
  const load = async name => {
    const r = await fetch(`${name}?v=${VERSION}`);
    if (!r.ok) throw new Error(T`Could not load ${name}. Check your connection and reload.`);
    return r.arrayBuffer();
  };
  const [wasm, brain] = await Promise.all([load("market.wasm"), load("brain.db")]);
  worker = new Worker("worker.js");
  worker.onmessage = e => {
    if (e.data.unsaved) { if (!warned) { warned = true; toast(T`This browser is not letting the game save. Your progress will be lost when you close it.`); } return; }
    const w = waiting.get(e.data.id);
    waiting.delete(e.data.id);
    if (e.data.error) w.reject(new Error(e.data.error)); else w.resolve(e.data.result);
  };
  worker.onerror = e => { for (const w of waiting.values()) w.reject(new Error(e.message || T`The engine stopped.`)); waiting.clear(); };
  await post({ kind: "boot", wasm, brain });
  if ("serviceWorker" in navigator && location.protocol === "https:") navigator.serviceWorker.register("sw.js").catch(() => {});
  if (navigator.storage && navigator.storage.persist) navigator.storage.persist().catch(() => {});
}
async function api(path, params = {}) {
  const query = Object.entries(params).map(([k, v]) => `${k}=${v}`).join("&");
  let r;
  if (native) r = await (await fetch(`/api/${path}?${query}`, { method: "POST", headers: { "X-Market": "1" } })).json();
  else r = await post({ kind: "api", path, query });
  if (r.error) throw new Error(tr(r.error));
  return r;
}

let toastTimer;
function toast(text) {
  const t = $("#toast");
  t.textContent = text;
  t.classList.add("on");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => t.classList.remove("on"), 3600);
}
const speak = text => { $("#spoken").textContent = text; };

let audio;
function sound(kind, tier = 1) {
  if (settings.get("sound", "on") !== "on") return;
  try {
    audio = audio || new (window.AudioContext || window.webkitAudioContext)();
    if (audio.state === "suspended") audio.resume();
    const notes = { merge: [330 * 2 ** (tier / 6), 495 * 2 ** (tier / 6)], tap: [240], move: [180], serve: [660, 880, 1320], end: [523, 659, 784, 1047], no: [150] }[kind];
    notes.forEach((f, i) => {
      const t = audio.currentTime + i * 0.07, o = audio.createOscillator(), g = audio.createGain();
      o.type = kind === "tap" || kind === "move" || kind === "no" ? "triangle" : "sine";
      o.frequency.setValueAtTime(f, t);
      g.gain.setValueAtTime(0.0001, t);
      g.gain.exponentialRampToValueAtTime(0.16, t + 0.012);
      g.gain.exponentialRampToValueAtTime(0.0001, t + 0.16);
      o.connect(g).connect(audio.destination);
      o.start(t);
      o.stop(t + 0.18);
    });
  } catch (e) { audio = null; }
}

let goods = {}, visit = 0;
const alive = v => v === visit;
const nameOf = k => goods[k] ? tr(goods[k].name) : "";
const wordOf = k => goods[k] ? goods[k].name : "";
const named = k => `<span data-phrase="${wordOf(k)}">${nameOf(k)}</span>`;
const COIN = '<svg class="coin" viewBox="0 0 24 24" aria-hidden="true"><circle cx="12" cy="12" r="10" fill="#f7c948" stroke="#8a5a1c" stroke-width="2"/><path d="M12 7v10M9 9.500h4.500a2 2 0 0 1 0 4H9.500" fill="none" stroke="#8a5a1c" stroke-width="2" stroke-linecap="round"/></svg>';
const parseBoard = text => {
  const cells = Array(36).fill(0), boxes = [];
  for (const part of text ? text.split(",") : []) { const [c, k, shut] = part.split(":").map(Number); cells[c] = k; if (shut) boxes.push(c); }
  return { cells, boxes };
};
const parseOrders = text => (text ? text.split(",") : []).map((part, i) => { const [need, price, wait] = part.split(":"); return { need: need.split("+").map(Number), price: Number(price), wait: Number(wait), ready: 0, face: i * 5 + 1 }; });
const ACTS = { C: TAP, D: DRAG, V: SERVE, L: SELL };
const parseAnswer = text => (text ? text.split(" ") : []).map(s => { const [a, b] = s.slice(1).split(">").map(Number); return { kind: ACTS[s[0]], a, b: b || 0 }; });
const PAIRS = [[0, 3], [1, 4], [2, 3], [4, 0]];
const crateSet = (n, level) => Array.from({ length: n }, (_, i) => ({ first: i * 7 + 1, second: level >= 5 ? PAIRS[i][1] * 7 + 1 : 0 }));
const checkReady = (orders, day) => orders.forEach(o => {
  const have = {};
  day.cells.forEach((k, c) => { if (k && !day.boxes.includes(c)) have[k] = (have[k] || 0) + 1; });
  o.have = o.need.map(k => have[k] > 0 && have[k]-- > 0);
  o.ready = o.need.length && o.have.every(Boolean) ? 1 : 0;
});

function describe(act, day) {
  const k = day.cells[act.a], o = day.cells[act.b];
  if (act.kind === TAP) { const c = day.crates[act.a]; return T`tap the crate with the ${named(c.first)}`; }
  if (act.kind === SERVE) return T`serve the order for ${day.orders[act.a].need.map(named).join(", ")}`;
  if (act.kind === SELL) return T`sell the ${named(k)}`;
  if (act.kind === FINISH) return T`close the stall`;
  if (!o) return T`move the ${named(k)}`;
  return k === KNIFE ? T`cut the ${named(o)}` : k === SPICE ? T`put spice on the ${named(o)}` : T`merge one ${named(k)} into the other`;
}
const upper = s => s.replace(/^(<[^>]*>)?([a-z])/, (all, tag, letter) => (tag || "") + letter.toUpperCase());

function orderCards(orders, live) {
  return orders.map((o, i) => !o.need.length ? '<div class="order empty"></div>' : `<button class="order${o.ready ? " ready" : ""}${o.wait > 0 && o.wait <= 4 ? " leaving" : ""}" data-order="${i}" ${live ? "" : "tabindex=-1"}>
    <span class="face">${Art.face(o.face)}</span><span class="wants">${o.need.map((k, j) => `<span class="want${o.have[j] ? " have" : ""}" data-phrase="${wordOf(k)}">${Art.item(k, nameOf(k))}</span>`).join("")}</span>
    <span class="pay">${COIN}${o.price}</span>${o.wait > 0 ? `<span class="wait">${plural(o.wait, "tap")}</span>` : ""}</button>`).join("");
}

function stage(kind, parts, table) {
  const el = document.createElement("div");
  el.className = "stage " + kind;
  el.innerHTML = parts;
  $(".place", el).replaceWith(table.el);
  view.replaceChildren(el);
  return s => $(s, el);
}

async function street(v, pick) {
  const s = await api("state");
  if (!alive(v)) return;
  const now = s.levels[s.current - 1], finished = s.levels.every(l => l.passed);
  let selected = pick ? Number(pick) : s.current;
  const step = !now.lesson ? { text: T`Start lesson ${now.id}`, to: `#lesson/${now.id}` } : now.solved < s.need ? { text: now.solved ? T`Solve ${plural(s.need - now.solved, "more puzzle")}` : T`Solve three puzzles`, to: `#puzzles/${now.id}` } : { text: T`Open next to ${tr(now.name)}`, to: `#open/${now.id}` };
  view.innerHTML = `<div class="weave" aria-hidden="true"></div><div class="street"><section class="intro"><div class="switch" role="group" aria-label="${T`Language`}"><button data-lang="zh" lang="zh-Hant" aria-pressed="${lang === "zh"}">中文版</button><button data-lang="en" lang="zh-Hant" aria-pressed="${lang === "en"}">英文學習版</button></div>
    <h1>${T`Merge Market`}</h1>
    <p class="measure">${finished ? T`You have earned more than every stall on the street. Legend is always ready for another day.` : T`Merge two into one, serve your customers, and earn more than the stall next door. You are at stall ${now.id} of 10, next to ${tr(now.name)}.`}</p>
    <div class="row">${s.unfinished ? `<a class="button main" href="#day/${s.unfinished}">${T`Go back to your stall`}</a>` : ""}<button class="${s.unfinished ? "" : "main"}" data-now="${s.next}">${T`Play now`}</button><a class="button" href="#pick">${T`Pick a neighbor`}</a><a class="button" href="${finished ? "#open/10" : step.to}">${finished ? T`Open next to Legend` : step.text}</a></div>
    <p class="measure soft">${T`Play now skips the lessons and puts you next to ${tr(s.levels[s.next - 1].name)}.`}</p>
    ${lang === "en" ? '<p class="measure soft">Press and hold any word or picture to see what it means.<br><span lang="zh-Hant">長按任何英文單字或商品圖案，就會出現中文解釋和例句。</span></p>' : ""}</section>
    <div class="stack"><ol class="stalls"></ol><section class="sheet" id="apprentice"></section></div></div>`;
  $(".switch").addEventListener("click", e => { const b = e.target.closest("[data-lang]"); if (b && b.dataset.lang !== lang) useLanguage(b.dataset.lang); });
  const list = $(".stalls");
  const draw = () => {
    list.innerHTML = s.levels.map(l => {
      const ready = l.lesson && l.solved >= s.need, name = tr(l.name);
      const row = (title, tick, text, button) => `<li class="step"><div><h3>${title}</h3><p>${join(tick && `<span class="tick">${tick}</span>`, text)}</p></div>${button}</li>`;
      const link = (to, text, main) => `<a class="button${main ? " main" : ""}" href="#${to}/${l.id}">${text}</a>`;
      const inside = l.id !== selected ? "" : `<div class="inside"><p>${tr(l.about)}</p>${l.open ? `<ul class="steps">${
        row(T`Learn`, l.lesson ? T`Done.` : "", T`${plural(l.steps, "short step")}: ${lower(tr(l.skill))}`, link("lesson", l.lesson ? T`Read again` : T`Start`, !l.lesson))
        }${row(T`Solve`, l.solved >= s.need ? T`Done.` : "", l.solved < s.need ? T`${l.solved} of ${l.puzzles} puzzles solved, ${s.need} needed` : T`${l.solved} of ${l.puzzles} puzzles solved`, link("puzzles", T`Puzzles`, l.lesson && l.solved < s.need))
        }${row(T`Earn more than ${name}`, l.passed ? T`Done.` : "", l.wins + l.losses ? T`${plural(l.wins, "win")}, ${plural(l.losses, "loss")}` : T`Usually earns about ${number(l.takings)} coins`, ready ? link("open", T`Open`, !l.passed) : `<button disabled>${T`Open`}</button>`)}</ul>`
        : `<p class="soft">${T`Earn more than ${tr(s.levels[l.id - 2].name)} to open here.`}</p>`}</div>`;
      return `<li class="stall ${l.passed ? "passed" : l.open ? "now" : "shut"}" style="--c:${["#1f8a5b", "#f08a24", "#2f6db3", "#1b8a94", "#d8412f"][(l.id - 1) % 5]}"><button class="front" data-level="${l.id}" aria-expanded="${l.id === selected}"><span class="awning" aria-hidden="true"></span><span class="number">${l.id}</span><span class="who">${name}</span><span class="what">${tr(l.skill)}</span></button>${inside}</li>`;
    }).join("");
  };
  draw();
  list.addEventListener("click", e => { const b = e.target.closest("[data-level]"); if (!b) return; const id = Number(b.dataset.level); selected = selected === id ? 0 : id; const before = b.getBoundingClientRect().top; draw(); const again = $(`[data-level="${id}"]`); again.focus({ preventScroll: true }); scrollBy(0, again.getBoundingClientRect().top - before); });
  const r = s.apprentice;
  $("#apprentice").innerHTML = `<div><h2>${T`Apprentice`}</h2><p class="measure">${join(T`This stall starts as a beginner and studies the days you spend next to it.`, r.generation && T`It has studied ${plural(r.generation, "time")}. Your score is ${r.wins} to ${r.losses}.`)}</p></div><div class="row"><a class="button main" href="#open/11">${T`Open next to the apprentice`}</a>${r.waiting ? `<a class="button" href="#study">${T`Let it study ${plural(r.waiting, "new day")}`}</a>` : ""}</div>`;
}

async function lesson(v, level) {
  const [l, s] = await Promise.all([api("lesson", { level }), api("state")]);
  if (!alive(v)) return;
  const info = s.levels[level - 1];
  let i = 0, day, orders, answered;
  const table = new Table({ onAct: attempt, onPick: c => { picked = c; panel(); } });
  let picked = -1, message = "";
  const q = stage("lesson", '<div class="flow"><p class="soft"></p><h2></h2><p class="body"></p></div><div class="orders"></div><div class="place"></div><div class="slot"><div class="say"></div></div><div class="row nav"></div>', table);
  const last = () => i === l.steps.length - 1;
  function show() {
    const t = l.steps[i], asks = !!t.answer, board = parseBoard(t.board), n = board.cells.filter(k => k >= CRATE).length;
    day = { ...board, crates: crateSet(n, Number(level)), stock: Number(t.stock) };
    orders = parseOrders(t.orders);
    answered = !asks;
    q(".soft").textContent = T`Level ${level}, ${tr(info.name)}. Step ${i + 1} of ${l.steps.length}`;
    q("h2").textContent = tr(t.title);
    q(".body").textContent = tr(t.body);
    q(".flow").scrollTop = 0;
    table.el.hidden = !t.board;
    q(".slot").hidden = !asks;
    message = T`Your turn. Try it on the table.`;
    draw();
    controls(!asks);
  }
  function draw(from) {
    checkReady(orders, day);
    q(".orders").innerHTML = orderCards(orders, !answered);
    q(".orders").hidden = !orders.length;
    table.set(day, { live: !answered, from });
    panel();
  }
  function panel(kind = "") {
    const k = picked >= 0 ? day.cells[picked] : 0, say = q(".say");
    say.className = "say" + kind;
    say.innerHTML = k && !answered ? `<span class="icon">${Art.item(k)}</span><span class="grow">${named(k)}</span><button data-sell>${T`Sell for ${goods[k].sale}`}</button>` : `<span class="grow">${message}</span>`;
  }
  const controls = ready => { q(".nav").innerHTML = `${i ? `<button data-go="-1">${T`Back`}</button>` : ""}<button data-go="1" class="${ready ? "main" : ""}">${last() ? T`Finish lesson` : ready ? T`Next` : T`Skip`}</button>`; };
  function attempt(act) {
    const t = l.steps[i], good = parseAnswer(t.answer).some(a => a.kind === act.kind && a.a === act.a && (act.kind !== DRAG || a.b === act.b));
    if (!good) { message = T`Not quite. Read the step again and try something else.`; sound("no"); panel(" bad"); speak(message); return; }
    let from = null;
    if (act.kind === DRAG) {
      const made = mergesInto(day.cells[act.a], day.cells[act.b]), knife = day.cells[act.a] === KNIFE;
      const cells = day.cells.slice(), near = [act.b - 1, act.b + 1, act.b - WIDE, act.b + WIDE].filter(c => c >= 0 && c < 36 && (Math.abs(c - act.b) > 1 || Math.floor(c / WIDE) === Math.floor(act.b / WIDE)));
      cells[act.b] = made || cells[act.a];
      cells[act.a] = knife ? made : 0;
      day = { ...day, cells, boxes: made && !knife ? day.boxes.filter(c => !near.includes(c)) : day.boxes };
      from = {};
      sound(made ? "merge" : "move", made ? tierOf(made) : 1);
    } else if (act.kind === TAP) {
      const at = day.cells.indexOf(CRATE + act.a), empty = day.cells.map((k, c) => k || day.boxes.includes(c) ? -1 : c).filter(c => c >= 0).sort((a, b) => Math.abs(a % WIDE - at % WIDE) + Math.abs(Math.floor(a / WIDE) - Math.floor(at / WIDE)) - Math.abs(b % WIDE - at % WIDE) - Math.abs(Math.floor(b / WIDE) - Math.floor(at / WIDE)) || a - b)[0];
      const cells = day.cells.slice();
      cells[empty] = day.crates[act.a].first;
      day = { ...day, cells };
      from = { crate: at };
      sound("tap");
    } else if (act.kind === SERVE) {
      const cells = day.cells.slice();
      for (const k of orders[act.a].need) cells[cells.findIndex((x, c) => x === k && !day.boxes.includes(c))] = 0;
      day = { ...day, cells };
      orders.splice(act.a, 1);
      sound("serve");
    } else { const cells = day.cells.slice(); cells[act.a] = 0; day = { ...day, cells }; sound("serve"); }
    answered = true;
    picked = -1;
    message = tr(t.reply);
    draw(from);
    panel(" good");
    controls(true);
    speak(message);
  }
  view.onclick = async e => {
    const go = e.target.closest("[data-go]"), order = e.target.closest("[data-order]");
    if (e.target.closest("[data-sell]")) { attempt({ kind: SELL, a: picked, b: 0 }); return; }
    if (order && !answered) { attempt({ kind: SERVE, a: Number(order.dataset.order), b: 0 }); return; }
    if (!go) return;
    if (go.dataset.go === "1" && last()) { await api("lesson_done", { level }); location.hash = info.solved >= s.need ? `#street/${level}` : `#puzzles/${level}`; return; }
    i += Number(go.dataset.go);
    table.pick(-1);
    show();
  };
  show();
}

async function puzzles(v, level) {
  const [list, s] = await Promise.all([api("puzzles", { level }), api("state")]);
  if (!alive(v)) return;
  const l = s.levels[level - 1], next = list.find(p => !p.done) || list[0];
  view.innerHTML = `<div class="stack"><section class="intro"><h2>${T`Level ${level} puzzles`}</h2>
    <p class="measure">${join(T`In a puzzle there are no crates, and things only move when they merge. Every puzzle has been solved by the solver.`, l.solved < s.need ? T`Solve ${s.need - l.solved} to face ${tr(l.name)}.` : T`You can face ${tr(l.name)} now, or keep solving.`)}</p>
    <div class="row"><a class="button main" href="#puzzle/${next.id}">${l.solved ? T`Next puzzle` : T`First puzzle`}</a>${l.solved >= s.need && l.lesson ? `<a class="button" href="#open/${level}">${T`Open next to ${tr(l.name)}`}</a>` : ""}<a class="button" href="#street/${level}">${T`Back to the street`}</a></div></section>
    <div class="tiles">${list.map((p, i) => `<button class="${p.done ? "done" : ""}" data-id="${p.id}"><span class="picture" data-phrase="${wordOf(p.goal)}">${Art.item(p.goal, nameOf(p.goal))}</span><span>${i + 1}</span><small>${p.done ? T`Solved` : plural(p.length, "merge")}</small></button>`).join("")}</div></div>`;
  $(".tiles").addEventListener("click", e => { const b = e.target.closest("[data-id]"); if (b) location.hash = `#puzzle/${b.dataset.id}`; });
}

async function puzzle(v, id) {
  const p = await api("puzzle", { id });
  const list = await api("puzzles", { level: p.level });
  if (!alive(v)) return;
  const number = list.findIndex(x => x.id === p.id), later = list.slice(number + 1).concat(list.slice(0, number)).find(x => !x.done) || list[(number + 1) % list.length];
  let line = [], trail = [p], over = false, marks = [];
  const table = new Table({ onAct: attempt, moves: false });
  const q = stage("puzzle", `<div class="flow"><p class="soft">${T`Level ${p.level}, puzzle ${number + 1} of ${list.length}`}</p><div class="target"><span class="picture" data-phrase="${wordOf(p.goal)}">${Art.item(p.goal)}</span><h2>${T`Make: ${named(p.goal)}`}</h2></div></div><div class="place"></div><div class="slot"><div class="say"></div></div><div class="row nav"></div>`, table);
  const say = (text, kind = "") => { q(".say").className = "say" + kind; q(".say").innerHTML = `<span class="grow">${text}</span>`; speak(q(".say").textContent); };
  const draw = from => { const now = trail[trail.length - 1]; table.set({ cells: now.cells, boxes: now.boxes, crates: [] }, { live: !over, from, marks }); };
  const buttons = won => { q(".nav").innerHTML = won ? `${won >= 3 ? `<a class="button" href="#open/${p.level}">${T`Open the stall`}</a>` : ""}<a class="button main" href="#puzzle/${later.id}">${T`Next puzzle`}</a><a class="button" href="#puzzles/${p.level}">${T`All puzzles`}</a>` : `<button data-do="hint">${T`Hint`}</button><button data-do="back" ${line.length ? "" : "disabled"}>${T`Take back`}</button><button data-do="again" ${line.length ? "" : "disabled"}>${T`Start over`}</button>`; };
  const open = () => { over = false; marks = []; say(T`${plural(p.length, "merge")} are enough. The boxes next to a merge open.`); draw(); buttons(0); };
  async function attempt(act) {
    marks = [];
    const next = [...line, `${act.a}.${act.b}`];
    let r;
    try { r = await api("puzzle_move", { id: p.id, line: next.join(",") }); } catch (e) { sound("no"); toast(e.message); return; }
    if (!alive(v)) return;
    line = next;
    trail.push(r);
    sound("merge", tierOf(r.cells[act.b]) || 1);
    over = !!r.done;
    draw({});
    if (r.done) { list[number].done = 1; sound("end"); say(r.solved === 3 ? T`Solved. That is three, so you can open the stall.` : T`Solved.`, " good"); buttons(r.solved); }
    else { say(r.good ? T`Good. Keep going.` : T`There is no way from here. Take back a step.`, r.good ? " good" : " bad"); buttons(0); }
  }
  view.onclick = async e => {
    const b = e.target.closest("[data-do]");
    if (!b || b.disabled) return;
    if (b.dataset.do === "back") { line.pop(); trail.pop(); marks = []; draw(); say(T`One step back.`); buttons(0); }
    if (b.dataset.do === "again") { line = []; trail = [p]; open(); }
    if (b.dataset.do === "hint") {
      try { const h = await api("puzzle_hint", { id: p.id, line: line.join(",") }); if (!alive(v)) return; marks = [h.from, h.to]; draw(); say(T`Drag the marked item to the place under the arrow.`); table.spots.forEach((x, i) => x.classList.toggle("landing", i === h.to)); }
      catch (err) { toast(err.message); }
    }
  };
  open();
}

async function pick(v) {
  const s = await api("state");
  if (!alive(v)) return;
  view.innerHTML = `<div class="weave" aria-hidden="true"></div><div class="stack"><section class="intro"><h1>${T`Pick a neighbor`}</h1><p class="measure">${T`No lessons and no puzzles. These days do not change your level.`}</p><div class="row"><a class="button" href="#street">${T`Back to the street`}</a></div></section>
    <section class="sheet"><ul class="steps">${s.levels.map(l => `<li class="step"><div><h3>${l.id}. ${tr(l.name)}</h3><p>${T`Usually earns about ${number(l.takings)} coins`}</p></div><button class="${l.id === s.next ? "main" : ""}" data-now="${l.id}">${T`Open`}</button></li>`).join("")}</ul></section></div>`;
}

async function openStall(v, level) {
  const s = await api("state");
  if (!alive(v)) return;
  const l = Number(level) === APPRENTICE ? { name: "Apprentice", stock: 30, about: s.apprentice.generation ? T`Has studied your days ${plural(s.apprentice.generation, "time")}.` : T`A beginner for now. It studies every day you spend next to it.` } : s.levels[level - 1];
  view.innerHTML = `<div class="weave" aria-hidden="true"></div><div class="intro"><h1>${tr(l.name)}</h1><p class="measure">${tr(l.about)}</p>
    <p class="measure soft">${join(T`Both stalls get the same crates and the same customers. You have ${plural(l.stock, "tap")} in stock. The stall with more coins at the end of the day wins.`, Number(level) !== APPRENTICE && T`A win counts if you play it without hints or take-backs.`)}</p>
    <div class="row"><button class="main" data-open>${T`Open the stall`}</button><a class="button" href="#street/${Math.min(level, 10)}">${T`Back to the street`}</a></div></div>`;
  $("[data-open]").addEventListener("click", async e => {
    e.target.disabled = true;
    try { const d = await api("new_day", { level }); location.hash = `#day/${d.id}`; } catch (err) { toast(err.message); e.target.disabled = false; }
  });
}

const scores = (d, foe) => `<div class="score you"><small>${T`You`}</small><b>${COIN}${number(d.coins)}</b></div><div class="score stock${d.stock <= 3 ? " low" : ""}"><small>${T`Taps left`}</small><b>${d.stock}</b></div><div class="score foe"><small>${foe}</small><b>${COIN}${number(d.neighbor.coins)}</b></div>`;

async function dayPage(v, id) {
  const [first, s] = await Promise.all([api("day", { id }), api("state")]);
  if (!alive(v)) return;
  let d = first, picked = -1, message = "", tone = "", marks = [], closing = false, chasing = false, marked = -1;
  const foe = tr(d.level === APPRENTICE ? "Apprentice" : s.levels[d.level - 1].name);
  const table = new Table({ onAct: attempt, onPick: c => { picked = c; panel(); } });
  const q = stage("day", '<div class="scores"></div><div class="orders"></div><div class="place"></div><div class="slot"><div class="say"></div></div><div class="row nav"></div>', table);
  const start = () => { message = d.plies ? T`Merge, tap a crate, or serve a customer.` : T`Look at the orders first. Then tap a crate, or merge what you have.`; tone = ""; };
  function draw(from) {
    checkReady(d.orders, d);
    q(".scores").innerHTML = scores(d, foe);
    q(".orders").innerHTML = orderCards(d.orders, !d.over);
    if (marked >= 0) q(`[data-order="${marked}"]`)?.classList.add("marked");
    table.set(d, { live: !d.over, from, marks });
    panel();
    buttons();
  }
  function panel() {
    const k = picked >= 0 ? d.cells[picked] : 0, say = q(".say");
    say.className = "say" + (k ? "" : tone);
    const next = isItem(k) && tierOf(k) < 7 ? T`Two make: ${named(k + 1)}` : k === SPICE ? T`Turns any item into the next one` : k === KNIFE ? T`Cuts an item into two smaller ones` : T`Nothing comes after this`;
    say.innerHTML = k ? `<span class="icon">${Art.item(k)}</span><span class="grow"><b>${named(k)}</b><small>${next}</small></span><button data-do="sell">${T`Sell for ${goods[k].sale}`}</button>` : `<span class="grow">${message}</span>`;
  }
  function buttons() {
    q(".nav").innerHTML = d.ended && d.free ? `${d.won === 1 && d.level < 10 ? `<button class="main" data-now="${d.level + 1}">${T`Next: ${tr(s.levels[d.level].name)}`}</button>` : ""}<button class="${d.won === 1 && d.level < 10 ? "" : "main"}" data-now="${d.level}">${T`Play again`}</button><a class="button" href="#review/${d.id}">${T`Review the day`}</a>`
      : d.ended ? `${d.won === 1 && !d.hints && !d.undos && d.level < 10 ? `<a class="button main" href="#street/${d.level + 1}">${T`Go to level ${d.level + 1}`}</a>` : d.level === APPRENTICE ? `<a class="button main" href="#study">${T`Let it study`}</a>` : ""}<a class="button" href="#open/${d.level}">${T`Another day`}</a><a class="button" href="#review/${d.id}">${T`Review the day`}</a>`
      : d.over ? `<button disabled>${T`${foe} is still open`}</button>`
      : closing ? `<button class="main" data-do="finish">${T`Close the stall`}</button><button data-do="stay">${T`Stay open`}</button>`
      : d.stuck ? `<button class="main" data-do="finish">${T`Close the stall`}</button><button data-do="undo">${T`Take back`}</button>`
      : `<button data-do="hint">${T`Hint`}</button><button data-do="undo" ${d.plies ? "" : "disabled"}>${T`Take back`}</button><button data-do="close">${T`Close`}</button>`;
  }
  function result() {
    const helped = d.hints || d.undos, gap = Math.abs(d.coins - d.neighbor.coins);
    message = d.won === 2 ? T`Both stalls earned the same.` : d.won === 0 ? T`${foe} earned ${plural(gap, "more coin")} than you.` : d.level === APPRENTICE ? T`You earned ${plural(gap, "more coin")}. The apprentice can study this day now.` : d.free && d.level < 10 ? T`You earned ${plural(gap, "more coin")}.` : helped && !d.free ? T`You earned more, with help. Win once without hints or take-backs to move up.` : d.level === 10 ? T`You earned more than Legend. There is nobody above you here.` : T`You earned ${plural(gap, "more coin")}. Level ${d.level + 1} is open.`;
    tone = d.won === 1 ? " good" : d.won === 0 ? " bad" : "";
  }
  async function chase() {
    if (chasing) return;
    chasing = true;
    try {
      while (alive(v) && !d.ended && (d.over ? !d.neighbor.over : d.neighbor.taps < d.taps && !d.neighbor.over)) {
        const r = await api("neighbor", { id });
        if (!alive(v)) return;
        const was = d.ended;
        d = { ...d, neighbor: r.neighbor, ended: r.ended, won: r.won };
        q(".scores").innerHTML = scores(d, foe);
        if (d.ended && !was) { result(); sound("end"); draw(); speak(message); }
      }
    } finally { chasing = false; }
  }
  async function attempt(act, crate) {
    let r;
    try { r = await api("act", { id, ...act }); } catch (e) { sound("no"); toast(e.message); return; }
    if (!alive(v)) return;
    const was = d, k = was.cells[act.a], made = act.kind === DRAG && was.cells[act.b] ? r.cells[act.b] : 0;
    d = r;
    marks = [];
    marked = -1;
    closing = false;
    sound(act.kind === TAP ? "tap" : act.kind === DRAG ? made ? "merge" : "move" : "serve", made ? tierOf(made) : 1);
    tone = "";
    if (act.kind === SERVE) message = T`Thank you! ${number(d.coins - was.coins)} coins.`;
    else if (act.kind === SELL) message = T`Sold for ${number(d.coins - was.coins)}.`;
    else if (act.kind === TAP) { const c = d.cells.findIndex((x, i) => x && !was.cells[i]); message = d.left > was.left ? T`A customer walked away. You got: ${named(d.cells[c])}` : T`You got: ${named(d.cells[c])}`; }
    else if (made) message = d.stock > was.stock ? T`You made: ${named(made)}. Two taps came back.` : k === KNIFE ? T`Now you have two: ${named(made)}` : T`You made: ${named(made)}`;
    else message = T`Moved.`;
    if (d.stuck && !d.over) { message = T`Nothing is left to do. Close the stall to finish the day.`; }
    if (act.kind === FINISH) message = d.neighbor.over ? "" : T`Your day is over with ${plural(d.coins, "coin")}. ${foe} is still open.`;
    if (d.ended) { result(); sound("end"); }
    draw(act.kind === TAP ? { crate } : {});
    chase();
  }
  view.onclick = async e => {
    const b = e.target.closest("[data-do]"), order = e.target.closest("[data-order]");
    if (order && !d.over && !table.busy) {
      const i = Number(order.dataset.order);
      if (d.orders[i].ready) { table.send({ kind: SERVE, a: i, b: 0 }, -1); return; }
      table.pick(-1);
      const lack = d.orders[i].need.filter((k, j) => !d.orders[i].have[j]);
      message = T`Still missing: ${lack.map(named).join(", ")}`;
      tone = "";
      panel();
      return;
    }
    if (!b || b.disabled) return;
    const what = b.dataset.do;
    if (what === "sell") table.send({ kind: SELL, a: picked, b: 0 }, -1);
    if (what === "close") { closing = true; message = T`Close now? You still have ${plural(d.stock, "tap")}. Everything on the table is sold for a third of its price.`; tone = ""; table.pick(-1); draw(); }
    if (what === "stay") { closing = false; start(); draw(); }
    if (what === "finish") table.send({ kind: FINISH, a: 0, b: 0 }, -1);
    try {
      if (what === "undo") { d = await api("undo", { id }); if (!alive(v)) return; marks = []; marked = -1; closing = false; message = T`Taken back.`; tone = ""; draw(); }
      if (what === "hint") {
        b.disabled = true;
        message = T`Thinking it over.`;
        tone = "";
        table.pick(-1);
        panel();
        const h = await api("hint", { id });
        if (!alive(v)) return;
        d.hints = h.hints;
        const [one, two] = h.acts, act = two || one, day = two ? { ...d, cells: d.cells.map((k, c) => c === one.b ? d.cells[one.a] : k) } : d;
        marks = act.kind === TAP ? [d.cells.indexOf(CRATE + act.a)] : act.kind === SERVE || act.kind === FINISH ? [] : act.kind === SELL ? [act.a] : two ? [one.a, two.a, two.b] : [act.a, act.b];
        marked = act.kind === SERVE ? act.a : -1;
        message = two ? T`Try this: ${describe(act, day)}, at the marked empty place.` : T`Try this: ${describe(act, day)}.`;
        draw();
      }
    } catch (err) { toast(err.message); draw(); }
  };
  if (d.ended) result(); else start();
  draw();
  chase();
}
function lineChart(points, { height = 220, min, max, ticks, label, second, names, onPick, tickText = t => t, xText = i => i }) {
  const W = Math.round(Math.min(640, Math.max(300, view.clientWidth - 40))), L = 46, R = 14, TOP = 14, B = 28;
  const x = i => L + (points.length < 2 ? 0 : i * (W - L - R) / (points.length - 1)), y = p => TOP + (max - p) * (height - TOP - B) / (max - min);
  const el = document.createElementNS("http://www.w3.org/2000/svg", "svg");
  el.setAttribute("viewBox", `0 0 ${W} ${height}`);
  el.setAttribute("class", "chart");
  el.setAttribute("role", "img");
  el.setAttribute("aria-label", label);
  const every = Math.max(1, Math.ceil(points.length / (W < 480 ? 6 : 10)));
  el.innerHTML = ticks.map(t => `<path class="axis" d="M${L} ${y(t)}H${W - R}"/><text x="${L - 8}" y="${y(t) + 4}" text-anchor="end">${tickText(t)}</text>`).join("")
    + points.map((p, i) => i % every ? "" : `<text x="${x(i)}" y="${height - 6}" text-anchor="middle">${xText(i)}</text>`).join("")
    + `<path class="line" d="${points.map((p, i) => `${i ? "L" : "M"}${x(i).toFixed(1)} ${y(p).toFixed(1)}`).join("")}"/>`
    + (second ? `<path class="line other" d="${second.map((p, i) => `${i ? "L" : "M"}${x(i).toFixed(1)} ${y(p).toFixed(1)}`).join("")}"/>` : "")
    + (names ? names.map((n, i) => `<path class="line${i ? " other" : ""}" d="M${L + 8} ${TOP + 8 + i * 18}h18"/><text x="${L + 32}" y="${TOP + 12 + i * 18}">${n}</text>`).join("") : "") + '<g class="cursor"></g>';
  const cursor = $(".cursor", el);
  const point = i => { cursor.innerHTML = `<path class="hair" d="M${x(i)} ${TOP}V${height - B}"/><circle class="spot" cx="${x(i)}" cy="${y(points[i])}" r="6"/>`; };
  const pick = e => {
    const r = el.getBoundingClientRect(), px = (e.clientX - r.left) * W / r.width;
    const i = Math.max(0, Math.min(points.length - 1, Math.round((px - L) / ((W - L - R) / Math.max(1, points.length - 1)))));
    onPick(i);
  };
  el.addEventListener("pointermove", pick);
  el.addEventListener("pointerdown", pick);
  return { el, point };
}

async function review(v, id) {
  let r = await api("replay", { id });
  const s = await api("state");
  if (!alive(v)) return;
  const foe = tr(r.shift.level === APPRENTICE ? "Apprentice" : s.levels[r.shift.level - 1].name);
  const table = new Table({ onAct: () => {} });
  const outcome = r.shift.won === 1 ? T`You earned ${number(r.shift.coins)}, ${foe} earned ${number(r.shift.neighbor.coins)}` : T`${foe} earned ${number(r.shift.neighbor.coins)}, you earned ${number(r.shift.coins)}`;
  const q = stage("review", `<div class="flow"><h2>${T`Your day next to ${foe}`}</h2><p class="soft">${outcome}</p><div class="work"></div></div><div class="place"></div><div class="slot"><div class="say"></div></div><div class="row nav"></div>`, table);
  const say = text => { q(".say").innerHTML = `<span class="grow">${text}</span>`; };
  function lines() {
    const n = Math.max(r.mine.length, r.theirs.length), top = Math.max(50, ...r.mine, ...r.theirs), step = top > 400 ? 200 : top > 150 ? 100 : 50, max = Math.ceil(top / step) * step, ticks = [];
    for (let t = 0; t <= max; t += step) ticks.push(t);
    const fit = a => Array.from({ length: n }, (_, i) => a[Math.min(i, a.length - 1)]);
    const chart = lineChart(fit(r.mine), { second: fit(r.theirs), names: [T`You`, foe], height: innerWidth < 900 ? 150 : 220, min: 0, max, ticks, tickText: number, label: T`Coins after each tap, you and ${foe}`, onPick: i => { chart.point(i); say(T`After ${plural(i, "tap")}: you ${number(fit(r.mine)[i])}, ${foe} ${number(fit(r.theirs)[i])}`); } });
    return chart.el;
  }
  table.set(r.day, {});
  q(".nav").innerHTML = `<a class="button" href="#days">${T`All days`}</a>`;
  q(".work").replaceChildren(lines());
  if (!r.reviewed) {
    say(T`Checking every step.`);
    let ply = 0, of = 1;
    while (ply < of) {
      const p = await api("review", { id, ply });
      if (!alive(v)) return;
      ply = p.ply;
      of = p.of;
      q(".say").innerHTML = `<span class="grow">${T`Checking every step.`}<span class="bar"><i style="width:${ply * 100 / of}%"></i></span></span>`;
      if (!of) break;
    }
    r = await api("replay", { id });
    if (!alive(v)) return;
  }
  const moments = r.moments;
  let at = -1;
  async function go(i) {
    at = i;
    q(".nav").innerHTML = `${moments.map((m, j) => `<button data-moment="${j}" class="${j === i ? "main" : ""}" aria-label="${T`Moment ${j + 1}`}">−${m.lost}</button>`).join("")}<a class="button" href="#days">${T`All days`}</a>`;
    if (i < 0) { say(moments.length ? T`These moments cost you the most coins. Tap one to see it.` : T`No serious mistakes. That was a strong day.`); return; }
    const m = moments[i], x = await api("replay", { id, ply: m.ply });
    if (!alive(v) || at !== i) return;
    const better = m.better.split(",").map(a => { const [kind, a1, b1] = a.split(".").map(Number); return { kind, a: a1, b: b1 }; }), act = better[better.length - 1];
    const day = better.length > 1 ? { ...x.day, cells: x.day.cells.map((k, c) => c === better[0].b ? x.day.cells[better[0].a] : k) } : x.day;
    const marks = act.kind === TAP ? [x.day.cells.indexOf(CRATE + act.a)] : act.kind === SERVE || act.kind === FINISH ? [] : act.kind === SELL ? [act.a] : [...better.map(b => b.a), act.b];
    table.set(x.day, { marks });
    say(T`You chose to ${describe(m, x.day)}. It was better to ${describe(act, day)}, by about ${plural(m.lost, "coin")}.`);
  }
  view.onclick = e => { const b = e.target.closest("[data-moment]"); if (b) go(Number(b.dataset.moment)); };
  go(-1);
}

async function days(v) {
  const [list, s] = await Promise.all([api("days"), api("state")]);
  if (!alive(v)) return;
  const name = l => tr(l === APPRENTICE ? "Apprentice" : s.levels[l - 1].name);
  view.innerHTML = `<div class="stack"><section class="intro"><h2>${T`Your days`}</h2><p class="measure">${list.length ? T`Every day is saved with all its steps. Open one to see what it cost you and why.` : T`Days you finish are saved here, ready to review.`}</p>${list.length ? "" : `<a class="button main" href="#street">${T`Go to the street`}</a>`}</section>
    ${list.length ? `<div class="sheet"><table><thead><tr><th>${T`Next to`}</th><th>${T`Result`}</th><th class="right">${T`You`}</th><th class="right">${T`Neighbor`}</th></tr></thead><tbody>${list.map(d => `<tr><td><a class="link" href="#review/${d.id}">${name(d.level)}</a><br><span class="soft">${localDay(d.at)}</span></td><td>${d.won === 1 ? T`Won` : d.won === 2 ? T`Even` : T`Lost`}${d.help ? `<br><span class="soft">${T`with help`}</span>` : ""}</td><td class="right">${number(d.coins)}</td><td class="right">${number(d.neighbor)}</td></tr>`).join("")}</tbody></table></div>` : ""}</div>`;
}

async function album(v) {
  const list = await api("items");
  if (!alive(v)) return;
  const have = list.filter(g => g.made || g.seen).length, chains = [T`Tea`, T`Fruit`, T`Rice`, T`Seafood`, T`Noodles`, T`Tools`];
  view.innerHTML = `<div class="stack"><section class="intro"><h2>${T`Album`}</h2><p class="measure">${T`You have found ${have} of ${list.length} things. Merge to fill the empty places.`}</p></section>
    ${chains.map((title, i) => `<section class="sheet"><h3>${title}</h3><div class="shelf">${list.filter(g => Math.floor((g.id - 1) / 7) === i).map(g => `<div class="thing${g.seen ? "" : " unknown"}"><span class="picture" ${g.seen ? `data-phrase="${g.name}"` : ""}>${Art.item(g.id)}</span>${g.seen ? `<b data-phrase="${g.name}">${tr(g.name)}</b><small>${g.made ? T`made ${plural(g.made, "time")}` : T`found`}</small>` : `<b>?</b><small></small>`}</div>`).join("")}</div></section>`).join("")}</div>`;
}

async function engine(v) {
  const [d, s] = await Promise.all([api("engine"), api("state")]);
  if (!alive(v)) return;
  const list = d.generations, end = list[list.length - 1], top = Math.ceil(Math.max(...list.map(g => g.rating)) / 200) * 200, ticks = [];
  view.innerHTML = `<div class="stack"><section class="intro"><h2>${T`How the neighbors learned`}</h2><p class="measure">${T`Nobody showed them how to run a stall. They began with the rules and random numbers, then worked ${number(end.days)} practice days. After each round they adjusted themselves to earn more. Each round is one generation.`}</p></section>
    <section class="sheet"><h3>${T`Coins in one day by generation`}</h3><div class="plot"></div><p class="reading"></p><div class="row"><button class="main" data-watch>${T`Watch this generation work`}</button></div></section>
    <section class="sheet"><h3>${T`Who you meet on the street`}</h3><table><thead><tr><th>${T`Level`}</th><th>${T`Neighbor`}</th><th class="right">${T`Generation`}</th><th class="right">${T`Coins a day`}</th></tr></thead><tbody>${s.levels.map(l => `<tr><td>${l.id}</td><td>${tr(l.name)}</td><td class="right">${l.generation}</td><td class="right">${number(l.takings)}</td></tr>`).join("")}</tbody></table><p class="soft measure">${T`Each level has its own crates and customers, so the coins of two levels cannot be compared.`}</p></section>
    <section class="sheet"><h3>${T`The apprentice's notebook`}</h3>${d.apprentice.length ? `<table><thead><tr><th>${T`Study`}</th><th class="right">${T`Your days`}</th><th class="right">${T`Coins a day`}</th></tr></thead><tbody>${d.apprentice.map(r => `<tr><td>${r.id}</td><td class="right">${r.days}</td><td class="right">${r.score}</td></tr>`).join("")}</tbody></table>` : `<p>${T`The apprentice has not studied yet. Spend a day next to it, then let it study.`}</p>`}</section></div>`;
  for (let t = 0; t <= top; t += 200) ticks.push(t);
  let at = list.length - 1;
  const chart = lineChart(list.map(g => g.rating), { height: 240, min: 0, max: top, ticks, tickText: number, xText: i => list[i].id, label: T`Coins in one day for each generation`, onPick: go });
  $(".plot").replaceChildren(chart.el);
  function go(i) {
    at = i;
    chart.point(i);
    const g = list[i];
    $(".reading").textContent = g.id ? T`Generation ${g.id}: ${number(g.rating)} coins a day after ${number(g.days)} practice days` : T`Generation 0: random numbers, ${number(g.rating)} coins a day`;
    $("[data-watch]").disabled = !g.kept;
  }
  go(at);
  $("[data-watch]").addEventListener("click", () => { location.hash = `#watch/${list[at].id}`; });
}

async function watch(v, generation) {
  let d = await api("watch", { generation }), playing = true;
  if (!alive(v)) return;
  const table = new Table({ onAct: () => {} });
  const q = stage("watch", `<div class="flow"><h2>${T`Generation ${generation} at work`}</h2><p class="soft reading"></p></div><div class="orders"></div><div class="place"></div><div class="slot"><div class="say"></div></div><div class="row nav"><button data-do="pause">${T`Pause`}</button><button data-do="next" class="main">${T`Another day`}</button><a class="button" href="#engine">${T`Back to the chart`}</a></div>`, table);
  const show = (from, text) => {
    checkReady(d.orders, d);
    q(".orders").innerHTML = orderCards(d.orders, false);
    q(".reading").textContent = T`${plural(d.coins, "coin")}, ${plural(d.stock, "tap")} left`;
    table.set(d, { from });
    q(".say").innerHTML = `<span class="grow">${text}</span>`;
  };
  view.onclick = e => { const b = e.target.closest("[data-do]"); if (!b) return; if (b.dataset.do === "next") route(); else { playing = !playing; b.textContent = playing ? T`Pause` : T`Play`; } };
  show(null, T`The day begins.`);
  while (alive(v) && !d.over) {
    await sleep(850);
    if (!alive(v)) return;
    if (!playing) continue;
    const was = d, r = await api("watch_step");
    if (!alive(v)) return;
    const act = r.acts[r.acts.length - 1];
    if (!act) break;
    const day = r.acts.length > 1 ? { ...was, cells: was.cells.map((k, c) => c === r.acts[0].b ? was.cells[r.acts[0].a] : k) } : was;
    d = r;
    sound(act.kind === TAP ? "tap" : act.kind === DRAG ? "merge" : "serve", 2);
    show(act.kind === TAP ? { crate: was.cells.indexOf(CRATE + act.a) } : {}, upper(describe(act, day)) + (lang === "zh" ? "。" : "."));
  }
  if (alive(v)) q(".say").innerHTML = `<span class="grow">${T`The day is over with ${plural(d.coins, "coin")}.`}</span>`;
}

async function study(v) {
  view.innerHTML = `<div class="intro"><h1>${T`The apprentice is studying`}</h1><p class="measure">${T`It goes through your days, works practice days of its own, and adjusts. This takes a few seconds.`}</p><div class="bar wide"><i style="width:0"></i></div></div>`;
  let r = { step: 0 };
  do {
    r = await api("study", { step: r.step });
    if (!alive(v)) return;
    $(".bar i").style.width = `${r.step * 100 / r.of}%`;
  } while (!r.done);
  view.innerHTML = `<div class="intro"><h1>${T`The apprentice is ready`}</h1><p class="measure">${join(T`Study ${r.generation} is finished.`, r.now > r.then ? T`It now earns about ${number(r.now)} coins a day, up from ${number(r.then)}.` : T`It found nothing better this time and stays at about ${number(r.now)} coins a day.`)}</p><div class="row"><a class="button main" href="#open/11">${T`Open next to the apprentice`}</a><a class="button" href="#street">${T`Back to the street`}</a></div></div>`;
}

async function data(v) {
  const list = await api("data");
  if (!alive(v)) return;
  const part = (title, text, yours) => `<section class="sheet"><h3>${title}</h3><p class="soft">${text}</p><table><tbody>${list.map((t, i) => t.yours === yours ? `<tr><td><button class="link" data-table="${i}">${tr(t.name)}</button></td><td class="right">${plural(t.rows, "row")}</td></tr>` : "").join("")}</tbody></table></section>`;
  view.innerHTML = `<div class="stack"><section class="intro"><h2>${T`The database`}</h2><p class="measure">${T`Everything in this game lives in SQLite. Open a table to see what is stored.`}</p></section>
    <section class="sheet"><h3>${T`How the neighbors learned`}</h3><p class="measure">${T`See how the other stalls taught themselves, one generation at a time.`}</p><div class="row"><a class="button main" href="#engine">${T`Open`}</a></div></section>
    <div class="stack two">${part(T`Yours`, native ? T`Saved in market.db, next to the game.` : T`Saved on this device only.`, 1)}${part(T`The game's`, T`Levels, lessons, puzzles, items, trained weights and the dictionary.`, 0)}</div>
    <section class="sheet"><h3>${T`Settings`}</h3><div class="row"><button data-set="sound"></button></div><div class="row">${native ? "" : `<button data-do="download">${T`Download my database`}</button>`}<button data-do="reset">${T`Erase my progress`}</button></div></section></div>`;
  const label = () => {
    $('[data-set="sound"]').textContent = settings.get("sound", "on") === "on" ? T`Sound is on` : T`Sound is off`;
  };
  label();
  view.onclick = async e => {
    const b = e.target.closest("button");
    if (!b || !alive(v)) return;
    if (b.dataset.table) location.hash = `#table/${b.dataset.table}/0`;
    if (b.dataset.set) { settings.set(b.dataset.set, settings.get(b.dataset.set, "on") === "on" ? "off" : "on"); label(); }
    if (b.dataset.do === "download") {
      const file = await post({ kind: "export" }), a = document.createElement("a");
      a.href = URL.createObjectURL(new Blob([file], { type: "application/vnd.sqlite3" }));
      a.download = "market.sqlite";
      a.click();
    }
    if (b.dataset.do === "reset") {
      if (b.dataset.sure) { await api("reset"); toast(T`Your progress was erased.`); location.hash = "#street"; }
      else { b.dataset.sure = 1; b.textContent = T`Tap again to erase everything`; }
    }
  };
}

async function table(v, index, from) {
  const [d, list] = await Promise.all([api("rows", { table: index, from }), api("data")]);
  if (!alive(v)) return;
  const t = list[index], start = Number(from);
  view.innerHTML = `<div class="stack"><section class="intro"><h2>${tr(t.name)}</h2><p>${t.rows ? T`Rows ${start + 1} to ${start + d.rows.length} of ${number(t.rows)}` : T`This table is empty. It fills up as you play.`}</p></section>
    ${d.rows.length ? `<div class="sheet"><div class="scroll" tabindex="0"><table><thead><tr>${d.columns.map(c => `<th>${tr(c)}</th>`).join("")}</tr></thead><tbody>${d.rows.map(r => `<tr>${r.map(c => `<td>${c === null ? "" : esc(tr(c))}</td>`).join("")}</tr>`).join("")}</tbody></table></div></div>` : ""}
    <div class="row">${start ? `<a class="button" href="#table/${index}/${Math.max(0, start - 25)}">${T`Earlier rows`}</a>` : ""}${start + d.rows.length < t.rows ? `<a class="button" href="#table/${index}/${start + 25}">${T`More rows`}</a>` : ""}<a class="button" href="#data">${T`All tables`}</a></div></div>`;
}

async function words(v) {
  const list = await api("vocabulary");
  if (!alive(v)) return;
  view.innerHTML = `<div class="stack"><section class="intro"><h2>Your words</h2><p class="measure">${list.length ? "Every word you look up is saved here. Tap one to read it again." : "Words you look up are saved here. Press and hold any word to begin."}</p></section>
    ${list.length ? `<div class="sheet"><table><tbody>${list.map(w => { const e = Lookup.find(w.word); return e ? `<tr><td><button class="link" data-word="${w.word}">${e.word}</button></td><td lang="zh-Hant">${e.meaning}</td><td class="right">${plural(w.times, "time")}</td></tr>` : ""; }).join("")}</tbody></table></div>` : ""}</div>`;
  view.onclick = e => { const b = e.target.closest("[data-word]"); if (b) Lookup.open(b.dataset.word, b.getBoundingClientRect()); };
}

function drawNav() {
  const items = [["street", T`Street`], ["days", T`Days`], ["album", T`Album`], ...(lang === "en" ? [["words", "Words"]] : []), ["data", T`Data`]];
  const nav = $("#nav");
  nav.style.setProperty("--tabs", items.length);
  nav.setAttribute("aria-label", T`Main`);
  nav.innerHTML = items.map(([to, text]) => `<a href="#${to}">${text}</a>`).join("");
}
async function useLanguage(to) {
  lang = to;
  settings.set("lang", to);
  document.documentElement.lang = to === "zh" ? "zh-Hant" : "en";
  document.title = T`Merge Market`;
  drawNav();
  await Lookup.use(to === "en");
  await route();
}

const pages = { street, pick, lesson, puzzles, puzzle, open: openStall, day: dayPage, review, days, album, engine, watch, study, data, table, words };
const tabs = { days: "days", review: "days", album: "album", engine: "data", watch: "data", data: "data", table: "data", words: "words" };

async function route() {
  const [page, ...rest] = (location.hash.slice(1) || "street").split("/");
  const v = ++visit;
  Lookup.close();
  view.onclick = null;
  document.querySelectorAll("#nav a").forEach(a => { if (a.hash === "#" + (tabs[page] || "street")) a.setAttribute("aria-current", "page"); else a.removeAttribute("aria-current"); });
  try {
    await (page !== "words" || lang === "en" ? pages[page] || street : street)(v, ...rest);
    if (alive(v)) return;
  } catch (e) {
    if (!alive(v)) return;
    view.innerHTML = `<div class="intro"><h2>${T`That did not work`}</h2><p class="measure">${esc(e.message)}</p><a class="button main" href="#street">${T`Back to the street`}</a></div>`;
  }
}
document.addEventListener("touchmove", e => {
  if (innerWidth >= 900 || !$(".stage") || !e.cancelable) return;
  const area = e.target.closest(".flow, #card");
  if (!area || area.scrollHeight <= area.clientHeight) e.preventDefault();
}, { passive: false });
view.addEventListener("click", async e => {
  const b = e.target.closest("[data-now]");
  if (!b || b.disabled) return;
  b.disabled = true;
  try { const d = await api("new_day", { level: b.dataset.now, free: 1 }); location.hash = `#day/${d.id}`; } catch (err) { toast(err.message); b.disabled = false; }
});
window.addEventListener("hashchange", () => { scrollTo(0, 0); route(); });
$(".loading").textContent = T`Setting up the stall`;
drawNav();
boot().then(async () => { for (const g of await api("items")) goods[g.id] = g; await useLanguage(lang); }).catch(e => { view.innerHTML = `<div class="intro"><h2>${T`The game could not start`}</h2><p class="measure">${esc(tr(e.message))}</p><button onclick="location.reload()">${T`Reload`}</button></div>`; });

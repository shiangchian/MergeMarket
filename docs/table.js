const WIDE = 6, SPICE = 36, KNIFE = 37, CRATE = 40;
const TAP = 0, DRAG = 1, SERVE = 2, SELL = 3, FINISH = 4;
const isItem = k => k >= 1 && k <= 35;
const tierOf = k => (k - 1) % 7 + 1;
const mergesInto = (a, b) => a === KNIFE ? isItem(b) && tierOf(b) > 1 ? b - 1 : 0 : a === SPICE ? isItem(b) && tierOf(b) < 7 ? b + 1 : 0 : isItem(a) && a === b && tierOf(a) < 7 ? a + 1 : 0;

class Table {
  constructor({ onAct, onPick, moves = true }) {
    this.onAct = onAct;
    this.onPick = onPick || (() => {});
    this.moves = moves;
    this.view = { cells: Array(36).fill(0), boxes: [], crates: [] };
    this.picked = -1;
    this.live = false;
    this.busy = false;
    const el = this.el = document.createElement("div");
    el.className = "goods";
    el.setAttribute("role", "grid");
    el.setAttribute("aria-label", T`Your table. Use the arrow keys to look around and Enter to pick up or put down.`);
    el.innerHTML = Array.from({ length: 36 }, (_, i) => `<div class="spot" data-cell="${i}"></div>`).join("") + '<div class="mover"></div>';
    this.spots = [...el.querySelectorAll(".spot")];
    this.mover = $(".mover", el);
    this.focus = 0;
    el.addEventListener("pointerdown", e => this.down(e));
    el.addEventListener("pointermove", e => this.move(e));
    el.addEventListener("pointerup", e => this.up(e));
    el.addEventListener("pointercancel", () => this.drop());
    el.addEventListener("keydown", e => this.key(e));
    addEventListener("lookup", () => this.drop());
  }
  art(k) {
    if (k >= CRATE) { const c = this.view.crates[k - CRATE] || { first: 1 }; return Art.crate(c.first, c.second); }
    return Art.item(k, nameOf(k));
  }
  set(view, { live = false, marks = [], from = null } = {}) {
    const old = this.view, shut = new Set(view.boxes), was = new Set(old.boxes);
    this.view = view;
    this.live = live;
    this.busy = false;
    if (this.picked >= 0 && (!view.cells[this.picked] || view.cells[this.picked] !== old.cells[this.picked])) this.pick(-1);
    this.el.classList.toggle("live", live);
    this.el.tabIndex = live ? 0 : -1;
    const marked = new Set(marks);
    this.spots.forEach((spot, c) => {
      const k = view.cells[c], box = shut.has(c), key = `${k}/${box ? 1 : 0}/${k >= CRATE ? JSON.stringify(view.crates[k - CRATE]) : ""}`;
      spot.classList.toggle("marked", marked.has(c));
      if (spot.dataset.key === key) return;
      const fresh = k && k !== old.cells[c], opened = was.has(c) && !box;
      spot.dataset.key = key;
      spot.classList.toggle("crate", k >= CRATE);
      spot.innerHTML = (k ? `<div class="piece"${k < CRATE ? ` data-phrase="${wordOf(k)}"` : ""}>${this.art(k)}</div>` : "") + (box ? `<div class="lid">${Art.lid()}</div>` : "");
      if (!from || !(fresh || opened)) return;
      const piece = $(".piece", spot);
      if (!piece) return;
      if (from.crate !== undefined) {
        const x = from.crate % WIDE - c % WIDE, y = Math.floor(from.crate / WIDE) - Math.floor(c / WIDE);
        piece.style.setProperty("--x", x * 100 + "%");
        piece.style.setProperty("--y", y * 100 + "%");
        piece.classList.add("fly");
      } else piece.classList.add(opened ? "appear" : "pop");
    });
  }
  pick(c) {
    if (this.picked >= 0) this.spots[this.picked].classList.remove("picked");
    this.picked = c;
    if (c >= 0) this.spots[c].classList.add("picked");
    this.goals(c);
    this.onPick(c);
  }
  goals(c) {
    const k = c >= 0 ? this.view.cells[c] : 0, shut = new Set(this.view.boxes);
    this.spots.forEach((s, i) => s.classList.toggle("goal", c >= 0 && i !== c && !shut.has(i) && !!mergesInto(k, this.view.cells[i])));
  }
  cellAt(e) {
    const r = this.el.getBoundingClientRect(), x = Math.floor((e.clientX - r.left) / r.width * WIDE), y = Math.floor((e.clientY - r.top) / r.height * WIDE);
    return x < 0 || y < 0 || x >= WIDE || y >= WIDE ? -1 : y * WIDE + x;
  }
  free(c) { return c >= 0 && this.view.cells[c] > 0 && this.view.cells[c] < CRATE && !this.view.boxes.includes(c); }
  down(e) {
    if (!this.live || this.busy || !e.isPrimary || e.button) return;
    const c = this.cellAt(e);
    if (c < 0) return;
    this.start = { c, x: e.clientX, y: e.clientY, moved: false };
    this.el.setPointerCapture(e.pointerId);
  }
  move(e) {
    const s = this.start;
    if (!s || !this.free(s.c)) return;
    if (!s.moved && Math.hypot(e.clientX - s.x, e.clientY - s.y) < 7) return;
    if (!s.moved) {
      s.moved = true;
      if (this.picked >= 0 && this.picked !== s.c) this.pick(-1);
      this.goals(s.c);
      this.spots[s.c].classList.add("lifted");
      this.mover.innerHTML = this.art(this.view.cells[s.c]);
      this.mover.classList.add("on");
    }
    const r = this.el.getBoundingClientRect(), size = r.width / WIDE;
    this.mover.style.transform = `translate(${e.clientX - r.left - size / 2}px, ${e.clientY - r.top - size * 0.62}px)`;
    const over = this.cellAt(e);
    if (over !== s.over) { this.spots.forEach((x, i) => x.classList.toggle("over", i === over && i !== s.c)); s.over = over; }
  }
  drop() {
    const s = this.start;
    this.start = null;
    this.mover.classList.remove("on");
    this.spots.forEach(x => x.classList.remove("lifted", "over"));
    this.goals(this.picked);
    return s;
  }
  up(e) {
    const s = this.drop();
    if (!s || !this.live) return;
    const c = this.cellAt(e);
    if (s.moved) { if (c >= 0 && c !== s.c) this.attempt(s.c, c); return; }
    this.choose(s.c);
  }
  choose(c) {
    const k = this.view.cells[c];
    if (k >= CRATE) { this.pick(-1); this.send({ kind: TAP, a: k - CRATE, b: 0 }, c); return; }
    if (this.picked >= 0 && this.picked !== c && !this.view.boxes.includes(c) && (mergesInto(this.view.cells[this.picked], k) || (!k && this.moves))) { const from = this.picked; this.pick(-1); this.attempt(from, c); return; }
    this.pick(this.free(c) && c !== this.picked ? c : -1);
  }
  attempt(a, b) {
    const k = this.view.cells[a], o = this.view.cells[b];
    if (this.view.boxes.includes(b) || (o && !mergesInto(k, o)) || (!o && !this.moves)) return;
    this.pick(-1);
    this.spots[a].classList.add("lifted");
    this.send({ kind: DRAG, a, b }, -1);
    this.spots[a].classList.remove("lifted");
  }
  send(act, crate) {
    this.busy = true;
    Promise.resolve(this.onAct(act, crate)).finally(() => { this.busy = false; });
  }
  key(e) {
    const go = { ArrowLeft: -1, ArrowRight: 1, ArrowUp: -WIDE, ArrowDown: WIDE }[e.key];
    if (!this.live) return;
    if (go) {
      e.preventDefault();
      const next = this.focus + go;
      if (next < 0 || next > 35 || (Math.abs(go) === 1 && Math.floor(next / WIDE) !== Math.floor(this.focus / WIDE))) return;
      this.spots[this.focus].classList.remove("focus");
      this.focus = next;
      this.spots[next].classList.add("focus");
      const k = this.view.cells[next];
      speak(this.view.boxes.includes(next) ? T`A closed box` : !k ? T`Empty` : k >= CRATE ? T`A crate` : nameOf(k));
    } else if ((e.key === "Enter" || e.key === " ") && !this.busy) { e.preventDefault(); this.choose(this.focus); }
  }
}

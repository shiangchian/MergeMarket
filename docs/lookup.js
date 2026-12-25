const Lookup = (() => {
  const HOLD = 420, SLACK = 10;
  const SPEAKER = '<svg viewBox="0 0 24 24" width="22" height="22" aria-hidden="true"><path d="M4 9v6h4l5 4V5L8 9z" fill="currentColor"/><path d="M16 8.5a5 5 0 0 1 0 7M18.7 6a8.6 8.6 0 0 1 0 12" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"/></svg>';
  const SHOWN = { i: "I", sqlite: "SQLite", safari: "Safari", chrome: "Chrome", vcf: "VCF", kb: "KB", db: "DB", id: "ID" };
  let entries = new Map(), forms = new Map(), on = false;
  let timer = 0, start = null, swallow = false, touch = false, trail = [], card = null, glow = null;

  async function use(active) {
    on = active;
    document.documentElement.classList.toggle("learning", active);
    close();
    if (!active || entries.size) return;
    for (const [word, sound, part, meaning, note, example, translation, list] of await api("dictionary")) {
      const entry = { key: word, word: SHOWN[word] || word, sound, part, meaning, note, example, translation, forms: new Map() };
      for (const item of list ? list.split(",") : []) {
        const [form, label] = item.split(":");
        entry.forms.set(form, label || "");
        if (!forms.has(form)) forms.set(form, entry);
      }
      entries.set(word, entry);
    }
  }
  function find(text) {
    const word = text.toLowerCase().replace(/['’]s$/, "");
    return entries.get(word) || forms.get(word) || null;
  }
  function kindOf(entry, form) {
    const label = entry.forms.get(form), verb = entry.part.includes("動詞"), noun = entry.part.includes("名詞");
    if (label) return label;
    if (verb && form.endsWith("ing")) return "進行式或動名詞";
    if (verb && form.endsWith("ed")) return "過去式、過去分詞";
    if (form.endsWith("s")) return verb && noun ? "複數，或第三人稱單數動詞" : verb ? "第三人稱單數動詞" : "複數";
    return "變化形";
  }

  function wordAt(x, y) {
    const top = document.elementFromPoint(x, y);
    if (!top || top.closest(".chart, input")) return null;
    const whole = top.closest("[data-phrase]");
    if (whole) return { text: whole.dataset.phrase, rect: whole.getBoundingClientRect() };
    const walker = document.createTreeWalker(top, NodeFilter.SHOW_TEXT), range = document.createRange();
    let best = null, near = 14;
    for (let node = walker.nextNode(); node; node = walker.nextNode()) {
      if (!/[A-Za-z]/.test(node.data)) continue;
      range.selectNodeContents(node);
      const all = range.getBoundingClientRect();
      if (x < all.left - near || x > all.right + near || y < all.top - near || y > all.bottom + near) continue;
      for (const m of node.data.matchAll(/[A-Za-z0-9]+(?:['’][a-z]+)?/g)) {
        if (/\d/.test(m[0])) continue;
        range.setStart(node, m.index);
        range.setEnd(node, m.index + m[0].length);
        for (const r of range.getClientRects()) {
          const away = Math.hypot(Math.max(r.left - x, 0, x - r.right), Math.max(r.top - y, 0, y - r.bottom));
          if (away < near) { near = away; best = { text: m[0], rect: r }; }
        }
      }
    }
    return best;
  }

  function say(text) {
    const voice = new SpeechSynthesisUtterance(text);
    voice.lang = "en-US";
    voice.rate = 0.9;
    speechSynthesis.cancel();
    speechSynthesis.speak(voice);
  }
  const speaks = "speechSynthesis" in window;
  const sayButton = (text, label) => speaks ? `<button class="say-it" data-say="${esc(text)}" aria-label="${label}">${SPEAKER}</button>` : "";

  function open(text, rect, returning) {
    const entry = find(text);
    if (!entry) return false;
    const pressed = text.toLowerCase().replace(/['’]s$/, "");
    if (!returning) trail.push({ text, rect });
    if (!card) {
      card = document.createElement("section");
      card.id = "card";
      card.setAttribute("role", "dialog");
      card.tabIndex = -1;
      glow = document.createElement("div");
      glow.id = "glow";
      document.body.append(glow, card);
      card.addEventListener("click", act);
    }
    const own = new Set([...entry.key.split(" "), ...entry.forms.keys()]);
    const example = esc(entry.example).replace(/[A-Za-z]+(?:['’][a-z]+)?/g, w => own.has(w.toLowerCase().replace(/['’]s$/, "")) ? `<b>${w}</b>` : w);
    card.lang = "zh-Hant";
    card.setAttribute("aria-label", entry.word);
    card.innerHTML = `<header><h2 lang="en">${entry.word}</h2>${sayButton(entry.word, "唸出這個字")}<span class="grow"></span>${trail.length > 1 ? '<button data-card="back">上一個字</button>' : ""}<button data-card="close" aria-label="關閉">✕</button></header>
      <p class="sound"><span class="kk" lang="en-fonipa">[${entry.sound}]</span><span>${entry.part}</span></p>
      ${pressed !== entry.key ? `<p class="form"><b lang="en">${esc(pressed)}</b> ${sayButton(pressed, "唸出這個變化形")}<span>${kindOf(entry, pressed)}</span></p>` : ""}
      <p class="meaning">${esc(entry.meaning)}</p><p>${esc(entry.note)}</p>
      <div class="example"><p lang="en">${example}</p>${sayButton(entry.example, "唸出例句")}<p class="soft">${esc(entry.translation)}</p></div>`;
    if (rect && !returning && !fromCard(rect)) setPlace(rect);
    card.classList.add("on");
    if (!returning) api("look_up", { word: entry.key.replace(/ /g, "+") }).catch(() => {});
    return true;
  }
  function fromCard(rect) {
    if (!card.classList.contains("on")) return false;
    const c = card.getBoundingClientRect();
    return rect.left >= c.left - 1 && rect.right <= c.right + 1 && rect.top >= c.top - 1 && rect.bottom <= c.bottom + 1;
  }
  function setPlace(rect) {
    Object.assign(glow.style, { left: rect.left - 4 + "px", top: rect.top - 2 + "px", width: rect.width + 8 + "px", height: rect.height + 4 + "px" });
    glow.classList.add("on");
    const tall = card.offsetHeight, wide = card.offsetWidth, below = innerHeight - rect.bottom;
    card.style.left = Math.max(8, Math.min(innerWidth - wide - 8, innerWidth < 700 ? 8 : rect.left - 16)) + "px";
    const limit = innerWidth < 900 ? innerHeight - $("#nav").offsetHeight - 8 : innerHeight - 8;
    card.style.top = below > rect.top ? Math.max(8, Math.min(limit - tall, rect.bottom + 12)) + "px" : Math.max(8, rect.top - 12 - tall) + "px";
  }
  function close() {
    trail = [];
    if (!card) return;
    card.classList.remove("on");
    glow.classList.remove("on");
    if (speaks) speechSynthesis.cancel();
  }
  function act(e) {
    const b = e.target.closest("button");
    if (!b) return;
    if (b.dataset.say) say(b.dataset.say);
    else if (b.dataset.card === "close") close();
    else if (b.dataset.card === "back") { trail.pop(); const last = trail[trail.length - 1]; open(last.text, last.rect, true); }
  }

  const stop = () => { clearTimeout(timer); timer = 0; start = null; };
  addEventListener("pointerdown", e => {
    if (!on) return;
    swallow = false;
    touch = e.pointerType !== "mouse";
    stop();
    if (e.button || !e.isPrimary) return;
    if (card && card.classList.contains("on") && !card.contains(e.target)) { close(); swallow = true; }
    start = { x: e.clientX, y: e.clientY };
    timer = setTimeout(() => {
      timer = 0;
      const found = start && wordAt(start.x, start.y);
      if (found && open(found.text, found.rect)) { swallow = true; dispatchEvent(new Event("lookup")); if (navigator.vibrate) navigator.vibrate(12); }
    }, HOLD);
  }, true);
  addEventListener("pointermove", e => { if (start && Math.hypot(e.clientX - start.x, e.clientY - start.y) > SLACK) stop(); }, true);
  addEventListener("pointerup", stop, true);
  addEventListener("pointercancel", stop, true);
  addEventListener("click", e => { if (swallow) { swallow = false; e.preventDefault(); e.stopPropagation(); } }, true);
  addEventListener("contextmenu", e => { if (on && touch) e.preventDefault(); });
  addEventListener("dragstart", e => { if (on) e.preventDefault(); });
  addEventListener("keydown", e => { if (e.key === "Escape") close(); });
  addEventListener("scroll", () => { if (glow) glow.classList.remove("on"); }, { passive: true });
  addEventListener("resize", close);

  return { use, find, open, close };
})();

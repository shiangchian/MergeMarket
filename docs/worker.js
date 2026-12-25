let core, memory, busy = Promise.resolve();
const encoder = new TextEncoder(), decoder = new TextDecoder();

const system = {
  clock_time_get(id, precision, out) {
    const now = id === 0 ? Date.now() : performance.now();
    new DataView(memory.buffer).setBigUint64(out, BigInt(Math.round(now * 1e6)), true);
    return 0;
  },
  random_get(at, n) { crypto.getRandomValues(new Uint8Array(memory.buffer, at, n)); return 0; },
  fd_write(fd, list, count, out) {
    const view = new DataView(memory.buffer);
    let text = "", total = 0;
    for (let i = 0; i < count; i++) {
      const at = view.getUint32(list + i * 8, true), n = view.getUint32(list + i * 8 + 4, true);
      text += decoder.decode(new Uint8Array(memory.buffer, at, n).slice());
      total += n;
    }
    view.setUint32(out, total, true);
    if (text.trim()) console.log(text.trim());
    return 0;
  },
  proc_exit(code) { throw new Error("The engine stopped with code " + code); }
};
const imports = { wasi_snapshot_preview1: new Proxy(system, { get: (t, k) => t[k] || (() => 52) }) };

function store(mode, run) {
  return new Promise((resolve, reject) => {
    const open = indexedDB.open("market", 1);
    open.onupgradeneeded = () => open.result.createObjectStore("files");
    open.onerror = () => reject(open.error);
    open.onsuccess = () => {
      const t = open.result.transaction("files", mode), r = run(t.objectStore("files"));
      t.oncomplete = () => { open.result.close(); resolve(r.result); };
      t.onerror = t.onabort = () => { open.result.close(); reject(t.error); };
    };
  });
}

function give(bytes) {
  if (!bytes || !bytes.length) return 0;
  const at = core.room(bytes.length);
  new Uint8Array(memory.buffer, at, bytes.length).set(bytes);
  return at;
}
function giveText(text) {
  const bytes = encoder.encode(text), at = core.room(bytes.length + 1);
  const view = new Uint8Array(memory.buffer, at, bytes.length + 1);
  view.set(bytes);
  view[bytes.length] = 0;
  return at;
}
function takeText(at) {
  const all = new Uint8Array(memory.buffer);
  let end = at;
  while (all[end]) end++;
  return decoder.decode(all.slice(at, end));
}
function snapshot() {
  const at = core.save();
  return new Uint8Array(memory.buffer, at, core.saved_size()).slice();
}

async function boot(wasm, brain) {
  const { instance } = await WebAssembly.instantiate(wasm, imports);
  core = instance.exports;
  memory = core.memory;
  core._initialize();
  let saved = null;
  try { saved = await store("readonly", s => s.get("player.db")); } catch (e) { saved = null; }
  const bytes = new Uint8Array(brain);
  const a = give(bytes), b = give(saved);
  const code = core.start(a, bytes.length, b, saved ? saved.length : 0);
  core.release(a);
  if (b) core.release(b);
  if (code) throw new Error("The database could not be opened (" + code + ").");
}

function request(path, query) {
  const p = giveText(path), q = giveText(query || "");
  const answer = JSON.parse(takeText(core.request(p, q)));
  core.release(p);
  core.release(q);
  return answer;
}
async function keep() {
  try { await store("readwrite", s => s.put(snapshot(), "player.db")); return true; } catch (e) { return false; }
}

self.onmessage = e => {
  const { id, kind, path, query, wasm, brain } = e.data;
  busy = busy.then(async () => {
    try {
      let result, changed = false;
      if (kind === "boot") result = await boot(wasm, brain);
      else if (kind === "export") result = snapshot();
      else { result = request(path, query); changed = core.was_changed(); }
      self.postMessage({ id, result });
      if (changed && !(await keep())) self.postMessage({ unsaved: true });
    } catch (error) {
      self.postMessage({ id, error: String(error.message || error) });
    }
  });
};

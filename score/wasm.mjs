// 화면에 들어가는 WebAssembly 본체를 그대로 불러 되감기를 확인한다. node score/wasm.mjs [견본 이름이나 exe 경로] [시점 수]
// 앞으로만 간 가짜 PC에서 적어 둔 상태(파일 내용, 설정, 시계)와, 끝까지 갔다가 무작위로 되감은 상태를 비교한다.
import fs from 'node:fs';
import { createHash } from 'node:crypto';
const root = new URL('../web/public/', import.meta.url), H = 'C:\\Zero-Hour\\';
const enc = new TextEncoder(), dec = new TextDecoder();
const wasm = await WebAssembly.compile(fs.readFileSync(new URL('zero_hour.wasm', root)));
const files = [...Array(8)].map((_, i) => [`${H}Photos\\p${i}.bmp`, Uint8Array.from({ length: 180054 }, (_, j) => (j * 7 + i) >> (j & 3))]);
files.push([H + 'FAKE-PC.txt', enc.encode('This is the Zero-Hour fake PC. Nothing here is real.')]);

async function open(name) {
  const x = (await WebAssembly.instantiate(wasm, {})).exports;
  const put = (b) => { const p = x.alloc(b.length); new Uint8Array(x.memory.buffer, p, b.length).set(b); return [p, b.length]; };
  const raw = (p) => new Uint8Array(x.memory.buffer, p, x.out_len());
  const js = (p) => JSON.parse(dec.decode(raw(p)));
  const parts = [fs.readFileSync(name.includes('/') ? name : new URL('samples/' + name, root)), enc.encode(H + 'Desktop\\a.exe'), new Uint8Array(new Uint32Array([files.length]).buffer), ...files.flatMap(([p, b]) => [enc.encode(p), b]), new Uint8Array(new Uint32Array([1024, 768]).buffer)];
  const all = Buffer.concat(parts.flatMap((b) => { const n = Buffer.alloc(4); n.writeUInt32LE(b.length); return [n, b]; }));
  if (!js(x.boot(...put(all))).ok) throw new Error('켜지지 않음');
  const print = () => {
    const s = js(x.state());
    delete s.frontier; delete s.end;
    const h = createHash('sha256').update(JSON.stringify(s));
    for (const f of s.files) h.update(raw(x.file(...put(enc.encode(f.path)))));
    return h.digest('hex');
  };
  return { x, js, print };
}
const name = process.argv[2] ?? 'locker.exe', count = +(process.argv[3] ?? 200);
const a = await open(name);
let t = performance.now(), end;
do { a.x.run(2e6); ({ end } = a.js(a.x.state())); } while (!end);
const run = performance.now() - t, total = a.js(a.x.state()).n;
let seed = 1;
const rnd = () => (seed = (seed * 48271) % 2147483647) / 2147483647;
const points = [...new Set([0, total, ...Array.from({ length: count - 2 }, () => Math.floor(rnd() * total))])].sort((p, q) => p - q);
const b = await open(name), truth = new Map();
let at = 0;
for (const p of points) { if (p > at) b.x.run(p - at); at = p; truth.set(p, b.print()); }
let same = 0;
const took = [];
for (const p of points.map((p) => [rnd(), p]).sort((p, q) => p[0] - q[0]).map((p) => p[1])) {
  t = performance.now(); a.x.seek(p); took.push(performance.now() - t);
  same += a.print() === truth.get(p);
}
took.sort((p, q) => p - q);
const firsts = new Map();
for (const e of a.js(a.x.events(0))) if (e.kind === '쓰기' && !firsts.has(e.file)) firsts.set(e.file, e);
const verdicts = {};
let slow = 0;
for (const e of firsts.values()) { t = performance.now(); const r = a.js(a.x.investigate(e.i)); slow = Math.max(slow, performance.now() - t); verdicts[r.verdict] = (verdicts[r.verdict] ?? 0) + 1; }
console.log(JSON.stringify({ name, instructions: total, points: points.length, same, run_ms: Math.round(run), rewind_median_ms: +took[took.length >> 1].toFixed(1), rewind_max_ms: +took.at(-1).toFixed(1), investigate_max_ms: Math.round(slow), verdicts }));
process.exit(same === points.length ? 0 : 1);

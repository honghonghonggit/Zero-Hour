// WebAssembly 본체와 이야기하는 얇은 껍데기

export type Ev = { i: number; n: number; ms: number; kind: string; path: string; detail: string; len: number; off: number; file: number; proc: number };
export type FileInfo = { path: string; size: number; ver: number; id: number };
export type End =
  | { kind: 'wait'; title: string; text: string; style: number }
  | { kind: 'idle'; until: number | null }
  | { kind: 'exit'; code: number }
  | { kind: 'crash' | 'missing'; text: string };
/** up은 켠 쪽의 번호(없으면 -1), born과 died는 명령 번호 */
export type Proc = { path: string; cmd: string; up: number; born: number; died: number; exit: number | null };
export type State = {
  n: number; frontier: number; ms: number; events: number; end: End | null;
  wallpaper: string | null; out: string; files: FileInfo[]; reg: { path: string; value: string }[]; procs: Proc[];
  dialog: { title: string; text: string; style: number } | null;
};
export type Win = { id: number; x: number; y: number; w: number; h: number; front: boolean; title: string; print: number };
export type Windows = { cursor: number; list: Win[] };
export type Source = { kind: 'file' | 'random' | 'clock' | 'baked' | 'net' | 'other'; n: number; ms: number; proc: number; api: string; bytes: number; value: string; /** 박힌 값 가운데 사람이 적은 글자 */ words: string[]; path: string; off: number };
export type Report = {
  event: number; n: number; ms: number; path: string; off: number; len: number;
  verdict: 'Locked' | 'Scrambled' | 'Changed' | 'Copied' | 'New';
  mixed: number; indirect: boolean; entropy: number; before: string; after: string; walked: number; skipped: number;
  mix: { n: number; ms: number; eip: number; func: number; text: string; /** .NET이면 C#에서 부르던 함수 이름 */ name: string | null; /** 스크립트면 eip는 줄 번호, around는 [줄 번호, 그 줄의 글] */ lines: boolean; count: number; proc: number; around: [number, string][] } | null;
  sources: Source[];
  /** 윈도우의 암호 함수를 거쳤다면 그 이야기 */
  cipher: { n: number; name: string; open: boolean; rsa: boolean; api: string; key: string; from: Source[] } | null;
};

/** 포장(압축)이 풀린 순간의 이야기. maps는 메모리를 120칸으로 나누어 얼마나 차 있는지(0~9), 올린 직후와 풀린 순간 */
export type Unpacked = {
  event: number; n: number; apart: boolean; first: number; real: number; packed: number; fresh: number;
  before: [number, string][]; after: [number, string][]; calls: string[]; words: string[]; maps: [string, string];
};

/** 답을 바꿔 다시 돌린 결과. why는 바꾸자 달라진 답들(win/face.rs의 비트) */
export type Twin = { verdict: 'Posed' | 'Shy' | 'Other' | 'Same'; why: number[]; /** why 가운데 하나만 바꿔도 달라지는가 */ alone: boolean };

type Exports = {
  memory: WebAssembly.Memory;
  alloc(n: number): number; out_len(): number; boot(p: number, n: number): number;
  run(n: number): void; seek(n: number): void; answer(v: number): void;
  state(): number; events(from: number): number; file(p: number, n: number): number; investigate(i: number): number; unpacked(i: number): number;
  input(wait: number, msg: number, w: number, l: number): void; windows(): number; pixels(i: number): number;
  branch(n: number): void; swap(): void; follow(steps: number): number;
  mask(face: number): void; twin_open(): void; twin_close(): void; twin_step(steps: number): number;
};

/** 파일 하나로 묶은 판(scripts/single.mjs)에서는 본체와 견본이 페이지 안에 들어 있다. */
declare const ZH_FILES: Record<string, string> | undefined;
export const get = (name: string) => fetch(typeof ZH_FILES === 'undefined' ? name : ZH_FILES[name]);

const enc = new TextEncoder(), dec = new TextDecoder();

export class Core {
  private constructor(private x: Exports) {}

  /** 가짜 PC마다 새 WebAssembly를 띄운다. 앞의 것이 쓰던 메모리는 통째로 버려진다. */
  static async open(): Promise<Core> {
    const r = await get('zero_hour.wasm');
    if (!r.ok) throw new Error('본체를 내려받지 못했어요');
    const { instance } = await WebAssembly.instantiate(await r.arrayBuffer(), {});
    return new Core(instance.exports as unknown as Exports);
  }
  private put(b: Uint8Array): [number, number] {
    const p = this.x.alloc(b.length);
    new Uint8Array(this.x.memory.buffer, p, b.length).set(b);
    return [p, b.length];
  }
  private bytes(p: number): Uint8Array {
    return new Uint8Array(this.x.memory.buffer, p, this.x.out_len());
  }
  private json<T>(p: number): T {
    return JSON.parse(dec.decode(this.bytes(p)));
  }
  boot(exe: Uint8Array, path: string, files: [string, Uint8Array][], screen: [number, number]): { ok: boolean; why?: string; long?: boolean } {
    const parts = [exe, enc.encode(path), new Uint8Array(new Uint32Array([files.length]).buffer), ...files.flatMap(([p, b]) => [enc.encode(p), b]), new Uint8Array(new Uint32Array(screen).buffer)];
    const all = new Uint8Array(parts.reduce((a, b) => a + 4 + b.length, 0));
    let i = 0;
    for (const b of parts) {
      new DataView(all.buffer).setUint32(i, b.length, true);
      all.set(b, i + 4);
      i += 4 + b.length;
    }
    return this.json(this.x.boot(...this.put(all)));
  }
  run(n: number) { this.x.run(n); }
  seek(n: number) { this.x.seek(n); }
  answer(v: number) { this.x.answer(v); }
  /** 앞의 일 뒤로 wait(ms)가 흐른 다음 들어온 마우스나 글쇠. msg가 0이면 시간만 흐른다. */
  input(wait: number, msg = 0, w = 0, l = 0) { this.x.input(wait, msg, w, l); }
  windows(): Windows { return this.json(this.x.windows()); }
  pixels(i: number): Uint8Array { return this.bytes(this.x.pixels(i)); }
  /** n번째 명령부터 원래 파일을 지키는 세상을 갈라내고 그쪽으로 간다. */
  branch(n: number) { this.x.branch(n); }
  /** 분석 중인지 묻는 말에 다르게 답하는 세상을 갈라내고 그쪽으로 간다. */
  mask(face: number) { this.x.mask(face); }
  /** 답을 바꿔 가며 다시 돌려 견주기. 끝날 때까지 step을 되풀이해 부른다. */
  twinOpen() { this.x.twin_open(); }
  twinClose() { this.x.twin_close(); }
  twinStep(steps: number): Twin | { bits: number } { return this.json(this.x.twin_step(steps)); }
  /** 원래 세상과 갈라져 나온 세상을 오간다. */
  swap() { this.x.swap(); }
  /** 갈라져 나온 세상을 원래 세상에서 사람이 누른 대로 따라 돌린다. 더 할 일이 없으면 거짓 */
  follow(steps: number): boolean { return !!this.x.follow(steps); }
  state(): State { return this.json(this.x.state()); }
  events(from: number): Ev[] { return this.json(this.x.events(from)); }
  file(path: string): Uint8Array { return this.bytes(this.x.file(...this.put(enc.encode(path)))).slice(); }
  unpacked(i: number): Unpacked | null { return this.json(this.x.unpacked(i)); }
  investigate(i: number): Report { return this.json(this.x.investigate(i)); }
}

// 가짜 시계(ms)와 명령 번호를 서로 바꾼다. 명령 1만 개가 1ms이고, 잠든 동안은 명령이 늘지 않는다.
import type { Ev } from './core';

const PER_MS = 10_000;

export class Clock {
  /** n번째 명령, 시각 ms에 len만큼 잠들었다. slept는 그 앞까지 잠든 시간 */
  private naps: { n: number; ms: number; len: number; slept: number }[] = [];
  add(e: Ev) {
    if (e.kind !== '잠') return;
    const l = this.naps[this.naps.length - 1], slept = l ? l.slept + l.len : 0;
    this.naps.push({ n: e.n, ms: e.n / PER_MS + slept, len: e.len, slept });
  }
  /** 조건에 맞는 마지막 잠. 잠은 시간 순서라 반씩 좁힌다. */
  private last(ok: (p: { n: number; ms: number }) => boolean) {
    let a = 0, b = this.naps.length;
    while (a < b) {
      const m = (a + b) >> 1;
      if (ok(this.naps[m])) a = m + 1;
      else b = m;
    }
    return this.naps[a - 1];
  }
  toMs(n: number): number {
    const p = this.last((p) => p.n < n);
    return n / PER_MS + (p ? p.slept + p.len : 0);
  }
  toN(ms: number): number {
    const p = this.last((p) => p.ms < ms);
    if (!p) return Math.floor(ms * PER_MS);
    return ms < p.ms + p.len ? p.n : Math.floor((ms - p.slept - p.len) * PER_MS);
  }
}

export function hhmmss(ms: number): string {
  const s = ms / 1000 + 9 * 3600, p = (v: number) => String(Math.floor(v)).padStart(2, '0');
  return `${p((s / 3600) % 24)}:${p((s / 60) % 60)}:${p(s % 60)}.${Math.floor((s * 10) % 10)}`;
}
export const sec = (ms: number) => (ms / 1000).toFixed(2) + '초';

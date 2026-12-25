// 가짜 시계(ms)와 명령 번호를 서로 바꾼다. 명령 1만 개가 1ms이고, 잠든 동안은 명령이 늘지 않는다.
import type { Ev } from './core';

const PER_MS = 10_000;

export class Clock {
  private naps: { n: number; ms: number; len: number }[] = [];
  add(e: Ev) {
    if (e.kind !== '잠') return;
    const slept = this.naps.reduce((a, b) => a + b.len, 0);
    this.naps.push({ n: e.n, ms: e.n / PER_MS + slept, len: e.len });
  }
  toMs(n: number): number {
    let slept = 0;
    for (const p of this.naps) if (p.n < n) slept += p.len;
    return n / PER_MS + slept;
  }
  toN(ms: number): number {
    let slept = 0;
    for (const p of this.naps) {
      if (ms <= p.ms) break;
      if (ms < p.ms + p.len) return p.n;
      slept += p.len;
    }
    return Math.floor((ms - slept) * PER_MS);
  }
}

export function hhmmss(ms: number): string {
  const s = ms / 1000 + 9 * 3600, p = (v: number) => String(Math.floor(v)).padStart(2, '0');
  return `${p((s / 3600) % 24)}:${p((s / 60) % 60)}:${p(s % 60)}.${Math.floor((s * 10) % 10)}`;
}
export const sec = (ms: number) => (ms / 1000).toFixed(2) + '초';

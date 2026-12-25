// 가짜 PC가 그려 둔 창을 화면에 얹고, 그 위의 마우스와 글쇠를 윈도우 메시지로 바꾼다.
import type { Core } from './core';

const CURSORS: Record<number, string> = {
  0: 'none', 32513: 'text', 32514: 'wait', 32515: 'crosshair', 32642: 'nwse-resize', 32643: 'nesw-resize', 32644: 'ew-resize',
  32645: 'ns-resize', 32646: 'move', 32648: 'not-allowed', 32649: 'pointer', 32650: 'progress', 32651: 'help',
};
/** 누름, 뗌: 왼쪽, 가운데, 오른쪽 단추 */
const BUTTONS = [[0x201, 0x202], [0x207, 0x208], [0x204, 0x205]];

export class Windows {
  private shown = new Map<number, { c: HTMLCanvasElement; print: number }>();
  private size: [number, number] = [1024, 768];
  private scale = 1;
  private hover: PointerEvent | null = null;

  constructor(private box: HTMLElement, private send: (msg: number, w: number, l: number) => void) {
    box.addEventListener('pointerdown', (e) => {
      e.preventDefault();
      box.focus({ preventScroll: true });
      box.setPointerCapture(e.pointerId);
      this.mouse(e, BUTTONS[e.button]?.[0]);
    });
    box.addEventListener('pointerup', (e) => this.mouse(e, BUTTONS[e.button]?.[1]));
    // 움직임은 한 화면에 한 번이면 넉넉하다.
    box.addEventListener('pointermove', (e) => {
      if (!this.hover) requestAnimationFrame(() => { this.mouse(this.hover!, 0x200); this.hover = null; });
      this.hover = e;
    });
    box.addEventListener('contextmenu', (e) => e.preventDefault());
    box.addEventListener('wheel', (e) => {
      e.preventDefault();
      const l = this.spot(e);
      this.send(0x20a, (-Math.sign(e.deltaY) * 120) << 16, l);
    }, { passive: false });
    const type = (down: boolean) => (e: KeyboardEvent) => {
      const vk = vkey(e);
      if (!vk || e.metaKey) return;
      e.preventDefault();
      this.send(down ? 0x100 : 0x101, vk, 0);
    };
    box.addEventListener('keydown', type(true));
    box.addEventListener('keyup', type(false));
  }

  /** 보이는 자리에 꼭 맞는 가짜 화면의 크기. 휴대폰에서는 창이 다 들어오게 넓게 잡고 줄여 보여 준다. */
  fit(): [number, number] {
    const w = Math.max(640, this.box.clientWidth);
    this.size = [w, Math.max(400, Math.round((this.box.clientHeight * w) / this.box.clientWidth))];
    this.resize();
    return this.size;
  }
  resize() {
    this.scale = Math.min(this.box.clientWidth / this.size[0], this.box.clientHeight / this.size[1]) || 1;
  }
  clear() {
    this.box.replaceChildren();
    this.shown.clear();
  }
  /** 지금 시점의 창을 그린다. 그림은 지문이 달라졌을 때만 옮긴다. */
  draw(core: Core) {
    const { cursor, list } = core.windows();
    for (const [id, { c }] of this.shown) if (!list.some((w) => w.id === id)) { c.remove(); this.shown.delete(id); }
    list.forEach((w, i) => {
      let o = this.shown.get(w.id);
      if (!o) {
        this.shown.set(w.id, (o = { c: document.createElement('canvas'), print: -1 }));
        this.box.append(o.c);
      }
      const c = o.c;
      if (c.width !== w.w || c.height !== w.h) { c.width = w.w; c.height = w.h; o.print = -1; }
      const k = this.scale;
      c.style.cssText = `left:${w.x * k}px;top:${w.y * k}px;width:${w.w * k}px;height:${w.h * k}px;z-index:${100 - i}`;
      c.classList.toggle('front', w.front);
      if (o.print === w.print) return;
      o.print = w.print;
      const p = core.pixels(i);
      if (p.length && p.length === w.w * w.h * 4) c.getContext('2d')!.putImageData(new ImageData(new Uint8ClampedArray(p), w.w, w.h), 0, 0);
    });
    this.box.style.cursor = CURSORS[cursor] ?? 'default';
  }

  private spot(e: MouseEvent): number {
    const b = this.box.getBoundingClientRect(), k = this.scale;
    return (Math.round((e.clientX - b.left) / k) & 0xffff) | (Math.round((e.clientY - b.top) / k) << 16);
  }
  private mouse(e: PointerEvent, msg: number | undefined) {
    if (msg) this.send(msg, 0, this.spot(e));
  }
}

/** 윈도우의 글쇠 번호. 한글 자판이 켜져 있어도 글쇠의 자리로 안다. */
function vkey(e: KeyboardEvent): number {
  const m = /^(?:Key([A-Z])|Digit([0-9]))$/.exec(e.code);
  return m ? (m[1] ?? m[2]).charCodeAt(0) : e.keyCode === 229 ? 0 : e.keyCode;
}

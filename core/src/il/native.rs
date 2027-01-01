//! 관리 코드와 네이티브 코드(윈도우 함수) 사이의 다리.
//!
//! C#이 윈도우 함수를 부르면(DllImport) 인자를 C의 모양으로 바꿔 x86 스택에 놓고 CPU를 x86으로 돌린다. 함수가 돌아오는 자리는
//! 본체의 함수 ZhReturn이고, 거기서 다시 관리 코드로 넘어온다. 거꾸로 네이티브가 C# 함수를 부르게 할 때는(콜백, 새 스레드)
//! 작은 x86 조각을 만들어 준다. 그 조각은 ZhCall로 뛰어든다.
use super::compile::{self, Body, CHARS, HEAD, ITEMS, K, LEN, Op};
use super::meta::*;
use super::run::*;
use super::types::*;
use super::TEB_LINK;
use crate::cpu::{Kind, Trace, API_BASE, EAX, EBP, ECX, EDX, ESI, ESP, LOC_X};
use crate::mem;
use crate::win::{self, shape::at};
use crate::{pe, text};
use std::rc::Rc;

/// C에서 값이 놓이는 모양
#[derive(Clone, Copy, PartialEq, Debug)]
pub(super) enum Wire {
    /// 그대로(크기)
    Same(u32),
    /// 참거짓. 네이티브에서의 크기
    Bool(u32),
    /// 한 바이트 글자
    AnsiChar,
    /// 글자의 주소. 참이면 두 바이트 글자
    Text(bool),
    /// 구조체 안에 박힌 글자: 글자 수, 두 바이트 글자인가
    Inline(u32, bool),
    /// 구조체 안에 박힌 배열: 칸 수
    Row(u32),
    Struct(Tid),
    /// 클래스는 구조체의 주소로 넘긴다
    Class(Tid),
    Builder(bool),
    Array(Tid),
    Func,
    Handle,
}

impl<T: Trace> Run<'_, T> {
    fn slot(&self, name: &str) -> u32 {
        API_BASE + 16 * win::find_api("zh-clr", name).unwrap_or(0)
    }
    /// 매개 변수나 필드에 붙은 MarshalAs의 값
    fn marshal(&self, asm: u32, table: usize, row: u32) -> Vec<u8> {
        let a = &self.clr.w.asms[asm as usize].m;
        a.first(MARSHAL, 0, Meta::code(3, table, row)).map(|r| a.blob(MARSHAL, r, 1).to_vec()).unwrap_or_default()
    }
    fn wire(&mut self, t: Tid, how: &[u8], wide: bool, field: bool) -> Go<Wire> {
        let k = self.clr.w.known;
        let mut b = Blob::new(how);
        let native = if how.is_empty() { 0 } else { b.u8() };
        let ty = self.clr.w.types[t as usize].clone();
        Ok(match ty.rep {
            _ if t == k.boolean => Wire::Bool(if matches!(native, 3 | 4) { 1 } else if native == 0x25 { 2 } else { 4 }),
            _ if t == k.char => if wide || matches!(native, 5 | 6) { Wire::Same(2) } else { Wire::AnsiChar },
            Rep::Obj if t == k.string => match native {
                0x17 => Wire::Inline(b.num(), wide),
                0x14 => Wire::Text(false),
                0x15 | 0x13 => Wire::Text(true),
                _ => Wire::Text(wide),
            },
            Rep::Obj if t == k.builder => Wire::Builder(match native {
                0x14 => false,
                0x15 => true,
                _ => wide,
            }),
            Rep::Obj => {
                if let Shape::Sz(e) = ty.shape {
                    return Ok(if native == 0x1e && field { Wire::Row(b.num()) } else { Wire::Array(e) });
                }
                let w = self.clr.types();
                if w.casts_to(t, k.delegate) {
                    Wire::Func
                } else if w.casts_to(t, k.handle) {
                    Wire::Handle
                } else if t == k.object {
                    return Err("object를 윈도우 함수에 넘기기".to_string().into());
                } else {
                    Wire::Class(t)
                }
            }
            Rep::Vt => {
                self.clr.types().lay(t)?;
                if self.clr.w.t(t).plain { Wire::Same(self.clr.w.t(t).size) } else { Wire::Struct(t) }
            }
            r => Wire::Same(self.clr.w.rep_size(r)),
        })
    }
    /// C에서의 크기와 줄 맞춤
    fn room(&mut self, w: Wire) -> Go<(u32, u32)> {
        let p = self.clr.w.ptr;
        Ok(match w {
            Wire::Same(n) => (n, n.min(p.max(8)).next_power_of_two()),
            Wire::Bool(n) => (n, n),
            Wire::AnsiChar => (1, 1),
            Wire::Inline(n, wide) => (n << wide as u32, 1 << wide as u32),
            Wire::Struct(t) | Wire::Class(t) => {
                let f = self.fields(t)?;
                (f.1, f.2)
            }
            Wire::Row(_) => (0, 1), // 필드 쪽에서 원소를 알고 정한다
            _ => (p, p),
        })
    }
    /// 구조체의 필드마다 (관리 쪽 자리, C 쪽 자리, 모양, 형), 전체 크기와 줄 맞춤
    #[allow(clippy::type_complexity)]
    pub(super) fn fields(&mut self, t: Tid) -> Go<(Vec<(u32, u32, Wire, Tid)>, u32, u32)> {
        self.clr.types().lay(t)?;
        let ty = self.clr.w.types[t as usize].clone();
        let (mut v, mut at, mut al) = (vec![], 0u32, 1u32);
        if ty.parent != 0 && ty.rep == Rep::Obj && ty.parent != self.clr.w.known.object {
            (v, at, al) = self.fields(ty.parent)?;
        }
        let a = self.clr.w.meta(ty.asm);
        let layout = a.m.find(LAYOUT, 2, ty.row).next().map(|l| (a.m.get(LAYOUT, l, 0), a.m.get(LAYOUT, l, 1)));
        let pack = layout.map_or(8, |l| if l.0 == 0 { 8 } else { l.0 });
        for f in ty.fields.iter().filter(|f| !f.fixed()) {
            let how = self.marshal(ty.asm, FIELD, f.row);
            let w = self.wire(f.ty, &how, ty.flags & 0x30000 != 0, true)?;
            let (mut n, mut x) = self.room(w)?;
            if let (Wire::Row(c), Shape::Sz(e)) = (w, self.clr.w.t(f.ty).shape) {
                let one = self.clr.types().room(e)?;
                (n, x) = (c * one.0, one.1);
            }
            // 구조체 안의 구조체는 크기가 아니라 제 필드 가운데 가장 큰 것에 맞춘다 (RECT 16바이트는 4)
            if matches!(w, Wire::Same(_)) && self.clr.w.t(f.ty).rep == Rep::Vt {
                x = self.clr.types().room(f.ty)?.1;
            }
            let x = x.min(pack);
            let to = if ty.flags & 0x18 == 0x10 { a.m.find(FIELDLAYOUT, 1, f.row).next().map_or(0, |r| a.m.get(FIELDLAYOUT, r, 0)) } else { at.next_multiple_of(x) };
            v.push((f.off, to, w, f.ty));
            at = at.max(to + n);
            al = al.max(x);
        }
        let n = at.next_multiple_of(al).max(1).max(layout.map_or(0, |l| l.1));
        Ok((v, n, al))
    }
    /// Marshal.SizeOf
    pub(super) fn native_size(&mut self, t: Tid) -> Go<u32> {
        let w = if self.clr.w.t(t).rep == Rep::Obj { Wire::Class(t) } else { self.wire(t, &[], false, false)? };
        Ok(self.room(w)?.0)
    }
    fn chars(&self, s: u32, wide: bool) -> Go<Vec<u8>> {
        let mut v = self.read16(s)?;
        v.push(0);
        Ok(if wide { v.iter().flat_map(|c| c.to_le_bytes()).collect() } else { text::to_ansi(&String::from_utf16_lossy(&v)) })
    }
    fn read_native(&mut self, p: u32, wide: bool, most: u32) -> Go<u32> {
        if p == 0 {
            return Ok(0);
        }
        let mut v = vec![];
        for i in 0..most {
            let c = if wide { self.m.load(p + 2 * i, 2)? } else { self.m.load(p + i, 1)? } as u16;
            if c == 0 {
                break;
            }
            v.push(if wide || c < 128 { c } else { text::from_ansi(&[c as u8])[0] });
        }
        let (s, n) = (self.text16(&v)?, v.len() as u32);
        self.carry(p, 1 << wide as u32, n, s + CHARS, 2, n);
        Ok(s)
    }
    /// 스택 아래쪽에 잠깐 쓸 자리를 잡는다.
    fn temp(&mut self, n: u32) -> Go<u32> {
        let sp = self.sp().wrapping_sub(n.next_multiple_of(16));
        if sp < self.floor() || n > 0x40000 {
            return self.overflow();
        }
        self.c.r[ESP] = sp as u64;
        Ok(sp)
    }
    /// 관리 쪽 a에 있는 값을 C 쪽 to에 적는다.
    fn put_wire(&mut self, w: Wire, a: u32, to: u32, t: Tid) -> Go<()> {
        let p = self.clr.w.ptr;
        match w {
            Wire::Same(n) => self.copy(to, a, n),
            Wire::Bool(n) => {
                let v = self.ld(a, 1)?;
                self.st(to, (v != 0) as u64, n)
            }
            Wire::AnsiChar => {
                let v = self.ld(a, 2)? as u16;
                self.st(to, text::to_ansi(&String::from_utf16_lossy(&[v])).first().copied().unwrap_or(63) as u64, 1)
            }
            Wire::Text(wide) => {
                let s = self.m.load(a, 4)? as u32;
                let v = self.lend(s, wide)?;
                self.st(to, v as u64, p)
            }
            Wire::Inline(n, wide) => {
                let s = self.m.load(a, 4)? as u32;
                let mut b = self.chars(s, wide)?;
                let k = (b.len() as u32 >> wide as u32).min(n);
                b.resize((n << wide as u32) as usize, 0);
                self.m.write_bytes(to, &b)?;
                self.lent(s, to, wide, k)
            }
            Wire::Row(n) => {
                let s = self.m.load(a, 4)? as u32;
                let Shape::Sz(e) = self.clr.w.t(t).shape else { return Ok(()) };
                let size = self.clr.types().room(e)?.0;
                if s != 0 {
                    let have = self.m.load(s + LEN, 4)? as u32;
                    self.copy(to, s + ITEMS, n.min(have) * size)?;
                }
                Ok(())
            }
            Wire::Struct(t) => self.put_struct(t, a, to),
            Wire::Class(_) | Wire::Array(_) | Wire::Builder(_) => self.st(to, 0, p),
            Wire::Func => {
                let d = self.m.load(a, 4)? as u32;
                let v = self.thunk(d)?;
                self.st(to, v as u64, p)
            }
            Wire::Handle => {
                let v = self.handle_of(a)?;
                self.st(to, v, p)
            }
        }
    }
    pub(super) fn put_struct(&mut self, t: Tid, a: u32, to: u32) -> Go<()> {
        let (f, n, _) = self.fields(t)?;
        self.fill(to, 0, n)?;
        for (from, at, w, ty) in f {
            self.put_wire(w, a + from, to + at, ty)?;
        }
        Ok(())
    }
    /// C 쪽 구조체를 관리 쪽으로 되옮긴다.
    pub(super) fn take_struct(&mut self, t: Tid, from: u32, a: u32) -> Go<()> {
        for (off, at, w, ty) in self.fields(t)?.0 {
            let (p, q) = (from + at, a + off);
            match w {
                Wire::Same(n) => self.copy(q, p, n)?,
                Wire::Bool(n) => {
                    let v = self.ld(p, n)?;
                    self.st(q, (v != 0) as u64, 1)?;
                }
                Wire::AnsiChar => {
                    let v = self.ld(p, 1)? as u8;
                    self.st(q, text::from_ansi(&[v])[0] as u64, 2)?;
                }
                Wire::Text(wide) => {
                    let s = self.m.load(p, self.clr.w.ptr)? as u32;
                    let v = self.read_native(s, wide, 1 << 20)?;
                    self.st(q, v as u64, 4)?;
                }
                Wire::Inline(n, wide) => {
                    let v = self.read_native(p, wide, n)?;
                    self.st(q, v as u64, 4)?;
                }
                Wire::Row(n) => {
                    let v = self.new_array(ty, n)?;
                    let Shape::Sz(e) = self.clr.w.t(ty).shape else { continue };
                    let size = self.clr.types().room(e)?.0;
                    self.copy(v + ITEMS, p, n * size)?;
                    self.st(q, v as u64, 4)?;
                }
                Wire::Struct(t) => self.take_struct(t, p, q)?,
                _ => {}
            }
        }
        Ok(())
    }
    /// 글자를 네이티브에 빌려준다. 두 바이트 글자는 물건 속을 그대로 가리킨다(움직이지 않으므로).
    fn lend(&mut self, s: u32, wide: bool) -> Go<u32> {
        if s == 0 {
            return Ok(0);
        }
        if wide {
            return Ok(s + CHARS);
        }
        let b = self.chars(s, false)?;
        let to = self.temp(b.len() as u32)?;
        self.m.write_bytes(to, &b)?;
        self.lent(s, to, false, b.len() as u32)?;
        Ok(to)
    }
    /// 글자 s를 네이티브의 k글자로 옮겨 적었다(끝의 0까지).
    fn lent(&mut self, s: u32, to: u32, wide: bool, k: u32) -> Go<()> {
        if T::ON && s != 0 {
            let n = self.m.load(s + LEN, 4)? as u32;
            // 글자 수가 같으면 하나씩 짝이 맞는다. 잘렸다면 앞에서부터다
            let n = if k <= n { k } else { n };
            self.carry(s + CHARS, 2, n, to, 1 << wide as u32, if k == n + 1 { n } else { k });
        }
        Ok(())
    }
    /// SafeHandle 속의 손잡이
    fn handle_of(&mut self, a: u32) -> Go<u64> {
        let o = self.m.load(a, 4)? as u32;
        if o == 0 {
            return Err(Halt::Raise("Null", vec![]));
        }
        let h = self.clr.w.known.handle;
        self.clr.types().lay(h)?;
        let off = self.clr.w.t(h).fields.iter().find(|f| f.name == "handle").map_or(0, |f| f.off);
        self.ld(o + 8 + off, self.clr.w.ptr)
    }

    // ---- 관리 → 네이티브 ----

    /// 윈도우 함수의 자리를 찾는다. 새로 올린 DLL의 시작 함수가 있으면 그것부터 부른다.
    fn entry(&mut self, m: Mid) -> Go<u32> {
        if let Some(a) = self.clr.entries.get(&m) {
            return Ok(*a);
        }
        let me = self.clr.w.methods[m as usize].clone();
        let a = self.clr.w.meta(me.asm);
        let r = a.m.first(IMPLMAP, 1, Meta::code(8, METHOD, me.row)).ok_or_else(|| format!("{}의 DLL", me.name))?;
        let (flags, name, dll) = (a.m.get(IMPLMAP, r, 0), a.m.str(IMPLMAP, r, 2), a.m.str(MODULEREF, a.m.get(IMPLMAP, r, 3), 0));
        let mut inits = vec![];
        let base = pe::ensure(self.m, self.k, &dll, &mut inits)?;
        let key = win::dll_name(&dll);
        let known = base.is_some() || win::made(&key);
        if !known {
            let s = self.text(&dll)?;
            return Err(Halt::Raise("NoDll", vec![s as u64]));
        }
        let tail = if flags & 6 == 4 { "W" } else { "A" };
        let names = if flags & 1 != 0 { vec![name.clone()] } else if tail == "W" { vec![format!("{name}W"), name.clone()] } else { vec![name.clone(), format!("{name}A")] };
        let mut at = None;
        for n in &names {
            at = match base {
                Some(b) => pe::export(self.m, self.k, b, n, &mut inits)?,
                None => None,
            }.or_else(|| win::find_api(&key, n).map(|i| API_BASE + 16 * i));
            if at.is_some() {
                break;
            }
        }
        let at = match at {
            Some(a) => a,
            // 진짜 윈도우에는 있는 함수면 "가짜 PC에 없는 함수"로 다룬다
            None if pe::builtin(&key, self.k.long).is_some() || win::made(&key) => pe::resolve(self.m, self.k, &key, &names[0], &mut inits)?,
            None => {
                let (a, b) = (self.text(&name)?, self.text(&dll)?);
                return Err(Halt::Raise("NoEntry", vec![a as u64, b as u64]));
            }
        };
        Rc::make_mut(&mut self.clr.entries).insert(m, at);
        if !inits.is_empty() {
            return self.greet(inits);
        }
        Ok(at)
    }
    /// 새로 올라온 DLL들의 시작 함수를 부르는 x86 조각을 만들어 돌린다. 돌아오면 부르던 명령을 다시 한다.
    fn greet(&mut self, inits: Vec<(u32, u32)>) -> Go<u32> {
        let long = self.k.long;
        let mut b = vec![];
        if long {
            b.extend([0x48, 0x83, 0xec, 0x28]); // sub rsp, 28h
        }
        for (f, h) in inits {
            if long {
                b.push(0xb9); // mov ecx, 모듈; mov edx, 1; xor r8d, r8d; mov eax, 함수; call rax
                b.extend(h.to_le_bytes());
                b.extend([0xba, 1, 0, 0, 0, 0x45, 0x31, 0xc0, 0xb8]);
            } else {
                b.extend([0x6a, 0, 0x6a, 1, 0x68]);
                b.extend(h.to_le_bytes());
                b.push(0xb8);
            }
            b.extend(f.to_le_bytes());
            b.extend([0xff, 0xd0]);
        }
        if long {
            b.extend([0x48, 0x83, 0xc4, 0x28]);
        }
        b.push(0xc3);
        let at = self.page(b.len() as u32)?;
        self.m.poke(at, &b);
        let fp = self.fp;
        self.m.store(fp + 12, RETRY as u64, 4)?;
        self.leave_for(at, 0)?;
        Err(Halt::Moved)
    }
    /// 실행할 수 있는 새 쪽
    fn page(&mut self, n: u32) -> Go<u32> {
        let a = self.m.find_free(0x0a00_0000, n).ok_or(Halt::Raise("Memory", vec![]))?;
        self.m.map(a, n, mem::R | mem::X);
        Ok(a)
    }
    /// 이 메서드의 틀에서 네이티브가 쓰는 자리: 인자마다 한 칸, 그 뒤에 (결과 16바이트, 옛 고리)
    fn own(&mut self, m: Mid) -> Go<(Vec<(u32, Tid, u32)>, u32, u32)> {
        let (lay, end) = compile::layout(self.clr.types(), m)?;
        let r = end + 8 * lay.len() as u32;
        Ok((lay, end, r))
    }
    /// 스레드 정보에 이 틀을 마지막 관리 틀로 적고 x86으로 넘어간다. 스택에는 인자가 이미 놓여 있다(돌아갈 자리 빼고).
    fn leave_for(&mut self, to: u32, r: u32) -> Go<()> {
        let link = self.k.teb + TEB_LINK;
        let old = self.m.load(link, 4)?;
        if r != 0 {
            self.m.store(self.fp + r + 16, old, 4)?;
        }
        self.m.store(link, self.fp as u64, 4)?;
        let cell = self.k.cell();
        let sp = self.sp() - cell;
        self.m.store(sp, self.slot("ZhReturn") as u64, cell)?;
        self.c.r[ESP] = sp as u64;
        self.c.r[EBP] = self.fp as u64;
        // 남은 값이 네이티브 스택에 실려도 어디서 끊어 돌렸는지와 상관없이 같아야 한다
        self.c.r[ESI] = self.pc as u64;
        self.c.eip = to;
        self.c.il = 0;
        Ok(())
    }
    /// 윈도우 함수를 부르는 메서드의 틀에 막 들어왔다.
    pub fn to_native(&mut self, m: Mid) -> Go<()> {
        let me = self.clr.w.methods[m as usize].clone();
        let to = match self.entry(m) {
            Ok(a) => a,
            Err(h) => {
                if let Halt::Raise(..) = h {
                    // 예외는 부른 쪽의 일이다. 이 틀은 그대로 두어도 된다
                }
                return Err(h);
            }
        };
        let a = self.clr.w.meta(me.asm);
        let map = a.m.first(IMPLMAP, 1, Meta::code(8, METHOD, me.row)).map_or(0, |r| a.m.get(IMPLMAP, r, 0));
        let wide = map & 6 == 4 || map & 6 == 6;
        let (lay, end, r) = self.own(m)?;
        let long = self.k.long;
        let p = self.clr.w.ptr;
        // 인자마다 (값, 크기, 실수인가). 32비트에서 큰 묶음은 여러 칸으로 나뉜다
        let mut v: Vec<(u32, u32, bool)> = vec![];
        for (i, (off, t, n)) in lay.iter().enumerate() {
            let at = self.fp + off;
            let keep = self.fp + end + 8 * i as u32;
            self.m.store(keep, 0, 8)?;
            let ty = self.clr.w.types[*t as usize].clone();
            let how = self.param(me.asm, me.row, i as u32 + 1);
            // ref: 그대로 넘겨도 되는 모양이면 그 주소, 아니면 바꿔 담은 사본
            if let Shape::Ref(e) = ty.shape {
                let q = self.m.load(at, 4)? as u32;
                let w = self.wire(e, &how, wide, false)?;
                match w {
                    _ if q == 0 => {}
                    Wire::Same(_) => {}
                    Wire::Struct(t) => {
                        let n = self.fields(t)?.1;
                        let c = self.temp(n)?;
                        self.put_struct(t, q, c)?;
                        self.m.store(keep, c as u64, 4)?;
                        v.push((keep, p, false));
                        continue;
                    }
                    Wire::Bool(_) | Wire::Text(_) | Wire::Handle | Wire::Func | Wire::AnsiChar => {
                        let c = self.temp(8)?;
                        self.put_wire(w, q, c, e)?;
                        self.m.store(keep, c as u64, 4)?;
                        v.push((keep, p, false));
                        continue;
                    }
                    w => return Err(format!("윈도우 함수에 넘기는 모양 {w:?}").into()),
                }
                // 관리 쪽에서 ref는 아래 4바이트만 뜻이 있다. 64비트에서 윗부분에 남은 찌꺼기를 넘기지 않는다
                self.m.store(keep, q as u64, 8)?;
                v.push((keep, p, false));
                continue;
            }
            let w = self.wire(*t, &how, wide, false)?;
            match w {
                Wire::Same(n) if ty.rep == Rep::Vt => {
                    if long && !matches!(n, 1 | 2 | 4 | 8) {
                        self.m.store(keep, at as u64, 8)?;
                        v.push((keep, 8, false));
                    } else {
                        v.extend((0..n.div_ceil(p)).map(|i| (at + i * p, p, false)));
                    }
                    continue;
                }
                Wire::Same(_) => {
                    let real = matches!(ty.rep, Rep::R4 | Rep::R8);
                    v.push((at, (*n).max(4), real));
                    continue;
                }
                Wire::Class(t) => {
                    let o = self.m.load(at, 4)? as u32;
                    if o != 0 {
                        let n = self.fields(t)?.1;
                        let c = self.temp(n)?;
                        self.put_struct(t, o + 8, c)?;
                        self.m.store(keep, c as u64, 4)?;
                    }
                }
                Wire::Array(e) => {
                    let o = self.m.load(at, 4)? as u32;
                    if o != 0 {
                        let n = self.m.load(o + LEN, 4)? as u32;
                        let x = self.wire(e, &[], wide, false)?;
                        let c = if let Wire::Same(_) = x {
                            o + ITEMS
                        } else {
                            let (one, size) = (self.room(x)?.0, self.clr.types().room(e)?.0);
                            let c = self.temp(n * one)?;
                            for i in 0..n {
                                self.put_wire(x, o + ITEMS + i * size, c + i * one, e)?;
                            }
                            c
                        };
                        self.m.store(keep, c as u64, 4)?;
                    }
                }
                Wire::Builder(wide) => {
                    let o = self.m.load(at, 4)? as u32;
                    if o != 0 {
                        let (s, cap) = self.builder(o)?;
                        let n = (cap + 1) << wide as u32;
                        let c = self.temp(n)?;
                        self.fill(c, 0, n)?;
                        let mut b: Vec<u8> = if wide { s.iter().flat_map(|c| c.to_le_bytes()).collect() } else { text::to_ansi(&String::from_utf16_lossy(&s)) };
                        b.truncate(n as usize - 1);
                        self.m.write_bytes(c, &b)?;
                        let (a, u) = (self.m.load(o + self.clr.sb.0, 4)? as u32, 1 << wide as u32);
                        self.carry(a + ITEMS, 2, s.len() as u32, c, u, b.len() as u32 / u);
                        self.m.store(keep, c as u64, 4)?;
                    }
                }
                w => self.put_wire(w, at, keep, *t)?,
            }
            v.push((keep, p, false));
        }
        // 스택에 놓는다
        let cells: u32 = v.iter().map(|a| if long { 8 } else { a.1.next_multiple_of(4) }).sum();
        let n = if long { cells.max(32) } else { cells };
        let sp = (self.sp() - n) & !15;
        self.c.r[ESP] = sp as u64;
        let mut q = sp;
        for (i, (a, n, real)) in v.into_iter().enumerate() {
            if T::ON {
                self.t.insn(self.body.code, Kind::Move);
            }
            let x = self.ld(a, n)?;
            if long && i < 4 {
                if real {
                    let mut b = [0; 16];
                    b[..8].copy_from_slice(&(if n == 4 { x as u32 as u64 } else { x }).to_le_bytes());
                    self.c.x[i] = b;
                    if T::ON {
                        self.t.reg(true, LOC_X + 16 * i as u32, 8);
                    }
                }
                // 32비트 값은 부호를 늘려 담는다. 손잡이를 -1과 견주는 함수가 있다
                let x = if n == 4 && !real { x as u32 as i32 as i64 as u64 } else { x };
                let g = [ECX, EDX, 8, 9][i];
                self.c.r[g] = x;
                if T::ON {
                    self.t.reg(true, 8 * g as u32, 8);
                }
            } else {
                self.st(q, x, if long { 8 } else { n })?;
            }
            q += if long { 8 } else { n.next_multiple_of(4) };
        }
        self.leave_for(to, r)?;
        Err(Halt::Moved)
    }
    /// 메서드의 i번째 매개 변수에 붙은 MarshalAs
    fn param(&self, asm: u32, row: u32, i: u32) -> Vec<u8> {
        let a = &self.clr.w.asms[asm as usize].m;
        let p = a.span(METHOD, row, 5, PARAM).find(|p| a.get(PARAM, *p, 1) == i);
        p.map_or(vec![], |p| self.marshal(asm, PARAM, p))
    }
    /// StringBuilder의 내용과 담을 수 있는 크기
    fn builder(&mut self, o: u32) -> Go<(Vec<u16>, u32)> {
        let (chars, n) = self.clr.sb;
        let (a, n) = (self.m.load(o + chars, 4)? as u32, self.m.load(o + n, 4)? as u32);
        let cap = if a == 0 { 0 } else { self.m.load(a + LEN, 4)? as u32 };
        let b = if n == 0 { vec![] } else { self.m.read_bytes(a + ITEMS, 2 * n)? };
        Ok((b.chunks(2).map(|c| u16::from_le_bytes([c[0], c[1]])).collect(), cap))
    }
    /// 네이티브에서 돌아왔다(ZhReturn).
    pub fn returned(&mut self) -> Go<()> {
        let fp = self.c.r[EBP] as u32;
        let (_, _, m, flags) = self.head(fp)?;
        self.fp = fp;
        self.pc = 0;
        self.body = self.body_of(m);
        self.c.r[ESP] = fp as u64;
        let me = self.clr.w.methods[m as usize].clone();
        let (lay, end, r) = self.own(m)?;
        let link = self.k.teb + TEB_LINK;
        if flags & RETRY != 0 {
            // DLL의 시작 함수들을 부르고 온 길이다
            let (up, ..) = self.head(fp)?;
            let mut f = up;
            while f != 0 && !self.native(f)? {
                f = self.head(f)?.0;
            }
            self.m.store(link, f as u64, 4)?;
            return self.back(fp, 0);
        }
        let old = self.m.load(fp + r + 16, 4)?;
        self.m.store(link, old, 4)?;
        let a = self.clr.w.meta(me.asm);
        let map = a.m.first(IMPLMAP, 1, Meta::code(8, METHOD, me.row)).map_or(0, |r| a.m.get(IMPLMAP, r, 0));
        if map & 0x40 != 0 {
            let e = self.m.load(self.k.teb + self.k.pick(at::LAST_ERROR), 4)?;
            self.m.store(self.k.teb + super::TEB_ERROR, e, 4)?;
        }
        let wide = map & 6 == 4 || map & 6 == 6;
        // 결과부터 챙긴다. 되옮기다 물건을 만들 수 있다
        let out = fp + r;
        let how = self.param(me.asm, me.row, 0);
        let (ty, w) = (self.clr.w.types[me.ret as usize].clone(), if me.ret == self.clr.w.known.void { Wire::Same(0) } else { self.wire(me.ret, &how, wide, false)? });
        if T::ON {
            self.t.insn(self.body.code, Kind::Move);
            self.t.reg(false, 0, 4);
        }
        let v = if self.k.long { self.c.r[EAX] } else { self.c.r[EAX] & 0xffff_ffff | self.c.r[EDX] << 32 };
        let mut n = 8;
        match w {
            Wire::Same(_) if ty.rep == Rep::R8 || ty.rep == Rep::R4 => {
                let d = if !self.k.long {
                    self.c.fpu.pop()
                } else {
                    let b = u64::from_le_bytes(self.c.x[0][..8].try_into().unwrap());
                    if ty.rep == Rep::R4 { f32::from_bits(b as u32) as f64 } else { f64::from_bits(b) }
                };
                if ty.rep == Rep::R4 {
                    n = 4;
                    self.st(out, (d as f32).to_bits() as u64, 8)?;
                } else {
                    self.st(out, d.to_bits(), 8)?;
                }
            }
            Wire::Same(_) if ty.rep != Rep::Vt => {
                n = self.clr.w.rep_size(ty.rep).max(4);
                let v = convert(if n == 8 { Rep::I8 } else { Rep::I4 }, ty.rep, v);
                if n > 0 {
                    self.st(out, v, 8)?;
                }
            }
            Wire::Same(k) => {
                n = k;
                self.st(out, v, 8)?;
            }
            Wire::Bool(k) => {
                n = 4;
                self.st(out, (convert(Rep::I8, if k == 1 { Rep::U1 } else { Rep::U4 }, v) != 0) as u64, 8)?;
            }
            Wire::Text(wide) => {
                n = 4;
                let s = self.read_native(v as u32, wide, 1 << 20)?;
                self.st(out, s as u64, 8)?;
            }
            Wire::Handle => {
                // 받은 손잡이를 담은 물건을 새로 만든다. 생성자는 부르지 않으므로 "내 것"이라는 표시를 직접 켠다
                n = 4;
                let size = 8 + self.clr.types().t(me.ret).size;
                let o = self.alloc(me.ret, size)?;
                let h = self.clr.w.known.handle;
                let f: Vec<(String, u32)> = self.clr.w.t(h).fields.iter().map(|f| (f.name.clone(), f.off)).collect();
                for (name, off) in f {
                    match name.as_str() {
                        "handle" => self.st(o + 8 + off, v, self.clr.w.ptr)?,
                        "own" => self.st(o + 8 + off, 1, 1)?,
                        _ => {}
                    }
                }
                self.st(out, o as u64, 8)?;
            }
            w => return Err(format!("윈도우 함수가 돌려주는 모양 {w:?}").into()),
        }
        for (i, (off, t, _)) in lay.iter().enumerate() {
            let c = self.m.load(fp + end + 8 * i as u32, 4)? as u32;
            if c == 0 {
                continue;
            }
            let at = self.m.load(fp + off, 4)? as u32;
            let how = self.param(me.asm, me.row, i as u32 + 1);
            if let Shape::Ref(e) = self.clr.w.t(*t).shape {
                match self.wire(e, &how, wide, false)? {
                    Wire::Struct(t) => self.take_struct(t, c, at)?,
                    Wire::Bool(n) => {
                        let v = self.m.load(c, n)?;
                        self.st(at, (v != 0) as u64, 1)?;
                    }
                    Wire::Text(wide) => {
                        let s = self.m.load(c, self.clr.w.ptr)? as u32;
                        let s = self.read_native(s, wide, 1 << 20)?;
                        self.st(at, s as u64, 4)?;
                    }
                    _ => {}
                }
                continue;
            }
            match self.wire(*t, &how, wide, false)? {
                Wire::Class(t) => self.take_struct(t, c, at + 8)?,
                Wire::Array(e) if !matches!(self.wire(e, &[], wide, false)?, Wire::Same(_)) => {
                    let x = self.wire(e, &[], wide, false)?;
                    if let Wire::Struct(t) = x {
                        let (one, size, n) = (self.room(x)?.0, self.clr.w.t(e).size, self.m.load(at + LEN, 4)? as u32);
                        for i in 0..n {
                            self.take_struct(t, c + i * one, at + ITEMS + i * size)?;
                        }
                    }
                }
                Wire::Builder(wide) => {
                    let cap = self.builder(at)?.1;
                    let s = self.read_native(c, wide, cap)?;
                    let v = self.read16(s)?;
                    let (chars, len) = self.clr.sb;
                    let a = self.m.load(at + chars, 4)? as u32;
                    self.copy(a + ITEMS, s + CHARS, 2 * v.len() as u32)?;
                    self.st(at + len, v.len() as u64, 4)?;
                }
                _ => {}
            }
        }
        self.back(out, if me.ret == self.clr.w.known.void { 0 } else { n })
    }
    /// 네이티브를 부르고 있는 틀인가
    fn native(&self, f: u32) -> Go<bool> {
        let m = self.head(f)?.2;
        Ok(m != 0 && self.clr.w.m(m).flags & 0x2000 != 0)
    }

    // ---- 네이티브 → 관리 ----

    /// 네이티브가 부를 수 있는 주소. 같은 대리자는 같은 주소다.
    pub fn thunk(&mut self, d: u32) -> Go<u32> {
        if d == 0 {
            return Ok(0);
        }
        let t = self.type_of(d)?;
        let m = self.clr.types().method_named(t, "Invoke")?;
        self.thunk_for(d, m)
    }
    pub fn thunk_for(&mut self, d: u32, m: Mid) -> Go<u32> {
        let i = match self.clr.thunks.iter().position(|t| *t == (d, m)) {
            Some(i) => i as u32,
            None => {
                Rc::make_mut(&mut self.clr.thunks).push((d, m));
                self.clr.thunks.len() as u32 - 1
            }
        };
        if i >= 4096 {
            return Err(Halt::Raise("Memory", vec![]));
        }
        if self.clr.thunk == 0 {
            self.clr.thunk = self.page(0x10000)?;
        }
        let at = self.clr.thunk + 16 * i;
        let mut b = vec![];
        if self.k.long {
            b.extend([0x41, 0xba]); // mov r10d, 번호; mov eax, ZhCall; jmp rax
            b.extend(i.to_le_bytes());
            b.push(0xb8);
            b.extend(self.slot("ZhCall").to_le_bytes());
            b.extend([0xff, 0xe0]);
        } else {
            b.push(0xb8); // mov eax, 번호; push ZhCall; ret
            b.extend(i.to_le_bytes());
            b.push(0x68);
            b.extend(self.slot("ZhCall").to_le_bytes());
            b.push(0xc3);
        }
        self.m.poke(at, &b);
        Ok(at)
    }
    /// 관리 코드로 들어가는 다리 틀을 놓는다: +16 돌아갈 ESP, +24 EBP, +32 ESI, +40 치울 인자의 크기
    fn bridge(&mut self, pop: u32) -> Go<()> {
        let sp = self.sp();
        let f = (sp & !15) - 64;
        let link = self.m.load(self.k.teb + TEB_LINK, 4)?;
        self.m.store(f, link, 8)?;
        self.m.store(f + 8, (BRIDGE as u64) << 32, 8)?;
        self.m.store(f + 16, sp as u64, 8)?;
        self.m.store(f + 24, self.c.r[EBP], 8)?;
        self.m.store(f + 32, self.c.r[ESI], 8)?;
        self.m.store(f + 40, pop as u64, 8)?;
        self.c.r[ESP] = f as u64;
        self.fp = f;
        self.pc = 0;
        self.body = Rc::new(Body::only(vec![Op { k: K::Fail, x: 0, a: 0, b: 0, c: 0, v: u64::MAX, il: 0 }], 64, vec![]));
        self.c.il = 1;
        Ok(())
    }
    /// 네이티브가 불렀다(ZhCall).
    pub fn called(&mut self) -> Go<()> {
        let i = if self.k.long { self.c.r[10] as u32 } else { self.c.r[EAX] as u32 };
        let (d, m) = self.clr.thunks.get(i as usize).copied().ok_or_else(|| "없는 콜백".to_string())?;
        let me = self.clr.w.methods[m as usize].clone();
        let (mut v, mut at, mut j) = (vec![], self.sp() + 4, 0u32);
        if d != 0 {
            v.push(d as u64);
        }
        for t in &me.params {
            let ty = self.clr.w.types[*t as usize].clone();
            let n = self.clr.types().room(*t)?.0;
            let x = if self.k.long {
                let real = matches!(ty.rep, Rep::R4 | Rep::R8) && j < 4;
                let x = if real { u64::from_le_bytes(self.c.x[j as usize][..8].try_into().unwrap()) } else { self.c.arg64(self.m, j)? };
                j += 1;
                x
            } else {
                let x = if ty.rep == Rep::Vt { at as u64 } else { self.m.load(at, n.max(4))? };
                at += n.max(4).next_multiple_of(4);
                x
            };
            v.push(match ty.rep {
                Rep::Obj if *t == self.clr.w.known.string => self.read_native(x as u32, false, 1 << 20)? as u64,
                Rep::Vt | Rep::R4 | Rep::R8 | Rep::Obj => x,
                r => convert(if n == 8 { Rep::I8 } else { Rep::I4 }, if *t == self.clr.w.known.boolean { Rep::U1 } else { r }, x),
            });
        }
        let pop = if self.k.long { 0 } else { at - self.sp() - 4 };
        self.bridge(pop)?;
        self.push(m, &v, 0)
    }
    /// 프로그램의 시작(_CorExeMain)
    pub fn start(&mut self) -> Go<()> {
        self.bridge(0)?;
        let rt = self.clr.w.known.rt;
        let m = self.clr.types().method_named(rt, "Start")?;
        self.push(m, &[], 0)
    }
    /// 다리 틀로 돌아왔다. 결과를 레지스터에 놓고 네이티브로 나간다.
    pub fn to_caller(&mut self, f: u32, m: Mid, at: u32, n: u32) -> Go<()> {
        let t = self.clr.w.types[self.clr.w.m(m).ret as usize].clone();
        if n > 0 {
            let v = self.ld(at, n.min(8).next_power_of_two())?;
            match t.rep {
                Rep::R4 | Rep::R8 => {
                    let d = if n == 4 { f32::from_bits(v as u32) as f64 } else { f64::from_bits(v) };
                    if self.k.long {
                        self.c.x[0][..8].copy_from_slice(&v.to_le_bytes());
                    } else {
                        self.c.fpu.push(d);
                    }
                }
                _ => {
                    self.c.r[EAX] = if self.k.long { v } else { v & 0xffff_ffff };
                    if n == 8 && !self.k.long {
                        self.c.r[EDX] = v >> 32;
                    }
                    if T::ON {
                        self.t.reg(true, 0, 4);
                    }
                }
            }
        }
        let sp = self.m.load(f + 16, 8)?;
        self.c.r[EBP] = self.m.load(f + 24, 8)?;
        self.c.r[ESI] = self.m.load(f + 32, 8)?;
        let pop = self.m.load(f + 40, 8)?;
        self.c.eip = self.m.load(sp as u32, self.k.cell())? as u32;
        self.c.r[ESP] = sp + self.k.cell() as u64 + pop;
        self.c.il = 0;
        Err(Halt::Moved)
    }
    /// 메서드의 첫 인자 자리. 본체의 함수(icall)가 쓴다.
    pub fn first_arg(&self) -> u32 {
        self.fp + HEAD
    }
}

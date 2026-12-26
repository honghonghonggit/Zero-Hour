//! 폴더에 생긴 일을 알려 달라는 부탁. 편집기와 탐색기 같은 프로그램은 다른 프로그램이 파일을 바꾸면 곧바로 다시 읽으려고 이것을 건다.
//! 파일을 다루는 함수들은 이미 있었던 일을 기록(event)으로 남기므로, 그 길목에서 지켜보는 폴더의 일인지 가려낸다.

use super::pipes::{self, Job};
use super::sched::{self, OBJ, Obj};
use super::state::Handle;
use super::*;
use crate::apis;
use std::rc::Rc;

#[derive(Clone, Debug, PartialEq)]
pub struct Watch {
    /// 소문자, 끝에 \가 없다
    dir: String,
    /// 하위 폴더까지 보는가
    deep: bool,
    mask: u32,
    /// 일이 생기면 켜지는 이벤트
    obj: u32,
    /// 아직 받아 가지 않은 일: 무슨 일인지(1 생김, 2 없어짐, 3 바뀜, 4 옛 이름, 5 새 이름)와 폴더 안에서의 이름
    pub news: Vec<(u32, String)>,
}
/// 받아 가지 않는 프로그램 때문에 끝없이 쌓이지 않게 한다
const MOST: usize = 1000;

fn add(x: &mut Ctx, key: u64, dir: &str, deep: bool, mask: u32) -> u32 {
    let obj = x.k.new_obj(Obj::Event { manual: true, on: false });
    let w = Watch { dir: dir.trim_end_matches('\\').to_lowercase(), deep, mask, obj, news: vec![] };
    Rc::make_mut(&mut x.k.watches).insert(key, w);
    obj
}
impl Ctx<'_> {
    pub fn stir(&mut self, path: &str, act: u32) {
        if self.k.watches.is_empty() {
            return;
        }
        let low = path.to_lowercase();
        let mut on = vec![];
        for w in Rc::make_mut(&mut self.k.watches).values_mut() {
            let Some(rest) = low.strip_prefix(w.dir.as_str()).and_then(|r| r.strip_prefix('\\')) else { continue };
            // 이름이 바뀌는 일(1, 2)과 내용이 바뀌는 일(크기 8, 고친 때 0x10)을 따로 고를 수 있다
            if rest.is_empty() || !w.deep && rest.contains('\\') || w.mask & if act == 3 { 0x1c } else { 3 } == 0 {
                continue;
            }
            let name = path[path.len() - rest.len()..].to_string();
            if w.news.len() < MOST && !(act == 3 && w.news.last().is_some_and(|l| l.0 == 3 && l.1 == name)) {
                w.news.push((act, name));
            }
            on.push(w.obj);
        }
        for o in &on {
            sched::set_event_obj(self, *o, true);
        }
        if !on.is_empty() {
            let _ = pipes::settle(self); // 상대 프로그램의 메모리가 이미 없으면 적을 곳도 없다
        }
    }
    /// 기록에 남은 일이 파일에 생긴 일이면 지켜보는 쪽에 알린다
    pub fn stirred(&mut self, kind: &str, path: &str, detail: &str) {
        match kind {
            "만들기" => self.stir(path, 1),
            "지우기" => self.stir(path, 2),
            "쓰기" => self.stir(path, 3),
            "복사" => self.stir(detail, 1),
            "이름 바꾸기" => {
                self.stir(path, 4);
                self.stir(detail, 5);
            }
            _ => {}
        }
    }
}

/// 처음 거는 것은 이벤트처럼 기다릴 수 있는 손잡이를 준다. 무슨 일인지는 알려 주지 않는다.
fn first<const W: bool>(x: &mut Ctx) -> R {
    let p = x.path::<W>(x.a(0)?)?;
    if !x.k.is_dir(&p) {
        x.err(if x.k.file(&p).is_some() { 267 } else { 2 });
        return Ok(INVALID);
    }
    let (deep, mask) = (x.a(1)? != 0, x.a(2)?);
    if mask == 0 || mask & !0x17f != 0 {
        x.err(87);
        return Ok(INVALID);
    }
    x.k.next_obj += 1; // 열쇠로만 쓰는 번호
    let key = 1 << 32 | x.k.next_obj as u64;
    let obj = add(x, key, &p, deep, mask);
    Ok(x.k.open(Handle::Obj(obj)))
}
fn next(x: &mut Ctx) -> R {
    let Some(o) = x.k.obj_of(x.a(0)?) else { return Ok(x.err(6)) };
    let Some(w) = Rc::make_mut(&mut x.k.watches).values_mut().find(|w| w.obj == o) else { return Ok(x.err(6)) };
    w.news.clear();
    sched::set_event_obj(x, o, false);
    Ok(TRUE)
}
fn close(x: &mut Ctx) -> R {
    let h = x.a(0)?;
    let Some(o) = x.k.obj_of(h) else { return Ok(x.err(6)) };
    Rc::make_mut(&mut x.k.watches).retain(|_, w| w.obj != o);
    x.k.close(h);
    Ok(TRUE)
}
/// 쌓인 일을 약속된 모양으로 담는다: 다음 것까지의 거리, 무슨 일, 이름의 바이트 수, 이름. 다 못 담으면 남긴다.
pub fn take(k: &mut Kernel, key: u64, room: u32) -> Option<Vec<u8>> {
    let w = Rc::make_mut(&mut k.watches).get_mut(&key)?;
    let (mut b, mut last, mut n) = (vec![], None, 0);
    for (act, name) in &w.news {
        let name: Vec<u8> = name.encode_utf16().flat_map(u16::to_le_bytes).collect();
        let at = b.len().next_multiple_of(4);
        if at + 12 + name.len() > room as usize {
            break;
        }
        b.resize(at, 0);
        if let Some(l) = last {
            b[l..l + 4].copy_from_slice(&((at - l) as u32).to_le_bytes());
        }
        last = Some(at);
        b.extend([0, *act, name.len() as u32].iter().flat_map(|v| v.to_le_bytes()));
        b.extend(name);
        n += 1;
    }
    if w.news.is_empty() {
        return None;
    }
    w.news.drain(..if n == 0 { w.news.len() } else { n }); // 하나도 못 담는 그릇이면 0바이트로 "직접 훑어보라"고 답한다
    Some(b)
}
/// 폴더 손잡이에 거는 것. 첫 부탁부터 쌓기 시작하고, 받아 가는 사이에 생긴 일도 잃지 않는다.
fn read(x: &mut Ctx) -> R {
    let (h, buf, len, ret, over) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(5)?, x.a(6)?);
    let Some(Handle::Dir(p)) = x.k.hnd(h).cloned() else { return Ok(x.err(6)) };
    let key = x.k.handles[&h].open as u64;
    let (deep, mask) = (x.a(3)? != 0, x.a(4)?);
    if mask == 0 || x.a(7)? != 0 {
        return Ok(x.err(87)); // 끝나면 부를 함수를 주는 방식은 아직 없다
    }
    let obj = match x.k.watches.get(&key) {
        Some(w) => w.obj,
        None => add(x, key, &p, deep, mask),
    };
    if over != 0 {
        pipes::later(x, h, over, Job::Watch(key, buf, len))?;
        pipes::settle(x)?;
        return Ok(TRUE);
    }
    match take(x.k, key, len) {
        Some(b) => {
            sched::set_event_obj(x, obj, false);
            x.put(buf, &b, Origin::Other)?;
            x.put32(ret, b.len() as u32)?;
            Ok(TRUE)
        }
        None => x.block(vec![OBJ | obj as u64], INVALID),
    }
}

pub const WATCH: &[Api] = apis! { "kernel32.dll";
    FindFirstChangeNotificationA 3 first::<false>;
    FindFirstChangeNotificationW 3 first::<true>;
    FindNextChangeNotification 1 next;
    FindCloseChangeNotification 1 close;
    ReadDirectoryChangesW 8 read;
};

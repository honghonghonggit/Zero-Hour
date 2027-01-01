//! .NET 프로그램. 기계어 대신 중간 언어(IL)로 되어 있어 CPU가 아니라 여기서 돌린다.
//!
//! meta: 파일 속의 표 → types: 형과 메서드 → compile: 돌리기 좋은 모양으로 → run: 돌리기.
//! call은 부르기와 예외, gc는 메모리 정리, native는 윈도우 함수와의 다리, icall은 C#으로 쓸 수 없는 것들이다.
//! 클래스 라이브러리는 우리가 C#으로 만들었다(bcl/). 화면과 파일은 거기서 다시 윈도우 함수를 부르므로, 파일이 망가지는 일은
//! 네이티브 프로그램과 똑같이 시간 막대에 남는다.
pub mod call;
pub mod compile;
pub mod decimal;
pub mod gc;
pub mod icall;
pub mod meta;
pub mod native;
mod normal;
pub mod run;
pub mod tell;
pub mod types;

use crate::apis;
use crate::cpu::{Cpu, Trace, EBP, ESI};
use crate::mem::{self, Mem};
use crate::pe::{self, Image};
use crate::win::{Api, Ctx, Event, Kernel, Origin, Stop, R};
use compile::Body;
use meta::*;
use run::Run;
use std::collections::{BTreeMap, BTreeSet, HashMap};
use std::fmt;
use std::rc::Rc;
use types::*;

const BCL: &[u8] = include_bytes!("../../assets/bcl.dll");
/// 스레드 정보(TEB)의 빈 곳에 두는 것: 네이티브를 부르고 있는 마지막 틀, 스레드마다 따로인 필드들, 마지막 오류, Thread 물건
pub const TEB_LINK: u32 = 0x120;
pub const TEB_LOCALS: u32 = 0x124;
pub const TEB_ERROR: u32 = 0x128;
pub const LOCALS: u32 = 0x2000;
/// 정적 필드의 자리
const ARENA: u32 = 0x10_0000;

/// 부르는 메서드를 하나씩 찍을까. 만드는 동안 들여다보는 용도이고 결과에는 아무 영향이 없다(ZH_IL).
pub static LOG: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);

/// 모니터(lock) 하나
#[derive(Clone, Debug, Default)]
pub struct Lock {
    /// 쥔 스레드와 겹쳐 쥔 횟수
    pub owner: u32,
    pub depth: u32,
    /// 쥐려고 줄 선 스레드와 신호(Monitor.Wait)를 기다리는 스레드의 이벤트 손잡이, 온 순서대로
    pub queue: Vec<u32>,
    pub rest: Vec<u32>,
}

/// 프로그램 하나의 .NET 상태. 저장점마다 복사되므로 큰 것은 모두 나눠 갖는다.
#[derive(Clone)]
pub struct Clr {
    pub w: Rc<Types>,
    pub heap: gc::Heap,
    /// 코드에 적힌 글자: (어셈블리, 자리) → 물건
    pub strs: Rc<HashMap<(u32, u32), u32>>,
    pub pool: Rc<HashMap<Vec<u16>, u32>>,
    /// GCHandle: 종류(0 약함, 1 되살아나도 따라감, 2 보통, 3 고정, 255 빈칸)와 물건
    pub handles: Rc<Vec<(u8, u32)>>,
    pub thunks: Rc<Vec<(u32, Mid)>>,
    pub thunk: u32,
    pub entries: Rc<HashMap<Mid, u32>>,
    pub locks: Rc<BTreeMap<u32, Lock>>,
    /// 마무리(finalizer)가 있는 물건, 죽어서 마무리를 기다리는 물건
    pub finals: Rc<Vec<u32>>,
    pub dying: Rc<Vec<u32>>,
    pub burying: bool,
    /// 이미 "못함"이라고 적은 것
    pub lacked: Rc<BTreeSet<String>>,
    pub hash: u32,
    /// 자주 만지는 필드의 자리: 예외의 지나온 길, 대리자의 세 칸, StringBuilder의 글자와 길이
    pub trace_at: u32,
    pub del: (u32, u32, u32),
    pub sb: (u32, u32),
}
/// 되감기가 같은지 볼 때 쓴다. 표는 크기만 본다. 내용은 메모리에 비친다.
impl fmt::Debug for Clr {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        let h = &self.heap;
        write!(f, "clr {} {} {} {} {} {} {} {} {:?} {:?} {:?} {:?} {} {}", self.w.types.len(), self.w.methods.len(), self.w.arena, h.since, h.live, h.runs, self.strs.len(), self.pool.len(), self.handles, self.locks, self.finals, self.dying, self.burying, self.hash)
    }
}
impl PartialEq for Clr {
    fn eq(&self, o: &Clr) -> bool {
        format!("{self:?}") == format!("{o:?}")
    }
}

impl Clr {
    /// 형 표를 고칠 수 있게 꺼낸다. 저장점과 나눠 갖고 있으면 여기서 갈라진다.
    pub fn types(&mut self) -> &mut Types {
        Rc::make_mut(&mut self.w)
    }
    pub fn set_ready(&mut self, t: Tid, v: u32) {
        let r = &mut self.types().ready;
        if r.len() <= t as usize {
            r.resize(t as usize + 1, 0);
        }
        r[t as usize] = v;
    }
}

/// 어셈블리 하나를 가짜 PC에 올리고 표를 읽는다.
fn attach(m: &mut Mem, k: &mut Kernel, b: Rc<Vec<u8>>, path: &str, base: Option<u32>) -> Result<Asm, String> {
    let meta = Meta::parse(b.clone())?;
    let base = match base {
        Some(a) => a,
        None => {
            let d = Image::parse(&b)?.load(m, path)?;
            let a = d.base;
            Rc::make_mut(&mut k.modules).push(d);
            pe::list(m, k)?;
            a
        }
    };
    Ok(Asm { m: meta, base, path: path.into() })
}
/// from번부터의 어셈블리가 가리키는 DLL을 프로그램 곁에서 찾아 미리 다 올린다. 진짜는 처음 쓸 때 올리지만 보이는 차이는 없다.
/// 실행 중에 Assembly.Load로 올린 것(플러그인 등)도 제 곁의 DLL을 찾아야 해서 거기서도 부른다
fn beside(m: &mut Mem, k: &mut Kernel, w: &mut Types, from: usize) {
    let mut i = from;
    while i < w.asms.len() {
        let a = w.asms[i].clone();
        for r in 1..=a.m.rows(ASSEMBLYREF) {
            let n = a.m.str(ASSEMBLYREF, r, 6);
            if n == "mscorlib" || w.asms.iter().any(|x| x.m.name == n) {
                continue;
            }
            for p in [crate::win::parent(&k.exe), crate::win::parent(&a.path)].iter().flat_map(|d| [format!("{d}\\{n}.dll"), format!("{d}\\{n}.exe")]) {
                let Some(b) = k.file(&p).map(|f| f.data.clone()) else { continue };
                if let Ok(x) = attach(m, k, b, &p, None) {
                    w.asms.push(Rc::new(x));
                }
                break;
            }
        }
        i += 1;
    }
}
/// 프로그램이 시작할 때 한 번: 우리 라이브러리와 프로그램, 프로그램 곁에 있는 어셈블리를 올린다.
fn boot(m: &mut Mem, k: &mut Kernel) -> Result<Clr, String> {
    let mut w = Types::default();
    w.ptr = k.cell();
    w.asms.push(Rc::new(attach(m, k, Rc::new(BCL.to_vec()), "C:\\Windows\\Microsoft.NET\\Framework\\v4.0.30319\\mscorlib.dll", None)?));
    let exe = k.exe.clone();
    let b = k.file(&exe).map(|f| f.data.clone()).ok_or("실행 파일이 사라졌어요")?;
    let base = k.modules[0].base;
    w.asms.push(Rc::new(attach(m, k, b, &exe, Some(base))?));
    beside(m, k, &mut w, 1);
    w.arena = m.find_free(0x0900_0000, ARENA).ok_or("메모리가 모자라요")?;
    w.arena_end = w.arena + ARENA;
    m.map(w.arena, ARENA, mem::R | mem::W);
    Rc::make_mut(&mut k.blocks).insert(w.arena, ARENA);
    w.start()?;
    let n = w.known;
    let mut at = |t: Tid, f: &str| -> Result<u32, String> {
        w.lay(t)?;
        w.t(t).fields.iter().find(|x| x.name == f).map(|x| x.off + 8).ok_or(format!("기본 라이브러리에 {f} 칸이 없음"))
    };
    let trace_at = at(n.exception, "_trace")?;
    let del = (at(n.delegate, "_target")?, at(n.delegate, "_method")?, at(n.delegate, "_list")?);
    let sb = (at(n.builder, "_chars")?, at(n.builder, "_length")?);
    Ok(Clr { w: Rc::new(w), heap: Default::default(), strs: Rc::default(), pool: Rc::default(), handles: Rc::default(), thunks: Rc::default(), thunk: 0, entries: Rc::default(), locks: Rc::default(), finals: Rc::default(), dying: Rc::default(), burying: false, lacked: Rc::default(), hash: 0, trace_at, del, sb })
}

/// CPU가 관리 코드에 있는 동안 돌린다. 돌린 만큼 n이 늘어난다.
pub fn run<T: Trace>(c: &mut Cpu, m: &mut Mem, k: &mut Kernel, n: &mut u64, lim: u64, t: &mut T) -> (Result<(), Stop>, Vec<Event>) {
    let clr = match k.clr.take() {
        Some(c) => c,
        None => match boot(m, k) {
            Ok(c) => Box::new(c),
            Err(e) => return (Err(Stop::Crash(e)), vec![]),
        },
    };
    let mut r = Run { c, m, k, t, clr, n: *n, fp: 0, pc: 0, body: Rc::new(Body::only(vec![], 0, vec![])), events: vec![], outs: vec![], born: Origin::Other };
    let mode = r.c.il;
    let mut v = Ok(());
    if mode == 1 {
        (r.fp, r.pc) = (r.c.r[EBP] as u32, r.c.r[ESI] as usize);
        match r.head(r.fp) {
            Ok(h) => r.body = r.body_of(h.2),
            Err(_) => v = Err(Stop::Crash("스택이 망가졌어요".into())),
        }
    } else {
        // 네이티브와 관리 코드 사이를 건너는 것도 한 걸음이다
        if T::ON {
            r.t.tick(r.n);
        }
        r.c.il = 1;
        let x = match mode {
            2 => r.returned(),
            3 => r.called(),
            _ => r.start(),
        };
        if let Err(h) = x {
            v = r.halt(h);
        }
        r.n += 1;
    }
    if v.is_ok() {
        v = r.go(lim);
    }
    if r.c.il == 1 {
        r.sync();
    }
    *n = r.n;
    let Run { events, k, clr, .. } = r;
    k.clr = Some(clr);
    (v, events)
}

fn jump(x: &mut Ctx, how: u8) -> R {
    x.c.il = how;
    Err(Stop::Jump)
}
/// 이름은 진짜 DLL의 것을 쓰지 않는다. 보통 프로그램은 mscoree.dll이 올라와 있는지로 .NET 안인지를 가린다.
pub const MSCOREE: &[Api] = apis! {"zh-clr";
    _CorExeMain 0 |x| jump(x, 4);
    ZhReturn 0 |x| jump(x, 2);
    ZhCall 0 |x| jump(x, 3);
};

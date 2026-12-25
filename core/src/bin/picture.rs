//! 그림 파일을 풀어 크기와 점들(R, G, B, A 순서의 바이트)을 내보낸다. 다른 읽기 프로그램과 대조할 때 쓴다.
//!   picture 그림 결과파일
fn main() {
    let a: Vec<String> = std::env::args().collect();
    match zero_hour::image::decode(&std::fs::read(&a[1]).unwrap()) {
        Some(p) => {
            println!("{} {} {:?}", p.w, p.h, p.kind);
            std::fs::write(&a[2], p.px.iter().flat_map(|c| [(c >> 16) as u8, (c >> 8) as u8, *c as u8, (c >> 24) as u8]).collect::<Vec<u8>>()).unwrap();
        }
        None => println!("못 읽음"),
    }
}

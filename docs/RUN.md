# 실행 방법

## Windows에서 화면 열기
Node.js 22 이상만 있으면 된다. 본체(zero_hour.wasm)와 견본은 미리 만들어 넣어 두었다.
```
cd C:\포트폴리오\Zero-Hour\web
npm install
npm run dev
```
나온 주소(보통 http://localhost:5173)를 연다.

html 파일 하나로 묶기(설치 없이 더블클릭으로 열림):
```
cd C:\포트폴리오\Zero-Hour\web
npm run single
```
`web\dist-single\Zero-Hour.html`이 생긴다.

백신이 `web\public\samples`의 견본을 의심할 수 있다. 파일을 잠그는 흉내를 내는 프로그램이기 때문이다.

## 본체와 견본 다시 만들기, 채점 (Linux)
```
sudo apt install gcc-mingw-w64-i686 gcc-multilib wine wine32
rustup target add wasm32-unknown-unknown
scripts/build.sh        # 본체와 견본을 web/public에 넣는다
score/all.sh            # 전체 채점, 약 3분. docs/RESULTS.md를 다시 만든다
```
화면을 브라우저로 눌러 보는 시험(playwright 필요):
```
cd web && npm run build && npx vite preview --port 4173
node score/web.cjs      # 다른 터미널, 저장소 맨 위에서
```

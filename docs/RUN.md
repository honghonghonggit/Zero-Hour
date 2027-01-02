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
python3 -m pip install pillow cryptography   # 그림 읽기와 암호 채점용
sudo apt install gcc-mingw-w64-x86-64 g++-mingw-w64-x86-64 wine64 zstd gcc-mingw-w64-i686 mingw-w64-tools g++-mingw-w64-i686 gcc-multilib wine wine32 xvfb p7zip-full libgl1:i386 pulseaudio upx-ucl
rustup target add wasm32-unknown-unknown
guest/build.sh          # 가짜 PC 속 DLL(guest/를 고쳤을 때만)
scripts/build.sh        # 본체와 견본을 web/public에 넣는다
python3 score/apps/fetch.py /tmp/apps   # 채점에 쓰는 공개 프로그램 받기(약 350MB, 7z 필요). 없으면 그 채점만 건너뛴다
python3 -I score/apps/fetch64.py /tmp/apps64   # 64비트 공개 프로그램
python3 score/gui/fetch.py score/gui/wild-a.txt /tmp/wild   # 처음 보는 프로그램 묶음. b와 c도 같은 방법으로 받는다
python3 score/gui/fetch.py score/gui/wild64-a.txt /tmp/wild64   # 64비트 창 프로그램 묶음. b와 c도 같다
score/x64.sh            # 64비트만 채점. all.sh에도 들어 있다
score/all.sh            # 전체 채점. docs/RESULTS.md를 다시 만든다
```
.NET(6단계). C# 컴파일러는 dotnet SDK에 든 것을 쓰고, 정답은 mono가 낸다.
```
sudo apt install dotnet-sdk-8.0 mono-devel
sudo locale-gen en_US.UTF-8   # mono가 한글을 화면에 찍게 한다
python3 bcl/build.py    # C#으로 쓴 기본 기능을 core/assets/bcl.dll로 묶는다(bcl/를 고쳤을 때만)
python3 bcl/missing.py  # 진짜 .NET의 표와 견주어 빠진 것 찾기
python3 score/culprit-net.py   # .NET의 원본 파일, 판정, 열쇠, 함수 이름을 맞히는지 채점(6분쯤)
python3 score/probe.py  # 분석 중인지 확인한 것을 알아채는지 채점(30초쯤)
python3 score/twice.py  # 답을 바꿔 다시 돌려 얌전한 척을 알아보는지 채점(1분쯤)
score/clr.sh            # .NET만 채점. all.sh에도 들어 있다
python3 -I score/clr/apps/fetch.py /tmp/net2          # 공개 .NET 프로그램 받기
python3 -I score/clr/apps/run.py /tmp/net2            # 공개 프로그램 채점. --save clr-apps로 결과를 적는다
python3 -I score/clr/apps/run.py /tmp/net2 --held     # 보지 않는 묶음. 합계만 나온다
python3 -I score/clr/gui/fetch.py /tmp/netgui/x       # 공개 .NET 창 프로그램 받기
NETGUI_OUT=/tmp/netgui/o python3 -I score/clr/gui/run.py /tmp/netgui/x   # 창 프로그램 채점. --held와 --save는 위와 같다
python3 -I score/vba.py own              # 매크로 실행기를 직접 만든 시험으로 채점(몇 초)
python3 -I score/vba.py lo /tmp/vb/libreoffice-24.2.7.2   # 리브레오피스의 VBA 시험으로. 받는 법은 아래
/usr/bin/python3 score/vba.py office     # 직접 만든 시험을 리브레오피스의 답과 한 줄씩 견주기(soffice, python3-uno가 있어야 한다)
/tmp/vb/venv/bin/python -I score/vba.py files /tmp/vb/poi   # 꺼낸 매크로를 olevba와 견주고 엑셀 파일을 가짜 PC에서 열어 보기(oletools가 깔린 파이썬으로)
/tmp/vb/venv/bin/python -I score/cells.py /tmp/vb/poi all   # 엑셀 칸과 계산식(1분쯤). openpyxl과 xlrd가 깔린 파이썬으로
python3 -I score/cells.py /tmp/vb/poi window core/target/release/zh 6   # 여섯 개마다 하나를 가짜 PC의 엑셀 창으로 열어 보기
python3 samples/macro/quote.py web/public/samples/quote.xlsm   # 엑셀 견본 만들기(scripts/build.sh가 부른다)
python3 samples/macro/pack.py 시험.xlsm ThisWorkbook.cls Module1.bas   # 글로 쓴 매크로를 엑셀 파일로 묶기
python3 score/js.py host                 # 스크립트가 쓰는 윈도우 기능(몇 초)
python3 score/culprit-js.py              # 스크립트의 범인 찾기 채점(8분쯤)
python3 -I score/js.py /tmp/t262          # 자바스크립트 실행기를 공개 언어 시험으로 채점(20초쯤). 받는 법은 아래
python3 -I score/js.py /tmp/t262 seen 글자 # 보면서 고치는 반만, 이름에 글자가 든 것만
python3 -I score/js.py /tmp/t262 pc 50    # 50개마다 하나씩 뽑아 가짜 PC 안에서 돌린 결과가 같은지 보기(1~2분)
python3 score/clr/run.py text file   # 이름을 골라 돌리기
python3 scripts/unicode.py           # 글자 표(core/assets/unicode.bin, normal.bin) 다시 만들기
```
`bcl/Cultures.cs`는 `bcl/tool/Cultures.cs`를 컴파일해 mono로 돌린 출력이다.

자바스크립트 공개 언어 시험은 우분투 꾸러미의 소스에 든 것을 쓴다. 저장소에는 싣지 않는다.
```
mkdir -p /tmp/t262/src && cd /tmp/t262
B=http://archive.ubuntu.com/ubuntu/pool   # main에 없으면 universe에 있다
curl -fO $B/main/m/mozjs52/mozjs52_52.9.1.orig.tar.xz || curl -fO $B/universe/m/mozjs52/mozjs52_52.9.1.orig.tar.xz
curl -fO $B/main/m/mozjs68/mozjs68_68.6.0.orig.tar.xz || curl -fO $B/universe/m/mozjs68/mozjs68_68.6.0.orig.tar.xz
sha256sum *.xz   # 52: f9324a6724233ab15f10381fe13e635e89d725ef1e78025a0a7d36c58a84a0f9, 68: 7071e42b5bceba3c9e66c90452f672ce67cd4356260cd226b88caa6893c8a9dc
tar xf mozjs52_52.9.1.orig.tar.xz -C src mozjs-52.9.1/js/src/tests
tar xf mozjs68_68.6.0.orig.tar.xz -C src firefox-68.6.0/js/src/tests
```

화면을 브라우저로 눌러 보는 시험(playwright 필요):
```
cd web && npm run build && npx vite preview --port 4173
node score/web.cjs      # 다른 터미널, 저장소 맨 위에서
```

프로그램 하나를 자세히 볼 때(core에서 `cargo build --release` 뒤):
```
core/target/release/zh events a.exe              # 한 일 목록. a.js를 주면 자바스크립트 실행기로 돌린다
core/target/release/zh trace a.exe               # 부른 윈도우 함수 전부
core/target/release/zh gui a.exe 각본.txt 그림   # 창을 각본대로 누르고 화면 찍기
ZH_NET=1 core/target/release/zh events a.exe     # 가짜 인터넷을 이어서 돌리기
core/target/release/whatif a.exe 40              # 40개 순간에서 막아 보기
core/target/release/twice a.exe                  # 답을 바꿔 다시 돌려 얌전한 척했는지 견주기
```
안 본 문제는 `score/apps/run.py 폴더 --held`, `score/gui/run.py 폴더/x 결과.json --held`, `score/gui/run.py /tmp/wild 결과.json --from score/gui/wild-b.txt --blind`로 재고, 합계만 본다.

## 매크로 시험 받기
```
mkdir -p /tmp/vb/poi && cd /tmp/vb
curl -LO http://archive.ubuntu.com/ubuntu/pool/main/libr/libreoffice/libreoffice_24.2.7.orig.tar.xz   # sha256 f5e9b12cedea211d60fb7cce21bed80483c43321d81977dc76e01fedca4310e5
tar xf libreoffice_24.2.7.orig.tar.xz --wildcards '*/basic/qa/*'
curl -LO https://archive.apache.org/dist/poi/release/src/poi-src-5.2.5-20231118.tgz   # sha256 7e85dc8b90260db05033f51c617e4e25e55ef5d6adc6c02bc7126951b71148c6
tar xf poi-src-5.2.5-20231118.tgz -C poi --wildcards '*/test-data/*'
python3 -m venv venv && venv/bin/python -m pip install oletools
```

// 명령 프롬프트. Wine의 cmd가 진짜 윈도우와 다르게 푸는 것들(&&와 ||를 섞기, 묶음을 통로나 파일로 보내기, 묶음 밖의 닫는 괄호)은 비교에서 뺐다.
// 글과 기호, 변수, 파일 다루기, 배치 파일이 같은 글을 내놓는지 본다.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void sh(const char *c) { printf("> %s\n", c); fflush(stdout); int r = system(c); printf("= %d\n", r); fflush(stdout); }
static void bat(const char *name, const char *text) { FILE *f = fopen(name, "wb"); for (; *text; text++) { if (*text == '\n') fputc('\r', f); fputc(*text, f); } fclose(f); }
int main(void) {
  sh("echo hello & echo world"); sh("echo one&& echo two"); sh("exit 5"); sh("echo a^&b \"c & d\""); sh("echo x>two.txt& echo y>>two.txt"); sh("type two.txt"); sh("echo more>>two.txt"); sh("type two.txt | find \"more\""); sh("find \"nothing\" < two.txt"); 
  sh("if exist two.txt (echo yes) else echo no"); sh("if not exist none.txt echo absent"); sh("if /i ABC==abc echo same"); sh("if 5 gtr 12 (echo bad) else echo good");
  sh("set ZH=abcdef&& call echo %ZH%"); sh("mkdir a\\b\\c && if exist a\\b\\c echo made"); sh("copy two.txt a\\b\\x.txt >nul && type a\\b\\x.txt"); sh("ren a\\b\\x.txt y.dat && dir /b a\\b"); sh("move a\\b\\y.dat z.dat >nul && dir /b *.dat"); sh("del z.dat && if not exist z.dat echo gone"); sh("rd /s /q a && if not exist a echo gone2");
  sh("for %i in (1 2 3) do @echo item %i"); sh("for /l %i in (2,3,11) do @echo n%i"); sh("for %f in (*.txt) do @echo %~nf + %~xf"); sh("for /f \"tokens=1,2 delims=,\" %a in (\"x,y,z\") do @echo %b %a"); sh("for /f %a in ('echo inner') do @echo got %a");
  bat("t.bat", "@echo off\nsetlocal\nset /a n=3*9-7%%4\necho n=%n%\necho %1 %~2 %3\nset s=Hello World\necho %s:~0,5%-%s:~-5%-%s:World=There%\n:loop\nif %n% leq 21 goto done\nset /a n-=1\ngoto loop\n:done\necho n=%n%\ncall :sub one two\necho back %errorlevel%\nif defined s echo has s\nfor %%i in (a b) do (\n  echo in %%i\n  if %%i==a (echo is a) else (\n    echo not a\n  )\n)\nshift\necho [%1]\nexit /b 9\n:sub\necho sub %1 %2 %*\nexit /b 4\n");
  sh("t.bat first \"second one\" third"); bat("u.bat", "@echo off\ncall t.bat q\necho end\nexit /b 6\n"); sh("u.bat"); bat("v.bat", "@echo off\nsetlocal enabledelayedexpansion\nset n=0\nfor %%i in (5 6 7) do (\n  set /a n+=%%i\n  echo !n!\n)\necho %~nx0\ncd ..\n"); sh("v.bat");
  bat("w.bat", "@echo off\necho bye\ndel \"%~f0\"\n"); sh("w.bat 2>nul"); sh("if not exist w.bat echo self deleted"); sh("copy /b two.txt+two.txt four.txt >nul & find /c \"x\" four.txt >nul && echo ok& exit 0"); sh("reg add HKCU\\Software\\ZhCmd /v One /d value /f >nul && reg query HKCU\\Software\\ZhCmd /v One"); sh("reg delete HKCU\\Software\\ZhCmd /f >nul && echo removed"); sh("attrib +r two.txt && del two.txt 2>nul & if exist two.txt echo kept& exit 0"); sh("attrib -r two.txt && del two.txt & if not exist two.txt echo dropped");
  return 0;
}

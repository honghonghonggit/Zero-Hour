// 스크립트가 쓰는 윈도우 기능의 시험. Wine의 cscript와 가짜 PC에서 똑같이 돌려 출력을 견준다(score/js.py host).
// C:\Zero-Hour\Temp 아래만 건드린다
var out = 0;
function p(name, f) { var r; try { r = f(); } catch (e) { r = 'ERR ' + (e.number >>> 0).toString(16); } if (r instanceof Date) r = 'date'; WScript.Echo(name + ': ' + r); }
var fso = new ActiveXObject('Scripting.FileSystemObject'), sh = WScript.CreateObject('WScript.Shell');
var D = 'C:\\Zero-Hour\\Temp\\hosttest';
if (fso.FolderExists(D)) fso.DeleteFolder(D, true);
function list(c) { var r = [], e = new Enumerator(c); for (; !e.atEnd(); e.moveNext()) r.push(e.item().Name); return r.sort().join('|'); }

// 이름 다루기
p('build', function () { return [fso.BuildPath('a', 'b'), fso.BuildPath('a\\', 'b'), fso.BuildPath('c:', 'b'), fso.BuildPath('', 'b'), fso.BuildPath('a', '')].join('|'); });
var names = ['C:\\a\\b.txt', 'C:\\a\\b.tar.gz', 'C:\\a\\', 'C:\\', 'a', 'a\\b', '', '.x', 'C:\\a.b\\c'];
for (var i = 0; i < names.length; i++) (function (n) {
  p('name ' + n, function () { return [fso.GetFileName(n), fso.GetBaseName(n), fso.GetExtensionName(n), fso.GetParentFolderName(n), fso.GetDriveName(n)].join('|'); });
})(names[i]);
p('full', function () { return fso.GetAbsolutePathName('C:\\x\\..\\y\\.\\z'); });
p('temp', function () { return /^rad[0-9A-F]{5}\.tmp$/.test(fso.GetTempName()); });

// 폴더와 파일
p('mkdir', function () { return fso.CreateFolder(D).Name; });
p('mkdir again', function () { fso.CreateFolder(D); });
p('mkdir deep', function () { fso.CreateFolder(D + '\\no\\way'); });
p('create', function () { var t = fso.CreateTextFile(D + '\\a.txt', true); t.Write('one'); t.WriteLine(' two'); t.WriteBlankLines(2); t.WriteLine(3.5); t.Write('end'); t.Close(); return fso.FileExists(D + '\\a.txt'); });
p('create no over', function () { fso.CreateTextFile(D + '\\a.txt', false); });
p('size', function () { return fso.GetFile(D + '\\a.txt').Size; });
p('size case', function () { return fso.getfile(D + '\\a.txt').size; });
p('read', function () { var t = fso.OpenTextFile(D + '\\a.txt', 1), r = []; while (!t.AtEndOfStream) { r.push(t.Line + ':' + t.ReadLine()); } t.Close(); return r.join('|'); });
p('readn', function () { var t = fso.OpenTextFile(D + '\\a.txt'), r = [t.Read(2), t.Column, t.AtEndOfLine, t.Skip(1), t.Read(4), t.AtEndOfLine, t.SkipLine(), t.Line]; r.push(t.ReadAll().length, t.AtEndOfStream); return r.join('|'); });
p('read past', function () { var t = fso.OpenTextFile(D + '\\a.txt'); t.ReadAll(); t.ReadLine(); });
p('append', function () { var t = fso.OpenTextFile(D + '\\a.txt', 8); t.Write('!'); t.Close(); return fso.OpenTextFile(D + '\\a.txt').ReadAll().length; });
p('open none', function () { fso.OpenTextFile(D + '\\none.txt'); });
p('open make', function () { var t = fso.OpenTextFile(D + '\\b.txt', 2, true); t.Write('x'); t.Close(); return fso.GetFile(D + '\\b.txt').Size; });
p('unicode', function () { var t = fso.CreateTextFile(D + '\\u.txt', true, true); t.Write('가a'); t.Close(); var s = fso.OpenTextFile(D + '\\u.txt', 1, false, -1).ReadAll(); return fso.GetFile(D + '\\u.txt').Size + ' ' + s.length + ' ' + s.charCodeAt(0); });
p('unicode auto', function () { return fso.OpenTextFile(D + '\\u.txt', 1, false, -2).ReadAll().charCodeAt(0); });
p('write mode', function () { var t = fso.OpenTextFile(D + '\\b.txt', 1); t.Write('x'); });
p('wrong mode', function () { fso.OpenTextFile(D + '\\b.txt', 3); });
p('closed', function () { var t = fso.OpenTextFile(D + '\\b.txt'); t.Close(); t.ReadAll(); });
p('copy', function () { fso.CopyFile(D + '\\a.txt', D + '\\c.txt'); return fso.GetFile(D + '\\c.txt').Size; });
p('copy no over', function () { fso.CopyFile(D + '\\a.txt', D + '\\c.txt', false); });
p('copy none', function () { fso.CopyFile(D + '\\zz.txt', D + '\\c.txt'); });
p('copy into', function () { fso.CreateFolder(D + '\\sub'); fso.CopyFile(D + '\\*.txt', D + '\\sub\\'); return list(fso.GetFolder(D + '\\sub').Files); });
p('move', function () { fso.MoveFile(D + '\\c.txt', D + '\\d.txt'); return fso.FileExists(D + '\\c.txt') + '|' + fso.FileExists(D + '\\d.txt'); });
p('move over', function () { fso.MoveFile(D + '\\a.txt', D + '\\d.txt'); });
p('files', function () { var f = fso.GetFolder(D); return f.Files.Count + ' ' + list(f.Files) + ' / ' + f.SubFolders.Count + ' ' + list(f.SubFolders); });
p('file props', function () { var f = fso.GetFile(D + '\\a.txt'); return [f.Name, f.Path, f.ParentFolder.Name, f.Drive.DriveLetter, f.Attributes & 1, String(f)].join('|'); });
p('file date', function () { return new Date(fso.GetFile(D + '\\a.txt').DateLastModified).getFullYear() > 2000; });
p('rename', function () { var f = fso.GetFile(D + '\\d.txt'); f.Name = 'e.txt'; return f.Path + fso.FileExists(D + '\\d.txt'); });
p('attr', function () { var f = fso.GetFile(D + '\\b.txt'); f.Attributes = 1; var r = f.Attributes & 7; f.Attributes = 0; return r + '|' + (f.Attributes & 7); });
p('file copy', function () { fso.GetFile(D + '\\b.txt').Copy(D + '\\sub\\bb.txt'); return fso.FileExists(D + '\\sub\\bb.txt'); });
p('copy folder', function () { fso.CopyFolder(D + '\\sub', D + '\\sub2'); return list(fso.GetFolder(D + '\\sub2').Files); });
p('move folder', function () { fso.MoveFolder(D + '\\sub2', D + '\\sub3'); return fso.FolderExists(D + '\\sub2') + '|' + fso.FolderExists(D + '\\sub3'); });
p('root', function () { return fso.GetFolder('C:\\').IsRootFolder + '|' + fso.GetFolder(D).IsRootFolder; });
p('get none', function () { fso.GetFile(D + '\\none'); });
p('folder none', function () { fso.GetFolder(D + '\\none'); });
p('delete', function () { fso.DeleteFile(D + '\\sub3\\*.txt'); return fso.GetFolder(D + '\\sub3').Files.Count; });
p('delete none', function () { fso.DeleteFile(D + '\\none'); });
p('delete folder none', function () { fso.DeleteFolder(D + '\\none'); });
p('folder file', function () { var t = fso.GetFolder(D).CreateTextFile('in.txt'); t.Write('abc'); t.Close(); return fso.GetFile(D + '\\in.txt').Size; });
p('drive', function () { var d = fso.GetDrive('C:'); return [d.DriveLetter, d.Path, d.DriveType, d.IsReady, d.FreeSpace > 0, fso.DriveExists('C:'), fso.DriveExists('Q:')].join('|'); });
p('args few', function () { fso.CopyFile('x'); });
p('no member', function () { fso.Nothing(); });
p('special', function () { return [fso.GetSpecialFolder(0), fso.GetSpecialFolder(1)].join('|').toLowerCase(); });

// 사전
p('dict', function () {
  var d = new ActiveXObject('Scripting.Dictionary'), r = []; d.Add('a', 1); d.Add('B', 'two'); d('c') = 3; d.Item('a') = 5; d.Add(1, 'num'); d.Add('1', 'str');
  r.push(d.Count, d('a'), d.Item('B'), d.Exists('b'), d.Exists('B'), d(1), d('1'), new VBArray(d.Keys()).toArray().join(','), new VBArray(d.Items()).toArray().join(',')); d.Remove('B'); r.push(d.Count); for (var e = new Enumerator(d); !e.atEnd(); e.moveNext()) r.push(e.item()); d.RemoveAll(); r.push(d.Count); return r.join('|');
});
p('dict dup', function () { var d = new ActiveXObject('Scripting.Dictionary'); d.Add('a', 1); d.Add('a', 2); });
p('dict none', function () { var d = new ActiveXObject('Scripting.Dictionary'); d.Remove('zz'); });
p('dict read makes', function () { var d = new ActiveXObject('Scripting.Dictionary'); var v = d('q'); return v + '|' + d.Count; });
p('dict fold', function () { var d = new ActiveXObject('Scripting.Dictionary'); d.CompareMode = 1; d.Add('Key', 1); return d.Exists('KEY') + '|' + d.CompareMode; });
p('dict key', function () { var d = new ActiveXObject('Scripting.Dictionary'); d.Add('a', 1); d.Key('a') = 'z'; return d.Exists('a') + '|' + d('z'); });
p('dict plus', function () { var d = new ActiveXObject('Scripting.Dictionary'); d('n') = 1; d('n') += 4; return d('n'); });

// 셸
p('expand', function () { return sh.ExpandEnvironmentStrings('%SystemRoot%|%nope%').toLowerCase(); });
p('env', function () { var e = sh.Environment('Process'); e('ZHT') = 'v1'; var r = e('ZHT') + sh.ExpandEnvironmentStrings('%ZHT%'); e.Remove('ZHT'); return r + '[' + e('ZHT') + ']'; });
p('reg', function () { var k = 'HKCU\\Software\\ZeroHourTest\\'; sh.RegWrite(k + 's', 'text'); sh.RegWrite(k + 'd', 42, 'REG_DWORD'); sh.RegWrite(k, 'def'); var r = [sh.RegRead(k + 's'), sh.RegRead(k + 'd') + 1, sh.RegRead(k)]; sh.RegDelete(k + 's'); try { sh.RegRead(k + 's'); } catch (e) { r.push((e.number >>> 0).toString(16)); } sh.RegDelete(k); return r.join('|'); });
p('run', function () { return sh.Run('cmd /c exit 7', 0, true); });
p('run file', function () { sh.Run('cmd /c echo hi> ' + D + '\\run.txt', 0, true); return fso.OpenTextFile(D + '\\run.txt').ReadAll().replace(/\s+$/, ''); });
p('run none', function () { sh.Run('no-such-program-zh.exe', 0, true); });
p('cwd', function () { sh.CurrentDirectory = D; return sh.CurrentDirectory + '|' + fso.GetAbsolutePathName('x.y'); });
p('exec', function () { var x = sh.Exec('cmd /c echo out& echo second& exit 3'), s = x.StdOut.ReadAll(); while (!x.Status) WScript.Sleep(10); return s.split('\r\n').join('/') + x.ExitCode; });
p('exec line', function () { var x = sh.Exec('cmd /c echo l1& echo l2'), r = []; while (!x.StdOut.AtEndOfStream) r.push(x.StdOut.ReadLine()); return r.join('|'); });
p('link', function () { var l = sh.CreateShortcut(D + '\\x.lnk'); l.TargetPath = 'C:\\windows\\notepad.exe'; l.Arguments = 'a b'; l.Save(); return fso.FileExists(D + '\\x.lnk') + l.Arguments; });

// 바이트
p('stream text', function () { var s = new ActiveXObject('ADODB.Stream'); s.Type = 2; s.Charset = 'utf-8'; s.Open(); s.WriteText('가b'); s.SaveToFile(D + '\\s.txt', 2); s.Close(); return fso.GetFile(D + '\\s.txt').Size; });
p('stream back', function () { var s = new ActiveXObject('ADODB.Stream'); s.Type = 2; s.Charset = 'utf-8'; s.Open(); s.LoadFromFile(D + '\\s.txt'); var t = s.ReadText(); s.Close(); return t.length + ' ' + t.charCodeAt(0); });
p('stream bin', function () { var s = new ActiveXObject('ADODB.Stream'); s.Type = 1; s.Open(); s.LoadFromFile(D + '\\s.txt'); var n = s.Size; s.Position = 3; var b = s.Read(2); s.Position = 0; s.SetEOS(); s.Write(b); s.SaveToFile(D + '\\t.bin', 2); s.Close(); return n + ' ' + fso.GetFile(D + '\\t.bin').Size + ' ' + typeof b; });
p('stream closed', function () { var s = new ActiveXObject('ADODB.Stream'); s.ReadText(); });
p('xml b64', function () { var d = new ActiveXObject('MSXML2.DOMDocument'), e = d.createElement('a'); e.dataType = 'bin.base64'; e.text = 'aGVsbG8='; var b = e.nodeTypedValue; var f = d.createElement('b'); f.dataType = 'bin.base64'; f.nodeTypedValue = b; return f.text + typeof b; });

// 그 밖
p('script', function () { return [WScript.ScriptName, WScript.Arguments.Count(), WScript.Arguments.length, WScript.Arguments(0), WScript.Arguments.Item(1), /cscript/i.test(WScript.FullName)].join('|'); });
p('arg range', function () { WScript.Arguments(9); });
p('activex none', function () { new ActiveXObject('No.Such.Thing'); });
p('create none', function () { WScript.CreateObject('No.Such.Thing'); });
p('types', function () { return [typeof fso, typeof sh, typeof WScript, fso == fso, fso == sh].join('|'); });
p('bracket', function () { return fso['File' + 'Exists'](D + '\\a.txt'); });
p('network', function () { var n = new ActiveXObject('WScript.Network'); return n.ComputerName.length > 0 && n.UserName.length > 0; });
p('clean', function () { CollectGarbage(); sh.CurrentDirectory = 'C:\\'; fso.DeleteFolder(D, true); return fso.FolderExists(D); });

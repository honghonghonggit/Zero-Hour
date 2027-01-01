/*@cc_on @*/
/*@if (@_jscript_version >= 5) 
WScript.Echo("cc", @_jscript_version, @_win32);
@else @*/
WScript.Echo("other");
/*@end @*/
var d=new Date(2027,0,1,19,10,0);
WScript.Echo(d, d.toLocaleString(), d.toGMTString(), d.getYear());
WScript.Echo(typeof JSON, typeof [].indexOf, "abc"[1], [1,2,].length, new Error("a").toString());
try { foo() } catch(e) { WScript.Echo(e.message, e.number & 0xFFFF, e.name) }
try { foo } catch(e) { WScript.Echo(e.message, e.description, e.number) }
try { undefined.x } catch(e) { WScript.Echo(e.message) }
try { ({}).x() } catch(e) { WScript.Echo(e.message, e.number) }
if (true) { function inblock() { return 5 } } WScript.Echo(inblock());
WScript.Echo("a1b2".replace(/\d/g, function(m){return '<'+m+'>'}), RegExp.$1, "a,,b".split(/,/).length, parseInt("010"), escape("한글 a"), unescape("%uD55C%20"));
var s = "WScr"+"ipt"; eval("W"+"Script.Echo('ev')");
WScript.Echo(ScriptEngine(), /a/gi, (12.345).toFixed(1), new Date("2027/01/01 10:00").getTime());
<!-- html comment
var o = {a:1,b:2}; for (var k in o) WScript.Echo(k);
switch(3){case 1: default: WScript.Echo("d"); case 4: WScript.Echo("4"); break; }
throw new Error(5, "boom");

// 식 나무: 글로 쓰기, 컴파일해 돌리기, 잘못 쓴 식, IQueryable
using System;using System.Collections.Generic;using System.Linq;using System.Linq.Expressions;using System.Reflection;
struct V{public int A;public int B{get;set;}public void Inc(){A++;}public static V operator+(V a,V b){return new V{A=a.A+b.A};}public override string ToString(){return "V"+A+","+B;}}
class C{public int F;public string P{get;set;}public List<int> L=new List<int>();public C Next;public int this[int i,string s]{get{return F+i+s.Length;}set{F=value+i;}}public static int S;public int M(int a,ref int b){b+=a;return b*2;}public C(){}public C(int f){F=f;}}
class P{
 static int n;static void T(string s,Func<object>f){n++;string r;try{object o=f();r=o==null?"null":o is Array?string.Join("|",((Array)o).Cast<object>()):o.ToString();}catch(Exception e){if(e is TargetInvocationException)e=e.InnerException;r=e.GetType().Name+": "+e.Message;}Console.WriteLine(n+" "+s+" = "+r);}
 static object R(Expression e){return Expression.Lambda(e).Compile().DynamicInvoke();}
 delegate int RefD(ref int a,int b);
 static bool Boom(){throw new InvalidOperationException("boom");}
 static void Main(){
  Expression<Func<int,int,int>> a=(x,y)=>x*y+x-3;T("str",()=>a);T("run",()=>a.Compile()(4,5));
  Expression<Func<string,bool>> b=s=>s!=null&&s.Length>2||s=="a";T("str",()=>b);T("r",()=>b.Compile()("abc"));T("r",()=>b.Compile()(null));T("r",()=>b.Compile()("a"));
  int cap=5;Expression<Func<int,int>> c=x=>x+cap;T("cap",()=>c.Compile()(1));cap=9;T("cap",()=>c.Compile()(1));
  Expression<Func<int,Func<int,int>>> cur=x=>y=>x*10+y;T("cur",()=>cur.Compile()(3)(4));T("s",()=>cur);
  Expression<Func<int?,int?,int?>> li=(x,y)=>x+y;T("l",()=>li.Compile()(1,2));T("l",()=>li.Compile()(1,null));
  Expression<Func<int?,int?,bool>> lt=(x,y)=>x<y;T("l",()=>lt.Compile()(1,2));T("l",()=>lt.Compile()(1,null));
  Expression<Func<int?,int?,bool>> le=(x,y)=>x==y;T("l",()=>le.Compile()(null,null));T("l",()=>le.Compile()(1,null));T("l",()=>le.Compile()(2,2));
  Expression<Func<bool?,bool?,bool?>> an=(x,y)=>x&y,oo=(x,y)=>x|y;foreach(bool? p in new bool?[]{true,false,null})foreach(bool? q in new bool?[]{true,false,null}){T("&",()=>an.Compile()(p,q));T("|",()=>oo.Compile()(p,q));}
  Expression<Func<string,string>> co=x=>x??"none";T("co",()=>co.Compile()(null));T("s",()=>co);
  Expression<Func<int?,int>> cn=x=>x??7;T("co",()=>cn.Compile()(null));T("co",()=>cn.Compile()(3));
  Expression<Func<int,C>> mi=x=>new C(x){P="q"+x,L={1,x,3},Next=new C{F=2}};T("mi",()=>{var o=mi.Compile()(8);return o.F+o.P+string.Join(",",o.L)+o.Next.F;});
  Expression<Func<int,List<int>>> lis=x=>new List<int>{x,x+1};T("li",()=>string.Join(",",lis.Compile()(8)));T("s",()=>lis);
  Expression<Func<int,object>> anon=x=>new{A=x,B="z"};T("an",()=>anon.Compile()(8));T("s",()=>anon);
  Expression<Func<int[],int,int>> ar=(x,i)=>x[i]+x.Length;T("ar",()=>ar.Compile()(new[]{5,6,7},1));T("s",()=>ar);
  Expression<Func<object,string>> tas=x=>x as string;T("as",()=>tas.Compile()(4));T("s",()=>tas);Expression<Func<object,bool>> tis=x=>x is int;T("is",()=>tis.Compile()(4));T("s",()=>tis);
  Expression<Func<int,string>> cond=x=>x>3?"big":"small";T("c",()=>cond.Compile()(4));T("s",()=>cond);
  Expression<Func<double,int>> cv=x=>(int)x;T("cv",()=>cv.Compile()(4.7));Expression<Func<int,byte>> cb=x=>checked((byte)x);T("cv",()=>cb.Compile()(400));
  Expression<Func<int,int[,]>> md=x=>new int[x,2];T("md",()=>md.Compile()(3).Length);T("s",()=>md);
  Expression<Func<IEnumerable<int>,int>> lq=x=>x.Where(i=>i%2==0).Sum(i=>i*cap);T("lq",()=>lq.Compile()(new[]{1,2,4}));
  Expression<Func<DayOfWeek,bool>> en=x=>x==DayOfWeek.Friday;T("en",()=>en.Compile()(DayOfWeek.Friday));
  Expression<Func<decimal,decimal>> de=x=>x*2.5m-1;T("de",()=>de.Compile()(4));T("s",()=>de);
  Expression<Func<V,V,V>> vv=(x,y)=>x+y;T("vv",()=>vv.Compile()(new V{A=1},new V{A=5}));T("tos",()=>((Expression<Func<V,string>>)(x=>x.ToString()+x.A)).Compile()(new V{A=3}));
  // 문장
  var pi=Expression.Parameter(typeof(int),"i");var acc=Expression.Variable(typeof(int),"acc");var br=Expression.Label(typeof(int),"br");
  var fact=Expression.Lambda<Func<int,int>>(Expression.Block(new[]{acc},Expression.Assign(acc,Expression.Constant(1)),Expression.Loop(Expression.IfThenElse(Expression.GreaterThan(pi,Expression.Constant(1)),Expression.MultiplyAssign(acc,Expression.PostDecrementAssign(pi)),Expression.Break(br,acc)),br)),pi);
  T("fact",()=>fact.Compile()(6));T("s",()=>fact);T("s",()=>((BlockExpression)fact.Body).Expressions[1]);
  var ex=Expression.Parameter(typeof(Exception),"e");
  T("try",()=>R(Expression.Add(Expression.Constant(10),Expression.TryCatchFinally(Expression.Divide(Expression.Constant(1),Expression.Constant(0)),Expression.PreIncrementAssign(Expression.Field(null,typeof(C),"S")),Expression.Catch(typeof(DivideByZeroException),Expression.Constant(-4))))));T("S",()=>C.S);
  T("filter",()=>R(Expression.TryCatch(Expression.Block(Expression.Call(typeof(P).GetMethod("Boom",BindingFlags.Static|BindingFlags.NonPublic)),Expression.Constant("no")),Expression.Catch(ex,Expression.Constant("wrong"),Expression.Equal(Expression.Property(ex,"Message"),Expression.Constant("bam"))),Expression.Catch(ex,Expression.Property(ex,"Message"),Expression.Equal(Expression.Property(ex,"Message"),Expression.Constant("boom"))))));
  T("rethrow",()=>R(Expression.TryCatch(Expression.Call(typeof(P).GetMethod("Boom",BindingFlags.Static|BindingFlags.NonPublic)),Expression.Catch(typeof(Exception),Expression.Rethrow(typeof(bool))))));
  T("goto try",()=>{var l=Expression.Label(typeof(string));return R(Expression.Block(Expression.TryFinally(Expression.Return(l,Expression.Constant("out")),Expression.PreIncrementAssign(Expression.Field(null,typeof(C),"S"))),Expression.Label(l,Expression.Constant("def"))));});T("S",()=>C.S);
  var sv=Expression.Parameter(typeof(string),"s");var sw=Expression.Lambda<Func<string,int>>(Expression.Switch(sv,Expression.Constant(-1),Expression.SwitchCase(Expression.Constant(1),Expression.Constant("a"),Expression.Constant("b")),Expression.SwitchCase(Expression.Constant(2),Expression.Constant("c"))),sv);
  T("sw",()=>new[]{"a","b","c","d",null}.Select(sw.Compile()).ToArray());T("s",()=>sw);T("s",()=>((SwitchExpression)sw.Body).Cases[0]);
  var co1=Expression.Parameter(typeof(C),"o");
  T("idx",()=>{var o=new C(3);var f=Expression.Lambda<Func<C,int>>(Expression.AddAssign(Expression.Property(co1,"Item",Expression.Constant(2),Expression.Constant("xyz")),Expression.Constant(10)),co1).Compile();return f(o)+","+o.F;});
  T("ref",()=>{var o=new C(3){Next=new C(50)};var f=Expression.Lambda<Func<C,int>>(Expression.Call(co1,"M",null,Expression.Constant(4),Expression.Field(Expression.Field(co1,"Next"),"F")),co1).Compile();return f(o)+","+o.Next.F;});
  T("refparam",()=>{var r=Expression.Parameter(typeof(int).MakeByRefType(),"r");var q=Expression.Parameter(typeof(int),"q");var f=Expression.Lambda<RefD>(Expression.AddAssign(r,q),r,q).Compile();int z=5;int g=f(ref z,3);return z+","+g;});
  T("struct",()=>{var v=Expression.Variable(typeof(V));return R(Expression.Block(new[]{v},Expression.Assign(Expression.Field(v,"A"),Expression.Constant(5)),Expression.Call(v,"Inc",null),Expression.Assign(Expression.Property(v,"B"),Expression.Constant(7)),v));});
  T("md",()=>{var v=Expression.Variable(typeof(int[,]));return R(Expression.Block(new[]{v},Expression.Assign(v,Expression.NewArrayBounds(typeof(int),Expression.Constant(2),Expression.Constant(3))),Expression.Assign(Expression.ArrayAccess(v,Expression.Constant(1),Expression.Constant(2)),Expression.Constant(9)),Expression.AddAssign(Expression.ArrayAccess(v,Expression.Constant(1),Expression.Constant(2)),Expression.Constant(9)),Expression.ArrayIndex(v,Expression.Constant(1),Expression.Constant(2))));});
  T("closureloop",()=>{var i=Expression.Variable(typeof(int),"i");var j=Expression.Variable(typeof(int),"j");var l=Expression.Variable(typeof(List<Func<int>>),"l");var e2=Expression.Label();
   var f=Expression.Lambda<Func<List<Func<int>>>>(Expression.Block(new[]{i,l},Expression.Assign(l,Expression.New(typeof(List<Func<int>>))),Expression.Loop(Expression.Block(new[]{j},Expression.IfThen(Expression.GreaterThan(i,Expression.Constant(2)),Expression.Break(e2)),Expression.Assign(j,i),Expression.Call(l,"Add",null,Expression.Lambda<Func<int>>(Expression.Add(Expression.Multiply(j,Expression.Constant(10)),i))),Expression.PreIncrementAssign(i)),e2),l)).Compile();return string.Join(",",f().Select(x=>x()));});
  T("undef",()=>R(pi));T("badlabel",()=>R(Expression.Goto(Expression.Label("zz"))));T("badop",()=>Expression.Add(Expression.Constant(1),Expression.Constant(2L)));T("badop",()=>Expression.Add(Expression.Constant("a"),Expression.Constant("b")));T("null",()=>Expression.Add(null,pi));T("badcall",()=>Expression.Call(co1,"Nope",null));T("badassign",()=>Expression.Assign(Expression.Constant(1),Expression.Constant(1)));
  T("chk",()=>R(Expression.AddChecked(Expression.Constant(int.MaxValue),Expression.Constant(1))));T("shl",()=>R(Expression.LeftShift(Expression.Constant(1L),Expression.Constant(40))));T("pow",()=>R(Expression.Power(Expression.Constant(2.0),Expression.Constant(10.0))));T("neg",()=>R(Expression.Negate(Expression.Constant((short)5))));T("not",()=>R(Expression.Not(Expression.Constant(5u))));T("typeeq",()=>R(Expression.TypeEqual(Expression.Constant("a",typeof(object)),typeof(string))));
  T("quote",()=>{Expression<Func<int,Expression<Func<int,int>>>> q=x=>y=>x+y;var r=q.Compile()(5);return r.Compile()(6);});
  T("rtv",()=>{var x=Expression.Variable(typeof(int),"x");var f=Expression.Lambda<Func<object>>(Expression.Block(new[]{x},Expression.Assign(x,Expression.Constant(3)),Expression.RuntimeVariables(x))).Compile()() as System.Runtime.CompilerServices.IRuntimeVariables;f[0]=8;return f.Count+","+f[0];});
  T("invoke",()=>R(Expression.Invoke(a,Expression.Constant(3),Expression.Constant(4))));T("s",()=>Expression.Invoke(a,Expression.Constant(3),Expression.Constant(4)));T("s",()=>Expression.Block(new[]{pi},pi));T("s",()=>Expression.TryFinally(pi,pi));T("s",()=>Expression.ArrayAccess(Expression.Parameter(typeof(int[]),"z"),pi));T("s",()=>Expression.TypeAs(pi,typeof(object)));T("s",()=>Expression.Default(typeof(int)));T("s",()=>Expression.Throw(ex));T("s",()=>Expression.NewArrayInit(typeof(int),pi,pi));
  // 물음
  var q0=new[]{5,3,8,1,9,2}.AsQueryable();T("q",()=>q0.Where(x=>x>2).OrderByDescending(x=>x).Select(x=>x*cap).ToArray());T("q",()=>q0.Count(x=>x%2==1));T("q",()=>q0.Where(x=>x>2).Select(x=>x+1));T("q",()=>q0.Max());T("q",()=>q0.Average());T("q",()=>q0.GroupBy(x=>x%3).Select(g=>g.Key+":"+g.Sum()).ToArray());T("q",()=>q0.First(x=>x>100));T("q",()=>q0.Join(new[]{1,2,3},x=>x,y=>y,(x,y)=>x*y).ToArray());T("q",()=>q0.Aggregate(0,(x,y)=>x*2+y));T("q",()=>q0.Skip(1).Take(3).Reverse().ToArray());T("q",()=>q0.OrderBy(x=>x%2).ThenBy(x=>x).ToArray());T("q",()=>q0.ElementType);T("q",()=>q0);
  T("fold",()=>new Rw().Visit(a));
  T("deleg",()=>Expression.GetFuncType(typeof(int),typeof(string)));T("deleg",()=>Expression.GetDelegateType(typeof(int),typeof(void)));
 }
 class Rw:ExpressionVisitor{protected override Expression VisitBinary(BinaryExpression n){if(n.NodeType==ExpressionType.Multiply)return Expression.Add(Visit(n.Left),Visit(n.Right));return base.VisitBinary(n);}protected override Expression VisitParameter(ParameterExpression p){return p;}}
}

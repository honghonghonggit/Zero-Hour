// 식 나무를 IL로 바꾼다. 세 걸음이다.
//  1) Lower: 복잡한 마디(널 가능 셈, 복합 대입, switch, 널 합치기, dynamic…)를 단순한 마디로 풀고,
//     try나 goto가 들어 있는 셈은 앞의 값을 이름 없는 변수에 옮겨 둔다(try는 빈 스택에서만 시작할 수 있다).
//  2) Scan: 안쪽 람다가 쓰는 변수를 찾는다. 그런 변수는 StrongBox에 담아 함께 쓴다. 이름표가 어느 구역에 있는지도 적는다.
//  3) Body: 람다마다 정적 메서드 하나를 쓴다. 첫 인수는 Closure(상수와 바깥 변수)다.
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Dynamic;
using System.Reflection;
using System.Reflection.Emit;
using System.Runtime.CompilerServices;
using K = System.Linq.Expressions.ExpressionType;
using Op = System.Reflection.Emit.OpCodes;

namespace System.Runtime.CompilerServices {
    public sealed class Closure { public readonly object[] Constants; public readonly object[] Locals; public Closure(object[] constants, object[] locals) { Constants = constants; Locals = locals; } }
    public abstract class DebugInfoGenerator { protected DebugInfoGenerator() { } public static DebugInfoGenerator CreatePdbGenerator() { return new NoDebug(); } public abstract void MarkSequencePoint(System.Linq.Expressions.LambdaExpression method, int ilOffset, System.Linq.Expressions.DebugInfoExpression sequencePoint); sealed class NoDebug : DebugInfoGenerator { public override void MarkSequencePoint(System.Linq.Expressions.LambdaExpression m, int o, System.Linq.Expressions.DebugInfoExpression p) { } } }
    [Obsolete] public class ExecutionScope { public ExecutionScope Parent; public object[] Globals; public object[] Locals; internal ExecutionScope() { } }
}

namespace System.Linq.Expressions {
    static class Compiler {
        internal static readonly ModuleBuilder Home = new AssemblyBuilder(new AssemblyName("Snippets"), AssemblyBuilderAccess.Run, null, false).DefineDynamicModule("Snippets"); static int _n;
        internal sealed class Made { internal MethodInfo M; internal object[] C; internal Type D; internal Delegate New(object[] locals) { return Delegate.CreateDelegate(D, new Closure(C, locals), M); } }
        internal static Made Whole(LambdaExpression l) {
            TypeBuilder t = new TypeBuilder(Home, "<Lambda>", TypeAttributes.Public | TypeAttributes.Abstract | TypeAttributes.Sealed, null, null, null, 0, 0, false);
            Job j = new Job { T = t, Pool = new List<object>() }; LambdaExpression low = (LambdaExpression)new Lower().Visit(l); j.S = new Scan(); j.S.Visit(low);
            MethodBuilder m = t.DefineMethod(string.IsNullOrEmpty(l.Name) ? "lambda_method" : l.Name, MethodAttributes.Public | MethodAttributes.Static, l.ReturnType, Args(l, true)); new Body(j, low, m, true).Write(); t.CreateType();
            return new Made { M = (MethodInfo)m.Made, C = j.Pool.ToArray(), D = l.Type };
        }
        internal static void Into(LambdaExpression l, MethodBuilder m) {
            TypeBuilder t = m.DeclaringType as TypeBuilder; if (t == null) throw new ArgumentException("MethodBuilder does not have a valid TypeBuilder"); m.SetReturnType(l.ReturnType); m.SetParameters(Args(l, false));
            for (int i = 0; i < l.Parameters.Count; i++) m.DefineParameter(i + 1, ParameterAttributes.None, l.Parameters[i].Name);
            Job j = new Job { T = t }; LambdaExpression low = (LambdaExpression)new Lower().Visit(l); j.S = new Scan(); j.S.Visit(low); new Body(j, low, m, false).Write();
        }
        internal static Type[] Args(LambdaExpression l, bool closed) { List<Type> a = new List<Type>(); if (closed) a.Add(typeof(Closure)); foreach (ParameterExpression p in l.Parameters) a.Add(p.IsByRef ? p.Type.MakeByRefType() : p.Type); return a.ToArray(); }
        internal sealed class Job { internal TypeBuilder T; internal List<object> Pool; internal Scan S; internal int N; }

        static readonly List<KeyValuePair<Type[], Type>> _mades = new List<KeyValuePair<Type[], Type>>();
        /// Func나 Action으로 나타낼 수 없는 모양(ref 인수, 17개 넘는 인수)의 대리자 형식
        internal static Type DelegateOf(Type[] a) {
            lock (_mades) {
                foreach (KeyValuePair<Type[], Type> k in _mades) { if (k.Key.Length != a.Length) continue; int i = 0; while (i < a.Length && k.Key[i] == a[i]) i++; if (i == a.Length) return k.Value; }
                TypeBuilder t = Home.DefineType("Delegate" + a.Length + "$" + ++_n, TypeAttributes.Class | TypeAttributes.Public | TypeAttributes.Sealed | TypeAttributes.AnsiClass | TypeAttributes.AutoClass, typeof(MulticastDelegate));
                t.DefineConstructor(MethodAttributes.RTSpecialName | MethodAttributes.HideBySig | MethodAttributes.Public, CallingConventions.Standard, new[] { typeof(object), typeof(IntPtr) }).SetImplementationFlags(MethodImplAttributes.Runtime);
                Type[] p = new Type[a.Length - 1]; Array.Copy(a, p, p.Length); t.DefineMethod("Invoke", MethodAttributes.Public | MethodAttributes.HideBySig | MethodAttributes.NewSlot | MethodAttributes.Virtual, a[a.Length - 1], p).SetImplementationFlags(MethodImplAttributes.Runtime);
                Type r = t.CreateType(); _mades.Add(new KeyValuePair<Type[], Type>((Type[])a.Clone(), r)); return r;
            }
        }

        // ---- 만들어진 코드가 부르는 도우미 ----
        public static bool Same(object o, Type t) { return o != null && o.GetType() == t; }
        public static Expression Quoted(object[] pool, int i, object[] boxes) { KeyValuePair<Expression, ParameterExpression[]> q = (KeyValuePair<Expression, ParameterExpression[]>)pool[i]; return new Swap { From = q.Value, To = boxes }.Visit(q.Key); }
        sealed class Swap : ExpressionVisitor { internal ParameterExpression[] From; internal object[] To; protected internal override Expression VisitParameter(ParameterExpression n) { int i = Array.IndexOf(From, n); return i < 0 ? (Expression)n : Expression.Field(Expression.Constant(To[i]), "Value"); } }
        public static IRuntimeVariables Vars(object[] boxes) { return new Live { B = boxes }; }
        sealed class Live : IRuntimeVariables { internal object[] B; public int Count { get { return B.Length; } } public object this[int i] { get { return ((IStrongBox)B[i]).Value; } set { ((IStrongBox)B[i]).Value = value; } } }
    }

    // ---- 1. 풀기 ----
    sealed class Lower : ExpressionVisitor {
        readonly HashSet<Expression> _brk = new HashSet<Expression>(); bool _flag;
        public override Expression Visit(Expression n) {
            if (n == null) return null; if (n.NodeType == K.Quote) return n;
            Expression s = Simpler(n); if (s != null) return Visit(s);
            bool old = _flag; _flag = n is TryExpression || n is GotoExpression || n.NodeType == K.Throw; Expression r = base.Visit(n); if (n is LambdaExpression) _flag = false; if (_flag) _brk.Add(r); _flag |= old; return r;
        }
        // 널 가능한 값
        static bool Opt(Expression e) { return Expression.Lifts(e.Type); }
        internal static Expression Has(Expression e) { return Opt(e) ? Expression.Property(e, "HasValue") : (Expression)Expression.Constant(true); }
        internal static Expression Val(Expression e) { return Opt(e) ? Expression.Call(e, e.Type.GetMethod("GetValueOrDefault", Type.EmptyTypes)) : e; }
        static Expression If(Type t, Expression q, Expression a, Expression b) { return new ConditionalExpression(q, a, b, t); }
        static Expression Not(Expression e) { return new UnaryExpression(K.Not, e, typeof(bool), null, false); } static Expression And(Expression a, Expression b) { return new BinaryExpression(K.AndAlso, a, b, typeof(bool), null, false); } static Expression Or(Expression a, Expression b) { return new BinaryExpression(K.OrElse, a, b, typeof(bool), null, false); }
        static Expression Let(Type t, Expression v, Func<Expression, Expression> f) { if (v is ConstantExpression) return f(v); ParameterExpression p = Expression.Variable(v.Type); return new BlockExpression(t, Expression.List(new[] { p }), Expression.List(new[] { Expression.Assign(p, v), f(p) })); }
        static Expression Cast(Expression e, Type t, bool ck = false) { return e.Type == t ? e : new UnaryExpression(ck ? K.ConvertChecked : K.Convert, e, t, null, false); }

        static Expression Simpler(Expression n) {
            BinaryExpression b = n as BinaryExpression;
            if (b != null) {
                if (b.CanReduce) return b.Reduce(); Type t = b.Type; MethodInfo m = b.Method;
                if (b.NodeType == K.Coalesce) return Let(t, b.Left, a => If(t, Opt(a) ? Has(a) : new BinaryExpression(K.NotEqual, a, Expression.Constant(null, a.Type), typeof(bool), null, false), b.Conversion != null ? Cast(Expression.Invoke(b.Conversion, b.Conversion.Parameters[0].Type == a.Type ? a : Val(a)), t) : Cast(t == a.Type ? a : Val(a), t), Cast(b.Right, t)));
                if (b.NodeType == K.AndAlso || b.NodeType == K.OrElse) {
                    bool and = b.NodeType == K.AndAlso;
                    if (m != null) {
                        Type d = m.GetParameters()[0].ParameterType; MethodInfo test = m.DeclaringType.GetMethod(and ? "op_False" : "op_True", BindingFlags.Static | BindingFlags.Public | BindingFlags.NonPublic, null, new[] { d }, null);
                        if (!b.IsLifted) return Let(t, b.Left, a => If(t, Expression.Call(test, a), a, Expression.Call(m, a, b.Right)));
                        return Let(t, b.Left, a => If(t, Or(Not(Has(a)), Expression.Call(test, Val(a))), Cast(a, t), Let(t, b.Right, c => If(t, Has(c), Cast(Expression.Call(m, Val(a), Val(c)), t), Expression.Default(t)))));
                    }
                    if (!b.IsLifted) return null;
                    return Let(t, b.Left, a => If(t, and ? And(Has(a), Not(Val(a))) : Val(a), a, Let(t, b.Right, c => Three(and, a, c))));
                }
                if (!b.IsLifted) return null;
                if (m == null && Expression.Bare(t) == typeof(bool) && (b.NodeType == K.And || b.NodeType == K.Or)) return Let(t, b.Left, a => Let(t, b.Right, c => Three(b.NodeType == K.And, a, c)));
                bool eq = b.NodeType == K.Equal, ne = b.NodeType == K.NotEqual, cmp = t == typeof(bool);
                if (cmp && (eq || ne)) { ConstantExpression z = b.Right as ConstantExpression; if (z != null && z.Value == null && Opt(b.Left)) return eq ? Not(Has(b.Left)) : Has(b.Left); }
                Type low = m != null ? m.ReturnType : b.NodeType >= K.Equal && Lesser(b.NodeType) ? typeof(bool) : Expression.Bare(t);
                return Let(t, b.Left, a => Let(t, b.Right, c => {
                    Expression x = new BinaryExpression(b.NodeType, Val(a), Val(c), low, m, false);
                    if (cmp && eq) return And(new BinaryExpression(K.Equal, Has(a), Has(c), typeof(bool), null, false), Or(Not(Has(a)), x));
                    if (cmp && ne) return Or(new BinaryExpression(K.NotEqual, Has(a), Has(c), typeof(bool), null, false), And(Has(a), x));
                    Expression both = And(Has(a), Has(c)); return cmp ? And(both, x) : If(t, both, Cast(x, t), Expression.Default(t));
                }));
            }
            UnaryExpression u = n as UnaryExpression;
            if (u != null) {
                if (u.CanReduce) return u.Reduce(); Type t = u.Type; Expression o = u.Operand; MethodInfo m = u.Method;
                if (u.NodeType == K.Convert || u.NodeType == K.ConvertChecked) {
                    bool ck = u.NodeType == K.ConvertChecked; if (o.Type == t && m == null) return null; Type s = o.Type;
                    if (m != null) {
                        Type p = m.GetParameters()[0].ParameterType; if (Expression.Fits(p, s)) return Cast(Expression.Call(m, o), t, ck);
                        if (Opt(o) && p == Expression.Bare(s)) return t.IsValueType && !Expression.Lifts(t) ? Cast(Expression.Call(m, Expression.Property(o, "Value")), t, ck) : Let(t, o, a => If(t, Has(a), Cast(Expression.Call(m, Val(a)), t, ck), Expression.Default(t)));
                        return Cast(Expression.Call(m, Cast(o, p, ck)), t, ck);
                    }
                    if (!s.IsValueType || !t.IsValueType) return null;
                    if (Opt(o)) return Expression.Lifts(t) ? Let(t, o, a => If(t, Has(a), Cast(Cast(Val(a), Expression.Bare(t), ck), t), Expression.Default(t))) : Cast(Expression.Property(o, "Value"), t, ck);
                    if (Expression.Lifts(t) && Expression.Bare(t) != s) return Cast(Cast(o, Expression.Bare(t), ck), t);
                    return null;
                }
                if (u.NodeType == K.TypeAs || u.NodeType == K.Throw || u.NodeType == K.Unbox || u.NodeType == K.ArrayLength) return null;
                if (u.IsLifted || m == null && Opt(o)) return Let(t, o, a => { Expression x = m != null ? Expression.Call(m, Val(a)) : (Expression)new UnaryExpression(u.NodeType, Val(a), Expression.Bare(t), null, false); return If(t, Has(a), Cast(x, t), Expression.Default(t)); });
                return m != null ? Cast(Expression.Call(m, o), t) : null;
            }
            if (n.CanReduce) return n.ReduceAndCheck();
            InvocationExpression v = n as InvocationExpression;
            if (v != null) {
                LambdaExpression l = v.Expression as LambdaExpression; Expression f = v.Expression;
                if (f.NodeType == K.Quote) { l = ((UnaryExpression)f).Operand as LambdaExpression; }
                if (l != null) { bool plain = true; foreach (ParameterExpression p in l.Parameters) plain &= !p.IsByRef; if (plain) return Inline(l, v.Arguments); f = l; }
                else if (typeof(LambdaExpression).IsAssignableFrom(f.Type)) f = Expression.Call(f, f.Type.GetMethod("Compile", Type.EmptyTypes));
                return Expression.Call(f, f.Type.GetMethod("Invoke"), v.Arguments);
            }
            SwitchExpression w = n as SwitchExpression;
            if (w != null) return Let(w.Type, w.SwitchValue, a => {
                Expression r = w.DefaultBody ?? Expression.Empty();
                for (int i = w.Cases.Count - 1; i >= 0; i--) { Expression q = null; foreach (Expression x in w.Cases[i].TestValues) { Expression e = Expression.Equal(a, x, false, w.Comparison); q = q == null ? e : Or(q, e); } r = If(w.Type, q, w.Cases[i].Body, r); }
                return r;
            });
            return null;
        }
        static bool Lesser(K k) { return k == K.Equal || k == K.NotEqual || k == K.LessThan || k == K.LessThanOrEqual || k == K.GreaterThan || k == K.GreaterThanOrEqual; }
        /// 널이 "모름"인 참거짓의 그리고, 또는
        static Expression Three(bool and, Expression a, Expression b) { Expression q = Or(Val(a), And(Not(Val(b)), Not(Has(a)))); return If(typeof(bool?), q, and ? b : a, and ? a : b); }
        static Expression Inline(LambdaExpression l, ReadOnlyCollection<Expression> args) {
            if (args.Count == 0) return new BlockExpression(l.ReturnType, Expression.List<ParameterExpression>(null), Expression.List(new[] { l.Body }));
            List<ParameterExpression> t = new List<ParameterExpression>(); List<Expression> a = new List<Expression>(), b = new List<Expression>();
            for (int i = 0; i < args.Count; i++) { ParameterExpression p = Expression.Variable(l.Parameters[i].Type); t.Add(p); a.Add(Expression.Assign(p, args[i])); b.Add(Expression.Assign(l.Parameters[i], p)); }
            b.Add(l.Body); a.Add(new BlockExpression(l.ReturnType, l.Parameters, Expression.List(b))); return new BlockExpression(l.ReturnType, Expression.List(t), Expression.List(a));
        }

        // 앞의 값을 옮겨 두기
        Expression Spill(IList<Expression> kids, Func<int, bool> place, Func<IList<Expression>, Expression> make) {
            int last = -1; for (int i = 0; i < kids.Count; i++) if (kids[i] != null && _brk.Contains(kids[i])) last = i; if (last <= 0) return null;
            List<ParameterExpression> v = new List<ParameterExpression>(); List<Expression> e = new List<Expression>(), k = new List<Expression>(kids);
            for (int i = 0; i <= last; i++) { if (kids[i] == null) continue; if (place(i)) { k[i] = BinaryExpression.Hold(kids[i], v, e); continue; } ParameterExpression p = Expression.Variable(kids[i].Type); v.Add(p); e.Add(Expression.Assign(p, kids[i])); k[i] = p; }
            Expression r = make(k); e.Add(r); return new BlockExpression(r.Type, Expression.List(v), Expression.List(e));
        }
        static IList<Expression> Join(Expression o, IEnumerable<Expression> a) { List<Expression> l = new List<Expression> { o }; l.AddRange(a); return l; } static List<Expression> Rest(IList<Expression> k) { List<Expression> l = new List<Expression>(k); l.RemoveAt(0); return l; }
        protected internal override Expression VisitBinary(BinaryExpression n) {
            Expression l = Visit(n.Left), r = Visit(n.Right);
            if (n.NodeType == K.AndAlso || n.NodeType == K.OrElse) return l == n.Left && r == n.Right ? n : new BinaryExpression(n.NodeType, l, r, n.Type, null, false);
            if (n.NodeType == K.Assign && _brk.Contains(r) && !(l is ParameterExpression)) { MemberExpression m = l as MemberExpression; if (m == null || m.Expression != null) { List<ParameterExpression> v = new List<ParameterExpression>(); List<Expression> e = new List<Expression>(); Expression at = BinaryExpression.Hold(l, v, e); ParameterExpression p = Expression.Variable(r.Type); v.Add(p); e.Add(Expression.Assign(p, r)); e.Add(Expression.Assign(at, p)); return new BlockExpression(n.Type, Expression.List(v), Expression.List(e)); } }
            Func<IList<Expression>, Expression> make = k => new BinaryExpression(n.NodeType, k[0], k[1], n.Type, n.Method, false) { _refs = n._refs };
            if (n.NodeType != K.Assign) { Expression s = Spill(new[] { l, r }, i => false, make); if (s != null) return s; } return l == n.Left && r == n.Right ? n : make(new[] { l, r });
        }
        protected internal override Expression VisitUnary(UnaryExpression n) { Expression o = Visit(n.Operand); return o == n.Operand ? n : new UnaryExpression(n.NodeType, o, n.Type, n.Method, false); }
        static bool Ref(MethodBase m, int i) { ParameterInfo[] p = m.GetParameters(); return i >= 0 && i < p.Length && p[i].ParameterType.IsByRef; }
        protected internal override Expression VisitMethodCall(MethodCallExpression n) { Expression o = Visit(n.Object); ReadOnlyCollection<Expression> a = Visit(n.Arguments); Func<IList<Expression>, Expression> make = k => new MethodCallExpression(k[0], n.Method, Expression.List(Rest(k))) { _cell = n._cell }; return Spill(Join(o, a), i => i == 0 ? o.Type.IsValueType : n._cell == null && Ref(n.Method, i - 1), make) ?? (o == n.Object && a == n.Arguments ? n : make(Join(o, a))); }
        protected internal override Expression VisitIndex(IndexExpression n) { Expression o = Visit(n.Object); ReadOnlyCollection<Expression> a = Visit(n.Arguments); Func<IList<Expression>, Expression> make = k => new IndexExpression(k[0], n.Indexer, Expression.List(Rest(k))); return Spill(Join(o, a), i => i == 0 && o.Type.IsValueType, make) ?? (o == n.Object && a == n.Arguments ? n : make(Join(o, a))); }
        protected internal override Expression VisitNew(NewExpression n) { ReadOnlyCollection<Expression> a = Visit(n.Arguments); Func<IList<Expression>, Expression> make = k => new NewExpression(n.Constructor, n.Type, Expression.List(k), n.Members); return Spill(a, i => Ref(n.Constructor, i), make) ?? (a == n.Arguments ? n : make(a)); }
        protected internal override Expression VisitNewArray(NewArrayExpression n) { ReadOnlyCollection<Expression> a = Visit(n.Expressions); Func<IList<Expression>, Expression> make = k => new NewArrayExpression(n.NodeType, n.Type, Expression.List(k)); if (_flag && a.Count > 0 && _brk.Contains(a[0])) { List<Expression> l = new List<Expression> { null }; l.AddRange(a); return Spill(l, i => false, k => make(Rest(k))); } return Spill(a, i => false, make) ?? (a == n.Expressions ? n : make(a)); }
        protected internal override Expression VisitConditional(ConditionalExpression n) { return new ConditionalExpression(Visit(n.Test), Visit(n.IfTrue), Visit(n.IfFalse), n.Type); }
        protected internal override Expression VisitBlock(BlockExpression n) { ReadOnlyCollection<Expression> e = Visit(n.Expressions); return e == n.Expressions ? n : new BlockExpression(n.Type, n.Variables, e); }
        protected internal override Expression VisitGoto(GotoExpression n) { Expression v = Visit(n.Value); return v == n.Value ? n : new GotoExpression(n.Kind, n.Target, v, n.Type); } protected internal override Expression VisitLabel(LabelExpression n) { Expression v = Visit(n.DefaultValue); return v == n.DefaultValue ? n : new LabelExpression(n.Target, v); }
        protected internal override Expression VisitLambda<T>(Expression<T> n) { Expression b = Visit(n.Body); return b == n.Body ? n : new Expression<T>(b, n.Name, n.TailCall, n.Parameters); }
        protected override CatchBlock VisitCatchBlock(CatchBlock n) { return new CatchBlock(n.Test, n.Variable, Visit(n.Body), Visit(n.Filter)); } protected internal override Expression VisitTry(TryExpression n) { return new TryExpression(n.Type, Visit(n.Body), Visit(n.Finally), Visit(n.Fault), Visit(n.Handlers, VisitCatchBlock)); }
    }

    // ---- 2. 살피기 ----
    sealed class Scan : ExpressionVisitor {
        sealed class Frame { internal readonly Dictionary<ParameterExpression, int> Has = new Dictionary<ParameterExpression, int>(); internal readonly List<ParameterExpression> Free = new List<ParameterExpression>(); }
        readonly List<Frame> _f = new List<Frame>(); internal readonly HashSet<ParameterExpression> Boxed = new HashSet<ParameterExpression>(); internal readonly Dictionary<Expression, ParameterExpression[]> Free = new Dictionary<Expression, ParameterExpression[]>(); internal readonly Dictionary<LabelTarget, object> Labels = new Dictionary<LabelTarget, object>(); object _at = Root; internal static readonly object Root = new object(); bool _quote;
        void Has(IEnumerable<ParameterExpression> l, int d) { Dictionary<ParameterExpression, int> h = _f[_f.Count - 1].Has; foreach (ParameterExpression p in l) { int n; h.TryGetValue(p, out n); h[p] = n + d; } }
        void Use(ParameterExpression p, bool box) { int i = _f.Count - 1, n = 0; while (i >= 0 && !(_f[i].Has.TryGetValue(p, out n) && n > 0)) i--; if (i < 0) { if (_quote) return; throw new InvalidOperationException("variable '" + p.Name + "' of type '" + p.Type + "' referenced from scope '', but it is not defined"); } if (box || i < _f.Count - 1) Boxed.Add(p); for (int j = i + 1; j < _f.Count; j++) if (!_f[j].Free.Contains(p)) _f[j].Free.Add(p); }
        protected internal override Expression VisitParameter(ParameterExpression n) { Use(n, false); return n; }
        protected internal override Expression VisitRuntimeVariables(RuntimeVariablesExpression n) { foreach (ParameterExpression p in n.Variables) Use(p, true); return n; }
        Expression Inner(Expression key, Expression body, IEnumerable<ParameterExpression> has) { Frame f = new Frame(); _f.Add(f); object at = _at; _at = Root; if (has != null) Has(has, 1); Visit(body); _at = at; _f.RemoveAt(_f.Count - 1); Free[key] = f.Free.ToArray(); return key; }
        protected internal override Expression VisitLambda<T>(Expression<T> n) { return Inner(n, n.Body, n.Parameters); }
        protected internal override Expression VisitUnary(UnaryExpression n) { if (n.NodeType != K.Quote) return base.VisitUnary(n); bool q = _quote; _quote = true; Inner(n, n.Operand, null); _quote = q; return n; }
        protected internal override Expression VisitBlock(BlockExpression n) { Has(n.Variables, 1); foreach (Expression e in n.Expressions) Visit(e); Has(n.Variables, -1); return n; }
        protected internal override Expression VisitLabel(LabelExpression n) { Labels[n.Target] = _at; return base.VisitLabel(n); }
        protected internal override Expression VisitLoop(LoopExpression n) { if (n.BreakLabel != null) Labels[n.BreakLabel] = _at; if (n.ContinueLabel != null) Labels[n.ContinueLabel] = _at; Visit(n.Body); return n; }
        void In(Expression e) { if (e == null) return; object at = _at; _at = e; Visit(e); _at = at; }
        protected internal override Expression VisitTry(TryExpression n) { In(n.Body); foreach (CatchBlock c in n.Handlers) { ParameterExpression[] v = c.Variable == null ? new ParameterExpression[0] : new[] { c.Variable }; Has(v, 1); In(c.Filter); In(c.Body); Has(v, -1); } In(n.Finally); In(n.Fault); return n; }
        protected internal override Expression VisitDynamic(DynamicExpression n) { foreach (Expression e in n.Arguments) Visit(e); return n; } protected internal override Expression VisitExtension(Expression n) { if (n.CanReduce) Visit(n.ReduceAndCheck()); return n; }
    }

    // ---- 3. 쓰기 ----
    sealed class Body {
        sealed class Slot { internal LocalBuilder L; internal int Arg = -1; internal bool Box, Ref; } sealed class Place { internal Label At; internal LocalBuilder V; }
        readonly Compiler.Job _j; readonly LambdaExpression _l; readonly MethodBuilder _m; readonly bool _closed; readonly ILGenerator g; Dictionary<ParameterExpression, Slot> _v = new Dictionary<ParameterExpression, Slot>(); readonly Dictionary<LabelTarget, Place> _labels = new Dictionary<LabelTarget, Place>(); object _at = Scan.Root;
        internal Body(Compiler.Job j, LambdaExpression l, MethodBuilder m, bool closed) { _j = j; _l = l; _m = m; _closed = closed; g = m.GetILGenerator(); }
        internal void Write() {
            ParameterExpression[] free = _j.S.Free[_l];
            for (int i = 0; i < free.Length; i++) { Type b = BoxOf(free[i]); Slot s = new Slot { Box = true, L = g.DeclareLocal(b) }; g.Emit(Op.Ldarg_0); g.Emit(Op.Ldfld, Locals); Int(i); g.Emit(Op.Ldelem_Ref); g.Emit(Op.Castclass, b); g.Emit(Op.Stloc, s.L); _v[free[i]] = s; }
            for (int i = 0; i < _l.Parameters.Count; i++) { ParameterExpression p = _l.Parameters[i]; int a = i + (_closed ? 1 : 0); Slot s = new Slot { Arg = a, Ref = p.IsByRef }; if (_j.S.Boxed.Contains(p) && !p.IsByRef) { s.Box = true; s.L = g.DeclareLocal(BoxOf(p)); Arg(a); g.Emit(Op.Newobj, BoxOf(p).GetConstructor(new[] { p.Type })); g.Emit(Op.Stloc, s.L); } _v[p] = s; }
            if (_l.ReturnType == typeof(void)) Void(_l.Body); else Emit(_l.Body); g.Emit(Op.Ret);
        }
        static readonly FieldInfo Consts = typeof(Closure).GetField("Constants"), Locals = typeof(Closure).GetField("Locals");
        static Type BoxOf(ParameterExpression p) { return typeof(StrongBox<>).MakeGenericType(p.Type); }
        void Arg(int i) { if (i < 4) g.Emit(i == 0 ? Op.Ldarg_0 : i == 1 ? Op.Ldarg_1 : i == 2 ? Op.Ldarg_2 : Op.Ldarg_3); else g.Emit(Op.Ldarg, (short)i); }
        void Int(int i) { g.Emit(Op.Ldc_I4, i); }
        void Zero(Type t) { if (t == typeof(void)) return; if (!t.IsValueType) { g.Emit(Op.Ldnull); return; } LocalBuilder l = g.DeclareLocal(t); g.Emit(Op.Ldloca, l); g.Emit(Op.Initobj, t); g.Emit(Op.Ldloc, l); }
        void Void(Expression e) { if (e.NodeType == K.Assign) { Assign((BinaryExpression)e, false); return; } Emit(e); if (e.Type != typeof(void)) g.Emit(Op.Pop); }
        /// 마디의 형식과 바라는 형식이 하나는 void일 수 있다
        void As(Expression e, Type t) { if (t == typeof(void)) Void(e); else Emit(e); }
        LocalBuilder Keep(Type t) { LocalBuilder l = g.DeclareLocal(t); g.Emit(Op.Stloc, l); return l; }

        void Emit(Expression e) {
            switch (e.NodeType) {
                case K.Constant: Constant(((ConstantExpression)e).Value, e.Type); return;
                case K.Default: Zero(e.Type); return;
                case K.Parameter: { ParameterExpression p = (ParameterExpression)e; Slot s = _v[p]; if (s.Box) { g.Emit(Op.Ldloc, s.L); g.Emit(Op.Ldfld, BoxOf(p).GetField("Value")); } else if (s.L != null) g.Emit(Op.Ldloc, s.L); else { Arg(s.Arg); if (s.Ref) g.Emit(Op.Ldobj, p.Type); } return; }
                case K.MemberAccess: Member((MemberExpression)e); return;
                case K.Assign: Assign((BinaryExpression)e, true); return;
                case K.Call: CallTo((MethodCallExpression)e); return;
                case K.Index: Index((IndexExpression)e); return;
                case K.New: { NewExpression n = (NewExpression)e; if (n.Constructor == null) { Zero(n.Type); return; } List<Action> back = new List<Action>(); Args(n.Constructor.GetParameters(), n.Arguments, back); g.Emit(Op.Newobj, n.Constructor); Finish(back, n.Type); return; }
                case K.NewArrayInit: { NewArrayExpression n = (NewArrayExpression)e; Type t = e.Type.GetElementType(); Int(n.Expressions.Count); g.Emit(Op.Newarr, t); for (int i = 0; i < n.Expressions.Count; i++) { g.Emit(Op.Dup); Int(i); Emit(n.Expressions[i]); g.Emit(Op.Stelem, t); } return; }
                case K.NewArrayBounds: { NewArrayExpression n = (NewArrayExpression)e; Type t = e.Type.GetElementType(); if (n.Expressions.Count == 1) { Emit(n.Expressions[0]); Num(n.Expressions[0].Type, typeof(int), true); g.Emit(Op.Newarr, t); return; } foreach (Expression x in n.Expressions) { Emit(x); Num(x.Type, typeof(int), true); } g.Emit(Op.Newobj, Compiler.Home.GetArrayMethod(e.Type, ".ctor", CallingConventions.HasThis, typeof(void), Ints(n.Expressions.Count))); return; }
                case K.Conditional: { ConditionalExpression c = (ConditionalExpression)e; Label no = g.DefineLabel(), end = g.DefineLabel(); Jump(c.Test, false, no); As(c.IfTrue, e.Type); g.Emit(Op.Br, end); g.MarkLabel(no); As(c.IfFalse, e.Type); g.MarkLabel(end); return; }
                case K.AndAlso: case K.OrElse: { Label no = g.DefineLabel(), end = g.DefineLabel(); Jump(e, false, no); Int(1); g.Emit(Op.Br, end); g.MarkLabel(no); Int(0); g.MarkLabel(end); return; }
                case K.Block: Block((BlockExpression)e); return;
                case K.Loop: { LoopExpression l = (LoopExpression)e; Label top = g.DefineLabel(); g.MarkLabel(top); if (l.ContinueLabel != null) Mark(l.ContinueLabel); Void(l.Body); g.Emit(Op.Br, top); if (l.BreakLabel != null) { Mark(l.BreakLabel); Load(l.BreakLabel); } else if (e.Type != typeof(void)) Zero(e.Type); return; }
                case K.Label: { LabelExpression l = (LabelExpression)e; if (l.DefaultValue != null) As(l.DefaultValue, e.Type); if (e.Type != typeof(void)) { if (l.DefaultValue == null) Zero(e.Type); g.Emit(Op.Stloc, At(l.Target).V); } Mark(l.Target); Load(l.Target); return; }
                case K.Goto: { GotoExpression o = (GotoExpression)e; object to; if (!_j.S.Labels.TryGetValue(o.Target, out to)) throw new InvalidOperationException("Cannot jump to undefined label '" + o.Target.Name + "'."); if (o.Value != null) { As(o.Value, o.Target.Type); if (o.Target.Type != typeof(void)) g.Emit(Op.Stloc, At(o.Target).V); } g.Emit(to == _at ? Op.Br : Op.Leave, At(o.Target).At); Zero(e.Type); return; }
                case K.Try: Try((TryExpression)e); return;
                case K.TypeIs: { TypeBinaryExpression t = (TypeBinaryExpression)e; if (t.Expression.Type == typeof(void)) { Void(t.Expression); Int(0); return; } Emit(t.Expression); if (t.Expression.Type.IsValueType) g.Emit(Op.Box, t.Expression.Type); g.Emit(Op.Isinst, Expression.Bare(t.TypeOperand)); g.Emit(Op.Ldnull); g.Emit(Op.Cgt_Un); return; }
                case K.TypeEqual: { TypeBinaryExpression t = (TypeBinaryExpression)e; if (t.Expression.Type == typeof(void)) { Void(t.Expression); Int(0); return; } Emit(t.Expression); if (t.Expression.Type.IsValueType) g.Emit(Op.Box, t.Expression.Type); TypeOf(Expression.Bare(t.TypeOperand)); g.Emit(Op.Call, typeof(Compiler).GetMethod("Same")); return; }
                case K.Lambda: Lambda((LambdaExpression)e); return;
                case K.Quote: Quote((UnaryExpression)e); return;
                case K.RuntimeVariables: Boxes(((RuntimeVariablesExpression)e).Variables); g.Emit(Op.Call, typeof(Compiler).GetMethod("Vars")); return;
                case K.DebugInfo: return;
                case K.ArrayIndex: { BinaryExpression b = (BinaryExpression)e; Emit(b.Left); Emit(b.Right); g.Emit(Op.Ldelem, b.Left.Type.GetElementType()); return; }
            }
            if (e is BinaryExpression) Binary((BinaryExpression)e); else if (e is UnaryExpression) Unary((UnaryExpression)e); else throw new InvalidOperationException("Unexpected node: " + e.NodeType);
        }

        // ---- 상수 ----
        void Constant(object v, Type t) {
            if (v == null) { Zero(t); return; } Type b = Expression.Bare(t);
            if (v is string && t == typeof(string)) { g.Emit(Op.Ldstr, (string)v); return; }
            if (v is Type && (t == typeof(Type) || !_closed && _j.Pool == null) && !((Type)v).IsGenericParameter) { TypeOf((Type)v); return; }
            if (v is MethodBase && _j.Pool == null) { MethodBase m = (MethodBase)v; ConstructorInfo c = m as ConstructorInfo; if (c != null) g.Emit(Op.Ldtoken, c); else g.Emit(Op.Ldtoken, (MethodInfo)m); if (m.DeclaringType != null && m.DeclaringType.IsGenericType) { g.Emit(Op.Ldtoken, m.DeclaringType); g.Emit(Op.Call, typeof(MethodBase).GetMethod("GetMethodFromHandle", new[] { typeof(RuntimeMethodHandle), typeof(RuntimeTypeHandle) })); } else g.Emit(Op.Call, typeof(MethodBase).GetMethod("GetMethodFromHandle", new[] { typeof(RuntimeMethodHandle) })); if (t != typeof(MethodBase)) g.Emit(Op.Castclass, t); return; }
            if (b == v.GetType() && Literal(v, b)) { if (b != t) g.Emit(Op.Newobj, t.GetConstructor(new[] { b })); return; }
            if (_j.Pool == null) throw new InvalidOperationException("CompileToMethod cannot compile constant '" + v + "' because it is a non-trivial value, such as a live object. Instead, create an expression tree that can construct this value.");
            Pool(v); g.Emit(t.IsValueType ? Op.Unbox_Any : Op.Castclass, t);
        }
        void Pool(object v) { int i = 0; while (i < _j.Pool.Count && !ReferenceEquals(_j.Pool[i], v)) i++; if (i == _j.Pool.Count) _j.Pool.Add(v); g.Emit(Op.Ldarg_0); g.Emit(Op.Ldfld, Consts); Int(i); g.Emit(Op.Ldelem_Ref); }
        void TypeOf(Type t) { g.Emit(Op.Ldtoken, t); g.Emit(Op.Call, typeof(Type).GetMethod("GetTypeFromHandle")); }
        bool Literal(object v, Type b) {
            if (b.IsEnum) { v = Convert.ChangeType(v, Enum.GetUnderlyingType(b)); }
            switch (Type.GetTypeCode(v.GetType())) {
                case TypeCode.Boolean: Int((bool)v ? 1 : 0); return true; case TypeCode.Char: Int((char)v); return true; case TypeCode.SByte: Int((sbyte)v); return true; case TypeCode.Byte: Int((byte)v); return true; case TypeCode.Int16: Int((short)v); return true; case TypeCode.UInt16: Int((ushort)v); return true; case TypeCode.Int32: Int((int)v); return true; case TypeCode.UInt32: Int((int)(uint)v); return true;
                case TypeCode.Int64: g.Emit(Op.Ldc_I8, (long)v); return true; case TypeCode.UInt64: g.Emit(Op.Ldc_I8, (long)(ulong)v); return true; case TypeCode.Single: g.Emit(Op.Ldc_R4, (float)v); return true; case TypeCode.Double: g.Emit(Op.Ldc_R8, (double)v); return true;
                case TypeCode.Decimal: { int[] d = decimal.GetBits((decimal)v); Int(d[0]); Int(d[1]); Int(d[2]); Int(d[3] < 0 ? 1 : 0); Int(d[3] >> 16 & 255); g.Emit(Op.Newobj, typeof(decimal).GetConstructor(new[] { typeof(int), typeof(int), typeof(int), typeof(bool), typeof(byte) })); return true; }
            }
            return false;
        }

        // ---- 자리(주소) ----
        /// 값 형식의 메서드를 부르거나 ref로 넘기려면 값이 놓인 자리가 있어야 한다. 제자리가 없으면 옮겨 담는다
        void Addr(Expression e, List<Action> back) {
            switch (e.NodeType) {
                case K.Parameter: { ParameterExpression p = (ParameterExpression)e; Slot s = _v[p]; if (s.Box) { g.Emit(Op.Ldloc, s.L); g.Emit(Op.Ldflda, BoxOf(p).GetField("Value")); } else if (s.L != null) g.Emit(Op.Ldloca, s.L); else if (s.Ref) Arg(s.Arg); else g.Emit(Op.Ldarga, (short)s.Arg); return; }
                case K.ArrayIndex: { BinaryExpression b = (BinaryExpression)e; Emit(b.Left); Emit(b.Right); g.Emit(Op.Readonly); g.Emit(Op.Ldelema, e.Type); return; }
                case K.Unbox: Emit(((UnaryExpression)e).Operand); g.Emit(Op.Unbox, e.Type); return;
                case K.MemberAccess: {
                    MemberExpression m = (MemberExpression)e; FieldInfo f = m.Member as FieldInfo;
                    if (f != null && !f.IsLiteral) { if (f.IsStatic) g.Emit(Op.Ldsflda, f); else { Owner(m.Expression); g.Emit(Op.Ldflda, f); } return; }
                    PropertyInfo p = m.Member as PropertyInfo; if (p == null || back == null || !p.CanWrite) break; LocalBuilder o = null;
                    if (m.Expression != null) { Owner(m.Expression); g.Emit(Op.Dup); o = Keep(OwnerType(m.Expression)); } CallM(p.GetGetMethod(true), m.Expression); LocalBuilder v = Keep(e.Type); g.Emit(Op.Ldloca, v);
                    back.Add(() => { if (o != null) g.Emit(Op.Ldloc, o); g.Emit(Op.Ldloc, v); CallM(p.GetSetMethod(true), m.Expression); }); return;
                }
                case K.Index: {
                    IndexExpression x = (IndexExpression)e; if (x.Indexer == null) { Emit(x.Object); Cells(x.Arguments); if (x.Arguments.Count == 1) { g.Emit(Op.Readonly); g.Emit(Op.Ldelema, e.Type); } else g.Emit(Op.Call, Multi(x.Object.Type, "Address", e.Type.MakeByRefType(), null)); return; }
                    if (back == null || !x.Indexer.CanWrite) break; LocalBuilder o = null; List<LocalBuilder> a = new List<LocalBuilder>();
                    if (x.Object != null) { Owner(x.Object); g.Emit(Op.Dup); o = Keep(OwnerType(x.Object)); } foreach (Expression i in x.Arguments) { Emit(i); g.Emit(Op.Dup); a.Add(Keep(i.Type)); }
                    CallM(x.Indexer.GetGetMethod(true), x.Object); LocalBuilder v = Keep(e.Type); g.Emit(Op.Ldloca, v); back.Add(() => { if (o != null) g.Emit(Op.Ldloc, o); foreach (LocalBuilder i in a) g.Emit(Op.Ldloc, i); g.Emit(Op.Ldloc, v); CallM(x.Indexer.GetSetMethod(true), x.Object); }); return;
                }
                case K.Call: { MethodCallExpression c = (MethodCallExpression)e; if (c._cell == null) break; Emit(c.Object); Cells(c.Arguments); g.Emit(Op.Call, Multi(c.Object.Type, "Address", e.Type.MakeByRefType(), null)); return; }
            }
            Emit(e); g.Emit(Op.Ldloca, Keep(e.Type));
        }
        static Type OwnerType(Expression o) { return o.Type.IsValueType ? o.Type.MakeByRefType() : o.Type; }
        void Owner(Expression o) { if (o.Type.IsValueType) Addr(o, null); else Emit(o); }
        void Finish(List<Action> back, Type t) { if (back.Count == 0) return; LocalBuilder r = t == typeof(void) ? null : Keep(t); foreach (Action a in back) a(); if (r != null) g.Emit(Op.Ldloc, r); }
        void Args(ParameterInfo[] p, IList<Expression> a, List<Action> back) { for (int i = 0; i < a.Count; i++) if (p[i].ParameterType.IsByRef) Addr(a[i], back); else Emit(a[i]); }
        void CallM(MethodInfo m, Expression o) { if (m.IsStatic) { g.Emit(Op.Call, m); return; } if (o != null && o.Type.IsValueType) { if (m.DeclaringType.IsValueType) { g.Emit(Op.Call, m); return; } g.Emit(Op.Constrained, o.Type); } g.Emit(Op.Callvirt, m); }
        void CallTo(MethodCallExpression c) {
            if (c._cell != null) { Emit(c.Object); Cells(c.Arguments); g.Emit(Op.Call, Multi(c.Object.Type, "Get", c._cell, null)); return; }
            List<Action> back = new List<Action>(); if (c.Object != null) Owner(c.Object); Args(c.Method.GetParameters(), c.Arguments, back); CallM(c.Method, c.Object); Finish(back, c.Type);
        }
        void Member(MemberExpression m) {
            FieldInfo f = m.Member as FieldInfo; if (f == null) { if (m.Expression != null) Owner(m.Expression); CallM(((PropertyInfo)m.Member).GetGetMethod(true), m.Expression); return; }
            if (f.IsLiteral) { object v = f.GetRawConstantValue(); if (v != null && f.FieldType.IsEnum) v = Enum.ToObject(f.FieldType, v); Constant(v, f.FieldType); return; } if (f.IsStatic) g.Emit(Op.Ldsfld, f); else { Owner(m.Expression); g.Emit(Op.Ldfld, f); }
        }
        static Type[] Ints(int n) { Type[] t = new Type[n]; for (int i = 0; i < n; i++) t[i] = typeof(int); return t; }
        void Cells(IList<Expression> a) { foreach (Expression e in a) { Emit(e); if (a.Count > 1) Num(e.Type, typeof(int), true); } }
        static MethodInfo Multi(Type a, string n, Type r, Type set) { List<Type> p = new List<Type>(Ints(a.GetArrayRank())); if (set != null) p.Add(set); return Compiler.Home.GetArrayMethod(a, n, CallingConventions.HasThis, r, p.ToArray()); }
        void Index(IndexExpression x) {
            if (x.Indexer != null) { if (x.Object != null) Owner(x.Object); List<Action> back = new List<Action>(); MethodInfo m = x.Indexer.GetGetMethod(true); Args(m.GetParameters(), x.Arguments, back); CallM(m, x.Object); Finish(back, x.Type); return; }
            Emit(x.Object); Cells(x.Arguments); if (x.Arguments.Count == 1) g.Emit(Op.Ldelem, x.Type); else g.Emit(Op.Call, Multi(x.Object.Type, "Get", x.Type, null));
        }
        void Assign(BinaryExpression b, bool want) {
            Expression l = b.Left; ParameterExpression p = l as ParameterExpression; LocalBuilder keep = null;
            if (p != null) {
                Slot s = _v[p]; Emit(b.Right); if (want) g.Emit(Op.Dup);
                if (s.Box) { LocalBuilder v = Keep(p.Type); g.Emit(Op.Ldloc, s.L); g.Emit(Op.Ldloc, v); g.Emit(Op.Stfld, BoxOf(p).GetField("Value")); }
                else if (s.L != null) g.Emit(Op.Stloc, s.L); else if (s.Ref) { LocalBuilder v = Keep(p.Type); Arg(s.Arg); g.Emit(Op.Ldloc, v); g.Emit(Op.Stobj, p.Type); } else g.Emit(Op.Starg, (short)s.Arg); return;
            }
            MemberExpression m = l as MemberExpression;
            if (m != null) { if (m.Expression != null) Owner(m.Expression); Emit(b.Right); if (want) { g.Emit(Op.Dup); keep = Keep(l.Type); } FieldInfo f = m.Member as FieldInfo; if (f == null) CallM(((PropertyInfo)m.Member).GetSetMethod(true), m.Expression); else g.Emit(f.IsStatic ? Op.Stsfld : Op.Stfld, f); }
            else {
                IndexExpression x = (IndexExpression)l; if (x.Object != null) Owner(x.Object); if (x.Indexer == null) Cells(x.Arguments); else foreach (Expression i in x.Arguments) Emit(i); Emit(b.Right); if (want) { g.Emit(Op.Dup); keep = Keep(l.Type); }
                if (x.Indexer != null) CallM(x.Indexer.GetSetMethod(true), x.Object); else if (x.Arguments.Count == 1) g.Emit(Op.Stelem, x.Type); else g.Emit(Op.Call, Multi(x.Object.Type, "Set", typeof(void), x.Type));
            }
            if (keep != null) g.Emit(Op.Ldloc, keep);
        }

        // ---- 흐름 ----
        void Jump(Expression e, bool on, Label to) {
            if (e.NodeType == K.Not && ((UnaryExpression)e).Method == null && e.Type == typeof(bool)) { Jump(((UnaryExpression)e).Operand, !on, to); return; }
            if (e.NodeType == K.AndAlso || e.NodeType == K.OrElse) { BinaryExpression b = (BinaryExpression)e; bool or = e.NodeType == K.OrElse; if (or == on) { Jump(b.Left, on, to); Jump(b.Right, on, to); } else { Label past = g.DefineLabel(); Jump(b.Left, !on, past); Jump(b.Right, on, to); g.MarkLabel(past); } return; }
            Emit(e); g.Emit(on ? Op.Brtrue : Op.Brfalse, to);
        }
        Slot New(ParameterExpression p) { Slot s = new Slot { Box = _j.S.Boxed.Contains(p) }; s.L = g.DeclareLocal(s.Box ? BoxOf(p) : p.Type); if (s.Box) { g.Emit(Op.Newobj, BoxOf(p).GetConstructor(Type.EmptyTypes)); g.Emit(Op.Stloc, s.L); } return s; }
        void Block(BlockExpression b) { Dictionary<ParameterExpression, Slot> old = _v; if (b.Variables.Count > 0) { _v = new Dictionary<ParameterExpression, Slot>(_v); foreach (ParameterExpression p in b.Variables) _v[p] = New(p); } int n = b.Expressions.Count; for (int i = 0; i < n - 1; i++) Void(b.Expressions[i]); As(b.Expressions[n - 1], b.Type); _v = old; }
        Place At(LabelTarget t) { Place p; if (!_labels.TryGetValue(t, out p)) _labels[t] = p = new Place { At = g.DefineLabel(), V = t.Type == typeof(void) ? null : g.DeclareLocal(t.Type) }; return p; }
        void Mark(LabelTarget t) { g.MarkLabel(At(t).At); } void Load(LabelTarget t) { if (t.Type != typeof(void)) g.Emit(Op.Ldloc, At(t).V); }
        void Part(Expression e, Type t, LocalBuilder r) { object at = _at; _at = e; As(e, t); if (r != null) g.Emit(Op.Stloc, r); _at = at; }
        void Try(TryExpression t) {
            LocalBuilder r = t.Type == typeof(void) ? null : g.DeclareLocal(t.Type); g.BeginExceptionBlock(); Part(t.Body, t.Type, r); Dictionary<ParameterExpression, Slot> old = _v;
            foreach (CatchBlock c in t.Handlers) {
                Slot s = null;
                if (c.Filter != null) {
                    g.BeginExceptFilterBlock(); Label ok = g.DefineLabel(), end = g.DefineLabel(); g.Emit(Op.Isinst, c.Test); g.Emit(Op.Dup); g.Emit(Op.Brtrue, ok); g.Emit(Op.Pop); Int(0); g.Emit(Op.Br, end); g.MarkLabel(ok); Caught(c, ref s, old); Part(c.Filter, typeof(bool), null); g.MarkLabel(end); g.BeginCatchBlock(null); g.Emit(Op.Pop);
                } else { g.BeginCatchBlock(c.Test); Caught(c, ref s, old); }
                Part(c.Body, t.Type, r); _v = old;
            }
            if (t.Finally != null) { g.BeginFinallyBlock(); Part(t.Finally, typeof(void), null); } else if (t.Fault != null) { g.BeginFaultBlock(); Part(t.Fault, typeof(void), null); }
            g.EndExceptionBlock(); if (r != null) g.Emit(Op.Ldloc, r);
        }
        void Caught(CatchBlock c, ref Slot s, Dictionary<ParameterExpression, Slot> old) { if (c.Variable == null) { g.Emit(Op.Pop); return; } LocalBuilder x = Keep(c.Test); s = New(c.Variable); if (s.Box) { g.Emit(Op.Ldloc, s.L); g.Emit(Op.Ldloc, x); g.Emit(Op.Stfld, BoxOf(c.Variable).GetField("Value")); } else { g.Emit(Op.Ldloc, x); g.Emit(Op.Stloc, s.L); } _v = new Dictionary<ParameterExpression, Slot>(old); _v[c.Variable] = s; }

        // ---- 안쪽 람다 ----
        void Boxes(IList<ParameterExpression> l) { Int(l.Count); g.Emit(Op.Newarr, typeof(object)); for (int i = 0; i < l.Count; i++) { g.Emit(Op.Dup); Int(i); g.Emit(Op.Ldloc, _v[l[i]].L); g.Emit(Op.Stelem_Ref); } }
        void Lambda(LambdaExpression l) {
            MethodBuilder m = _j.T.DefineMethod("<" + (string.IsNullOrEmpty(l.Name) ? "ExpressionCompilerImplementationDetails" : l.Name) + ">{" + _j.N++ + "}lambda_method", (_j.Pool == null ? MethodAttributes.Private : MethodAttributes.Public) | MethodAttributes.Static, l.ReturnType, Compiler.Args(l, true)); new Body(_j, l, m, true).Write();
            if (_j.Pool == null) g.Emit(Op.Ldnull); else { g.Emit(Op.Ldarg_0); g.Emit(Op.Ldfld, Consts); } Boxes(_j.S.Free[l]); g.Emit(Op.Newobj, typeof(Closure).GetConstructors()[0]); g.Emit(Op.Ldftn, m); g.Emit(Op.Newobj, l.Type.GetConstructors()[0]);
        }
        void Quote(UnaryExpression q) {
            ParameterExpression[] f = _j.S.Free[q]; if (f.Length == 0) { Constant(q.Operand, q.Type); return; } if (_j.Pool == null) throw new InvalidOperationException("CompileToMethod cannot compile constant '" + q.Operand + "' because it is a non-trivial value, such as a live object. Instead, create an expression tree that can construct this value.");
            int i = _j.Pool.Count; _j.Pool.Add(new KeyValuePair<Expression, ParameterExpression[]>(q.Operand, f)); g.Emit(Op.Ldarg_0); g.Emit(Op.Ldfld, Consts); Int(i); Boxes(f); g.Emit(Op.Call, typeof(Compiler).GetMethod("Quoted")); g.Emit(Op.Castclass, q.Type);
        }

        // ---- 셈 ----
        static TypeCode Code(Type t) { return t.IsEnum ? Type.GetTypeCode(Enum.GetUnderlyingType(t)) : t == typeof(IntPtr) ? TypeCode.Int64 : t == typeof(UIntPtr) ? TypeCode.UInt64 : Type.GetTypeCode(t); }
        static bool Unsigned(TypeCode c) { return c == TypeCode.Byte || c == TypeCode.UInt16 || c == TypeCode.UInt32 || c == TypeCode.UInt64 || c == TypeCode.Char || c == TypeCode.Boolean; }
        static bool Real(TypeCode c) { return c == TypeCode.Single || c == TypeCode.Double; }
        void Binary(BinaryExpression b) {
            Expression l = b.Left, r = b.Right; if (b.Method != null) { ParameterInfo[] p = b.Method.GetParameters(); Emit(l); Emit(r); g.Emit(Op.Call, b.Method); return; }
            Emit(l); Emit(r); TypeCode c = Code(l.Type); bool un = Unsigned(c), real = Real(c);
            switch (b.NodeType) {
                case K.Equal: g.Emit(Op.Ceq); return; case K.NotEqual: g.Emit(Op.Ceq); Int(0); g.Emit(Op.Ceq); return;
                case K.LessThan: g.Emit(un ? Op.Clt_Un : Op.Clt); return; case K.GreaterThan: g.Emit(un ? Op.Cgt_Un : Op.Cgt); return;
                case K.LessThanOrEqual: g.Emit(un != real ? Op.Cgt_Un : Op.Cgt); Int(0); g.Emit(Op.Ceq); return; case K.GreaterThanOrEqual: g.Emit(un != real ? Op.Clt_Un : Op.Clt); Int(0); g.Emit(Op.Ceq); return;
                case K.Add: g.Emit(Op.Add); break; case K.Subtract: g.Emit(Op.Sub); break; case K.Multiply: g.Emit(Op.Mul); break; case K.Divide: g.Emit(un ? Op.Div_Un : Op.Div); break; case K.Modulo: g.Emit(un ? Op.Rem_Un : Op.Rem); break;
                case K.AddChecked: g.Emit(real ? Op.Add : un ? Op.Add_Ovf_Un : Op.Add_Ovf); Num(l.Type, b.Type, true, true); return; case K.SubtractChecked: g.Emit(real ? Op.Sub : un ? Op.Sub_Ovf_Un : Op.Sub_Ovf); Num(l.Type, b.Type, true, true); return; case K.MultiplyChecked: g.Emit(real ? Op.Mul : un ? Op.Mul_Ovf_Un : Op.Mul_Ovf); Num(l.Type, b.Type, true, true); return;
                case K.And: g.Emit(Op.And); return; case K.Or: g.Emit(Op.Or); return; case K.ExclusiveOr: g.Emit(Op.Xor); return;
                case K.LeftShift: case K.RightShift: Int(c == TypeCode.Int64 || c == TypeCode.UInt64 ? 63 : 31); g.Emit(Op.And); g.Emit(b.NodeType == K.LeftShift ? Op.Shl : un ? Op.Shr_Un : Op.Shr); break;
                default: throw new InvalidOperationException("Unhandled binary: " + b.NodeType);
            }
            Num(l.Type, b.Type, false, true);
        }
        void Unary(UnaryExpression u) {
            Expression o = u.Operand; Type t = u.Type;
            switch (u.NodeType) {
                case K.Throw: if (o == null) g.Emit(Op.Rethrow); else { Emit(o); g.Emit(Op.Throw); } Zero(t); return;
                case K.ArrayLength: Emit(o); g.Emit(Op.Ldlen); g.Emit(Op.Conv_I4); return;
                case K.Unbox: Emit(o); g.Emit(Op.Unbox_Any, t); return;
                case K.TypeAs: Emit(o); if (o.Type.IsValueType) g.Emit(Op.Box, o.Type); g.Emit(Op.Isinst, t); if (t.IsValueType) g.Emit(Op.Unbox_Any, t); return;
                case K.Convert: case K.ConvertChecked: Convert_(o, t, u.NodeType == K.ConvertChecked); return;
                case K.UnaryPlus: Emit(o); return;
                case K.Negate: Emit(o); g.Emit(Op.Neg); Num(o.Type, t, false, true); return;
                case K.NegateChecked: { TypeCode c = Code(t); if (Real(c)) { Emit(o); g.Emit(Op.Neg); return; } Int(0); if (c == TypeCode.Int64) g.Emit(Op.Conv_I8); Emit(o); g.Emit(Op.Sub_Ovf); Num(o.Type, t, true, true); return; }
                case K.Not: Emit(o); if (t == typeof(bool)) { Int(0); g.Emit(Op.Ceq); return; } g.Emit(Op.Not); Num(o.Type, t, false, true); return;
                case K.OnesComplement: Emit(o); g.Emit(Op.Not); Num(o.Type, t, false, true); return;
                case K.IsTrue: Emit(o); return; case K.IsFalse: Emit(o); Int(0); g.Emit(Op.Ceq); return;
                case K.Increment: case K.Decrement: Emit(o); Literal(Convert.ChangeType(1, t), t); g.Emit(u.NodeType == K.Increment ? Op.Add : Op.Sub); Num(o.Type, t, false, true); return;
            }
            throw new InvalidOperationException("Unhandled unary: " + u.NodeType);
        }
        void Convert_(Expression o, Type t, bool ck) {
            if (t == typeof(void)) { Void(o); return; } Type s = o.Type; Emit(o); if (s == t) return;
            if (!t.IsValueType) { if (s.IsValueType) { g.Emit(Op.Box, s); if (t != typeof(object) && t != typeof(ValueType) && t != typeof(Enum)) g.Emit(Op.Castclass, t); } else if (!t.IsAssignableFrom(s)) g.Emit(Op.Castclass, t); return; }
            if (!s.IsValueType) { g.Emit(Op.Unbox_Any, t); return; }
            if (Expression.Lifts(t)) { g.Emit(Op.Newobj, t.GetConstructor(new[] { Expression.Bare(t) })); return; }
            Num(s, t, ck);
        }
        /// 수를 다른 수로. small이면 셈 결과를 작은 정수 칸에 맞춘다(스택에서는 int로 셈하므로)
        void Num(Type from, Type to, bool ck, bool small = false) {
            TypeCode a = Code(from), b = Code(to); if (a == b && !small) return; if (small && (b == TypeCode.Int32 || b == TypeCode.UInt32 || b == TypeCode.Int64 || b == TypeCode.UInt64 || Real(b))) return; bool un = Unsigned(a);
            switch (b) {
                case TypeCode.Single: if (un) g.Emit(Op.Conv_R_Un); g.Emit(Op.Conv_R4); return; case TypeCode.Double: if (un) g.Emit(Op.Conv_R_Un); g.Emit(Op.Conv_R8); return;
                case TypeCode.SByte: g.Emit(ck ? un ? Op.Conv_Ovf_I1_Un : Op.Conv_Ovf_I1 : Op.Conv_I1); return; case TypeCode.Byte: g.Emit(ck ? un ? Op.Conv_Ovf_U1_Un : Op.Conv_Ovf_U1 : Op.Conv_U1); return;
                case TypeCode.Int16: g.Emit(ck ? un ? Op.Conv_Ovf_I2_Un : Op.Conv_Ovf_I2 : Op.Conv_I2); return; case TypeCode.UInt16: case TypeCode.Char: g.Emit(ck ? un ? Op.Conv_Ovf_U2_Un : Op.Conv_Ovf_U2 : Op.Conv_U2); return;
                case TypeCode.Int32: g.Emit(ck ? un ? Op.Conv_Ovf_I4_Un : Op.Conv_Ovf_I4 : Op.Conv_I4); return; case TypeCode.UInt32: g.Emit(ck ? un ? Op.Conv_Ovf_U4_Un : Op.Conv_Ovf_U4 : Op.Conv_U4); return;
                case TypeCode.Int64: g.Emit(ck ? un ? Op.Conv_Ovf_I8_Un : Op.Conv_Ovf_I8 : un ? Op.Conv_U8 : Op.Conv_I8); return; case TypeCode.UInt64: g.Emit(ck ? un ? Op.Conv_Ovf_U8_Un : Op.Conv_Ovf_U8 : un ? Op.Conv_U8 : Op.Conv_I8); return;
            }
        }
    }
}

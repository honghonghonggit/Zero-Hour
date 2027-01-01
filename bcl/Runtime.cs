// 컴파일러가 기대는 것들, 네이티브와의 다리(Marshal, GCHandle), 예외, 그리고 본체가 부르는 도우미(Zh.Rt)
using System.Collections;
using System.Collections.Generic;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Runtime.Serialization;
using System.Text;

namespace Zh {
    using System;
    /// 본체(core/src/il)가 이름으로 찾아 부르는 함수들. 여기 있는 틀은 예외의 지나온 길에 나오지 않는다.
    static class Rt {
        static void Null() { throw new NullReferenceException(); }
        static void NoObject() { throw new ArgumentNullException("obj"); }
        static void Index() { throw new IndexOutOfRangeException(); }
        static void Store() { throw new ArrayTypeMismatchException(); }
        static void Divide() { throw new DivideByZeroException(); }
        static void Overflow() { throw new OverflowException(); }
        static void Memory() { throw new OutOfMemoryException(); }
        static void Finite() { throw new ArithmeticException("Function does not accept floating point Not-a-Number values."); }
        static void Abstract(int t) { throw new MemberAccessException("Cannot create an abstract class."); }
        static void Access(uint a) { throw new AccessViolationException(); }
        static void Cast(int from, int to) {
            if (to == 0) throw new InvalidCastException();
            throw new InvalidCastException("Unable to cast object of type '" + Type.Of(from) + "' to type '" + Type.Of(to) + "'.");
        }
        static void Missing(string what) { throw new MissingMethodException("Method not found: '" + what + "'."); }
        static void NoDll(string dll) { throw new DllNotFoundException("Unable to load DLL '" + dll + "': The specified module could not be found. (Exception from HRESULT: 0x8007007E)"); }
        static void NoEntry(string name, string dll) { throw new EntryPointNotFoundException("Unable to find an entry point named '" + name + "' in DLL '" + dll + "'."); }
        static void TypeInit(string name, Exception inner) { throw new TypeInitializationException(name, inner); }

        [MethodImpl(MethodImplOptions.InternalCall)] static extern object NextDead();
        [MethodImpl(MethodImplOptions.InternalCall)] static extern void Buried();
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int Main(string[] args);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern void AllDead();
        /// 죽은 물건들의 마무리를 부른다.
        internal static void Bury() {
            for (;;) {
                object o = NextDead();
                if (o == null) break;
                FinalizeCall.Run(o);
            }
            Buried();
        }
        static int Start() {
            int r = Main(System.Environment.Arguments());
            System.Environment.Leave();
            AllDead();
            Bury();
            // 돌려주는 것이 없는 Main이면 Environment.ExitCode가 답이다
            return Look.MNum(Look.Entry(1), 5) == typeof(void)._id ? System.Environment.ExitCode : r;
        }
        internal static void Unhandled(object e) {
            System.Environment.Failed = true;
            try { AppDomain.CurrentDomain.Died(e); } catch (Exception) { }
            try { Console.Out.Flush(); } catch (Exception) { }
            string s;
            try { s = e.ToString(); } catch (Exception) { s = e.GetType().ToString(); }
            Console.Error.WriteLine("\r\nUnhandled Exception: " + s);
            System.IO.Native.ExitProcess(0xE0434352);
        }
    }
    static class FinalizeCall { [MethodImpl(MethodImplOptions.InternalCall)] internal static extern void Run(object o); }
}

namespace System {
    [Serializable] public class Exception : ISerializable {
        internal string _message;
        Exception _inner;
        internal string _trace;
        string _help, _source;
        IDictionary _data;
        int _hr = unchecked((int)0x80131500);
        public Exception() { }
        public Exception(string message) { _message = message; }
        public Exception(string message, Exception innerException) { _message = message; _inner = innerException; }
        protected Exception(SerializationInfo info, StreamingContext context) { if (info == null) throw new ArgumentNullException("info"); _message = (string)info.GetValue("Message", typeof(string)); _data = (IDictionary)info.Seek("Data"); _inner = (Exception)info.Seek("InnerException"); _help = (string)info.Seek("HelpURL"); _trace = (string)info.Seek("StackTraceString"); _source = (string)info.Seek("Source"); object h = info.Seek("HResult"); if (h != null) _hr = (int)h; }
        public virtual string Message { get { return _message ?? "Exception of type '" + GetType() + "' was thrown."; } }
        public Exception InnerException { get { return _inner; } }
        public virtual string StackTrace { get { return _trace; } }
        public virtual string HelpLink { get { return _help; } set { _help = value; } }
        public virtual string Source { get { return _source ?? (_trace == null ? null : AppDomain.CurrentDomain.ShortName()); } set { _source = value; } }
        public virtual IDictionary Data { get { return _data ?? (_data = new ListDictionaryInternal()); } }
        public int HResult { get { return _hr; } protected set { _hr = value; } }
        internal void SetHResult(int v) { _hr = v; }
        public MethodBase TargetSite { get { return null; } }
        public virtual Exception GetBaseException() { Exception e = this; while (e.InnerException != null) e = e.InnerException; return e; }
        public virtual void GetObjectData(SerializationInfo info, StreamingContext context) { if (info == null) throw new ArgumentNullException("info"); info.AddValue("ClassName", GetType().ToString(), typeof(string)); info.AddValue("Message", _message, typeof(string)); info.AddValue("Data", _data, typeof(IDictionary)); info.AddValue("InnerException", _inner, typeof(Exception)); info.AddValue("HelpURL", _help, typeof(string)); info.AddValue("StackTraceString", _trace, typeof(string)); info.AddValue("RemoteStackTraceString", null, typeof(string)); info.AddValue("RemoteStackIndex", 0); info.AddValue("ExceptionMethod", null, typeof(string)); info.AddValue("HResult", _hr); info.AddValue("Source", Source, typeof(string)); }
        public new Type GetType() { return base.GetType(); }
        public override string ToString() {
            string m = Message;
            string s = GetType().ToString();
            if (!string.IsNullOrEmpty(m)) s += ": " + m;
            if (_inner != null) s += " ---> " + _inner + "\r\n   --- End of inner exception stack trace ---";
            if (StackTrace != null) s += "\r\n" + StackTrace;
            return s;
        }
    }
    [Serializable] public class ArgumentException : SystemException {
        string _param;
        public ArgumentException() : this("Value does not fall within the expected range.") { }
        public ArgumentException(string message) : base(message) { HResult = unchecked((int)0x80070057); }
        public ArgumentException(string message, Exception inner) : base(message, inner) { HResult = unchecked((int)0x80070057); }
        public ArgumentException(string message, string paramName) : this(message) { _param = paramName; }
        public ArgumentException(string message, string paramName, Exception inner) : this(message, inner) { _param = paramName; }
        protected ArgumentException(SerializationInfo info, StreamingContext context) : base(info, context) { _param = (string)info.Seek("ParamName"); }
        public override void GetObjectData(SerializationInfo info, StreamingContext context) { base.GetObjectData(info, context); info.AddValue("ParamName", _param, typeof(string)); }
        public virtual string ParamName { get { return _param; } }
        public override string Message { get { return string.IsNullOrEmpty(_param) ? base.Message : base.Message + "\r\nParameter name: " + _param; } }
    }
    [Serializable] public class ArgumentNullException : ArgumentException {
        public ArgumentNullException() : base("Value cannot be null.") { HResult = unchecked((int)0x80004003); }
        public ArgumentNullException(string paramName) : base("Value cannot be null.", paramName) { HResult = unchecked((int)0x80004003); }
        public ArgumentNullException(string message, Exception inner) : base(message, inner) { HResult = unchecked((int)0x80004003); }
        public ArgumentNullException(string paramName, string message) : base(message, paramName) { HResult = unchecked((int)0x80004003); }
        protected ArgumentNullException(SerializationInfo info, StreamingContext context) : base(info, context) { }
    }
    [Serializable] public class ArgumentOutOfRangeException : ArgumentException {
        object _actual;
        const string Text = "Specified argument was out of the range of valid values.";
        public ArgumentOutOfRangeException() : base(Text) { HResult = unchecked((int)0x80131502); }
        public ArgumentOutOfRangeException(string paramName) : base(Text, paramName) { HResult = unchecked((int)0x80131502); }
        public ArgumentOutOfRangeException(string paramName, string message) : base(message, paramName) { HResult = unchecked((int)0x80131502); }
        public ArgumentOutOfRangeException(string message, Exception inner) : base(message, inner) { HResult = unchecked((int)0x80131502); }
        public ArgumentOutOfRangeException(string paramName, object actualValue, string message) : base(message, paramName) { _actual = actualValue; HResult = unchecked((int)0x80131502); }
        protected ArgumentOutOfRangeException(SerializationInfo info, StreamingContext context) : base(info, context) { }
        public virtual object ActualValue { get { return _actual; } }
        public override string Message { get { return _actual == null ? base.Message : base.Message + "\r\nActual value was " + _actual + "."; } }
    }
    [Serializable] public class DuplicateWaitObjectException : ArgumentException { public DuplicateWaitObjectException() : base("Duplicate objects in argument.") { } }
    [Serializable] public sealed class TypeInitializationException : SystemException {
        string _name;
        public TypeInitializationException(string fullTypeName, Exception innerException) : base("The type initializer for '" + fullTypeName + "' threw an exception.", innerException) { _name = fullTypeName; HResult = unchecked((int)0x80131534); }
        public string TypeName { get { return _name; } }
    }
    [Serializable] public class ObjectDisposedException : InvalidOperationException {
        string _name;
        public ObjectDisposedException(string objectName) : this(objectName, "Cannot access a disposed object.") { }
        public ObjectDisposedException(string objectName, string message) : base(message) { _name = objectName; HResult = unchecked((int)0x80131622); }
        public ObjectDisposedException(string message, Exception inner) : base(message, inner) { HResult = unchecked((int)0x80131622); }
        public string ObjectName { get { return _name ?? ""; } }
        public override string Message { get { return string.IsNullOrEmpty(_name) ? base.Message : base.Message + "\r\nObject name: '" + _name + "'."; } }
    }
    [Serializable] public class OperationCanceledException : SystemException {
        Threading.CancellationToken _token;
        public OperationCanceledException() : this("The operation was canceled.") { }
        public OperationCanceledException(string message) : base(message) { HResult = unchecked((int)0x8013153B); }
        public OperationCanceledException(string message, Exception inner) : base(message, inner) { HResult = unchecked((int)0x8013153B); }
        public OperationCanceledException(Threading.CancellationToken token) : this() { _token = token; }
        public OperationCanceledException(string message, Threading.CancellationToken token) : this(message) { _token = token; }
        public OperationCanceledException(string message, Exception inner, Threading.CancellationToken token) : this(message, inner) { _token = token; }
        protected OperationCanceledException(SerializationInfo info, StreamingContext context) : base(info, context) { }
        public Threading.CancellationToken CancellationToken { get { return _token; } }
    }
    [Serializable] public class BadImageFormatException : SystemException {
        public BadImageFormatException(string message, Exception inner) : base(message, inner) { HResult = unchecked((int)0x8007000B); }
        public BadImageFormatException(string message, string fileName, Exception inner) : base(message, inner) { _file = fileName; HResult = unchecked((int)0x8007000B); }
        public string FusionLog { get { return null; } }

        string _file;
        public BadImageFormatException() : base("Format of the executable (.exe) or library (.dll) is invalid.") { }
        public BadImageFormatException(string message) : base(message) { }
        public BadImageFormatException(string message, string fileName) : base(message) { _file = fileName; }
        public string FileName { get { return _file; } }
    }
    [Serializable] public class AggregateException : Exception {
        System.Collections.ObjectModel.ReadOnlyCollection<Exception> _all;
        public AggregateException() : this("One or more errors occurred.") { }
        public AggregateException(string message) : this(message, new Exception[0]) { }
        public AggregateException(params Exception[] innerExceptions) : this("One or more errors occurred.", innerExceptions) { }
        public AggregateException(IEnumerable<Exception> innerExceptions) : this("One or more errors occurred.", innerExceptions) { }
        public AggregateException(string message, Exception inner) : this(message, new Exception[] { inner }) { }
        public AggregateException(string message, IEnumerable<Exception> innerExceptions) : this(message, new List<Exception>(innerExceptions).ToArray()) { }
        public AggregateException(string message, params Exception[] innerExceptions) : base(message, innerExceptions.Length > 0 ? innerExceptions[0] : null) { _all = new System.Collections.ObjectModel.ReadOnlyCollection<Exception>((Exception[])innerExceptions.Clone()); }
        public System.Collections.ObjectModel.ReadOnlyCollection<Exception> InnerExceptions { get { return _all; } }
        public AggregateException Flatten() {
            List<Exception> r = new List<Exception>();
            List<AggregateException> todo = new List<AggregateException>();
            todo.Add(this);
            for (int i = 0; i < todo.Count; i++)
                foreach (Exception e in todo[i]._all) {
                    AggregateException a = e as AggregateException;
                    if (a != null) todo.Add(a); else r.Add(e);
                }
            return new AggregateException(Message, r);
        }
        public void Handle(Func<Exception, bool> predicate) {
            List<Exception> left = null;
            foreach (Exception e in _all) if (!predicate(e)) (left ?? (left = new List<Exception>())).Add(e);
            if (left != null) throw new AggregateException(Message, left);
        }
        public override Exception GetBaseException() {
            Exception e = this;
            AggregateException a = this;
            while (a != null && a._all.Count == 1) { e = a._all[0]; a = e as AggregateException; }
            return e;
        }
        public override string ToString() {
            string s = base.ToString();
            for (int i = 0; i < _all.Count; i++) s += "\r\n---> (Inner Exception #" + i + ") " + _all[i] + "<---\r\n";
            return s;
        }
    }
}
namespace System.IO {
    [Serializable] public class FileNotFoundException : IOException {
        public string FusionLog { get { return null; } }
        public override string Message { get { return _message ?? (_message = "Could not load file or assembly '" + _file + "' or one of its dependencies. The system cannot find the file specified."); } }

        string _file;
        public FileNotFoundException() : base("Unable to find the specified file.") { HResult = unchecked((int)0x80070002); }
        public FileNotFoundException(string message) : base(message) { HResult = unchecked((int)0x80070002); }
        public FileNotFoundException(string message, Exception inner) : base(message, inner) { HResult = unchecked((int)0x80070002); }
        public FileNotFoundException(string message, string fileName) : base(message) { _file = fileName; HResult = unchecked((int)0x80070002); }
        public FileNotFoundException(string message, string fileName, Exception inner) : base(message, inner) { _file = fileName; HResult = unchecked((int)0x80070002); }
        public string FileName { get { return _file; } }
        public override string ToString() {
            string s = GetType() + ": " + Message;
            if (!string.IsNullOrEmpty(_file)) s += "\r\nFile name: '" + _file + "'";
            if (InnerException != null) s += " ---> " + InnerException;
            return StackTrace == null ? s : s + "\r\n" + StackTrace;
        }
    }
    [Serializable] public class FileLoadException : IOException {
        string _file;
        public FileLoadException() : base("Could not load the specified file.") { HResult = unchecked((int)0x80131621); }
        public FileLoadException(string message) : base(message) { HResult = unchecked((int)0x80131621); }
        public FileLoadException(string message, Exception inner) : base(message, inner) { HResult = unchecked((int)0x80131621); }
        public FileLoadException(string message, string fileName) : base(message) { _file = fileName; HResult = unchecked((int)0x80131621); }
        public FileLoadException(string message, string fileName, Exception inner) : base(message, inner) { _file = fileName; HResult = unchecked((int)0x80131621); }
        public string FileName { get { return _file; } }
        public string FusionLog { get { return null; } }
    }
}
namespace System.Reflection {
    [Serializable] public sealed class TargetInvocationException : ApplicationException {
        public TargetInvocationException(Exception inner) : base("Exception has been thrown by the target of an invocation.", inner) { HResult = unchecked((int)0x80131604); }
        public TargetInvocationException(string message, Exception inner) : base(message, inner) { HResult = unchecked((int)0x80131604); }
    }
    [Serializable] public sealed class ReflectionTypeLoadException : SystemException {
        Type[] _t; Exception[] _e;
        public ReflectionTypeLoadException(Type[] classes, Exception[] exceptions) : base("Unable to load one or more of the requested types. Retrieve the LoaderExceptions property for more information.") { _t = classes; _e = exceptions; }
        public Type[] Types { get { return _t; } }
        public Exception[] LoaderExceptions { get { return _e; } }
    }
}

namespace System.Runtime.CompilerServices {
    [Flags] public enum MethodImplOptions { Unmanaged = 4, NoInlining = 8, ForwardRef = 16, Synchronized = 32, NoOptimization = 64, PreserveSig = 128, AggressiveInlining = 256, InternalCall = 4096 }
    [AttributeUsage(AttributeTargets.Method | AttributeTargets.Constructor, Inherited = false)] public sealed class MethodImplAttribute : Attribute { public MethodImplAttribute(MethodImplOptions options) { } public MethodImplAttribute(short value) { } public MethodImplAttribute() { } }
    public sealed class ExtensionAttribute : Attribute { }
    public class CompilerGeneratedAttribute : Attribute { }
    public sealed class CompilationRelaxationsAttribute : Attribute { public CompilationRelaxationsAttribute(int relaxations) { } }
    public sealed class RuntimeCompatibilityAttribute : Attribute { public bool WrapNonExceptionThrows { get; set; } }
    public sealed class IndexerNameAttribute : Attribute { public IndexerNameAttribute(string indexerName) { } }
    public sealed class InternalsVisibleToAttribute : Attribute { public InternalsVisibleToAttribute(string assemblyName) { } }
    public sealed class DecimalConstantAttribute : Attribute {
        decimal _v;
        public DecimalConstantAttribute(byte scale, byte sign, uint hi, uint mid, uint low) { _v = new decimal((int)low, (int)mid, (int)hi, sign != 0, scale); }
        public DecimalConstantAttribute(byte scale, byte sign, int hi, int mid, int low) { _v = new decimal(low, mid, hi, sign != 0, scale); }
        public decimal Value { get { return _v; } }
    }
    public sealed class DateTimeConstantAttribute : Attribute { public DateTimeConstantAttribute(long ticks) { } }
    public class StateMachineAttribute : Attribute { public StateMachineAttribute(Type stateMachineType) { StateMachineType = stateMachineType; } public Type StateMachineType { get; private set; } }
    public sealed class AsyncStateMachineAttribute : StateMachineAttribute { public AsyncStateMachineAttribute(Type t) : base(t) { } }
    public sealed class IteratorStateMachineAttribute : StateMachineAttribute { public IteratorStateMachineAttribute(Type t) : base(t) { } }
    public sealed class CallerMemberNameAttribute : Attribute { }
    public sealed class CallerFilePathAttribute : Attribute { }
    public sealed class CallerLineNumberAttribute : Attribute { }
    public sealed class UnsafeValueTypeAttribute : Attribute { }
    public sealed class FixedBufferAttribute : Attribute { public FixedBufferAttribute(Type elementType, int length) { } }
    public sealed class DynamicAttribute : Attribute { public DynamicAttribute() { } public DynamicAttribute(bool[] flags) { } }
    public sealed class TupleElementNamesAttribute : Attribute { public TupleElementNamesAttribute(string[] names) { } }
    public sealed class IsReadOnlyAttribute : Attribute { }
    public sealed class IsByRefLikeAttribute : Attribute { }
    public sealed class ReferenceAssemblyAttribute : Attribute { }
    public static class IsVolatile { }
    public static class IsConst { }
    public static class RuntimeFeature { public const string PortablePdb = "PortablePdb"; }
    public interface IStrongBox { object Value { get; set; } }
    public class StrongBox<T> : IStrongBox { public T Value; public StrongBox() { } public StrongBox(T value) { Value = value; } object IStrongBox.Value { get { return Value; } set { Value = (T)value; } } }
    public static class FormattableStringFactory { public static FormattableString Create(string format, params object[] arguments) { return new Simple(format, arguments); } class Simple : FormattableString { string _f; object[] _a; public Simple(string f, object[] a) { _f = f; _a = a; } public override string Format { get { return _f; } } public override object[] GetArguments() { return _a; } public override int ArgumentCount { get { return _a.Length; } } public override object GetArgument(int i) { return _a[i]; } public override string ToString(IFormatProvider p) { return string.Format(p, _f, _a); } } }

    public static unsafe class RuntimeHelpers {
        // 글자 내용이 물건의 시작에서 얼마나 떨어져 있는가(core/src/il/compile.rs의 CHARS)
        public static int OffsetToStringData { get { return 12; } }
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern void InitializeArray(Array array, RuntimeFieldHandle fldHandle);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern int GetHashCode(object o);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern bool SameBytes(object a, object b);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern object[] Fields(object o);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern object Blank(int type);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern void Prepare(int type);
        public new static bool Equals(object a, object b) { return a == b || a != null && b != null && a is ValueType && a.GetType() == b.GetType() && SameBytes(a, b); }
        public static object GetObjectValue(object o) { return o; }
        public static object GetUninitializedObject(Type t) { return Blank(t._id); }
        public static void RunClassConstructor(RuntimeTypeHandle type) { Prepare((int)type._v); }
        public static void PrepareConstrainedRegions() { }
        public static void PrepareMethod(RuntimeMethodHandle method) { }
        public static void PrepareDelegate(Delegate d) { }
        public static void EnsureSufficientExecutionStack() { }
        public static bool IsReferenceOrContainsReferences<T>() { return true; }
        public delegate void TryCode(object userData);
        public delegate void CleanupCode(object userData, bool exceptionThrown);
    }
    public sealed class ConditionalWeakTable<TKey, TValue> where TKey : class where TValue : class {
        // 열쇠가 죽으면 짝도 버려야 하지만, 여기서는 표가 살아 있는 동안 함께 산다
        Dictionary<int, List<KeyValuePair<TKey, TValue>>> _d = new Dictionary<int, List<KeyValuePair<TKey, TValue>>>();
        public delegate TValue CreateValueCallback(TKey key);
        public bool TryGetValue(TKey key, out TValue value) {
            List<KeyValuePair<TKey, TValue>> l;
            lock (_d) if (_d.TryGetValue(RuntimeHelpers.GetHashCode(key), out l)) foreach (KeyValuePair<TKey, TValue> p in l) if ((object)p.Key == key) { value = p.Value; return true; }
            value = null;
            return false;
        }
        public void Add(TKey key, TValue value) {
            TValue old;
            if (TryGetValue(key, out old)) throw new ArgumentException("An item with the same key has already been added.");
            lock (_d) { List<KeyValuePair<TKey, TValue>> l; int h = RuntimeHelpers.GetHashCode(key); if (!_d.TryGetValue(h, out l)) _d[h] = l = new List<KeyValuePair<TKey, TValue>>(); l.Add(new KeyValuePair<TKey, TValue>(key, value)); }
        }
        public bool Remove(TKey key) { lock (_d) { List<KeyValuePair<TKey, TValue>> l; return _d.TryGetValue(RuntimeHelpers.GetHashCode(key), out l) && l.RemoveAll(p => (object)p.Key == key) > 0; } }
        public TValue GetValue(TKey key, CreateValueCallback make) { TValue v; if (!TryGetValue(key, out v)) Add(key, v = make(key)); return v; }
        public TValue GetOrCreateValue(TKey key) { return GetValue(key, k => Activator.CreateInstance<TValue>()); }
    }
}
namespace System { public abstract class FormattableString : IFormattable {
    public abstract string Format { get; } public abstract object[] GetArguments(); public abstract int ArgumentCount { get; } public abstract object GetArgument(int index); public abstract string ToString(IFormatProvider p);
    string IFormattable.ToString(string f, IFormatProvider p) { return ToString(p); }
    public static string Invariant(FormattableString s) { return s.ToString(Globalization.CultureInfo.InvariantCulture); }
    public override string ToString() { return ToString(Globalization.CultureInfo.CurrentCulture); }
} }
namespace System.Runtime.ConstrainedExecution {
    public abstract class CriticalFinalizerObject { protected CriticalFinalizerObject() { } ~CriticalFinalizerObject() { } }
    public enum Consistency { MayCorruptProcess, MayCorruptAppDomain, MayCorruptInstance, WillNotCorruptState }
    public enum Cer { None, MayFail, Success }
    public sealed class ReliabilityContractAttribute : Attribute { public ReliabilityContractAttribute(Consistency consistencyGuarantee, Cer cer) { } }
}
namespace System.Runtime.ExceptionServices {
    public sealed class ExceptionDispatchInfo {
        Exception _e; string _t;
        ExceptionDispatchInfo(Exception e) { _e = e; _t = e._trace; }
        public static ExceptionDispatchInfo Capture(Exception source) { if (source == null) throw new ArgumentNullException("source"); return new ExceptionDispatchInfo(source); }
        public Exception SourceException { get { return _e; } }
        [MethodImpl(MethodImplOptions.InternalCall)] static extern void Again(Exception e);
        public void Throw() { _e._trace = _t == null ? null : _t + "\r\n--- End of stack trace from previous location where exception was thrown ---"; Again(_e); }
        public static void Throw(Exception source) { Capture(source).Throw(); }
    }
    public sealed class HandleProcessCorruptedStateExceptionsAttribute : Attribute { }
    public class FirstChanceExceptionEventArgs : EventArgs { public FirstChanceExceptionEventArgs(Exception e) { Exception = e; } public Exception Exception { get; private set; } }
}
namespace System.Runtime.Serialization {
    public interface ISerializable { void GetObjectData(SerializationInfo info, StreamingContext context); }
    public interface IDeserializationCallback { void OnDeserialization(object sender); }
    public interface IObjectReference { object GetRealObject(StreamingContext context); }
    [Flags] public enum StreamingContextStates { CrossProcess = 1, CrossMachine = 2, File = 4, Persistence = 8, Remoting = 16, Other = 32, Clone = 64, CrossAppDomain = 128, All = 255 }
    [Serializable] public struct StreamingContext { StreamingContextStates _s; object _c; public StreamingContext(StreamingContextStates state) { _s = state; _c = null; } public StreamingContext(StreamingContextStates state, object additional) { _s = state; _c = additional; } public StreamingContextStates State { get { return _s; } } public object Context { get { return _c; } } }
    public sealed class OnSerializingAttribute : Attribute { }
    public sealed class OnSerializedAttribute : Attribute { }
    public sealed class OnDeserializingAttribute : Attribute { }
    public sealed class OnDeserializedAttribute : Attribute { }
    public sealed class OptionalFieldAttribute : Attribute { public int VersionAdded { get; set; } }
    public interface IFormatterConverter { object Convert(object value, Type type); object Convert(object value, TypeCode typeCode); bool ToBoolean(object value); byte ToByte(object value); char ToChar(object value); DateTime ToDateTime(object value); decimal ToDecimal(object value); double ToDouble(object value); short ToInt16(object value); int ToInt32(object value); long ToInt64(object value); sbyte ToSByte(object value); float ToSingle(object value); ushort ToUInt16(object value); uint ToUInt32(object value); ulong ToUInt64(object value); string ToString(object value); }
    public class FormatterConverter : IFormatterConverter {
        public object Convert(object value, Type type) { return System.Convert.ChangeType(value, type, System.Globalization.CultureInfo.InvariantCulture); }
        public object Convert(object value, TypeCode typeCode) { return System.Convert.ChangeType(value, typeCode, System.Globalization.CultureInfo.InvariantCulture); }
        public bool ToBoolean(object value) { return System.Convert.ToBoolean(value, System.Globalization.CultureInfo.InvariantCulture); }
        public byte ToByte(object value) { return System.Convert.ToByte(value, System.Globalization.CultureInfo.InvariantCulture); }
        public char ToChar(object value) { return System.Convert.ToChar(value, System.Globalization.CultureInfo.InvariantCulture); }
        public DateTime ToDateTime(object value) { return System.Convert.ToDateTime(value, System.Globalization.CultureInfo.InvariantCulture); }
        public decimal ToDecimal(object value) { return System.Convert.ToDecimal(value, System.Globalization.CultureInfo.InvariantCulture); }
        public double ToDouble(object value) { return System.Convert.ToDouble(value, System.Globalization.CultureInfo.InvariantCulture); }
        public short ToInt16(object value) { return System.Convert.ToInt16(value, System.Globalization.CultureInfo.InvariantCulture); }
        public int ToInt32(object value) { return System.Convert.ToInt32(value, System.Globalization.CultureInfo.InvariantCulture); }
        public long ToInt64(object value) { return System.Convert.ToInt64(value, System.Globalization.CultureInfo.InvariantCulture); }
        public sbyte ToSByte(object value) { return System.Convert.ToSByte(value, System.Globalization.CultureInfo.InvariantCulture); }
        public float ToSingle(object value) { return System.Convert.ToSingle(value, System.Globalization.CultureInfo.InvariantCulture); }
        public ushort ToUInt16(object value) { return System.Convert.ToUInt16(value, System.Globalization.CultureInfo.InvariantCulture); }
        public uint ToUInt32(object value) { return System.Convert.ToUInt32(value, System.Globalization.CultureInfo.InvariantCulture); }
        public ulong ToUInt64(object value) { return System.Convert.ToUInt64(value, System.Globalization.CultureInfo.InvariantCulture); }
        public string ToString(object value) { return System.Convert.ToString(value, System.Globalization.CultureInfo.InvariantCulture); }
    }
    public sealed class SerializationInfo {
        Dictionary<string, SerializationEntry> _v = new Dictionary<string, SerializationEntry>();
        Type _t;
        internal object Seek(string name) { SerializationEntry v; return _v.TryGetValue(name, out v) ? v.Value : null; }
        void Put(string name, object value) { Put(name, value, value == null ? typeof(object) : value.GetType()); }
        void Put(string name, object value, Type type) { if (name == null) throw new ArgumentNullException("name"); if (_v.ContainsKey(name)) throw new SerializationException("Cannot add the same member twice to a SerializationInfo object."); _v.Add(name, new SerializationEntry(name, value, type)); }
        public SerializationInfo(Type type, IFormatterConverter converter) { _t = type; }
        public Type ObjectType { get { return _t; } }
        public void AddValue(string name, object value) { Put(name, value); }
        public void AddValue(string name, object value, Type type) { if (type == null) throw new ArgumentNullException("type"); Put(name, value, type); }
        public void AddValue(string name, int value) { Put(name, value); }
        public void AddValue(string name, long value) { Put(name, value); }
        public void AddValue(string name, bool value) { Put(name, value); }
        public void AddValue(string name, double value) { Put(name, value); }
        public object GetValue(string name, Type type) { SerializationEntry x; if (!_v.TryGetValue(name, out x)) throw new SerializationException("Member '" + name + "' was not found."); object v = x.Value; return v == null || type == null || type.IsInstanceOfType(v) || !(v is IConvertible) ? v : new FormatterConverter().Convert(v, type); }
        public SerializationInfo(Type type, IFormatterConverter converter, bool requireSameTokenInPartialTrust) { _t = type; }
        public void AddValue(string name, byte value) { Put(name, value); }
        public byte GetByte(string name) { return Convert.ToByte(GetValue(name, typeof(byte))); }
        public void AddValue(string name, sbyte value) { Put(name, value); }
        public sbyte GetSByte(string name) { return Convert.ToSByte(GetValue(name, typeof(sbyte))); }
        public void AddValue(string name, char value) { Put(name, value); }
        public char GetChar(string name) { return Convert.ToChar(GetValue(name, typeof(char))); }
        public void AddValue(string name, short value) { Put(name, value); }
        public short GetInt16(string name) { return Convert.ToInt16(GetValue(name, typeof(short))); }
        public void AddValue(string name, ushort value) { Put(name, value); }
        public ushort GetUInt16(string name) { return Convert.ToUInt16(GetValue(name, typeof(ushort))); }
        public void AddValue(string name, uint value) { Put(name, value); }
        public uint GetUInt32(string name) { return Convert.ToUInt32(GetValue(name, typeof(uint))); }
        public void AddValue(string name, ulong value) { Put(name, value); }
        public ulong GetUInt64(string name) { return Convert.ToUInt64(GetValue(name, typeof(ulong))); }
        public void AddValue(string name, float value) { Put(name, value); }
        public float GetSingle(string name) { return Convert.ToSingle(GetValue(name, typeof(float))); }
        public void AddValue(string name, decimal value) { Put(name, value); }
        public decimal GetDecimal(string name) { return Convert.ToDecimal(GetValue(name, typeof(decimal))); }
        public void AddValue(string name, DateTime value) { Put(name, value); }
        public DateTime GetDateTime(string name) { return Convert.ToDateTime(GetValue(name, typeof(DateTime))); }
        public double GetDouble(string name) { return Convert.ToDouble(GetValue(name, typeof(double))); }
        public SerializationInfoEnumerator GetEnumerator() { return new SerializationInfoEnumerator(_v); }
        public void SetType(Type type) { if (type == null) throw new ArgumentNullException("type"); _t = type; }
        string _full, _asm;
        public string FullTypeName { get { return _full ?? _t.FullName; } set { if (value == null) throw new ArgumentNullException("value"); _full = value; } }
        public string AssemblyName { get { return _asm ?? _t.Assembly.FullName; } set { if (value == null) throw new ArgumentNullException("value"); _asm = value; } }
        public string GetString(string name) { object v = GetValue(name, typeof(string)); return v as string ?? Convert.ToString(v, System.Globalization.CultureInfo.InvariantCulture); }
        public int GetInt32(string name) { return Convert.ToInt32(GetValue(name, typeof(int))); }
        public long GetInt64(string name) { return Convert.ToInt64(GetValue(name, typeof(long))); }
        public bool GetBoolean(string name) { return Convert.ToBoolean(GetValue(name, typeof(bool))); }
        public int MemberCount { get { return _v.Count; } }
    }
    public struct SerializationEntry { string _n; object _v; Type _t; internal SerializationEntry(string n, object v, Type t) { _n = n; _v = v; _t = t; } public string Name { get { return _n; } } public object Value { get { return _v; } } public Type ObjectType { get { return _t; } } }
    public sealed class SerializationInfoEnumerator : IEnumerator {
        IEnumerator<KeyValuePair<string, SerializationEntry>> _e;
        internal SerializationInfoEnumerator(Dictionary<string, SerializationEntry> d) { _e = d.GetEnumerator(); }
        public bool MoveNext() { return _e.MoveNext(); }
        public SerializationEntry Current { get { return _e.Current.Value; } }
        object IEnumerator.Current { get { return Current; } }
        public void Reset() { _e.Reset(); }
        public string Name { get { return Current.Name; } }
        public object Value { get { return Current.Value; } }
        public Type ObjectType { get { return Current.ObjectType; } }
    }
}

namespace System.Runtime.InteropServices {
    public enum CharSet { None = 1, Ansi = 2, Unicode = 3, Auto = 4 }
    public enum CallingConvention { Winapi = 1, Cdecl = 2, StdCall = 3, ThisCall = 4, FastCall = 5 }
    public enum LayoutKind { Sequential = 0, Explicit = 2, Auto = 3 }
    public enum UnmanagedType { Bool = 2, I1 = 3, U1 = 4, I2 = 5, U2 = 6, I4 = 7, U4 = 8, I8 = 9, U8 = 10, R4 = 11, R8 = 12, Currency = 15, BStr = 19, LPStr = 20, LPWStr = 21, LPTStr = 22, ByValTStr = 23, IUnknown = 25, IDispatch = 26, Struct = 27, Interface = 28, SafeArray = 29, ByValArray = 30, SysInt = 31, SysUInt = 32, VBByRefStr = 34, AnsiBStr = 35, TBStr = 36, VariantBool = 37, FunctionPtr = 38, AsAny = 40, LPArray = 42, LPStruct = 43, CustomMarshaler = 44, Error = 45 }
    public enum VarEnum { VT_EMPTY = 0, VT_I2 = 2, VT_I4 = 3, VT_BSTR = 8, VT_BOOL = 11, VT_VARIANT = 12 }
    public sealed class DllImportAttribute : Attribute {
        public DllImportAttribute(string dllName) { }
        public string EntryPoint; public CharSet CharSet; public bool SetLastError, ExactSpelling, PreserveSig, BestFitMapping, ThrowOnUnmappableChar; public CallingConvention CallingConvention;
    }
    public sealed class StructLayoutAttribute : Attribute { readonly LayoutKind _k; public StructLayoutAttribute(LayoutKind layoutKind) { _k = layoutKind; } public StructLayoutAttribute(short layoutKind) { _k = (LayoutKind)layoutKind; } public LayoutKind Value { get { return _k; } } public int Pack, Size; public CharSet CharSet; }
    public sealed class FieldOffsetAttribute : Attribute { public FieldOffsetAttribute(int offset) { } }
    public sealed class MarshalAsAttribute : Attribute { public MarshalAsAttribute(UnmanagedType unmanagedType) { } public MarshalAsAttribute(short unmanagedType) { } public UnmanagedType ArraySubType; public int SizeConst; public short SizeParamIndex; public string MarshalType, MarshalCookie; public Type MarshalTypeRef; public VarEnum SafeArraySubType; public int IidParameterIndex; }
    public sealed class InAttribute : Attribute { }
    public sealed class OutAttribute : Attribute { }
    public sealed class OptionalAttribute : Attribute { }
    public sealed class DefaultParameterValueAttribute : Attribute { public DefaultParameterValueAttribute(object value) { } }
    public sealed class ComVisibleAttribute : Attribute { public ComVisibleAttribute(bool visibility) { } }
    public sealed class GuidAttribute : Attribute { string _g; public GuidAttribute(string guid) { _g = guid; } public string Value { get { return _g; } } }
    public sealed class ComImportAttribute : Attribute { }
    public sealed class PreserveSigAttribute : Attribute { }
    public sealed class DispIdAttribute : Attribute { public DispIdAttribute(int dispId) { } }
    public sealed class UnmanagedFunctionPointerAttribute : Attribute { public UnmanagedFunctionPointerAttribute(CallingConvention callingConvention) { } public CharSet CharSet; public bool SetLastError; }
    public enum ClassInterfaceType { None, AutoDispatch, AutoDual }
    public sealed class ClassInterfaceAttribute : Attribute { public ClassInterfaceAttribute(ClassInterfaceType classInterfaceType) { } }
    public enum ComInterfaceType { InterfaceIsDual, InterfaceIsIUnknown, InterfaceIsIDispatch }
    public sealed class InterfaceTypeAttribute : Attribute { public InterfaceTypeAttribute(ComInterfaceType interfaceType) { } }
    public sealed class DefaultDllImportSearchPathsAttribute : Attribute { public DefaultDllImportSearchPathsAttribute(DllImportSearchPath paths) { } }
    [Flags] public enum DllImportSearchPath { UseDllDirectoryForDependencies = 256, ApplicationDirectory = 512, UserDirectories = 1024, System32 = 2048, SafeDirectories = 4096, AssemblyDirectory = 2, LegacyBehavior = 0 }
    [StructLayout(LayoutKind.Sequential)] public struct HandleRef { object _o; IntPtr _h; public HandleRef(object wrapper, IntPtr handle) { _o = wrapper; _h = handle; } public object Wrapper { get { return _o; } } public IntPtr Handle { get { return _h; } } public static explicit operator IntPtr(HandleRef v) { return v._h; } }

    public enum GCHandleType { Weak = 0, WeakTrackResurrection = 1, Normal = 2, Pinned = 3 }
    public unsafe struct GCHandle {
        // 본체의 표에서의 순서 + 1. 0이면 비었다
        int _i;
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int New(object o, int kind);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern object Get(int i);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern void Set(int i, object o);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern void Drop(int i);
        public static GCHandle Alloc(object value) { return Alloc(value, GCHandleType.Normal); }
        public static GCHandle Alloc(object value, GCHandleType type) { GCHandle h; h._i = New(value, (int)type); return h; }
        void Check() { if (_i == 0) throw new InvalidOperationException("Handle is not initialized."); }
        public void Free() { Check(); Drop(_i); _i = 0; }
        public object Target { get { Check(); return Get(_i); } set { Check(); Set(_i, value); } }
        public bool IsAllocated { get { return _i != 0; } }
        public IntPtr AddrOfPinnedObject() { Check(); return Marshal.Inside(Get(_i)); }
        public static explicit operator IntPtr(GCHandle v) { return (IntPtr)v._i; }
        public static explicit operator GCHandle(IntPtr v) { GCHandle h; h._i = (int)v; if (h._i == 0) throw new InvalidOperationException("GCHandle value cannot be zero."); return h; }
        public static IntPtr ToIntPtr(GCHandle v) { return (IntPtr)v._i; }
        public static GCHandle FromIntPtr(IntPtr v) { return (GCHandle)v; }
        public override bool Equals(object o) { return o is GCHandle && ((GCHandle)o)._i == _i; }
        public override int GetHashCode() { return _i; }
        public static bool operator ==(GCHandle a, GCHandle b) { return a._i == b._i; }
        public static bool operator !=(GCHandle a, GCHandle b) { return a._i != b._i; }
    }
    public abstract class SafeHandle : ConstrainedExecution.CriticalFinalizerObject, IDisposable {
        // 본체(native.rs)가 이름으로 안다
        protected IntPtr handle;
        bool own, closed;
        protected SafeHandle(IntPtr invalidHandleValue, bool ownsHandle) { handle = invalidHandleValue; own = ownsHandle; }
        ~SafeHandle() { Dispose(false); }
        protected void SetHandle(IntPtr h) { handle = h; }
        public IntPtr DangerousGetHandle() { return handle; }
        public bool IsClosed { get { return closed; } }
        public abstract bool IsInvalid { get; }
        public void Close() { Dispose(true); }
        public void Dispose() { Dispose(true); }
        protected virtual void Dispose(bool disposing) {
            if (closed) return;
            closed = true;
            if (own && !IsInvalid) ReleaseHandle();
            if (disposing) GC.SuppressFinalize(this);
        }
        public void SetHandleAsInvalid() { closed = true; GC.SuppressFinalize(this); }
        public void DangerousAddRef(ref bool success) { success = true; }
        public void DangerousRelease() { }
        protected abstract bool ReleaseHandle();
    }
    public abstract class CriticalHandle : ConstrainedExecution.CriticalFinalizerObject, IDisposable {
        protected IntPtr handle; bool closed;
        protected CriticalHandle(IntPtr invalidHandleValue) { handle = invalidHandleValue; }
        ~CriticalHandle() { Dispose(false); }
        protected void SetHandle(IntPtr h) { handle = h; }
        public bool IsClosed { get { return closed; } }
        public abstract bool IsInvalid { get; }
        public void Close() { Dispose(true); }
        public void Dispose() { Dispose(true); }
        protected virtual void Dispose(bool disposing) { if (closed) return; closed = true; if (!IsInvalid) ReleaseHandle(); if (disposing) GC.SuppressFinalize(this); }
        protected abstract bool ReleaseHandle();
    }
    public static unsafe partial class Marshal {
        public static readonly int SystemDefaultCharSize = 2, SystemMaxDBCSCharSize = 1;
        [DllImport("kernel32")] static extern IntPtr LocalAlloc(uint flags, IntPtr n);
        [DllImport("kernel32")] static extern IntPtr LocalReAlloc(IntPtr p, IntPtr n, uint flags);
        [DllImport("kernel32")] static extern IntPtr LocalFree(IntPtr p);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern int GetLastWin32Error();
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern void SetLast(int v);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern IntPtr Inside(object o);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int Size(int type);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern void Pack(object o, IntPtr to);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern void Unpack(IntPtr from, object o);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern IntPtr Thunk(Delegate d);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int FieldAt(int type, string name);
        public static IntPtr AllocHGlobal(int cb) { return AllocHGlobal((IntPtr)cb); }
        public static IntPtr AllocHGlobal(IntPtr cb) { IntPtr p = LocalAlloc(0, cb); if (p == IntPtr.Zero) throw new OutOfMemoryException(); return p; }
        public static IntPtr ReAllocHGlobal(IntPtr pv, IntPtr cb) { IntPtr p = LocalReAlloc(pv, cb, 2); if (p == IntPtr.Zero) throw new OutOfMemoryException(); return p; }
        public static void FreeHGlobal(IntPtr hglobal) { if (hglobal != IntPtr.Zero) LocalFree(hglobal); }
        public static IntPtr AllocCoTaskMem(int cb) { return AllocHGlobal(cb); }
        public static void FreeCoTaskMem(IntPtr ptr) { FreeHGlobal(ptr); }
        public static void FreeBSTR(IntPtr ptr) { FreeHGlobal(ptr); }
        public static int SizeOf(object structure) { if (structure == null) throw new ArgumentNullException("structure"); return Size(structure.GetType()._id); }
        public static int SizeOf(Type t) { if (t == null) throw new ArgumentNullException("t"); return Size(t._id); }
        public static int SizeOf<T>() { return Size(typeof(T)._id); }
        public static int SizeOf<T>(T structure) { return Size(typeof(T)._id); }
        public static IntPtr OffsetOf(Type t, string fieldName) { int i = FieldAt(t._id, fieldName); if (i < 0) throw new ArgumentException("Field passed in is not a marshaled member of the type '" + t + "'.", "fieldName"); return (IntPtr)i; }
        public static IntPtr OffsetOf<T>(string fieldName) { return OffsetOf(typeof(T), fieldName); }
        public static void StructureToPtr(object structure, IntPtr ptr, bool fDeleteOld) { Pack(structure, ptr); }
        public static void StructureToPtr<T>(T structure, IntPtr ptr, bool fDeleteOld) { Pack(structure, ptr); }
        public static object PtrToStructure(IntPtr ptr, Type structureType) { if (ptr == IntPtr.Zero) return null; object o = RuntimeHelpers.GetUninitializedObject(structureType); Unpack(ptr, o); return o; }
        public static T PtrToStructure<T>(IntPtr ptr) { return (T)PtrToStructure(ptr, typeof(T)); }
        public static void PtrToStructure(IntPtr ptr, object structure) { Unpack(ptr, structure); }
        public static void DestroyStructure(IntPtr ptr, Type structuretype) { }
        public static IntPtr GetFunctionPointerForDelegate(Delegate d) { if (d == null) throw new ArgumentNullException("d"); return Thunk(d); }
        public static IntPtr GetFunctionPointerForDelegate<T>(T d) { return Thunk((Delegate)(object)d); }
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int NativeCall(IntPtr p, int type);
        public static Delegate GetDelegateForFunctionPointer(IntPtr ptr, Type t) { Delegate d = (Delegate)RuntimeHelpers.GetUninitializedObject(t); d._method = (IntPtr)NativeCall(ptr, t._id); return d; }
        public static T GetDelegateForFunctionPointer<T>(IntPtr ptr) { return (T)(object)GetDelegateForFunctionPointer(ptr, typeof(T)); }
        static void Move(byte* to, byte* from, long n) { Buffer.Move(to, from, (int)n); }
        static void Range(Array a, int i, int n) { if (a == null) throw new ArgumentNullException("source"); if (i < 0) throw new ArgumentOutOfRangeException("startIndex"); if (n < 0 || a.Length - i < n) throw new ArgumentOutOfRangeException("length"); }
        public static void Copy(byte[] source, int startIndex, IntPtr destination, int length) { Range(source, startIndex, length); fixed (byte* p = source) Move((byte*)destination, p + startIndex, length); }
        public static void Copy(IntPtr source, byte[] destination, int startIndex, int length) { Range(destination, startIndex, length); fixed (byte* p = destination) Move(p + startIndex, (byte*)source, length); }
        public static void Copy(char[] source, int startIndex, IntPtr destination, int length) { Range(source, startIndex, length); fixed (char* p = source) Move((byte*)destination, (byte*)(p + startIndex), length * 2L); }
        public static void Copy(IntPtr source, char[] destination, int startIndex, int length) { Range(destination, startIndex, length); fixed (char* p = destination) Move((byte*)(p + startIndex), (byte*)source, length * 2L); }
        public static void Copy(int[] source, int startIndex, IntPtr destination, int length) { Range(source, startIndex, length); fixed (int* p = source) Move((byte*)destination, (byte*)(p + startIndex), length * 4L); }
        public static void Copy(IntPtr source, int[] destination, int startIndex, int length) { Range(destination, startIndex, length); fixed (int* p = destination) Move((byte*)(p + startIndex), (byte*)source, length * 4L); }
        public static void Copy(short[] source, int startIndex, IntPtr destination, int length) { Range(source, startIndex, length); fixed (short* p = source) Move((byte*)destination, (byte*)(p + startIndex), length * 2L); }
        public static void Copy(IntPtr source, short[] destination, int startIndex, int length) { Range(destination, startIndex, length); fixed (short* p = destination) Move((byte*)(p + startIndex), (byte*)source, length * 2L); }
        public static void Copy(long[] source, int startIndex, IntPtr destination, int length) { Range(source, startIndex, length); fixed (long* p = source) Move((byte*)destination, (byte*)(p + startIndex), length * 8L); }
        public static void Copy(IntPtr source, long[] destination, int startIndex, int length) { Range(destination, startIndex, length); fixed (long* p = destination) Move((byte*)(p + startIndex), (byte*)source, length * 8L); }
        public static void Copy(float[] source, int startIndex, IntPtr destination, int length) { Range(source, startIndex, length); fixed (float* p = source) Move((byte*)destination, (byte*)(p + startIndex), length * 4L); }
        public static void Copy(IntPtr source, float[] destination, int startIndex, int length) { Range(destination, startIndex, length); fixed (float* p = destination) Move((byte*)(p + startIndex), (byte*)source, length * 4L); }
        public static void Copy(double[] source, int startIndex, IntPtr destination, int length) { Range(source, startIndex, length); fixed (double* p = source) Move((byte*)destination, (byte*)(p + startIndex), length * 8L); }
        public static void Copy(IntPtr source, double[] destination, int startIndex, int length) { Range(destination, startIndex, length); fixed (double* p = destination) Move((byte*)(p + startIndex), (byte*)source, length * 8L); }
        public static byte ReadByte(IntPtr p) { return *(byte*)p; }
        public static byte ReadByte(IntPtr p, int o) { return *((byte*)p + o); }
        public static short ReadInt16(IntPtr p) { return *(short*)p; }
        public static short ReadInt16(IntPtr p, int o) { return *(short*)((byte*)p + o); }
        public static int ReadInt32(IntPtr p) { return *(int*)p; }
        public static int ReadInt32(IntPtr p, int o) { return *(int*)((byte*)p + o); }
        public static long ReadInt64(IntPtr p) { return *(long*)p; }
        public static long ReadInt64(IntPtr p, int o) { return *(long*)((byte*)p + o); }
        public static IntPtr ReadIntPtr(IntPtr p) { return *(IntPtr*)p; }
        public static IntPtr ReadIntPtr(IntPtr p, int o) { return *(IntPtr*)((byte*)p + o); }
        public static void WriteByte(IntPtr p, byte v) { *(byte*)p = v; }
        public static void WriteByte(IntPtr p, int o, byte v) { *((byte*)p + o) = v; }
        public static void WriteInt16(IntPtr p, short v) { *(short*)p = v; }
        public static void WriteInt16(IntPtr p, int o, short v) { *(short*)((byte*)p + o) = v; }
        public static void WriteInt32(IntPtr p, int v) { *(int*)p = v; }
        public static void WriteInt32(IntPtr p, int o, int v) { *(int*)((byte*)p + o) = v; }
        public static void WriteInt64(IntPtr p, long v) { *(long*)p = v; }
        public static void WriteInt64(IntPtr p, int o, long v) { *(long*)((byte*)p + o) = v; }
        public static void WriteIntPtr(IntPtr p, IntPtr v) { *(IntPtr*)p = v; }
        public static void WriteIntPtr(IntPtr p, int o, IntPtr v) { *(IntPtr*)((byte*)p + o) = v; }
        public static string PtrToStringUni(IntPtr p) { return p == IntPtr.Zero ? null : new string((char*)p); }
        public static string PtrToStringUni(IntPtr p, int len) { return new string((char*)p, 0, len); }
        public static string PtrToStringAuto(IntPtr p) { return PtrToStringUni(p); }
        public static string PtrToStringAnsi(IntPtr p) { return p == IntPtr.Zero ? null : new string((sbyte*)p); }
        public static string PtrToStringAnsi(IntPtr p, int len) { return new string((sbyte*)p, 0, len); }
        public static string PtrToStringBSTR(IntPtr p) { return PtrToStringUni(p, *((int*)p - 1) / 2); }
        public static IntPtr StringToHGlobalUni(string s) { if (s == null) return IntPtr.Zero; IntPtr p = AllocHGlobal(2 * s.Length + 2); fixed (char* c = s) Move((byte*)p, (byte*)c, 2 * s.Length + 2); return p; }
        public static IntPtr StringToHGlobalAuto(string s) { return StringToHGlobalUni(s); }
        public static IntPtr StringToCoTaskMemUni(string s) { return StringToHGlobalUni(s); }
        public static IntPtr StringToBSTR(string s) { if (s == null) return IntPtr.Zero; IntPtr p = AllocHGlobal(2 * s.Length + 6); *(int*)p = 2 * s.Length; fixed (char* c = s) Move((byte*)p + 4, (byte*)c, 2 * s.Length + 2); return p + 4; }
        public static IntPtr StringToHGlobalAnsi(string s) { if (s == null) return IntPtr.Zero; byte[] b = Encoding.Default.GetBytes(s); IntPtr p = AllocHGlobal(b.Length + 1); Copy(b, 0, p, b.Length); WriteByte(p, b.Length, 0); return p; }
        public static IntPtr StringToCoTaskMemAnsi(string s) { return StringToHGlobalAnsi(s); }
        public static IntPtr UnsafeAddrOfPinnedArrayElement(Array arr, int index) { return Inside(arr) + index * Buffer.ItemSize(arr); }
        public static int GetHRForException(Exception e) { return e == null ? 0 : e.HResult; }
        public static int GetHRForLastWin32Error() { int e = GetLastWin32Error(); return e <= 0 ? e : e & 0xffff | unchecked((int)0x80070000); }
        public static void ThrowExceptionForHR(int errorCode) { if (errorCode < 0) throw GetExceptionForHR(errorCode); }
        public static Exception GetExceptionForHR(int hr) { return hr >= 0 ? null : new COMException("Exception from HRESULT: 0x" + hr.ToString("X8")); }
        public static int GetExceptionCode() { return 0; }
        public static int ReleaseComObject(object o) { return 0; }
        public static bool IsComObject(object o) { return false; }
    }
}
namespace Microsoft.Win32.SafeHandles {
    using System; using System.Runtime.InteropServices;
    public abstract class SafeHandleZeroOrMinusOneIsInvalid : SafeHandle { protected SafeHandleZeroOrMinusOneIsInvalid(bool ownsHandle) : base(IntPtr.Zero, ownsHandle) { } public override bool IsInvalid { get { return handle == IntPtr.Zero || handle == new IntPtr(-1); } } }
    public abstract class SafeHandleMinusOneIsInvalid : SafeHandle { protected SafeHandleMinusOneIsInvalid(bool ownsHandle) : base(new IntPtr(-1), ownsHandle) { } public override bool IsInvalid { get { return handle == new IntPtr(-1); } } }
    public sealed class SafeFileHandle : SafeHandleZeroOrMinusOneIsInvalid { SafeFileHandle() : base(true) { } public SafeFileHandle(IntPtr preexistingHandle, bool ownsHandle) : base(ownsHandle) { SetHandle(preexistingHandle); } protected override bool ReleaseHandle() { return System.IO.Native.CloseHandle(handle); } }
    public sealed class SafeWaitHandle : SafeHandleZeroOrMinusOneIsInvalid { SafeWaitHandle() : base(true) { } public SafeWaitHandle(IntPtr existingHandle, bool ownsHandle) : base(ownsHandle) { SetHandle(existingHandle); } protected override bool ReleaseHandle() { return System.IO.Native.CloseHandle(handle); } }
    public sealed class SafeProcessHandle : SafeHandleZeroOrMinusOneIsInvalid { SafeProcessHandle() : base(true) { } public SafeProcessHandle(IntPtr existingHandle, bool ownsHandle) : base(ownsHandle) { SetHandle(existingHandle); } protected override bool ReleaseHandle() { return System.IO.Native.CloseHandle(handle); } }
}

namespace System {
    [Serializable] public class TypeLoadException : SystemException {
        protected TypeLoadException(System.Runtime.Serialization.SerializationInfo info, System.Runtime.Serialization.StreamingContext context) : base(info, context) { }
        internal string _type;
        public TypeLoadException() : base("Failure has occurred while loading a type.") { HResult = unchecked((int)0x80131522); }
        public TypeLoadException(string message) : base(message) { HResult = unchecked((int)0x80131522); }
        public TypeLoadException(string message, Exception inner) : base(message, inner) { HResult = unchecked((int)0x80131522); }
        public string TypeName { get { return _type ?? ""; } }
    }
    [Serializable] public class MissingMemberException : MemberAccessException {
        protected MissingMemberException(System.Runtime.Serialization.SerializationInfo info, System.Runtime.Serialization.StreamingContext context) : base(info, context) { }
        protected string ClassName, MemberName; protected byte[] Signature;
        public MissingMemberException() : base("Attempted to access a missing member.") { HResult = unchecked((int)0x80131512); }
        public MissingMemberException(string message) : base(message) { HResult = unchecked((int)0x80131512); }
        public MissingMemberException(string message, Exception inner) : base(message, inner) { HResult = unchecked((int)0x80131512); }
        public MissingMemberException(string className, string memberName) { ClassName = className; MemberName = memberName; HResult = unchecked((int)0x80131512); }
        public override string Message { get { return ClassName == null ? base.Message : What + " '" + ClassName + "." + MemberName + "' not found."; } }
        internal virtual string What { get { return "Member"; } }
    }
    [Serializable] public class MissingMethodException : MissingMemberException {
        protected MissingMethodException(System.Runtime.Serialization.SerializationInfo info, System.Runtime.Serialization.StreamingContext context) : base(info, context) { }
        public MissingMethodException() : base("Attempted to access a missing method.") { HResult = unchecked((int)0x80131513); }
        public MissingMethodException(string message) : base(message) { HResult = unchecked((int)0x80131513); }
        public MissingMethodException(string message, Exception inner) : base(message, inner) { HResult = unchecked((int)0x80131513); }
        public MissingMethodException(string className, string memberName) : base(className, memberName) { HResult = unchecked((int)0x80131513); }
        internal override string What { get { return "Method"; } }
    }
    [Serializable] public class MissingFieldException : MissingMemberException {
        protected MissingFieldException(System.Runtime.Serialization.SerializationInfo info, System.Runtime.Serialization.StreamingContext context) : base(info, context) { }
        public MissingFieldException() : base("Attempted to access a non-existing field.") { HResult = unchecked((int)0x80131511); }
        public MissingFieldException(string message) : base(message) { HResult = unchecked((int)0x80131511); }
        public MissingFieldException(string message, Exception inner) : base(message, inner) { HResult = unchecked((int)0x80131511); }
        public MissingFieldException(string className, string memberName) : base(className, memberName) { HResult = unchecked((int)0x80131511); }
        internal override string What { get { return "Field"; } }
    }
}

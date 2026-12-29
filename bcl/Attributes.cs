// 컴파일러가 붙이는 이름표들. 대부분은 있기만 하면 된다.
using System.Reflection;
namespace System {
    [Flags] public enum AttributeTargets { Assembly = 1, Module = 2, Class = 4, Struct = 8, Enum = 16, Constructor = 32, Method = 64, Property = 128, Field = 256, Event = 512, Interface = 1024, Parameter = 2048, Delegate = 4096, ReturnValue = 8192, GenericParameter = 16384, All = 32767 }
    [Serializable, AttributeUsage(AttributeTargets.All, Inherited = true, AllowMultiple = false)] public abstract class Attribute {
        public static Attribute GetCustomAttribute(Assembly element, Type type, bool inherit) { object[] a = element.GetCustomAttributes(type, inherit); return a.Length == 0 ? null : (Attribute)a[0]; }
        public static Attribute[] GetCustomAttributes(Assembly element) { return Cast(element.GetCustomAttributes(false)); }
        public static Attribute[] GetCustomAttributes(Assembly element, bool inherit) { return Cast(element.GetCustomAttributes(inherit)); }
        public static Attribute[] GetCustomAttributes(Assembly element, Type type) { return Cast(element.GetCustomAttributes(type, false)); }
        public static Attribute[] GetCustomAttributes(Assembly element, Type type, bool inherit) { return Cast(element.GetCustomAttributes(type, inherit)); }
        public static bool IsDefined(Assembly element, Type type) { return element.IsDefined(type, false); }
        public static bool IsDefined(Assembly element, Type type, bool inherit) { return element.IsDefined(type, inherit); }
        public static Attribute GetCustomAttribute(Module element, Type type) { return GetCustomAttribute(element, type, false); }
        public static Attribute GetCustomAttribute(Module element, Type type, bool inherit) { object[] a = element.GetCustomAttributes(type, inherit); return a.Length == 0 ? null : (Attribute)a[0]; }
        public static Attribute[] GetCustomAttributes(Module element) { return Cast(element.GetCustomAttributes(false)); }
        public static Attribute[] GetCustomAttributes(Module element, bool inherit) { return Cast(element.GetCustomAttributes(inherit)); }
        public static Attribute[] GetCustomAttributes(Module element, Type type) { return Cast(element.GetCustomAttributes(type, false)); }
        public static Attribute[] GetCustomAttributes(Module element, Type type, bool inherit) { return Cast(element.GetCustomAttributes(type, inherit)); }
        public static bool IsDefined(Module element, Type type) { return element.IsDefined(type, false); }
        public static bool IsDefined(Module element, Type type, bool inherit) { return element.IsDefined(type, inherit); }
        public static Attribute GetCustomAttribute(ParameterInfo element, Type type) { return GetCustomAttribute(element, type, true); }
        public static Attribute GetCustomAttribute(ParameterInfo element, Type type, bool inherit) { object[] a = element.GetCustomAttributes(type, inherit); return a.Length == 0 ? null : (Attribute)a[0]; }
        public static Attribute[] GetCustomAttributes(ParameterInfo element) { return Cast(element.GetCustomAttributes(true)); }
        public static Attribute[] GetCustomAttributes(ParameterInfo element, bool inherit) { return Cast(element.GetCustomAttributes(inherit)); }
        public static Attribute[] GetCustomAttributes(ParameterInfo element, Type type) { return Cast(element.GetCustomAttributes(type, true)); }
        public static Attribute[] GetCustomAttributes(ParameterInfo element, Type type, bool inherit) { return Cast(element.GetCustomAttributes(type, inherit)); }
        public static bool IsDefined(ParameterInfo element, Type type) { return element.IsDefined(type, true); }
        public static bool IsDefined(ParameterInfo element, Type type, bool inherit) { return element.IsDefined(type, inherit); }

        public static Attribute GetCustomAttribute(MemberInfo element, Type type) { return GetCustomAttribute(element, type, true); }
        public static Attribute GetCustomAttribute(MemberInfo element, Type type, bool inherit) { object[] a = element.GetCustomAttributes(type, inherit); return a.Length == 0 ? null : (Attribute)a[0]; }
        public static Attribute GetCustomAttribute(Assembly element, Type type) { object[] a = element.GetCustomAttributes(type, false); return a.Length == 0 ? null : (Attribute)a[0]; }
        public static Attribute[] GetCustomAttributes(MemberInfo element) { return Cast(element.GetCustomAttributes(true)); }
        public static Attribute[] GetCustomAttributes(MemberInfo element, bool inherit) { return Cast(element.GetCustomAttributes(inherit)); }
        public static Attribute[] GetCustomAttributes(MemberInfo element, Type type) { return Cast(element.GetCustomAttributes(type, true)); }
        public static Attribute[] GetCustomAttributes(MemberInfo element, Type type, bool inherit) { return Cast(element.GetCustomAttributes(type, inherit)); }
        static Attribute[] Cast(object[] a) { Attribute[] r = new Attribute[a.Length]; Array.Copy(a, r, a.Length); return r; }
        public static bool IsDefined(MemberInfo element, Type type) { return element.IsDefined(type, true); }
        public static bool IsDefined(MemberInfo element, Type type, bool inherit) { return element.IsDefined(type, inherit); }
        public virtual object TypeId { get { return GetType(); } }
        public virtual bool Match(object obj) { return Equals(obj); }
        public virtual bool IsDefaultAttribute() { return false; }
        public override bool Equals(object obj) {
            if (obj == null || obj.GetType() != GetType()) return false;
            object[] a = Runtime.CompilerServices.RuntimeHelpers.Fields(this), b = Runtime.CompilerServices.RuntimeHelpers.Fields(obj);
            for (int i = 0; i < a.Length; i++) if (!Object.Equals(a[i], b[i])) return false;
            return true;
        }
        public override int GetHashCode() { return GetType().GetHashCode(); }
    }
    [AttributeUsage(AttributeTargets.Class, Inherited = true)] public sealed class AttributeUsageAttribute : Attribute {
        public AttributeUsageAttribute(AttributeTargets validOn) { ValidOn = validOn; Inherited = true; }
        public AttributeTargets ValidOn { get; private set; }
        public bool AllowMultiple { get; set; }
        public bool Inherited { get; set; }
    }
    [AttributeUsage(AttributeTargets.Enum)] public class FlagsAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Class | AttributeTargets.Struct | AttributeTargets.Enum | AttributeTargets.Delegate)] public sealed class SerializableAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Field)] public sealed class NonSerializedAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Parameter)] public sealed class ParamArrayAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Field)] public class ThreadStaticAttribute : Attribute { }
    public class ContextStaticAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Method)] public sealed class STAThreadAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Method)] public sealed class MTAThreadAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.All, Inherited = false)] public sealed class ObsoleteAttribute : Attribute {
        string _m; bool _e;
        public ObsoleteAttribute() { }
        public ObsoleteAttribute(string message) { _m = message; }
        public ObsoleteAttribute(string message, bool error) { _m = message; _e = error; }
        public string Message { get { return _m; } }
        public bool IsError { get { return _e; } }
    }
    [AttributeUsage(AttributeTargets.All)] public sealed class CLSCompliantAttribute : Attribute { bool _v; public CLSCompliantAttribute(bool isCompliant) { _v = isCompliant; } public bool IsCompliant { get { return _v; } } }
    public sealed class LoaderOptimizationAttribute : Attribute { public LoaderOptimizationAttribute(byte value) { } }
}
namespace System.ComponentModel {
    public enum EditorBrowsableState { Always, Never, Advanced }
    public sealed class EditorBrowsableAttribute : Attribute { public EditorBrowsableAttribute() { } public EditorBrowsableAttribute(EditorBrowsableState state) { } }
    public class DescriptionAttribute : Attribute {
        string _v;
        public DescriptionAttribute() { _v = ""; }
        public DescriptionAttribute(string description) { _v = description; }
        public virtual string Description { get { return _v; } }
    }
    public class DisplayNameAttribute : Attribute { string _v; public DisplayNameAttribute() { _v = ""; } public DisplayNameAttribute(string displayName) { _v = displayName; } public virtual string DisplayName { get { return _v; } } }
    public class CategoryAttribute : Attribute { string _v; public CategoryAttribute() { _v = "Default"; } public CategoryAttribute(string category) { _v = category; } public string Category { get { return _v; } } }
    public class DefaultValueAttribute : Attribute {
        object _v;
        public DefaultValueAttribute(object value) { _v = value; }
        public DefaultValueAttribute(string value) { _v = value; }
        public DefaultValueAttribute(int value) { _v = value; }
        public DefaultValueAttribute(bool value) { _v = value; }
        public DefaultValueAttribute(double value) { _v = value; }
        public virtual object Value { get { return _v; } }
    }
    public sealed class BrowsableAttribute : Attribute { bool _v; public BrowsableAttribute(bool browsable) { _v = browsable; } public bool Browsable { get { return _v; } } }
    public sealed class DesignerCategoryAttribute : Attribute { public DesignerCategoryAttribute() { } public DesignerCategoryAttribute(string category) { } }
    [Serializable] public class Win32Exception : Runtime.InteropServices.ExternalException {
        int _code;
        public Win32Exception() : this(Runtime.InteropServices.Marshal.GetLastWin32Error()) { }
        public Win32Exception(int error) : this(error, IO.Native.Message(error)) { }
        public Win32Exception(int error, string message) : base(message) { _code = error; }
        public Win32Exception(string message) : this(Runtime.InteropServices.Marshal.GetLastWin32Error(), message) { }
        public Win32Exception(string message, Exception inner) : base(message, inner) { _code = Runtime.InteropServices.Marshal.GetLastWin32Error(); }
        public int NativeErrorCode { get { return _code; } }
    }
    public delegate void PropertyChangedEventHandler(object sender, PropertyChangedEventArgs e);
    public class PropertyChangedEventArgs : EventArgs { string _n; public PropertyChangedEventArgs(string propertyName) { _n = propertyName; } public virtual string PropertyName { get { return _n; } } }
    public interface INotifyPropertyChanged { event PropertyChangedEventHandler PropertyChanged; }
    public class CancelEventArgs : EventArgs { public CancelEventArgs() { } public CancelEventArgs(bool cancel) { Cancel = cancel; } public bool Cancel { get; set; } }
    public class AsyncCompletedEventArgs : EventArgs {
        Exception _e; bool _c; object _s;
        public AsyncCompletedEventArgs(Exception error, bool cancelled, object userState) { _e = error; _c = cancelled; _s = userState; }
        public bool Cancelled { get { return _c; } }
        public Exception Error { get { return _e; } }
        public object UserState { get { return _s; } }
        protected void RaiseExceptionIfNecessary() { if (_e != null) throw new TargetInvocationException("An exception occurred during the operation, making the result invalid.  Check InnerException for exception details.", _e); if (_c) throw new InvalidOperationException("Operation has been cancelled."); }
    }
    public interface ISite : IServiceProvider { IComponent Component { get; } IContainer Container { get; } bool DesignMode { get; } string Name { get; set; } }
    public interface IComponent : IDisposable { ISite Site { get; set; } event EventHandler Disposed; }
    public interface IContainer : IDisposable { void Add(IComponent component); void Add(IComponent component, string name); void Remove(IComponent component); }
    public class Component : MarshalByRefObject, IComponent {
        ISite _site;
        public event EventHandler Disposed;
        public virtual ISite Site { get { return _site; } set { _site = value; } }
        public IContainer Container { get { return _site == null ? null : _site.Container; } }
        protected bool DesignMode { get { return false; } }
        ~Component() { Dispose(false); }
        public void Dispose() { Dispose(true); GC.SuppressFinalize(this); }
        protected virtual void Dispose(bool disposing) { if (disposing && Disposed != null) Disposed(this, EventArgs.Empty); }
    }
    public class Container : IContainer {
        System.Collections.Generic.List<IComponent> _all = new System.Collections.Generic.List<IComponent>();
        public virtual void Add(IComponent component) { if (component != null) _all.Add(component); }
        public virtual void Add(IComponent component, string name) { Add(component); }
        public virtual void Remove(IComponent component) { _all.Remove(component); }
        public void Dispose() { Dispose(true); GC.SuppressFinalize(this); }
        protected virtual void Dispose(bool disposing) { if (!disposing) return; for (int i = _all.Count - 1; i >= 0; i--) _all[i].Dispose(); _all.Clear(); }
        ~Container() { Dispose(false); }
    }
}
namespace System.Reflection {
    public sealed class DefaultMemberAttribute : Attribute { string _n; public DefaultMemberAttribute(string memberName) { _n = memberName; } public string MemberName { get { return _n; } } }
    public sealed class AssemblyTitleAttribute : Attribute { string _v; public AssemblyTitleAttribute(string title) { _v = title; } public string Title { get { return _v; } } }
    public sealed class AssemblyDescriptionAttribute : Attribute { string _v; public AssemblyDescriptionAttribute(string description) { _v = description; } public string Description { get { return _v; } } }
    public sealed class AssemblyConfigurationAttribute : Attribute { string _v; public AssemblyConfigurationAttribute(string configuration) { _v = configuration; } public string Configuration { get { return _v; } } }
    public sealed class AssemblyCompanyAttribute : Attribute { string _v; public AssemblyCompanyAttribute(string company) { _v = company; } public string Company { get { return _v; } } }
    public sealed class AssemblyProductAttribute : Attribute { string _v; public AssemblyProductAttribute(string product) { _v = product; } public string Product { get { return _v; } } }
    public sealed class AssemblyCopyrightAttribute : Attribute { string _v; public AssemblyCopyrightAttribute(string copyright) { _v = copyright; } public string Copyright { get { return _v; } } }
    public sealed class AssemblyTrademarkAttribute : Attribute { string _v; public AssemblyTrademarkAttribute(string trademark) { _v = trademark; } public string Trademark { get { return _v; } } }
    public sealed class AssemblyCultureAttribute : Attribute { string _v; public AssemblyCultureAttribute(string culture) { _v = culture; } public string Culture { get { return _v; } } }
    public sealed class AssemblyVersionAttribute : Attribute { string _v; public AssemblyVersionAttribute(string version) { _v = version; } public string Version { get { return _v; } } }
    public sealed class AssemblyFileVersionAttribute : Attribute { string _v; public AssemblyFileVersionAttribute(string version) { _v = version; } public string Version { get { return _v; } } }
    public sealed class AssemblyInformationalVersionAttribute : Attribute { string _v; public AssemblyInformationalVersionAttribute(string informationalVersion) { _v = informationalVersion; } public string InformationalVersion { get { return _v; } } }
    public sealed class AssemblyKeyFileAttribute : Attribute { public AssemblyKeyFileAttribute(string keyFile) { } }
    public sealed class AssemblyMetadataAttribute : Attribute { public AssemblyMetadataAttribute(string key, string value) { } }
    public sealed class ObfuscationAttribute : Attribute { public bool Exclude { get; set; } public bool ApplyToMembers { get; set; } public string Feature { get; set; } public bool StripAfterObfuscation { get; set; } }
}
namespace System.Diagnostics {
    [AttributeUsage(AttributeTargets.Class | AttributeTargets.Method, AllowMultiple = true)] public sealed class ConditionalAttribute : Attribute { string _c; public ConditionalAttribute(string conditionString) { _c = conditionString; } public string ConditionString { get { return _c; } } }
    public sealed class DebuggableAttribute : Attribute {
        [Flags] public enum DebuggingModes { None = 0, Default = 1, IgnoreSymbolStoreSequencePoints = 2, EnableEditAndContinue = 4, DisableOptimizations = 256 }
        public DebuggableAttribute(bool a, bool b) { }
        public DebuggableAttribute(DebuggingModes modes) { }
    }
    public sealed class DebuggerHiddenAttribute : Attribute { }
    public sealed class DebuggerNonUserCodeAttribute : Attribute { }
    public sealed class DebuggerStepThroughAttribute : Attribute { }
    public sealed class DebuggerStepperBoundaryAttribute : Attribute { }
    public enum DebuggerBrowsableState { Never = 0, Collapsed = 2, RootHidden = 3 }
    public sealed class DebuggerBrowsableAttribute : Attribute { public DebuggerBrowsableAttribute(DebuggerBrowsableState state) { } }
    public sealed class DebuggerDisplayAttribute : Attribute { public DebuggerDisplayAttribute(string value) { } public string Name { get; set; } public string Type { get; set; } }
    public sealed class DebuggerTypeProxyAttribute : Attribute { public DebuggerTypeProxyAttribute(Type type) { } }
}
namespace System.Diagnostics.CodeAnalysis {
    public sealed class SuppressMessageAttribute : Attribute { public SuppressMessageAttribute(string category, string checkId) { } public string Justification { get; set; } public string Scope { get; set; } public string Target { get; set; } public string MessageId { get; set; } }
    public sealed class ExcludeFromCodeCoverageAttribute : Attribute { }
}
namespace System.CodeDom.Compiler { public sealed class GeneratedCodeAttribute : Attribute { public GeneratedCodeAttribute(string tool, string version) { } } }
namespace System.Runtime.Versioning {
    public sealed class TargetFrameworkAttribute : Attribute { string _n; public TargetFrameworkAttribute(string frameworkName) { _n = frameworkName; } public string FrameworkName { get { return _n; } } public string FrameworkDisplayName { get; set; } }
}
namespace System.Security {
    public sealed class UnverifiableCodeAttribute : Attribute { }
    public sealed class SuppressUnmanagedCodeSecurityAttribute : Attribute { }
    public sealed class SecurityCriticalAttribute : Attribute { }
    public sealed class SecuritySafeCriticalAttribute : Attribute { }
    public sealed class SecurityTransparentAttribute : Attribute { }
    public sealed class AllowPartiallyTrustedCallersAttribute : Attribute { }
}
namespace System.Security.Permissions {
    public enum SecurityAction { Demand = 2, Assert = 3, Deny = 4, PermitOnly = 5, LinkDemand = 6, InheritanceDemand = 7, RequestMinimum = 8 }
    [Flags] public enum SecurityPermissionFlag { NoFlags = 0, Assertion = 1, UnmanagedCode = 2, SkipVerification = 4, Execution = 8, ControlThread = 16, AllFlags = 16383 }
    public abstract class SecurityAttribute : Attribute { protected SecurityAttribute(SecurityAction action) { } public bool Unrestricted { get; set; } }
    public abstract class CodeAccessSecurityAttribute : SecurityAttribute { protected CodeAccessSecurityAttribute(SecurityAction action) : base(action) { } }
    public sealed class SecurityPermissionAttribute : CodeAccessSecurityAttribute { public SecurityPermissionAttribute(SecurityAction action) : base(action) { } public bool SkipVerification { get; set; } public bool UnmanagedCode { get; set; } public SecurityPermissionFlag Flags { get; set; } }
}

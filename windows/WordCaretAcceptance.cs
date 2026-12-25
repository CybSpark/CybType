// WordCaretAcceptance.cs - reconstructed standalone NativeOM fixture.
// Windows desktop Word, .NET Framework 4.x. Build in a developer prompt:
// csc /nologo /platform:x86 WordCaretAcceptance.cs
// Run WordCaretAcceptance.exe --isolated-test-account ONLY on a disposable
// Windows test account with a clean Normal template, no add-ins, and no existing
// Word sessions. Exit 0 iff all cases pass. No TSF or keyboard input.
// Each fixture supplies the candidate and sample. Timings cover the transaction.
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using DISPPARAMS = System.Runtime.InteropServices.ComTypes.DISPPARAMS;

[ComImport, Guid("00020400-0000-0000-C000-000000000046"),
 InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface Dispatch {
    void GetTypeInfoCount(out uint count);
    void GetTypeInfo(uint index, uint lc, out IntPtr p);
    void GetIDsOfNames(ref Guid iid,
        [MarshalAs(UnmanagedType.LPArray, ArraySubType=UnmanagedType.LPWStr, SizeParamIndex=2)] string[] names,
        int count, int lc, out int id);
    [PreserveSig] int Invoke(int id, ref Guid iid, int lc, ushort flags,
        ref DISPPARAMS args, IntPtr result, IntPtr exception, IntPtr argError);
}

static class WordCaretAcceptance {
    [DllImport("oleaut32.dll")] static extern int VariantClear(IntPtr v);
    const int LC = 1033;
    const string Token = "ghbdtn", Replacement = "\u043f\u0440\u0438\u0432\u0435\u0442";
    const string Plain = "test " + Token + " ";
    static void Check(bool ok) { if (!ok) throw new InvalidOperationException(); }

    // Only I4 and BSTR arguments. Word returns scalar variants or IDispatch.
    static object Call(object obj, string name, ushort flags, int expected, params object[] args) {
        Dispatch d = (Dispatch)obj;
        Guid iid = Guid.Empty;
        int id;
        d.GetIDsOfNames(ref iid, new[]{name}, 1, LC, out id);
        int size = IntPtr.Size == 8 ? 24 : 16;
        IntPtr block = Marshal.AllocCoTaskMem(size*(args.Length+1)+4);
        IntPtr result = block + args.Length*size;
        for(int i=0;i<=args.Length;i++) Marshal.WriteInt16(block+i*size,0);
        try {
            DISPPARAMS p = new DISPPARAMS();
            p.cArgs = args.Length;
            p.rgvarg = args.Length==0 ? IntPtr.Zero : block;
            for(int i=0;i<args.Length;i++)
                Marshal.GetNativeVariantForObject(args[args.Length-1-i],block+i*size);
            if(flags==4) {
                p.cNamedArgs=1;
                p.rgdispidNamedArgs=result+size;
                Marshal.WriteInt32(p.rgdispidNamedArgs,-3);
            }
            int hr=d.Invoke(id,ref iid,LC,flags,ref p,expected==0?IntPtr.Zero:result,
                            IntPtr.Zero,IntPtr.Zero);
            Marshal.ThrowExceptionForHR(hr);
            Check(hr==0);
            if(expected==0) return null;
            Check(Marshal.ReadInt16(result)==expected);
            return Marshal.GetObjectForNativeVariant(result);
        } finally {
            for(int i=0;i<=args.Length;i++) VariantClear(block+i*size);
            Marshal.FreeCoTaskMem(block);
        }
    }
    static object Get(object o,string n) {return Call(o,n,2,9);}
    static int Num(object o,string n) {return (int)Call(o,n,2,3);}
    static bool Flag(object o,string n) {return (bool)Call(o,n,2,11);}
    static string Text(object r) {return (string)Call(r,"Text",2,8);}
    static void Set(object r,int a,int b) {Call(r,"SetRange",1,0,a,b);}
    static void Same(object x,object y) {
        IntPtr a=Marshal.GetIUnknownForObject(x);
        try {
            IntPtr b=Marshal.GetIUnknownForObject(y);
            try {Check(a==b);} finally {Marshal.Release(b);}
        } finally {Marshal.Release(a);}
    }
    static object Proof(object doc,object win,int pos) {
        Same(doc,Get(win,"Document"));
        object s=Get(win,"Selection"), r=Get(s,"Range");
        Same(doc,Get(r,"Document"));
        Check(!Flag(doc,"ReadOnly") && !Flag(doc,"Final") &&
              !Flag(Get(doc,"Permission"),"Enabled") && Num(doc,"ProtectionType")==-1);
        Check(Num(s,"Type")==1 && Num(s,"StoryType")==1 && Num(r,"StoryType")==1 &&
              Num(r,"Start")==pos && Num(r,"End")==pos);
        Check(Num(Get(Get(win,"Application"),"ProtectedViewWindows"),"Count")==0);
        foreach(string n in new[]{"ContentControls","FormFields","Fields"})
            Check(Num(Get(doc,n),"Count")==0);
        foreach(int i in new[]{44,45,46})
            Check(!(bool)Call(r,"Information",2,11,i));
        object copy=Get(r,"Duplicate");
        Same(doc,Get(copy,"Document"));
        return copy;
    }
    static bool Uniform(object r) {
        object f=Get(r,"Font");
        bool ok=true;
        foreach(string n in new[]{"Bold","Italic","Underline","StrikeThrough",
            "DoubleStrikeThrough","Hidden","Subscript","Superscript","SmallCaps","AllCaps","Color"})
            ok &= Num(f,n)!=9999999;
        ok &= !String.IsNullOrEmpty((string)Call(f,"Name",2,8));
        float size=(float)Call(f,"Size",2,4);
        return ok && size>0 && size<1000;
    }
    static string Apply(object doc,object win,int sample) {
        int pos=Num(Get(Get(win,"Selection"),"Range"),"End");
        object r=Proof(doc,win,pos);
        if(pos-sample<0 || pos-sample>1) return "delta";
        int start=pos-1-Token.Length;
        Check(start>0);
        Set(r,start-1,start);
        string prefix=Text(r);
        if(prefix.Length!=1 || " \t\r\n".IndexOf(prefix[0])<0) return "prefix";
        Set(r,start,pos);
        if(Text(r)!=Token+" ") return "mismatch";
        Set(r,start,pos-1);
        Check(Text(r)==Token);
        object final=Proof(doc,win,pos);
        Set(final,start-1,pos);
        Check(Text(final)==prefix+Token+" ");
        Set(final,start,pos-1);
        Check(Num(final,"Start")==start && Num(final,"End")==pos-1 && Text(final)==Token);
        if(!Uniform(final)) return "mixed";
        Call(final,"Text",4,0,Replacement);
        return "write";
    }
    static bool Run(object docs,string label,string input,int delta,string expected) {
        object doc=Call(docs,"Add",1,9);
        string result="error";
        Stopwatch timer=new Stopwatch();
        try {
            object win=Get(doc,"ActiveWindow");
            Same(doc,Get(win,"Document"));
            Check(Text(Get(doc,"Content"))=="\r");
            object r=Get(doc,"Content");
            Set(r,0,0);
            Call(r,"Text",4,0,input);
            bool mixed=expected=="mixed";
            if(mixed) {
                Set(r,5,8);
                Call(Get(r,"Font"),"Bold",4,0,-1);
                Call(Get(r,"Font"),"Italic",4,0,0);
                Set(r,8,11);
                Call(Get(r,"Font"),"Bold",4,0,0);
                Call(Get(r,"Font"),"Italic",4,0,-1);
            }
            Set(Get(win,"Selection"),input.Length,input.Length);
            Check(Text(Get(doc,"Content"))==input+"\r");
            timer.Start();
            result=Apply(doc,win,input.Length-delta);
            timer.Stop();
            string wanted=expected=="write" ? "test "+Replacement+" " : input;
            Check(Text(Get(doc,"Content"))==wanted+"\r");
            Proof(doc,win,input.Length);
            if(mixed) {
                Set(r,5,11);
                Check(Num(Get(r,"Font"),"Bold")==9999999 && Num(Get(r,"Font"),"Italic")==9999999);
            }
        } finally { Call(doc,"Close",1,0,0); }
        Console.WriteLine("{0} {1} {2} {3:F3}ms",label,result==expected?"PASS":"FAIL",result,timer.Elapsed.TotalMilliseconds);
        return result==expected;
    }
    [STAThread] static int Main(string[] args) {
        if(args.Length!=1 || args[0]!="--isolated-test-account"){
            Console.WriteLine("Refusing to run without explicit isolated-test-account consent.");
            return 3;
        }
        try {
            object app=Activator.CreateInstance(Type.GetTypeFromProgID("Word.Application",true));
            Check(!Flag(app,"Visible"));
            object docs=Get(app,"Documents");
            Check(Num(docs,"Count")==0);
            try {
                bool ok=Run(docs,"zero",Plain,0,"write");
                ok &= Run(docs,"plus1",Plain,1,"write");
                ok &= Run(docs,"minus1",Plain,-1,"delta");
                ok &= Run(docs,"plus2",Plain,2,"delta");
                ok &= Run(docs,"prefix","testxghbdtn ",1,"prefix");
                ok &= Run(docs,"mismatch","test ghbdtx ",1,"mismatch");
                ok &= Run(docs,"mixed",Plain,1,"mixed");
                return ok?0:1;
            } finally {
                Check(Num(docs,"Count")==0 && !Flag(app,"Visible"));
                Call(app,"Quit",1,0,0);
            }
        } catch {Console.WriteLine("FAIL fixture or COM contract"); return 2;}
    }
}


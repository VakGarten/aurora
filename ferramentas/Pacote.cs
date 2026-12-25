// Junta o Aurora.exe com art, audio e shaders num arquivo só. Quem lê é read_asset, em src/comum.cpp.
using System; using System.Collections.Generic; using System.IO; using System.Runtime.InteropServices; using System.Text;
public static class Pacote {
  [DllImport("cabinet.dll",SetLastError=true)] static extern bool CreateCompressor(uint alg,IntPtr r,out IntPtr h);
  [DllImport("cabinet.dll",SetLastError=true)] static extern bool Compress(IntPtr h,byte[] a,IntPtr n,byte[] b,IntPtr m,out IntPtr k);
  // no som, guarda só o quanto cada amostra foge da linha das duas anteriores: comprime melhor e volta idêntico
  static byte[] Delta(byte[] raw){ int ch=BitConverter.ToInt16(raw,22); var d=(byte[])raw.Clone(); for(int c=0;c<ch;c++){ int a=0,b=0; for(int i=44+c*2;i+1<raw.Length;i+=ch*2){ int v=BitConverter.ToInt16(raw,i); short e=unchecked((short)(v-2*a+b)); b=a; a=v; d[i]=(byte)e; d[i+1]=(byte)(e>>8); } } return d; }
  public static void Make(string proj,string outDir){ string exe=Path.Combine(proj,"bin","Release","Aurora.exe"); Directory.CreateDirectory(outDir); string dest=Path.Combine(outDir,"A Lenda de Aurora.exe");
    IntPtr h; if(!CreateCompressor(4,IntPtr.Zero,out h))throw new Exception("compressor");
    var index=new MemoryStream(); var iw=new BinaryWriter(index); int count=0;
    using(var o=File.Create(dest)){ var x=File.ReadAllBytes(exe); o.Write(x,0,x.Length);
      foreach(var dir in new[]{"art","audio","shaders"}){ var fs=Directory.GetFiles(Path.Combine(proj,dir)); Array.Sort(fs,StringComparer.Ordinal); foreach(var f in fs){ var raw=File.ReadAllBytes(f); if(raw.Length==0)continue; bool wav=f.EndsWith(".wav"); var src=wav?Delta(raw):raw; var buf=new byte[src.Length+65536]; IntPtr k; byte kind=0; byte[] data=raw; int len=raw.Length;
          if(Compress(h,src,(IntPtr)src.Length,buf,(IntPtr)buf.Length,out k)&&(int)k<raw.Length){ kind=(byte)(wav?2:1); data=buf; len=(int)k; }
          var name=Encoding.UTF8.GetBytes(dir+"/"+Path.GetFileName(f)); iw.Write((ushort)name.Length); iw.Write(name); iw.Write(kind); iw.Write((ulong)o.Position); iw.Write((uint)len); iw.Write((uint)raw.Length); o.Write(data,0,len); count++; } }
      long at=o.Position; var ix=index.ToArray(); o.Write(ix,0,ix.Length); var w=new BinaryWriter(o); w.Write((ulong)at); w.Write((uint)count); w.Write(Encoding.ASCII.GetBytes("AURORA01")); w.Flush(); }
    Console.WriteLine(count+" arquivos em "+dest+", "+new FileInfo(dest).Length/1048576+" MB"); }
}

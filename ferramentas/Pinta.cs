using System; using System.Collections.Generic; using System.Threading.Tasks;
// As cutscenes pintadas: cada chefe tem o seu arquivo (Pinta<Chefe>.cs) com as pecas soltas, e aqui elas viram art/cena_<chefe>_<peca>.png.
// As folhas tem o dobro da medida usada em src/especial.cpp: um pixel do desenho e meio ponto da tela, ou seja, 640x360.
public static class Pinta {
  public delegate void Peca(string nome,Func<Img> f);
  /// "n" quadros de W x H, lado a lado em "cols" colunas.
  public static Img Folha(int cols,int n,int W,int H,Action<Tela,int> f){ var o=new Img[n]; Parallel.For(0,n,i=>{ var t=new Tela(W,H); f(t,i); o[i]=t.Revela(); }); return Junta(cols,o); }
  public static Img Junta(int cols,params Img[] f){ int W=f[0].w,H=f[0].h; var o=new Img(W*Math.Min(cols,f.Length),H*((f.Length+cols-1)/cols)); for(int i=0;i<f.Length;i++)o.Blit(f[i],i%cols*W,i/cols*H); return o; }
  /// A metade esquerda de "a" com a direita de "b", num corte torto em cx.
  public static Img Une(Img a,Img b,int cx){ var o=new Img(b.w,b.h); for(int y=0;y<o.h;y++)for(int x=0;x<o.w;x++)o.p[y*o.w+x]=(x<cx+Dente(y)?a:b).p[y*o.w+x]; return o; }
  public static int Dente(int y){ return (int)Math.Round(5*Math.Abs((y/31.0)%2-1)+3*Math.Abs((y/11.0)%2-1)-4); }
  public static Img Vira(Img a){ var o=new Img(a.w,a.h); for(int y=0;y<o.h;y++)for(int x=0;x<o.w;x++)o.p[y*o.w+x]=a.p[y*o.w+o.w-1-x]; return o; }
  public static Img Um(int W,int H,Action<Tela> f){ return Folha(1,1,W,H,(t,i)=>f(t)); }
  /// Riscos de foco: pinceladas brancas que apontam para o meio e afinam; a cor vem do jogo.
  static Img Foco(int seed,double hole){ var t=new Tela(680,400); t.Abre("ffffff",0.5); for(int i=0;i<150;i++){ double a=(i+Px.Hash(i,seed,3))*6.28318/150,r=hole*(0.75+0.9*Px.Hash(i,seed,6)),r2=r+(60+260*Px.Hash(i,seed,7)),wd=(0.5+3.6*Px.Hash(i,seed,4)*Px.Hash(i,seed,8)); double cx=Math.Cos(a),cy=Math.Sin(a); if(i%5==0)r2=460; t.F(340+cx*r*1.4,200+cy*r,double.NaN, 340+cx*(r+r2)*0.62-cy*wd,200+cy*(r+r2)*0.56+cx*wd, 340+cx*r2*1.25,200+cy*r2,double.NaN, 340+cx*(r+r2)*0.62+cy*wd,200+cy*(r+r2)*0.56-cx*wd); } t.Fecha(new Estilo{luz=0,pincel=0,mancha=0,sombra=0,linha=0,limpa=1}); return t.Revela(); }
  /// O veu da chegada: tinta preta e espinhos que fecham em volta do chefe. Cinza; a luz ganha a cor de cada um no jogo.
  static void Veu(Tela t,int f){ const string NEGRO="040308 0a0810 15121c 2a2634 565066 9c94ac f0e8f8"; double R=new[]{1.06,0.86,0.66,0.50}[f]; t.Abre(NEGRO,0.04); t.Campo(NEGRO,0,0,680,400,(x,y)=>{ double dx=(x-340)/340,dy=(y-200)/200,r=Math.Sqrt(dx*dx+dy*dy),A=Math.Atan2(dy,dx); double q=R+0.10*(Px.Noise(A*5+20,3,1)-0.5)+0.16*(Px.Noise(A*42+99,7,2)-0.45)*(0.6+0.8*Px.Noise(A*9+50,1,3)); return r>q?0.04+0.10*Math.Max(0,1-(r-q)*7):double.NaN; }); t.Fecha(new Estilo{luz=0,pincel=0.6,risco=14,mancha=0.03,sombra=0,linha=0,limpa=6});
    for(int i=0;i<9;i++){ double a0=i*0.698+0.2*Px.Hash(i,5,1),a1=a0+0.9+0.5*Px.Hash(i,5,2),k=R*(1.02+0.16*Px.Hash(i,5,3)),k2=R*(0.92+0.20*Px.Hash(i,5,4)); Func<double,double,double[]> P=(A,K)=>new[]{340+Math.Cos(A)*340*K,200+Math.Sin(A)*200*K}; var p0=P(a0-0.25,k*1.25); var p1=P(a0+(a1-a0)*0.3,k2); var p2=P(a0+(a1-a0)*0.65,k); var p3=P(a1+0.2,k*1.28); t.plano=i+1; t.Abre(NEGRO,0.34); t.Espinhos(8+5*Px.Hash(i,5,5),26,30,i+3,p0[0],p0[1],p1[0],p1[1],p2[0],p2[1],p3[0],p3[1]); t.Fecha(Tela.FIO); } t.Contraluz("4a4458 a49cb4 f8f0ff",0.2,0.9,3,3,0.9,1); }
  /// O que o -what pede: cena_<chefe>, cena_comum (veu e riscos, iguais para todos) ou cena2d, todas.
  public static bool Make(string kind,string art){ var ids=kind=="cena2d"?new[]{"comum","rei","lodo","ossario","neva","fole","sol","lua","peregrino","baltazar","noite"}:kind.StartsWith("cena_")?new[]{kind.Substring(5)}:new string[0]; bool fez=false;
    foreach(var id in ids){ var jobs=new List<Action>(); fez|=Chefe(id,(n,f)=>jobs.Add(()=>f().Save(art+"cena_"+(id=="comum"?"":id+"_")+n+".png"))); Parallel.ForEach(jobs,j=>j()); } return fez; }
  static bool Chefe(string id,Peca a){ switch(id){ case "rei":PintaRei.Pecas(a);return true; case "lodo":PintaLodo.Pecas(a);return true; case "ossario":PintaOssario.Pecas(a);return true; case "neva":PintaNeva.Pecas(a);return true; case "fole":PintaFole.Pecas(a);return true; case "peregrino":PintaPeregrino.Pecas(a);return true; case "baltazar":PintaBaltazar.Pecas(a);return true; case "noite":PintaNoite.Pecas(a);return true; case "sol":PintaSol.Pecas(a);return true; case "lua":PintaSol.PecasLua(a);return true; case "comum": a("veu",()=>Folha(2,4,680,400,Veu)); a("riscosk",()=>Junta(3,Foco(5,170),Foco(6,170),Foco(7,170))); return true; } return false; }
}

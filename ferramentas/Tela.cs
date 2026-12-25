using System; using System.Collections.Generic; using System.Drawing;
// A tela de pintura das cutscenes, a 640x360. Tudo aqui e pincel 2D: cada camada guarda, por pixel, a tinta (uma escala de 6 a 9 tons) e o tom.
// Dobras, volumes e sombras so mexem no tom; no fim cada pixel vira um tom chapado da sua escala, e por cima vem o traco fino, em degraus.

/// Uma escala de tons, do mais escuro ao mais claro, com o matiz mudando no caminho.
public class Tinta { public readonly Color[] c; public Tinta(string s){ var p=s.Split(' '); c=new Color[p.Length]; for(int i=0;i<p.Length;i++)c[i]=Px.H(p[i]); } }

/// Como uma camada e pintada quando fecha.
public class Estilo { public double luz=0.55, seco=0.02, teto=0.5, metal=0, freq=7, pincel=0.7, risco=11, cerda=1.7, ang=1.57, mancha=0.05, sombra=0.30, longe=5, macio=3; public int linha=1, limpa=4;
  public Estilo Com(Action<Estilo> f){ var e=(Estilo)MemberwiseClone(); f(e); return e; } }

public partial class Tela {
  public const double Q=double.NaN;                          // depois de um ponto: ali a curva faz quina
  public const int INK=-90;                                   // traco no tom mais escuro da tinta
  public readonly int w,h; readonly int N; public double lx=-0.62, ly=-0.62, lz=0.48; public int seed=1;
  readonly byte[] M,Fl,Pl; readonly float[] V; readonly sbyte[] D; readonly byte[] R; readonly Color[] G;      // o quadro: tinta, marca, plano, tom, traco, contraluz, cor livre
  readonly byte[] m,fl; readonly float[] v,z,ux,uy; readonly sbyte[] d; int x0,y0,x1,y1; int cur; double tom; public int plano;                     // plano 255: nao recebe contraluz
  readonly List<Tinta> inks=new List<Tinta>{null}; readonly Dictionary<string,int> known=new Dictionary<string,int>();
  float[] best,bs; int[] bseg; Tinta rim;
  public Tela(int a,int b){ w=a;h=b;N=a*b; M=new byte[N];Fl=new byte[N];Pl=new byte[N];V=new float[N];D=new sbyte[N];R=new byte[N];G=new Color[N]; m=new byte[N];fl=new byte[N];v=new float[N];z=new float[N];ux=new float[N];uy=new float[N];d=new sbyte[N]; best=new float[N];bs=new float[N];bseg=new int[N]; for(int i=0;i<N;i++)best[i]=1e9f; x0=w;y0=h;x1=-1;y1=-1; }
  int Mat(string s){ int k; if(known.TryGetValue(s,out k))return k; inks.Add(new Tinta(s)); known[s]=inks.Count-1; return inks.Count-1; }

  // ---------- onde o desenho cai ----------
  double a=1,b=0,c=0,e=1,tx=0,ty=0; readonly Stack<double[]> st=new Stack<double[]>();
  public Tela Em(double x,double y,double k=1,double ang=0,bool flip=false){ st.Push(new[]{a,b,c,e,tx,ty}); double X=a*x+c*y+tx,Y=b*x+e*y+ty,co=Math.Cos(ang)*k,si=Math.Sin(ang)*k,fx=flip?-1:1; double na=a*co*fx+c*si*fx,nb=b*co*fx+e*si*fx,nc=-a*si+c*co,ne=-b*si+e*co; a=na;b=nb;c=nc;e=ne;tx=X;ty=Y; return this; }
  public void Volta(){ var q=st.Pop(); a=q[0];b=q[1];c=q[2];e=q[3];tx=q[4];ty=q[5]; }
  public double Esc{ get{ return Math.Sqrt(Math.Abs(a*e-b*c)); } }
  /// Curva suave que passa pelos pontos; Q depois de um ponto faz quina.
  double[] Curva(double[] q,bool closed){ var px=new List<double>(); var py=new List<double>(); var pk=new List<bool>(); for(int i=0;i<q.Length;){ if(double.IsNaN(q[i])){ pk[pk.Count-1]=true; i++; continue; } px.Add(a*q[i]+c*q[i+1]+tx); py.Add(b*q[i]+e*q[i+1]+ty); pk.Add(false); i+=2; }
    int n=px.Count; var o=new List<double>(); if(n==1){ o.Add(px[0]);o.Add(py[0]); return o.ToArray(); } int seg=closed?n:n-1;
    Func<int,int> at=i=>closed?((i%n)+n)%n:Math.Max(0,Math.Min(n-1,i));
    for(int i=0;i<seg;i++){ int p=at(i-1),r=at(i),s=at(i+1),u=at(i+2); double X=px[s]-px[r],Y=py[s]-py[r],L=Math.Sqrt(X*X+Y*Y); if(L<1e-6)continue; double ax,ay,bx,by;
      if(pk[r]||(!closed&&i==0)){ ax=X;ay=Y; } else { ax=px[s]-px[p];ay=py[s]-py[p]; double l=Math.Sqrt(ax*ax+ay*ay)+1e-9; ax=ax/l*L;ay=ay/l*L; }
      if(pk[s]||(!closed&&i==seg-1)){ bx=X;by=Y; } else { bx=px[u]-px[r];by=py[u]-py[r]; double l=Math.Sqrt(bx*bx+by*by)+1e-9; bx=bx/l*L;by=by/l*L; }
      int st_=Math.Max(1,(int)Math.Ceiling(L/1.6)); if(pk[r]&&pk[s])st_=Math.Max(1,(int)Math.Ceiling(L/6)); for(int j=0;j<st_;j++){ double t=j/(double)st_,t2=t*t,t3=t2*t; o.Add((2*t3-3*t2+1)*px[r]+(t3-2*t2+t)*ax+(-2*t3+3*t2)*px[s]+(t3-t2)*bx); o.Add((2*t3-3*t2+1)*py[r]+(t3-2*t2+t)*ay+(-2*t3+3*t2)*py[s]+(t3-t2)*by); } }
    if(!closed){ o.Add(px[n-1]); o.Add(py[n-1]); } return o.ToArray(); }
  void Enche(double[] p,Action<int> f){ int k=p.Length/2; double lo=1e9,hi=-1e9; for(int i=0;i<k;i++){ lo=Math.Min(lo,p[i*2+1]); hi=Math.Max(hi,p[i*2+1]); } var xs=new List<double>(); for(int y=Math.Max(0,(int)lo-1);y<=Math.Min(h-1,(int)hi+1);y++){ double Y=y+0.5; xs.Clear(); for(int i=0,j=k-1;i<k;j=i++){ double yi=p[i*2+1],yj=p[j*2+1]; if((yi>Y)!=(yj>Y))xs.Add((p[j*2]-p[i*2])*(Y-yi)/(yj-yi)+p[i*2]); } xs.Sort();
      for(int i=0;i+1<xs.Count;i+=2){ int l=Math.Max(0,(int)Math.Ceiling(xs[i]-0.5)),r=Math.Min(w-1,(int)Math.Floor(xs[i+1]-0.5)); for(int x=l;x<=r;x++)f(y*w+x); } } }
  /// Percorre uma faixa de pincel: para cada pixel, "d" de -1 a 1 (de um lado ao outro) e "s" em pixels desde o comeco.
  public delegate void Ponto(int i,double d,double s,double len,double tx,double ty);
  void Faixa(double[] p,Func<double,double> half,Ponto f){ int n=p.Length/2; if(n<2)return; var acc=new double[n]; for(int i=1;i<n;i++)acc[i]=acc[i-1]+Math.Sqrt((p[i*2]-p[i*2-2])*(p[i*2]-p[i*2-2])+(p[i*2+1]-p[i*2-1])*(p[i*2+1]-p[i*2-1])); double len=acc[n-1]; if(len<1e-6)return; var hit=new List<int>();
    for(int i=0;i+1<n;i++){ double X=p[i*2],Y=p[i*2+1],dx=p[i*2+2]-X,dy=p[i*2+3]-Y,l2=dx*dx+dy*dy; if(l2<1e-9)continue; double r=Math.Max(half(acc[i]/len),half(acc[i+1]/len))+0.8;
      for(int y=Math.Max(0,(int)Math.Floor(Math.Min(Y,Y+dy)-r));y<=Math.Min(h-1,(int)(Math.Max(Y,Y+dy)+r));y++)for(int x=Math.Max(0,(int)Math.Floor(Math.Min(X,X+dx)-r));x<=Math.Min(w-1,(int)(Math.Max(X,X+dx)+r));x++){ double qx=x+0.5-X,qy=y+0.5-Y,t=Math.Max(0,Math.Min(1,(qx*dx+qy*dy)/l2)),ex=qx-dx*t,ey=qy-dy*t,q=ex*ex+ey*ey; int k=y*w+x; if(q<best[k]){ if(best[k]>9e8f)hit.Add(k); best[k]=(float)q; bs[k]=(float)(acc[i]+Math.Sqrt(l2)*t); bseg[k]=i; } } }
    foreach(int k in hit){ double q=Math.Sqrt(best[k]),s=bs[k]; int i=bseg[k]; best[k]=1e9f; double r=half(s/len); if(q>r)continue; double dx=p[i*2+2]-p[i*2],dy=p[i*2+3]-p[i*2+1],l=Math.Sqrt(dx*dx+dy*dy); double sd=dx*(k/w+0.5-p[i*2+1])-dy*(k%w+0.5-p[i*2]); f(k,(sd<0?-1:1)*q/Math.Max(r,0.01),s,len,dx/l,dy/l); } }
  /// Grossura de pincel: afina nas duas pontas ("a" e "b" sao as meias larguras do comeco e do fim; "g" a do meio).
  static Func<double,double> Pincel(double a,double g,double b){ return t=>t<0.4?a+(g-a)*Math.Sin(t/0.4*1.5708):b+(g-b)*Math.Cos((t-0.4)/0.6*1.5708); }

  // ---------- a camada aberta ----------
  void Box(int i){ int x=i%w,y=i/w; if(x<x0)x0=x; if(x>x1)x1=x; if(y<y0)y0=y; if(y>y1)y1=y; }
  bool miudo;
  public void Abre(string tinta,double t){ miudo=Esc<0.56; for(int y=Math.Max(0,y0);y<=y1;y++)for(int x=x0;x<=x1;x++){ int i=y*w+x; m[i]=0;fl[i]=0;v[i]=0;z[i]=0;ux[i]=0;uy[i]=0;d[i]=0; } x0=w;y0=h;x1=-1;y1=-1; cur=Mat(tinta); tom=t; }
  void Put(int i,int k,double t){ m[i]=(byte)k; v[i]=(float)t; Box(i); }
  /// Forma cheia, de contorno suave.
  public void F(params double[] q){ int k=cur; double t=tom; Enche(Curva(q,true),i=>Put(i,k,t)); }
  public void FT(string tinta,double t,params double[] q){ int k=Mat(tinta); Enche(Curva(q,true),i=>Put(i,k,t)); }
  /// So por cima do que ja existe na camada.
  public void In(string tinta,double t,params double[] q){ int k=Mat(tinta); Enche(Curva(q,true),i=>{ if(m[i]>0){ m[i]=(byte)k; v[i]=(float)t; } }); }
  public void Fura(params double[] q){ Enche(Curva(q,true),i=>m[i]=0); }
  static double[] Volta(double x,double y,double rx,double ry,double ang){ var q=new double[32]; double co=Math.Cos(ang),si=Math.Sin(ang); for(int i=0;i<16;i++){ double u=Math.Cos(i*Math.PI/8)*rx,t=Math.Sin(i*Math.PI/8)*ry; q[i*2]=x+u*co-t*si; q[i*2+1]=y+u*si+t*co; } return q; }
  public void Oval(double x,double y,double rx,double ry,double ang=0){ F(Volta(x,y,rx,ry,ang)); }
  public void OvalT(string tinta,double t,double x,double y,double rx,double ry,double ang=0){ FT(tinta,t,Volta(x,y,rx,ry,ang)); }
  public void OvalIn(string tinta,double t,double x,double y,double rx,double ry,double ang=0){ In(tinta,t,Volta(x,y,rx,ry,ang)); }
  /// Fita: uma forma com a largura dada ao longo de um caminho.
  public void Fita(double w0,double wm,double w1,params double[] q){ int k=cur; double t=tom,s=Esc; Faixa(Curva(q,false),Pincel(w0*s/2,wm*s/2,w1*s/2),(i,u,l,len,X,Y)=>{ Put(i,k,t); ux[i]+=(float)X; uy[i]+=(float)Y; }); }
  public void FitaT(string tinta,double t,double w0,double wm,double w1,params double[] q){ int k0=cur; double t0=tom; cur=Mat(tinta); tom=t; Fita(w0,wm,w1,q); cur=k0; tom=t0; }
  /// Bordas esfiapadas: dentes de pano ao longo do caminho, caindo na direcao (gx,gy).
  public void Franja(double len,double wide,double gx,double gy,int sd,params double[] q){ var p=Curva(q,false); double s=Esc; int k=cur; double t=tom; int n=p.Length/2; double acc=0,next=0; int j=0; for(int i=1;i<n;i++){ double dx=p[i*2]-p[i*2-2],dy=p[i*2+1]-p[i*2-1],l=Math.Sqrt(dx*dx+dy*dy); while(acc+l>next){ double u=l<1e-6?0:(next-acc)/l,X=p[i*2-2]+dx*u,Y=p[i*2-1]+dy*u,r1=Px.Hash(j,sd,11),r2=Px.Hash(j,sd,12),r3=Px.Hash(j,sd,13),big=Px.Hash(j/5,sd,14); double L=len*s*(0.15+0.55*r1*r1+0.75*big*r1),W=wide*s*(0.5+r2); double sx=dx/(l+1e-9),sy=dy/(l+1e-9),bend=(r3-0.5)*W*2.4;
        Enche(new[]{X-sx*W-gx*2,Y-sy*W-gy*2, X+sx*W-gx*2,Y+sy*W-gy*2, X+gx*L*0.6+sx*(W*0.4+bend*0.5),Y+gy*L*0.6+sy*(W*0.4+bend*0.5), X+gx*L+sx*bend,Y+gy*L+sy*bend, X+gx*L*0.5-sx*(W*0.55-bend*0.3),Y+gy*L*0.5-sy*(W*0.55-bend*0.3)},q_=>{ if(m[q_]==0)Put(q_,k,t); }); next+=wide*s*(0.9+0.9*r2); j++; } acc+=l; } }

  // ---------- relevo e tom ----------
  /// Incha a forma: "r" e a largura da beirada redonda, "k" a altura.
  public void Volume(double r,double k){ r*=Esc; var q=Longe(false); int W=x1-x0+1,H=y1-y0+1; if(W<=0)return; var t=new float[W*H]; for(int y=0;y<H;y++)for(int x=0;x<W;x++){ double u=Math.Min(1,q[y*W+x]/r); t[y*W+x]=(float)(Math.Sqrt(Math.Max(0,1-(1-u)*(1-u)))*r*k); } Borra(t,W,H,Math.Max(1,(int)(r*0.30))); for(int y=0;y<H;y++)for(int x=0;x<W;x++){ int i=(y+y0)*w+x+x0; if(m[i]>0)z[i]+=t[y*W+x]; } }
  /// Uma dobra: crista (amp>0) ou vale (amp<0), afinando nas pontas.
  public void Dobra(double w0,double w1,double amp,params double[] q){ double s=Esc; Faixa(Curva(q,false),t=>Math.Max(0.7,(w0+(w1-w0)*t)*s/2),(i,u,l,len,X,Y)=>{ if(m[i]==0)return; double t=l/len,k=Math.Min(1,Math.Min(t/0.18,(1-t)/0.12+0.35)),g=(1-u*u); z[i]+=(float)(amp*s*g*g*k); ux[i]+=(float)(X*g*2); uy[i]+=(float)(Y*g*2); }); }
  /// Clareia ou escurece um pedaco, com beirada macia.
  public void Tom(double dv,double soft,params double[] q){ if(x1<x0)return; int W=x1-x0+1,H=y1-y0+1; var t=new float[W*H]; Enche(Curva(q,true),i=>{ int x=i%w-x0,y=i/w-y0; if(x>=0&&y>=0&&x<W&&y<H)t[y*W+x]=(float)dv; }); if(soft>0)Borra(t,W,H,Math.Max(1,(int)(soft*Esc/2))); for(int y=0;y<H;y++)for(int x=0;x<W;x++){ int i=(y+y0)*w+x+x0; if(m[i]>0)v[i]+=t[y*W+x]; } }
  public void TomOval(double dv,double soft,double x,double y,double rx,double ry,double ang=0){ Tom(dv,soft,Volta(x,y,rx,ry,ang)); }
  /// Do ponto A (dv0) ao ponto B (dv1).
  public void Degrade(double ax,double ay,double dv0,double bx,double by,double dv1){ double X=a*ax+c*ay+tx,Y=b*ax+e*ay+ty,dx=a*bx+c*by+tx-X,dy=b*bx+e*by+ty-Y,l=dx*dx+dy*dy; for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){ int i=y*w+x; if(m[i]==0)continue; double t=Math.Max(0,Math.Min(1,((x-X)*dx+(y-Y)*dy)/l)); v[i]+=(float)(dv0+(dv1-dv0)*t); } }

  // ---------- traco ----------
  /// Desenho pequeno pede traco mais fino e menos preto.
  double Fino{ get{ double s=Esc; return s>=1?1:Math.Max(0.5,0.35+0.65*s); } }
  void Marca(int i,int k){ if(m[i]==0)return; if(k==INK&&miudo)k=-3; if(k<=-20||d[i]>-20)d[i]=(sbyte)k; }
  /// Traco de pincel que afina: "g" e a grossura no meio, em pixels da tela; "k" os degraus (INK = preto da tinta).
  public void T(double g,int k,params double[] q){ g*=Fino; Faixa(Curva(q,false),Pincel(0.45,Math.Max(0.5,g/2),0.35),(i,u,l,len,X,Y)=>Marca(i,k)); }
  /// Traco de grossura igual.
  public void Linha(double g,int k,params double[] q){ g*=Fino; Faixa(Curva(q,false),t=>Math.Max(0.5,g/2),(i,u,l,len,X,Y)=>Marca(i,k)); }
  /// Sulco gravado: o risco escuro e, do lado de la da luz, o fio claro.
  public void Grava(double g,params double[] q){ if(miudo)return; var p=Curva(q,false); int ox=lx<0?1:-1,oy=ly<0?1:-1; var t=new List<int>(); Faixa(p,Pincel(0.5,Math.Max(0.5,g/2),0.5),(i,u,l,len,X,Y)=>t.Add(i)); foreach(int i in t){ int j=i+ox+oy*w; if(j>=0&&j<N&&m[j]>0&&d[j]==0)d[j]=1; } foreach(int i in t)Marca(i,-2); }
  /// Linha paralela a beirada da forma, de "a" ate "b" pixels para dentro; "k" degraus.
  public void Friso(double a_,double b_,int k){ var q=Longe(false); int W=x1-x0+1,H=y1-y0+1; for(int y=0;y<H;y++)for(int x=0;x<W;x++){ double u=q[y*W+x]; if(u>=a_&&u<b_)Marca((y+y0)*w+x+x0,k); } }
  /// O mesmo, em relevo: levanta a moldura e deixa um sulco por dentro.
  public void Moldura(double g,double alt){ g*=Fino; var q=Longe(false); int W=x1-x0+1,H=y1-y0+1; for(int y=0;y<H;y++)for(int x=0;x<W;x++){ double u=q[y*W+x]; int i=(y+y0)*w+x+x0; if(m[i]==0)continue; if(u<g){ double t=u/g*2-1; z[i]+=(float)(alt*Math.Sqrt(Math.Max(0,1-t*t))); } else if(u<g+1.3)Marca(i,-3); } }
  /// Troca a tinta da moldura (friso de ouro numa placa de aco).
  public void Debrum(string tinta,double g,double t){ g=Math.Max(1.6,g*Fino); int k=Mat(tinta); var q=Longe(false); int W=x1-x0+1,H=y1-y0+1; for(int y=0;y<H;y++)for(int x=0;x<W;x++){ double u=q[y*W+x]; int i=(y+y0)*w+x+x0; if(m[i]==0)continue; if(u<g){ m[i]=(byte)k; v[i]=(float)t; double r=u/g*2-1; z[i]+=(float)(g*0.45*Math.Sqrt(Math.Max(0,1-r*r))); } else if(u<g+1.4)Marca(i,INK); } }
  public void Rebite(double x,double y,double r){ double X=a*x+c*y+tx,Y=b*x+e*y+ty; if(r*Esc<1){ int i=(int)Y*w+(int)X; if(X>=0&&Y>=0&&X<w&&Y<h)Marca(i,2); return; } r=Math.Max(1.4,r*Esc); for(int j=(int)(Y-r-2);j<=Y+r+2;j++)for(int i=(int)(X-r-2);i<=X+r+2;i++){ if(i<0||j<0||i>=w||j>=h)continue; double dx=i+0.5-X,dy=j+0.5-Y,q=Math.Sqrt(dx*dx+dy*dy),s=(dx*lx+dy*ly)/r; if(q<r)Marca(j*w+i,s>0.35?3:s<-0.45?-2:1); else if(q<r+1.1)Marca(j*w+i,s<0?INK:-2); } }
  public void Rebites(double r,double step,params double[] q){ var p=Curva(q,false); double acc=0,next=0; step*=Esc; for(int i=2;i<p.Length;i+=2){ double dx=p[i]-p[i-2],dy=p[i+1]-p[i-1],l=Math.Sqrt(dx*dx+dy*dy); while(acc+l>=next){ double u=l<1e-9?0:(next-acc)/l; double X=p[i-2]+dx*u,Y=p[i-1]+dy*u; st.Push(new[]{a,b,c,e,tx,ty}); double k=Esc; a=k;b=0;c=0;e=k;tx=X;ty=Y; Rebite(0,0,r); Volta(); next+=step; } acc+=l; } }
  /// Riscos soltos, todos na mesma direcao (metal usado).
  public void Arranha(int n,double len,double ang,int sd){ int W=x1-x0,H=y1-y0; for(int i=0;i<n;i++){ double X=x0+Px.Hash(i,sd,21)*W,Y=y0+Px.Hash(i,sd,22)*H,an=ang+(Px.Hash(i,sd,23)-0.5)*0.9,L=len*(0.3+0.7*Px.Hash(i,sd,24)); int k=i%3==0?1:-1; for(double t=0;t<L;t++){ int x=(int)(X+Math.Cos(an)*t),y=(int)(Y+Math.Sin(an)*t); if(x>=0&&y>=0&&x<w&&y<h&&d[y*w+x]==0)Marca(y*w+x,k); } } }
  /// Rachadura que se divide.
  public void Racha(double x,double y,double ang,double len,int sd,int depth=0){ if(miudo)return; double X=a*x+c*y+tx,Y=b*x+e*y+ty,an=ang; len*=depth==0?Esc:1; int ox=lx<0?1:-1; for(double t=0;t<len;t++){ if(t%4<1)an+=(Px.Hash((int)t,sd,31)-0.5)*1.5; an+=(ang-an)*0.12; X+=Math.Cos(an);Y+=Math.Sin(an); int i=(int)Math.Floor(X),j=(int)Math.Floor(Y); if(i<0||j<0||i>=w||j>=h)return; Marca(j*w+i,INK); if(t<len*0.5&&i+1<w&&depth==0)Marca(j*w+i+1,INK); int q=(j+1)*w+i+ox*(depth==0&&t<len*0.5?2:1); if(q>=0&&q<N&&m[q]>0&&d[q]==0)d[q]=1; if(depth<2&&Px.Hash((int)t,sd,32)<0.07)RachaT(X,Y,an+(Px.Hash((int)t,sd,33)<0.5?-1:1)*(0.5+0.6*Px.Hash((int)t,sd,34)),(len-t)*0.55,sd*7+(int)t,depth+1); } }
  void RachaT(double X,double Y,double ang,double len,int sd,int depth){ st.Push(new[]{a,b,c,e,tx,ty}); a=1;b=0;c=0;e=1;tx=0;ty=0; Racha(X,Y,ang,len,sd,depth); Volta(); }

  // ---------- contas de imagem ----------
  static void Borra(float[] t,int W,int H,int r){ if(W<=0||H<=0)return; var o=new float[t.Length]; double n=2*r+1; for(int k=0;k<2;k++){ for(int y=0;y<H;y++){ int l=y*W; double s=0; for(int x=-r;x<=r;x++)s+=t[l+Math.Max(0,Math.Min(W-1,x))]; for(int x=0;x<W;x++){ o[l+x]=(float)(s/n); s+=t[l+Math.Min(W-1,x+r+1)]-t[l+Math.Max(0,x-r)]; } } for(int x=0;x<W;x++){ double s=0; for(int y=-r;y<=r;y++)s+=o[Math.Max(0,Math.Min(H-1,y))*W+x]; for(int y=0;y<H;y++){ t[y*W+x]=(float)(s/n); s+=o[Math.Min(H-1,y+r+1)*W+x]-o[Math.Max(0,y-r)*W+x]; } } } }
  /// Distancia (em pixels) de cada ponto da camada ate a beirada, na caixa da camada.
  float[] Longe(bool _){ int W=x1-x0+1,H=y1-y0+1; if(W<=0)return new float[0]; var g=new float[W*H]; var o=new float[W*H]; for(int x=0;x<W;x++){ float s=y0==0?1e6f:0; for(int y=0;y<H;y++){ s=m[(y+y0)*w+x+x0]>0?s+1:0; g[y*W+x]=s; } s=y1==h-1?1e6f:0; for(int y=H-1;y>=0;y--){ s=m[(y+y0)*w+x+x0]>0?s+1:0; g[y*W+x]=Math.Min(g[y*W+x],s); } }
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){ float r=g[y*W+x]; if(r==0)continue; float q=r*r; for(int k=1;k<=W&&k*k<q;k++){ int l=x-k,t=x+k; if(l<0&&t>=W)break; float gl=l<0?(x0==0?1e6f:0):g[y*W+l],gr=t>=W?(x1==w-1?1e6f:0):g[y*W+t]; float u=Math.Min(gl,gr); u=u*u+k*k; if(u<q)q=u; } o[y*W+x]=(float)Math.Sqrt(q)-0.5f; } return o; }

  // ---------- fechar ----------
  /// Fecha a camada: o relevo vira tom, o pincel corta as beiradas do tom, e ela cobre (e escurece) o que esta embaixo.
  public void Fecha(Estilo s){ if(x1<x0)return; int W=x1-x0+1,H=y1-y0+1; var add=new float[W*H]; double fl0=lz/Math.Sqrt(lx*lx+ly*ly+lz*lz),ll=Math.Sqrt(lx*lx+ly*ly+lz*lz); int sd=seed++*131;
    Func<int,int,int,float> Z=(i,j,k)=>i<x0||j<y0||i>x1||j>y1||m[j*w+i]==0?z[k]*0.55f:z[j*w+i];
    // direcao do pincel: a das dobras, alisada
    var fx=new float[W*H]; var fy=new float[W*H]; double bx=Math.Cos(s.ang),by=Math.Sin(s.ang); for(int y=0;y<H;y++)for(int x=0;x<W;x++){ int i=(y+y0)*w+x+x0; double X=ux[i],Y=uy[i]; if(X*bx+Y*by<0){ X=-X;Y=-Y; } fx[y*W+x]=(float)X; fy[y*W+x]=(float)Y; } Borra(fx,W,H,3); Borra(fy,W,H,3);
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){ int i=(y+y0)*w+x+x0; if(m[i]==0)continue; int X=x+x0,Y=y+y0; double gx=(Z(X+1,Y,i)-Z(X-1,Y,i))/2,gy=(Z(X,Y+1,i)-Z(X,Y-1,i))/2,q=1/Math.Sqrt(1+gx*gx+gy*gy),nx=-gx*q,ny=-gy*q; double t=(nx*lx+ny*ly+q*lz)/ll-fl0; double r=s.luz*t; r=Math.Sign(r)*Math.Min(s.teto,Math.Max(0,Math.Abs(r)-s.seco)*1.25); if(s.metal>0)r+=s.metal*Math.Sin(nx*s.freq+ny*s.freq*0.8+0.6)*Math.Min(1,Math.Sqrt(nx*nx+ny*ny)*2.2);
      if(s.mancha>0)r+=(Px.Fbm(X/26.0,Y/26.0,sd)-0.5)*2*s.mancha; add[y*W+x]=(float)r; }
    if(s.pincel>0)for(int y=0;y<H;y++)for(int x=0;x<W;x++){ int i=(y+y0)*w+x+x0; if(m[i]==0)continue; int nn=inks[m[i]].c.Length; double X=x+x0+0.5,Y=y+y0+0.5,sum=0,kk=0; for(int side=-1;side<=1;side+=2){ double PX=X,PY=Y; for(int t=side<0?0:1;t<s.risco;t++){ int cx=(int)PX-x0,cy=(int)PY-y0; if(cx<0||cy<0||cx>=W||cy>=H)break; double dx=fx[cy*W+cx]+bx*0.12,dy=fy[cy*W+cx]+by*0.12,l=Math.Sqrt(dx*dx+dy*dy)+1e-6; sum+=s.cerda<=1?Px.Hash((int)PX,(int)PY,sd+5):Px.Noise(PX/s.cerda,PY/s.cerda,sd+5); kk++; PX+=side*dx/l; PY+=side*dy/l; } } add[y*W+x]+=(float)((sum/kk-0.5)*Math.Sqrt(kk)*2.6*s.pincel/nn*0.5); }
    // sombra no que esta embaixo
    if(s.sombra>0){ int pad=(int)(s.longe+s.macio*2+3),SW=W+pad*2,SH=H+pad*2; var t=new float[SW*SH]; for(int y=0;y<H;y++)for(int x=0;x<W;x++)if(m[(y+y0)*w+x+x0]>0)t[(y+pad)*SW+x+pad]=1; Borra(t,SW,SH,Math.Max(1,(int)s.macio)); double l=Math.Sqrt(lx*lx+ly*ly)+1e-9; int ox=(int)Math.Round(-lx/l*s.longe),oy=(int)Math.Round(-ly/l*s.longe); for(int y=0;y<SH;y++)for(int x=0;x<SW;x++){ int X=x+x0-pad,Y=y+y0-pad; if(X<0||Y<0||X>=w||Y>=h)continue; int i=Y*w+X; if(M[i]==0||(Fl[i]&1)!=0)continue; int px=x-ox,py=y-oy; double q=px<0||py<0||px>=SW||py>=SH?0:t[py*SW+px]; double q2=t[y*SW+x]; V[i]-=(float)(s.sombra*Math.Max(q,q2*0.7)); } }
    // o fio escuro em volta
    if(s.linha>0)for(int y=y0-1;y<=y1+1;y++)for(int x=x0-1;x<=x1+1;x++){ if(x<0||y<0||x>=w||y>=h)continue; int i=y*w+x; if(m[i]>0||M[i]==0||(Fl[i]&1)!=0)continue; bool L=x>0&&m[i-1]>0,Rr=x<w-1&&m[i+1]>0,U=y>0&&m[i-w]>0,B=y<h-1&&m[i+w]>0; if(!(L||Rr||U||B))continue; double nx=(L?1:0)-(Rr?1:0),ny=(U?1:0)-(B?1:0),q=nx*lx+ny*ly; if(q>0.2&&s.linha==1)D[i]=(sbyte)Math.Min((int)D[i],-2); else D[i]=(sbyte)(miudo?-4:INK); }
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){ int i=(y+y0)*w+x+x0; if(m[i]==0)continue; M[i]=m[i]; V[i]=v[i]+((fl[i]&1)!=0?0:add[y*W+x]); D[i]=d[i]; Fl[i]=(byte)(fl[i]|(s.limpa<<1)); Pl[i]=(byte)plano; G[i]=Color.Empty; } }
  /// O que esta na camada brilha sozinho: sem sombra nem contraluz.
  public void Acende(){ for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){ int i=y*w+x; if(m[i]>0)fl[i]|=1; } }

  // ---------- luz do quadro inteiro ----------
  /// Escurece ou clareia o quadro todo por uma conta (x,y) -> tom.
  public void Clima(Func<double,double,double> f){ for(int y=0;y<h;y++)for(int x=0;x<w;x++){ int i=y*w+x; if(M[i]>0&&(Fl[i]&1)==0)V[i]+=(float)f(x,y); } }
  /// So nas camadas pintadas com "plano" entre p0 e p1.
  public void ClimaPlano(double dv,int p0,int p1){ for(int i=0;i<N;i++)if(M[i]>0&&(Fl[i]&1)==0&&Pl[i]>=p0&&Pl[i]<=p1)V[i]+=(float)dv; }
  public void ClimaOval(double dv,double x,double y,double rx,double ry){ double X=a*x+c*y+tx,Y=b*x+e*y+ty,s=Esc; Clima((i,j)=>{ double p=(i-X)/(rx*s),q=(j-Y)/(ry*s),r=1-p*p-q*q; return r<=0?0:dv*Math.Min(1,r*1.6); }); }
  /// Contraluz: a beirada virada para (dx,dy) acende na cor "tinta" (3 tons), com a parte de dentro cortada em pinceladas.
  public void Contraluz(string tinta,double dx,double dy,double wide,int sd,double inner=0.45,int gap=2,double falha=0.25){ var t=new Tinta(tinta); if(rim==null)rim=t; int bank=t==rim?0:1; if(bank==1)rim2=t; double l=Math.Sqrt(dx*dx+dy*dy); dx/=l;dy/=l; int W=(int)Math.Ceiling(wide); var o=new byte[N];
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){ int i=y*w+x; if(M[i]==0||(Fl[i]&1)!=0||D[i]<=-20||Pl[i]==255)continue; double hit=0; bool empty=false; for(int k=1;k<=W+1;k++){ int X=(int)Math.Round(x+dx*k),Y=(int)Math.Round(y+dy*k); if(X<0||Y<0||X>=w||Y>=h)break; int j=Y*w+X; if(M[j]==0){ hit=k; empty=true; break; } if(Pl[i]-Pl[j]>=gap||Pl[j]==255){ hit=k; break; } } if(hit==0)continue;
      double along=x*-dy+y*dx,n=Px.Noise(along/17.0,sd,sd+3)*0.75+Px.Noise(along/5.0,sd+9,sd+4)*0.35,jag=(Px.Noise(along/1.7,(x*dx+y*dy)/9.0,sd+6)-0.5)*0.55; double lim=wide*Math.Max(0,n*1.25-falha+jag)*(empty?1:inner); if(hit>lim+0.6)continue; double q=hit/(lim+0.6); o[i]=(byte)((q<0.40&&lim>2.2?3:q<0.86?2:1)+bank*3); }
    Varre(o,6); for(int i=0;i<N;i++)if(o[i]>0&&(R[i]==0||bank==0))R[i]=o[i]; }
  /// Apaga manchinhas com menos de "min" pixels.
  void Varre(byte[] o,int min){ var seen=new bool[N]; var q=new List<int>(); for(int s=0;s<N;s++){ if(o[s]==0||seen[s])continue; q.Clear(); q.Add(s); seen[s]=true; for(int k=0;k<q.Count;k++){ int i=q[k],x=i%w,y=i/w; for(int Y=Math.Max(0,y-1);Y<=Math.Min(h-1,y+1);Y++)for(int X=Math.Max(0,x-1);X<=Math.Min(w-1,x+1);X++){ int j=Y*w+X; if(o[j]>0&&!seen[j]){ seen[j]=true; q.Add(j); } } } if(q.Count<min)foreach(int i in q)o[i]=0; } }
  Tinta rim2;
  /// Luz colorida que se espalha a partir de um ponto, em degraus.
  public class Foco { public double x,y,r,k; public Color c; } public readonly List<Foco> focos=new List<Foco>();
  public void Brilha(double x,double y,double r,string cor,double k){ focos.Add(new Foco{x=a*x+c*y+tx,y=b*x+e*y+ty,r=r*Esc,k=k,c=Px.H(cor)}); }

  // ---------- revelar ----------
  /// Cada pixel no seu tom. Manchas pequenas demais somem; o traco fino entra depois, inteiro.
  public Img Revela(){ var id=new int[N]; for(int i=0;i<N;i++)id[i]=M[i]==0?-1:Math.Max(0,Math.Min(inks[M[i]].c.Length-1,(int)Math.Floor(V[i]*inks[M[i]].c.Length)));
    for(int pass=0;pass<2;pass++){ var seen=new bool[N]; var q=new List<int>(); for(int s=0;s<N;s++){ if(id[s]<0||seen[s])continue; int lim=Fl[s]>>1; q.Clear(); q.Add(s); seen[s]=true; for(int k=0;k<q.Count;k++){ int i=q[k],x=i%w; for(int o=0;o<4;o++){ int j=o==0?(x>0?i-1:-1):o==1?(x<w-1?i+1:-1):o==2?i-w:i+w; if(j<0||j>=N||seen[j]||M[j]!=M[s]||id[j]!=id[s])continue; seen[j]=true; q.Add(j); } } if(q.Count>=lim)continue;
        var cnt=new int[12]; foreach(int i in q){ int x=i%w; for(int o=0;o<4;o++){ int j=o==0?(x>0?i-1:-1):o==1?(x<w-1?i+1:-1):o==2?i-w:i+w; if(j>=0&&j<N&&M[j]==M[s]&&id[j]!=id[s]&&id[j]<12)cnt[id[j]]++; } } int bst=-1; for(int k=0;k<12;k++)if(cnt[k]>0&&(bst<0||cnt[k]>cnt[bst]))bst=k; if(bst>=0)foreach(int i in q)id[i]=bst; } }
    var im=new Img(w,h); for(int i=0;i<N;i++){ if(M[i]==0)continue; var r=inks[M[i]].c; int k=Math.Max(0,Math.Min(r.Length-1,id[i]+D[i])); Color col=r[k]; if(R[i]>0&&D[i]>-20){ var t=R[i]>3?rim2:rim; col=t.c[Math.Min(t.c.Length-1,(R[i]-1)%3)]; } else if(R[i]>0){ var t=R[i]>3?rim2:rim; col=Px.Mix(col,t.c[0],0.45); }
      if((Fl[i]&1)==0)foreach(var f in focos){ double dx=i%w+0.5-f.x,dy=i/w+0.5-f.y,u=1-Math.Sqrt(dx*dx+dy*dy)/f.r; if(u<=0)continue; u+=(Px.Noise(i%w/5.0,i/w/5.0,77)-0.5)*0.16; double kk=u>0.66?1:u>0.40?0.62:u>0.16?0.30:0; if(kk==0)continue; double lum=(col.R*0.3+col.G*0.59+col.B*0.11)/255; col=Px.Mix(col,Px.Mix(Px.Mul(f.c,0.35),f.c,Math.Min(1,lum*1.9)),kk*f.k); } im.p[i]=col; }
    return im; }
}

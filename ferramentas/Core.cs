// Renderizador de pixel art: modelos simples em 3D -> luz -> paleta limitada -> contorno.
using System; using System.Collections.Generic; using System.Drawing; using System.Drawing.Imaging; using System.Threading.Tasks; using System.Runtime.InteropServices;
public struct V { public double x,y,z; public V(double a,double b,double c){x=a;y=b;z=c;}
  public static V operator+(V a,V b){return new V(a.x+b.x,a.y+b.y,a.z+b.z);} public static V operator-(V a,V b){return new V(a.x-b.x,a.y-b.y,a.z-b.z);}
  public static V operator*(V a,double s){return new V(a.x*s,a.y*s,a.z*s);} public static double Dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
  public static V Cross(V a,V b){return new V(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);} public double Len{get{return Math.Sqrt(x*x+y*y+z*z);}}
  public V N{get{double l=Len;return l<1e-9?new V(0,1,0):this*(1/l);}} public static V Lerp(V a,V b,double t){return a+(b-a)*t;}
  public V RotY(double a){double c=Math.Cos(a),s=Math.Sin(a);return new V(x*c+z*s,y,-x*s+z*c);} public V RotX(double a){double c=Math.Cos(a),s=Math.Sin(a);return new V(x,y*c-z*s,y*s+z*c);} public V RotZ(double a){double c=Math.Cos(a),s=Math.Sin(a);return new V(x*c-y*s,x*s+y*c,z);} }
public class Mat { public int a=255; public Color[] r; public double spec,dith=0.5,noise,glow; public int nk; // nk: 0 liso 1 tecido 2 grao 3 metal
  public Mat(string hex,double spec=0,double noise=0,int nk=0,double glow=0,int n=7){ r=Px.Ramp(hex,n); this.spec=spec;this.noise=noise;this.nk=nk;this.glow=glow; } }
public class Prim { public int t; public V a,b,c,u,v,w; public double ra,rb,k; public Mat m; public int g,ord; public bool neg; public V bc; public double br; }
public class Decal { public V p; public Color c; public double tol; }
public static class Px {
  public static Color H(string s){ return Color.FromArgb(255,Convert.ToInt32(s.Substring(0,2),16),Convert.ToInt32(s.Substring(2,2),16),Convert.ToInt32(s.Substring(4,2),16)); }
  static int B(double v){ return (int)Math.Max(0,Math.Min(255,v)); }
  public static Color Mix(Color a,Color b,double t){ return Color.FromArgb(255,B(a.R+(b.R-a.R)*t),B(a.G+(b.G-a.G)*t),B(a.B+(b.B-a.B)*t)); }
  public static Color Mul(Color a,double f){ return Color.FromArgb(a.A,B(a.R*f),B(a.G*f),B(a.B*f)); }
  // sombras puxam para o roxo-azulado, luzes para o amarelo palido
  public static Color[] Ramp(string hex,int n){ var b=H(hex); var r=new Color[n]; Color sh=Color.FromArgb(18,12,28), li=Color.FromArgb(250,226,186);
    for(int i=0;i<n;i++){ double t=(double)i/(n-1); if(t<0.6){ double u=t/0.6; r[i]=Mix(Mix(sh,Mul(b,0.35),0.45),b,Math.Pow(u,1.15)); } else { double u=(t-0.6)/0.4; r[i]=Mix(b,li,u*0.36); } } return r; }
  static readonly int[] bay={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
  public static double Bayer(int x,int y){ return (bay[(y&3)*4+(x&3)]+0.5)/16-0.5; }
  public static double Hash(int x,int y,int s){ unchecked{ uint h=(uint)(x*374761393+y*668265263+s*1274126177); h=(h^(h>>13))*1274126177; return ((h^(h>>16))&0xffffff)/16777216.0; } }
  public static double Noise(double x,double y,int s){ int ix=(int)Math.Floor(x),iy=(int)Math.Floor(y); double fx=x-ix,fy=y-iy; fx=fx*fx*(3-2*fx);fy=fy*fy*(3-2*fy); double a=Hash(ix,iy,s),b=Hash(ix+1,iy,s),c=Hash(ix,iy+1,s),d=Hash(ix+1,iy+1,s); return (a+(b-a)*fx)*(1-fy)+(c+(d-c)*fx)*fy; }
  public static double Fbm(double x,double y,int s){ return Noise(x,y,s)*0.55+Noise(x*2.1,y*2.1,s+1)*0.3+Noise(x*4.3,y*4.3,s+2)*0.15; }
}
public class Img { public int w,h; public Color[] p; public Img(int a,int b){w=a;h=b;p=new Color[a*b];}
  public Color this[int x,int y]{ get{ return x<0||y<0||x>=w||y>=h?Color.Transparent:p[y*w+x]; } set{ if(x>=0&&y>=0&&x<w&&y<h)p[y*w+x]=value; } }
  public void Blit(Img o,int x,int y){ for(int j=0;j<o.h;j++)for(int i=0;i<o.w;i++){ var c=o[i,j]; if(c.A==255)this[x+i,y+j]=c; else if(c.A>0){ var d=this[x+i,y+j]; double a=c.A/255.0; if(d.A==0)this[x+i,y+j]=c; else { var m=Px.Mix(Color.FromArgb(255,d.R,d.G,d.B),c,a); this[x+i,y+j]=Color.FromArgb(Math.Max(d.A,c.A),m.R,m.G,m.B);} } } }
  public void Save(string f){ var b=new Bitmap(w,h,PixelFormat.Format32bppArgb); var d=b.LockBits(new Rectangle(0,0,w,h),ImageLockMode.WriteOnly,b.PixelFormat); var a=new int[w*h]; for(int i=0;i<a.Length;i++)a[i]=p[i].A==0?0:p[i].ToArgb(); Marshal.Copy(a,0,d.Scan0,a.Length); b.UnlockBits(d); b.Save(f,ImageFormat.Png); b.Dispose(); }
  public Img Scale(int s,Color bg){ var o=new Img(w*s,h*s); for(int y=0;y<o.h;y++)for(int x=0;x<o.w;x++){ var c=p[(y/s)*w+x/s]; o.p[y*o.w+x]=c.A==0?bg:Px.Mix(bg,Color.FromArgb(255,c.R,c.G,c.B),c.A/255.0);} return o; }
}
public partial class Scene {
  public List<Prim> ps=new List<Prim>(); public List<Decal> ds=new List<Decal>(); int g=1000;
  public int NewGroup(){ return ++g; }
  public bool neg; Prim Add(Prim p){ if(p.g==0)p.g=NewGroup(); p.ord=ps.Count; p.neg=neg; ps.Add(p); return p; }
  public void Cone(V a,V b,double ra,double rb,Mat m,int g=0,double k=0){ Add(new Prim{t=0,a=a,b=b,ra=ra,rb=rb,m=m,g=g,k=k,bc=V.Lerp(a,b,0.5),br=(b-a).Len/2+Math.Max(ra,rb)+k}); }
  public void Ball(V a,double r,Mat m,int g=0,double k=0){ Cone(a,a+new V(0,0.01,0),r,r,m,g,k); }
  public void Ell(V a,V rad,Mat m,int g=0,double k=0,V? up=null,V? fw=null){ V w=(fw??new V(0,0,1)).N; V u=V.Cross(up??new V(0,1,0),w).N; V v=V.Cross(w,u); Add(new Prim{t=1,a=a,b=rad,u=u,v=v,w=w,m=m,g=g,k=k,bc=a,br=Math.Max(rad.x,Math.Max(rad.y,rad.z))+k}); }
  public void Tri(V a,V b,V c,double th,Mat m,int g=0,double k=0){ V n=V.Cross(b-a,a-c).N; V ce=(a+b+c)*(1.0/3); double r=Math.Max((a-ce).Len,Math.Max((b-ce).Len,(c-ce).Len)); Add(new Prim{t=2,a=a,b=b,c=c,ra=th,u=n,m=m,g=g,k=k,bc=ce,br=r+th+k}); }
  public void Quad(V a,V b,V c,V d,double th,Mat m,int g=0,double k=0){ if(g==0)g=NewGroup(); Tri(a,b,c,th,m,g,k); Tri(a,c,d,th,m,g,k); }
  public void Box(V a,V half,double r,Mat m,V? up=null,V? fw=null,int g=0,double k=0){ V w=(fw??new V(0,0,1)).N; V u=V.Cross(up??new V(0,1,0),w).N; V v=V.Cross(w,u); Add(new Prim{t=3,a=a,b=half,ra=r,u=u,v=v,w=w,m=m,g=g,k=k,bc=a,br=half.Len+r+k}); }
  public void Dot(V p,string c,double tol=1.6){ ds.Add(new Decal{p=p,c=Px.H(c),tol=tol}); }
  static double D(Prim q,V p){ switch(q.t){
    case 0:{ V pa=p-q.a,ba=q.b-q.a; double h=V.Dot(pa,ba)/V.Dot(ba,ba); h=h<0?0:h>1?1:h; return (pa-ba*h).Len-(q.ra+(q.rb-q.ra)*h); }
    case 1:{ V d=p-q.a; double X=V.Dot(d,q.u),Y=V.Dot(d,q.v),Z=V.Dot(d,q.w); double k0=new V(X/q.b.x,Y/q.b.y,Z/q.b.z).Len,k1=new V(X/(q.b.x*q.b.x),Y/(q.b.y*q.b.y),Z/(q.b.z*q.b.z)).Len; return k1<1e-9?-Math.Min(q.b.x,Math.Min(q.b.y,q.b.z)):k0*(k0-1)/k1; }
    case 2:{ V ba=q.b-q.a,cb=q.c-q.b,ac=q.a-q.c,pa=p-q.a,pb=p-q.b,pc=p-q.c,n=q.u; double s=Math.Sign(V.Dot(V.Cross(ba,n),pa))+Math.Sign(V.Dot(V.Cross(cb,n),pb))+Math.Sign(V.Dot(V.Cross(ac,n),pc)); double r; if(s<2)r=Math.Min(Sg(ba,pa),Math.Min(Sg(cb,pb),Sg(ac,pc))); else {double e=V.Dot(n,pa);r=e*e;} return Math.Sqrt(r)-q.ra; }
    default:{ V d=p-q.a; double X=Math.Abs(V.Dot(d,q.u))-q.b.x,Y=Math.Abs(V.Dot(d,q.v))-q.b.y,Z=Math.Abs(V.Dot(d,q.w))-q.b.z; return new V(Math.Max(X,0),Math.Max(Y,0),Math.Max(Z,0)).Len+Math.Min(Math.Max(X,Math.Max(Y,Z)),0)-q.ra; } } }
  static double Sg(V e,V p){ double t=V.Dot(e,p)/V.Dot(e,e); t=t<0?0:t>1?1:t; V d=e*t-p; return V.Dot(d,d); }
  static double Map(List<Prim> l,V p,out Prim best){ double res=1e9; best=null; double cur=1e9; int cg=-1; Prim cb=null; double cbd=1e9;
    for(int i=0;i<l.Count;i++){ var q=l[i]; double d=D(q,p); if(q.g!=cg){ if(cur<res){res=cur;best=cb;} cg=q.g;cur=q.neg?1e3:d;cb=q;cbd=q.neg?1e3:d; } else if(q.neg){ double h=q.k>0?Math.Max(q.k-Math.Abs(cur+d),0)/q.k:0; cur=Math.Max(cur,-d)+h*h*q.k*0.25; } else { if(d<cbd){cbd=d;cb=q;} if(q.k>0){ double h=Math.Max(q.k-Math.Abs(cur-d),0)/q.k; cur=Math.Min(cur,d)-h*h*q.k*0.25; } else cur=Math.Min(cur,d); } }
    if(cur<res){res=cur;best=cb;} return res; }
  static double Pat(int k,V p){ if(k==4){ double r=p.y*0.21-p.z*0.0; int row=(int)Math.Floor(r); double fr=r-row; double u=p.x*0.17+(row&1)*0.5+Px.Hash(row,2,4)*0.2; int c=(int)Math.Floor(u); double fu=u-c; return (Px.Hash(c,row,8)-0.5)*0.9+(fr<0.24?-1.1:fr>0.8?0.45:0)+(fu<0.12?-0.7:0); }
    if(k==5){ double u=p.x*0.24+p.z*0.24; int c=(int)Math.Floor(u); return (u-c<0.16?-1.1:0)+(Px.Hash(c,1,3)-0.5)*0.7+(Px.Noise(p.y*0.25,c*7,6)-0.5)*0.8; }
    double q=p.y*0.24; int w=(int)Math.Floor(q); double v=(p.x+p.z)*0.13+(w&1)*0.5; int e=(int)Math.Floor(v); return (q-w<0.18?-1.0:0)+(v-e<0.1?-1.0:0)+(Px.Hash(e,w,5)-0.5)*0.9; }
  // yaw: direcao; pitch: inclinacao da camera; (cx,by): pixel do chao sob o modelo
  public V key=new V(-0.55,0.75,0.6).N, rim=new V(0.75,0.25,-0.55).N; public double amb=0.2,rimPow=0.35; public bool shadows=false; public bool outline=true, flat=false; public double edge=2.2;
  public Img Render(int W,int Hh,double cx,double by,double yaw,double pitch,double scale=1){
    var im=new Img(W,Hh); var dep=new double[W*Hh]; var mt=new Mat[W*Hh]; var ix=new int[W*Hh]; var gr=new int[W*Hh]; double cp=Math.Cos(pitch),sp=Math.Sin(pitch);
    V R=new V(1,0,0).RotY(-yaw),U=new V(0,cp,-sp).RotY(-yaw),F=new V(0,sp,cp).RotY(-yaw); V K=key.RotY(-yaw),Ri=rim.RotY(-yaw);
    ps.Sort((a,b)=>a.g!=b.g?a.g.CompareTo(b.g):a.ord.CompareTo(b.ord));
    var lst=new List<Prim>();
    for(int y=0;y<Hh;y++)for(int x=0;x<W;x++){ int id=y*W+x; dep[id]=-1e9; V o=R*((x+0.5-cx)/scale)+U*((by-y-0.5)/scale); lst.Clear();
      foreach(var q in ps){ V e=q.bc-o; double f=V.Dot(e,F); V per=e-F*f; if(V.Dot(per,per)<=(q.br+0.8)*(q.br+0.8))lst.Add(q); } if(lst.Count==0)continue;
      double t=200,end=-200; double mx=-1e9; foreach(var q in lst)mx=Math.Max(mx,V.Dot(q.bc-o,F)+q.br); t=Math.Min(t,mx+0.5); double mn=1e9; foreach(var q in lst)mn=Math.Min(mn,V.Dot(q.bc-o,F)-q.br); end=mn-0.5;
      Prim b=null; bool hit=false; for(int s=0;s<90&&t>end;s++){ double d=Map(lst,o+F*t,out b); if(d<0.05){hit=true;break;} t-=Math.Max(d*0.85,0.04); } if(!hit)continue;
      V p=o+F*t; Prim z; double ep=0.35/Math.Max(1,scale*0.6); double nx=Map(lst,p+new V(ep,0,0),out z)-Map(lst,p-new V(ep,0,0),out z),ny=Map(lst,p+new V(0,ep,0),out z)-Map(lst,p-new V(0,ep,0),out z),nz=Map(lst,p+new V(0,0,ep),out z)-Map(lst,p-new V(0,0,ep),out z); V n=new V(nx,ny,nz).N;
      var m=b.m; if(m.nk==1){ double w=Px.Noise(p.x*0.9+31,p.y*0.35+p.z*0.5+77,5)-0.5; n=(n+new V(w,0,-w*0.5)*(m.noise*2)).N; }
      double ao=Math.Max(0,Math.Min(1,0.35+0.65*Map(lst,p+n*3.0,out z)/3.0)); double df=Math.Max(0,V.Dot(n,K)*0.8+0.2);
      bool sh=false; if(shadows){ double st=1.2; for(int s=0;s<24;s++){ double d=1e9; V sp2=p+n*0.6+K*st; Prim zz; d=Map(ps,sp2,out zz); if(d<0.08){df*=0.35;sh=true;break;} st+=Math.Max(d,0.3); if(st>45)break; } }
      double tone=amb+(0.98-amb)*df*ao; double ri=Math.Max(0,V.Dot(n,Ri)); tone+=rimPow*ri*ri*ao; if(m.spec>0){ V hv=(K+F).N; tone+=m.spec*Math.Pow(Math.Max(0,V.Dot(n,hv)),18); }
      if(m.nk==2)tone+=(Px.Noise(p.x*1.1+9,p.y*1.1+p.z*0.8+5,9)-0.5)*m.noise; if(m.nk>=4)tone+=Pat(m.nk,p)*m.noise; if(m.nk==3)tone+=(Px.Noise(p.x*0.8+3,p.y*2.0+p.z,3)-0.5)*m.noise; tone+=m.glow;
      if(flat){ double lam=V.Dot(n,K); if(sh)lam=Math.Min(lam,-0.1); int fi=lam<0.0||ao<0.42?2:lam<0.70?4:lam<0.95?5:(m.spec>0?6:5); if(m.nk>=4){ double pt=Pat(m.nk,p); if(pt<-0.62)fi=Math.Max(1,fi-2); else if(pt>0.42)fi=Math.Min(6,fi+1); else if(pt<-0.3)fi=Math.Max(2,fi-1); } if(m.glow>0)fi=lam<0.3?4:6; ix[id]=fi; gr[id]=b.g; mt[id]=m; dep[id]=t; continue; } int N=m.r.Length; int i2=(int)Math.Floor(tone*N+Px.Bayer(x,y)*m.dith); ix[id]=Math.Max(0,Math.Min(N-1,i2)); mt[id]=m; dep[id]=t; }
    // limpa pixels orfaos
    var ix2=(int[])ix.Clone(); int[] dx={1,-1,0,0},dy={0,0,1,-1};
    for(int y=1;y<Hh-1;y++)for(int x=1;x<W-1;x++){ int id=y*W+x; if(mt[id]==null)continue; int same=0,sm=0,sum=0; for(int k=0;k<4;k++){int j=id+dx[k]+dy[k]*W; if(mt[j]==mt[id]){sm++;sum+=ix[j];if(ix[j]==ix[id])same++;}} if(sm>=3&&same==0)ix2[id]=(int)Math.Round((double)sum/sm); }
    // linhas internas: quem esta atras, encostado em algo a frente, escurece
    for(int y=0;y<Hh;y++)for(int x=0;x<W;x++){ int id=y*W+x; if(mt[id]==null)continue; int dk=0; for(int k=0;k<4;k++){ int X=x+dx[k],Y=y+dy[k]; if(X<0||Y<0||X>=W||Y>=Hh)continue; int j=Y*W+X; if(flat){ if(mt[j]!=null&&gr[j]!=gr[id]&&dep[j]-dep[id]>0.9)dk=dep[j]-dep[id]>2.0||mt[j]!=mt[id]?9:Math.Max(dk,2); } else if(mt[j]!=null&&dep[j]-dep[id]>edge/scale*Math.Max(1,scale*0.5)) dk=2; } int q=Math.Max(0,ix2[id]-(mt[id].glow>0.3?0:dk)); im.p[id]=flat&&dk==9?Px.Mix(Px.H("120b16"),mt[id].r[0],0.45):mt[id].r[q]; if(mt[id].a<255&&!(flat&&dk==9)){ var ca=im.p[id]; im.p[id]=Color.FromArgb(mt[id].a,ca.R,ca.G,ca.B); } }
    if(outline) for(int y=0;y<Hh;y++)for(int x=0;x<W;x++){ int id=y*W+x; if(mt[id]!=null)continue; Mat nb=null; for(int k=0;k<4;k++){ int X=x+dx[k],Y=y+dy[k]; if(X<0||Y<0||X>=W||Y>=Hh)continue; if(mt[Y*W+X]!=null){nb=mt[Y*W+X];break;} } if(nb!=null)im.p[id]=Px.Mix(Px.H("0b0712"),nb.r[0],flat?0.15:0.35); }
    foreach(var d in ds){ V q=d.p; double X=V.Dot(q,R)*scale+cx,Y=by-V.Dot(q,U)*scale; int xi=(int)Math.Floor(X),yi=(int)Math.Floor(Y); if(xi<0||yi<0||xi>=W||yi>=Hh)continue; double dd=V.Dot(q,F); if(dep[yi*W+xi]-dd<d.tol){ int dz=scale>1.6?(int)Math.Round(scale):1; for(int j=0;j<dz;j++)for(int i=0;i<dz;i++)if(xi+i<W&&yi+j<Hh)im.p[(yi+j)*W+xi+i]=d.c; } }
    lastDep=dep; pR=R;pU=U;pF=F; return im; }
  public double[] lastDep; public V pR,pU,pF;
}

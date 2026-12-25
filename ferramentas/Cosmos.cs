using System; using System.Collections.Generic; using System.Drawing; using System.Threading.Tasks;
// Tudo da espada Quebra-Mundos: o heroi com ela, o heroi grande visto de costas, o close dos olhos e o corte.
// Pixels com alfa 250 brilham sozinhos no jogo (o shader reconhece).
public static class Cosmos {
  public static bool On=false,Big=false; const double PI=Math.PI;
  public static Mat blade=new Mat("41b1f1",0.2),cape=new Mat("a11d3b"),guard=new Mat("e6c878",0.5),gem=new Mat("ff5ad0",0,0,0,0.4),grip=new Mat("2c2350");
  static HashSet<int> bladeSet=new HashSet<int>(),capeSet=new HashSet<int>(),gemSet=new HashSet<int>();
  static Color Glow(string h){ var c=Px.H(h); return Color.FromArgb(250,c.R,c.G,c.B); }
  static Color Glow(Color c){ return Color.FromArgb(250,c.R,c.G,c.B); }
  public static void Sword(Scene c,V h,V d,double len,double w){ d=d.N; V sd=V.Cross(d,new V(0.13,0.2,0.97)).N; int g=c.NewGroup();
    c.Cone(h-d*2.8,h+d*2.4,0.85,0.85,grip); c.Ball(h-d*3.6,1.25,gem);
    foreach(int q in new[]{-1,1}){ c.Cone(h+d*2.6,h+d*2.7+sd*(q*3.2),1.05,0.9,guard); c.Cone(h+d*2.7+sd*(q*3.2),h+d*5.6+sd*(q*4.9),0.9,0.3,guard); }
    V a=h+d*2.8,m=h+d*(len*0.42),n=h+d*(len-5),t=h+d*len; c.Cone(a,m,w*0.8,w*1.12,blade,g,0.4); c.Cone(m,n,w*1.12,w*0.95,blade,g,0.4); c.Cone(n,t,w*0.95,0.25,blade,g,0.4); c.Ball(h+d*2.7,1.35,gem); }
  static void Sets(){ foreach(var x in blade.r)bladeSet.Add(x.ToArgb()); foreach(var x in cape.r)capeSet.Add(x.ToArgb()); foreach(var x in gem.r)gemSet.Add(x.ToArgb()); }
  // pinta a lamina por dentro com o ceu e a borda com luz; o avesso da capa vira noite
  static void Paint(Img im,int seed,bool big){ var s=(Color[])im.p.Clone(); int W=im.w; Func<int,int,HashSet<int>,bool> In=(x,y,set)=>x>=0&&y>=0&&x<W&&y<im.h&&s[y*W+x].A==255&&set.Contains(s[y*W+x].ToArgb());
    for(int y=0;y<im.h;y++)for(int x=0;x<W;x++){ var c=s[y*W+x]; if(c.A!=255)continue; int k=c.ToArgb();
      if(bladeSet.Contains(k)){ int e=0; for(int r=1;r<=(big?3:1);r++){ bool all=In(x-r,y,bladeSet)&&In(x+r,y,bladeSet)&&In(x,y-r,bladeSet)&&In(x,y+r,bladeSet); if(all)e=r; else break; } if(e==0){ im[x,y]=Glow(In(x-1,y,bladeSet)?"7fe4ff":"e8feff"); continue; }
        if(big&&e==1){ im[x,y]=Glow("52a8ff"); continue; } double n=Px.Fbm(x*(big?0.11:0.3)+seed*0.13,y*(big?0.07:0.2)-seed*0.5,4); double st=Px.Hash(x,y+seed*(big?2:3),9); im[x,y]=Glow(st>(big?0.965:0.86)?"ffffff":st>(big?0.94:0.78)?"c8b8ff":n>0.60?"c45cff":n>0.47?"6a4cf0":"33249a"); continue; }
      if(gemSet.Contains(k)){ im[x,y]=Glow(c.GetBrightness()>0.6?"ffd8ff":"ff6ae0"); continue; }
      if(capeSet.Contains(k)){ int t=Array.FindIndex(cape.r,z=>z.ToArgb()==k); double n=Px.Fbm(x*(big?0.035:0.2)+7,y*(big?0.05:0.2)+seed*0.06,6),st=Px.Hash(x+3,y+1,5);
        if(!big){ if(t<=2)im[x,y]=st>0.95?Glow("ffffff"):Px.H(n>0.62?"5a2a8c":n>0.5?"3a1f6e":t<=1?"150f38":"221650"); continue; }
        int e=0; for(int r=1;r<=6;r++){ if(In(x-r,y,capeSet)&&In(x+r,y,capeSet)&&In(x,y-r,capeSet)&&In(x,y+r,capeSet))e=r; else break; }
        if(e<=1){ im[x,y]=Px.H(t>=5?"ff8a7a":t>=4?"d8414c":"8c1f3a"); continue; } if(e<=3){ im[x,y]=Px.H(t>=4?"a11d3b":"5a1238"); continue; } if(e==4){ im[x,y]=Px.H("1a0c34"); continue; }
        double tw=Px.Hash(x+3,y+1,17); bool on=((int)(tw*8)+seed)%8<6; if(st>0.988&&on){ im[x,y]=Glow("ffffff"); continue; } if(st>0.972){ im[x,y]=on?Glow("9ab8ff"):Px.H("5a5ac0"); continue; }
        double v=n+(t>=5?0.10:t<=2?-0.10:0)+Px.Bayer(x,y)*0.07; im[x,y]=v>0.72?Glow("d070ff"):v>0.62?Px.H("8a3cc8"):v>0.53?Px.H("5228a0"):v>0.43?Px.H("2c1a70"):v>0.34?Px.H("1a1250"):Px.H("0f0a34"); continue; }
      if(big){ int d=9,sx=0; for(int r=1;r<=4&&d==9;r++){ foreach(int q in new[]{-1,1}){ int X=x+q*r; if(X<0||X>=W||s[y*W+X].A==0){d=r;sx=q;} } if(d==9&&(y-r<0||s[(y-r)*W+x].A==0)){d=r;sx=0;} } var b=Px.Mix(Px.Mul(c,0.85),Px.H("241c60"),0.25); im[x,y]=d==1?Px.H("0a0820"):d<=2?Px.H(sx>0?"ff9ae8":"b8f0ff"):d<=3?Px.H(sx>0?"9a4ac0":"4a86d8"):b; } } }
  static readonly string[] TR={"ffffff","a8f0ff","7a6cff","4a1f9a"};
  static void Trail(Img im,Scene s,Pose p,double r1){ var b=new Img(im.w,im.h); for(int i=0;i<im.p.Length;i++)b.p[i]=im.p[i]; Chars.Trail(im,s,p,im.w/2.0,s0by,19,r1,19,0.10,TR,true); for(int i=0;i<im.p.Length;i++)if(im.p[i]!=b.p[i])im.p[i]=Glow(im.p[i]); }
  static double s0by=68;
  static Pose Stand(){ return new Pose{hr=new V(-8.5,17.5,3.5),hl=new V(7.5,18,2.5),wd=new V(-0.35,-0.8,0.5).N,fr=new V(-3.4,0,1.2),fl=new V(3.2,0,-1.2)}; }
  static Pose Up(double t){ double a=t*2*PI; var u=Stand(); u.hr=new V(-8.6,40.6+Math.Sin(a)*0.4,1.5);u.hl=new V(10.5,20+Math.Sin(a)*0.4,3.5);u.wd=new V(-0.10,1,0.0).N;u.fr=new V(-4.4,0,1.6);u.fl=new V(4.4,0,-1.8);u.hip=new V(0,16.2,0);u.lean=-0.10;u.hp=-0.16;u.lift=0.62+0.1*Math.Sin(a);u.sway=a;u.breath=0.4; return u; }
  static Pose Down(){ var u=Stand(); u.hr=new V(6.5,15,10);u.hl=new V(9,22,-6);u.wd=new V(0.86,-0.42,0.30).N;u.twist=-0.55;u.fr=new V(-4.4,0,6);u.fl=new V(4.6,0,-6);u.hip=new V(0,12.6,1);u.lean=0.55;u.hp=-0.25;u.lift=0.95;u.sway=2; return u; }
  static Anim[] Anims(){ var l=new List<Anim>(Chars.HeroA()); var coil=Stand(); coil.hr=new V(-9,24,-6);coil.hl=new V(-2,24,2);coil.wd=new V(-0.3,0.4,-0.9).N;coil.hip=new V(0,13,0);coil.lean=0.2;coil.twist=0.5;coil.lift=0.3;
    l.Add(new Anim("raise",8,f=>Chars.Keys(f/7.0,0,Stand(),0.35,coil,1,Up(0)))); l.Add(new Anim("hold",8,f=>Up(f/8.0)));
    l.Add(new Anim("cut",6,f=>{ var p=Chars.Keys(f/5.0,0,Up(0),0.2,Up(0),0.55,Down(),1,Down()); p.sway=f; return p; })); return l.ToArray(); }
  // heroi grande, de costas
  static Img Giant(){ Big=true; const int W=400,H=420; var o=new Img(W*7,H*2); Parallel.For(0,14,new ParallelOptions{MaxDegreeOfParallelism=Math.Max(1,Environment.ProcessorCount-3)},i=>{ Pose p; if(i<8){ p=Up(i/8.0); p.lift=0.42+0.08*Math.Sin(i/8.0*2*PI); } else { var a=Up(0); p=Chars.Keys((i-8)/5.0,0,a,0.2,a,0.6,Down(),1,Down()); p.sway=(i-8)*0.9; }
      var s=new Scene(); s.flat=true; s.key=new V(0.35,0.75,-0.65).N; Chars.HeroM(s,p); var r=s.Render(W,H,W/2.0,326,PI,0.16,4.4); Paint(r,i%8,true); lock(o)o.Blit(r,(i%7)*W,(i/7)*H); }); Big=false; return o; }
  // corte que voa: meia-lua apontando para a direita
  static Img Slash(){ var o=new Img(96*4,96); for(int f=0;f<4;f++)for(int y=0;y<96;y++)for(int x=0;x<96;x++){ double X=x+0.5-48,Y=y+0.5-48; double d0=Math.Sqrt((X+22)*(X+22)+Y*Y*0.92),d1=Math.Sqrt((X+44)*(X+44)+Y*Y*0.80); if(d0>44||d1<50)continue; double e=44-d0,w=d1-50; double k=w/(e+w+0.01); double n=Px.Fbm(x*0.13+f*3,y*0.13,3)+Px.Bayer(x,y)*0.25; if(k<0.42&&n*0.8+k<0.62)continue; double st=Px.Hash(x+f*17,y,8);
      o[x+f*96,y]=Glow(e<1.6?"ffffff":e<3.4?"b8f6ff":e<5?"5ec8ff":st>0.95?"ffffff":n>0.6?"c45cff":n>0.45?"6a4cf0":"33249a"); } return o; }
  // ---------- olhos, 320x84 ----------
  static void Eye(Pix p,double cx,double cy,int m,int mode){ Func<double[],double[]> M=q=>{ var r=new double[q.Length]; for(int i=0;i<q.Length;i+=2){ r[i]=cx+m*q[i]; r[i+1]=cy+q[i+1]; } return r; }; string K="120b16"; int L=m>0?10:11; string s0="5a2c34",s1="8a4a40",s2="b87455",s3="dba074",h0="1b1118",h1="35201f",h2="573527";
    p.S(s1,0,M(new double[]{-42,-6,-24,-20,6,-22,34,-10,40,8,30,17,4,20,-26,15,-40,6})); // cavidade
    p.S(s2,0,M(new double[]{-34,9,-14,16,10,18,28,13,18,22,-8,23,-28,17}));
    if(mode==0){ p.Line(K,0,M(new double[]{-35,3,-22,8,-2,12,18,11,34,7})); p.Line(K,0,M(new double[]{-35,4,-22,9,-2,13,18,12,34,8})); p.Line(K,0,M(new double[]{-33,4,-22,10,-2,14,18,13,30,9})); p.Line(s0,0,M(new double[]{-28,-3,-6,-8,16,-6,30,1})); foreach(int x in new[]{-32,-26,-19,-11})p.Line(K,0,M(new double[]{x,6,x-3,11})); }
    else { double o=mode==1?0.42:1; Func<double,double> up=v=>5+(v-5)*o; double[] lid={-33,3,-24,up(-8),-8,up(-14),12,up(-12),26,up(-3),34,8}; double[] low={20,13,4,15,-14,13,-26,8}; var sh=new List<double>(lid); sh.AddRange(low);
      p.S("d8ccc4",L,M(sh.ToArray())); p.On("f4ece0",L,M(new double[]{-26,6,-14,0,8,-1,28,6,16,12,-10,12})); 
      bool cos=mode==3; double ix=3,iy=0.5; for(int y=-18;y<=18;y++)for(int x=-18;x<=18;x++){ double d=Math.Sqrt(x*x*1.0+y*y*0.94); if(d>14.6)continue; int X=(int)Math.Floor(cx+m*ix+x),Y=(int)Math.Floor(cy+iy+y); if(X<0||Y<0||X>=p.w||Y>=p.h||p.id[Y*p.w+X]!=L)continue; string c;
        if(!cos){ double a=Math.Atan2(y,x); c=d>13.2?"0e1f1a":d<5.6?"0c0a14":d>11?"1d4436":y>3?(Math.Sin(a*14)>0.3?"8fd09a":"5fb083"):(Math.Sin(a*14)>0.4?"3f8a62":"2f6a4e"); }
        else { double a=Math.Atan2(y*1.5,x)+d*0.42; double arm=0.5+0.5*Math.Cos(a*2); double st=Px.Hash(x+40,y+40,12); c=d>13.4?"7fe4ff":d<2.4?"ffffff":d<4.2?"ffe2b0":st>0.955?"ffffff":arm>0.8?"ff9adf":arm>0.55?"b45cff":arm>0.3?"5a3cd8":"1c1458"; }
        var q=Px.H(c); p.im[X,Y]=cos?Color.FromArgb(250,q.R,q.G,q.B):q; }
      if(!cos){ int hx=(int)(cx+m*ix)-7,hy=(int)(cy+iy)-8; for(int y=0;y<6;y++)for(int x=0;x<6;x++)if(x+y>0&&x+y<10&&p.id[(hy+y)*p.w+hx+x]==L)p.im[hx+x,hy+y]=Px.H("ffffff"); p.Dot(hx+14,hy+16,"d8ffe0",L);p.Dot(hx+15,hy+16,"d8ffe0",L);p.Dot(hx+14,hy+15,"d8ffe0",L); }
      // sombra da palpebra e contorno
      for(int k=0;k<3;k++){ var q=(double[])lid.Clone(); for(int i=1;i<q.Length;i+=2)q[i]+=k+1; p.Line(k<1?"3a2430":"8f7f86",L,M(q)); }
      for(int k=0;k<4;k++){ var q=(double[])lid.Clone(); for(int i=1;i<q.Length;i+=2)q[i]-=k*(i>2&&i<q.Length-2?1:0.5); p.Line(K,0,M(q)); }
      p.P(K,0,M(new double[]{-33,4,-42,-5,-30,-6,-24,up(-9)})); p.P(K,0,M(new double[]{-28,up(-8),-34,up(-13),-20,up(-12)}));
      p.Line(s0,0,M(new double[]{33,9,20,13.6,4,15.6,-14,13.6,-28,8})); p.Line(s0,0,M(new double[]{-24,up(-8)-7,-6,up(-14)-6,14,up(-12)-6,28,up(-3)-6})); }
    double b=mode==0?3:mode==1?1:-1; p.P(h0,0,M(new double[]{-44,-19+b,-22,-29+b,8,-25+b,37,-9+b,35,-3+b,8,-16+b,-20,-20+b,-42,-13+b})); p.P(h1,0,M(new double[]{-40,-19+b,-22,-27+b,8,-23+b,34,-9+b,10,-19+b,-20,-23+b})); p.Line(h2,0,M(new double[]{-36,-20+b,-22,-26+b,6,-22.5+b,26,-13+b})); }
  static Img Eyes(){ var o=new Img(320,84*4); for(int f=0;f<4;f++){ var p=new Pix(320,84); string g0="13201f",g1="1f3630",g2="325240",g3="4c7350",g4="7a9a66",s0="5a2c34",s1="8a4a40",s2="b87455",s3="dba074",s4="f3caa0",h0="1b1118",h1="35201f",h2="573527",h3="7f5234";
      p.P(s2,1, 0,0,320,0,320,84,0,84);
      p.S(s3,0, 92,64,120,66,140,56,152,70,150,90,60,92,62,74); p.S(s3,0, 228,64,200,66,180,58,172,70,172,90,262,92,258,74); p.S(s4,0, 96,74,122,73,134,80,120,90,92,88); 
      p.S(s1,0, 60,-6,260,-6,262,24,232,14,196,20,160,34,124,20,88,14,58,24); 
      p.S(s1,0, 166,20,178,30,180,52,190,72,186,90,170,90,172,66,166,44); p.S(s3,0, 152,30,160,26,165,40,165,64,168,86,150,88,152,62); p.S(s4,0, 156,40,161,38,163,60,164,80,158,82,157,60); p.Line(s0,0, 184,62,190,72,188,84);
      Eye(p,106,42,1,f); Eye(p,214,42,-1,f);
      p.Line(s4,0, 78,58,84,70,92,82); p.Line(s4,0, 79,58,85,70,93,82); p.Line(s0,0, 81,58,87,70,95,82); p.Line(s4,0, 80,30,79,24); // cicatriz
      // capuz dos lados
      foreach(int m in new[]{0,1}){ Func<double[],double[]> M=q=>{ var r=(double[])q.Clone(); if(m==1)for(int i=0;i<r.Length;i+=2)r[i]=320-r[i]; return r; }; p.S(g0,2,M(new double[]{-20,-20,74,-20,66,10,58,40,62,70,70,100,-20,100})); p.S(m==0?g2:g1,2,M(new double[]{-20,-20,58,-20,50,12,43,42,46,70,54,100,-20,100})); p.S(m==0?g3:g2,2,M(new double[]{-20,-20,36,-20,30,14,24,44,26,72,30,100,-20,100})); if(m==0)p.S(g4,2,M(new double[]{-20,-20,12,-20,10,20,4,50,8,100,-20,100})); p.Line(g0,2,M(new double[]{40,-2,33,24,34,54,41,86})); p.Line(g1,2,M(new double[]{22,-2,14,30,16,60,20,86})); for(int k=0;k<3;k++)p.Line(k==1?"f0ce76":"c08a3a",0,M(new double[]{59+k,-2,51+k,14,44+k,42,47+k,68,54+k,86})); }
      // franja em mechas
      p.P(h1,3, 58,0, 262,0, 256,16, 246,6, 238,30, 228,8, 214,16, 206,4, 192,20, 184,6, 172,46, 160,10, 150,30, 142,6, 124,18, 116,4, 100,14, 88,4, 78,34, 70,8, 60,20);
      p.P(h2,3, 64,0, 150,0, 146,18, 140,2, 124,12, 114,0, 100,9, 86,0, 78,24, 72,2); p.P(h2,3, 160,0, 236,0, 236,20, 228,2, 214,10, 204,0, 192,14, 182,0, 172,34, 164,4); p.P(h3,3, 74,0, 84,0, 78,14); p.P(h3,3, 166,0, 178,0, 172,20); p.P(h3,3, 142,0,150,0,148,10); p.Line(h0,3, 58,2,60,19); p.Line(h0,3, 160,10,166,28,172,45); p.Line(h0,3, 228,8,238,29); p.Line(h0,3, 70,8,78,33);
      for(int y=1;y<83;y++)for(int x=1;x<319;x++)if(p.id[y*320+x]!=3&&(p.id[(y-1)*320+x]==3))p.Dot(x,y,"2a1420");
      if(f==3)for(int y=0;y<84;y++)for(int x=0;x<320;x++){ var c=p.im[x,y]; if(c.A==250)continue; double d=Math.Min(Math.Sqrt((x-109)*(x-109)+(y-42)*(y-42.0)),Math.Sqrt((x-211)*(x-211)+(y-42)*(y-42.0))); double k=d<24?0.5:d<34?0.34:d<48?0.18:0; if(k>0&&(d<21||((x+y)&1)==0||k<0.4))p.im[x,y]=Px.Mix(c,Px.H("7a5cff"),k*0.8); }
      o.Blit(p.im,0,f*84); } return o; }
  public static void Make(string art,string pv){ Sets(); On=true; var bg=Px.H("3a3f3a");
    var h=Chars.Sheet(96,68,Anims(),Chars.HeroM,(im,s,p)=>{ Paint(im,(int)(p.sway*2)+(int)(p.hr.x*3),false); Trail(im,s,p,43); },3,0.4,null,s=>{s.flat=true;}); h.Save(art+"hero_cosmo.png"); Program.Prev(pv+"hc.png",h,96,new[]{24,25,26,27,30,32},8,2);
    var g=Giant(); g.Save(art+"hero_gigante.png"); g.Scale(1,Px.H("2a2450")).Save(pv+"hg.png"); On=false;
    var c=Slash(); c.Save(art+"corte.png"); c.Scale(3,Px.H("28303a")).Save(pv+"corte.png"); var e=Eyes(); e.Save(art+"olhos.png"); e.Scale(3,bg).Save(pv+"olhos.png"); }
  public static void Sound(string d){ CosmosSom.Make(d); }
}

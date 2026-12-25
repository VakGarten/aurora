// O heroi com cada arma na mao: modelo da arma, jeito de segurar, golpes e rastro.
using System; using System.Collections.Generic; using System.Drawing;
public static class Armas {
  public static string Arma=null; const double PI=Math.PI;
  static Mat A(string hex,double spec=0){ var m=new Mat(hex,spec); m.a=250; return m; }        // alfa 250: o jogo faz brilhar no escuro
  static readonly Mat rust=new Mat("8a6250",0.2,0.6,3),rustE=new Mat("a98e7c",0.4,0.4,3),iron=new Mat("5a6070",0.5,0.2,3),ironD=new Mat("3c4050",0.4,0.2,3),bone=new Mat("e0d6bc",0.3),boneD=new Mat("8f8468"),wood=new Mat("6b4a2c",0,0.35,2),woodD=new Mat("45302a",0,0.3,2),white=new Mat("e8ecf4",0.5),dark=new Mat("4a5672",0.6,0.15,3),
    dawn=A("ffcf62",0.4),ice=A("7fd4ff",0.4),iceE=new Mat("d8f2ff",0.5),ember=A("ff7a28"),sun=A("ffd860",0.4),moon=A("b8c8ff",0.4),moonD=new Mat("6a78c0",0.3);
  static bool Haste{ get{ return Arma=="foice"||Arma=="lanca"; } }
  static V Lado(V d,V? sd){ V q=sd??new V(0,-0.15,1); V r=q-d*V.Dot(q,d); return r.Len<0.05?V.Cross(d,new V(1,0,0)).N:r.N; }

  public static void Draw(Scene s,Rig.Body b,Pose p){ V h=b.handR,d=p.wd.N; V sd=Lado(d,p.sd.Len>0.01?(V?)p.sd:null); switch(Arma){
    case "espada_velha": Rig.Sword(s,h,d,21,1.1,rustE,rust,Rig.dleather); s.Ball(h+d*13+sd*0.6,0.9,rust); break;
    case "lamina_aurora": Rig.Sword(s,h,d,26,1.25,dawn,Rig.gold,Rig.crimson); s.Ball(h+d*2.6,1.5,dawn); break;
    case "geada": Rig.Sword(s,h,d,25,1.5,ice,iceE,moonD); foreach(int q in new[]{-1,1}) s.Cone(h+d*4,h+d*8+V.Cross(d,sd)*(q*2.6),0.9,0.3,iceE); break;
    case "vigia": Rig.Sword(s,h,d,25,1.3,dark,Rig.gold,Rig.crimson); s.Cone(h+d*4,h+d*19,0.55,0.4,white); break;
    case "foice": { s.Cone(h-d*13,h+d*22,0.85,0.85,woodD); s.Ball(h-d*13,1.2,boneD); V t=h+d*22; s.Ball(t,1.7,boneD); int g=s.NewGroup(); V c=t; for(int i=0;i<7;i++){ double u=(i+1)/7.0; V n=t+sd*(17*u)+d*(4.2*Math.Sin(u*PI)-6.5*u*u); s.Cone(c,n,2.1-i*0.25,1.85-i*0.24,bone,g,0.6); c=n; } break; }
    case "martelo": { s.Cone(h-d*6,h+d*15,0.95,0.95,wood); s.Ball(h-d*6.4,1.3,iron); V t=h+d*17.5; s.Box(t,new V(3.0,3.0,5.4),0.7,iron,d,sd); foreach(int q in new[]{-1,1}) s.Box(t+sd*(q*5.6),new V(3.5,3.5,1.1),0.5,ironD,d,sd); foreach(int q in new[]{-1,1}) s.Box(t+sd*(q*2.6),new V(4.0,4.0,0.7),0.2,ember,d,sd); break; }
    case "lanca": { s.Cone(h-d*14,h+d*19,0.8,0.8,Rig.gold); s.Cone(h-d*14,h-d*16.5,0.9,0.2,sun); V t=h+d*19; s.Ball(t,1.5,Rig.crimson); V w=V.Cross(d,sd).N; int g=s.NewGroup(); s.Cone(t+d*1,t+d*4,1.0,2.0,sun,g,0.6); s.Cone(t+d*4,t+d*11,2.0,0.25,sun,g,0.6); foreach(int q in new[]{-1,1}) s.Cone(t+d*1.6,t+d*3.4+w*(q*3.4),0.8,0.3,Rig.gold); break; }
    case "crescente": Lua(s,h,d,sd); { V d2=p.w2.Len>0.01?p.w2.N:new V(-d.x,d.y,d.z).N; Lua(s,b.handL,d2,Lado(d2,p.sd.Len>0.01?(V?)p.sd:null)); } break;
    default: Rig.Sword(s,h,d,24,1.15,Rig.blade,Rig.gold,Rig.dleather); break; } }
  static void Lua(Scene s,V h,V d,V sd){ s.Cone(h-d*2.2,h+d*2,0.8,0.8,Rig.dleather); s.Ball(h-d*2.8,1.0,moonD); int g=s.NewGroup(); V c=h+d*2-sd*0.6; for(int i=0;i<6;i++){ double u=(i+1)/6.0; V n=h+d*(2+15.5*u)+sd*(-3.4*Math.Sin(u*PI)+2.6*u*u); s.Cone(c,n,1.5-i*0.17,1.35-i*0.19,moon,g,0.5); c=n; } }

  // segura com as duas maos
  static void Duas(Pose p,double k){ p.hl=p.hr-p.wd.N*k; }
  static Pose Firme(Pose p){ if(Haste){ p.hr=new V(-9,17.5,4.5); p.wd=new V(-0.06,1,0.06).N; if(Arma=="foice"){ p.hr=new V(-8.5,19.5,4.5); p.sd=new V(-0.62,-0.1,0.78); } } else if(Arma=="martelo"){ p.hr=new V(-7.5,19.5,5); p.wd=new V(-0.22,0.72,-0.66).N; p.sd=new V(0.3,0.5,0.6); } else if(Arma=="crescente"){ p.hl=new V(8.5,17.5,3.5); p.w2=new V(0.35,-0.8,0.5).N; } return p; }
  public static Anim[] Moves(){ var l=Chars.HeroA(); if(Arma=="crescente"||Haste||Arma=="martelo") for(int i=0;i<l.Length;i++){ var a=l[i]; var old=a.p; string n=a.n; int cnt=a.f; bool two=n=="atk2";
      if(n=="idle") a.p=f=>{ var p=old(f); double y=p.hr.y-17.5; Firme(p); p.hr.y+=y; return p; };
      else if(n=="run") a.p=f=>{ var p=old(f); double z=p.hr.z+1; Firme(p); p.hr.z+=z*0.5; if(Haste){ p.hr=new V(-8.5,19,1+z*0.5); p.wd=new V(-0.22,0.72,-0.66).N; p.sd=new V(0.2,0.6,0.7); } else if(Arma=="crescente"){ p.wd=new V(-0.45,-0.35,-0.8).N; p.w2=new V(0.45,-0.35,-0.8).N; p.hr=new V(-9,19,-1+z*0.5); p.hl=new V(9,19,-1-z*0.5); } return p; };
      else if(n=="atk1"||n=="atk2") a.p=f=>Golpe(old,two,f);
      else if(n=="cast") a.p=f=>{ var p=old(f); var h=p.hl; Firme(p); p.hl=h; return p; };
      else if(n=="hurt") a.p=f=>{ var p=old(f); if(Haste||Arma=="martelo") p.wd=new V(-0.5,0.8,0.1).N; else p.w2=new V(0.8,-0.2,0.5).N; return p; };
      else if(n=="die") a.p=f=>{ var p=old(f); if(Haste||Arma=="martelo") p.wd=(f<4?V.Lerp(new V(-0.5,0.8,0.1),new V(-0.5,0.15,0.85),f/3.0):V.Lerp(new V(-0.5,0.15,0.85),new V(-0.6,0.79,0.1),(f-3)/4.0*(f-3)/4.0)).N; else p.w2=new V(0.3,-0.6,0.5).N; return p; };
      else if(n=="dash") a.p=f=>{ var p=old(f); if(Haste) p.wd=new V(-0.35,0.25,-1).N; if(Arma=="martelo") p.wd=new V(-0.3,0.3,-1).N; p.w2=new V(0.4,0.05,-1).N; return p; }; }
    return l; }
  static Pose Golpe(Func<int,Pose> old,bool two,int f){ var p=old(f); double sg=two?-1:1;
    if(Arma=="foice"){ if(f<7){ p.sd=new V(p.wd.z,0,-p.wd.x)*(sg); p.wd=new V(p.wd.x,p.wd.y*0.6,p.wd.z).N; Duas(p,6); p.hl.y=Math.Max(12,p.hl.y); } else Firme(p); return p; }
    if(Arma=="crescente"){ if(f>=7){ return Firme(p); } double[] ph={1.7,2.3,1.35,-0.15,-1.45,-1.75,-1.6}; double a=(ph[f]+(f<2?-0.3:0.95))*sg; V d=new V(-Math.Sin(a),0,Math.Cos(a)); double r=f<2?6:10; p.hl=new V(d.x*r+(two?-1:1.5),p.hr.y-3,d.z*r+1); p.w2=new V(d.x,f<2?0.4:-0.1,d.z).N; p.sd=new V(p.wd.z,0,-p.wd.x)*sg; return p; }
    if(Arma=="martelo"){ if(two){ if(f<7) Duas(p,4.5); else Firme(p); p.sd=new V(p.wd.z,0,-p.wd.x)*sg; return p; }
      V[] w={new V(-0.1,0.95,-0.3),new V(-0.1,0.62,-0.78),new V(0,0.72,0.7),new V(0,-0.42,0.9),new V(0,-0.46,0.9),new V(0,-0.42,0.9),new V(0,0.25,0.95)}; V[] h={new V(-4,26,0),new V(-4,28,-3),new V(-3,26,8),new V(-2,17,11),new V(-2,16,11),new V(-2,16,10.5),new V(-4,18,8)};
      p.a0=p.a1=0; p.twist*=0.4; p.side=0; if(f<7){ p.wd=w[f].N; p.hr=h[f]; Duas(p,4.5); p.hl.x+=2; p.sd=f<4?new V(0,-w[f].z,w[f].y):new V(0,0.9,0.42); p.lean=new[]{-0.05,-0.14,0.2,0.42,0.44,0.38,0.2}[f]; } else Firme(p);
      if(f==2){p.a0=2.3;p.a1=0.9;p.aux=2;} if(f==3){p.a0=2.0;p.a1=-0.35;p.aux=2;} if(f==4){p.a0=0.9;p.a1=-0.4;p.aux=2;} return p; }
    // lanca: estocada
    double[] z={-3,-5.5,7,12.5,12.5,10.5,5}; p.a0=p.a1=0; p.side=0; p.twist=new[]{0.4,0.55,0.0,-0.35,-0.35,-0.25,-0.1,0.0}[f]; if(f<7){ double x=two?-2:-4.5; p.hr=new V(x-(f<2?3:0),f<2?20:19,z[f]); p.wd=new V(f<2?0.12:0.03,f<2?0.02:-0.05,1).N; p.hl=f<2?p.hr+p.wd*9+new V(1,0,0):p.hr-p.wd*5+new V(1.5,0,0); p.sd=new V(1,0,0); p.lean=new[]{0.0,-0.05,0.22,0.36,0.36,0.3,0.15}[f]; if(f>=2&&f<=4)p.aux=3; } else Firme(p); return p; }

  static string[] Cor(){ switch(Arma){ case "espada_velha":return new[]{"efe2cc","cbae90","94705c","5a4238"}; case "lamina_aurora":return new[]{"fffbe0","ffe08a","f0a83c","96502c"}; case "geada":return new[]{"f4fdff","aee6ff","5cb4e8","345c98"}; case "vigia":return new[]{"f4f4ff","b8c4e0","7486b0","3c4668"}; case "foice":return new[]{"fbf4dc","d8caa0","9a8a68","54483c"}; case "martelo":return new[]{"fff0c0","ffae50","e0602a","7c2c20"}; case "lanca":return new[]{"fffce0","ffe48a","f4b840","a0682c"}; case "crescente":return new[]{"ffffff","ccd6ff","8f9cf0","4a4c98"}; } return new[]{"fffbe8","f3dca0","c9a56a","7d5a4a"}; }
  static void Rastro(Img im,Scene s,Pose p){ var c=Cor(); double by=68,cx=48;
    if(p.aux==3){ V d=p.wd.N,h=p.hr; for(double r=12;r<=38;r+=0.3) foreach(double o in new[]{-3.4,-2.6,2.6,3.4}){ double u=(r-12)/26; if(Math.Abs(o)>3&&u<0.4)continue; V q=h+d*(r-4)+new V(o*(1.25-u),0,0); Put(im,s,q,cx,by,Px.H(c[u>0.75?1:u>0.4?2:3]),u>0.4?235:150); } return; }
    if(p.aux==2){ if(p.a0==p.a1)return; double r1=30,r0=17; for(int i=0;i<=420;i++){ double u=i/420.0,a=p.a0+(p.a1-p.a0)*u,inn=r1-(r1-r0)*Math.Pow(u,1.3); for(double r=inn;r<=r1;r+=0.4){ double v=(r-inn)/Math.Max(0.01,r1-inn),e=u*0.75+v*0.35; if(e<0.45)continue; int k=e>0.95?0:e>0.75?1:e>0.52?2:3; foreach(double x in new[]{-3.0,-2.0,-1.0}) Put(im,s,new V(x,17+Math.Sin(a)*r,4+Math.Cos(a)*r),cx,by,Px.H(c[k]),255); } } return; }
    double far=Arma=="foice"?40:Arma=="martelo"?35:Arma=="crescente"?31:Arma=="espada_velha"?33:Arma=="lamina_aurora"||Arma=="geada"||Arma=="vigia"?37:36; Chars.Trail(im,s,p,cx,by,Arma=="foice"?20:17,far,19,0.10,c,true); }
  static void Put(Img im,Scene s,V q,double cx,double by,Color c,int a){ int x=(int)Math.Floor(V.Dot(q,s.pR)+cx),y=(int)Math.Floor(by-V.Dot(q,s.pU)); if(x<1||y<1||x>=im.w-1||y>=im.h-1||s.lastDep[y*im.w+x]>V.Dot(q,s.pF)+0.5)return; im[x,y]=Color.FromArgb(a,c.R,c.G,c.B); }

  public static bool Make(string k,string art,string pv){ if(!k.StartsWith("arma_"))return false; Arma=k.Substring(5); var i=Chars.Sheet(96,68,Moves(),Chars.HeroM,Rastro,3,0.4,null,s=>{s.flat=true;}); i.Save(art+"hero_"+Arma+".png"); Program.Prev(pv+k+".png",i,96,new[]{0,1,2,5,6,8,9,11,14,23},8,2); return true; }
}

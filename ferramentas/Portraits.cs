using System; using System.Collections.Generic; using System.Drawing;
// Retratos em pixel art 2D, 64x64: areas chapadas, poucos tons e tracos desenhados.
// Quadros: 0 neutro, 1 piscando, 2 falando, 3 emocao, 4 emocao falando.
public class Pix { public Img im; public int[] id; public int w,h; public Pix(int a,int b){w=a;h=b;im=new Img(a,b);id=new int[a*b];}
  public static double[] Smooth(double[] q,bool closed,int sub=8){ int n=q.Length/2; var o=new List<double>(); int segs=closed?n:n-1; for(int i=0;i<segs;i++){ Func<int,int> ix=k=>closed?((k%n)+n)%n:Math.Max(0,Math.Min(n-1,k)); int a=ix(i-1),b=ix(i),c=ix(i+1),d=ix(i+2); for(int s=0;s<sub;s++){ double t=(double)s/sub; for(int e=0;e<2;e++){ double p0=q[a*2+e],p1=q[b*2+e],p2=q[c*2+e],p3=q[d*2+e]; o.Add(0.5*(2*p1+(p2-p0)*t+(2*p0-5*p1+4*p2-p3)*t*t+(3*p1-p0-3*p2+p3)*t*t*t)); } } } if(!closed){o.Add(q[q.Length-2]);o.Add(q[q.Length-1]);} return o.ToArray(); }
  // preenche; se over>0 pinta so onde ja existe essa camada
  public void Fill(string c,int layer,int over,bool smooth,params double[] q){ var p=smooth?Smooth(q,true):q; int n=p.Length/2; var k=Px.H(c); for(int y=0;y<h;y++)for(int x=0;x<w;x++){ double X=x+0.5,Y=y+0.5; bool ins=false; for(int i=0,j=n-1;i<n;j=i++){ double xi=p[i*2],yi=p[i*2+1],xj=p[j*2],yj=p[j*2+1]; if((yi>Y)!=(yj>Y)&&X<(xj-xi)*(Y-yi)/(yj-yi)+xi)ins=!ins; } if(!ins)continue; int d=y*w+x; if(over>0&&id[d]!=over)continue; im.p[d]=k; if(layer>0)id[d]=layer; } }
  public void S(string c,int layer,params double[] q){ Fill(c,layer,0,true,q); } public void On(string c,int over,params double[] q){ Fill(c,0,over,true,q); } public void P(string c,int layer,params double[] q){ Fill(c,layer,0,false,q); } public void POn(string c,int over,params double[] q){ Fill(c,0,over,false,q); }
  public void Dot(int x,int y,string c,int over=0){ if(x<0||y<0||x>=w||y>=h)return; if(over>0&&id[y*w+x]!=over)return; im[x,y]=Px.H(c); }
  // traco de 1 pixel, sem degraus dobrados
  public void Line(string c,int over,params double[] q){ var p=Smooth(q,false,24); var l=new List<int[]>(); for(int i=0;i<p.Length/2;i++){ int x=(int)Math.Floor(p[i*2]),y=(int)Math.Floor(p[i*2+1]); if(l.Count>0&&l[l.Count-1][0]==x&&l[l.Count-1][1]==y)continue; l.Add(new[]{x,y}); } for(int i=1;i<l.Count-1;i++){ int[] a=l[i-1],b=l[i],d=l[i+1]; if(a[0]!=d[0]&&a[1]!=d[1]&&Math.Abs(a[0]-d[0])==1&&Math.Abs(a[1]-d[1])==1&&(b[0]==a[0]||b[1]==a[1])){ l.RemoveAt(i); i--; if(i<0)i=0; } } foreach(var e in l)Dot(e[0],e[1],c,over); }
  public void Stamp(int x,int y,string rows,Dictionary<char,string> pal){ var r=rows.Split('/'); for(int j=0;j<r.Length;j++)for(int i=0;i<r[j].Length;i++){ string c; if(pal.TryGetValue(r[j][i],out c))Dot(x+i,y+j,c); } }
  public void Outline(string c){ var o=new List<int>(); for(int y=0;y<h;y++)for(int x=0;x<w;x++)if(im[x,y].A==0&&(im[x-1,y].A>0||im[x+1,y].A>0||im[x,y-1].A>0||im[x,y+1].A>0))o.Add(y*w+x); foreach(int d in o)im.p[d]=Px.H(c); }
}
public static class Portraits {
  const string K="120b16";
  static Pix Hero(bool shut,bool talk,bool emo){ var p=new Pix(64,64); // 1 capuz 2 fundo 3 pele 4 cabelo 5 cachecol 6 aco 7 capa 8 couro
    string g0="13201f",g1="1f3630",g2="325240",g3="4c7350",g4="7a9a66"; string s0="5a2c34",s1="8a4a40",s2="b87455",s3="dba074",s4="f3caa0"; string h0="1b1118",h1="35201f",h2="573527",h3="7f5234"; string c0="3a0f1e",c1="651524",c2="97232c",c3="c4473c"; string m0="262a3c",m1="454e64",m2="75829a",m3="b0bdc8",m4="e6ecea"; string o1="7c5226",o2="c08a3a",o3="f0ce76";
    // capa e ombros
    p.S(g1,7, 8,66, 9,56, 18,49, 32,47, 47,49, 56,55, 60,66); p.On(g2,7, 40,66,42,55,50,52,57,57,59,66); p.On(g0,7, 28,66,30,52,44,51,42,66); p.Line(g0,7, 50,54,53,59,53,64); p.Line(g3,7, 47,53,51,53,55,56);
    // correia
    p.P(o1,8, 45,50, 49,51, 46,65, 41,65); p.POn("4a2c22",8, 47,50,49,51,46,65,44,65); p.Dot(45,57,o3);p.Dot(44,57,o2);p.Dot(45,58,o1);
    // capuz
    p.S(g2,1, 31,2, 41,4, 49,11, 53,22, 53,35, 49,46, 40,52, 22,52, 13,45, 10,33, 11,20, 18,8); p.On(g1,1, 44,4, 51,13, 54,25, 53,38, 48,50, 40,53, 46,42, 49,30, 47,17); p.On(g1,1, 10,30, 14,33, 17,42, 23,49, 22,53, 12,48); p.On(g3,1, 31,3, 21,8, 14,17, 13,28, 16,28, 18,18, 24,11, 33,7); p.On(g4,1, 27,5, 20,10, 17,15, 20,13, 27,8); p.Line(g1,1, 13,33, 15,25, 15,19); p.Line(g0,1, 11,36, 16,41, 19,48); p.Line(g0,1, 50,18, 52,28, 50,40);
    // abertura
    p.S(g0,2, 34,9, 43,12, 49,20, 50,31, 47,41, 42,47, 27,47, 21,40, 18,29, 20,18, 26,11);
    // rosto
    p.S(s2,3, 26,14, 23,22, 23,31, 26,38, 31,43, 37,46, 41,45, 45,40, 47,34, 47,29, 48,24, 47,17, 41,12, 32,11);
    p.On(s3,3, 27,21, 26,30, 29,36, 33,37, 36,33, 37,26, 40,21, 44,20, 42,16, 30,16); p.On(s4,3, 28,31, 31,30, 34,32, 33,35, 30,35);
    p.On(s1,3, 22,18, 25,24, 25,33, 29,40, 34,44, 39,46, 34,48, 24,42, 20,28); p.On(s1,3, 46,20, 45,28, 46,33, 43,40, 40,45, 44,46, 50,36, 50,20);
    p.On(s1,3, 23,13, 49,13, 48,21, 43,20, 38,22, 33,21, 28,23, 24,24); // sombra da franja
    // cavidade dos olhos e nariz
    p.On(s1,3, 28,25, 36,25, 36,27, 28,27); p.On(s1,3, 41,25, 47,25, 46,28, 42,28);
    p.Line(s1,3, 39,24, 40,28, 41,32, 42,34); p.P(s1,3, 40,31, 43,34, 42,36, 39,36); p.Dot(38,35,s1);p.Dot(39,36,s0);p.Dot(42,36,s0);p.Dot(41,36,s0); p.Dot(39,33,s4);p.Dot(39,32,s4);p.Dot(38,28,s4);p.Dot(38,29,s4);p.Dot(38,30,s4);p.Dot(39,31,s4);
    // olhos
    var e=new Dictionary<char,string>{{'K',K},{'k',s0},{'W',"efe4d2"},{'w',"b9a59c"},{'I',"3f8a62"},{'i',"24503f"},{'L',"8fd09a"},{'s',s1},{'t',s3}};
    if(shut){ p.Stamp(28,26,"tttttttt/tttttttt/KttttttK/.KKKKKK./..ssss..",e); p.Stamp(41,26,"ttttt/ttttt/KtttK/.KKK./..s..",e); }
    else if(emo){ p.Stamp(28,26,"KKK...../kKKKKKK./.WWiPiKK/..WIILW./...ssss.",e); p.Stamp(41,26,"...KK/KKKKK/iKiWk/IILW./.sss.",e); p.Dot(32,28,K);p.Dot(42,28,K); }
    else { p.Stamp(28,25,"..KKKKK./.KKKKKKK/KkWiiiWK/.WWILKW./..wIIIW./...ssss.",e); p.Stamp(41,25,".KKKK/KKKKK/WiiiW/WILKW/.IIw./.sss.",e); }
    // sobrancelhas
    if(emo){ p.P(h0,3, 27,21, 31,22, 37,25, 37,27, 31,24.5, 27,23); p.P(h0,3, 41,27, 41,25, 45,22, 48,21, 48,23, 45,24.5); }
    else { p.P(h0,3, 27,24, 29,21.6, 33,21.6, 37,23.2, 37,24.6, 33,23.4, 29,23.6); p.P(h0,3, 41,24.6, 41,23, 45,21.6, 48,23, 47,24, 45,23.4); }
    // boca
    var b=new Dictionary<char,string>{{'K',"3a1420"},{'r',"a0504a"},{'R',"c8786a"},{'d',"1c0a14"},{'T',"e8dccb"},{'s',s1},{'u',"8e3440"}};
    if(talk) p.Stamp(33,38,"..rrsrr../.KTTTTTK./.KddddddK/..KduudK./...RRRR../...sss...",b); else if(emo) p.Stamp(33,39,".KKKKKKK./K.rrrr..K/..ssss...",b); else p.Stamp(33,39,"..rr.rr../.KKKKKKK./...RRRR../...sss...",b);
    // cicatriz e barba curta
    p.Line(s4,3, 27,33, 28,35, 29,37); p.Line(s0,3, 28,33, 29,35, 30,37);
    // franja: mechas com ponta
    p.P(h1,4, 24,12, 33,9, 42,11, 48,16, 49,24, 47,21, 46,24, 44,19, 42,23, 39,18, 37,24, 34,19, 32,25, 30,20, 27,27, 26,22, 24,31, 21,22, 21,17);
    p.POn(h2,4, 26,13, 34,10, 40,12, 44,16, 41,17, 42,21, 38,16, 37,21, 34,16, 32,22, 30,17, 27,23, 26,18, 24,24, 23,17); p.POn(h3,4, 29,13, 34,11.5, 38,13, 34,14, 33,17, 31,14, 28,18, 27,15); p.Line(h0,4, 30,12, 28,17, 27,23); p.Line(h0,4, 36,11, 38,15, 37,20); p.Line(h0,4, 43,13, 45,17, 46,21);
    // borda do capuz com fio dourado
    p.Line(g3,0, 19,36, 17,28, 19,18, 25,11, 34,8); p.Line(g1,0, 34,8, 43,11, 50,20, 51,30, 48,41); p.Line(o2,0, 21,39, 19,30, 20,20, 26,12, 34,9.6); p.Line(o1,0, 34,9.6, 42,12, 48,19, 49.5,30, 47,40); p.Dot(21,18,o3);p.Dot(22,17,o3);p.Dot(20,20,o3);p.Dot(25,13,o3);p.Dot(26,12,o3);
    // cachecol
    p.S(c1,5, 18,43, 25,44, 35,48, 44,45, 49,42, 52,47, 49,54, 39,58, 27,57, 17,52); p.On(c2,5, 18,43, 26,46, 36,50, 45,47, 50,44, 51,47, 45,51, 35,54, 24,51, 17,47); p.On(c3,5, 19,44, 26,47.5, 34,50.5, 33,52, 25,50, 18,46); p.Line(c0,5, 18,50, 26,53, 36,56, 46,53, 51,48); p.Line(c0,5, 23,47, 29,50, 33,51); p.Line(c0,5, 40,50, 45,49, 49,46); p.Line(c0,5, 21,53, 24,51);
    p.P(c1,5, 38,54, 45,52, 48,58, 47,65, 39,65, 40,59); p.POn(c2,5, 39,54, 43,53, 44,59, 43,65, 40,65, 41,59); p.Line(c0,5, 38,54, 41,59, 39,64); p.Line(c0,5, 44,54, 46,59, 45,64);
    // ombreira
    p.S(m1,6, 2,66, 2,58, 6,51, 14,48, 22,51, 26,57, 26,66); p.On(m2,6, 4,58, 8,52, 14,50, 20,53, 22,57, 14,56, 8,59); p.On(m3,6, 7,55, 10,52, 14,51, 16,53, 11,54); p.Dot(10,53,m4);p.Dot(11,52,m4);p.Dot(12,52,m4); p.Line(K,6, 2,62, 8,59, 15,58, 22,59, 26,62); p.Line(m2,6, 4,63, 9,60.5, 15,59.5, 21,60.5); p.Line(o2,6, 3,58, 7,51.5, 14,48.6, 21,51, 25,56); p.Dot(8,51,o3);p.Dot(9,50,o3);p.Dot(13,49,o3); p.Dot(6,61,m0);p.Dot(20,60,m4); p.On(m0,6, 22,60, 27,58, 27,66, 20,66);
    p.Outline(K); // separa o rosto das pecas da frente
    for(int y=1;y<63;y++)for(int x=1;x<63;x++){ int a=p.id[y*64+x]; if(a==3||a==1||a==7){ int u=p.id[(y+1)*64+x]; if((u==5||u==6)&&a!=u)p.Dot(x,y,K); } }
    return p; }
  public static void Sep(Pix p,string front,string back){ for(int y=1;y<63;y++)for(int x=1;x<63;x++){ int a=p.id[y*64+x]; if(back.IndexOf((char)('0'+a))<0)continue; int u=p.id[(y+1)*64+x],l=p.id[y*64+x-1],r=p.id[y*64+x+1]; foreach(int f in new[]{u,l,r})if(f!=a&&front.IndexOf((char)('0'+f))>=0){p.Dot(x,y,K);break;} } }
  // olho comum: palpebra, branco, iris com brilho. m=-1 olho da esquerda, 1 da direita
  static void EyeP(Pix p,int x,int y,int mode,string iris,string irisD,string light,string lid,string skin,bool old=false){ var e=new Dictionary<char,string>{{'K',K},{'W',"efe4d2"},{'w',"b9a59c"},{'I',iris},{'i',irisD},{'L',light},{'s',lid},{'t',skin}};
    if(mode==1)p.Stamp(x,y,"......../tttttttt/KttttttK/.KKKKKK./..ssss..",e); else if(mode>=3)p.Stamp(x,y,"......../.KKKKKK./KWWiiWWK/.wWIIWw./..ssss..",e); else p.Stamp(x,y,old?".KKKKKK./KWWiiWWK/.wWILWw./..KKKK../.ss..ss.":"..KKKK../.KKKKKK./KWWiiWWK/.WWILWw./..wIIw../...ss...",e); }
  // ---------- ANCIAO: testa alta, tiara, barba longa em mechas ----------
  static Pix Elder(int f){ bool shut=f==1,talk=f==2||f==4,emo=f>2; var p=new Pix(64,64); // 1 cabelo 2 pele 3 barba 4 manto 5 gola 6 cajado
    string w0="565064",w1="8f8a98",w2="c3bfc2",w3="ebe7dc",w4="fffaf0"; string s0="6a3a3c",s1="a06a58",s2="cf9a7c",s3="ecc3a0",s4="fbe2c4"; string b0="161c3c",b1="26356a",b2="3b5598",b3="5f80c4"; string o1="7c5226",o2="c08a3a",o3="f0ce76";
    p.S(b1,4, 4,66, 7,56, 16,49, 32,46, 48,49, 57,56, 60,66); p.On(b2,4, 6,62, 9,55, 17,50, 25,52, 20,60, 18,66, 6,66); p.On(b3,4, 9,56, 14,52, 18,51, 14,56, 11,62); p.On(b2,4, 42,51, 50,52, 54,60, 48,66, 45,58); p.Line(b0,4, 15,55, 17,60, 16,64); p.Line(b0,4, 50,54, 49,60, 51,64); p.Line(o2,4, 20,50, 24,58, 26,64); p.Line(o2,4, 45,50, 41,58, 39,64);
    p.S(w1,1, 31,3, 44,6, 50,15, 51,28, 54,40, 53,52, 46,54, 18,54, 10,51, 10,39, 13,27, 13,15, 20,6); p.On(w2,1, 14,16, 20,8, 24,8, 18,18, 17,30, 15,42, 16,52, 11,50, 11,38, 14,27); p.On(w3,1, 15,18, 19,12, 17,22, 15,34, 13,44, 13,32); p.On(w2,1, 47,14, 49,26, 51,38, 50,50, 47,42, 46,26); p.Line(w0,1, 19,20, 18,32, 17,44, 18,52); p.Line(w0,1, 46,24, 48,36, 48,50); p.Line(w0,1, 14,40, 13,48);
    p.S(s2,2, 31,5, 41,8, 45,16, 46,27, 43,38, 37,44, 27,44, 21,38, 18,27, 19,16, 23,8); p.On(s3,2, 21,14, 26,7, 33,7, 34,16, 31,24, 32,31, 27,34, 22,30, 20,22); p.On(s4,2, 23,12, 27,9, 31,10, 30,14, 25,16); p.On(s1,2, 40,9, 45,16, 46,28, 42,38, 40,34, 42,26, 41,16); p.Line(s1,2, 25,17, 30,16, 36,17); p.Line(s1,2, 26,14, 31,13, 35,14);
    p.On(s1,2, 21,24, 29,24, 29,27, 22,28); p.On(s1,2, 35,24, 44,24, 43,28, 35,27); p.Line(s1,2, 20,31, 23,34, 24,37); p.Line(s1,2, 43,31, 41,34); p.Line(s0,2, 20,28, 21,31); p.Dot(44,29,s0);
    p.P(s3,2, 31,23, 34,23, 35.6,31, 34,34, 29,33.6, 30,30); p.Line(s4,2, 32,24, 32,29, 32,33); p.Line(s1,2, 35,25, 36,31, 37,34); p.Line(s0,2, 29,34, 32,35, 36,34); p.Dot(37,33,s1); p.Line(s1,2, 30,35.5, 33,36, 35,35.5);
    // tiara com pedra
    p.P(o2,0, 18,17, 25,19.5, 32,20, 39,19.5, 46,17, 46,19, 39,22, 32,22.6, 25,22, 18,19); p.Line(o3,0, 19,17, 25,19, 31,20, 36,20); p.Line(o1,0, 38,21, 46,18); p.P("24508c",0, 32,17, 35,20.5, 32,25, 29,20.5); p.Dot(31,20,"8ec4f0");p.Dot(31,19,"d8f0ff");p.Dot(32,21,"4a86cc");p.Dot(31,21,"4a86cc");
    EyeP(p,22,26,shut?1:emo?3:0,"6a90c0","2c3e6c","c8e4ff",s1,s2,true); EyeP(p,34,26,shut?1:emo?3:0,"6a90c0","2c3e6c","c8e4ff",s1,s2,true);
    double r=emo?1.5:0; p.P(w3,0, 20,25-r, 23,22+r*0.3, 29,23+r, 30.6,26+r*0.4, 26,24.6+r*0.6, 21,27-r); p.P(w3,0, 45,25-r, 42,22+r*0.3, 36,23+r, 34,26+r*0.4, 39,24.6+r*0.6, 44,27-r); p.Line(w1,0, 22,26, 26,25, 29,26.5); p.Line(w1,0, 43,26, 39,25, 36,26.5);
    // barba
    p.S(w2,3, 19,29, 22,37, 28,39, 32,38, 37,39, 42,37, 45,29, 48,40, 46,52, 40,60, 34,67, 28,66, 22,59, 17,50, 16,39); p.On(w3,3, 18,33, 23,40, 30,40, 28,48, 30,58, 26,62, 21,54, 18,46); p.On(w4,3, 19,37, 23,42, 27,42, 24,48, 25,56, 21,50); p.On(w1,3, 45,33, 47,42, 44,53, 38,62, 40,50, 43,42); p.Line(w0,3, 24,47, 26,55, 29,62); p.Line(w0,3, 32,48, 32,56, 33,63); p.Line(w0,3, 40,46, 39,54, 36,61); p.Line(w1,3, 20,42, 22,50, 25,57); p.Line(w0,3, 45,44, 43,52); p.Line(w1,3, 28,45, 28,52);
    // boca e bigode
    if(talk){ p.P("3a1420",0, 28,41, 36,41, 36,45, 34,46.5, 30,46.5, 28,45); p.P("8e3440",0, 30,44.6, 34,44.6, 34,46, 30,46); p.Line(s2,0, 29,47, 32,47.6, 35,47); } else p.Line(w0,0, 28,43, 32,43.6, 36,43);
    p.P(w4,0, 32,37, 29,37.4, 23,41, 20,46, 25,45, 30,41.6, 32,40); p.P(w3,0, 32,37, 35,37.4, 41,41, 45,46, 39,45, 34,41.6, 32,40); p.Line(w1,0, 22,46, 27,44, 31,41); p.Line(w0,0, 43,46, 37,44, 33,41); p.Dot(32,39,w1);p.Dot(32,40,w0);
    Sep(p,"3","124"); p.Outline(K); return p; }
  // ---------- MERCADORA: chapeu largo, trancas, lenco ----------
  static Pix Merchant(int f){ bool shut=f==1,talk=f==2||f==4,emo=f>2; var p=new Pix(64,64); // 1 chapeu 2 cabelo 3 pele 4 lenco 5 roupa 6 mochila
    string s0="3c1c1c",s1="70402c",s2="a2663f",s3="c88a58",s4="e8b27c"; string h0="1a0f14",h1="3a2220",h2="5c382a",h3="82543a"; string t0="3a2018",t1="6a4128",t2="94603a",t3="be8a56"; string v0="38152e",v1="652650",v2="96407a",v3="c26a9e"; string l1="8a7452",l2="c0a678",l3="e6d2a4"; string o1="7c5226",o2="c08a3a",o3="f0ce76";
    p.S("2f5a3c",6, 2,52, 6,44, 18,42, 18,56, 6,60); p.On("4c8656",6, 4,50, 8,45, 16,44, 14,48, 7,53); p.Line(t0,6, 11,43, 13,50, 12,58);
    p.S(l2,5, 5,66, 9,56, 19,51, 32,49, 46,51, 55,57, 59,66); p.On(l3,5, 9,62, 13,55, 21,52, 20,58, 15,66); p.On(l1,5, 47,53, 56,60, 58,66, 50,66, 50,60); p.Line(l1,5, 17,57, 19,65); p.P(t1,5, 47,51, 51,53, 46,66, 41,66); p.Line(t2,5, 48,53, 44,65);
    // cabelo atras
    p.S(h1,2, 16,20, 48,20, 51,34, 50,48, 44,54, 20,54, 14,48, 14,34); p.On(h2,2, 16,24, 20,22, 19,36, 21,50, 16,46, 15,36); p.On(h3,2, 17,27, 18,34, 18,42, 16,36); p.On(h2,2, 46,26, 49,36, 48,46, 45,38); p.Line(h0,2, 21,30, 20,42, 22,52); p.Line(h0,2, 45,30, 47,42, 44,52);
    // rosto
    p.S(s2,3, 20,18, 45,18, 46,28, 44,37, 39,44, 33,47, 27,44, 22,38, 19,28); p.On(s3,3, 21,24, 30,22, 33,30, 32,38, 28,42, 23,36); p.On(s4,3, 23,33, 27,32, 29,35, 26,37, 23,36); p.On(s1,3, 41,20, 46,24, 45,34, 40,43, 34,47, 37,41, 41,34); p.On(s1,3, 19,17, 46,17, 46,24, 38,23, 28,23, 20,25);
    p.Dot(23,37,"c4705a");p.Dot(24,37,"c4705a");p.Dot(25,38,"c4705a");p.Dot(26,37,s3);p.Dot(40,37,"9a4a40");p.Dot(41,37,"9a4a40"); foreach(int x in new[]{27,29,36,38})p.Dot(x,34+(x&1)*0+(x%4==3?1:0),s1);
    p.Line(s1,3, 34,28, 35,32, 36,34); p.Line(s4,3, 32,29, 32,32, 32,34); p.Dot(31,36,s0);p.Dot(34,36,s0);p.Dot(35,36,s1);p.Dot(32,36,s1);p.Dot(33,36,s1);
    int em=shut?1:0; if(emo){ // sorriso de olhos fechados
      foreach(int x in new[]{22,35}){ p.Line(K,0, x+0.5,30, x+2,28, x+4.5,27.5, x+7,28, x+8,30); p.Line(s1,0, x+1.5,31, x+4.5,30.4, x+7,31);} }
    else { EyeP(p,22,26,em,"a8702c","4c2a14","f8dc8c",s1,s2); EyeP(p,35,26,em,"a8702c","4c2a14","f8dc8c",s1,s2); p.Dot(21,27,K);p.Dot(43,27,K); }
    double b=emo?1.4:0; p.P(h1,0, 22,24.6-b, 25,22.6-b, 30,23.6-b, 30.4,25-b, 26,24.4-b, 22,26-b); p.P(h1,0, 43.6,24.6-b, 41,22.6-b, 36,23.6-b, 35.4,25-b, 40,24.4-b, 43.6,26-b);
    var bo=new Dictionary<char,string>{{'K',"3a1420"},{'r',"b8505a"},{'R',"dc8080"},{'T',"f4e8d8"},{'d',"1c0a14"},{'s',s1},{'u',"9c3c48"}};
    if(talk)p.Stamp(28,38,"..rrrrr../.KTTTTTK./.KddddK../..KuuK.../..RRRR..",bo); else if(emo)p.Stamp(27,38,"K.......K/KKTTTTTKK/.KKTTTKK./..RRRRR../...sss...",bo); else p.Stamp(28,39,"K......K/.KKKKKK./..RRRR../...ss...",bo);
    // argolas
    foreach(int x in new[]{18,46}){ p.Dot(x,37,o3);p.Dot(x-1,38,o2);p.Dot(x+1,38,o2);p.Dot(x-1,39,o3);p.Dot(x+1,39,o1);p.Dot(x,40,o2); }
    // trancas na frente
    foreach(int q in new[]{0,1}){ int X=q==0?15:46; for(int i=0;i<5;i++){ int y=40+i*4; p.S(h2,2, X-2+(q==0?0:0),y, X+2,y-1, X+4,y+2, X+1,y+4, X-2,y+3); p.Line(h3,2, X-1,y+0.5, X+1,y+0.5, X+2.5,y+1.5); p.Line(h0,2, X-2,y+3.4, X+0.5,y+4, X+3,y+2.6);} p.P(o2,2, X-1,60, X+3,60, X+3,62, X-1,62); p.Dot(X,60,o3); }
    // lenco
    p.S(v1,4, 19,45, 26,48, 33,50, 40,48, 46,45, 49,50, 43,56, 34,59, 24,57, 17,51); p.On(v2,4, 19,46, 27,49.5, 34,51, 41,49.5, 45,48, 42,53, 33,55.5, 23,53); p.On(v3,4, 21,48, 28,51, 33,52, 30,53.5, 23,51); p.Line(v0,4, 20,52, 27,55, 35,56, 43,53); p.S(v1,4, 31,54, 37,54, 40,64, 34,67, 30,61); p.On(v2,4, 32,55, 35,55, 37,62, 34,65, 32,60); p.Line(v0,4, 36,55, 38,60, 37,65); p.P(o2,4, 31,53, 36,53, 36,57, 31,57); p.Dot(32,54,o3);p.Dot(33,54,o3);p.Dot(34,55,"b02838");p.Dot(33,55,"e87070");
    // chapeu
    p.S(t1,1, 18,14, 20,5, 27,2, 38,2, 45,5, 47,14, 46,20, 19,20); p.On(t2,1, 20,14, 22,6, 28,3.4, 34,4, 32,12, 31,20, 20,20); p.On(t3,1, 23,8, 27,5, 30,5, 26,9, 24,14); p.On(t0,1, 42,5, 46,12, 46,20, 41,20, 43,13); p.Line(t0,1, 31,3, 33,6, 38,6);
    p.P(o2,1, 18,13, 25,15.4, 33,16, 41,15.4, 47,13, 47,17, 40,19.4, 33,20, 25,19.4, 18,17); p.Line(o3,1, 19,14, 25,16, 32,17); p.Line(o1,1, 36,19, 42,18, 46,16);
    p.S(t2,1, 2,20, 10,15, 19,16, 26,19, 33,20, 40,19, 47,16, 56,15, 63,20, 58,25, 47,24, 33,25, 19,24, 7,25); p.On(t3,1, 5,20, 11,17, 18,18, 25,20.6, 20,21, 10,21); p.On(t1,1, 4,22, 18,22.4, 33,23, 48,22, 61,20, 57,25, 33,25.5, 8,25.5); p.Line(t0,1, 8,24, 19,23.4, 33,24.4, 47,23.4, 57,24);
    // pena
    p.S("b8323c",1, 43,14, 47,6, 55,1, 59,2, 56,9, 49,15); p.On("e06850",1, 46,10, 51,4, 57,2, 52,8); p.Line("5a1422",1, 44,15, 50,9, 56,4);
    Sep(p,"14","2356"); p.Outline(K); return p; }
  // ---------- GUARDA: elmo com protetor de nariz, penacho ----------
  static Pix Guard(int f){ bool shut=f==1,talk=f==2||f==4,emo=f>2; var p=new Pix(64,64); // 1 penacho 2 elmo 3 pele 4 malha 5 ombreira 6 tunica 7 lanca
    string m0="262a3c",m1="4a5268",m2="76839c",m3="aab6c4",m4="eaf0f0"; string s0="4c2826",s1="8a5440",s2="c08660",s3="e0ae82",s4="f6d2a8"; string c0="430f1e",c1="761a2a",c2="ac2c38",c3="dc5a4c"; string o1="7c5226",o2="c08a3a",o3="f0ce76"; string h1="4a2c1c",h2="744a2c";
    p.P("6a4426",7, 3,8, 6,8, 6,66, 3,66); p.Line("a4703e",7, 4,9, 4,40, 4,64); p.P(m2,7, 4.5,0, 8,7, 5.5,11, 3.5,11, 1,7); p.Line(m4,7, 4,2, 3,6, 4,10); p.Line(m1,7, 6,4, 7,7, 5,10);
    p.S(c1,1, 27,12, 26,5, 32,0, 42,1, 51,7, 55,17, 54,28, 50,22, 46,14, 38,10); p.On(c2,1, 28,10, 28,5, 33,2, 42,3, 49,9, 53,18, 47,13, 39,8, 33,8); p.On(c3,1, 30,6, 34,3, 40,3.6, 45,7, 38,6, 32,8); p.Line(c0,1, 36,2, 38,6, 37,10); p.Line(c0,1, 43,3, 45,8, 44,13); p.Line(c0,1, 49,7, 50,13, 49,19);
    // tunica e malha
    p.S(c1,6, 9,66, 14,55, 24,50, 33,49, 43,50, 53,56, 57,66); p.On(c2,6, 18,66, 20,55, 27,51, 33,51, 32,66); p.On(c3,6, 21,62, 23,55, 27,53, 25,58); p.P(o2,6, 32,55, 35,55, 35,59, 39,59, 39,62, 35,62, 35,67, 32,67, 32,62, 28,62, 28,59, 32,59); p.Line(o3,6, 32,55, 32,58); p.Line(o3,6, 28,59, 31,59);
    p.S(m1,4, 17,30, 49,30, 51,44, 48,52, 40,55, 33,56, 25,55, 17,52, 15,44); for(int y=30;y<57;y++)for(int x=14;x<53;x++)if(((x+(y&1)*1)&1)==0)p.Dot(x,y,x<28?m3:x<40?m2:"5c6880",4); p.Line(m0,4, 18,50, 26,53, 34,54, 42,53, 48,50);
    // rosto
    p.S(s2,3, 21,20, 45,20, 46,30, 44,40, 39,46, 33,48, 27,46, 22,40, 20,30); p.On(s3,3, 22,26, 30,26, 32,36, 29,42, 24,38); p.On(s4,3, 23,34, 27,32.6, 29,35, 26,37); p.On(s1,3, 41,24, 46,28, 44,38, 39,46, 34,47, 38,41, 41,34); p.On(s1,3, 20,20, 46,20, 46,26, 34,27, 21,27);
    p.Line(s1,3, 28,46, 33,47, 38,45.6); p.Line(s4,3, 31,45, 34,45); p.Dot(40,36,"b06450");p.Dot(41,36,"b06450");p.Dot(25,38,"d8806a");p.Dot(26,38,"d8806a");
    EyeP(p,22,27,shut?1:emo?3:0,"6c8a5a","34462c","c4e0a0",s1,s2); EyeP(p,36,27,shut?1:emo?3:0,"6c8a5a","34462c","c4e0a0",s1,s2);
    p.P(h1,0, 21,emo?25:26, 25,25, 30,emo?28:26.6, 30,emo?30:28, 25,26.6, 21,emo?26.6:27.6); p.P(h1,0, 45,emo?25:26, 41,25, 36,emo?28:26.6, 36,emo?30:28, 41,26.6, 45,emo?26.6:27.6);
    var bo=new Dictionary<char,string>{{'K',"3a1420"},{'r',"a0504a"},{'R',"cc7c6a"},{'T',"f0e4d4"},{'d',"1c0a14"},{'u',"8e3440"}};
    if(talk)p.Stamp(29,40,".KKKKKK./KTTTTTTK/KdddddK./.KuuuK../..RRR...",bo); else if(emo)p.Stamp(29,41,".KKKKKK./K.RRRR.K",bo); else p.Stamp(29,41,"KKKKKKK./.RRRRR..",bo);
    // elmo
    p.S(m2,2, 33,7, 42,9, 49,16, 51,27, 51,40, 47,43, 46,30, 40,25, 33,24, 26,25, 20,30, 19,43, 15,40, 15,27, 17,16, 24,9); p.On(m3,2, 18,20, 23,11, 32,8.6, 31,16, 25,20, 20,27, 18,38, 16,34); p.On(m4,2, 21,17, 25,12, 29,11, 26,15, 22,20); p.On(m1,2, 43,10, 49,17, 51,28, 51,40, 48,42, 47,29, 45,20); p.Line(m0,2, 33,8, 33,14, 33,22); p.Line(m3,2, 34,9, 34,15, 34,21);
    p.P(o2,2, 16,24, 24,20.4, 33,19.4, 42,20.4, 50,24, 50,27, 42,23.6, 33,22.6, 24,23.6, 16,27); p.Line(o3,2, 17,24.6, 24,21.4, 32,20.4); p.Line(o1,2, 36,22.4, 43,23.4, 49,26); foreach(int x in new[]{20,27,39,46})p.Dot(x,x==20||x==46?24:22,K);
    p.P(m2,2, 31,22, 35,22, 35.6,34, 33,38, 30.6,34); p.Line(m4,2, 31,23, 31,29, 31,34); p.Line(m1,2, 34,23, 34,30, 34,35); p.Dot(17,37,m4);p.Dot(17,38,m0);p.Dot(49,37,m0);
    // ombreiras
    p.S(m1,5, 2,66, 4,57, 11,51, 19,53, 23,60, 23,67); p.On(m2,5, 4,60, 8,54, 13,52, 18,54, 20,59, 12,59, 6,64); p.On(m3,5, 7,57, 10,54, 14,53.6, 12,56, 8,59); p.Dot(10,55,m4);p.Dot(11,54,m4); p.Line(o2,5, 4,58, 11,52, 18,53.4, 22,59); p.Line(K,5, 4,64, 11,60, 18,60, 23,63);
    p.S(m1,5, 43,67, 44,60, 48,53, 56,51, 62,57, 64,67); p.On(m2,5, 46,60, 50,54, 56,53, 60,58, 54,58, 48,63); p.Line(o1,5, 45,59, 49,53.4, 56,52, 62,58); p.Line(K,5, 44,63, 49,60, 56,60, 63,64);
    Sep(p,"25","134671"); p.Outline(K); return p; }
  // ---------- REI SOMBRIO: elmo com chifres, coroa, olhos em brasa ----------
  static Pix King(int f){ bool shut=f==1,talk=f==2||f==4,emo=f>2; var p=new Pix(64,64); // 1 chifre 2 elmo 3 coroa 4 capa 5 armadura
    string n0="12101f",n1="27264a",n2="42447a",n3="6e74ac",n4="b0bce0"; string b0="4a3a34",b1="8c7656",b2="c8b484",b3="f0e4bc"; string v0="260a20",v1="4a1536",v2="762450",v3="a0406c"; string o0="54341c",o1="7c5226",o2="c08a3a",o3="f0ce76"; string r0=emo?"b84a10":"7a1020",r1=emo?"ff9a30":"f03038",r2=emo?"ffe890":"ffb0a0";
    p.S(v1,4, 4,66, 6,50, 14,41, 32,38, 50,41, 58,50, 60,66); p.On(v2,4, 7,60, 9,50, 16,43, 20,44, 14,52, 12,66); p.On(v3,4, 9,53, 14,46, 12,54, 10,60); p.On(v2,4, 47,43, 54,50, 56,62, 51,55); p.Line(v0,4, 16,47, 14,56, 16,65); p.Line(v0,4, 49,46, 51,56, 49,65);
    foreach(int q in new[]{0,1}){ Func<double,double> X=x=>q==0?x:64-x; Action<string,int,double[]> S=(c,l,a)=>{ var z=(double[])a.Clone(); for(int i=0;i<z.Length;i+=2)z[i]=X(z[i]); p.S(c,l,z); }; Action<string,int,double[]> O=(c,l,a)=>{ var z=(double[])a.Clone(); for(int i=0;i<z.Length;i+=2)z[i]=X(z[i]); p.On(c,l,z); }; Action<string,int,double[]> L=(c,l,a)=>{ var z=(double[])a.Clone(); for(int i=0;i<z.Length;i+=2)z[i]=X(z[i]); p.Line(c,l,z); };
      S(b1,1,new double[]{20,16, 12,19, 5,15, 2,8, 3,1, 6,6, 11,10, 17,9, 21,8}); O(q==0?b3:b2,1,new double[]{4,6, 7,10, 12,12, 19,10, 18,12, 11,14, 6,12}); O(b0,1,new double[]{20,16, 13,18, 7,15, 13,15.6, 20,13.6}); L(b0,1,new double[]{9,10, 8,13, 9,16}); L(b0,1,new double[]{13,11, 12,14, 13,18}); L(b0,1,new double[]{17,10, 16,13, 17,17});
      S(n1,5,new double[]{1,67, 1,57, 7,49, 16,48, 23,53, 24,67}); O(n2,5,new double[]{3,58, 8,51, 15,49.6, 20,53, 21,58, 12,57, 5,62}); if(q==0){O(n3,5,new double[]{6,55, 10,51.4, 15,51, 12,54, 8,57}); p.Dot(9,53,n4);p.Dot(10,52,n4);} L(o2,5,new double[]{1.5,58, 7,50, 15,48.6, 23,54}); L(K,5,new double[]{2,63, 9,59, 16,58.6, 23,61}); S(b2,1,new double[]{6,50, 4,43, 9,48}); S(b2,1,new double[]{13,48, 13,40, 17,47}); L(b0,1,new double[]{X(0)>30?14.6:15.4,43, 16,47}); }
    p.S(n1,5, 21,67, 22,56, 32,53, 42,56, 43,67); p.On(n2,5, 23,66, 24,58, 32,55, 32,67); p.S(r0,5, 32,58, 36,62, 32,67, 28,62); p.On(r1,5, 32,59.6, 34.4,62, 32,65.6, 29.6,62); p.Dot(31,61,r2);
    // elmo
    p.S(n1,2, 32,9, 42,12, 47,21, 47,33, 43,45, 37,55, 32,58, 27,55, 21,45, 17,33, 17,21, 22,12); p.On(n2,2, 19,22, 23,14, 32,11, 32,26, 28,28, 28,42, 31,56, 26,52, 21,42, 18,32); p.On(n3,2, 20,24, 23,18, 28,15, 26,22, 22,28, 21,36, 19,31); p.On(n4,2, 22,21, 25,18, 24,22, 22,25); p.On(n0,2, 44,16, 47,24, 46,35, 41,47, 36,55, 40,42, 43,30);
    // visor
    p.P(n0,2, 19.6,27, 30,31, 30.4,36, 26,36, 20.6,33); p.P(n0,2, 44.4,27, 34,31, 33.6,36, 38,36, 43.4,33); p.P(n2,2, 30,24, 34,24, 33.6,44, 32,48, 30.4,44); p.Line(n4,2, 31,25, 31,34, 31,43); p.Line(n0,2, 33,26, 33,36, 33,44);
    if(!shut){ p.P(r0,0, 21,29.4, 29,32.4, 29,35, 23,34); p.P(r0,0, 43,29.4, 35,32.4, 35,35, 41,34); p.P(r1,0, 22.4,30.6, 28,32.8, 28,34, 24,33.4); p.P(r1,0, 41.6,30.6, 36,32.8, 36,34, 40,33.4); foreach(int x in new[]{25,26,38,37}){ p.Dot(x,32,r2); } if(emo)foreach(int x in new[]{24,27,39,36})p.Dot(x,x==24||x==39?32:33,r2); if(emo){p.Line(r1,0, 20,29, 17,26, 16,22);p.Line(r1,0, 44,29, 47,26, 48,22);} } else { p.Line(r0,0, 22,32, 25,33.6, 29,34.6); p.Line(r0,0, 42,32, 39,33.6, 35,34.6); }
    // grade da boca
    for(int i=0;i<4;i++){ int y=40+i*3; double w=8-i*1.5; p.Line(talk?r1:n0,0, 32-w,y-1, 29.4,y+1); p.Line(talk?r1:n0,0, 32+w-1,y-1, 34,y+1); if(talk){ p.Dot(28,y+1,r2);p.Dot(35,y+1,r2);} }
    // coroa
    p.P(o2,3, 16,21, 15,9, 20,15, 22,4, 27,13, 32,0.6, 37,13, 42,4, 44,15, 49,9, 48,21, 40,25, 32,26, 24,25); p.POn(o3,3, 17,19, 16.4,12, 20,17, 22.4,7, 26.4,15, 30.6,6, 30,19, 24,18.6); p.POn(o1,3, 34,5, 37,14, 38,20, 33,21); p.POn(o1,3, 42.6,8, 44,16, 48,13, 47,21, 41,22); p.Line(o0,3, 17,20, 24,22.6, 32,23.6, 40,22.6, 47,20); p.Line(o3,3, 17,21.6, 24,24.4, 30,25); foreach(int x in new[]{23,31,40}){ int y=x==31?18:17; p.Dot(x,y,"e83848");p.Dot(x+1,y,"8c1428");p.Dot(x,y+1,"b81e34");p.Dot(x+1,y+1,"5c0c1c");p.Dot(x,y-1,"ffa0a0"); }
    Sep(p,"235","1245"); p.Outline(K); return p; }
  public static Img Make(string k){ var o=new Img(320,64); for(int i=0;i<5;i++){ var p=k=="elder"?Elder(i):k=="merchant"?Merchant(i):k=="guard"?Guard(i):k=="boss"?King(i):Hero(i==1,i==2||i==4,i>2); o.Blit(p.im,i*64,0);} return o; }
}

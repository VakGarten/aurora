using System; using System.Collections.Generic; using System.Drawing; using System.IO; using System.Text;
// Interface em pixel art: fonte propria com acentos, molduras de 9 partes e icones.
public static class Ui {
  // cada letra: 7 linhas (altura de maiuscula) + ate 2 abaixo da linha de base
  const string G=@"A .###. #...# #...# ##### #...# #...# #...#
B ####. #...# #...# ####. #...# #...# ####.
C .###. #...# #.... #.... #.... #...# .###.
D ####. #...# #...# #...# #...# #...# ####.
E ##### #.... #.... ####. #.... #.... #####
F ##### #.... #.... ####. #.... #.... #....
G .###. #...# #.... #.### #...# #...# .###.
H #...# #...# #...# ##### #...# #...# #...#
I ### .#. .#. .#. .#. .#. ###
J ..### ...#. ...#. ...#. #..#. #..#. .##..
K #...# #..#. #.#.. ##... #.#.. #..#. #...#
L #.... #.... #.... #.... #.... #.... #####
M #...# ##.## #.#.# #.#.# #...# #...# #...#
N #...# ##..# #.#.# #..## #...# #...# #...#
O .###. #...# #...# #...# #...# #...# .###.
P ####. #...# #...# ####. #.... #.... #....
Q .###. #...# #...# #...# #.#.# #..#. .##.#
R ####. #...# #...# ####. #.#.. #..#. #...#
S .#### #.... #.... .###. ....# ....# ####.
T ##### ..#.. ..#.. ..#.. ..#.. ..#.. ..#..
U #...# #...# #...# #...# #...# #...# .###.
V #...# #...# #...# #...# #...# .#.#. ..#..
W #...# #...# #...# #.#.# #.#.# ##.## #...#
X #...# #...# .#.#. ..#.. .#.#. #...# #...#
Y #...# #...# .#.#. ..#.. ..#.. ..#.. ..#..
Z ##### ....# ...#. ..#.. .#... #.... #####
a .... .... .##. ...# .### #..# .###
b #... #... ###. #..# #..# #..# ###.
c .... .... .##. #..# #... #..# .##.
d ...# ...# .### #..# #..# #..# .###
e .... .... .##. #..# #### #... .###
f .## #.. ### #.. #.. #.. #..
g .... .... .### #..# #..# #..# .### ...# .##.
h #... #... ###. #..# #..# #..# #..#
i # . # # # # #
j .# .. .# .# .# .# .# .# #.
k #... #... #..# #.#. ##.. #.#. #..#
l #. #. #. #. #. #. .#
m ..... ..... ####. #.#.# #.#.# #.#.# #.#.#
n .... .... ###. #..# #..# #..# #..#
o .... .... .##. #..# #..# #..# .##.
p .... .... ###. #..# #..# #..# ###. #... #...
q .... .... .### #..# #..# #..# .### ...# ...#
r ... ... #.# ##. #.. #.. #..
s .... .... .### #... .##. ...# ###.
t .#. .#. ### .#. .#. .#. .##
u .... .... #..# #..# #..# #..# .###
v ..... ..... #...# #...# .#.#. .#.#. ..#..
w ..... ..... #.#.# #.#.# #.#.# #.#.# .#.#.
x .... .... #..# #..# .##. #..# #..#
y .... .... #..# #..# #..# #..# .### ...# .##.
z .... .... #### ...# .##. #... ####
0 .##. #..# #..# #..# #..# #..# .##.
1 .# ## .# .# .# .# .#
2 .##. #..# ...# ..#. .#.. #... ####
3 ###. ...# ...# .##. ...# ...# ###.
4 #..# #..# #..# #### ...# ...# ...#
5 #### #... ###. ...# ...# #..# .##.
6 .##. #... ###. #..# #..# #..# .##.
7 #### ...# ..#. ..#. .#.. .#.. .#..
8 .##. #..# #..# .##. #..# #..# .##.
9 .##. #..# #..# .### ...# ...# .##.
. . . . . . . #
, .. .. .. .. .. .. .# #.
: . . . # . # .
; .. .. .. .# .. .. .# #.
! # # # # # . #
? .##. #..# ...# ..#. .#.. .... .#..
- ... ... ... ### ... ... ...
+ ..... ..... ..#.. ..#.. ##### ..#.. ..#..
/ ...# ...# ..#. ..#. .#.. .#.. #...
( .# #. #. #. #. #. .#
) #. .# .# .# .# .# #.
[ ## #. #. #. #. #. ##
] ## .# .# .# .# .# ##
< ... ..# .#. #.. .#. ..# ...
> ... #.. .#. ..# .#. #.. ...
% ##..# ##..# ...#. ..#.. .#... #..## #..##
' # # . . . . .
$ #.# #.# ... ... ... ... ...
= ... ... ### ... ### ... ...
* ... #.# .#. #.# ... ... ...
| # # # # # # #";
  static readonly Dictionary<char,string[]> acc=new Dictionary<char,string[]>{{'a',new[]{"..#",".#."}},{'g',new[]{"#..",".#."}},{'t',new[]{".#.#","#.#."}},{'c',new[]{".#.","#.#"}},{'u',new[]{"#.#","..."}}};
  // composta: letra final, base, acento
  const string Comp="áaa àag ãat âac ée.a êe.c íi.a óo.a õo.t ôo.c úu.a üu.u ñn.t ÁA.a ÀA.g ÃA.t ÂA.c ÉE.a ÊE.c ÍI.a ÓO.a ÕO.t ÔO.c ÚU.a";
  static void Font(string art){ var gl=new SortedDictionary<int,bool[,]>(); foreach(var ln0 in G.Split('\n')){ var ln=ln0.Trim('\r'); if(ln.Length<3)continue; char c=ln[0]; if(c=='$')c='"'; var r=ln.Substring(2).Split(' '); var m=new bool[r[0].Length,12]; for(int y=0;y<r.Length;y++)for(int x=0;x<r[y].Length;x++)m[x,y+3]=r[y][x]=='#'; gl[c]=m; }
    foreach(var s0 in Comp.Split(' ')){ var s=s0.Replace(".",""); char c=s[0],b=s[1]; var a=acc[s[2]]; var o=gl[b]; int w=Math.Max(o.GetLength(0),a[0].Length); int ox=(w-o.GetLength(0))/2; bool low=char.IsLower(b); var m=new bool[w,12]; for(int y=0;y<12;y++)for(int x=0;x<o.GetLength(0);x++)m[x+ox,y]=o[x,y]&&!(b=='i'&&y<5); int ax=(w-a[0].Length+(low?0:1))/2; for(int y=0;y<2;y++)for(int x=0;x<a[y].Length;x++)if(a[y][x]=='#')m[ax+x,(low?2:0)+y]=true; gl[c]=m; }
    foreach(var pr in new[]{new[]{'ç','c'},new[]{'Ç','C'}}){ var o=(bool[,])gl[pr[1]].Clone(); int w=o.GetLength(0); o[w/2,10]=true;o[w/2-1,11]=true; gl[pr[0]]=o; }
    var im=new Img(256,96); int px=1,py=1; var sb=new StringBuilder(); int n=0; foreach(var kv in gl){ int w=kv.Value.GetLength(0); if(px+w+1>=256){px=1;py+=13;} for(int y=0;y<12;y++)for(int x=0;x<w;x++)if(kv.Value[x,y])im[px+x,py+y]=Color.White; sb.Append("char id="+kv.Key+" x="+px+" y="+py+" width="+w+" height=12 xoffset=0 yoffset=0 xadvance="+(w+1)+" page=0 chnl=15\n"); px+=w+1; n++; }
    im.Save(art+"pixel_font.png"); File.WriteAllText(art+"pixel_font.fnt","info face=\"Aurora Pixel\" size=12 bold=0 italic=0 charset=\"\" unicode=1 stretchH=100 smooth=0 aa=1 padding=0,0,0,0 spacing=1,1 outline=0\ncommon lineHeight=12 base=10 scaleW=256 scaleH=96 pages=1 packed=0 alphaChnl=0 redChnl=4 greenChnl=4 blueChnl=4\npage id=0 file=\"pixel_font.png\"\nchars count="+(n+1)+"\nchar id=32 x=0 y=0 width=1 height=1 xoffset=0 yoffset=0 xadvance=3 page=0 chnl=15\n"+sb); }
  const string K="120b16",D="2a1d24",B1="5a3b26",B2="8c6234",B3="c08a3a",B4="f0ce76",F0="130c0c",F1="1e1513",F2="2b1d18";
  static void Rect(Img i,int x,int y,int w,int h,string c){ for(int a=0;a<w;a++)for(int b=0;b<h;b++)i[x+a,y+b]=Px.H(c); }
  // moldura de metal gasto com rebites nos cantos; miolo chapado
  static Img Panel(int n,bool orn,string fill){ var i=new Img(n,n); Rect(i,0,0,n,n,K); Rect(i,1,1,n-2,n-2,B2); Rect(i,1,1,n-2,1,B3); Rect(i,1,1,1,n-2,B3); Rect(i,1,n-2,n-2,1,B1); Rect(i,n-2,1,1,n-2,B1); Rect(i,2,2,n-4,n-4,K); Rect(i,3,3,n-6,n-6,fill); Rect(i,3,3,n-6,1,F0); Rect(i,3,3,1,n-6,F0);
    foreach(int cx in new[]{0,1})foreach(int cy in new[]{0,1}){ Action<int,int,string> d=(x,y,c)=>i[cx==0?x:n-1-x,cy==0?y:n-1-y]=Px.H(c); if(orn){ string[] r={"KKKKKK.","KoOOoK.","KOLObbK","KOObKK.","KobK...","KKbK...","..K...."}; for(int y=0;y<7;y++)for(int x=0;x<7;x++){ char q=r[y][x]; if(q=='K')d(x,y,K); if(q=='o')d(x,y,B2); if(q=='O')d(x,y,B3); if(q=='L')d(x,y,B4); if(q=='b')d(x,y,B1);} } else { i[cx==0?0:n-1,cy==0?0:n-1]=Color.Transparent; } } return i; }
  static Img St(string rows,Dictionary<char,string> pal){ var r=rows.Split('/'); var i=new Img(r[0].Length,r.Length); for(int y=0;y<r.Length;y++)for(int x=0;x<r[y].Length;x++){ string c; if(pal.TryGetValue(r[y][x],out c))i[x,y]=Px.H(c);} return i; }
  // janela de couro avermelhado com fio de bronze e cantoneiras
  static Img Window(){ int n=36; var i=new Img(n,n); Rect(i,1,0,n-2,n,K); Rect(i,0,1,n,n-2,K); Rect(i,1,1,n-2,n-2,"8c4a2e"); Rect(i,2,2,n-3,n-3,"3f1c16"); Rect(i,2,2,n-4,n-4,"6b3022"); for(int k=4;k<n-4;k+=4){ i[k,3]=i[k+1,3]=i[k,n-4]=i[k+1,n-4]=i[3,k]=i[3,k+1]=i[n-4,k]=i[n-4,k+1]=Px.H("a86a44"); } Rect(i,5,5,n-10,n-10,K); Rect(i,6,6,n-12,n-12,"140d0c");
    string[] c={"KKKKKKKKK.","KcddccbbK.","KdKKKKKaK.","KdKcdcKK..","KcKdbKK...","KcKcK.....","KbKKK.....","KbaK......","KKK......."}; for(int q=0;q<4;q++)for(int y=0;y<9;y++)for(int x=0;x<10;x++){ char ch=c[y][x]; if(ch=='.')continue; string h=ch=='K'?K:ch=='a'?B1:ch=='b'?B2:ch=='c'?B3:B4; i[q%2==0?x:n-1-x,q<2?y:n-1-y]=Px.H(h); } return i; }
  static Img Pane(){ var i=new Img(12,12); Rect(i,1,0,10,12,"4a2f22"); Rect(i,0,1,12,10,"4a2f22"); Rect(i,1,1,10,10,F0); Rect(i,2,2,8,8,F1); i[1,1]=i[10,1]=i[1,10]=i[10,10]=Px.H("4a2f22"); return i; }
  static Img Slot(string edge,string fill){ var i=new Img(12,12); Rect(i,1,0,10,12,K); Rect(i,0,1,12,10,K); Rect(i,2,1,8,10,edge); Rect(i,1,2,10,8,edge); Rect(i,2,2,8,8,"0f0909"); Rect(i,3,3,7,7,fill); Rect(i,2,9,8,1,fill); Rect(i,9,2,1,8,fill); Rect(i,2,2,8,1,"0f0909"); return i; }
  static Img Tab(bool on){ var i=new Img(20,17); Rect(i,1,0,18,17,K); Rect(i,0,1,20,16,K); Rect(i,1,1,18,16,on?B3:"5f4430"); Rect(i,2,2,16,15,on?"33221a":"1a1110"); if(on)Rect(i,2,2,16,1,"6b4330"); return i; }
  public static void Make(string art,string pv){ Font(art); Panel(24,true,F1).Save(art+"ui_panel.png"); 
    var sel=new Img(16,16); for(int k=0;k<16;k++)foreach(int e in new[]{0,1}){ bool c=k<5||k>10; if(c){ sel[k,e]=sel[k,15-e]=sel[e,k]=sel[15-e,k]=Px.H(e==0?"fff0b8":B3); } } sel.Save(art+"ui_select.png");
    var pl=new Img(24,15); Rect(pl,2,0,20,15,K); Rect(pl,1,1,22,13,K); Rect(pl,0,3,24,9,K); Rect(pl,2,1,20,13,B1); Rect(pl,1,3,22,9,B1); Rect(pl,2,1,20,1,B3); Rect(pl,3,2,18,11,"4a1620"); Rect(pl,2,4,20,7,"4a1620"); Rect(pl,3,2,18,1,"6b2230"); pl[1,7]=Px.H(B4); pl[22,7]=Px.H(B4); pl.Save(art+"ui_plate.png");
    var tag=new Img(24,15); Rect(tag,1,0,22,15,K); Rect(tag,0,1,24,13,K); Rect(tag,1,1,22,13,"3b2c2a"); Rect(tag,1,1,22,1,"6d5440"); Rect(tag,1,13,22,1,"241a1c"); tag.Save(art+"ui_tag.png");
    var key=new Img(9,10); Rect(key,1,0,7,10,K); Rect(key,0,1,9,8,K); Rect(key,1,1,7,7,"dccfb2"); Rect(key,1,8,7,1,"7d6c58"); key.Save(art+"ui_key.png");
    Window().Save(art+"ui_window.png"); Pane().Save(art+"ui_pane.png"); Slot("5f4430","241915").Save(art+"ui_slot.png"); Slot("c08a3a","33221a").Save(art+"ui_slot_on.png"); Tab(false).Save(art+"ui_tab.png"); Tab(true).Save(art+"ui_tab_on.png");
    var pal=new Dictionary<char,string>{{'K',K},{'a',B1},{'b',B2},{'c',B3},{'d',B4},{'r',"651524"},{'R',"a52a34"},{'P',"e0685a"},{'w',"f3e6d8"},{'g',"6b5a55"},{'G',"a89684"},{'s',"d9c9b0"}};
    St("..KKKK../.KdddcK./KddccccK/KdcaabcK/KdcabccK/KcccccbK/.KcccbK./..KKKK..",pal).Save(art+"ui_coin.png");
    St("..KKK../..KsK../..KgK../.KKGKK./KwRRRrK/KPRRRrK/KRRRrrK/.KKKKK.",pal).Save(art+"ui_potion.png");
    St(".KK.KK./KPRKRrK/KwRRRrK/KRRRRrK/.KRRrK./..KrK../...K...",pal).Save(art+"ui_heart.png");
    St("KK...../KdKK.../KddcKK./KddcccK/KccbKK./KbKK.../KK.....",pal).Save(art+"ui_cursor.png");
    St("KKKKKKK/KdddccK/.KdccK./..KbK../...K...",pal).Save(art+"ui_next.png");
    pal['m']="75829a"; pal['M']="b0bdc8"; pal['n']="454e64"; pal['B']="3a6aa8"; pal['C']="7fb4dc"; pal['p']="8a3a8a"; pal['q']="d080c8"; pal['e']="4c7350"; pal['E']="8ab06a"; pal['l']="6b4330"; pal['L']="8f6242"; pal['x']="43291f";
    St("...K...../..KCK..../..KCK..../.KCBBK.../.KCBBK.../KCBBBBK../KBBBBBK../.KBBBK.../..KKK....",pal).Save(art+"st_magia.png"); St("KK.....KK/KRK...KRK/KPRKKKRRK/KwPRRRRRK/.KPRRRRK./..KRRRK../...KRK.../....K..../.........",pal).Save(art+"st_vida.png");
    St("......KKK/.....KMMK/....KMmK./...KMmK../KKKMmK.../KcKmK..../.KcKK..../KlKcK..../KK.KK....",pal).Save(art+"st_ataque.png"); St("KKKKKKKKK/KmmmMMMMK/KmccmMccK/KmcdnMccK/KnmmnmmmK/.KmmnmmK./.KnmnmmK./..KnnmK../...KKK...",pal).Save(art+"st_defesa.png");
    St("....K..../...KqK.../...KqK.../KKKqpKKK./.KqqpppK./..KqppK../..KpKpK../.KpK.KpK./..K...K..",pal).Save(art+"st_feitico.png"); St(".KKKK..../.KLlK..../.KLlK..../.KLlK..../.KLlKKK../.KLllllKK/.KLLlllLK/.KxxxxxxK/..KKKKKK.",pal).Save(art+"st_passo.png");
    St("bbbb.bbbb/bddb.bddb/bddb.bddb/bbbb.bbbb/........./bbbb.bbbb/bddb.bddb/bddb.bddb/bbbb.bbbb",pal).Save(art+"tab_tudo.png"); St("..MMcmm../.MMMcmmm./.MMmcmmm./MMmmcmmmn/MKKKcKKKn/MKKmcmKKn/MmKmcmKnn/MmK...Knn/.m.....n.",pal).Save(art+"tab_equip.png"); St("...LLL.../....l..../...ccc.../..LLlll../.LLlllll./LLllllllx/LLllllllx/Lllllllxx/.lllllxx.",pal).Save(art+"tab_uso.png"); St(".......EE/....EEEEe/...EEEEe./..EEEeee./.EEEEee../.EEeeee../.Eeeee.../.beee..../b........",pal).Save(art+"tab_resto.png");
    St("....KKKK..../.KKKGGGKKKK./KGGGGGGGGGgK/KKKKKKKKKKKK/.KGgGGgGGgK./.KGgGGgGGgK./.KGgGGgGGgK./.KGgGGgGGgK./.KGgGGgGGgK./.KGgGGgGGgK./.KGgGGgGGgK./..KKKKKKKK..",pal).Save(art+"ui_trash.png");
    St("....KLLLK...../.....KlK....../....KcccK...../...KLLllKK..../..KLLllllKK.../.KLLlllllxKKK./.KLlllllKKcddK/KLLlllllKcdKKK/KLllllllKKcddK/KLlllllKcddcbK/.KlllllxKKKKK./..KKKKKKKKK...",pal).Save(art+"ui_purse.png");
    St("KKKKKKKKKKK/KPRRRRRRRrK/KRRRRRRRRrK/KRRsKRKsRrK/KRRRsKsRRrK/KRRRRsRRRrK/KRRRsKsRRrK/KRRsKRKsRrK/KRRRRRRRRrK/KrrrrrrrrrK/KKKKKKKKKKK",pal).Save(art+"ui_close.png");
    var all=new Img(256,140); var f=new Img(256,96); all.Blit(Panel(24,true,F1),2,2); all.Blit(Panel(16,false,F1),30,2); all.Blit(sel,50,2); all.Blit(pl,70,2); all.Blit(tag,98,2); all.Blit(key,126,2); all.Save(pv+"ui.png"); }
}

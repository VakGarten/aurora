using System; using System.Diagnostics; using System.Drawing;
public static class Program {
  static readonly Color bg=Px.H("3a3f3a");
  public static void Prev(string f,Img i,int cell,int[] rows,int cols,int s){ var o=new Img(cell*cols,cell*rows.Length); for(int r=0;r<rows.Length;r++)for(int y=0;y<cell;y++)for(int x=0;x<cell*cols;x++)o[x,r*cell+y]=i[x,rows[r]*cell+y]; o.Scale(s,bg).Save(f); }
  public static int Main(string[] a){ string art=a[0]+"/art/",pv=a[1]+"/p_"; foreach(var k in a[2].Split(',')){ var w=Stopwatch.StartNew();
  if(Armas.Make(k,art,pv)||Souls.Make(k,art,pv)||Pinta.Make(k,art)){ Console.WriteLine(k+" "+w.ElapsedMilliseconds+"ms"); continue; }
  switch(k){ case "hero":{ var i=Chars.Hero(); i.Save(art+"hero.png"); Prev(pv+"hero.png",i,96,new[]{0,1,2,5,6,8},6,3); break; }
    case "portraits":{ var ks=new[]{"hero","elder","merchant","guard","boss"}; var all=new Img(320,320); for(int i=0;i<5;i++){ var f=Portraits.Make(ks[i]); f.Save(art+"face_"+ks[i]+".png"); all.Blit(f,0,i*64);} all.Scale(6,Px.H("2a2230")).Save(pv+"port.png"); break; }
    case "ui": Ui.Make(art,pv); { var lg=Logo.Make(); lg.Save(art+"logo.png"); lg.Scale(5,Px.H("28242e")).Save(pv+"logo.png"); } break; case "icons": Icons.Make(art,pv); break;
    case "areas": Areas.Make(art,pv); break; case "cosmos": Cosmos.Make(art,pv); break; case "cosmosom": Cosmos.Sound(a[0]+"/audio/"); break; case "especialsom": CosmosSom.Bosses(a[0]+"/audio/"); break; case "trilha": Trilha.Make(a[0]+"/audio/"); break; case "music": Music.Make(a[0]+"/audio/"); break;
    case "pacote": Pacote.Make(a[0],a[1],false); break; case "pacote_linux": Pacote.Make(a[0],a[1],true); break;
    case "scenery": Scenery.Make(art,pv); break;
    case "elder":case "merchant":case "guard":case "skeleton":case "slime":case "slime_red":case "bat":case "boss":{ var i=Foes.Make(k); i.Save(art+k+".png"); int c=k=="boss"?160:k=="guard"?96:64; Prev(pv+k+".png",i,c,k=="boss"?new[]{0,5,6,9,14}:k=="skeleton"?new[]{0,5,6,11}:k=="slime"||k=="slime_red"?new[]{0,1,2}:k=="bat"?new[]{0,1}:new[]{0,1,5},k=="boss"?5:6,k=="boss"?2:3); break; } }
  Console.WriteLine(k+" "+w.ElapsedMilliseconds+"ms"); } return 0; } }

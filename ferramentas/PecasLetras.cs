using System; using System.Collections.Generic;
// Letreiro das cutscenes: maiusculas goticas desenhadas com uma pena larga (a grossura muda com a direcao do traco), e a placa entalhada em volta.
public partial class Tela {
  static readonly Dictionary<char,double[][]> ABC=new Dictionary<char,double[][]>{
    {'A',new[]{new[]{88.0},new[]{8.0,100, 20,74, 44,0},new[]{30.0,2, 44,0,Q, 60,48, 80,100},new[]{18.0,68, 66,62}}},
    {'B',new[]{new[]{76.0},new[]{16.0,0, 15,50, 16,100},new[]{2.0,8, 18,1, 46,2, 60,18, 50,38, 18,48},new[]{18.0,48, 54,50, 69,72, 54,96, 20,99, 4,94}}},
    {'C',new[]{new[]{76.0},new[]{68.0,24, 64,8, 44,1, 18,18, 9,50, 18,82, 42,99, 60,95, 71,80}}},
    {'D',new[]{new[]{82.0},new[]{16.0,0, 15,50, 16,100},new[]{2.0,8, 20,1, 48,4, 70,28, 72,60, 52,90, 22,99, 4,94}}},
    {'E',new[]{new[]{70.0},new[]{16.0,0, 15,50, 16,100},new[]{2.0,8, 18,2, 46,4, 62,0,Q, 62,16},new[]{16.0,50, 34,47, 50,52},new[]{2.0,94, 18,98, 46,96, 66,100,Q, 68,82}}},
    {'F',new[]{new[]{66.0},new[]{16.0,0, 15,50, 17,108},new[]{2.0,8, 18,2, 46,4, 62,0,Q, 62,16},new[]{16.0,50, 34,47, 50,52}}},
    {'G',new[]{new[]{80.0},new[]{68.0,24, 64,8, 44,1, 18,18, 9,50, 18,82, 42,99, 66,90},new[]{44.0,58, 68,54,Q, 67,104}}},
    {'H',new[]{new[]{82.0},new[]{4.0,8, 16,0,Q, 15,50, 16,100},new[]{54.0,8, 67,0,Q, 66,50, 68,106},new[]{16.0,52, 40,47, 66,48}}},
    {'I',new[]{new[]{32.0},new[]{3.0,8, 16,0,Q, 15,50, 17,100,Q, 28,92}}},
    {'J',new[]{new[]{50.0},new[]{16.0,8, 34,0,Q, 35,56, 32,102, 14,120, -8,108}}},
    {'L',new[]{new[]{68.0},new[]{3.0,8, 16,0,Q, 15,50, 16,96},new[]{2.0,96, 18,97, 44,96, 63,100,Q, 66,80}}},
    {'M',new[]{new[]{104.0},new[]{6.0,100, 16,60, 20,2},new[]{8.0,8, 21,0,Q, 34,40, 51,84},new[]{51.0,84, 68,40, 80,0},new[]{80.0,0,Q, 84,50, 90,100,Q, 100,92}}},
    {'N',new[]{new[]{86.0},new[]{12.0,104, 14,50, 14,2},new[]{4.0,8, 15,0,Q, 40,44, 70,98},new[]{58.0,8, 70,0,Q, 71,50, 70,98}}},
    {'O',new[]{new[]{88.0},new[]{46.0,0, 20,12, 9,46, 16,80, 42,100},new[]{42.0,100, 68,88, 79,54, 72,20, 46,0}}},
    {'P',new[]{new[]{72.0},new[]{16.0,0, 15,50, 17,108},new[]{2.0,8, 18,1, 48,2, 65,22, 54,46, 18,56}}},
    {'Q',new[]{new[]{90.0},new[]{46.0,0, 20,12, 9,46, 16,80, 42,100},new[]{42.0,100, 68,88, 79,54, 72,20, 46,0},new[]{40.0,74, 62,96, 88,112}}},
    {'R',new[]{new[]{82.0},new[]{16.0,0, 15,50, 16,100},new[]{2.0,8, 18,1, 48,2, 64,22, 52,44, 18,52},new[]{34.0,52, 54,78, 78,102}}},
    {'S',new[]{new[]{70.0},new[]{61.0,20, 56,4, 36,0, 14,14, 18,36, 38,49, 58,62, 60,86, 38,100, 14,98, 6,80}}},
    {'T',new[]{new[]{78.0},new[]{40.0,4, 39,50, 41,106},new[]{4.0,20,Q, 8,4, 26,4, 54,1, 74,-2,Q, 75,14}}},
    {'U',new[]{new[]{82.0},new[]{3.0,8, 15,0,Q, 13,46, 18,86, 40,99, 66,82},new[]{54.0,8, 67,0,Q, 66,50, 67,96,Q, 78,92}}},
    {'V',new[]{new[]{80.0},new[]{3.0,8, 14,0,Q, 24,50, 40,100},new[]{40.0,100, 58,50, 70,0}}},
    {'X',new[]{new[]{80.0},new[]{4.0,8, 14,0,Q, 40,50, 74,100},new[]{70.0,0, 40,50, 6,100}}},
    {'Z',new[]{new[]{74.0},new[]{6.0,20,Q, 10,3, 34,4, 66,0,Q, 40,46, 8,97},new[]{8.0,97, 34,95, 62,100,Q, 68,82}}},
    {'-',new[]{new[]{42.0},new[]{6.0,56, 34,50}}},{' ',new[]{new[]{38.0}}} };
  static readonly Dictionary<char,string> ACENTO=new Dictionary<char,string>{{'Ç',"Cc"},{'Ã',"A~"},{'Á',"A'"},{'Â',"A^"},{'É',"E'"},{'Ê',"E^"},{'Í',"I'"},{'Ó',"O'"},{'Õ',"O~"},{'Ú',"U'"}};
  public static double Largura(string s,double h){ double w_=0; foreach(char q in s){ char c_=ACENTO.ContainsKey(q)?ACENTO[q][0]:q; w_+=(ABC.ContainsKey(c_)?ABC[c_][0][0]:40)+9; } return (w_-9)*h/100; }
  /// Um traco de pena: a ponta e um segmento inclinado, de largura "nib", arrastado pelo caminho.
  void Pena(double nib,double[] q){ var p=Curva(q,false); double s=Esc,nx=Math.Cos(-0.56)*nib*s/2,ny=Math.Sin(-0.56)*nib*s/2,mx=-ny*0.24,my=nx*0.24; int k=cur; double t=tom; for(int i=0;i+3<p.Length;i+=2){ double x=p[i],y=p[i+1],X=p[i+2],Y=p[i+3]; foreach(var o in new[]{new[]{nx,ny},new[]{mx,my},new[]{nx*0.8+mx*0.6,ny*0.8+my*0.6},new[]{nx*0.8-mx*0.6,ny*0.8-my*0.6}})Enche(new[]{x-o[0],y-o[1], x+o[0],y+o[1], X+o[0],Y+o[1], X-o[0],Y-o[1]},j=>Put(j,k,t)); foreach(var e_ in new[]{new[]{x,y},new[]{X,Y}})Enche(new[]{e_[0]-nx,e_[1]-ny, e_[0]+mx,e_[1]+my, e_[0]+nx,e_[1]+ny, e_[0]-mx,e_[1]-my},j=>Put(j,k,t)); } }
  /// Escreve centrado em "cx", com a linha de base em "y" e "h" de altura.
  public void Letreiro(string s,double cx,double y,double h,string tinta,double t,Estilo est=null,Action extra=null){ double x=cx-Largura(s,h)/2,nib=21; Abre(tinta,t); foreach(char q in s){ char c_=q; string ac=""; if(ACENTO.ContainsKey(q)){ c_=ACENTO[q][0]; ac=ACENTO[q].Substring(1); } if(!ABC.ContainsKey(c_)){ x+=49*h/100; continue; } var L=ABC[c_]; Em(x,y-h,h/100); for(int i=1;i<L.Length;i++)Pena(nib,L[i]); double m_=L[0][0]/2; if(ac=="c")Pena(12,new[]{m_+4,100.0, m_+10,112, m_-2,122, m_-12,118}); if(ac=="'")F(m_-9,-10,Q, m_+3,-32, m_+21,-36,Q, m_+5,-11,Q); if(ac=="^")Pena(12,new[]{m_-18,-12.0, m_,-30,Q, m_+18,-12}); if(ac=="~")Pena(12,new[]{m_-24,-12.0, m_-10,-22, m_+6,-13, m_+22,-23}); Volta(); x+=(L[0][0]+9)*h/100; }
    Volume(Math.Max(2,h*0.07),0.9); Degrade(0,y-h*1.1,0.16,0,y+h*0.1,-0.14); if(extra!=null)extra(); Fecha(est??METAL.Com(e=>{e.pincel=0.25;e.limpa=3;e.sombra=0.5;e.longe=3;e.macio=2;e.linha=2;})); }
  /// A placa do nome: fundo de pedra ou ferro, moldura com volutas e pontas, e o titulo por cima. "topo" desenha o emblema do meio (em (0,0), virado para cima).
  public void Placa(string titulo,string corpo,string aro,string letra,Action topo,Action<double,double> canto,double tomCorpo=0.12){ double W=w,cy=h*0.56,H2=h*0.30; Abre(corpo,tomCorpo); F(14,cy,Q, 34,cy-H2, 60,cy-H2-2,Q, W/2-70,cy-H2-2,Q, W/2,cy-H2-13, W/2+70,cy-H2-2,Q, W-60,cy-H2-2,Q, W-34,cy-H2, W-14,cy,Q, W-34,cy+H2, W-60,cy+H2+2,Q, W/2+70,cy+H2+2,Q, W/2,cy+H2+11, W/2-70,cy+H2+2,Q, 60,cy+H2+2,Q, 34,cy+H2,Q); Volume(10,0.7); Debrum(aro,5,0.44); Friso(8.4,9.6,1); Friso(9.6,10.8,INK); foreach(int q in new[]{-1,1}){ Em(W/2,cy,1,0,q<0); Arabesco(W/2-116,-H2+15,0.55,0.05,false,1.2); Arabesco(W/2-116,H2-15,0.55,-0.05,false,1.2); Volta(); } Racha(W*0.18,cy-H2+6,1.3,46,7); Racha(W*0.84,cy+H2-8,-1.2,40,9); Arranha(26,16,0.2,5); Fecha(METAL.Com(e=>{e.mancha=0.08;e.sombra=0;}));
    foreach(int q in new[]{-1,1}){ Em(W/2,cy,1,0,q<0); for(double x=96;x<W/2-60;x+=26){ Rebite(x,-H2+0.6,1.6); Rebite(x,H2-0.6,1.6); } Volta(); } double lw=Largura(titulo,100),hh=Math.Min(H2*1.24,(W-118)/lw*100); foreach(int q in new[]{-1,1}){ Em(q<0?0:W,0,1,0,q>0); canto(0,cy); Volta(); } Em(W/2,cy-H2-10); topo(); Volta(); Letreiro(titulo,W/2,cy+hh*0.5,hh,letra,0.56); }
}

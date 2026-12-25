using System; using System.Drawing;
// Logotipo do titulo: AURORA em letras entalhadas de ouro, com o sol nascendo atras e o cristal no "O".
public static class Logo {
  const string K="120b16"; const int W=210,H=84,LY=40,LH=27;
  static bool In(double[] p,double X,double Y){ bool r=false; int n=p.Length/2; for(int i=0,j=n-1;i<n;j=i++){ double xi=p[i*2],yi=p[i*2+1],xj=p[j*2],yj=p[j*2+1]; if((yi>Y)!=(yj>Y)&&X<(xj-xi)*(Y-yi)/(yj-yi)+xi)r=!r; } return r; }
  static readonly double[] A={8,0,14.5,0,22,23.5,24,25,24,27,14.5,27,14.5,25,16,24,15,20.5,7.5,20.5,6.6,24,8,25,8,27,-1,27,-1,25,1,23.5},Ah={11.2,6,14,16,8.6,16};
  static readonly double[] U={-1,0,9,0,9,2,7.4,3,7.4,17,9,20.6,12,21.6,15,20.6,16.4,17,16.4,3,15,2,15,0,24,0,24,2,22,3,22,18,19,24,12,27.4,5,24,1.6,18,1.6,3,-1,2};
  static readonly double[] R={-1,0,13,0,18.6,2,21,7,19.4,12,15.4,14.6,21.4,23.6,24,25,24,27,16,27,9,16,7.6,16,7.6,24,9,25,9,27,-1,27,-1,25,1.4,24,1.4,3,-1,2},Rh={7.6,4.4,12,4.4,14.6,7.2,12,11.4,7.6,11.6};
  static readonly double[] O={12,-0.6,19.6,2.6,23.6,9,23.6,18,19.6,24.4,12,27.6,4.4,24.4,0.4,18,0.4,9,4.4,2.6},Oh={12,4.4,16,7,17.6,13.5,16,20,12,22.6,8,20,6.4,13.5,8,7};
  public static Img Make(){ var o=new Img(W,H); double cx=104.5,cy=50;
    // raios e sol
    for(int y=0;y<=50;y++)for(int x=0;x<W;x++){ double dx=x-cx,dy=cy-y,r=Math.Sqrt(dx*dx+dy*dy*1.0),a=Math.Atan2(dy,dx)/Math.PI*18; int k=(int)Math.Floor(a+0.5); double off=Math.Abs(a-k); double len=k%2==0?50:43; if(k%2==0&&r>40&&r<len&&off<0.34*(1-(r-40)/(len-39)))o[x,y]=Px.H(r<44?"f0a040":"c8662c"); else if(k%2!=0&&r>40&&r<len&&off<0.2)o[x,y]=Px.H("c8662c"); if(r<37)o[x,y]=Px.H(r<22?"fbe3a0":r<28?"f6c060":r<33?"e8903c":"c8602c"); }
    // nuvens finas cortando o sol
    foreach(var q in new[]{new[]{78,24,20},new[]{112,20,16},new[]{74,31,14},new[]{120,30,24}})for(int x=0;x<q[2];x++){ int e=Math.Min(x,q[2]-1-x); for(int y=0;y<2;y++){ if(y==0&&e<3)continue; double dx=q[0]+x-cx,dy=cy-(q[1]+y); if(Math.Sqrt(dx*dx+dy*dy)<37)o[q[0]+x,q[1]+y]=Px.H(y==0?"b85030":"8c3434"); } }
    // letras
    var m=new bool[W,H]; double[][] L={A,U,R,O,R,A},Lh={Ah,null,Rh,Oh,Rh,Ah}; int[] X={16,46,76,104,134,163}; for(int i=0;i<6;i++)for(int y=-2;y<30;y++)for(int x=-3;x<28;x++){ double px=x+0.5,py=y+0.5; if(In(L[i],px,py)&&(Lh[i]==null||!In(Lh[i],px,py)))m[X[i]+x,LY+y]=true; }
    Func<int,int,bool> M=(x,y)=>x>=0&&y>=0&&x<W&&y<H&&m[x,y];
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){ if(M(x,y))continue; bool near=false; for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++)if(M(x+i,y+j)||M(x+i,y+j-1)||M(x+i,y+j-2)||M(x+i,y+j-3))near=true; if(near)o[x,y]=Px.H(K); if(M(x,y-1)||M(x,y-2))o[x,y]=Px.H(M(x,y-1)?"7a2430":"521624"); }
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){ if(!M(x,y))continue; int v=y-LY; string c=v<7?"fbe6a4":v<13?"f0ca68":v<20?"d99c40":"b87430"; if(!M(x,y-1)||!M(x-1,y))c=v<14?"fffbe0":"f4d080"; else if(!M(x+1,y)||!M(x,y+1))c=v<13?"b87c34":"85501f"; else if(v==13&&M(x+1,y+1))c="fbe6a4"; o[x,y]=Px.H(c); }
    // cristal dentro do O
    string[] cr={"...K...","..KwK..",".KwCcK.",".KCCcK.","KwCcbbK","KCCcbbK","KCCcbbK","KCCcbbK","KCccbbK","KCccbbK",".KccbK.",".KcbbK.","..KbK..","...K..."}; for(int y=0;y<cr.Length;y++)for(int x=0;x<7;x++){ char q=cr[y][x]; if(q=='.')continue; o[104+9+x,LY+7+y]=Px.H(q=='K'?K:q=='w'?"f0ffff":q=='C'?"8ce0f0":q=='c'?"4ca8d0":"2c6898"); }
    // filete com losangos embaixo
    for(int x=22;x<188;x++){ int e=Math.Min(x-22,187-x); int y=75; o[x,y-1]=Px.H(K);o[x,y+1]=Px.H(K); o[x,y]=Px.H(e<16?"7c5226":e<40?"c08a3a":"f0ce76"); } foreach(int q in new[]{22,187,105})for(int j=-5;j<=5;j++)for(int i=-5;i<=5;i++){ int d=Math.Abs(i)+Math.Abs(j),R0=q==105?5:4; if(d>R0)continue; o[q+i,75+j]=Px.H(d==R0?K:d==R0-1?(i+j<0?"f0ce76":"a06c2c"):q==105?(i+j<0?"e86070":"981c34"):"3b2018"); }
    return o; }
}

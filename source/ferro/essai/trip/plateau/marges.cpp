// Construit une table UV pour la dilatation des texels de bord.
// Les 4 pixels de marge de Cycles répliquent aussi les pixels partiellement couverts.
// Repartir des triangles évite de confondre les ombres et l'extérieur d'un îlot.
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <vector>
#include <cstdio>
using namespace std;
constexpr int N=2048;
struct Sommet{float x,y,z,u,nx,ny,nz,v;};
struct Point{float x,y;};
Point delta(Point a,Point b){return {a.x-b.x,a.y-b.y};}
float det(Point p,Point q){return p.x*q.y-p.y*q.x;}
Point uv(Sommet v){return {N*v.u-.5f,N*v.v-.5f};}
int main(){
 vector<uint8_t> couvre(N*N,0);
 Sommet s[3];
 while(fread(s,sizeof(s),1,stdin)==1){
    Point a=uv(s[0]),b=uv(s[1]),c=uv(s[2]);
    float d=det(delta(b,a),delta(c,a));if(abs(d)<1e-8)continue;
    int x0=max(0,(int)ceil(min({a.x,b.x,c.x}))),x1=min(N-1,(int)floor(max({a.x,b.x,c.x})));
    int y0=max(0,(int)ceil(min({a.y,b.y,c.y}))),y1=min(N-1,(int)floor(max({a.y,b.y,c.y})));
    for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
        Point q=delta({float(x),float(y)},a);
        float u=det(q,delta(c,a))/d,v=det(delta(b,a),q)/d;
        if(u>=-1e-5 && v>=-1e-5 && u+v<=1.00001f)couvre[y*N+x]=1;
    }
 }
 vector<int> source(N*N,-1);
 // Enlever uniquement une couronne. Si l'îlot est très fin, garder son centre.
 for(int y=2;y<N-2;++y)for(int x=2;x<N-2;++x){
    int i=y*N+x;if(!couvre[i])continue;
    int voisins=0;
    for(int r=-2;r<=2;++r)for(int c=-2;c<=2;++c)voisins+=couvre[i+N*r+c];
    if(voisins==25)source[i]=i;
 }
 vector<int> suite=source;
 for(int passe=1;passe<=6;++passe){
    for(int y=2;y<N-2;++y)for(int x=2;x<N-2;++x){
        int i=y*N+x;if(source[i]>=0)continue;
        int choix=-1,dist=1000;
        for(int r:{-N,0,N})for(int c:{-1,0,1}){
           int k=source[i+r+c];if(k<0)continue;
           int dx=k%N-x,dy=k/N-y;
           if(dx*dx+dy*dy<dist){dist=dx*dx+dy*dy;choix=k;}
        }
        if(passe==2 && choix<0 && couvre[i])choix=i;
        suite[i]=choix;
    }
    source.swap(suite);suite=source;
 }
 for(int i=0;i<N*N;++i)if(source[i]<0)source[i]=i;
 return fwrite(source.data(),sizeof(int),N*N,stdout)==N*N?0:1;
}

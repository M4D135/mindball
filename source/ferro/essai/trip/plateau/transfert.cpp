// Transfert de radiance hors ligne dans les UV des vrais triangles.
// Les deux vues sont des observations de la même scène Cycles. Le test de
// profondeur exclut tapis sous le personnage, dos, objets masqués et silhouettes.
// Deux atlas UV globaux et un atlas de détail pour les matières fines.
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
using namespace std;
namespace {
constexpr int N=2048;
struct Point{float x,y;};
struct V {float x,y,z,u,nx,ny,nz,v;};
struct Cam{float m[16];float eye[4];};
struct Screen{Point xy; float depth;};
Point delta(Point a,Point b){return {a.x-b.x,a.y-b.y};}
float det(Point p,Point q){return p.x*q.y-p.y*q.x;}
Point uv(V v){return {N*v.u-.5f,N*v.v-.5f};}
Screen proj(V v,const Cam& cam,int w,int h){
    auto r=[&](int k){const float *m=cam.m+k;return v.x*m[0]+v.y*m[4]+v.z*m[8]+m[12];};
    float z=r(3);
    return {{(.5f+.5f*r(0)/z)*w-.5f,(.5f-.5f*r(1)/z)*h-.5f},z};
}
template<class F> void pixels(Point a,Point b,Point c,int w,int h,F f){
    float d=det(delta(b,a),delta(c,a));if(abs(d)<1e-8)return;
    int x0=max(0,(int)ceil(min({a.x,b.x,c.x}))),x1=min(w-1,(int)floor(max({a.x,b.x,c.x})));
    int y0=max(0,(int)ceil(min({a.y,b.y,c.y}))),y1=min(h-1,(int)floor(max({a.y,b.y,c.y})));
    for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
        Point q=delta({float(x),float(y)},a);
        float u=det(q,delta(c,a))/d,v=det(delta(b,a),q)/d;
        if(u>=-1e-5 && v>=-1e-5 && u+v<=1.00001f)f(y*w+x,1-u-v,u,v);
    }
}
}
extern "C" int transferer(uint8_t *atlas,const V *t,int n,int total,const Cam *camera,const uint8_t *pixelsVue,int w,int h,int detail,int proche,uint8_t *visibles){
    vector<float> z(w*h,1e6f);
    const auto &cam=*camera;
    for(int k=0;k<total;k+=3){
        auto a=proj(t[k],cam,w,h),b=proj(t[k+1],cam,w,h),c=proj(t[k+2],cam,w,h);
        if(min({a.depth,b.depth,c.depth})<=.025f)continue;
        pixels(a.xy,b.xy,c.xy,w,h,[&](int i,float p,float q,float r){
            z[i]=min(z[i],1/(p/a.depth+q/b.depth+r/c.depth));
        });
    }
    int vus=0;
    for(int k=0;k<n;k+=3){
        V a=t[k],b=t[k+1],c=t[k+2];
        if(proche && a.u>.78f && a.v<.064f)continue;
        // Le mur est occulté par de très fins éléments (ampoule, bras de lampe).
        // Conserver sa texture diffuse et l’éclairement Cycles intégralement.
        if(!proche && a.u<1050.f/N && a.v>=935.f/N && a.v<=1410.f/N)continue;
        pixels(uv(a),uv(b),uv(c),N,N,[&](int i,float p,float q,float r){
            V point={p*a.x+q*b.x+r*c.x,p*a.y+q*b.y+r*c.y,p*a.z+q*b.z+r*c.z,0,0,0,0,0};
            Screen s=proj(point,cam,w,h);
            float x=s.xy.x,y=s.xy.y;
            if(x<2||y<2||x>=w-3||y>=h-3||s.depth<.03)return;
            int ix=int(x),iy=int(y);
            float tx=x-ix,ty=y-iy;
            int o=iy*w+ix;
            float erreur=abs(s.depth-((1-tx)*(z[o]*(1-ty)+z[o+w]*ty)+tx*(z[o+1]*(1-ty)+z[o+1+w]*ty)));
            float tol=detail?.0028f:.005f;
            if(erreur>tol)return;
            float dx=cam.eye[0]-point.x,dy=cam.eye[1]-point.y,dz=cam.eye[2]-point.z;
            float angle=abs((dx*(p*a.nx+q*b.nx+r*c.nx)+dy*(p*a.ny+q*b.ny+r*c.ny)+dz*(p*a.nz+q*b.nz+r*c.nz))/sqrt(dx*dx+dy*dy+dz*dz));
            float confiance=clamp((angle-.025f)*6.f,0.f,1.f)*clamp((tol-erreur)*3.f/tol,0.f,1.f);
            if(confiance<=0)return;
            // Une variation abrupte de profondeur indique le contour d'un autre objet.
            float dis=0.f;
            for(int j:{-w,0,w})for(int l:{-1,0,1})dis=max(dis,abs(s.depth-z[o+j+l]));
            if(dis>.035f)confiance*=.13f;
            if(detail)confiance*=clamp(min({x,y,w-x,h-y})/28.f,0.f,1.f);
            for(int canal=0;canal<3;canal++){
                auto l=[&](int di){return float(pixelsVue[(o+di)*3+canal]);};
                float valeur=(1-tx)*((1-ty)*l(0)+ty*l(w))+tx*((1-ty)*l(1)+ty*l(w+1));
                auto& dest=atlas[i*3+canal];
                dest=uint8_t(round(dest+confiance*(valeur-dest)));
            }
            if(confiance>.65f)visibles[i]=1;
            ++vus;
        });
    }
    return vus;
}


// Projection dans la pose de référence. La profondeur linéaire en millimètres
// permet de rejeter les détails de l'autre côté d'un objet. Le jour, on retire
// les flammes et les lucioles avant le test de profondeur, comme dans le jeu.
extern "C" int details(uint16_t *zAtlas,const V *t,int total,int proche,const uint8_t *classe,
                       const Cam *camera,int w,int h,int ligne,int lieu,int jour){
    if(w<1 || h<1 || w>N || ligne<0 || h>N-ligne || total%3 || proche>total)return -1;
    vector<float> z(w*h,1e6f);
    const auto &cam=*camera;
    int count=0;
    for(int k=0;k<total;k+=3){
        const auto id=classe[k/3];
        if(jour && (id==61 || id==63))continue;
        auto a=proj(t[k],cam,w,h),b=proj(t[k+1],cam,w,h),c=proj(t[k+2],cam,w,h);
        if(min({a.depth,b.depth,c.depth})<=.025f)continue;
        V v=t[k];
        bool sujet=k<proche;
        // Corps, vêtements et accessoires du sol. Le tapis garde son propre dépliage.
        bool garder=sujet?(v.v>878.f/N || (v.u>1598.f/N && v.v>.064f)):
            (v.u>1050.f/N || v.v>1410.f/N);
        if(ligne && !sujet)garder=false;
        if(id!=0)garder=false;
        if(lieu)garder=sujet ? id!=4 : !ligne && id!=60 && id!=61 && id!=63 && id!=71;
        pixels(a.xy,b.xy,c.xy,w,h,[&](int i,float p,float q,float r){
            float d=1/(p/a.depth+q/b.depth+r/c.depth);
            if(d>=z[i])return;
            z[i]=d;
            zAtlas[(ligne+i/w)*N+i%w]=garder ? uint16_t(clamp(round(d*1000.f),1.f,65534.f)):0;
        });
    }
    for(int i=0;i<w*h;++i)if(zAtlas[(ligne+i/w)*N+i%w])++count;
    return count;
}

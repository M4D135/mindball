#include "TranseConte.hpp"
#include <cassert>
#include <cstdio>

int main(){
    struct Sommet {scene::V p,n;};
    for(bool rond:{false,true}){
    const auto mesh=transeconte::maillage<Sommet>(rond);
    assert(!mesh.empty()&&mesh.size()%3==0);
    float minZ=0.f,maxZ=0.f;
    for(size_t i=0;i<mesh.size();i+=3){
        const auto a=mesh[i].p,b=mesh[i+1].p,c=mesh[i+2].p;
        // Vérifier chaque triangle, pas simplement ses sommets. La borne
        // normalisée laisse également une marge autour des vrais biseaux.
        for(int u=0;u<=8;++u)for(int v=0;v<=8-u;++v){
            const float x=(a.x*u+b.x*v+c.x*(8-u-v))/8.f;
            const float y=(a.y*u+b.y*v+c.y*(8-u-v))/8.f;
            assert((rond?std::hypot(x,y):std::max(std::abs(x),std::abs(y)))>=1.095f);
        }
        minZ=std::min(minZ,a.z);maxZ=std::max(maxZ,a.z);
    }
    assert(maxZ-minZ>1.0f);
    printf("CONTE : %zu triangles éloignés de l'ouverture et %g unités de profondeur.\n",
           mesh.size()/3,(maxZ-minZ)*30.f);
    }
    scene::PorteActive porte{0,450.f,300.f,180.f,{}};
    FRicocheyHoleData ouverture;
    ouverture.Width=390.f;ouverture.Height=260.f;
    ouverture.X=20.f;ouverture.Y=16.f;ouverture.Rotation=22.f;
    porte.trous.Add(ouverture);
    scene::Dessin objet{};
    objet.pose.centre.z=1000.f;
    objet.pose.teinte.w=1.f;
    scene::Camera vue{};
    assert(transeconte::montage(objet,porte,vue,0.f).teinte.w==0.f);
    const auto forme=transeconte::montage(objet,porte,vue,1.f);
    assert(forme.teinte.w>.75f&&forme.centre.x==20.f&&forme.centre.y==16.f);
    assert(forme.taille.x>195.f&&forme.taille.y>130.f);
    porte.trous.Add(ouverture);
    assert(transeconte::montage(objet,porte,vue,1.f).teinte.w==0.f);
}

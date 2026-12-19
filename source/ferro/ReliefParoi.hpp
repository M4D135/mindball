#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace reliefparoi {
// La grille est commune aux hôtes. Ses coordonnées sont (transversal, Z)
// normalisées dans [-.5,.5]. Le calcul de relief est dans le vertex shader.
inline constexpr int travers=16, longueur=144;
inline constexpr float profondeurMax=68.f;
inline float portee(float phase){
    return 2030.f*std::clamp(phase-.001f,0.f,1.f)+414.f;
}
struct Intervalle{float debut,fin;};
inline Intervalle patch(float milieu,float longueur,float source,float phase){
    const float r=portee(phase);
    return {std::max(milieu-longueur*.5f,source-r),std::min(milieu+longueur*.5f,source+r)};
}
template<class Sommet>
std::vector<Sommet> maillage(){
    std::vector<Sommet> m;
    m.reserve(travers*longueur*6);
    auto ajouter=[&](int i,int j){
        m.push_back({{float(i)/travers-.5f,float(j)/longueur-.5f,0.f,0.f},{0.f,0.f,1.f,0.f}});
    };
    for(int j=0;j<longueur;++j)for(int i=0;i<travers;++i){
        ajouter(i,j);ajouter(i+1,j);ajouter(i+1,j+1);
        ajouter(i,j);ajouter(i+1,j+1);ajouter(i,j+1);
    }
    return m;
}
template<class V>
int face(const V& centre,const V& taille,const V& demi,const V& onde){
    if(onde.w<=0.f||taille.z<=180.f||std::abs(centre.z-onde.z)>taille.z*.5f+portee(onde.w))return 0;
    // Les vitrages de serre et leur fond en retrait restent rigides.
    if(taille.x<=5.f&&std::abs(std::abs(centre.x)-demi.x)<=4.f)return centre.x<0.f?-1:1;
    if(taille.y<=5.f&&centre.y<0.f&&std::abs(std::abs(centre.y)-demi.y)<=4.f)return -2;
    return 0;
}
// Miroir CPU de la partie scalaire du shader (amplitude et pentes).
struct Profil{float profondeur=0,radiale=0,transversale=0,longitudinale=0;};
inline float doux(float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);}
inline float pente(float t){return t<=0||t>=1?0.f:6*t*(1-t);}
inline Profil profil(float distance,float age,float bord,float joint){
    if(age<=0||age>=1||bord<=0||joint<=0)return {};
    const float r=distance-2030.f*age,d=std::abs(r);
    const float t=(d-96.f)/306.f;
    if(t>=1)return {};
    const float b=bord/46.f,j=joint/52.f,w=doux(b),u=doux(j);
    const float temps=doux(age/.065f)*(1.f-doux((age-.56f)/.44f));
    const float phase=r*.0175f;
    const float onde=.52f+.48f*std::cos(phase);
    const float enveloppe=1.f-doux(t);
    const float amplitude=profondeurMax*temps;
    return {amplitude*w*u*enveloppe*onde,
        amplitude*w*u*(-pente(t)*(r<0?-1.f:1.f)/306.f*onde-enveloppe*.48f*.0175f*std::sin(phase)),
        amplitude*pente(b)/46.f*u*enveloppe*onde,
        amplitude*w*pente(j)/52.f*enveloppe*onde};
}
}

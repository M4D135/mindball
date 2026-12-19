#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace reliefparoi {
// La grille est commune aux hôtes. Ses coordonnées sont (transversal, Z)
// normalisées dans [-.5,.5]. Le calcul de relief est dans le vertex shader.
inline constexpr int travers=16, longueur=144;
inline constexpr float profondeurMax=68.f, vitesse=2030.f;
inline constexpr float entree=58.f, train=295.f;
inline float rayon(float age){return vitesse*std::clamp(age,0.f,1.f);}
inline float portee(float phase){
    return rayon(phase-.001f)+52.f; // marge du joint, jamais utilisée pour avancer la crête
}
struct Intervalle{float debut,fin;};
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
Intervalle zone(const V& centre,const V& taille,int face,const V& onde){
    const bool cote=std::abs(face)==1;
    const float signe=face<0?-1.f:1.f;
    const float plane=cote?centre.x-signe*.5f*taille.x:centre.y-signe*.5f*taille.y;
    const float normal=plane-(cote?onde.x:onde.y);
    const float largeur=(cote?taille.y:taille.x)*.5f;
    const float travers=std::max(0.f,std::abs(cote?onde.y-centre.y:onde.x-centre.x)-largeur);
    const float r=portee(onde.w);
    const float z2=r*r-normal*normal-travers*travers;
    if(z2<=0.f)return {};
    const float dz=std::sqrt(z2);
    return {std::max(centre.z-taille.z*.5f,onde.z-dz),
            std::min(centre.z+taille.z*.5f,onde.z+dz)};
}
template<class V>
int face(const V& centre,const V& taille,const V& demi,const V& onde){
    if(onde.w<=0.f||taille.z<=180.f)return 0;
    int f=0;
    // Les vitrages de serre et leur fond en retrait restent rigides.
    if(taille.x<=5.f&&std::abs(std::abs(centre.x)-demi.x)<=4.f)f=centre.x<0.f?-1:1;
    else if(taille.y<=5.f&&std::abs(std::abs(centre.y)-demi.y)<=4.f)f=centre.y<0.f?-2:2;
    if(!f)return 0;
    const auto portion=zone(centre,taille,f,onde);
    return portion.fin>portion.debut?f:0;
}
// Miroir CPU de la partie scalaire du shader (amplitude et pentes).
struct Profil{float profondeur=0,radiale=0,transversale=0,longitudinale=0;};
inline float doux(float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);}
inline float pente(float t){return t<=0||t>=1?0.f:6*t*(1-t);}
inline Profil profil(float distance,float age,float bord,float joint){
    if(age<=0||age>=1||bord<=0||joint<=0)return {};
    // Front causal : aucun point à l'extérieur du rayon ne bouge.
    const float retard=rayon(age)-distance;
    if(retard<=0.f||retard>=train)return {};
    const float avance=retard/entree, sortie=(retard-88.f)/(train-88.f);
    const float debut=doux(avance), fin=1.f-doux(sortie);
    const float b=bord/46.f,j=joint/52.f,w=doux(b),u=doux(j);
    const float temps=doux(age/.035f)*(1.f-doux((age-.62f)/.38f));
    const float phase=(retard-58.f)*.021f;
    const float bosse=.55f+.45f*std::cos(phase), enveloppe=debut*fin;
    const float amplitude=profondeurMax*temps;
    const float penteRadiale=-(pente(avance)/entree*fin-debut*pente(sortie)/(train-88.f))*bosse
        +enveloppe*.45f*.021f*std::sin(phase);
    return {amplitude*w*u*enveloppe*bosse, amplitude*w*u*penteRadiale,
        amplitude*pente(b)/46.f*u*enveloppe*bosse,
        amplitude*w*pente(j)/52.f*enveloppe*bosse};
}
}

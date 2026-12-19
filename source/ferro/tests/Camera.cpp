#include "Scene.hpp"
#include <cassert>
#include <cstdio>

int main(){
    Partie jeu;
    assert(jeu.demarrer(ERicocheyRunMode::Episode1,0,1));
    jeu.fenetre(1100,690);
    scene::Scene a,b;
    a.construire(jeu,1100,690,false,false);
    for(int i=0;i<120;++i)jeu.pas(jeu.pilote());
    b.construire(jeu,1100,690,false,false);
    assert(jeu.etat().Stage==0);
    const auto avance=b.vue.monde.z-a.vue.monde.z;
    assert(avance>30);
    int statiques=0;
    for(const auto& pose:a.objets){
        const auto mat=int(pose.pose.centre.w);
        if(mat!=scene::Sol&&mat!=scene::Paroi&&mat!=scene::Ligne)continue;
        bool retrouve=false;
        for(const auto& autre:b.objets)if(autre.secteur==pose.secteur&&autre.pose.centre.w==mat&&
            autre.pose.centre.x==pose.pose.centre.x&&autre.pose.centre.y==pose.pose.centre.y&&
            autre.pose.centre.z==pose.pose.centre.z&&autre.pose.taille.z==pose.pose.taille.z&&
            autre.pose.taille.w==pose.pose.taille.w){retrouve=true;break;}
        assert(retrouve);
        ++statiques;
    }
    assert(statiques>=8);
    const auto proj=[](const scene::Camera& c,float x,float z){
        return x*c.projection.z/(c.monde.y*c.projection.x/c.projection.y)/
            (z-c.monde.z+c.projection.z);
    };
    assert(proj(b.vue,100,1500)>proj(a.vue,100,1500));
    // La phase d’une marque de paroi est relative à la tranche. L’objet
    // suivant conserve donc sa matière lorsqu’il devient l’objet courant.
    const float span=jeu.stage().Span;
    for(const auto& objet:b.objets)if(objet.secteur==1&&objet.pose.centre.w==float(scene::Paroi)){
        assert(objet.pose.taille.w==span);
        assert(objet.pose.centre.z-objet.pose.taille.w>0);
    }
    std::printf("Caméra +%.2f ; %d éléments de tunnel inchangés ; repère fixe grossi par la perspective.\n",avance,statiques);
}

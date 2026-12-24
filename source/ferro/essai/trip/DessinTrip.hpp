// Ce que l'essai « Ricochey Trip » ajoute à la scène du jeu, avec les formes et
// les matières existantes : les deux objets qui viennent à la vitre, et les
// vitres jumelles de Prisme. Appelé après scene::Scene::construire.
#pragma once
#include "Scene.hpp"
#include "ImageTrip.hpp"
#include <array>

namespace jeutrip {
inline void dessiner(scene::Scene& sc,const Partie& jeu){
    using namespace scene;
    if(!jeu.enTrip())return;
    const auto& t=jeu.jeuTrip();
    const auto& e=jeu.etat();
    const float span=jeu.stage().Span;
    const auto secteur=[&](float z){return jeu.suivant()&&z>=span?1:0;};
    for(const auto& o:t.objets){
        if(o.genre==trip::Genre::Aucun||o.z<sc.vue.oeil.z+40.f)continue;
        // Il arrive de loin : il grandit en une demi-seconde, sans surgir.
        // Manqué, il s'efface juste derrière la vitre, avant d'atteindre l'œil.
        const float derriere=std::clamp(1.f-(float(e.Travel)-o.z)/240.f,0.f,1.f);
        const float u=std::clamp(o.age/.5f,0.f,1.f),k=u*u*(3.f-2.f*u)*derriere*derriere;
        if(k<=.01f)continue;
        if(o.genre==trip::Genre::Enfer){
            // La même gélule, noire, avec un coeur rouge sombre qui bat (Jeu.metal, matière 7, w = 1).
            auto& p=sc.poser(Capsule,Bonus,{o.x,o.y,o.z},{118.f*k,114.f*k,118.f*k},{.010f,.007f,.009f,1},secteur(o.z));
            p.angles={16.f,-jeu.temps()*42.f,-22.f};
            p.matiere={1.f,float(ERicocheyPowerUpKind::Ganja),1.f,1.f};
        }else if(o.genre==trip::Genre::Dub){
            // La capsule verte Ganja du jeu, en plus grand.
            auto& p=sc.poser(Capsule,Bonus,{o.x,o.y,o.z},{112.f*k,110.f*k,112.f*k},{.43f,.98f,.30f,1},secteur(o.z));
            p.angles={18.f,-jeu.temps()*75.f,25.f};
            p.matiere={1.f,float(ERicocheyPowerUpKind::Ganja),1.f,0.f};
        }else{
            // Le cristal taillé du jeu : un prisme de verre qui tourne, dont la
            // teinte parcourt lentement le spectre.
            const float h=jeu.temps()*.13f;
            const auto c=FLinearColor::MakeFromHSV8(uint8((h-std::floor(h))*255.f),uint8(168),uint8(255));
            auto& p=sc.poser(LootCristal,Bonus,{o.x,o.y,o.z},{104.f*k,132.f*k,104.f*k},
                {.10f+.80f*c.R,.10f+.80f*c.G,.10f+.80f*c.B,1},secteur(o.z));
            p.angles={14.f,-jeu.temps()*96.f,9.f};
            p.matiere={0.f,float(ERicocheyPowerUpKind::Multi),5.f,0.f};
        }
    }
    // Les obstacles disent leur forme au nuanceur (Murs.metal) ; ceux qui cassent partent en morceaux.
    for(auto& o:sc.objets)if(int(o.pose.centre.w)==Obstacle){
        if(o.forme==Brique)o.forme=Bloc; // la brique du jeu porte des rainures qui n'ont pas de sens ici
        const float g=o.pose.taille.x*.137f+o.pose.taille.y*.311f+o.pose.taille.z*.071f;
        o.pose.ouvertures[0].cadre={float(o.forme),g-std::floor(g),0,0};
    }
    for(const auto& m:t.eclats){
        if(m.reste<=0.f||m.z<sc.vue.oeil.z+30.f)continue;
        const float u=std::clamp(m.reste/(.55f*kVieEclat),0.f,1.f);
        const float loin=std::clamp((m.z-sc.vue.oeil.z-kEclatPres)/(kEclatLoin-kEclatPres),0.f,1.f);
        const float k=m.taille*u*(2.f-u)*(1.f-(1.f-kEclatReste)*t.allure*(1.f-loin));
        constexpr Forme formes[]{Pyramide,Bloc,Bille};
        auto& p=sc.poser(formes[m.forme],Obstacle,{m.x,m.y,m.z},{k,k*1.2f,k*.8f},{1,1,1,1},secteur(m.z));
        const float a=m.tour*(kVieEclat-m.reste);
        p.angles={a,a*.7f+20.f,a*.4f,1.f};
        const float g=m.taille*.173f+m.vx*.0131f;
        p.ouvertures[0].cadre={float(formes[m.forme]),g-std::floor(g),1,0};
    }
    // Le voile, là où la boule fait demi-tour.
    if(t.voile.presence>.002f)
        sc.poser(Bloc,RideauTrip,{0,0,t.voile.z},{2.f*sc.vue.monde.x,2.f*sc.vue.monde.y,.5f},{1,1,1,.5f},secteur(t.voile.z));
    // Dans la nuit d'Enfer le verre de la vitre ne luit plus : il cacherait ce qui vient.
    // Son cadre reste clair.
    if(const float k=trip::courant().nuit;k>.001f)
        for(auto& o:sc.objets)if(int(o.pose.centre.w)==Verre)o.pose.teinte.w*=1.f-.82f*k;
    // La vitre qui file pâlit (jeutrip::kVitreVive).
    if(t.vive>.001f){
        const auto& reste=enConfort()?kViveConfort:kVive;
        const auto part=[&](float r){return 1.f-(1.f-r)*t.vive;};
        for(auto& o:sc.objets){
            const int m=int(o.pose.centre.w);
            if(m==Verre)o.pose.teinte.w*=part(reste.verre);
            else if(m==Cadre){
                const float k=part(reste.cadre);
                o.pose.teinte.x*=k;o.pose.teinte.y*=k;o.pose.teinte.z*=k;
                o.pose.teinte.w*=part(reste.matiere);
            }
        }
    }
    // La boule manquée file derrière la vitre : la même bille chromée.
    if(t.fantome.reste>0.f&&t.fantome.z>sc.vue.oeil.z+30.f){
        constexpr float r=FRicocheyOriginalArtSpec::BallGameplayRadius;
        sc.poser(Bille,Chrome,{t.fantome.x,t.fantome.y,t.fantome.z},{2*r,2*r,2*r},{1,1,1,1},0);
    }
    // Vitres jumelles : la même forme que la vraie, mais plus légères, pour qu'on sache
    // toujours laquelle on tient et que la boule ne s'efface jamais derrière elles :
    // un liseré deux fois plus fin et plus pâle, un verre presque invisible. (Contrôle :
    // quatre vitres pleines de 250 cm superposées effaçaient la boule dès le niveau 3.)
    // Elles viennent et s'en vont vite (jeutrip::kFonduJumelle) : légères, elles ne
    // changent plus la lumière de l'image, et l'on ne voit jamais une vitre qui ne renvoie pas.
    const float a0=jeu.demiRaquette(),b0=FRicocheyOriginalArtSpec::PaddleStroke*kLisereJumelle;
    constexpr float d=FRicocheyOriginalArtSpec::PaddleDepth;
    const float w=sc.vue.monde.x,h=sc.vue.monde.y,z=float(e.Travel)+d;
    for(int i=1;i<4;++i){
        const float f=t.jumelles[i-1];
        if(f<=.02f)continue;
        const float u=f*f*(3.f-2.f*f),a=a0*(.80f+.20f*u),b=b0*u;
        const auto q=jeu.vitreJumelleTrip(i);
        const float x=float(q.X)*std::max(40.f,w-a0),y=-float(q.Y)*std::max(40.f,h-a0);
        V c=sc.reflet.glow;
        const float clarte=kClarteJumelle*(1.f-(1.f-kJumelleVive)*t.vive);
        c.x*=clarte;c.y*=clarte;c.z*=clarte;
        c.w=(enConfort()?kJumelleConfort:1.f)*(1.f-(1.f-kJumelleViveOpaque)*t.vive);
        for(float signe:{-1.f,1.f}){
            sc.poser(Bloc,Cadre,{x+signe*(a-b/2),y,z},{b,a*2,d},c);
            sc.poser(Bloc,Cadre,{x,y+signe*(a-b/2),z},{a*2,b,d},c);
        }
        c.w=FRicocheyOriginalArtSpec::PaddleGlassOpacity*kVerreJumelle*u;
        sc.poser(Bloc,Verre,{x,y,z},{(a-b)*2,(a-b)*2,d},c);
    }
    // Au sommet on ne joue plus : la vitre s'efface, puis revient avant la boule.
    const float reste=imagetrip::resteVitre(trip::courant());
    // Lancée, son cadre garde sa couleur mais ne s'écarte plus de la lumière de ce qu'il recouvre (Jeu.metal, cadreVif).
    const float lancee=std::clamp((t.vive-kLancee)/(1.f-kLancee),0.f,1.f),retenue=lancee*lancee*(3.f-2.f*lancee);
    for(auto& o:sc.objets){
        const int m=int(o.pose.centre.w);
        if(m!=Cadre&&m!=Verre)continue;
        o.pose.teinte.w*=reste;
        if(m==Cadre&&retenue>0.f){o.pose.matiere={retenue,kEcartVif,0,0};o.pose.teinte.w=std::min(o.pose.teinte.w,.9999f);}
        // Les montants s'arrêtent aux traverses : translucides, ils se verraient deux fois aux coins.
        if(m==Cadre&&o.pose.teinte.w<1.f&&o.pose.taille.y>o.pose.taille.x)o.pose.taille.y-=2.f*o.pose.taille.x;
    }
}
}

namespace imagetrip {
// Les deux prochaines cloisons devant l'œil, pour les nuanceurs : ouverture telle que dessinée.
// jeu : ce que dit le bord de l'ouverture de la cloison qui arrête le joueur (jeutrip::reperer).
inline void cloisons(Tampon& t,const scene::Scene& sc,const jeutrip::Etat& jeu){
    t.rideau[0]=jeu.voile.z;t.rideau[1]=jeu.voile.presence;t.rideau[2]=jeu.voile.age;t.rideau[3]=float(jeu.voile.chocs%64);
    t.choc[0]=jeu.voile.x;t.choc[1]=jeu.voile.y;t.choc[2]=jeu.allure;
    int m=0;
    for(const auto& o:sc.objets){
        const auto& p=o.pose;
        if(int(p.centre.w)!=scene::Obstacle||p.ouvertures[0].cadre.z>.5f||m>=12||p.centre.z<sc.vue.oeil.z||p.centre.z>sc.vue.oeil.z+2600.f)continue;
        const float a=std::abs(p.angles.z)*PI/180.f,ca=std::cos(a),sa=std::sin(a),x=.5f*p.taille.x,y=.5f*p.taille.y;
        float* c=t.solides[m][0];float* d=t.solides[m][1];
        c[0]=p.centre.x;c[1]=p.centre.y;c[2]=p.centre.z;
        d[0]=x*ca+y*sa+4.f;d[1]=y*ca+x*sa+4.f;d[2]=.5f*p.taille.z+4.f;++m;
    }
    t.choc[3]=float(m);
    int n=0;
    std::array<const scene::Dessin*,2> proches{};
    for(const auto& o:sc.objets){
        if(o.porte<0||o.pose.centre.z<sc.vue.oeil.z)continue;
        if(n<2)proches[n++]=&o;
        else for(auto*& p:proches)if(o.pose.centre.z<p->pose.centre.z){p=&o;break;}
    }
    if(n==2&&proches[1]->pose.centre.z<proches[0]->pose.centre.z)std::swap(proches[0],proches[1]);
    for(int i=0;i<n;++i){
        const auto& p=proches[i]->pose;const auto& g=sc.portes[proches[i]->porte];
        if(g.trous.Num()==0)continue;
        const auto& h=g.trous[0];
        const bool rond=h.Shape=="round",losange=h.Shape=="losange"||h.Shape=="diamond";
        t.cloison[i][0]=h.X;t.cloison[i][1]=h.Y;t.cloison[i][2]=p.centre.z;t.cloison[i][3]=losange?2.f:rond?1.f:0.f;
        t.baie[i][0]=.5f*h.Width;t.baie[i][1]=.5f*h.Height;t.baie[i][2]=g.epaisseur;
        if(std::abs(p.centre.z-jeu.appelZ)<20.f){
            const auto lisse=[](float k){return k*k*(3.f-2.f*k);};
            const float signe=i==0?1.f:-1.f; // le signe dit laquelle des deux
            t.feu[1]=signe*lisse(jeu.appel);
            t.feu[2]=signe*lisse(jeu.appelBoule);
            t.feu[3]=t.u.confort>.5f?0.f:signe*jeutrip::eclatPassage(jeu); // Confort : il s'éteint, sans éclat
        }
    }
}
}

// Ce que l'essai « Trip » ajoute à la scène du jeu, avec les formes et
// les matières existantes : les deux objets qui viennent à la vitre, et les
// vitres jumelles de Prisme. Appelé après scene::Scene::construire.
#pragma once
#include "Scene.hpp"
#include "OptiqueVirage.hpp"
#include "ImageTrip.hpp"
#include "Objets.hpp"
#include <array>

namespace jeutrip {
// Les montants poussent vers l’extérieur. Le verre, la position du
// joueur et la surface de collision restent rigoureusement immobiles.
inline void accorderCadre(scene::Scene& sc,float basses,float phase,bool actif){
    const float b=actif?std::clamp(basses,0.f,1.f):0.f;
    if(b<=0.f)return; // au repos et en Confort, la vitre originale est intacte
    const float d=b*(1.52f+.44f*std::cos(phase*18.849556f));
    // Les jumelles et les anneaux lumineux utilisent la même matière
    // que le cadre. Seuls les quatre rails de la vitre principale vibrent.
    const auto verre=std::find_if(sc.objets.begin(),sc.objets.end(),[](const auto& o){
        return int(o.pose.centre.w)==scene::Verre;
    });
    if(verre-sc.objets.begin()<4||verre==sc.objets.end())return;
    for(auto i=verre-4;i!=verre;++i){
        auto& p=i->pose;
        if(int(p.centre.w)!=scene::Cadre||i->forme!=scene::Bloc)continue;
        const bool debout=p.taille.y>p.taille.x;
        float& axe=debout?p.centre.x:p.centre.y;
        const float vitre=debout?sc.reflet.raquette.x:sc.reflet.raquette.y;
        axe+=std::copysign(.5f*d,axe-vitre);
        p.taille.x+=debout?d:2.f*d;
        p.taille.y+=debout?2.f*d:d;
        // Même teinte sur les deux cartes. La surface mélange 16 % de blanc.
        const float pulse=b*b/.84f;
        p.teinte.x+=.055f*pulse;p.teinte.y+=.14f*pulse;p.teinte.z+=.18f*pulse;
    }
}
inline void dessiner(scene::Scene& sc,const Partie& jeu){
    using namespace scene;
    if(!jeu.enTrip())return;
    const auto& t=jeu.jeuTrip();
    const auto& e=jeu.etat();
    const float span=jeu.stage().Span;
    const auto secteur=[&](float z){return jeu.suivant()&&z>=span?1:0;};
    ob_poserTous(sc,jeu);
    // Les obstacles disent leur forme au nuanceur (Murs.metal) ; ceux qui cassent partent en morceaux.
    for(auto& o:sc.objets)if(int(o.pose.centre.w)==Obstacle){
        if(o.forme==Brique)o.forme=Bloc; // la brique du jeu porte des rainures qui n'ont pas de sens ici
        const float g=o.pose.taille.x*.137f+o.pose.taille.y*.311f+o.pose.taille.z*.071f;
        o.pose.ouvertures[0].cadre={float(o.forme),g-std::floor(g),0,0};
    }
    for(const auto& m:t.eclats){
        if(m.reste<=0.f)continue;
        const float k=trip_taille_eclat(m,m.z-sc.vue.oeil.z,t.allure,enConfort());
        if(k<=0.f)continue;
        // Lamelles et pointes mates. La bille en jeu garde seule sa silhouette ronde.
        const Forme forme=m.forme==1?Bloc:Pyramide;
        const float largeur=m.forme==2?.29f:.48f;
        auto& p=sc.poser(forme,Obstacle,{m.x,m.y,m.z},{k*largeur,k,k*.22f},{1,1,1,1},secteur(m.z));
        const float a=m.tour*(kVieEclat-m.reste);
        p.angles={a,a*.7f+20.f,a*.4f,1.f};
        const float g=m.taille*.173f+m.vx*.0131f;
        p.ouvertures[0].cadre={float(forme),g-std::floor(g),1,0};
    }
    // Dans la nuit d'Enfer le verre de la vitre ne luit plus : il cacherait ce qui vient.
    // Son cadre reste clair.
    if(const float k=trip::courant().nuit;k>.001f)
        for(auto& o:sc.objets)if(int(o.pose.centre.w)==Verre)o.pose.teinte.w*=1.f-.82f*k;
    // La vitre qui file pâlit (effets.rs).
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
    // Elles viennent et s'en vont vite (effets.rs) : légères, elles ne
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
    // Au sommet on ne joue plus : la vitre s'efface, puis revient dès que le choix du trip suivant paraît.
    const auto& tr=trip::courant();
    const float reste=imagetrip::resteVitre(tr);
    // Lancée, son cadre garde sa couleur mais ne s'écarte plus de la lumière de ce qu'il recouvre (Jeu.metal, cadreVif).
    const float lancee=std::clamp((t.vive-kLancee)/(1.f-kLancee),0.f,1.f),retenue=lancee*lancee*(3.f-2.f*lancee);
    // Les seize intensités occupent les deux découpes inutilisées du chrome.
    // Les effets instantanés suivent les billes en jeu ou le ramassage.
    const auto& aventure=t.aventure;
    const bool pluie=aventure.message.sorte==Aventure::Trouve&&aventure.message.quoi==bonus::Pluie;
    const auto parure=bonus::trip_bonus_parure(aventure.bonus,!e.ExtraBalls.IsEmpty(),
                                                aventure.reglages.feu,pluie,aventure.message.age);
    const auto& forces=parure.forces;
    const float intensite=aventure.alliage.intensite(aventure.bonus);
    const V motif={float(aventure.alliage.objet),float(aventure.alliage.indice),
                   intensite<0.f?-1.f:1.f,std::abs(intensite)};
    const float force=parure.maximum;
    // Le profilé reste accordé au pouvoir le plus visible après les quatre
    // secondes de la gravure. La vitesse ou la transparence ne l'éteint pas.
    V fibre=motif;
    const int dominant=int(std::max_element(forces.begin(),forces.end())-forces.begin());
    if(fibre.w<=0.f&&force>0.f)
        fibre={float(dominant),0.f,bonus::kFichesLoots[dominant].malus?-1.f:1.f,force*.62f};
    const auto quatre=[&](int i){return V{forces[i],forces[i+1],forces[i+2],forces[i+3]};};
    const auto nombre=sc.objets.size();
    for(size_t i=0;i<nombre;++i){
        auto& o=sc.objets[i];
        const int m=int(o.pose.centre.w);
        if(m==Chrome&&(force>0.f||motif.w>0.f)){
            // Les 16 poids occupent les ouvertures. La matière du noyau
            // porte la sculpture, celle des montants reste au garde-fou.
            o.pose.matiere=motif;
            auto& p=o.pose;
            p.ouvertures[0]={quatre(0),quatre(4)};
            p.ouvertures[1]={quatre(8),quatre(12)};
            // Le noyau conserve le gabarit du labyrinthe. L'armure compte
            // pour les contacts en arène, avec le même fondu que le bonus.
            const float diametre=p.taille.x*(motif.w>0.f?aventure.reglages.boule:parure.diametre);
            p.taille.x=p.taille.y=p.taille.z=diametre;
            if(force>0.f&&p.centre.z>=e.Travel&&!t.abri){
                auto coque=o;
                const float d=diametre*1.62f;
                coque.pose.centre.w=CouronneTrip;
                coque.pose.taille={d,d,d,0};
                coque.pose.teinte={force,0,0,.99f};
                sc.objets.push_back(coque);
            }
            continue;
        }
        if(m!=Cadre&&m!=Verre)continue;
        o.pose.ouvertures[1].rotation.w=1.f;
        o.pose.ouvertures[1].cadre=fibre;
        o.pose.teinte.w*=reste;
        if(m==Cadre&&retenue>0.f){o.pose.matiere={retenue,kEcartVif,0,0};o.pose.teinte.w=std::min(o.pose.teinte.w,.9999f);}
        // Les montants s'arrêtent aux traverses : translucides, ils se verraient deux fois aux coins.
        if(m==Cadre&&o.pose.teinte.w<1.f&&o.pose.taille.y>o.pose.taille.x)o.pose.taille.y-=2.f*o.pose.taille.x;
    }
    // Les anneaux de lumière : posés après la boucle du cadre pour garder leur pleine lumière.
    constexpr int kSegments=32,kFondSegments=24;
    constexpr float da=2.f*PI/float(kSegments),daFond=2.f*PI/float(kFondSegments);
    const bool confort=enConfort();
    const float tps=jeu.temps();
    const auto sonAnneau=tr.genre==trip::Genre::Dub&&!confort?son::phaseMusicale():son::PhaseMusicale{};
    const float basse=sonAnneau.audible?std::clamp(sonAnneau.basses,0.f,1.f):0.f;
    const float tour=confort?0.f:tr.genre==trip::Genre::Prisme?tps*.20f:tr.genre==trip::Genre::Enfer?0.f:tps*.11f;
    const float tourFond=confort?0.f:tr.genre==trip::Genre::Prisme?-tps*.16f:-tps*.09f;
    const auto briser=[](int i,int sel){
        std::uint32_t g=std::uint32_t(i*747796405u+sel*2891336453u+19u);
        g^=g>>16;g*=2246822519u;g^=g>>13;
        return float(g&65535u)/65535.f;
    };
    for(const auto& a:t.anneaux){
        if(!a.la||a.z<sc.vue.oeil.z+40.f)continue;
        const float entree=std::clamp(a.age/.4f,0.f,1.f),ke=entree*entree*(3.f-2.f*entree);
        const float derriere=std::clamp(1.f-(float(e.Travel)-a.z)/240.f,0.f,1.f);
        float prisU=0.f,ouvre=1.f,sortie=1.f;
        if(a.pris>=0.f){
            prisU=std::clamp(a.pris/kAnneauPart,0.f,1.f);
            const float us=prisU*prisU*(3.f-2.f*prisU);
            ouvre=1.f+(confort?.18f:1.6f)*us;sortie=1.f-us;
        }
        const float alpha=ke*sortie*derriere*derriere;
        if(alpha<=.01f)continue;
        const bool eclat=a.pris>=0.f&&!confort;
        const float respire=tr.genre==trip::Genre::Dub&&!confort?1.f+.16f*basse:1.f;
        const float R=kRayonAnneau*(tr.genre==trip::Genre::Dub&&!confort?1.f+.03f*basse:1.f)*ouvre;
        const float baseLen=2.f*kRayonAnneau*std::tan(da*.5f)+3.f;
        const int slot=secteur(a.z);
        for(int i=0;i<kSegments;++i){
            const float h1=briser(i,1),h2=briser(i,2),h3=briser(i,3);
            const float disperse=eclat?prisU*(180.f+240.f*h1):0.f;
            float ang=float(i)*da+tour;
            float rx=0.f,dz=0.f;
            if(tr.genre==trip::Genre::Enfer&&!confort){
                rx=2.4f*std::sin(tps*19.f+h1*40.f);
                dz=2.f*std::cos(tps*23.f+h2*40.f);
                ang+=.035f*std::sin(tps*17.f+h3*40.f);
            }
            const float ri=R+disperse+rx+(tr.genre==trip::Genre::Enfer?(h1-.5f)*14.f:0.f);
            const float px=a.x+ri*std::cos(ang),py=a.y+ri*std::sin(ang);
            const float pz=a.z+dz+(eclat?prisU*(h2-.5f)*260.f:0.f);
            const float angDeg=ang*180.f/PI+90.f;
            const float vrille=eclat?prisU*(h3-.5f)*320.f:0.f;
            if(tr.genre==trip::Genre::Prisme){
                float h=float(i)/float(kSegments)+tour*.65f;h-=std::floor(h);
                const auto c=FLinearColor::MakeFromHSV8(uint8(h*255.f),uint8(255),uint8(250));
                const bool dent=i%2==0;
                const float ep=dent?26.f:22.f,prof=dent?22.f:16.f;
                auto& p=sc.poser(Bloc,Cadre,{px,py,pz},{baseLen*(dent?1.08f:1.0f),ep,prof},{c.R,c.G,c.B,alpha},slot);
                p.angles={vrille,vrille*.6f,angDeg+vrille*.4f};
                if(dent){
                    // Facette taillée vers l'intérieur.
                    const float rt=ri-17.f;
                    const auto c2=FLinearColor::MakeFromHSV8(uint8(std::fmod(h+.06f,1.f)*255.f),uint8(255),uint8(255));
                    auto& q=sc.poser(Bloc,Cadre,{a.x+rt*std::cos(ang),a.y+rt*std::sin(ang),pz-2.f},
                        {22.f,22.f,18.f},{c2.R,c2.G,c2.B,alpha},slot);
                    q.angles={vrille,vrille*.5f,angDeg+45.f+vrille};
                }
            }else if(tr.genre==trip::Genre::Dub){
                const V col=i%2==0?V{.98f,.52f,0.f,alpha}:V{.82f,.24f,0.f,alpha};
                auto& p=sc.poser(Bille,Cadre,{px,py,pz},{baseLen*1.20f,25.f*respire,24.f*respire},col,slot);
                p.angles={vrille,0.f,angDeg+vrille*.3f};
            }else if(tr.genre==trip::Genre::Enfer){
                const float m=h2;
                const V col={.34f+.60f*m,.01f+.16f*m*m,0.f,alpha};
                const float ep=18.f+12.f*h3,prof=15.f+10.f*h1,len=baseLen*(.80f+.38f*h2);
                auto& p=sc.poser(Bloc,Cadre,{px,py,pz+(h3-.5f)*10.f},{len,ep,prof},col,slot);
                p.angles={(h1-.5f)*18.f+vrille,(h2-.5f)*14.f,angDeg+(h3-.5f)*16.f+vrille*.5f};
            }else{
                const V col=i%2==0?V{.06f,.34f,.98f,alpha}:V{.40f,.06f,.96f,alpha};
                auto& p=sc.poser(Bloc,Cadre,{px,py,pz},{baseLen*1.04f,24.f,18.f},col,slot);
                p.angles={vrille,vrille*.4f,angDeg+vrille*.4f};
            }
        }
        // Second anneau en retrait : plus fin et un peu plus grand, tournant en sens inverse.
        const float zFond=a.z+30.f;
        const float rFond=(kRayonAnneau+24.f)*(eclat?1.f+2.1f*prisU:confort?1.f+.18f*prisU:1.f+.5f*prisU);
        const float lenFond=2.f*(kRayonAnneau+24.f)*std::tan(daFond*.5f)+2.f;
        const int slotFond=secteur(zFond);
        for(int i=0;i<kFondSegments;++i){
            const float h1=briser(i,7),h2=briser(i,11);
            const float ang=(float(i)+.5f)*daFond+tourFond;
            const float px=a.x+rFond*std::cos(ang),py=a.y+rFond*std::sin(ang);
            const float angDeg=ang*180.f/PI+90.f;
            if(tr.genre==trip::Genre::Prisme){
                float h=float(i)/float(kFondSegments)-tourFond*.5f;h-=std::floor(h);
                const auto c=FLinearColor::MakeFromHSV8(uint8(h*255.f),uint8(255),uint8(165));
                auto& p=sc.poser(Bloc,Cadre,{px,py,zFond},{lenFond*.86f,7.f,10.f},{c.R,c.G,c.B,alpha},slotFond);
                p.angles={0.f,0.f,angDeg};
            }else if(tr.genre==trip::Genre::Dub){
                const V col=i%2==0?V{.52f,.14f,0.f,alpha}:V{.74f,.36f,0.f,alpha};
                auto& p=sc.poser(Bille,Cadre,{px,py,zFond},{lenFond*.78f,9.f*respire,10.f*respire},col,slotFond);
                p.angles={0.f,0.f,angDeg};
            }else if(tr.genre==trip::Genre::Enfer){
                const V col={.24f+.30f*h1,.01f+.06f*h1*h2,0.f,alpha};
                auto& p=sc.poser(Bloc,Cadre,{px,py,zFond+(h2-.5f)*8.f},{lenFond*(.65f+.30f*h1),6.f+4.f*h2,9.f},col,slotFond);
                p.angles={0.f,0.f,angDeg+(h1-.5f)*12.f};
            }else{
                const V col=i%2==0?V{.26f,.04f,.60f,alpha}:V{.04f,.20f,.62f,alpha};
                auto& p=sc.poser(Bloc,Cadre,{px,py,zFond},{lenFond*.84f,7.f,10.f},col,slotFond);
                p.angles={0.f,0.f,angDeg};
            }
        }
    }
}
}

namespace imagetrip {
// Les bras vont d'un mur à l'autre. Réserver toute la largeur et garder
// le corps entre deux faces, même si sa tête passerait dans une baie.
// Les intervalles sont ceux de la scène, y compris le secteur suivant.
struct LimitesChose { float avant,arriere,visible; };
static_assert(sizeof(ObjetLoge)==32 && sizeof(ResultatLoge)==20);
inline ResultatLoge calculerLoge(const scene::Scene& sc,float vitre,float envie){
    // Réutiliser les objets visibles, sans limite au nombre de cloisons.
    thread_local std::vector<ObjetLoge> solides;
    solides.clear();
    for(const auto& o:sc.objets){
        const auto& p=o.pose;
        if(o.porte>=0){
            const auto index=static_cast<size_t>(o.porte);
            if(index>=sc.portes.size())return {};
            const auto& g=sc.portes[index];
            // Une baie dilatée au-delà des murs ne retient plus la Chose.
            bool ouvert=false;
            for(const auto& h:g.trous)
                ouvert|=h.Width>3.f*sc.vue.monde.x&&h.Height>3.f*sc.vue.monde.y;
            // portes::maillage va de -largeur à +largeur et de 0 à epaisseur.
            if(!ouvert)solides.push_back({p.centre.z,{2*g.largeur,2*g.hauteur,g.epaisseur},
                                          {p.angles.x,p.angles.y,p.angles.z},1});
        }else if(int(p.centre.w)==scene::Obstacle){
            solides.push_back({p.centre.z,{p.taille.x,p.taille.y,p.taille.z},
                               {p.angles.x,p.angles.y,p.angles.z},0});
        }
    }
    return trip_loge(solides.data(),solides.size(),vitre,envie);
}
inline LimitesChose placeChose(const scene::Scene& sc,float vitre,float envie){
    const auto l=calculerLoge(sc,vitre,envie);
    return {l.avant,l.arriere,l.visible};
}

inline void placerChose(Tampon& t,const scene::Scene& sc){
    t.loge[2]=0.f;
    if(!(t.u.chose>0.f))return;
    const auto l=calculerLoge(sc,t.vitre[2],t.u.chose);
    if(!l.actif||l.visible<=0.f)return;
    t.loge[0]=l.avant;t.loge[1]=l.arriere;t.loge[2]=l.visible;t.loge[3]=l.pivot;
    // Lancer le rayon dans le repère local du monstre. La profondeur du
    // décor reste celle du tampon Z, dans les mêmes unités que le rayon.
    const float z=t.vitre[2]+l.pivot;
    auto relatif=[&](float d){
        if(optiquevirage::actif(sc.vue,d))return optiquevirage::relatif(sc.vue,0.f,0.f,d);
        return optiquevirage::XYZ{-sc.vue.oeil.x,-sc.vue.oeil.y,d-sc.vue.oeil.z};
    };
    const auto o=relatif(z),u=relatif(z-2.f),v=relatif(z+2.f);
    t.oeilChose[0]=-o.x;t.oeilChose[1]=o.y;t.oeilChose[2]=-o.z;
    t.axeChose[0]=v.x-u.x;t.axeChose[1]=u.y-v.y;t.axeChose[2]=v.z-u.z;
}

// Les deux prochaines cloisons devant l'œil, pour les nuanceurs : ouverture telle que dessinée.
// jeu : ce que dit le bord de l'ouverture de la cloison qui arrête le joueur (jeutrip::reperer).
inline void cloisons(Tampon& t,const scene::Scene& sc,const jeutrip::Etat& jeu){
    placerChose(t,sc);
    t.choc[2]=jeu.allure;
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
        // Un seul repère. La confirmation verte précède la cible suivante.
        const float signe=i==0?1.f:-1.f;
        if(jeu.verrou&&std::abs(p.centre.z-jeu.verrouZ)<1.f&&std::abs(t.feu[3])<.002f){
            const bool dedans=t.boule[3]>0.f&&t.boule[2]>p.centre.z-t.boule[3];
            t.feu[dedans?2:1]=signe*.85f;
        }
        if(std::abs(p.centre.z-jeu.appelZ)<1.f&&jeutrip::eclatPassage(jeu)>.002f){
            t.feu[1]=t.feu[2]=0.f;
            t.feu[3]=signe*jeutrip::eclatPassage(jeu)*(t.u.confort>.5f?.28f:1.f);
        }
    }
}
}

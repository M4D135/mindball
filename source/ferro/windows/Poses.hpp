// Même protocole que Poses.mm. L'heure, le pilote et la section de départ
// sont figés, aucun profil ni périphérique sonore n'intervient dans la photo.
#pragma once
#include "Boucle.hpp"
#include "../essai/trip/tests/MainSimulee.hpp"
#include <cctype>
#include <sstream>

namespace tripwin {
inline imagetrip::Panneau placer(Boucle& b,std::string texte,int numero) {
    auto& p=b.jeu;
    auto& a=p.aventureEssai();
    const auto& s=p.etat();
    const auto monde=p.monde();
    const float vx=float(s.Paddle.X)*std::max(40.f,float(monde.X)-p.demiRaquette());
    const float vy=-float(s.Paddle.Y)*std::max(40.f,float(monde.Y)-p.demiRaquette());
    const float vz=float(s.Travel)+FRicocheyOriginalArtSpec::PaddleDepth;
    const auto i=texte.rfind('+');
    std::string option;
    if(i!=std::string::npos && i+1<texte.size() && (std::string("gcnkxl").find(texte[i+1])!=std::string::npos||texte.substr(i)=="+b")
       && texte.substr(i)!="+nu"
       && (texte[i+1]!='c'||(i+2<texte.size()&&std::isdigit((unsigned char)texte[i+2])))) {
        option=texte.substr(i+1);texte.resize(i);
    }
    imagetrip::Pose pose;
    if(!imagetrip::lirePose(texte,vx,vy,vz,pose))throw std::runtime_error("Pose inconnue : "+texte);
    b.vue.confort=pose.confort;b.vue.ecran=ui::Ecran::Jeu;b.vue.avertissement=avertissement::Absent;
    if(pose.etat.phase==trip::Phase::Fin)p.preparerFinTrip();
    if(!option.empty()) {
        const auto valeur=option.substr(1);
        const int indice=option[0]=='l'?bonus::indiceTrouvaille(valeur):std::atoi(valeur.c_str());
        namespace bt=rencontre::butin;
        const auto poser=[&](int g,float x,float y,float z,float t){
            if(auto* c=a.butin.creer(g,x,y,z,t,t,t)){c->ronde=true;c->cadeau=true;c->age=z*.004f;}
        };
        if(option[0]=='g'||option[0]=='c'||option[0]=='l'||option[0]=='b'){
            p.viderCouloirTrip();
            rencontre::commencer(a.butin,rencontre::kButin,bt::fiche,0,7,rencontre::Monde{});
            a.butin.phase=rencontre::Rencontre::Joue;a.bonus.gagnes=137;a.bonus.eclats=37;
        }
        switch(option[0]) {
            case 'g': {
                int g=-1,rang=1;float temps=4.f;
                if(std::sscanf(valeur.c_str(),"%d@%f@%d",&g,&temps,&rang)<1||!rencontre::fiche(g)||g>=rencontre::kButin)
                    throw std::runtime_error("Gardien inconnu");
                bool pris=false;
                rencontre::jouer(g,rang,1.f,3,[&](const rencontre::Rencontre& r,const rencontre::Boule&,const rencontre::Vitre&){
                    if(!pris&&r.temps>=temps){a.boss=r;pris=true;}
                });
                break;
            }
            case 'c': {
                int x,y;
                if(std::sscanf(valeur.c_str(),"%d.%d",&x,&y)!=2||x<0||y<0||x>=bonus::kCharmes||y>=bonus::kCharmes)
                    throw std::runtime_error("Charme inconnu");
                a.offre={x,y};a.choix=3.f;
                poser(bt::kCharme+x,-jeutrip::kCoteCharme,0,jeutrip::kAttenteCharme,58);
                poser(bt::kCharme+y,jeutrip::kCoteCharme,0,jeutrip::kAttenteCharme,58);
                break;
            }
            case 'b':case 'l': {
                const int k=numero*3,l=option[0]=='l'?indice:k%16;
                if(l<0||l>=bonus::kLoots)throw std::runtime_error("Trouvaille inconnue");
                poser(1+k%16,-250,-60,420,42);poser(1+(k+1)%16,40,70,620,42);poser(1+(k+2)%16,260,-20,300,42);
                for(int j=0;j<9;++j)poser(bt::kEclat,-300+75.f*j,150.f-40.f*std::sin(.4f*j),260+70.f*j,17);
                a.bonus.loots[size_t(l)]=6.f;
                if(option[0]=='b')a.bonus.loots[size_t((k+2)%16)]=3.f;
                a.dire(jeutrip::Aventure::Trouve,l);a.message.age=.6f;
                break;
            }
            case 'k':a.coeur={-70.f,30.f,.16f,indice};break;
            case 'x':
                if(indice<0||indice>=6)throw std::runtime_error("Secret inconnu");
                a.dire(jeutrip::Aventure::Secret,indice);a.message.age=.6f;break;
            case 'n': {
                auto& n=a.laNuit;
                const float heure=float(std::atof(valeur.c_str()));
                if(!std::isfinite(heure)||heure<0||heure>nuit::kHeures)throw std::runtime_error("Heure inconnue");
                n.heures=int(heure);n.avance=heure-float(n.heures);n.aube=n.heures>=nuit::kHeures;
                const auto sep=valeur.find('_');
                n.souffles=sep==std::string::npos?3:std::clamp(std::atoi(valeur.c_str()+sep+1),0,jeutrip::kSoufflesMax);
                a.bonus.gagnes=137;a.bonus.eclats=37;
                a.carte={int(pose.etat.genre),pose.etat.variante,1.2f,true,pose.etat.delire};
                if(pose.etat.phase==trip::Phase::Fin){
                    a.recordAvant=n.heures>4?120:300;a.neufs=3;b.vue.ecran=ui::Ecran::Fin;
                    if(std::getenv("TRIP_CARNET"))b.vue.avertissement=avertissement::Carnet;
                }
                break;
            }
        }
    }
    imagetrip::astralImpose()=pose.astral;trip::courant()=pose.etat;
    jeutrip::enConfort()=pose.confort;
    if(pose.panneau!=imagetrip::Panneau::Aucun)b.vue.ecran=ui::Ecran::Pause;
    b.vue.reduireTransparence=pose.panneau==imagetrip::Panneau::Opaque;
    return pose.panneau;
}
template<class Capture, class Preparer=void(*)()>
void poses(Boucle& b,const std::string& liste,Capture capture,Preparer preparer=+[]{}) {
    const char* v=std::getenv("TRIP_POSES_AVANCE");
    const int avance=v?std::atoi(v):110;
    for(int i=0;i<avance;++i){
        trip::recommencer(trip::courant());
        b.avancer(1./60.,jeutrip::RobotLibre);
        if(b.vue.ecran!=ui::Ecran::Jeu)throw std::runtime_error("Fin de partie prématurée");
        preparer(); // Même historique d'images que dans Poses.mm.
    }
    b.vue.pleineDefinition=std::getenv("TRIP_PLEINE")!=nullptr;
    b.jeu.viderObjetsTrip();
    const Partie figee=b.jeu;
    std::stringstream lignes(liste);
    std::string nom;
    int numero=0;
    while(std::getline(lignes,nom,',')){
        if(nom.empty())continue;
        b.jeu=figee;
        const auto panneau=placer(b,nom,numero);
        for(char& c:nom)if(!std::isalnum(static_cast<unsigned char>(c)))c='-';
        char debut[32];std::snprintf(debut,sizeof debut,"%02d-",numero++);
        capture(debut+nom+".png",panneau);
    }
    if(!numero)throw std::runtime_error("Liste de poses vide");
}
}

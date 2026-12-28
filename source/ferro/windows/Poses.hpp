// Même protocole que Poses.mm. L'heure, le pilote et la section de départ
// sont figés, aucun profil ni périphérique sonore n'intervient dans la photo.
#pragma once
#include "Boucle.hpp"
#include "../essai/trip/PoseRencontre.hpp"
#include <cctype>
#include <sstream>

namespace tripwin {
inline imagetrip::Panneau placer(Boucle& b,const std::string& texte,int numero) {
    auto& p=b.jeu;
    const auto& s=p.etat();
    const auto monde=p.monde();
    const float vx=float(s.Paddle.X)*std::max(40.f,float(monde.X)-p.demiRaquette());
    const float vy=-float(s.Paddle.Y)*std::max(40.f,float(monde.Y)-p.demiRaquette());
    const float vz=float(s.Travel)+FRicocheyOriginalArtSpec::PaddleDepth;
    imagetrip::Pose pose;
    if(!imagetrip::lirePose(texte,vx,vy,vz,pose))throw std::runtime_error("Pose inconnue : "+texte);
    if(!imagetrip::placerRencontre(p,pose,numero))throw std::runtime_error("Instant indisponible : "+texte);
    b.vue.confort=pose.confort;
    b.vue.ecran=pose.panneau==imagetrip::Panneau::Aucun?ui::Ecran::Jeu:ui::Ecran::Pause;
    b.vue.avertissement=avertissement::Absent;
    if(pose.parametres.option==PoseNuit&&pose.etat.phase==trip::Phase::Fin){
        b.vue.ecran=ui::Ecran::Fin;
        if(std::getenv("TRIP_CARNET"))b.vue.avertissement=avertissement::Carnet;
    }
    imagetrip::vuePose()=pose.vue();trip::courant()=pose.etat;
    jeutrip::enConfort()=pose.confort;
    b.vue.reduireTransparence=pose.panneau==imagetrip::Panneau::Opaque;
    return pose.panneau;
}
template<class Capture, class Preparer=void(*)()>
void poses(Boucle& b,const std::string& liste,Capture capture,Preparer preparer=+[]{}) {
    imagetrip::SeancePoses seance(b.vue.confort);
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
} // namespace tripwin

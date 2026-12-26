#pragma once

namespace verreui {
struct Cadre { float x,y,w,h,rayon; };
// pauseTrip : la pause de « Trip » a une ligne et un bouton de plus.
// matin : la nuit est gagnée, le panneau se range à droite : on voit le joueur chez lui, au petit jour.
inline Cadre dialogue(bool portrait,bool pauseTrip=false,bool finTrip=false,bool matin=false){
    const float w=portrait?440.f:956.f,h=portrait?956.f:440.f;
    const float pw=portrait?398.f:574.f,ph=(portrait?292.f:266.f)+(pauseTrip?74.f:finTrip?30.f:0.f);
    if(matin&&!portrait)return {w-380.f-34.f,h-ph-34.f,380.f,ph,29.f};
    return {(w-pw)*.5f,(h-ph)*.5f,pw,ph,portrait?25.f:29.f};
}
struct Uniformes {
    float cadre[4], mesure[4];
};
inline Uniformes uniformes(Cadre p, bool portrait, float largeur, float hauteur, const auto& jeu) {
    const float w=portrait?440.f:956.f, h=portrait?956.f:440.f;
    const float sx=largeur/w, sy=hauteur/h;
    const auto& theme=jeu.stage().Theme.Light;
    const float exposition=jeu.arcade()?-.20f:jeu.departClair()||theme=="bright"?.34f:theme=="dark"?-.05f:.10f;
    return {{p.x/w,p.y/h,p.w/w,p.h/h},{p.w*sx,p.h*sy,p.rayon*(sx<sy?sx:sy),exposition}};
}

inline bool diffusion(bool dialogueVisible,bool confort,bool reduireTransparence){
    return dialogueVisible&&!confort&&!reduireTransparence;
}
}

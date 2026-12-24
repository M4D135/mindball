#pragma once

namespace verreui {
struct Cadre { float x,y,w,h,rayon; };
// pauseTrip : la pause de « Ricochey Trip » a une ligne et un bouton de plus.
inline Cadre dialogue(bool portrait,bool pauseTrip=false){
    const float w=portrait?440.f:956.f,h=portrait?956.f:440.f;
    const float pw=portrait?398.f:574.f,ph=(portrait?292.f:266.f)+(pauseTrip?74.f:0.f);
    return {(w-pw)*.5f,(h-ph)*.5f,pw,ph,portrait?25.f:29.f};
}
inline bool diffusion(bool dialogueVisible,bool confort,bool reduireTransparence){
    return dialogueVisible&&!confort&&!reduireTransparence;
}
}

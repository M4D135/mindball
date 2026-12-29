// Raccord de l'hôte avec bruitages.rs. Les recettes et le mixage sont en Rust.
#include "RicocheyImpactAudio.h"

#include "RicocheySynthMusic.h"
#include "RicocheyUserSettings.h"

// Même disposition que Espace dans bruitages.rs.
struct EspaceRust{float proche,lointain,humide,queue;};
extern "C" {
EspaceRust ricochey_espace(float,double,double,float,float,bool);
size_t ricochey_onde_taille(EspaceRust,uint8);
void ricochey_onde(EspaceRust,uint8,uint32,float,int32,float,int16*,size_t);
}

FRicocheyAcousticSpace FRicocheyImpactAudio::ComputeAcousticSpace(
    const FRicocheySurfacePreset& Surface,const FVector2D& demi,
    float profondeur,float ouverture,bool haute)
{
    const auto e=ricochey_espace(Surface.AcousticReflectivity,demi.X,demi.Y,profondeur,ouverture,haute);
    return {e.proche,e.lointain,e.humide,e.queue};
}

FRicocheyImpactWave FRicocheyImpactAudio::BuildImpactWave(
    const FRicocheySurfacePreset&,const FRicocheyAcousticSpace& lieu,
    ERicocheyImpactSound son,uint32 graine,float force,bool,int32 accord)
{
    // Le séquenceur partage l'accord audible avec les bruitages.
    if(accord==INDEX_NONE)accord=FRicocheySynthMusic::CurrentChord();
    const EspaceRust espace{lieu.EarlyDelaySeconds,lieu.LateDelaySeconds,lieu.WetLevel,lieu.TailSeconds};
    FRicocheyImpactWave r;
    r.SampleRate=22050;
    r.Pcm.SetNumUninitialized(int32(ricochey_onde_taille(espace,uint8(son))));
    ricochey_onde(espace,uint8(son),graine,force,accord,FRicocheyUserSettings::SfxVolume,r.Pcm.data(),r.Pcm.size());
    return r;
}

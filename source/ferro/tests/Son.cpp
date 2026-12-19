// Tests du synthé natif, sans périphérique de sortie ni SDK Apple.
#include "Misc/AutomationTest.h"
#include "Son.hpp"
#include "BossVoyage.hpp"
#include "MirageSon.hpp"
#include "DubGanja.hpp"
#include "Partie.hpp"
#include "RicocheyImpactAudio.h"
#include <array>
#include <memory>
#include <chrono>
#include <thread>

#ifndef WITH_DEV_AUTOMATION_TESTS
#define WITH_DEV_AUTOMATION_TESTS 1
#endif
#if !WITH_DEV_AUTOMATION_TESTS
#error "Les tests originaux nécessitent WITH_DEV_AUTOMATION_TESTS=1"
#endif
namespace musique {
namespace FMemory {
inline int Memcmp(const void* a,const void* b,size_t n) { return std::memcmp(a,b,n); }
}
#include "../heritage/moteur/Private/Tests/RicocheySynthMusicTests.cpp"
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(Timbres,"FERRO.Audio.Impacts",0)
bool Timbres::RunTest(const FString&) {
    using A = FRicocheyImpactAudio;
    using C = FRicocheySurfaceCatalog;
    using S = ERicocheyImpactSound;
    TestEqual("Nombre de surfaces",C::Tokens().Num(),20);
    TestEqual("Finale",C::EffectiveToken("plein","auto",49,0),FString("molten_gold"));
    const auto acier = C::Resolve("riveted_steel");
    const auto bois = C::Resolve("bois");
    const auto ferme = A::ComputeAcousticSpace(acier,{360,480},6200,0.08f,true);
    const auto ouvert = A::ComputeAcousticSpace(acier,{360,480},1800,0.80f,true);
    TestTrue("Écho dans la chambre fermée",ferme.WetLevel>ouvert.WetLevel && ferme.WetLevel<=0.18f);
    TestTrue("Décroissance",ferme.TailSeconds>ouvert.TailSeconds);
    for (int i=0; i<=int(S::GlassShatter); ++i) {
        auto a = A::BuildImpactWave(acier,ferme,S(i),123u,1,true,0);
        auto b = A::BuildImpactWave(bois,ferme,S(i),123u,1,true,0);
        TestEqual("Timbre sec indépendant du matériau",a.Pcm,b.Pcm);
        TestEqual("Fréquence d'origine",a.SampleRate,22050);
        TestTrue("Durée",a.DurationSeconds()>=0.14f && a.DurationSeconds()<=1.5f);
        int pic=0, ecretes=0;
        for (int x : a.Pcm) {
            pic=std::max(pic,std::abs(x));
            ecretes+=std::abs(x)>=32767;
        }
        TestTrue("Signal non muet, sans saturation",pic>500 && ecretes==0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(Mixage,"FERRO.Audio.Mixage",0)
bool Mixage::RunTest(const FString&) {
    using namespace std::chrono_literals;
    using namespace son;
    std::array<float,512> bloc{};
    auto lire = [&]() {
        detail::melanger(bloc.data(),int(bloc.size()/2));
        float pic = 0;
        for (const float x : bloc) {
            if (!std::isfinite(x) || std::abs(x)>1) { AddError("Sortie invalide"); break; }
            pic=std::max(pic,std::abs(x));
        }
        return pic;
    };
    auto attendreSignal = [&]() {
        for (int n=0; n<1500; ++n) {
            if (lire()>0.0001f) return true;
            std::this_thread::sleep_for(1ms);
        }
        return false;
    };
    Partie partie;
    TestTrue("Démarrage de l'épisode",partie.demarrer(ERicocheyRunMode::Episode1));
    volumes(1,0);
    detail::demarrer();
    TestEqual("Silence au repos",lire(),0.f);
    lancer();
    TestTrue("Son de lancement",attendreSignal());
    for (std::size_t i=0;i<bloc.size();i+=2) TestEqual("Mono centré",bloc[i],bloc[i+1]);
    volumes(0,0);
    TestEqual("Coupure immédiate",lire(),0.f);
    volumes(1,0);
    TestEqual("Les voix coupées restent arrêtées",lire(),0.f);
    for (int i=0;i<900 && !partie.perdu();++i) {
        FRicocheyInputFrame entree;
        entree.bAdvance = true;
        entree.bBoost = i>200;
        partie.pas(entree);
        pas(partie,entree.bBoost);
    }
    TestTrue("Retour des collisions",attendreSignal());
    // Le compteur des ticks survit à la défaite. Vérifier que le verrou
    // anti-répétition du game over ne rend pas la partie suivante muette.
    volumes(0,0);
    for (int i=0; i<150000 && !partie.perdu(); ++i) {
        partie.pas({});
        pas(partie,false);
    }
    TestTrue("Fin de partie",partie.perdu());
    lire();
    partie.rejouer();
    volumes(1,0);
    for (int i=0; i<900 && !partie.perdu(); ++i) {
        FRicocheyInputFrame entree;
        entree.bAdvance = true;
        partie.pas(entree);
        pas(partie,false);
    }
    TestTrue("Les collisions redeviennent audibles après un échec",attendreSignal());
    volumes(0,1);
    TestTrue("Musique seule",attendreSignal());
    for (int i=0;i<400;++i) lire();
    volumes(0,0);
    TestEqual("Musique coupée",lire(),0.f);
    detail::arreter();
    detail::demarrer();
    volumes(1,0);
    interface(ERicocheyStinger::UiClick);
    TestTrue("Relance de la sortie",attendreSignal());
    detail::arreter();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(Mirage,"FERRO.Audio.MirageStereo",0)
bool Mirage::RunTest(const FString&){
    using DSP=son::detail::MirageSon;
    DSP x;
    constexpr int hz=48000;
    float ecart=0,croise=0;
    bool fini=true,secs=true;
    for(int i=0;i<hz;++i){
        const float sinus=.68f*std::sin(float(i)*.089f);
        const DSP::Stereo sec={sinus,0.f};
        const auto y=x.pas(sec,i<24000?.43f:0.f,hz);
        fini&=std::isfinite(y.gauche)&&std::isfinite(y.droite)
            &&std::abs(y.gauche)<.72f&&std::abs(y.droite)<.30f;
        if(i>4000&&i<23500){
            ecart+=std::abs(y.gauche-sinus);
            croise+=std::abs(y.droite);
        }
        if(i>=24000)secs&=y.gauche==sec.gauche&&y.droite==sec.droite;
    }
    TestTrue("Traitement et propagation en stéréo audibles",ecart/19500>.10f&&croise/19500>.033f);
    TestTrue("Aucune réinjection ni emballement",fini);
    TestTrue("Bypass confort immédiat et bit à bit",secs);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(Spectres,"FERRO.Audio.CapsulesDistinctes",0)
bool Spectres::RunTest(const FString&){
    using DSP=son::detail::MirageSon;
    using S=son::detail::Spectre;
    auto essais=std::make_unique<std::array<DSP,5>>();
    auto& [verre,traine,repli,change,dry]=*essais;
    constexpr int hz=48000;
    float differentVT=0,differentVR=0,differentTR=0;
    bool borne=true,bypass=true;
    for(int i=0;i<40000;++i){
        const DSP::Stereo sec={.53f*std::sin(float(i)*.089f),.30f*std::cos(float(i)*.120f)};
        const auto intention=i<39000?.43f:0.f;
        const auto a=verre.pas(sec,intention,hz,S::Verre),b=traine.pas(sec,intention,hz,S::Etirement),
            c=repli.pas(sec,intention,hz,S::Repli);
        const auto transition=change.pas(sec,intention,hz,i<12000?S::Verre:i<24000?S::Etirement:S::Repli);
        for(const auto y : {a,b,c,transition})
            borne&=std::isfinite(y.gauche)&&std::isfinite(y.droite)&&std::abs(y.gauche)<.56f&&std::abs(y.droite)<.55f;
        if(i>8000&&i<39000){
            differentVT+=std::abs(a.gauche-b.gauche)+std::abs(a.droite-b.droite);
            differentVR+=std::abs(a.gauche-c.gauche)+std::abs(a.droite-c.droite);
            differentTR+=std::abs(b.gauche-c.gauche)+std::abs(b.droite-c.droite);
        }
        const auto secConfort=dry.pas(sec,0.f,hz,S(i%3));
        bypass&=secConfort.gauche==sec.gauche&&secConfort.droite==sec.droite;
        if(i>=39000)for(const auto y : {a,b,c,transition})
            bypass&=y.gauche==sec.gauche&&y.droite==sec.droite;
    }
    TestTrue("Trois textures nettement distinctes au même dosage",
        std::min({differentVT,differentVR,differentTR})/31000.f>.05f);
    TestTrue("Niveaux bornés, y compris au remplacement d'une capsule",borne);
    TestTrue("Aucun résidu après la fin et en mode confort",bypass);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(EchoTempo,"FERRO.Audio.EchosAuTempo",0)
bool EchoTempo::RunTest(const FString&){
    using DSP=son::detail::MirageSon;
    using S=son::detail::Spectre;
    constexpr int hz=48000, impulsion=12000;
    for(const float temps:{.42f,.57f}){
        auto x=std::make_unique<DSP>();
        const int attendu=impulsion+int(temps*hz+.5f);
        float echo=0.f,hors=0.f,attaque=0.f;
        for(int i=0;i<attendu+360;++i){
            const auto sec=i==impulsion?.4f:0.f;
            const float beat=std::fmod(i/(temps*hz),1.f);
            const auto sortie=x->pas({sec,0},.36f,hz,S::Traine,beat,temps,sec,0);
            if(i==impulsion)attaque=sortie.gauche;
            if(std::abs(i-attendu)<=2)echo=std::max(echo,std::abs(sortie.droite));
            if(i>attendu-360&&i<attendu-12)hors=std::max(hors,std::abs(sortie.droite));
        }
        TestEqual("Attaque de contrôle présente au même échantillon",attaque,.4f);
        TestTrue("Écho croisé exactement au temps musical, pas dans les 7 ms qui précèdent",echo>.024f&&hors<.001f);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(DubTempo,"FERRO.Audio.DubDeclencheAuTemps",0)
bool DubTempo::RunTest(const FString&){
    constexpr int hz=48000, mesure=96000;
    const std::array<float,4> accord{330.f,440.f,493.88f,660.f};
    son::detail::DubGanja dub;
    float basse=0,contretemps=0;
    for(int i=0;i<mesure;++i){
        const bool declenche=i>=8000;
        const auto x=dub.pas(i,mesure,hz,accord,declenche,false);
        if(i<24000)TestEqual("Aucune activation entre les temps",x.gauche,0.f);
        if(i>49000&&i<53500)basse=std::max(basse,std::abs(x.gauche));
        if(i>36000&&i<40400)contretemps=std::max(contretemps,std::abs(x.gauche-x.droite));
    }
    TestTrue("Réponse grave et stéréo après le pont",basse>.005f&&contretemps>.002f);
    TestTrue("Le lit techno fait place au Dub",dub.fond()<.47f&&dub.accompagnement()<.56f);
    float precedent=dub.fond();
    for(int i=0;i<24000;++i){
        dub.pas(i,mesure,hz,accord,false,false);
        TestTrue("Retour musical monotone, sans saut dans le lit",dub.fond()>=precedent&&dub.fond()-precedent<.0002f);
        precedent=dub.fond();
    }
    TestTrue("Retour exact au lit musique et accompagnement",dub.fond()==1.f&&dub.accompagnement()==1.f);
    const auto sec=dub.pas(0,mesure,hz,accord,true,true);
    TestTrue("Confort immédiat et neutre",sec.gauche==0.f&&sec.droite==0.f&&dub.fond()==1.f&&dub.accompagnement()==1.f);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(SasAudible,"FERRO.Audio.SasBossFranchissable",0)
bool SasAudible::RunTest(const FString&){
    bool correct=true;
    for(int boss=0;boss<3;++boss)for(auto monde:{FVector2D(462,260),FVector2D(360,480)}){
        auto porte=bossvoyage::fabriquer(boss);
        const int cibles=bossvoyage::requis(porte);
        correct&=!son::detail::passageBoss(porte,monde,0.f);
        bossvoyage::progression(porte,cibles,.02f,monde);
        correct&=!porte.Gates[0].Holes.IsEmpty()&&!son::detail::passageBoss(porte,monde,1.f);
        bossvoyage::progression(porte,cibles,1.f,monde);
        correct&=son::detail::passageBoss(porte,monde,2.f);
    }
    TestTrue("Attendre un passage réel, pas une fente aux trois boss, dans les deux orientations",correct);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(PhaseLue,"FERRO.Audio.PhaseLue",0)
bool PhaseLue::RunTest(const FString&){
    using namespace std::chrono_literals;
    using namespace son;
    detail::demarrer();
    volumes(0,1);
    std::array<float,512> bloc{};
    uint64 premier=0,deuxieme=0;
    for(int i=0;i<1500&&!premier;++i){
        premier=detail::melanger(bloc.data(),int(bloc.size()/2));
        if(!premier)std::this_thread::sleep_for(1ms);
    }
    deuxieme=detail::melanger(bloc.data(),int(bloc.size()/2));
    TestTrue("Deux tampons musicaux réellement préparés",premier&&deuxieme&&premier!=deuxieme);
    TestFalse("Produire l'audio ne le déclare pas joué",phaseMusicale().audible);
    detail::publierPhaseJouee(premier);
    const auto a=phaseMusicale();
    detail::publierPhaseJouee(deuxieme);
    const auto b=phaseMusicale();
    TestTrue("Phase publiée à l'achèvement, progression monotone au sein de la mesure",a.audible&&b.audible&&a.phaseMesure<b.phaseMesure);
    const auto phase4=b.phaseMesure*4.f;
    TestTrue("Phases du temps et de la mesure lues atomiquement",std::abs(b.phaseTemps-(phase4-std::floor(phase4)))<5.f/65536.f);
    volumes(0,0);
    detail::publierPhaseJouee(deuxieme);
    TestFalse("Mode volume zéro masque même une lecture résiduelle",phaseMusicale().audible);
    detail::arreter();
    return true;
}
int main() { return runRicocheyTests(); }

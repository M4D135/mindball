#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace son::detail {
enum class Spectre:unsigned { Verre, Etirement, Repli, Traine, Prisme, Jumeau, RealiteRouge, RealiteBleue, Brume, Sillage, TroisEchos, Expansion };

struct MirageSon {
    // Réfraction et échos sans réinjection. Le tampon ne contient que le sec
    // et appartient au rappel de sortie : pas de verrou, allocation ou FFT.
    static constexpr unsigned Taille=65536,Masque=Taille-1;
    struct Stereo { float gauche=0,droite=0; };
    struct Profil {float mouvement,retard,excursion,echo,croise,cloche,radio;};
    static constexpr std::array<Profil,12> profils{{
        {.84f,.021f,.020f,.50f,.53f,.44f,.14f}, // Verre : reflets clairs et croisés
        {.44f,.072f,.051f,.75f,.36f,.25f,.03f}, // Glue : inflexion lente, longue traîne
        {2.35f,.012f,.026f,.25f,.38f,.76f,.64f}, // Fast : découpe granulaire syncopée
        {.30f,.094f,.036f,1.0f,.26f,.13f,.06f}, // Slow : registre plus feutré, rappel sur le temps
        {1.46f,.017f,.012f,.375f,.44f,.91f,.31f}, // Pierce : résonance étroite et fraction pointée
        {1.16f,.034f,.028f,.625f,.68f,.40f,.17f}, // Twin : réponses dédoublées
        {2.86f,.008f,.018f,.25f,.31f,.88f,.72f}, // Rouge : éclats courts et granules
        {.26f,.061f,.047f,.875f,.88f,.19f,.01f}, // Bleu : échos amples et croisés
        {.84f,.021f,.020f,.50f,.53f,.44f,.14f}, // Brume : base Verre, halo supplémentaire
        {.58f,.012f,.026f,.375f,.38f,.71f,.03f},// Vie : reflet montant et clair
        {1.38f,.019f,.027f,.33f,.71f,.45f,.13f},// Multi : trois reprises dans le champ stéréo
        {.28f,.055f,.066f,.75f,.63f,.17f,0.f}    // Agrandissement : ouverture lente de la salle
    }};
    std::array<Stereo,Taille> historique{};
    unsigned index=0,decompte=0;
    float fondu=0,phase=0,phaseSecours=0,transitoire=0;
    Profil courant=profils[0];
    Stereo radio{},sombre{},moyen{},brouillard{},voile{};
    Stereo etat(float retard) const {
        const auto plein=static_cast<unsigned>(retard);
        const float fraction=retard-float(plein);
        const auto a=historique[(index-plein)&Masque],b=historique[(index-plein-1)&Masque];
        return {std::lerp(a.gauche,b.gauche,fraction),std::lerp(a.droite,b.droite,fraction)};
    }
    static float liquide(float x){
        x-=std::floor(x);
        const float t=1.f-2.f*std::abs(x-.5f);
        return t*t*(3.f-2.f*t);
    }
    Stereo pas(Stereo sec,float intention,int hz,Spectre texture=Spectre::Verre,
               float tempo=-1.f,float periode=.49f,float jeuGauche=0.f,float jeuDroite=0.f){
        // Bypass bit à bit (y compris changement de Confort à chaud).
        // Le sec reste en mémoire et ne repart pas d'un tampon vide.
        historique[index]=sec;
        auto sortie=sec;
        if(intention<=0.f||hz<1){
            fondu=phase=phaseSecours=transitoire=0.f;decompte=0;radio=sombre=moyen=brouillard=voile={};
            courant=profils[unsigned(texture)%profils.size()];
        }else{
            const float f=std::clamp(intention,0.f,.45f);
            fondu+=(f-fondu)*.0028f;
            const auto& cible=profils[unsigned(texture)%profils.size()];
            const auto suivre=[](float& actuel,float v){actuel+=(v-actuel)*.00125f;};
            suivre(courant.mouvement,cible.mouvement);suivre(courant.retard,cible.retard);
            suivre(courant.excursion,cible.excursion);suivre(courant.echo,cible.echo);
            suivre(courant.croise,cible.croise);suivre(courant.cloche,cible.cloche);suivre(courant.radio,cible.radio);
            phase+=courant.mouvement/float(hz);
            if(phase>=1.f)phase-=1.f;
            const float batt=std::clamp(periode,.28f,.76f);
            phaseSecours+=1.f/(float(hz)*batt);
            if(phaseSecours>=1.f)phaseSecours-=1.f;
            const float temps=tempo>=0.f?tempo:phaseSecours;
            const float pulsation=liquide(temps+.46f);
            const auto tap=[&](float secondes){return etat(std::clamp(secondes*float(hz),1.f,float(Taille-2)));};
            const auto l=tap(courant.retard+courant.excursion*liquide(phase));
            const auto r=tap(courant.retard*1.16f+courant.excursion*liquide(phase+.39f));
            const auto premier=tap(batt*courant.echo);
            const auto second=tap(batt*std::min(1.38f,courant.echo*1.5f+.125f));
            const Stereo choir{std::lerp(l.gauche,r.droite,courant.croise),std::lerp(r.droite,l.gauche,courant.croise)};
            const auto colorer=[&](float x,float& bas,float& centre){
                bas+=(x-bas)*.014f;
                centre+=(x-centre)*.142f;
                return std::lerp(x,.52f*centre+.72f*(centre-bas),courant.cloche*.63f);
            };
            const Stereo couleur{colorer(choir.gauche,sombre.gauche,moyen.gauche),
                                 colorer(choir.droite,sombre.droite,moyen.droite)};
            if(decompte==0){
                const float crans=47.f-31.f*courant.radio;
                const auto convertir=[crans](float x){return std::round(x*crans)/crans;};
                radio={convertir(couleur.gauche),convertir(couleur.droite)};
                decompte=2u+unsigned(courant.radio*(13.f+pulsation*20.f));
            }
            --decompte;
            const float echo=.26f+.17f*pulsation,grains=.16f*courant.radio;
            const float matiere=1.f-echo-grains;
            Stereo humide{
                couleur.gauche*matiere+echo*(.68f*premier.droite+.32f*second.gauche)+radio.gauche*grains,
                couleur.droite*matiere+echo*(.68f*premier.gauche+.32f*second.droite)+radio.droite*grains};
#if defined(RICOCHEY_QA_RADIO_TEMOIN)
            // Garder le vrai pouvoir Colle et son profil de base, sans
            // le traitement renforcé que le test A/B doit isoler.
            constexpr bool radioRenforcee=false;
#else
            constexpr bool radioRenforcee=true;
#endif
            if(radioRenforcee&&texture==Spectre::Brume){
                // Deux reflets décalés entre oreilles et une bande de
                // résonance en mouvement, issus du son existant. Aucun
                // oscillateur autonome / nouvelle note ne reste derrière.
                const float f1=liquide(phase+.13f),f2=liquide(phase+.64f);
                const auto a=tap(.042f+.036f*f1),b=tap(.084f+.064f*f2);
                const auto c=tap(batt*.625f),d=tap(batt*.875f);
                const Stereo air{.72f*a.droite-.28f*b.gauche,.72f*b.gauche-.28f*a.droite};
                auto resonner=[](float x,float& large,float& minces){
                    large+=(x-large)*.24f;minces+=(x-minces)*.038f;
                    return (large-minces)*1.5f;
                };
                const auto difL=resonner(air.gauche,brouillard.gauche,voile.gauche);
                const auto difR=resonner(air.droite,brouillard.droite,voile.droite);
                const auto halo=Stereo{
                    a.gauche*.31f+c.droite*.40f+d.gauche*.19f+difL*.32f,
                    b.droite*.31f+c.gauche*.40f+d.droite*.19f+difR*.32f};
                humide={std::lerp(humide.gauche,halo.gauche,.77f),
                        std::lerp(humide.droite,halo.droite,.77f)};
            }else if(radioRenforcee&&texture==Spectre::Etirement){
                // Glissement elliptique façon bande lente : le délai
                // augmente sur un côté pendant qu'il revient sur l'autre.
                // La réplique longue demeure à la même fraction du temps.
                const float a=liquide(phase),b=liquide(phase+.50f);
                const auto leste=tap(.060f+.160f*a), train=tap(.060f+.160f*b);
                const auto longCourant=tap(batt*(1.06f+.30f*pulsation));
                const auto drape=tap(batt*(.40f+.16f*liquide(phase+.21f)));
                const Stereo ruban{.44f*leste.droite+.30f*longCourant.gauche+.17f*drape.droite+.09f*train.gauche,
                                     .44f*train.gauche+.30f*longCourant.droite+.17f*drape.gauche+.09f*leste.droite};
                humide={std::lerp(humide.gauche,ruban.gauche,.85f),
                        std::lerp(humide.droite,ruban.droite,.85f)};
            }else if(texture==Spectre::Sillage){
                // Deux reflets ascendants tirés du fond sonore. La
                // différence entre bandes n'ajoute pas d'oscillateur.
                const float train=liquide(phase+.15f);
                const auto a=tap(.027f-.019f*train),b=tap(.051f-.028f*train);
                const auto haute=[](float x,float& grave){grave+=(x-grave)*.048f;return x-grave;};
                const auto hG=haute(.78f*a.gauche+.22f*b.droite,voile.gauche);
                const auto hD=haute(.78f*b.droite+.22f*a.gauche,voile.droite);
                humide={.36f*humide.gauche+.39f*a.gauche+.20f*b.droite+.29f*hG,
                        .36f*humide.droite+.39f*b.droite+.20f*a.gauche+.29f*hD};
            }else if(texture==Spectre::TroisEchos){
                // Le rappel « gauche, droite, centre » se répartit sur
                // trois subdivisions du transport, sans déplacer celui-ci.
                const auto a=tap(batt*.25f),b=tap(batt*.5f),c=tap(batt*.75f);
                const float centre=(c.gauche+c.droite)*.5f;
                humide={.24f*humide.gauche+.41f*a.droite+.11f*b.gauche+.24f*centre,
                        .24f*humide.droite+.11f*a.droite+.41f*b.gauche+.24f*centre};
            }else if(texture==Spectre::Expansion){
                const float largeur=.075f+.075f*liquide(phase);
                const auto a=tap(largeur),b=tap(largeur+.065f),c=tap(batt*.85f);
                const auto basse=[](float x,float& m){m+=(x-m)*.089f;return m;};
                humide={.12f*humide.gauche+
                            basse(.48f*a.droite+.27f*b.gauche+.13f*c.droite,voile.gauche),
                        .12f*humide.droite+
                            basse(.48f*b.gauche+.27f*a.droite+.13f*c.gauche,voile.droite)};
            }
            // Les attaques utiles (service, impact) restent surtout sèches
            // sur ~60 ms ; leur environnement et la musique restent traités.
            transitoire=std::max(std::max(std::abs(jeuGauche),std::abs(jeuDroite)),transitoire*.99965f);
            const float garde=1.f-.52f*std::clamp((transitoire-.08f)*2.65f,0.f,1.f);
            const float mix=std::min(.73f,fondu*(1.85f+.22f*pulsation))*garde;
            // Le bout direct d'un son de jeu n'est jamais diminué par
            // le dosage. Un filet du fond sec retient la note de départ.
            const float mG=sec.gauche-jeuGauche,mD=sec.droite-jeuDroite;
            const bool signaturePrecoce=texture==Spectre::Sillage||texture==Spectre::TroisEchos||texture==Spectre::Expansion;
            const float retrait=signaturePrecoce?.44f:.81f;
            sortie={sec.gauche+mix*(humide.gauche-retrait*mG),
                    sec.droite+mix*(humide.droite-retrait*mD)};
        }
        index=(index+1)&Masque;
        return sortie;
    }
};
}

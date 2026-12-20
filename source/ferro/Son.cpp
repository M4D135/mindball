#include "Son.hpp"
#include "BossVoyage.hpp"
#include "MirageSon.hpp"
#include "DubGanja.hpp"
#include "HorlogeMusique.hpp"
#include "PartitionArcade.hpp"
#include "CouchesVoyage.hpp"
#include "Partie.hpp"
#include "RicocheyOriginalArtSpec.h"
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

// Les recettes, le séquenceur et les données acoustiques sont ceux de la version
// native. Les deux gains restent à 1 dans le synthé, ils sont réglés au mixage
// pour prendre effet même sur la mesure en cours de lecture.
#include "heritage/moteur/Private/RicocheyUserSettings.cpp"
#include "heritage/moteur/Private/RicocheySurfaceCatalog.cpp"
#include "heritage/moteur/Private/RicocheySynthMusic.cpp"
#include "heritage/moteur/Private/RicocheyImpactAudio.cpp"

namespace son {
namespace {
using Son = ERicocheyImpactSound;
using Signal = ERicocheyStinger;
using Evenement = ERicocheySimEvent;
using Synth = FRicocheySynthMusic;
using Catalogue = FRicocheySurfaceCatalog;
using detail::frequence;
constexpr unsigned dubGanja=1u<<24u, dubConfort=1u<<25u;

// Chaque tampon a exactement un propriétaire. Le synthétiseur publie le PCM
// puis seul le fil AudioQueue le lit, jusqu'à la restitution du tampon.
// Aucune allocation, destruction de vecteur ou attente dans le rappel audio.
struct Tampon {
    std::atomic_bool pret{false};
    TArray<int16> pcm;
    double position = 0;
    double pas = 1;
    int canaux = 2;
    unsigned generation = 0;
    float retrait = 0;
};

struct TamponMusique : Tampon {
    // Une mesure du fond et les trois partitions de même durée ; publiées
    // ensemble par le producteur. Le callback ne synthétise ni n'alloue rien.
    std::array<TArray<int16>,musique::partitions> partitions;
};

struct Ordre {
    const FRicocheySurfacePreset* surface = nullptr;
    FRicocheyAcousticSpace espace;
    Son effet = Son::Launch;
    Signal jingle = Signal::UiClick;
    float force = 1, retrait = 0;
    uint32 graine = 0;
    unsigned generation = 0;
};

// Les références vers les surfaces sont stables (catalogue statique).
struct Contexte {
    const FRicocheySurfacePreset* surface = &Catalogue::Resolve("brushed_steel");
    FVector2D monde{564,260};
    float longueur = 3400;
    int64 tick = -1, dernierRebond = -3;
    int stage = -1, vies = 5;
    bool termine = false;
    int resteCapsule=0;
    musique::EcouteDuJeu reaction;
    musique::TransmissionRelais transmission;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    bool transmissionQA=true;
#endif
    bool boss=false,sasVoyage=false;
} lieu;

#if defined(RICOCHEY_QA) && RICOCHEY_QA
// Producteur unique sur le fil audio. Une recette trop lente perd une
// transition et le sait, sans attendre ni écraser la lecture en cours.
struct JournalVoyage {
    static constexpr unsigned capacite=128;
    std::array<detail::TransitionVoyage,capacite> file{};
    std::atomic<unsigned> debut{0},fin{0},pertes{0};
    std::atomic_bool actif{true};
    uint64 trames=0,demande=0;
    unsigned cible=0;
    void ajouter(detail::TransitionVoyage t){
        const unsigned f=fin.load(std::memory_order_relaxed);
        if(f-debut.load(std::memory_order_acquire)>=capacite){
            pertes.fetch_add(1,std::memory_order_relaxed);
            return;
        }
        file[f%capacite]=t;
        fin.store(f+1,std::memory_order_release);
    }
    bool lire(detail::TransitionVoyage& t){
        const unsigned d=debut.load(std::memory_order_relaxed);
        if(d==fin.load(std::memory_order_acquire))return false;
        t=file[d%capacite];
        debut.store(d+1,std::memory_order_release);
        return true;
    }
};
#endif

struct Mixeur {
    // Douze voix ordinaires plus une place réservée à la fin de partie.
    std::array<Tampon, 13> effets;
    std::array<TamponMusique, Synth::QueueLeadBars + 1> mesures;
    std::atomic<int> lecture{0}, intensite{0};
    std::atomic<musique::Cue> cap{musique::Cue::Silence};
    std::atomic<unsigned> gestes{0};
    std::atomic<unsigned> couchesDemandees{0};
    std::atomic<float> elan{0};
    std::atomic<musique::Cue> surcouche{musique::Cue::Silence};
    // Une seule publication atomique pour une paire de phases cohérente.
    std::atomic<uint64> phaseJouee{0};
    // Propriétaire unique : le callback de sortie.
    unsigned couchesJouees=0;
    musique::Transport transport;
    musique::BassesJouees analyseBasses;
    musique::Plan plan;
    std::array<float,4> accord{};
    int passage=-1,division=-1;
    float elanLisse=0,niveauFond=.85f;
    musique::Action accent=musique::Action::Rien;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    std::atomic<unsigned> pontsVoyage{0},cuesVoyage{0},accents{0},gestesJoues{0},partitionsJouees{0};
    JournalVoyage journal;
    unsigned impactsDirects=0; // uniquement le fil du jeu et les recettes
#endif
    std::atomic<float> gainEffets{1}, gainMusique{1};
    std::atomic<unsigned> filtre{0}; // spectre et mélange publiés ensemble
    detail::MirageSon mirage;
    detail::DubGanja dub;
    std::atomic<unsigned> generation{0};
    float retrait = 0; // uniquement sur le fil de sortie
    std::thread fil;
    std::condition_variable reveil;
    std::mutex verrou;
    std::deque<Ordre> ordres;
    bool fin = false;
    ~Mixeur() { detail::arreter(); }
} mix;

void produire(const Ordre& o) {
    if (o.generation != mix.generation.load()) return;
    // Privilégier une voix libre. En cas de surcharge, laisser finir les
    // impacts en cours au lieu de couper brutalement les queues de réverbération.
    for (auto& t : mix.effets) {
        if (&t==&mix.effets.back() && o.effet!=Son::GameOver) return;
        if (t.pret.load(std::memory_order_acquire)) continue;
        if (o.surface) {
            auto effet = FRicocheyImpactAudio::BuildImpactWave(
                *o.surface, o.espace, o.effet, o.graine, o.force, true, mix.lecture.load());
            t.pcm = std::move(effet.Pcm);
            t.pas = double(effet.SampleRate) / frequence;
            t.canaux = 1;
        } else {
            auto jingle = Synth::BuildStinger(o.jingle, o.graine, true, mix.lecture.load());
            t.pcm = std::move(jingle.Pcm);
            t.pas = 1;
            t.canaux = 2;
        }
        t.position = 0;
        t.retrait = o.retrait;
        t.generation = o.generation;
        t.pret.store(true, std::memory_order_release);
        return;
    }
}

void synthetiser() {
    int prochaine = 0;
    for (;;) {
        Ordre ordre;
        bool effet = false;
        auto& t = mix.mesures[prochaine % mix.mesures.size()];
        {
            std::unique_lock garde(mix.verrou);
            if ((t.pret.load() || mix.gainMusique == 0) && mix.ordres.empty()) {
                mix.reveil.wait_for(garde, std::chrono::milliseconds(100),
                    [] { return mix.fin || !mix.ordres.empty(); });
            }
            if (mix.fin) return;
            if (!mix.ordres.empty()) {
                ordre = mix.ordres.front();
                mix.ordres.pop_front();
                effet = true;
            }
        }
        if (effet) {
            produire(ordre);
        } else if (!t.pret.load(std::memory_order_acquire) && mix.gainMusique > 0) {
            // Le mix fixe le fond : l'action ne choisit jamais une grille
            // de kicks plusieurs mesures en avance. Les réponses se font
            // dans le tampon effectivement joué, sans décaler ce fond.
            auto mesure = Synth::BuildBar(0x52C07E1Fu + uint32(prochaine >> 3),
                                          prochaine, 1, true);
            t.pcm = std::move(mesure.Pcm);
            const int trames=t.pcm.Num()/2;
            std::array<float,4> accord{};
            for(int k=0;k<4;++k)
                accord[k]=Synth::ChordToneHz(Synth::ChordForBar(prochaine),ERicocheyChordTone(k),540.f);
            for (int k=0;k<musique::partitions;++k) {
                auto& alt=t.partitions[k];alt.SetNumUninitialized(t.pcm.Num());
                for(int i=0;i<trames;++i) {
                    const auto v=musique::synthese(musique::Morceau(k+1),prochaine,i,trames,frequence,accord);
                    alt[2*i]=int16(std::clamp(v.l,-1.f,1.f)*32767.f);
                    alt[2*i+1]=int16(std::clamp(v.r,-1.f,1.f)*32767.f);
                }
            }
            t.position = 0;
            t.pret.store(true, std::memory_order_release);
            ++prochaine;
        }
    }
}

void envoyer(Ordre ordre) {
    if (!mix.fil.joinable() || mix.gainEffets == 0) return;
    ordre.generation = mix.generation.load();
    {
        std::lock_guard garde(mix.verrou);
        if (mix.ordres.size() >= mix.effets.size()) mix.ordres.pop_front();
        mix.ordres.push_back(ordre);
    }
    mix.reveil.notify_one();
}

void purger() {
    ++mix.generation;
    std::lock_guard garde(mix.verrou);
    mix.ordres.clear();
}

void jouer(Son effet, float force=1, float retrait=0,
           const char* matiere=nullptr, float ouverture=0.18f) {
    Ordre o;
    o.surface = matiere ? &Catalogue::Resolve(matiere) : lieu.surface;
    o.espace = FRicocheyImpactAudio::ComputeAcousticSpace(
        *o.surface, lieu.monde, lieu.longueur, ouverture, true);
    o.effet = effet;
    o.force = force;
    o.retrait = retrait;
    o.graine = HashCombineFast(uint32(lieu.stage+1), uint32(lieu.tick));
    envoyer(o);
}

float profondeur(const FRicocheyStageData& stage, double z) {
    double avant = std::max(0.,stage.Span-z), arriere = std::max(0.,z);
    for (const auto& g : stage.Gates) {
        if (g.Z <= z) arriere = std::min(arriere,z-g.Z);
        else avant = std::min(avant,g.Z-z);
    }
    return float(std::clamp(avant+arriere,600.,12000.));
}

void jouerImpact(const ContactVisuel& contact){
    const auto& g=contact.origine;
    const bool porte=contact.genre==ContactVisuel::Porte;
    Ordre o;
    o.surface=&Catalogue::Resolve(Catalogue::EffectiveToken("plein",g.matiere,g.secteur,0));
    o.espace=FRicocheyImpactAudio::ComputeAcousticSpace(
        *o.surface,lieu.monde,g.longueur,g.ouverture,true);
    o.effet=porte?Son::Gate:g.electrique?Son::Electric:
        contact.genre==ContactVisuel::Casse?Son::Break:Son::Obstacle;
    o.force=porte?.94f:g.electrique?1.f:.86f;
    o.retrait=1.f;
    o.graine=HashCombineFast(uint32(g.secteur+1),uint32(lieu.tick));
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(mix.fil.joinable()&&mix.gainEffets>0.f)++mix.impactsDirects;
#endif
    envoyer(o);
}

void evenement(const FRicocheySimEventRecord& e, bool boost) {
    const auto rebond = [&](Son son, const char* matiere = nullptr) {
        if (lieu.tick - lieu.dernierRebond < 3) return; // au moins 20 ms
        lieu.dernierRebond = lieu.tick;
        jouer(son, son==Son::Cleared ? 0.72f : boost ? 0.82f : 0.62f,0,matiere);
    };
    const bool jalon = e.Combo>0 && e.Combo%5==0;
    switch (e.Type) {
        case Evenement::WallBounce:
            rebond(std::abs(e.Ball.X) >= std::abs(e.Ball.Y) ? Son::WallX : Son::WallY);
            break;
        case Evenement::FarBounce: rebond(Son::FarWall,"chrome_panels"); break;
        case Evenement::PaddleCatch:
            rebond(Son::Paddle,"carbon_fiber");
            if (e.bClutch || e.Aux==int(ERicocheyPaddleCatchQuality::ClutchEdge))
                jouer(Son::Perfect);
            if (jalon) interface(Signal::ComboMilestone);
            break;
        case Evenement::GatePass:
            rebond(Son::Cleared);
            if (jalon) interface(Signal::ComboMilestone);
            break;
        case Evenement::PaddleMiss:
        case Evenement::Timeout: interface(Signal::LifeLost); break;
        case Evenement::PowerUp: interface(Signal::UiConfirm); break;
        case Evenement::ShieldSave: interface(Signal::ComboMilestone); break;
        // Les impacts et la victoire sont traités dans pas() même lorsque
        // la simulation ne les émet pas (bille secondaire ou bonus perce).
        default: break;
    }
}

float limiter(float x) {
    const float amplitude = std::abs(x);
    if (amplitude <= 0.8f) return x;
    return std::copysign(1.f-0.2f*std::exp((0.8f-amplitude)*5.f),x);
}
} // namespace

void volumes(float effets, float musique) {
    if (mix.gainEffets.exchange(std::clamp(effets,0.f,1.f)) > 0 && effets<=0) purger();
    mix.gainMusique = std::clamp(musique,0.f,1.f);
    if(musique<=0.f){mix.phaseJouee=0;mix.gestes=0;}
}

PhaseMusicale phaseMusicale(){
    if(mix.gainMusique.load(std::memory_order_relaxed)<=0.f)return {};
    const uint64 q=mix.phaseJouee.load(std::memory_order_relaxed);
    if(!(q&(uint64(1)<<32)))return {};
    return {float(q&65535u)*(1.f/65536.f),float((q>>16)&65535u)*(1.f/65536.f),
        float((q>>40)&255u)*(1.f/255.f),true,unsigned((q>>33)&15u)};
}

void ambiance(bool enJeu, bool boost, int vies,int arcade) {
    mix.intensite = !enJeu ? 0 : arcade>=0 ? (arcade>=4?3:arcade>=2?2:1) : vies<=2 ? 3 : boost ? 2 : 1;
    if(!enJeu){mix.elan=0;mix.surcouche=musique::Cue::Silence;}
}

void voyage(bool actif,int cibles,int etape,bool arrivee,bool boost,bool inverse,int polarite) {
    if(!actif){
        mix.couchesDemandees.store(0,std::memory_order_relaxed);
        // Dans le menu, aucun pas d'Infini ne viendrait éteindre la phrase.
        if(mix.surcouche.load(std::memory_order_relaxed)==musique::Cue::RelaisTransmission)
            mix.surcouche.store(musique::Cue::Silence,std::memory_order_relaxed);
        lieu.transmission={};
    }
    mix.cap=musique::intention(actif?cibles:-1,actif?etape:0,actif&&arrivee,actif&&inverse,actif?polarite:0);
    (void)boost; // compatibilité : la couche rapide dépend désormais de la vitesse réelle.
}

void infini(int atelier){
    mix.couchesDemandees.store(0,std::memory_order_relaxed);
    mix.cap=musique::intentionInfini(atelier);
}

void filtreBonus(float intensite, ERicocheyPowerUpKind capsule,VarianteCapsule variante,bool confort) {
    using B=ERicocheyPowerUpKind;
    using S=detail::Spectre;
    const bool ganja=capsule==B::Ganja;
    if(ganja)capsule=B::Slow; // même filtre, arrangement uniquement sur la vraie variante
#if defined(RICOCHEY_QA_RADIO_TEMOIN)
    constexpr bool brume=false;
#else
    const bool brume=capsule==B::Fog;
#endif
    const auto spectre=brume?S::Brume:capsule==B::Glue?S::Etirement:capsule==B::Slow?S::Traine:
        capsule==B::Fast?S::Repli:capsule==B::Pierce?S::Prisme:capsule==B::Twin?S::Jumeau:
        capsule==B::Life?S::Sillage:capsule==B::Multi?S::TroisEchos:capsule==B::Bigger?S::Expansion:
        capsule==B::RealiteRouge?S::RealiteRouge:capsule==B::RealiteBleue?S::RealiteBleue:S::Verre;
    const auto dose=confort?0u:unsigned(std::clamp(intensite,0.f,.45f)*(65535.f/.45f)+.5f);
    const auto arrangement=capsule==B::Slow&&(ganja||variante==VarianteCapsule::Ganja)&&dose>0?dubGanja:0u;
    mix.filtre.store((unsigned(spectre)<<16)|dose|arrangement|(confort?dubConfort:0u),std::memory_order_relaxed);
}

void lancer() { jouer(Son::Launch); }
#ifdef RICOCHEY_VIRAGES_LOCAL
void impactVirage(bool raquette,bool porte){
    if(raquette)jouer(Son::Paddle,.72f,0,"carbon_fiber");
    else jouer(porte?Son::Gate:Son::WallX,.62f);
}
void couperVirage(){purger();ambiance(false,false,0);}
#endif

void interface(Signal signal) {
    switch (signal) {
        case Signal::StageClear: jouer(Son::LevelUp,1,0.6f); break;
        case Signal::GameOver: purger(); jouer(Son::GameOver,1,0.6f); break;
        case Signal::LifeLost: jouer(Son::Lose,1,1); break;
        case Signal::ComboMilestone: jouer(Son::Perfect,1,0.6f); break;
        default: {
            Ordre o;
            o.jingle = signal;
            o.graine = 0x0BADB0B1u ^ uint32(lieu.tick);
            envoyer(o);
        }
    }
}

void pas(const Partie& jeu, bool boost, bool reactif) {
    const auto& etat = jeu.etat();
    // Une reprise de stage après défaite conserve son compteur de ticks.
    const bool nouveau = lieu.tick<0 || etat.Tick<lieu.tick
        || (lieu.termine && !jeu.perdu() && !jeu.victoire());
    if (!nouveau && lieu.termine) return;
    const auto& stage = jeu.stage();
    const bool entre=nouveau||lieu.stage!=etat.Stage;
    if (entre) {
        lieu.surface = &Catalogue::Resolve(
            Catalogue::EffectiveToken("plein",stage.Theme.Wall,etat.Stage,0));
        lieu.stage = etat.Stage;
        lieu.dernierRebond = -3;
        if (!nouveau) interface(Signal::StageClear);
    }
    lieu.tick = etat.Tick;
    lieu.monde = jeu.monde();
    lieu.termine = jeu.perdu() || jeu.victoire();
    ambiance(!lieu.termine,boost,etat.Lives,jeu.arcade()?jeu.ciblesArcade():-1);
    using E=ERicocheySimEvent;
    musique::Capteurs c;
    c.actif=reactif&&!jeu.perdu();
    c.vitesse=etat.Speed;c.initial=nouveau;c.poussee=boost;
    c.impact=!jeu.contactsVisuels().IsEmpty();
    c.franchi=entre&&!nouveau;
    c.boss=bossvoyage::estBoss(stage);c.noyaux=jeu.noyauxDetruits();
    // Lire l'ouverture effective du verrou, jamais une échéance supposée.
    const bool sas=jeu.sortieArcade();
    c.ouvert=c.boss?detail::passageBoss(stage,jeu.monde(),jeu.temps()):
        (!lieu.sasVoyage&&sas&&!nouveau);
    lieu.sasVoyage=sas;
    if(c.boss&&!lieu.boss&&entre)c.initial=true;
    lieu.boss=c.boss;
    bool passageReel=false;
    for(const auto& e:jeu.evenements()){
        passageReel|=e.Type==E::GatePass;
        c.rebond|=e.Type==E::WallBounce||e.Type==E::PaddleCatch||e.Type==E::FarBounce;
        c.impact|=e.Type==E::ObstacleHit||e.Type==E::GateHit||e.Type==E::BumperHit;
        c.capsule|=e.Type==E::PowerUp;
        c.franchi|=e.Type==E::GatePass||e.Type==E::Win;
    }
    const auto lecture=lieu.reaction.pas(c);
    // Voyage long uniquement. L'hystérésis de la poussée requiert une
    // vitesse réelle et le boss se tait dès que son passage est praticable.
    const bool enVoyage=c.actif&&jeu.voyageLong()&&!jeu.victoire();
    if(nouveau||!enVoyage)lieu.resteCapsule=0;
    unsigned couches=0;
    if(enVoyage){
        couches=lieu.reaction.poussee?detail::Poussee:detail::Calme;
        if((etat.Stage==0&&jeu.ciblesArcade()<6)||(c.boss&&!c.ouvert))couches|=detail::Objectif;
        // La prise reste mémorisée environ une mesure, même entre deux rappels.
        if(c.capsule)lieu.resteCapsule=int(120*60*Synth::BeatsPerBar/Synth::BeatsPerMinute+.5f);
        if(lieu.resteCapsule>0){couches|=detail::Capsule;--lieu.resteCapsule;}
    }
    mix.couchesDemandees.store(couches,std::memory_order_relaxed);
    mix.elan.store(lecture.elan,std::memory_order_relaxed);
    bool autoriserRelais=c.actif;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    autoriserRelais=autoriserRelais&&lieu.transmissionQA;
#endif
    const auto transmission=lieu.transmission.lire(autoriserRelais,stage.Theme.AtelierMusical,
        entre,passageReel||c.capsule,etat.Tick);
    mix.surcouche.store(lecture.surcouche!=musique::Cue::Silence?lecture.surcouche:transmission,
                        std::memory_order_relaxed);
    if(nouveau||!reactif)mix.gestes.store(0,std::memory_order_relaxed);
    if(lecture.gestes&&mix.gainMusique.load(std::memory_order_relaxed)>0.f)
        mix.gestes.fetch_or(lecture.gestes,std::memory_order_relaxed);
    if (jeu.perdu()) {
        interface(Signal::GameOver);
        return;
    }
    if (nouveau || !jeu.contactsVisuels().IsEmpty() || !jeu.evenements().IsEmpty())
        lieu.longueur = profondeur(stage,etat.Travel+etat.BallDepth);
    // Un seul chemin pour les vrais contacts, même si les indices affichés
    // ont été remis à zéro au changement de secteur. Au plus un impact
    // de sas et un d'obstacle par pas, comme pour les anciennes voix.
    bool sasJoue=false,obstacleJoue=false;
    for(const auto& contact:jeu.contactsVisuels()){
        if(contact.origine.secteur<0)continue;
        bool& joue=contact.genre==ContactVisuel::Porte?sasJoue:obstacleJoue;
        if(!joue){jouerImpact(contact);joue=true;}
    }
    for (const auto& e : jeu.evenements()) evenement(e,boost);
    if (!nouveau && etat.Lives < lieu.vies) jouer(Son::GlassCrack,1,0,"chrome_panels");
    lieu.vies = etat.Lives;
    if (jeu.victoire()) interface(Signal::StageClear);
}

namespace detail {
#if defined(RICOCHEY_QA) && RICOCHEY_QA
void transmissionRelaisQA(bool active){lieu.transmissionQA=active;}
bool lireTransitionVoyageQA(TransitionVoyage& t){return mix.journal.lire(t);}
unsigned pertesTransitionsVoyageQA(){return mix.journal.pertes.load(std::memory_order_relaxed);}
void couchesVoyageQA(bool active){mix.journal.actif.store(active,std::memory_order_relaxed);}
#endif
bool passageBoss(const FRicocheyStageData& stage,FVector2D monde,float temps){
    if(!bossvoyage::estBoss(stage))return false;
    for(const auto& trou:stage.Gates[0].Holes){
        const auto h=FRicocheyLevelPack::EffectiveOpening(trou,temps,monde);
        if(FRicocheyLevelPack::OpeningAdmits(h,FVector2D::ZeroVector,
            FRicocheyOriginalArtSpec::BallGameplayRadius))return true;
    }
    return false;
}
void demarrer() {
    if (mix.fil.joinable()) return;
    mix.fin = false;
    mix.lecture = 0;
    mix.couchesDemandees=0;mix.couchesJouees=0;lieu.resteCapsule=0;
    mix.transport={};mix.analyseBasses={};mix.plan={};mix.passage=mix.division=-1;mix.accent=musique::Action::Rien;
    mix.elanLisse=0;mix.niveauFond=.85f;mix.gestes=0;mix.phaseJouee=0;
    mix.surcouche=musique::Cue::Silence;mix.elan=0;lieu.reaction={};lieu.transmission={};lieu.boss=lieu.sasVoyage=false;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    mix.journal.debut=0;mix.journal.fin=0;mix.journal.pertes=0;mix.journal.actif=true;
    mix.journal.trames=mix.journal.demande=0;mix.journal.cible=0;
    mix.pontsVoyage=0;mix.cuesVoyage=0;mix.accents=0;mix.gestesJoues=0;mix.partitionsJouees=0;mix.impactsDirects=0;
#endif
    mix.retrait = 0;mix.dub={};
    for (auto& t : mix.mesures) t.pret=false;
    for (auto& t : mix.effets) t.pret=false;
    mix.fil = std::thread(synthetiser);
}

void arreter() {
    if (!mix.fil.joinable()) return;
    {
        std::lock_guard garde(mix.verrou);
        mix.fin = true;
        mix.ordres.clear();
    }
    mix.reveil.notify_one();
    mix.fil.join();
}

void publierPhaseJouee(uint64 marqueur){
    mix.phaseJouee.store(marqueur,std::memory_order_relaxed);
}

uint64 melanger(float* sortie, int trames) {
    uint64 phase=0;
    std::fill_n(sortie,2*trames,0.f);
    const float effets = mix.gainEffets.load() / 32768.f;
    for (auto& t : mix.effets) {
        if (!t.pret.load(std::memory_order_acquire)) continue;
        if (t.generation!=mix.generation.load()) {
            t.pret.store(false,std::memory_order_release);
            continue;
        }
        mix.retrait = std::max(mix.retrait,t.retrait);
        t.retrait = 0;
        const int n = t.pcm.Num()/t.canaux;
        for (int i=0; i<trames && t.position<n; ++i,t.position+=t.pas) {
            const int p = int(t.position);
            if (t.canaux==1) {
                // Le timbre 22 050 Hz des impacts est rééchantillonné vers le
                // même flux de sortie que le séquenceur à 48 kHz.
                const float a = t.pcm[p], b = p+1<n ? t.pcm[p+1] : 0;
                const float x = (a + float(t.position-p)*(b-a)) * effets * 0.62f;
                sortie[i*2] += x;
                sortie[i*2+1] += x;
            } else {
                sortie[i*2] += t.pcm[p*2] * effets * 0.88f;
                sortie[i*2+1] += t.pcm[p*2+1] * effets * 0.88f;
            }
        }
        if (t.position>=n) t.pret.store(false,std::memory_order_release);
    }
    const float musique = mix.gainMusique.load()*0.58f/32768.f;
    const float fond=mix.intensite.load(std::memory_order_relaxed)==0?.85f:1.f;
    const float elan=mix.elan.load(std::memory_order_relaxed);
    if(musique<=0){mix.gestes=0;mix.analyseBasses={};mix.dub={};}
    int mesure = mix.lecture.load();
    const unsigned filtre=(musique>0.f||mix.gainEffets.load(std::memory_order_relaxed)>0.f)
        ?mix.filtre.load(std::memory_order_relaxed):0u;
    unsigned demande=mix.couchesDemandees.load(std::memory_order_relaxed);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(!mix.journal.actif.load(std::memory_order_relaxed))demande=0;
    if(demande!=mix.journal.cible){
        mix.journal.cible=demande;
        mix.journal.demande=mix.journal.trames;
    }
    const auto debutBloc=mix.journal.trames;
    mix.journal.trames+=trames;
#endif
    const float distorsion=float(filtre&65535u)*(.45f/65535.f);
    const auto spectre=Spectre((filtre>>16)&255u);
    for (int i=0; i<trames; ++i) {
        const float jeuGauche=sortie[i*2],jeuDroite=sortie[i*2+1];
        float tempsFiltre=-1.f, periodeFiltre=.49f;
        auto& t = mix.mesures[mesure % mix.mesures.size()];
        if (musique>0 && t.pret.load(std::memory_order_acquire)) {
            mix.niveauFond+=(fond-mix.niveauFond)*.00072f;
            mix.elanLisse+=(elan-mix.elanLisse)*.00053f;
            const float gain = musique*mix.niveauFond*(1-0.45f*mix.retrait);
            const int p = int(t.position)*2;
            const int index=int(t.position), tramesBar=t.pcm.Num()/2;
            if(distorsion>0.f){
                tempsFiltre=float((index*4)%tramesBar)/float(tramesBar);
                periodeFiltre=float(tramesBar)/float(4*frequence);
            }
            if(mix.passage!=mesure){
                mix.passage=mesure;mix.division=-1;
                const auto combat=mix.surcouche.load(std::memory_order_relaxed);
                mix.plan=mix.transport.mesure(combat!=musique::Cue::Silence?combat:mix.cap.load(std::memory_order_relaxed));
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                if(mix.plan.pont)mix.pontsVoyage.fetch_add(1,std::memory_order_relaxed);
                mix.cuesVoyage.fetch_or(1u<<unsigned(mix.plan.arrivee),std::memory_order_relaxed);
                mix.partitionsJouees.fetch_or(musique::bitMorceau(musique::morceau(mix.plan.arrivee)),
                    std::memory_order_relaxed);
#endif
                const int accord=Synth::ChordForBar(mesure);
                for(int k=0;k<4;++k)mix.accord[k]=Synth::ChordToneHz(accord,ERicocheyChordTone(k),540.f);
            }
            const int ancienne=musique::piste(musique::morceau(mix.plan.depart));
            const int nouvelle=musique::piste(musique::morceau(mix.plan.arrivee));
            const float pont=ancienne!=nouvelle?musique::lisse(float(index)/(tramesBar-1)):0.f;
            const auto partition=[&](int k,int canal) {
                return k<0?float(t.pcm[p+canal]):
                    t.partitions[k][p+canal]*.98f+t.pcm[p+canal]*.19f;
            };
            const auto dub=mix.dub.pas(index,tramesBar,frequence,mix.accord,(filtre&dubGanja)!=0,(filtre&dubConfort)!=0);
            const float fondDub=mix.dub.fond();
            float signalMusical=0.f;
            for(int canal=0;canal<2;++canal){
                const float avant=partition(ancienne,canal);
                const float sample=pont>0.f?std::lerp(avant,partition(nouvelle,canal),pont):avant;
                sortie[i*2+canal]+=gain*sample*fondDub;
                signalMusical+=sample;
            }
            const auto grille=musique::subdivision(index,tramesBar);
            // Changement à la croche sur le transport qui alimente réellement
            // le PCM. Le retrait du mode coupe tout apport dès le premier bloc.
            if(mix.couchesJouees!=demande&&(!demande||(grille.local==0&&grille.index%2==0))){
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                mix.journal.ajouter({mix.journal.demande,debutBloc+i,mix.couchesJouees,demande,
                                     mesure,index,tramesBar});
#endif
                mix.couchesJouees=demande;
            }
            if(mix.division!=grille.index){
                mix.division=grille.index;
                mix.accent=musique::choisir(mix.gestes.exchange(0,std::memory_order_relaxed));
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                if(mix.accent!=musique::Action::Rien){
                    mix.accents.fetch_add(1,std::memory_order_relaxed);
                    mix.gestesJoues.fetch_or(musique::bit(mix.accent),std::memory_order_relaxed);
                }
#endif
            }
            const float accompagnement=musique::mixe(mix.plan,index,tramesBar,frequence,mix.accord,mix.elanLisse)*mix.dub.accompagnement();
            const float ponctuation=musique::accent(mix.accent,grille,frequence,mix.accord);
            const float ajustement=.88f*gain*32768.f;
            sortie[i*2]+=(accompagnement*.92f+ponctuation)*ajustement;
            sortie[i*2+1]+=(accompagnement+ponctuation*.91f)*ajustement;
            sortie[i*2]+=dub.gauche*ajustement;
            sortie[i*2+1]+=dub.droite*ajustement;
            // Mesure du bus musical avant volume général. Le grave des voix
            // réellement mélangées suit lui aussi le retrait pendant le Dub.
            float spectreJoue=signalMusical*(.5f/32768.f)*fondDub+.44f*(dub.gauche+dub.droite);
            if(mix.couchesJouees){
                const auto v=jouerCouches(mix.couchesJouees,mesure,index,tramesBar,grille,mix.accord);
                const float l=v.l*mix.dub.accompagnement(),r=v.r*mix.dub.accompagnement();
                sortie[i*2]+=l*ajustement;
                sortie[i*2+1]+=r*ajustement;
                spectreJoue+=.44f*(l+r);
            }
            const float energieBasses=mix.analyseBasses.pas(spectreJoue);
            // Phase quantifiée sur 16 bits par champ, au dernier
            // échantillon calculé. La sortie la publie après lecture.
            const uint64 sousMesure=(uint64(index)*65536u)/unsigned(tramesBar);
            const uint64 sousTemps=((uint64(index)*4u%unsigned(tramesBar))*65536u)/unsigned(tramesBar);
            phase=(uint64(std::clamp(energieBasses,0.f,1.f)*255.f+.5f)<<40)|
                (uint64(mix.couchesJouees)<<33)|(uint64(1)<<32)|(sousMesure<<16)|sousTemps;
            if (++t.position >= t.pcm.Num()/2) {
                t.pret.store(false,std::memory_order_release);
                mix.lecture = ++mesure;
            }
        }else phase=0;
        mix.retrait = std::max(0.f,mix.retrait-1.f/(0.6f*frequence));
        // Traitement local uniquement. Échos croisés et réfractions
        // stéréo, puis le même limiteur de sortie que le signal sec.
        const auto humide=mix.mirage.pas({sortie[i*2],sortie[i*2+1]},distorsion,frequence,spectre,
            tempsFiltre,periodeFiltre,jeuGauche,jeuDroite);
        sortie[i*2] = limiter(humide.gauche);
        sortie[i*2+1] = limiter(humide.droite);
    }
    return phase;
}
#if defined(RICOCHEY_QA) && RICOCHEY_QA
bool musiquePreteQA(int trames){
    const int i=mix.lecture.load();
    auto& t=mix.mesures[i%mix.mesures.size()];
    if(!t.pret.load(std::memory_order_acquire))return false;
    const auto reste=t.pcm.Num()/2-int(t.position);
    if(reste>=trames)return true;
    const auto& suivante=mix.mesures[(i+1)%mix.mesures.size()];
    return suivante.pret.load(std::memory_order_acquire)&&suivante.pcm.Num()/2>=trames-reste;
}
unsigned impactsDirectsQA(){return mix.impactsDirects;}
bool voixPreteQA(){
    return std::any_of(mix.effets.begin(),mix.effets.end(),[](const auto& t){
        return t.pret.load(std::memory_order_acquire);
    });
}
MesuresVoyage mesuresVoyage(){
    return {mix.pontsVoyage.load(std::memory_order_relaxed),mix.cuesVoyage.load(std::memory_order_relaxed),
        mix.accents.load(std::memory_order_relaxed),mix.gestesJoues.load(std::memory_order_relaxed),
        mix.partitionsJouees.load(std::memory_order_relaxed)};
}
#endif
} // namespace detail
} // namespace son

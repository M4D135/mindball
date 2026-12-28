// La partie de l'essai « Trip ». Inclus à la fin de Partie.cpp.
// La vraie simulation joue ; ce fichier lit ses évènements, écrit la règle
// (trip::courant()) et pose en retour les deux lois : allure de la boule (Dub),
// vitres jumelles (Prisme). Aucun appel de rendu ni de son ici.

#include "Matiere.hpp"

namespace baies {
struct Echelle { float trou,obstacle;bool fini; };
struct Figer {float x,y,largeur,hauteur,mondeX,mondeY;bool triangle;};
using Mur = jeutrip::Etat::Mur;
static_assert(sizeof(Echelle)==12&&sizeof(Figer)==28&&sizeof(Mur)==24);
extern "C" Echelle trip_murs_envol(float&,float);
extern "C" Echelle trip_murs_retour(float&,float);
extern "C" float trip_mur_figer(Figer&);
extern "C" float trip_mur_etape(Mur&,float,float);
using Patience = jeutrip::Etat::Patience;
static_assert(sizeof(Patience)==24&&offsetof(Patience,impacts)==8&&offsetof(Patience,hauteur)==20);
extern "C" void trip_patience(Patience&,std::uint64_t,bool,bool,float,float,float&,float&);
static_assert(offsetof(Mur,age)==8&&offsetof(Mur,touche)==20);
static_assert(offsetof(Echelle,fini)==8&&offsetof(Figer,triangle)==24);
// Valeurs partagées avec murs/ouvertures.rs.
static_assert(BallRadius==40.f&&jeutrip::kOuverture==5.f&&jeutrip::kOuvreEn==.45f);
static_assert(jeutrip::kOuvrePres==380.f&&jeutrip::kFranchit==1250.f&&jeutrip::kMursReviennent==1.1f);
}

bool Partie::demarrerTrip(bool encore)
{
    using namespace jeutrip;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    JournalPresentationQA=false;
#endif
    Essai.reset();
    Trip={};Trip.actif=true;
    Trip.absent=std::getenv("TRIP_ABSENT")!=nullptr; // essais : personne aux commandes
    Trip.fonce=std::getenv("TRIP_FONCE")!=nullptr;   // essais : avance tenue en permanence
    if(const char* n=std::getenv("TRIP_RATE"))Trip.rateUnSur=std::max(0,std::atoi(n)); // essais : une boule sur n ratée
    Trip.fuit=std::getenv("TRIP_FUIT")!=nullptr;     // essais : toutes les boules ratées
    uint64 graine=kGraine;
    if(auHasard()){
        try{std::random_device rd;graine=(uint64(rd())<<32)^uint64(rd());}
        catch(...){graine=kGraine^uint64(std::chrono::steady_clock::now().time_since_epoch().count());}
    }
    Trip.graine=graine;
    Trip.tirage=std::uint32_t(graine^(graine>>32));
    if(!Trip.tirage)Trip.tirage=2463534242u;
    Trip.premier=auHasard()&&((graine>>7)&1u)?trip::Genre::Dub:trip::Genre::Prisme;
    const bool mauvais=encore&&trip::courant().dernier==trip::Genre::Enfer&&!trip::courant().matin; // la nuit d'avant a fini dans un bad trip
    trip::partir(trip::courant(),encore);
    {static const char* sans=std::getenv("TRIP_GARDIENS");trip::courant().gardiens=!sans||std::strcmp(sans,"non")!=0;
     static const char* heures=std::getenv("TRIP_NUIT");trip::courant().aube=heures?std::atoi(heures):nuit::kHeures;} // TRIP_NUIT : une nuit plus courte ; 0, sans fin
    nuit::recommencer(Trip.aventure.laNuit);Trip.aventure.recordAvant=jeutrip::livre().record;Trip.aventure.bonus.cherte=nuit::cherteNuit(jeutrip::livre().nuits);
    // essais : le voyage sans gardiens
    if(auHasard())trip::courant().decalage=int(graine%12ULL);
    if(const char* l=std::getenv("TRIP_LIEU")){trip::courant().decalage=std::max(0,std::atoi(l))%12;trip::courant().lieuImpose=true;} // essais : le premier lieu de chaque trip
    {static const char* s=std::getenv("TRIP_SCENE");auto& c=trip::courant();c.scene=s?std::atoi(s)%trip::kScenes:trip::chezLui(c,Trip.premier,mauvais);} // TRIP_SCENE : où il est vraiment
    PointVoyageLoot.reset();
    LootEnVol=VitrineDemoLoot=Presentation90=false;
    // TRIP_SECTION=<n> : départ dans une autre section, pour les photos.
    const char* depuis=std::getenv("TRIP_SECTION");
    GraineInfini=Trip.graine;PositionInfini=depuis?uint64(std::clamp(std::atoi(depuis),kPremiere,1000)):uint64(kPremiere);DifficulteInfini=jeutrip::difficulte;
    LevelPack=FRicocheyLevelPack{};
    LevelPack.Title=TRIP_NOM;
    LevelPack.Stages.Add(sectionTrip(PositionInfini,false,GraineInfini));
    LevelPack.Stages.Add(sectionTrip(PositionInfini+1,false,GraineInfini));
    CurrentStageIndex=0;
    SalleArcade=SortieArcade=ChargeExpiree=false;OuvertureArcade=0;
    Boost=0;Victoire=false;PorteTouchee=ObstacleTouche=-1;ChocCoqueTick=OuvertureBossTick=0;
    ContactsVisuels.Reset();PoseForcee=false;
    Simulation.SetDifficulty(1);
    // Graine de référence des replays, indépendante du titre du jeu.
    Simulation.ResetFromSeed(0x691f2db9u,ERicocheyRunMode::Infinite,Bareme);
    Simulation.SetWorldHalfExtents(DemiMonde);
    auto& lois=Simulation.loisTrip();
    lois={};lois.actif=true;lois.tenue=kTenueDepart;lois.palier=kPalier;
    lois.vitesse=Trip.vitesse;lois.vitre=kDepart.vitre;lois.angle=kDepart.angle;
    Simulation.ResetStage(kPremiere,false);
    // La première balle se joue dans le couloir commun.
    Simulation.tenirBouleTrip();
    ResetGateTraversalState();
    return true;
}

namespace jeutrip {
// Un duel par lieu. Les huit salles se répartissent sur les deux premières
// ambiances. En Enfer la montée mène directement au duel.
struct EtapeDemo { trip::Genre genre; int lieu, duel, salle; };
inline constexpr EtapeDemo parcours[]={
    {trip::Genre::Prisme,0,2,11},{trip::Genre::Dub,0,0,10},{trip::Genre::Enfer,0,8,-1},
    {trip::Genre::Prisme,1,3,12},{trip::Genre::Dub,1,1,13},{trip::Genre::Enfer,1,18,-1},
    {trip::Genre::Prisme,2,4,14},{trip::Genre::Dub,2,5,15},{trip::Genre::Enfer,2,9,-1},
    {trip::Genre::Prisme,3,6,16},{trip::Genre::Dub,3,7,17}
};
}

bool Partie::demarrerTripParcoursDemo()
{
    jeutrip::presenter(true);
    jeutrip::auHasard()=false;
    if(!demarrerTrip(false))return false;
    Trip.parcoursDemo=true;
    // Le préchargement Metal demande les mêmes variantes que le pilote.
    auto& e=trip::courant();
    e.decalage=0;
    e.lieuImpose=true;
    e.aube=int(std::size(jeutrip::parcours));
    return true;
}

void Partie::filtrerObjetsDemoTrip()
{
    if(Trip.aucunObjet())return;
    const auto& e=trip::courant();
    if(e.phase==trip::Phase::Montee){
        Trip.objets={}; // pas de bifurcation en pleine montée
        return;
    }
    const int idx=e.voyages+(e.phase==trip::Phase::Envol);
    if(idx<0||idx>=int(std::size(jeutrip::parcours)))return;
    const auto& voulu=jeutrip::parcours[idx];
    if(!trip::lieuPret(voulu.genre,voulu.lieu)){
        Trip.objets={}; // laisser le lieu se préparer avant de proposer la prise
        return;
    }
    // Une seule proposition à la fois, que le pilote doit réellement attraper.
    auto& objets=Trip.objets;
    const int cote=objets[0].genre==trip::Genre::Aucun||objets[1].genre==voulu.genre?1:0;
    objets[cote].genre=voulu.genre;
    objets[cote].variante=voulu.lieu;
    objets[1-cote]={};
}

void Partie::appelerObjetTrip(trip::Genre genre)
{
    const auto& e=trip::courant();
    if(!Trip.actif||Trip.aventure.occupe()||trip::horsJeu(e)||e.phase==trip::Phase::Retour)return;
    if(e.phase==trip::Phase::Envol&&trip::derniere(e))return;
    // Même pour une touche d'essai, seul le contact changera le monde.
    jeutrip::appeler(Trip,genre,float(etat().Travel));
}

void Partie::decalerTrip(float span)
{
    // Changement de section : la profondeur repart de zéro, les ondes et les objets suivent.
    trip::courant().chemin+=span;
    for(auto& f:trip::courant().fronts)if(f.rayon>=0)f.z-=span;
    for(auto& o:Trip.objets)o.z-=span;
    for(auto& a:Trip.anneaux)if(a.la)a.z-=span;
    Trip.fantome.z-=span;Trip.tour.z-=span;Trip.appelZ-=span;Trip.verrouZ-=span;
    for(auto& trace:Trip.traces)trace.z-=span;
    jeutrip::trip_recaler_eclats(Trip.eclats.data(),span);
}

// La fin : il est aspiré en arrière. On remet du couloir vide derrière lui, on ôte
// les cloisons déjà passées, et seule la caméra recule (reculTrip) : la partie ne bouge plus.
void Partie::preparerFinTrip()
{
    if(PositionInfini==0)return;
    const double oeil=etat().Travel-focale(true);
    auto& ici=LevelPack.Stage(CurrentStageIndex);
    for(int i=ici.Gates.Num()-1;i>=0;--i)
        if(ici.Gates[i].Z<oeil+120.)ici.Gates.RemoveAt(i);
    for(int i=ici.Obstacles.Num()-1;i>=0;--i) // les comptes des obstacles repartent à zéro plus bas : ceux qui sont cassés ne reviennent pas
        if(casse(i)||ici.Obstacles[i].Z<oeil+120.)ici.Obstacles.RemoveAt(i);
    auto& avant=LevelPack.Stage(1-CurrentStageIndex);
    avant=sectionTrip(--PositionInfini,true,GraineInfini);
    avant.Span=jeutrip::kReculFin;
    CurrentStageIndex=1-CurrentStageIndex;
    auto& b=Simulation.etatEssai();
    b.Travel+=avant.Span;b.Stage=int(std::min<uint64>(PositionInfini,1000000000));
    decalerTrip(-avant.Span);
    PorteTouchee=ObstacleTouche=-1;
    ResetGateTraversalState();
}

float Partie::reculTrip(bool confort) const
{
    const auto& e=trip::courant();
    if(!Trip.actif||confort||e.phase!=trip::Phase::Fin||e.matin)return 0.f;
    return std::min(trip::recul(e.fin),std::max(0.f,float(etat().Travel)-focale(true)-40.f));
}

namespace trip {
struct Conduite {
    float prise, vitesseBoule, portage, minimum, suivi, vitesse, depart;
    bool ruee, occupe, confort, collee, lancee, avance, pousse, lancer;
    float allure, rythme, croisiere, acceleration;
    int vitres;
};
static_assert(sizeof(Conduite)==56 && offsetof(Conduite, lancee)==32 && offsetof(Conduite, vitres)==52);
extern "C" void trip_conduire(const Etat&, Conduite&);
}

void Partie::avantPasTrip(FRicocheyInputFrame& commandes)
{
    using Lois = FRicocheySimulation::LoisTrip;
    const auto& e=trip::courant();
    const auto& s=etat();
    auto& lois=Simulation.loisTrip();
    trip::Conduite c{
        Trip.prise, float(s.BallDepthVelocity), Lois::portage(s.Speed), Lois::avanceMinimale,
        Lois::suivi(s.BallDepth), s.Speed, jeutrip::kDepart.vitesse*jeutrip::elanVoyages(e.voyages),
        Trip.ruee>0.f, Trip.aventure.occupe(), jeutrip::enConfort(), s.bBallStuck,
        Trip.lancee, commandes.bAdvance, commandes.bBoost, commandes.bLaunch, 0.f, 0.f, 0.f, 0.f, 0
    };
    lois.route={};
    if(!jeutrip::enConfort()&&!Trip.aventure.occupe()&&!trip::horsJeu(e)){
        const auto* apres=suivant();
        const float span=stage().Span;
        const float prochain=apres?jeutrip::debutCourbe(apres->Span):0.f;
        lois.route={s.Travel,jeutrip::debutCourbe(span),prochain>0.f?span+prochain:0.f,
                    unsigned(1+PositionInfini%4)};
    }
    trip::trip_conduire(e,c);
    Trip.vitesse=lois.vitesse=c.allure;
    lois.rythme=c.rythme*(jeutrip::difficulte==0?.86f:jeutrip::difficulte==2?1.12f:1.f);
    lois.vitres=c.vitres;
    lois.abri=Trip.abri;
    lois.croisiere=c.croisiere*(jeutrip::rapide&&!Trip.aventure.occupe()?1.22f:1.f);
    lois.acceleration=c.acceleration;
    // La vitre freine devant la première ouverture encore à franchir.
    // La limite s'applique à la course, jamais à la vitesse de la bille.
    Trip.traversees.fill(0);
    Trip.verrou=false;
    Trip.verrouCle=0;
    if(!Trip.ouvrir&&!Trip.abri&&!Trip.aventure.occupe()&&!trip::horsJeu(e)
       &&e.phase!=trip::Phase::Envol&&e.phase!=trip::Phase::Retour){
        double libre=1.e9;
        for(int k=0;k<2;++k){
            const auto* section=k?suivant():&stage();
            if(!section)continue;
            for(int i=0;i<section->Gates.Num();++i){
                const auto& g=section->Gates[i];
                const double d=(k?stage().Span:0.)+g.Z-s.Travel;
                if(d<0.||d>=libre||g.Holes.IsEmpty())continue;
                const auto cle=(PositionInfini+k)*64ULL+std::uint64_t(i)+1ULL;
                if(!jeutrip::murOuvert(Trip,cle)){libre=d;Trip.verrouCle=cle;}
            }
        }
        Trip.verrou=libre<=825.;
        if(Trip.verrou)Trip.verrouZ=float(s.Travel+libre);
        if(libre<2200.){
            const double marge=std::max(0.,libre-670.);
            const double vitesse=std::sqrt(2.*2600.*marge);
            const double but=s.Travel+std::min(marge,vitesse*FRicocheySimulation::FixedDeltaSeconds);
            if(commandes.TravelLimit<0.||but<commandes.TravelLimit)commandes.TravelLimit=but;
        }
    }
    Trip.lancee=c.lancee;
    commandes.bAdvance=c.avance;
    commandes.bBoost=c.pousse;
    commandes.bLaunch=c.lancer;
    if(trip::horsJeu(e)){
        if(e.sortie<1.f)Simulation.etatEssai().StuckHoldTime=0.f;
        else lois.attente=1.e9f;
    }
}

// Un choc replace la boule contre la face touchée : entre deux obstacles voisins, elle pouvait ainsi changer de côté
// sans que le moteur le note, puis entrer dans le second sans le heurter. Loin d'une épaisseur, on relit sa vraie place.
void Partie::recalerTraverseesTrip(const FRicocheySimulationState& s, bool releve)
{
    if(s.bBallStuck||s.bServiceDiffere)return;
    const double z=s.Travel+s.BallDepth;
    const auto caler=[&](auto& bornes,auto& etats,const auto& pieces,double base,auto epaisseur){
        const int n=etats.Num();
        if(!n||n!=pieces.Num())return;
        if(bornes.size()!=size_t(n)){
            bornes.resize(size_t(n));
            for(int i=0;i<n;++i){
                const double face=base+pieces[i].Z;
                bornes[i]={face-BallRadius-.01,face+epaisseur(pieces[i])+BallRadius+.01};
            }
        }
        traversee::trip_recaler_passages(etats.GetData(),bornes.data(),n,z,releve,s.BallDepthVelocity>0.f);
    };
    const auto section=[&](BornesTrip& bornes,const FRicocheyStageData& niveau,double base,TArray<uint8>& portes,TArray<uint8>& obstacles){
        caler(bornes.portes,portes,niveau.Gates,base,[](const auto& g){return std::clamp(g.Thickness,40.f,700.f);});
        caler(bornes.obstacles,obstacles,niveau.Obstacles,base,[](const auto& o){return std::clamp(o.Depth,10.f,700.f);});
    };
    section(iciTrip,stage(),0.,GateTraversalStates,ObstacleTraversalStates);
    if(const auto* apres=suivant();apres&&Apercu.indice==indiceSuivant())
        section(suiteTrip,*apres,stage().Span,Apercu.Portes,Apercu.Obstacles);
}

namespace jeutrip {
struct Detour { float x,y,dx=0.f,dy=0.f; };
static_assert(sizeof(Detour)==16);
extern "C" void trip_detour_mur(Detour&,float,int,float,float,float,float,float,float,float);
extern "C" void trip_detour_obstacle(Detour&,float,float,float,float,float);
}

// Un objet qui vient passe par l'ouverture des murs et entre les obstacles. Son détour ne dépend que de sa
// place : il est continu, et nul loin de tout.
void Partie::detourTrip(jeutrip::Objet& o) const
{
    const auto m=monde();
    jeutrip::Detour route{o.x-o.dx,o.y-o.dy};
    for(const auto& [niveau,origine]:{std::pair{&stage(),0.},std::pair{suivant(),double(stage().Span)}}){
        if(!niveau)continue;
        for(const auto& g:niveau->Gates){
            if(g.Holes.IsEmpty())continue;
            const float milieu=float(origine)+g.Z+.5f*g.Thickness,k=(520.f-std::abs(o.z-milieu))/(420.f-.5f*g.Thickness);
            if(k<=0.f)continue;
            const auto h=FRicocheyLevelPack::EffectiveOpening(g.Holes[0],temps(),m);
            const int forme=FRicocheyLevelPack::OpeningShape(h);
            const float cibleY=h.Shape=="triangle"?h.Y+.16f*h.Height:h.Y;
            trip_detour_mur(route,k,forme,h.X,h.Y,cibleY,h.Width,h.Height,
                            forme?0.f:FRicocheyLevelPack::OpeningCornerRadius(h),h.Rotation);
        }
        for(int i=0;i<niveau->Obstacles.Num();++i){
            if(casse(i,origine!=0.))continue;
            const auto& b=niveau->Obstacles[i];
            const float milieu=float(origine)+b.Z+.5f*b.Depth,k=(420.f-std::abs(o.z-milieu))/330.f;
            if(k<=0.f)continue;
            const auto c=FRicocheyLevelPack::EffectiveObstacleCenter(b,temps(),m);
            trip_detour_obstacle(route,k,float(c.X),float(c.Y),b.Width,b.Height);
        }
    }
    o.x+=route.dx-o.dx;o.y+=route.dy-o.dy;o.dx=route.dx;o.dy=route.dy;
}

// Un obstacle cassé part en morceaux, dans la même matière que lui (dessinés par DessinTrip.hpp).
void Partie::eclaterTrip(float x,float y,float z,float large,float haut,float profond)
{
    auto& t=Trip;
    jeutrip::trip_eclater(t.eclats.data(),t.prochainEclat,etat().Tick,{x,y,z,large,haut,profond});
    t.eclatsActifs=true;
    ++t.bilan.casses;
    bonus::payer(t.aventure.bonus,1);trouvailleTrip(x,y,z);
    static const bool dire=std::getenv("TRIP_ECLATS")!=nullptr; // essais : quand les obstacles cassent, pour les photographier
    if(dire)std::printf("obstacle cassé à %.2f s, à %.0f cm de la vitre\n",t.temps,z-float(etat().Travel));
}

namespace trip {
struct SuitePas {
    float pose;
    bool preparerFin,choc,voyage,onde,envol,atterrir,proteger,servir;
};
struct RepriseMurs {
    double seuilMur,seuilObstacle;
    float position,cote;
    bool suivante,flancs;
};
static_assert(sizeof(SuitePas)==12 && offsetof(SuitePas,servir)==11);
static_assert(sizeof(RepriseMurs)==32 && offsetof(RepriseMurs,suivante)==24);
extern "C" RepriseMurs trip_reprise_murs(double pose,double span,int voyages);
}

// Il va se poser après un sommet. L'image ne montre encore que l'autre monde : devant l'endroit où il est,
// un mur percé en face à 1700 cm, puis tout le reste à partir de 2600 cm. Les murs se referment en une seconde (apresPasTrip).
void Partie::remurerTrip()
{
    using namespace jeutrip;
    static_assert(murstrip::kDevantMur==215.f);
    const double span=stage().Span;
    const auto retour=trip::trip_reprise_murs(etat().Travel,span,trip::courant().voyages);
    for(int k=0;k<2;++k){
        const double base=k?span:0.;
        auto s=sectionTrip(PositionInfini+uint64(k),false,GraineInfini);
        for(int i=s.Gates.Num()-1;i>=0;--i)if(base+s.Gates[i].Z<retour.seuilMur)s.Gates.RemoveAt(i);
        for(int i=s.Obstacles.Num()-1;i>=0;--i)if(base+s.Obstacles[i].Z<retour.seuilObstacle)s.Obstacles.RemoveAt(i);
        if((k!=0)==retour.suivante){
            const auto z=retour.position,cote=retour.cote;
            s.Gates.insert(s.Gates.begin(),murstrip::mur("trip-mur-retour",z,cote<0.f?"rect":"round",cote*62.f,0.f,560.f,420.f));
            if(retour.flancs)murstrip::flanquer(s,z-murstrip::kDevantMur,-cote,trip::courant().voyages);
        }
        LevelPack.Stage(k?1-CurrentStageIndex:CurrentStageIndex)=s;
    }
    Trip.ouvrir=false;Trip.murs.clear();Trip.heurtes.clear();Trip.patience={};
    Trip.refermer=0.f;Trip.refermerJusqua=PositionInfini+1;Trip.ouverture=1.f;
    ResetGateTraversalState();
}

// Dans l'épaisseur d'une cloison, la boule rebondit sur les bords de l'ouverture au lieu d'entrer
// dans la matière. (Le moteur la renvoyait alors d'avant en arrière à chaque pas, le temps qu'elle
// traverse le mur de côté.) Une ouverture qui bouge l'emporte avec elle.
void Partie::bordsOuvertureTrip(const FRicocheySimulationState& avant)
{
    auto& b=Simulation.etatEssai();
    if(avant.bBallStuck||b.bBallStuck||avant.bServiceDiffere||b.bServiceDiffere||avant.Stage!=b.Stage)return;
    constexpr double dt=FRicocheySimulation::FixedDeltaSeconds;
    const auto m=monde();
    const double w=std::max(40.,m.X-BallRadius),h=std::max(40.,m.Y-BallRadius);
    const double z0=avant.Travel+avant.BallDepth,z1=b.Travel+b.BallDepth;
    for(const auto& [niveau,origine]:{std::pair{&stage(),0.},std::pair{suivant(),double(stage().Span)}}){
        if(!niveau)continue;
        for(const auto& g:niveau->Gates){
            if(g.Holes.IsEmpty())continue;
            const double face=origine+g.Z-BallRadius,dos=origine+g.Z+std::clamp(g.Thickness,40.f,700.f)+BallRadius;
            if(z0<=face||z0>=dos||z1<=face||z1>=dos)continue;
            const cordes::Decoupes trous(g.Holes);
            traversee::Bord bord{avant.Ball,b.Ball,b.BallVelocity,b.BallSpin,{w,h},
                                  {float(m.X),float(m.Y)},{float(avant.Tick*dt),float(b.Tick*dt)}};
            if(traversee::trip_bord(bord,trous.data(),trous.n)){
                b.Ball=bord.arrivee;
                b.BallVelocity=bord.vitesse;
                b.BallSpin=bord.effet;
                Simulation.RegisterGateHit(false);
            }
            return;
        }
    }
}

namespace jeutrip {
extern "C" bool trip_percee(trip::Etat&,unsigned&,float,float,bool,bool,bool);
extern "C" bool trip_rate_nuit(trip::Etat&,int&,int&,float,float,float);

struct Course {
    float dt, plan, devant, largeur, vitesse, vx, vy, demi;
    float bx, by, profondeur, relative, focale, pose;
    float attente, prise;
    int choix, embranchement;
    bool bloque, service, abri, occupe, lancee, choixVol;
};
static_assert(sizeof(Objet)==52 && offsetof(Objet,passe)==24 && offsetof(Objet,ex)==28 && offsetof(Objet,cote)==48);
static_assert(sizeof(Course)==80 && offsetof(Course,attente)==56 && offsetof(Course,choix)==64 && offsetof(Course,choixVol)==77);
using DetourObjet = void (*)(const void*,Objet&);
using LieuDisponible = bool (*)(int,int);
extern "C" bool trip_objets(trip::Etat&, Course&, Objet*, const void*, DetourObjet, LieuDisponible);

extern "C" trip::SuitePas trip_pas_couloir(trip::Etat&,const Course&,trip::Phase,int,float,float);

struct PriseAnneau { float x, y; int rang; };
struct Guirlande {
    float dt, plan, distance, vx, vy, mx, my;
    bool photo, disponible;
    std::uint32_t tirage;
    int rang;
    float prochain, ruee;
    float elan = 0.f;
    int manques = 0, nombre = 0, reports = 0;
    PriseAnneau prises[4]{};
};
static_assert(sizeof(Anneau)==24 && offsetof(Anneau,la)==20 && offsetof(Anneau,passe)==21);
static_assert(sizeof(Guirlande)==112 && offsetof(Guirlande,tirage)==32 && offsetof(Guirlande,prises)==64);
using PassageAnneau = bool (*)(const void*,float,float,float);
extern "C" void trip_anneaux(const trip::Etat&, Guirlande&, Anneau*, const void*, PassageAnneau);
}

namespace suivi {
using Etat=jeutrip::Etat;
struct Appui { float x,y; bool jumelle; };
struct Pas { Etat::Trace trace; float profondeur,vitesse; bool mesurer,mur,solide; };
struct Mesure { float vitesse; bool mur,obstacle; };
static_assert(sizeof(Etat::Trace)==16 && offsetof(Etat::Trace,vol)==12);
static_assert(sizeof(Etat::Tour)==16 && offsetof(Etat::Tour,age)==12);
static_assert(sizeof(Etat::Fantome)==28 && offsetof(Etat::Fantome,reste)==24);
static_assert(sizeof(Appui)==12 && offsetof(Appui,jumelle)==8);
static_assert(sizeof(Pas)==28 && offsetof(Pas,mesurer)==24);
static_assert(sizeof(Mesure)==8 && offsetof(Mesure,mur)==4);
extern "C" Appui trip_appui(float,float,float,float,float);
extern "C" void trip_perte(Etat::Fantome&,const Etat::Trace (&)[2],float,float,float);
extern "C" Mesure trip_suivre(Etat::Fantome&,Etat::Trace (&)[2],Etat::Tour&,const Pas&);
}

void Partie::apresPasTrip()
{
    using namespace jeutrip;
    using P=trip::Phase;using G=trip::Genre;using E=ERicocheySimEvent;
    constexpr float dt=float(FRicocheySimulation::FixedDeltaSeconds);
    auto& e=trip::courant();
    auto& t=Trip;
    const int voyagesAvant=e.voyages;
    const float palierAvant=e.palier;
    const float finAvant=e.fin;
    t.signaux.clear();
    t.aventure.percee.age+=dt;
    t.temps+=dt;
    const auto& s=etat();
    const auto m=monde();
    const float demi=demiRaquette();
    const float w=float(std::max(40.,m.X-BallRadius)),h=float(std::max(40.,m.Y-BallRadius));
    const float plan=float(s.Travel)+FRicocheyOriginalArtSpec::PaddleDepth;
    // Centre de la vitre dans le repère du rendu (y vers le bas).
    const float vx=float(s.Paddle.X*std::max(40.,m.X-demi)),vy=float(-s.Paddle.Y*std::max(40.,m.Y-demi));
    AnimationVitre animation{t.ruee,t.passage,t.largeur,t.vive,t.vitreX,t.vitreY,t.allure};
    static_assert(FRicocheySimulation::FixedDeltaSeconds==1./120.);
    trip_ecran(animation,s.Speed,trip::horsJeu(e),vx,vy);
    t.ruee=animation.ruee;t.passage=animation.passage;t.largeur=animation.largeur;
    t.vive=animation.vive;t.vitreX=animation.vitreX;t.vitreY=animation.vitreY;t.allure=animation.allure;

    // 1. La règle : un vrai renvoi fait monter, un raté défait.
    bool renvoi=false;
    for(const auto& ev:evenements()){
        const float x=float(ev.Ball.X)*w,y=-float(ev.Ball.Y)*h;
        if(ev.Type==E::PaddleCatch||ev.Type==E::PaddleMiss)t.percees=0;
        // La sortie complète de la bille valide le tir. L'élan et la
        // guirlande de trois sont indépendants du compteur de renvois.
        if(ev.Type==E::GatePass){
            auto& a=t.aventure;
            const auto avant=t.percees;
            const bool triple=trip_percee(e,t.percees,ev.Depth,s.BallDepthVelocity,
                                           t.abri,a.occupe(),t.ouvrir);
            if(t.percees!=avant){
                const int total=a.bonus.gagnes,laches=a.laches;
                bonus::payer(a.bonus,3*int(std::min(3u,t.percees)));
                if(triple||a.pause<=0.f)trouvailleTrip(x,y,float(s.Travel)+ev.Depth,true);
                a.percee={a.bonus.gagnes-total,t.percees,0.f,a.laches>laches};
                t.signaux.push_back({Signal::Butin,20,e.niveau,x,y});
            }
        }
        if(ev.Type==E::PaddleCatch&&ev.bVraiRenvoi){
            renvoi=true;
            // Le dernier renvoi ne doit pas déclencher un envol à travers un mur fermé.
            const bool attend=t.verrou&&e.phase==P::Montee;
            if(attend){++t.tentatives;++e.renvois;e.ratesDeSuite=0;}
            const bool change=!attend&&trip::renvoi(e,x,y,plan);
            ++t.bilan.renvois;
            const auto impact=suivi::trip_appui(x,y,vx,vy,demi+BallRadius);
            t.bilan.renvoisJumelles+=impact.jumelle;
            t.signaux.push_back({Signal::Coup,int(e.genre),e.niveau,impact.x,impact.y,change});
        }else if(ev.Type==E::WallBounce&&ev.Aux==4)++t.bilan.rebondsCloison;
        else if(ev.Type==E::PaddleMiss){
            if(t.ruee>0.f||rateRencontreTrip()){
                ++t.bilan.ratesLibres;
            }else{
                auto& n=t.aventure.laNuit;
                if(trip_rate_nuit(e,n.souffles,t.aventure.bonus.souffles,x,y,plan))
                    t.aventure.dire(Aventure::Releve,n.souffles);
                ++t.bilan.rates;
                t.signaux.push_back({Signal::Rate,int(e.genre),e.niveau});
            }
            // La boule manquée garde sa vitesse et passe derrière la vitre.
            suivi::trip_perte(t.fantome,t.traces,x,y,plan);
        }
    }
    {
        const bool vol=!s.bBallStuck&&!s.bServiceDiffere&&!t.abri;
        const Etat::Trace trace{float(s.Ball.X)*w,-float(s.Ball.Y)*h,float(s.Travel)+s.BallDepth,vol};
        const bool mesurer=t.prise<0.f&&e.phase==P::Montee&&evenements().IsEmpty()&&contactsVisuels().IsEmpty();
        suivi::Pas pas{trace,s.BallDepth,s.BallDepthVelocity,mesurer,false,false};
        for(const auto& c:contactsVisuels())(c.genre==ContactVisuel::Porte?pas.mur:pas.solide)=true;
        const auto v=suivi::trip_suivre(t.fantome,t.traces,t.tour,pas);
        if(v.vitesse>0.f){
            t.bilan.vitesseMin=std::min(t.bilan.vitesseMin,v.vitesse);
            t.bilan.vitesseMax=std::max(t.bilan.vitesseMax,v.vitesse);
        }
        t.bilan.toursMur+=v.mur;t.bilan.toursObstacle+=v.obstacle;
    }

    // 2. Le choix au contact, la priorité de la boule et le temps étiré sont communs aux deux hôtes.
    const float relative=s.BallDepthVelocity*Simulation.loisTrip().rythme-FRicocheySimulation::LoisTrip::portage(s.Speed);
    // Hors envol les produits ne naissent qu'à la fin du pas. Ils n'ont alors pas encore besoin de la focale.
    Course course{dt,plan,float(s.Travel),float(m.X),s.Speed,vx,vy,demi,
        float(s.Ball.X)*w,-float(s.Ball.Y)*h,s.BallDepth,relative,
        t.aucunObjet()||e.phase==P::Envol?0.f:focale(true),t.pose,t.attente,t.prise,
        t.choix,t.embranchement,s.bBallStuck,s.bServiceDiffere,t.abri,t.aventure.occupe(),t.lancee,t.choixVol};
    // Le détour ne lit que les deux sections du couloir et la simulation physique.
    const bool pris=trip_objets(e,course,t.objets.data(),this,
        [](const void* partie,Objet& o){static_cast<const Partie*>(partie)->detourTrip(o);},
        [](int g,int v){return trip::lieuPret(G(g),v);});
    t.attente=course.attente;t.prise=course.prise;t.choix=course.choix;
    t.embranchement=course.embranchement;t.choixVol=course.choixVol;
    if(pris){
        ++t.bilan.objets;
        t.signaux.push_back({Signal::Objet,int(e.genre),e.niveau});
    }

    if(t.parcoursDemo)filtrerObjetsDemoTrip();
    // 3. Le temps de la règle : ondes, envol, atterrissage, pénombre.
    static_assert(kPauseService==.18f && trip::kChoc==.86f);
    const auto suite=trip_pas_couloir(e,course,t.phase,voyagesAvant,palierAvant,finAvant);
    if(suite.preparerFin)preparerFinTrip();
    if(suite.choc)t.signaux.push_back({Signal::Choc,0,0.f});
    if(suite.voyage){
        ++t.bilan.voyages;
        const float elan=elanVoyages(e.voyages);
        t.vitesse=kDepart.vitesse*elan;
        Simulation.loisTrip().vitesse=t.vitesse;
    }
    if(suite.onde)
        t.bilan.ondes.push_back(float(t.temps));

    // 4. Le sommet termine l'échange. Pendant l'interlude la boule
    // n'est pas en vol, il n'y a donc pas de trajet de retour fictif.
    if(suite.envol){
        t.percees=0;t.abri=true;
        t.traces[0].vol=t.traces[1].vol=false;
        t.tour.age=-1.f;
        t.ouvrir=true;t.ouverture=1.f;
        t.ruee=0.f;t.choixVol=false;t.objets={};t.anneaux={};t.guirlande=0;t.prochainAnneau=std::max(t.prochainAnneau,1.5f);t.refermer=-1.f;t.prise=-1.f;
        t.bilan.vols.push_back(float(t.temps));t.bilan.genres.push_back(int(e.genre));
        ++(e.genre==G::Dub?t.bilan.envolsDub:e.genre==G::Enfer?t.bilan.envolsEnfer:t.bilan.envolsPrisme);
        if(t.bilan.envolA<0)t.bilan.envolA=float(t.temps);
    }
    if(t.ouvrir){
        // Les ouvertures grandissent dans la vraie géométrie des cloisons,
        // puis les cloisons dégagées sont retirées : rien à heurter en vol.
        const auto [k,r,fini]=baies::trip_murs_envol(t.ouverture,dt);
        for(auto& section:LevelPack.Stages){
            for(auto& g:section.Gates)for(auto& trou:g.Holes){
                trou.Width*=k;trou.Height*=k;trou.Amplitude/=k;trou.X/=k;trou.Y/=k;
            }
            // Les obstacles rentrent en eux-mêmes et s'effacent avec les murs.
            for(auto& o:section.Obstacles){o.Z+=.5f*o.Depth*(1.f-r);o.Width*=r;o.Height*=r;o.Depth*=r;}
            if(fini){section.Gates.Reset();section.Obstacles.Reset();}
        }
        iciTrip.obstacles.clear();
        suiteTrip.obstacles.clear();
        if(fini){t.grappe={};t.ouvrir=false;t.murs.clear();t.heurtes.clear();t.patience={};ResetGateTraversalState();}
    }
    // L'atterrissage (en plein vol vers un nouveau trip, ou Retour) : les murs reviennent, grands ouverts, puis se referment.
    if(suite.atterrir){
        t.ruee=0.f;t.choixVol=false;t.objets={};t.prise=-1.f;
        remurerTrip();
    }
    if(t.refermer>=0.f){
        const auto retour=baies::trip_murs_retour(t.refermer,dt);
        const float k=retour.trou,r=retour.obstacle;
        for(int i=0;i<2;++i){
            const uint64 sec=PositionInfini+uint64(i);
            if(sec>t.refermerJusqua)continue;
            auto& section=LevelPack.Stage(i?1-CurrentStageIndex:CurrentStageIndex);
            for(int j=0;j<section.Gates.Num();++j){
                if(murOuvert(t,sec*64ULL+uint64(j)+1ULL))continue;
                for(auto& trou:section.Gates[j].Holes){trou.Width*=k;trou.Height*=k;trou.Amplitude/=k;trou.X/=k;trou.Y/=k;}
            }
            for(auto& o:section.Obstacles){o.Width*=r;o.Height*=r;}
        }
    }
    t.pose=suite.pose;
    if(suite.proteger){
        auto& b=Simulation.etatEssai();
        b.bBallStuck=false;b.StuckHoldTime=0.f;b.ExtraBalls.Reset();
        b.bServiceDiffere=true;b.BallDepthVelocity=0.f;
        b.BallVelocity=FVector2D::ZeroVector;b.BallSpin=FVector2D::ZeroVector;
        if(suite.servir){
            // Le terrain reprend. Une nouvelle balle attend sur la vitre,
            // dans la zone dégagée par remurerTrip, prête au prochain geste.
            t.abri=false;
            Simulation.loisTrip().abri=false;
            Simulation.tenirBouleTrip();
            ResetGateTraversalState();
            if(t.bilan.sobreA<0)t.bilan.sobreA=float(t.temps);
        }
    }
    if(e.phase!=P::Sobre||s.Volleys>0)Simulation.loisTrip().tenue=kTenue;

    // 4 bis. La bille entière doit sortir par le dos du mur, même en sprint.
    if(!t.ouvrir&&e.phase!=P::Envol&&e.phase!=P::Retour&&!trip::horsJeu(e)){
        const std::uint64_t minCle=PositionInfini*64ULL+1ULL;
        t.murs.erase(std::remove_if(t.murs.begin(),t.murs.end(),[&](const Etat::Mur& mu){return mu.cle<minCle;}),t.murs.end());
        std::erase_if(t.heurtes,[&](auto cle){return cle<minCle;});
        auto ouvrirMur=[&](FRicocheyGateData& g,std::uint64_t cle,float zMur,bool touche){
            if(g.Holes.IsEmpty())return;
            for(auto& mu:t.murs)if(mu.cle==cle){
                mu.touche|=touche;
                return;
            }
            // Figer l'ouverture à sa valeur effective pour éviter tout saut et empêcher un mode animé de la refermer.
            float but=kOuverture;
            for(auto& trou:g.Holes){
                const auto eff=FRicocheyLevelPack::EffectiveOpening(trou,temps(),m);
                trou.Mode="fixed";trou.Amplitude=0.f;
                baies::Figer f{eff.X,eff.Y,eff.Width,eff.Height,float(m.X),float(m.Y),trou.Shape=="triangle"};
                but=std::max(but,baies::trip_mur_figer(f));
                trou.Width=f.largeur;trou.Height=f.hauteur;trou.X=f.x;trou.Y=f.y;
            }
            t.murs.push_back({cle,0.f,1.f,but,touche});
            ++t.bilan.mursOuverts;
            t.tentatives=0;
            t.appelZ=zMur;t.passage=0.f;
        };
        const auto& contacts=contactsVisuels();
        for(int k=0;k<2;++k){
            const auto origine=(PositionInfini+std::uint64_t(k))*64ULL;
            auto& murs=LevelPack.Stage(k?1-CurrentStageIndex:CurrentStageIndex).Gates;
            const float base=k?stage().Span:0.f;
            for(int i=0;i<murs.Num();++i){
                auto& g=murs[i];
                const float z=base+g.Z;
                const auto cle=origine+std::uint64_t(i)+1ULL;
                const bool ouvrir=std::find(t.traversees.begin(),t.traversees.end(),cle)!=t.traversees.end();
                const bool devant=t.verrou&&cle==t.verrouCle&&t.refermer<0.f&&!g.Holes.IsEmpty();
                if(!ouvrir&&!devant&&contacts.IsEmpty())continue;
                bool touche=false;
                for(const auto& c:contacts)
                    if(c.genre==ContactVisuel::Porte&&std::uint64_t(std::max(0,c.origine.secteur))*64ULL+std::uint64_t(c.origine.indice)+1ULL==cle){
                        touche=true;
                        break;
                    }
                if(devant&&!ouvrir){
                    // Laisser le trou immobile autour d'une bille, y compris
                    // en multibille. Les deux moteurs relisent cette géométrie.
                    const auto loin=[&](float profondeur){
                        const double d=s.Travel+profondeur-z;
                        return d < -BallRadius-1. || d > std::clamp(g.Thickness,40.f,700.f)+BallRadius+1.;
                    };
                    bool libre=loin(s.BallDepth);
                    for(const auto& b:s.ExtraBalls)libre&=loin(b.BallDepth);
                    auto& h=g.Holes[0];
                    baies::trip_patience(t.patience,cle,touche,libre,float(m.X),float(m.Y),h.Width,h.Height);
                }
                if(!touche&&!ouvrir)continue;
                const bool deja=std::find(t.heurtes.begin(),t.heurtes.end(),cle)!=t.heurtes.end();
                if(touche&&!deja){t.heurtes.push_back(cle);++t.bilan.mursTouches;}
                if(ouvrir){
                    if(cle==t.patience.cle)t.patience={};
                    ouvrirMur(g,cle,z,touche||deja);
                }
            }
        }
        for(auto& mu:t.murs){
            if(mu.age>=kOuvreEn)continue;
            const std::uint64_t sec=(mu.cle-1ULL)/64ULL;
            const int idx=int((mu.cle-1ULL)%64ULL);
            FRicocheyStageData* sd=sec==PositionInfini?&LevelPack.Stage(CurrentStageIndex):
                sec==PositionInfini+1?&LevelPack.Stage(1-CurrentStageIndex):nullptr;
            if(!sd||!sd->Gates.IsValidIndex(idx))continue;
            // Une accélération peut faire parcourir les derniers mètres
            // avant la fin de l'animation. La baie doit être dégagée quand
            // la vitre arrive, y compris si un sprint débute contre le mur.
            const float distance=sd->Gates[idx].Z+(sec==PositionInfini?0.f:stage().Span)-plan;
            const float k=baies::trip_mur_etape(mu,distance,dt);
            for(auto& trou:sd->Gates[idx].Holes){
                trou.Width*=k;trou.Height*=k;trou.Amplitude/=k;trou.X/=k;trou.Y/=k;
            }
        }
    }

    // Une grappe de Semis au premier trip. Le service et le couloir de
    // départ restent libres. Aucun tir en cours ne reçoit un bloc devant lui.
    auto& gr=t.grappe;
    if(renvoi&&gr.secteur<0){
        static_assert(kFranchit==1250.f);
        auto& sd=LevelPack.Stage(CurrentStageIndex);
        const int n=sd.Obstacles.Num();
        const matiere::Section section{plan,sd.Span,s.BallDepth,s.Speed,t.ruee,
            sd.Gates.Num(),n,t.abri,t.aventure.occupe(),!s.ExtraBalls.IsEmpty()};
        const float z=matiere::trip_emplacement(e,section,&sd,matiere::tranche);
        if(z>0.f&&ObstacleBrokenStates.Num()==n&&ObstacleTraversalStates.Num()==n&&ObstacleHitPoints.Num()==n){
            gr={s.Stage,n,0.f,s.Ball.X>=0.,s.Ball.Y<=0.};
            matiere::Bloc blocs[matiere::taille];
            matiere::trip_grappe(0.f,gr.droite,gr.bas,blocs);
            for(const auto& b:blocs){
                sd.Obstacles.Add(murstrip::solide("trip-semis",z,"box",b.x,b.y,b.cote,b.cote,b.cote));
                // Conserver toutes les casses et les traversées déjà acquises.
                ObstacleBrokenStates.Add(false);ObstacleTraversalStates.Add(GateBefore);ObstacleHitPoints.Add(1);
            }
        }
    }
    if(gr.secteur==s.Stage&&gr.age<.42f&&!t.ouvrir&&e.phase==P::Montee){
        auto& obstacles=LevelPack.Stage(CurrentStageIndex).Obstacles;
        iciTrip.obstacles.clear(); // Les nouvelles briques prennent de l'épaisseur.
        gr.age+=dt;
        matiere::Bloc blocs[matiere::taille];
        matiere::trip_grappe(gr.age,gr.droite,gr.bas,blocs);
        for(int i=0;i<matiere::taille;++i){
            if(!obstacles.IsValidIndex(gr.debut+i))break;
            auto& o=obstacles[gr.debut+i];
            if(o.Id=="trip-semis")o.Width=o.Height=o.Depth=blocs[i].cote;
        }
    }

    // Les obstacles : ceux que la boule casse, et ceux que la vitre traverse, partent en morceaux.
    if(t.eclatsActifs)t.eclatsActifs=trip_avancer_eclats(t.eclats.data(),dt);
    for(const auto& c:contactsVisuels()){
        if(c.genre!=ContactVisuel::Casse)continue;
        const auto* s2=c.origine.secteur==s.Stage?&stage():c.origine.secteur==s.Stage+1?suivant():nullptr;
        if(!s2||!s2->Obstacles.IsValidIndex(c.origine.indice))continue;
        const auto& o=s2->Obstacles[c.origine.indice];
        const auto q=FRicocheyLevelPack::EffectiveObstacleCenter(o,temps(),m);
        eclaterTrip(float(q.X),float(q.Y),o.Z+(s2==&stage()?0.f:stage().Span),o.Width,o.Height,o.Depth);
        // Une seule collision et un seul rebond. Les voisins solidaires
        // rapportent chacun les éclats et le gain ordinaire d'une casse.
        if(o.Id=="trip-semis"&&gr.secteur==s.Stage&&s2==&stage()){
            const int impact=c.origine.indice-gr.debut;
            if(impact<0||impact>=matiere::taille)continue;
            unsigned presents=1u<<impact;
            for(int i=0;i<matiere::taille;++i)if(!casse(gr.debut+i))presents|=1u<<i;
            const auto amas=matiere::trip_amas(impact,presents);
            for(int i=0;i<matiere::taille;++i){
                const int j=gr.debut+i;
                if(!(amas&(1u<<i))||casse(j))continue;
                const auto& voisin=s2->Obstacles[j];
                ObstacleBrokenStates[j]=true;ObstacleHitPoints[j]=0;
                const auto centre=FRicocheyLevelPack::EffectiveObstacleCenter(voisin,temps(),m);
                eclaterTrip(float(centre.X),float(centre.Y),voisin.Z,voisin.Width,voisin.Height,voisin.Depth);
            }
        }
    }
    // 4 ter. Les anneaux de lumière : fixes dans le couloir, en guirlandes de quatre au plus.
    static const bool photoAnneau=std::getenv("TRIP_ANNEAU")!=nullptr&&std::atoi(std::getenv("TRIP_ANNEAU"))!=0;
    static_assert(kEcartMurAnneau==330.f && kRayonAnneau==162.f);
    const matiere::Monde espace{float(m.X),float(m.Y),temps()};
    const auto passage=[&](float z,float x,float y){
        for(const auto& [niveau,origine]:{std::pair{&stage(),0.f},std::pair{suivant(),float(stage().Span)}}){
            if(!niveau)continue;
            for(const auto& g:niveau->Gates)
                if(matiere::trip_mur_anneau(z,origine,g.Z,g.Thickness))return false;
            for(int i=0;i<niveau->Obstacles.Num();++i){
                if(casse(i,origine!=0.f))continue;
                const auto& o=niveau->Obstacles[i];
                if(!matiere::trip_proche_anneau(z,origine,o.Z,o.Depth))continue;
                const auto bloc=obstacle_trip::donnees(o,obstacle_trip::modeCentre(o));
                if(matiere::trip_gene_anneau(bloc,espace,obstacle_trip::modeExact(o),x,y))return false;
            }
        }
        return true;
    };
    Guirlande serie{
        dt,plan,float(s.Travel),vx,vy,float(m.X),float(m.Y),
        photoAnneau,!t.aventure.occupe()&&t.lancee&&!t.abri&&t.pose<0.f,
        t.tirage,t.guirlande,t.prochainAnneau,t.ruee
    };
    trip_anneaux(e,serie,t.anneaux.data(),&passage,[](const void* ctx,float z,float x,float y){
        return (*static_cast<const decltype(passage)*>(ctx))(z,x,y);
    });
    e.elan=serie.elan;
    t.tirage=serie.tirage;
    t.ruee=serie.ruee;
    t.prochainAnneau=serie.prochain;
    t.bilan.anneauxManques+=serie.manques;
    t.bilan.anneaux+=serie.nombre;
    for(int i=0;i<serie.nombre;++i){
        const auto& a=serie.prises[i];
        const bool fin=a.rang>=kGuirlande;
        bonus::payer(t.aventure.bonus,2);
        // Le tirage du cadeau doit voir le quatrième anneau avant la remise à zéro.
        if(fin){
            t.guirlande=a.rang;
            trouvailleTrip(a.x,a.y,plan+1100.f,true);
        }
        t.signaux.push_back({Signal::Anneau,int(e.genre),e.niveau,
            std::clamp(a.x/std::max(1.f,float(m.X)),-1.f,1.f),
            std::clamp(a.y/std::max(1.f,float(m.Y)),-1.f,1.f),fin,a.rang});
    }
    t.guirlande=serie.rang;

    // Au raccord entre deux briques, une seule normale décide du rebond.
    // Si la sphère touche en même temps une autre brique, celle-ci se
    // brise sur place, sans deuxième inversion. Traiter aussi l'atterrissage
    // et le service qui démarrent parfois dans l'épaisseur d'un solide.
    if(!t.abri&&!s.bServiceDiffere&&!s.bBallStuck&&!trip::horsJeu(e)){
        const auto contacts=[&](const FRicocheyStageData& section,double base,auto& casses,auto& vies){
            if(casses.Num()!=section.Obstacles.Num()||vies.Num()!=casses.Num())return;
            const double z=s.Travel+s.BallDepth-base;
            const bool seule=s.ExtraBalls.IsEmpty();
            for(int i=0;i<casses.Num();++i){
                const auto& o=section.Obstacles[i];
                const bool loin=z<o.Z||z>o.Z+o.Depth;
                if((loin&&seule)||casses[i]||!o.bBreakable)continue;
                FVector2D q;
                const auto touche=[&](const auto& balle){
                    const auto bloc=obstacle_trip::donnees(o,obstacle_trip::modeCentre(o));
                    const matiere::Bille bille{balle.Ball.X,balle.Ball.Y,w,h,o.Angle,obstacle_trip::arrondi(o)};
                    return matiere::trip_casse_bille(bloc,espace,bille,q);
                };
                if((loin||!touche(s))&&std::none_of(s.ExtraBalls.begin(),s.ExtraBalls.end(),[&](const auto& b){
                    const double u=s.Travel+b.BallDepth-base;
                    return !(u<o.Z||u>o.Z+o.Depth)&&touche(b);
                }))continue;
                casses[i]=true;vies[i]=0;
                eclaterTrip(float(q.X),float(q.Y),float(base+o.Z),o.Width,o.Height,o.Depth);
            }
        };
        contacts(stage(),0.,ObstacleBrokenStates,ObstacleHitPoints);
        if(const auto* suite=suivant();suite&&Apercu.indice==indiceSuivant())
            contacts(*suite,stage().Span,Apercu.Casses,Apercu.Vies);
    }
    // La boule posée sur la vitre a besoin de sa place : un obstacle collé devant elle, ou sur l'axe du regard, éclate aussi.
    const float devant=s.bBallStuck||s.bServiceDiffere?2.f*BallRadius+4.f:0.f;
    if(!t.abri&&!trip::horsJeu(e)&&ObstacleBrokenStates.Num()==stage().Obstacles.Num())
        for(int i=0;i<stage().Obstacles.Num();++i){
            const auto& o=stage().Obstacles[i];
            if(plan+devant<o.Z||plan>o.Z+o.Depth||ObstacleBrokenStates[i])continue;
            const auto bloc=obstacle_trip::donnees(o,obstacle_trip::modeCentre(o));
            FVector2D q;
            if(!matiere::trip_casse_vitre(bloc,espace,{vx,vy,demi},q))continue;
            ObstacleBrokenStates[i]=true;ObstacleHitPoints[i]=0;
            eclaterTrip(float(q.X),float(q.Y),o.Z,o.Width,o.Height,o.Depth);
        }

    // Les vitres jumelles : actives dès qu'elles existent, mais leur image vient en fondu.
    trip_fondu_jumelles(t.jumelles,trip::vitres(e),dt);

    // 5. Ce que l'essai hors écran retient.
    auto& bilan=t.bilan;
    if(!trip::horsJeu(e)){
        bilan.allureSomme+=double(s.Speed);
        ++bilan.allurePas;
        bilan.allurePointe=std::max(bilan.allurePointe,s.Speed);
        bilan.metres+=s.Speed*dt*.01f;
        if(e.genre==G::Aucun){
            if(bilan.vols.empty())bilan.nuAvant+=dt;
            else bilan.nuApres+=dt;
        }
    }
    // Une boule collée est aussi revenue à la vitre, même sans renvoi immédiat.
    bool boule=s.bBallStuck||t.abri||t.pose>=0.f||e.phase==P::Envol||e.phase==P::Retour||trip::horsJeu(e);
    // Une boule rattrapée par le filet a elle aussi atteint le plan du
    // joueur. Ne pas lui attribuer le point d'un vrai coup de raquette.
    for(const auto& ev:evenements())boule=boule||ev.Type==E::PaddleMiss||
        (ev.Type==E::PaddleCatch&&ev.bVraiRenvoi)||(ev.Type==E::WallBounce&&(ev.Aux==4||ev.Aux==5));
    t.sansBoule=boule?0.f:t.sansBoule+dt;
    bilan.attenteMax=std::max(bilan.attenteMax,t.sansBoule);
    bilan.contactsGenes+=unsigned(Simulation.loisTrip().contactsGenes);
    Simulation.loisTrip().contactsGenes=0;
    bilan.niveauMax=std::max(bilan.niveauMax,e.niveau);
    const float rythme=trip::facteurBoule(e);
    bilan.rythmeMin=std::min(bilan.rythmeMin,rythme);bilan.rythmeMax=std::max(bilan.rythmeMax,rythme);
    bilan.vitresMax=std::max(bilan.vitresMax,trip::vitres(e));
    t.phase=e.phase;
}

// Robot parfait des essais hors écran : il prend l'objet voulu et renvoie tout.
// Dans le scénario « ratés », il laisse passer une boule sur trois.
bool Partie::rateTrip(int scenario) const
{
    const int unSur=scenario==jeutrip::RobotRates?3:Trip.rateUnSur;
    return unSur>0&&Trip.approches%unSur==0;
}
namespace jeutrip {
struct Recherche {
    int scenario,voyages;
    float plan,vitesse,tempsBoule;
    bool vol,humain,rate;
};
struct Visee {
    int objet,anneau;
    float tempsObjet,tempsAnneau;
};
static_assert(RobotPrisme==1 && RobotDub==2 && RobotEnfer==5);
static_assert(sizeof(Recherche)==24 && offsetof(Recherche,vol)==20 && offsetof(Recherche,rate)==22);
static_assert(sizeof(Visee)==16 && offsetof(Visee,tempsObjet)==8);
extern "C" Visee trip_cibles(const Recherche&,const Objet*,const Anneau*);
}

FRicocheyInputFrame Partie::piloteTrip(int scenario)
{
    using namespace jeutrip;
    using G=trip::Genre;
    // TRIP_VITRE=<x>,<y>[,<s>] : à partir de s secondes, la vitre est tenue là (-1 à 1, y vers le bas) ; pour les photos.
    static const char* tenue=std::getenv("TRIP_VITRE");
    if(tenue){
        float x=0.f,y=0.f,des=0.f;
        std::sscanf(tenue,"%f,%f,%f",&x,&y,&des);
        if(temps()>=des){
            FRicocheyInputFrame in{};
            in.bPaddleAbsolute=true;in.PaddleX=std::clamp(x,-1.f,1.f);in.PaddleY=std::clamp(-y,-1.f,1.f);
            return in;
        }
    }
    // Scénario « enfer » : comme si le joueur appuyait sur 3 dès que le couloir est libre.
    if(scenario==RobotEnfer&&Trip.aucunObjet()&&trip::courant().genre==G::Aucun)appelerObjetTrip(G::Enfer);
    if(piloteChoisi()!=Pilote::Parfait&&!Trip.absent&&!Trip.fuit)return piloteHumainTrip(scenario);
    const auto& s=etat();
    const auto& e=trip::courant();
    auto& t=Trip;
    const auto m=monde();
    const float demi=demiRaquette();
    const float cx=float(std::max(40.,m.X-demi)),cy=float(std::max(40.,m.Y-demi));
    const float bx=float(s.Ball.X*std::max(40.,m.X-BallRadius)),by=float(-s.Ball.Y*std::max(40.,m.Y-BallRadius));
    const float plan=float(s.Travel)+FRicocheyOriginalArtSpec::PaddleDepth;
    const bool enJeu=!s.bBallStuck&&!s.bServiceDiffere&&!t.abri;
    const float relative=s.BallDepthVelocity*Simulation.loisTrip().rythme-FRicocheySimulation::LoisTrip::portage(s.Speed);
    const bool revient=enJeu&&relative<0.f;
    if(revient&&!t.revenait)++t.approches;
    t.revenait=revient;
    const float tBoule=revient?s.BallDepth/std::max(1.f,-relative):1.e9f;
    // Un peu d'angle à chaque renvoi : la boule ne refait pas le même aller-retour.
    float x=bx-38.f*std::sin(t.approches*1.7f),y=by-24.f*std::cos(t.approches*2.3f);
    if(!enJeu){x=float(s.Paddle.X)*cx;y=-float(s.Paddle.Y)*cy;}
    const Recherche recherche{scenario,e.voyages,plan,s.Speed,tBoule,enJeu,false,false};
    const auto visee=trip_cibles(recherche,t.objets.data(),t.anneaux.data());
    const auto* voulu=visee.objet<0?nullptr:&t.objets[size_t(visee.objet)];
    const auto* anneau=visee.anneau<0?nullptr:&t.anneaux[size_t(visee.anneau)];
    // En vol, un cadeau tardif du gardien ne doit pas détourner le pilote
    // du produit qu'il vient de demander avec 1, 2 ou 3.
    if(voulu&&e.phase==trip::Phase::Envol&&voulu->cote==0.f){x=voulu->x;y=voulu->y;}
    else if(piloteRencontreTrip(x,y,tBoule)){}
    else if(voulu&&(!anneau||visee.tempsObjet<=visee.tempsAnneau)){x=voulu->x;y=voulu->y;}
    else if(anneau){x=anneau->x;y=anneau->y;}
    if(scenario==RobotPrisme&&revient&&Simulation.loisTrip().vitres>=2&&t.approches%3==0){
        // Une fois sur trois, c'est la jumelle qui renvoie : ma vitre se met en face.
        x=-bx;y=by;
    }
    // Comme à la main, décentrer le contact pour envoyer la bille dans
    // le jour. Le pilote ne commande que la vitre. Prévoir le déplacement
    // du trou pendant l'aller, et les rebonds latéraux avant la réception.
    if(t.verrou&&revient&&tBoule<.38f){
        float distance=1.e6f,tx=0,ty=0;
        for(int k=0;k<2;++k){
            const auto* section=k?suivant():&stage();
            if(!section)continue;
            for(int i=0;i<section->Gates.Num();++i){
                const auto& g=section->Gates[i];
                const float d=(k?stage().Span:0.f)+g.Z-plan;
                if(d<0.f||d>=distance||g.Holes.IsEmpty()||murOuvert(t,(PositionInfini+k)*64ULL+i+1))continue;
                distance=d;
                const float delai=tBoule+(d+g.Thickness*.5f)/std::max(100.f,-relative);
                const auto h=FRicocheyLevelPack::EffectiveOpening(g.Holes[0],temps()+delai,m);
                tx=h.X;ty=h.Y;
            }
        }
        if(distance<900.f){
            const auto& lois=Simulation.loisTrip();
            const float gain=std::abs(s.BallDepthVelocity)/(10.f*std::max(.1f,lois.angle)*(distance+65.f));
            const auto viser=[&](float pos,double vitesse,float largeur,float but,float ecart){
                const float futur=pos+float(vitesse)*largeur*tBoule*lois.rythme;
                const float contact=std::clamp(futur,-largeur,largeur)*2.f-futur;
                // Près du bord la vitre ne peut plus se placer derrière la bille.
                // Viser le reflet du trou pour ressortir par une bande.
                if(t.tentatives>=2&&std::abs(contact)>.55f*largeur&&t.tentatives%3!=0)
                    but=std::copysign(2.f*largeur,contact)-but;
                return contact-std::clamp(gain*(but-contact)+ecart,-demi*.74f,demi*.74f);
            };
            // Après un échec, varier le point de contact et tenter une bande
            // pour sortir d'un aller-retour coincé dans un angle.
            const float amplitude=t.tentatives%5>=3?.74f*demi:11.f;
            x=viser(bx,s.BallVelocity.X,float(m.X)-BallRadius,tx,amplitude*std::sin(t.approches*1.71f));
            y=viser(by,-s.BallVelocity.Y,float(m.Y)-BallRadius,ty,amplitude*.81f*std::cos(t.approches*2.35f));
        }
    }
    if(rateTrip(scenario)&&revient){
        // Hors de portée de la boule, jumelles comprises (elles sont symétriques).
        const float portee=demi+BallRadius+25.f;
        x=std::abs(bx)<=portee?cx:0.f;y=by;
    }
    // Personne aux commandes : la vitre reste dans un coin.
    // Depuis les réglages « main humaine », une vitre immobile rattrape sa propre
    // boule de service : pour voir la fin, il faut un joueur qui s'écarte vraiment.
    const bool absent=t.absent||t.fuit;
    if(t.absent){x=cx;y=-cy;}
    if(t.fuit){
        // Le pilote esquive la boule sur les deux axes. Il ne revient entre les
        // deux produits latéraux qu'au moment où ils traversent la vitre.
        x=bx>0.f?-cx:cx;
        for(const auto& o:t.objets)
            if(o.genre!=G::Aucun&&!o.passe&&o.z-plan<kRayonObjet)x=0.f;
        y=by>0.f?-cy:cy;
    }
    FRicocheyInputFrame in{};
    in.bPaddleAbsolute=true;
    in.PaddleX=std::clamp(x/cx,-1.f,1.f);
    in.PaddleY=std::clamp(-y/cy,-1.f,1.f);
    in.bLaunch=s.bBallStuck&&s.StuckHoldTime>.35f;
    in.bAdvance=(t.fonce||(enJeu&&!revient&&s.BallDepth>260.f))&&!absent;
    return in;
}

// Main humaine simulée (humain/PiloteHumain.hpp) aux commandes du vrai jeu :
// elle voit la boule en retard, réagit après un temps, vise avec une erreur et
// bouge par gestes. Elle ne lit que ce qu'un joueur voit. Deux ajouts pour le
// jeu, que le banc n'avait pas : elle va chercher l'objet qui arrive quand la
// boule lui en laisse le temps, et l'habitué avance pendant que la boule s'éloigne.
// Le débutant n'avance jamais de lui-même.
FRicocheyInputFrame Partie::piloteHumainTrip(int scenario)
{
    using namespace jeutrip;
    const auto& s=etat();
    const auto& e=trip::courant();
    auto& t=Trip;
    const bool debutant=piloteChoisi()==Pilote::DebutantSouris;
    if(!t.mainPrete){
        t.main.reprendre(humain::profil(debutant?humain::Niveau::Debutant:humain::Niveau::Habitue,humain::Commande::Souris),
            kGraine+7919ULL*t.bilan.parties);
        t.mainPrete=true;
    }
    const auto m=monde();
    const float d=demiRaquette(),r=BallRadius;
    const float lx=float(std::max(40.,m.X-r)),ly=float(std::max(40.,m.Y-r)); // course du centre de la boule
    const float rythme=Simulation.loisTrip().rythme;
    const float relative=s.BallDepthVelocity*rythme-FRicocheySimulation::LoisTrip::portage(s.Speed);
    const bool enJeu=!s.bServiceDiffere&&!t.abri;
    const bool vol=enJeu&&!s.bBallStuck;
    const bool revient=vol&&relative<0.f;
    if(revient&&!t.revenait)++t.approches;
    t.revenait=revient;

    // Ce qu'il voit de la boule. Repère du pilote : y vers le haut, comme la simulation.
    humain::Vue v;
    v.murX=.92f*lx;v.murY=.78f*ly;
    v.courseX=float(std::max(40.,m.X-d));v.courseY=float(std::max(40.,m.Y-d));
    v.portee=d+r;
    v.vitreX=float(s.Paddle.X)*v.courseX;v.vitreY=float(s.Paddle.Y)*v.courseY;
    v.bouleX=float(s.Ball.X)*lx;v.bouleY=float(s.Ball.Y)*ly;
    v.profondeur=s.BallDepth;
    const float cote=(.52f+s.Speed*.00022f)*rythme; // échelle de côté du moteur, au temps de la boule
    v.vitesseX=float(s.BallVelocity.X)*lx*cote;v.vitesseY=float(s.BallVelocity.Y)*ly*cote;
    v.vitesseProfondeur=relative;
    v.collee=s.bBallStuck;v.enJeu=enJeu;

    // Scénario « ratés » : une boule sur trois, il regarde ailleurs (hors de
    // portée, jumelles comprises : elles sont symétriques).
    const bool rate=revient&&rateTrip(scenario);
    if(rate){
        const float portee=d+r+25.f;
        v.bouleX=std::abs(v.bouleX)<=portee?v.courseX:0.f;
        v.vitesseX=0.f;
    }

    // L'objet : il y va s'il arrive avant la boule, avec le temps de revenir.
    const float plan=float(s.Travel)+FRicocheyOriginalArtSpec::PaddleDepth;
    // Aucun retour prévisible avant un véritable choc.
    const float tBoule=vol&&revient?s.BallDepth/std::max(1.f,-relative):1.e9f;
    const Recherche recherche{scenario,e.voyages,plan,s.Speed,tBoule,vol,true,rate};
    const auto visee=trip_cibles(recherche,t.objets.data(),t.anneaux.data());
    int cible=0;
    if(visee.objet>=0){
        const auto& o=t.objets[size_t(visee.objet)];
        cible=1;
        v.bouleX=o.x;v.bouleY=-o.y;
        v.profondeur=std::max(0.f,o.z-plan);
        v.vitesseX=v.vitesseY=0.f;
        v.vitesseProfondeur=-o.vitesse;
        v.portee=d+kRayonObjet;
        v.collee=false;v.enJeu=true;
    }else if(visee.anneau>=0){
        const auto& a=t.anneaux[size_t(visee.anneau)];
        cible=2;
        v.bouleX=a.x;v.bouleY=-a.y;
        v.profondeur=std::max(0.f,a.z-plan);
        v.vitesseX=v.vitesseY=0.f;
        v.vitesseProfondeur=-s.Speed;
        v.portee=kPriseAnneau;
        v.collee=false;v.enJeu=true;
    }
    // Ce qu'un gardien lui lance, il le pare ; puis il va prendre un charme, ou ce qui flotte vers lui.
    {
        const auto& a=t.aventure;const rencontre::Cible* c=nullptr;float quand=1.3f;int quoi=0;
        const auto regarder=[&](const rencontre::Rencontre& r2,bool danger,float avance,int sorte){
            if(c||!r2.active())return;
            for(const auto& k:r2.cibles)if(k.vive()&&(danger?k.danger:k.cadeau)&&k.vz<0.f&&k.z>0.f){const float u=k.z/-k.vz;if(u<quand&&u<tBoule-avance){quand=u;c=&k;quoi=sorte;}}
        };
        regarder(a.boss,true,.15f,3);
        if(!c&&a.choix>1.f&&tBoule>.6f){cible=5;v.bouleX=a.venus%2?kCoteCharme:-kCoteCharme;v.bouleY=0;v.profondeur=150.f;v.vitesseX=v.vitesseY=0.f;v.vitesseProfondeur=-150.f;v.collee=false;v.enJeu=true;}
        if(cible==0)regarder(a.butin,false,.35f,4);
        if(c){cible=quoi;v.bouleX=c->x+c->vx*quand;v.bouleY=-(c->y+c->vy*quand);v.profondeur=c->z;v.vitesseX=v.vitesseY=0.f;v.vitesseProfondeur=c->vz;v.portee=d+.7f*c->lx;v.collee=false;v.enJeu=true;}
    }
    // Changer de cible, c'est une nouvelle décision : un instant sans rien
    // suivre, puis son temps de réaction comme pour une nouvelle boule.
    if(cible!=t.cibleMain){t.cibleMain=cible;v.enJeu=false;}
    const auto g=t.main.pas(v);

    FRicocheyInputFrame in{};
    in.bPaddleAbsolute=true;
    in.PaddleX=std::clamp(g.x/v.courseX,-1.f,1.f);
    in.PaddleY=std::clamp(g.y/v.courseY,-1.f,1.f);
    in.bLaunch=g.lancer&&cible==0;
    in.bAdvance=t.fonce||(!debutant&&cible==0&&vol&&!revient&&s.BallDepth>260.f);
    return in;
}

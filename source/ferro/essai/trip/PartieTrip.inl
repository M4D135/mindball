// La partie de l'essai « Trip ». Inclus à la fin de Partie.cpp.
// La vraie simulation joue ; ce fichier lit ses évènements, écrit la règle
// (trip::courant()) et pose en retour les deux lois : allure de la boule (Dub),
// vitres jumelles (Prisme). Aucun appel de rendu ni de son ici.

#include "Matiere.hpp"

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
    if(const char* l=std::getenv("TRIP_LIEU"))trip::courant().decalage=std::atoi(l); // essais : le premier lieu de chaque trip
    {static const char* s=std::getenv("TRIP_SCENE");auto& c=trip::courant();c.scene=s?std::atoi(s)%trip::kScenes:trip::chezLui(c,Trip.premier,mauvais);} // TRIP_SCENE : où il est vraiment
    PointVoyageLoot.reset();
    LootEnVol=VitrineDemoLoot=Presentation90=false;
    // TRIP_SECTION=<n> : départ dans une autre section, pour les photos.
    const char* depuis=std::getenv("TRIP_SECTION");
    GraineInfini=Trip.graine;PositionInfini=depuis?uint64(std::clamp(std::atoi(depuis),kPremiere,1000)):uint64(kPremiere);DifficulteInfini=1;
    LevelPack=FRicocheyLevelPack{};
    LevelPack.Title="Trip";
    LevelPack.Stages.Add(sectionTrip(PositionInfini,false,GraineInfini));
    LevelPack.Stages.Add(sectionTrip(PositionInfini+1,false,GraineInfini));
    CurrentStageIndex=0;
    SalleArcade=SortieArcade=ChargeExpiree=false;OuvertureArcade=0;
    Boost=0;Victoire=false;PorteTouchee=ObstacleTouche=-1;ChocCoqueTick=OuvertureBossTick=0;
    ContactsVisuels.Reset();PoseForcee=false;
    Simulation.SetDifficulty(1);
    Simulation.Reset("RICOCHEY-TRIP",ERicocheyRunMode::Infinite,Bareme);
    Simulation.SetWorldHalfExtents(DemiMonde);
    auto& lois=Simulation.loisTrip();
    lois={};lois.actif=true;lois.tenue=kTenueDepart;lois.palier=kPalier;
    lois.vitesse=Trip.vitesse;lois.vitre=kDepart.vitre;lois.angle=kDepart.angle;
    Simulation.ResetStage(kPremiere,false);
    // La boule attend sur la vitre ; le premier objet est déjà en route.
    Simulation.tenirBouleTrip();
    ResetGateTraversalState();
    return true;
}

void Partie::appelerObjetTrip(trip::Genre genre)
{
    const auto phase=trip::courant().phase;
    if(!Trip.actif||Trip.aventure.occupe()||trip::horsJeu(trip::courant())||phase==trip::Phase::Envol||phase==trip::Phase::Retour||phase==trip::Phase::Fin)return;
    auto& e=trip::courant();
    if(e.genre!=trip::Genre::Aucun&&e.genre!=genre){
        // Touches d'essai seulement : un autre trip est en cours. Il s'arrête (une onde le
        // défait depuis la vitre) et le nouvel objet attend devant la vitre que l'onde ait
        // tout défait (apresPasTrip). Sans cela la touche semblait ne pas marcher : l'objet
        // traversait la vitre et rien ne se passait.
        const auto& s=etat();
        const auto m=monde();
        const float demi=demiRaquette();
        if(e.phase==trip::Phase::Montee){
            e.niveau=0;e.phase=trip::Phase::Sobre;e.depuisPas=0;
            trip::detail::emettre(e,float(s.Paddle.X*std::max(40.,m.X-demi)),float(-s.Paddle.Y*std::max(40.,m.Y-demi)),
                float(s.Travel)+FRicocheyOriginalArtSpec::PaddleDepth,0.f);
        }
    }
    jeutrip::appeler(Trip,genre,float(etat().Travel));
}

void Partie::decalerTrip(float span)
{
    // Changement de section : la profondeur repart de zéro, les ondes et les objets suivent.
    trip::courant().chemin+=span;
    for(auto& f:trip::courant().fronts)if(f.rayon>=0)f.z-=span;
    for(auto& o:Trip.objets)o.z-=span;
    for(auto& a:Trip.anneaux)if(a.la)a.z-=span;
    Trip.fantome.z-=span;Trip.tour.z-=span;Trip.appelZ-=span;
    for(auto& trace:Trip.traces)trace.z-=span;
    for(auto& m:Trip.eclats)m.z-=span;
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

void Partie::avantPasTrip(FRicocheyInputFrame& commandes)
{
    using P=trip::Phase;
    const auto& e=trip::courant();
    auto& lois=Simulation.loisTrip();
    const float elan=jeutrip::elanVoyages(e.voyages);
    Trip.vitesse=jeutrip::kDepart.vitesse*elan;
    lois.vitesse=Trip.vitesse;
    lois.rythme=trip::facteurBoule(e);
    if(Trip.prise>=0.f){ // il vient de prendre un objet : le temps s'étire, sans que la boule partie devant ne revienne sur lui
        const float v=float(etat().BallDepthVelocity),lent=lois.rythme*jeutrip::etirer(Trip.prise);
        lois.rythme=v>1.f?std::min(lois.rythme,std::max(lent,(FRicocheySimulation::LoisTrip::portage(float(etat().Speed))+jeutrip::kEtireDevant)/v)):lent;
    }
    lois.vitres=trip::vitres(e);
    lois.abri=Trip.abri;
    const bool vite=commandes.bAdvance||commandes.bBoost;
    commandes.bBoost=false; // hors de son corps : pas de vaisseau, donc pas de poussée
    if(trip::horsJeu(e)){
        // Ouverture et fin : la vitre suit la main, la boule et le couloir attendent.
        commandes.bAdvance=commandes.bLaunch=false;
        lois.croisiere=0.f;
        lois.acceleration=jeutrip::kReprend;
        if(e.sortie<1.f)Simulation.etatEssai().StuckHoldTime=0.f;
        else lois.attente=1.e9f; // plus de nouvelle boule
        return;
    }
    if(!Trip.lancee&&!etat().bBallStuck)Trip.lancee=true;
    if(e.phase==P::Envol||e.phase==P::Retour){
        // Au sommet il est emporté : il avance seul ; à l'atterrissage il se pose en douceur.
        const float v=e.genre==trip::Genre::Dub?jeutrip::kVolDub:e.genre==trip::Genre::Enfer?jeutrip::kVolEnfer:jeutrip::volPrisme(e);
        const float r=e.phase==P::Retour?std::clamp(1.f-e.retour,0.f,1.f):1.f;
        lois.croisiere=v*r*r;
        lois.acceleration=jeutrip::kReprend;
        commandes.bAdvance=false;
    }else{
        const bool ruee=Trip.ruee>0.f;
        float c=!Trip.lancee?0.f:ruee?jeutrip::kRuee:vite?jeutrip::kAvanceVite:jeutrip::kAvance;
        // Un tir bien placé traverse plusieurs cloisons : le couloir défile
        // alors plus vite pour garder le prochain obstacle à portée de vue.
        if(Trip.lancee&&!ruee&&!vite&&!Trip.aventure.occupe()){
            const float u=FRicocheySimulation::LoisTrip::suivi(etat().BallDepth);
            c+=(jeutrip::kAvanceVite-c)*u*u*(3.f-2.f*u);
        }
        if(e.genre==trip::Genre::Dub)c*=.5f*(1.f+trip::facteurBoule(e));
        lois.croisiere=c;
        lois.acceleration=ruee&&etat().Speed<c?jeutrip::kPousse:jeutrip::kReprend;
        commandes.bAdvance=etat().bBallStuck&&vite;
    }
}

// Un choc replace la boule contre la face touchée : entre deux obstacles voisins, elle pouvait ainsi changer de côté
// sans que le moteur le note, puis entrer dans le second sans le heurter. Loin d'une épaisseur, on relit sa vraie place.
void Partie::recalerTraverseesTrip()
{
    const auto& s=etat();
    if(s.bBallStuck||s.bServiceDiffere)return;
    const double z=s.Travel+s.BallDepth;
    const auto caler=[&](uint8& etat,double face,double dos){
        if(z<face-BallRadius-.01)etat=uint8((etat&GateScoredMask)|GateBefore);
        else if(z>dos+BallRadius+.01)etat=uint8((etat&GateScoredMask)|GateAfter);
    };
    const auto section=[&](const FRicocheyStageData& niveau,double base,TArray<uint8>& portes,TArray<uint8>& obstacles){
        if(portes.Num()==niveau.Gates.Num())for(int i=0;i<portes.Num();++i){
            const auto& g=niveau.Gates[i];caler(portes[i],base+g.Z,base+g.Z+std::clamp(g.Thickness,40.f,700.f));
        }
        if(obstacles.Num()==niveau.Obstacles.Num())for(int i=0;i<obstacles.Num();++i){
            const auto& o=niveau.Obstacles[i];caler(obstacles[i],base+o.Z,base+o.Z+std::clamp(o.Depth,10.f,700.f));
        }
    };
    section(stage(),0.,GateTraversalStates,ObstacleTraversalStates);
    if(const auto* apres=suivant();apres&&Apercu.indice==indiceSuivant())section(*apres,stage().Span,Apercu.Portes,Apercu.Obstacles);
}

// Un objet qui vient passe par l'ouverture des murs et entre les obstacles. Son détour ne dépend que de sa
// place : il est continu, et nul loin de tout.
void Partie::detourTrip(jeutrip::Objet& o) const
{
    const auto m=monde();
    const auto lisse=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);};
    const float bx=o.x-o.dx,by=o.y-o.dy; // sa route
    float dx=0.f,dy=0.f;
    for(const auto& [niveau,origine]:{std::pair{&stage(),0.},std::pair{suivant(),double(stage().Span)}}){
        if(!niveau)continue;
        for(const auto& g:niveau->Gates){
            if(g.Holes.IsEmpty())continue;
            const float milieu=float(origine)+g.Z+.5f*g.Thickness,k=lisse((520.f-std::abs(o.z-milieu))/(420.f-.5f*g.Thickness));
            if(k<=0.f)continue;
            const auto h=FRicocheyLevelPack::EffectiveOpening(g.Holes[0],temps(),m);
            const FVector2D centre{h.X,h.Shape=="triangle"?h.Y+.16f*h.Height:h.Y},ici{bx,by};
            const auto passe=[&](double t){return FRicocheyLevelPack::OpeningAdmits(h,ici+(centre-ici)*t,62.f);};
            double bas=0.,haut=1.;
            if(!passe(0.)){for(int i=0;i<9;++i){const double t=.5*(bas+haut);(passe(t)?haut:bas)=t;}}else haut=0.;
            const auto but=(centre-ici)*haut;
            dx+=float(but.X)*k;dy+=float(but.Y)*k;
        }
        for(int i=0;i<niveau->Obstacles.Num();++i){
            if(casse(i,origine!=0.))continue;
            const auto& b=niveau->Obstacles[i];
            const float milieu=float(origine)+b.Z+.5f*b.Depth,k=lisse((420.f-std::abs(o.z-milieu))/330.f);
            if(k<=0.f)continue;
            const auto c=FRicocheyLevelPack::EffectiveObstacleCenter(b,temps(),m);
            if(std::abs(float(c.Y)-by)>.5f*b.Height+66.f||(c.X>0.)!=(bx>0.f)&&std::abs(bx)>1.f)continue;
            const float limite=std::max(0.f,std::abs(float(c.X))-.5f*b.Width-62.f);
            if(std::abs(bx)<=limite)continue;
            const float pousse=(std::copysign(limite,bx)-bx)*k;
            if(std::abs(pousse)>std::abs(dx))dx=pousse;
        }
    }
    o.x+=dx-o.dx;o.y+=dy-o.dy;o.dx=dx;o.dy=dy;
}

// Un obstacle cassé part en morceaux, dans la même matière que lui (dessinés par DessinTrip.hpp).
void Partie::eclaterTrip(float x,float y,float z,float large,float haut,float profond)
{
    auto& t=Trip;
    std::uint32_t g=std::uint32_t(etat().Tick)*2654435761u^std::uint32_t(int(x*7.f)+int(y*13.f)*977);
    const auto hasard=[&]{g^=g<<13;g^=g>>17;g^=g<<5;return float(g&65535u)/65535.f;};
    for(int i=0;i<14;++i){
        auto& m=t.eclats[size_t(t.prochainEclat++%int(t.eclats.size()))];
        const float a=6.2831853f*(float(i)+.7f*hasard())/14.f,r=.25f+.75f*std::sqrt(hasard());
        const float cx=std::cos(a)*r,cy=std::sin(a)*r,fort=150.f+260.f*hasard();
        m={x+.42f*large*cx,y+.42f*haut*cy,z+profond*(.2f+.6f*hasard()),cx*fort,cy*fort-60.f,-120.f+330.f*hasard(),
           (.21f+.22f*hasard())*std::min(large,haut),200.f+420.f*hasard(),jeutrip::kVieEclat*(.75f+.25f*hasard()),int(3.f*hasard())%3};
        if(hasard()>.5f)m.tour=-m.tour;
    }
    ++t.bilan.casses;
    bonus::payer(t.aventure.bonus,1);trouvailleTrip(x,y,z);
    static const bool dire=std::getenv("TRIP_ECLATS")!=nullptr; // essais : quand les obstacles cassent, pour les photographier
    if(dire)std::printf("obstacle cassé à %.2f s, à %.0f cm de la vitre\n",t.temps,z-float(etat().Travel));
}

// Il va se poser après un sommet. L'image ne montre encore que l'autre monde : devant l'endroit où il est,
// un mur percé en face à 1700 cm, puis tout le reste à partir de 2600 cm. Les murs se referment en une seconde (apresPasTrip).
void Partie::remurerTrip()
{
    using namespace jeutrip;
    const double pose=etat().Travel;
    const double span=stage().Span,mur=pose+1700.,reprise=pose+2600.;
    for(int k=0;k<2;++k){
        const double base=k?span:0.;
        auto s=sectionTrip(PositionInfini+uint64(k),false,GraineInfini);
        for(int i=s.Gates.Num()-1;i>=0;--i)if(base+s.Gates[i].Z<reprise)s.Gates.RemoveAt(i);
        for(int i=s.Obstacles.Num()-1;i>=0;--i)if(base+s.Obstacles[i].Z<mur+330.)s.Obstacles.RemoveAt(i);
        const bool ici=k==0?mur<span-260.:mur>=span-260.;
        if(ici){
            const float z=float(std::max(mur-base,60.)),cote=trip::courant().voyages%2?-1.f:1.f;
            s.Gates.insert(s.Gates.begin(),murstrip::mur("trip-mur-retour",z,trip::courant().voyages%2?"rect":"round",cote*62.f,0.f,560.f,420.f));
            if(z>murstrip::kDevantMur+60.f)murstrip::flanquer(s,z-murstrip::kDevantMur,-cote,trip::courant().voyages);
        }
        LevelPack.Stage(k?1-CurrentStageIndex:CurrentStageIndex)=s;
    }
    Trip.ouvrir=false;Trip.murs.clear();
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
            const FVector2D p0{avant.Ball.X*w,-avant.Ball.Y*h},p1{b.Ball.X*w,-b.Ball.Y*h};
            const float t0=float(avant.Tick*dt),t1=float(b.Tick*dt);
            if(BallFitsOpening(g,p1,t1,m))return;
            for(const auto& trou:g.Holes){
                const auto ici=FRicocheyLevelPack::EffectiveOpening(trou,t0,m),la=FRicocheyLevelPack::EffectiveOpening(trou,t1,m);
                if(!FRicocheyLevelPack::OpeningAdmits(ici,p0,BallRadius))continue;
                const auto tient=[&](const FVector2D& q){return FRicocheyLevelPack::OpeningAdmits(la,q,BallRadius);};
                const FVector2D base{p0.X+la.X-ici.X,p0.Y+la.Y-ici.Y}; // où l'ouverture l'a emportée
                if(!tient(base))return;
                const FVector2D cx{p1.X,base.Y},cy{base.X,p1.Y};
                const bool garderX=tient(cx),garderY=!garderX&&tient(cy);
                const auto q=garderX?cx:garderY?cy:base;
                if(!garderX){b.BallVelocity.X=-b.BallVelocity.X;b.BallSpin.X=0;}
                if(!garderY){b.BallVelocity.Y=-b.BallVelocity.Y;b.BallSpin.Y=0;}
                b.Ball=FVector2D(FMath::Clamp(q.X/w,-.92,.92),FMath::Clamp(-q.Y/h,-.78,.78));
                Simulation.RegisterGateHit(false); // le son du choc
                return;
            }
            return;
        }
    }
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
    t.temps+=dt;
    const auto& s=etat();
    const auto m=monde();
    const float demi=demiRaquette();
    const float w=float(std::max(40.,m.X-BallRadius)),h=float(std::max(40.,m.Y-BallRadius));
    const float plan=float(s.Travel)+FRicocheyOriginalArtSpec::PaddleDepth;
    // Centre de la vitre dans le repère du rendu (y vers le bas).
    const float vx=float(s.Paddle.X*std::max(40.,m.X-demi)),vy=float(-s.Paddle.Y*std::max(40.,m.Y-demi));
    if(t.ruee>0.f)t.ruee=std::max(0.f,t.ruee-dt);
    if(t.passage>=0.f){t.passage+=dt;if(t.passage>=kPassageMonte+kPassageTombe)t.passage=-1.f;}
    const float butLargeur=trip::horsJeu(e)?0.f:std::clamp((s.Speed-600.f)/(kRuee-600.f),0.f,1.f);
    t.largeur+=(butLargeur-t.largeur)*(1.f-std::exp(-dt/(butLargeur>t.largeur?.25f:.6f)));

    {
        const float but=std::clamp((std::hypot(vx-t.vitreX,vy-t.vitreY)/dt-kVitreLente)/(kVitreVive-kVitreLente),0.f,1.f);
        t.vive+=(but-t.vive)*(1.f-std::exp(-dt/(but>t.vive?kPalitEn:kRevientEn)));
        t.vitreX=vx;t.vitreY=vy;
        const float avance=std::clamp((s.Speed-kAllureLente)/(kAllureVive-kAllureLente),0.f,1.f);
        t.allure+=(avance-t.allure)*(1.f-std::exp(-dt/.25f));
    }

    // 1. La règle : un vrai renvoi fait monter, un raté défait.
    bool renvoi=false;
    for(const auto& ev:evenements()){
        const float x=float(ev.Ball.X)*w,y=-float(ev.Ball.Y)*h;
        if(ev.Type==E::PaddleCatch||ev.Type==E::PaddleMiss)t.percees=0;
        // Récompenser le tir à travers les vraies ouvertures sans simuler
        // un renvoi de raquette. Le troisième passage lâche une trouvaille.
        if(ev.Type==E::GatePass&&ev.Depth>kOuvrePres&&s.BallDepthVelocity>0.f&&
           !t.abri&&!t.aventure.occupe()&&!t.ouvrir&&!trip::horsJeu(e)){
            ++t.percees;
            trip::elancer(e,t.percees==1?.065f:.12f);
            if(t.percees%3==0)trouvailleTrip(x,y,float(s.Travel)+s.BallDepth,true);
        }
        if(ev.Type==E::PaddleCatch&&ev.bVraiRenvoi){
            renvoi=true;
            const bool change=trip::renvoi(e,x,y,plan);
            ++t.bilan.renvois;
            // Sur quelle vitre : la mienne, ou la jumelle la plus proche.
            float rx=x-vx,ry=y-vy;
            if(std::max(std::abs(rx),std::abs(ry))>demi+BallRadius){
                ++t.bilan.renvoisJumelles;
                for(int i=1;i<4;++i){
                    const float jx=(i==2?1.f:-1.f)*vx,jy=(i==1?1.f:-1.f)*vy;
                    if(std::hypot(x-jx,y-jy)<std::hypot(rx,ry)){rx=x-jx;ry=y-jy;}
                }
            }
            const float portee=demi+BallRadius;
            t.signaux.push_back({Signal::Coup,int(e.genre),e.niveau,
                std::clamp(rx/portee,-1.f,1.f),std::clamp(ry/portee,-1.f,1.f),change});
        }else if(ev.Type==E::WallBounce&&ev.Aux==4)++t.bilan.rebondsCloison;
        else if(ev.Type==E::PaddleMiss){
            if(t.ruee>0.f||rateRencontreTrip()){
                ++t.bilan.ratesLibres;
            }else if(e.phase==trip::Phase::Penombre&&t.aventure.laNuit.souffles+t.aventure.bonus.souffles>0){ // il allait retomber : un souffle, même gagné à l'instant, et la nuit continue
                auto& n=t.aventure.laNuit;--(n.souffles>0?n.souffles:t.aventure.bonus.souffles);++e.rates;e.phase=trip::Phase::Sobre;++t.bilan.rates;
                t.aventure.dire(Aventure::Releve,n.souffles);t.signaux.push_back({Signal::Rate,int(e.genre),e.niveau});
            }else{
                trip::rate(e,x,y,plan);
                ++t.bilan.rates;
                t.signaux.push_back({Signal::Rate,int(e.genre),e.niveau});
            }
            // La boule manquée garde sa vitesse et passe derrière la vitre.
            if(t.traces[0].vol&&t.traces[1].vol){
                const auto& a=t.traces[1];const auto& b=t.traces[0];
                t.fantome={x,y,plan,(b.x-a.x)/dt,(b.y-a.y)/dt,std::min(-200.f,(b.z-a.z)/dt),.9f};
            }
        }
    }
    if(t.fantome.reste>0.f){
        auto& f=t.fantome;
        f.x+=f.vx*dt;f.y+=f.vy*dt;f.z+=f.vz*dt;f.reste-=dt;
    }
    {
        // Vitesse mesurée de la boule : la preuve que la loi du Dub tient.
        const bool vol=!s.bBallStuck&&!s.bServiceDiffere&&!t.abri;
        const Etat::Trace trace{float(s.Ball.X)*w,-float(s.Ball.Y)*h,float(s.Travel)+s.BallDepth,vol};
        if(vol&&t.traces[0].vol&&t.prise<0.f&&e.phase==P::Montee&&evenements().IsEmpty()&&contactsVisuels().IsEmpty()){
            const float v=std::abs(trace.z-t.traces[0].z)/dt;
            if(v>50.f&&v<4000.f){t.bilan.vitesseMin=std::min(t.bilan.vitesseMin,v);t.bilan.vitesseMax=std::max(t.bilan.vitesseMax,v);}
        }
        // Où la boule fait demi-tour au loin, après une collision.
        if(t.tour.age>=0.f)t.tour.age=t.tour.age>3.f?-1.f:t.tour.age+dt;
        if(vol&&t.traces[0].vol&&t.traces[1].vol&&trace.z<t.traces[0].z-1.f&&t.traces[0].z>t.traces[1].z&&s.BallDepth>200.f)
            t.tour={t.traces[0].x,t.traces[0].y,t.traces[0].z,0.f};
        bool mur=false,solide=false;
        for(const auto& c:contactsVisuels())(c.genre==ContactVisuel::Porte?mur:solide)=true;
        // Un obstacle qui éclate laisse passer la boule : il ne compte que si elle repart dans l'autre sens.
        const float avant=t.traces[0].vol&&t.traces[1].vol?t.traces[0].z-t.traces[1].z:0.f;
        t.bilan.toursMur+=mur;t.bilan.toursObstacle+=solide&&avant*float(s.BallDepthVelocity)<0.f;
        t.traces[1]=t.traces[0];t.traces[0]=trace;
    }

    // 2. Les objets viennent seuls jusqu'à la vitre ; elle les prend au point touché.
    // Ils avancent toujours à leur propre allure par rapport au joueur, qu'il coure ou non.
    const bool enVol=e.phase==P::Envol;
    if(e.phase==P::Retour||trip::horsJeu(e))t.objets={};
    if(enVol&&!trip::derniere(e)&&e.envol>=kChoixVol&&!t.choixVol){
        t.choixVol=true;
        offrir(t,e,float(s.Travel),float(m.X));
    }
    // Jamais en même temps que la boule : si elle arrive, l'objet l'attend devant la vitre.
    const float relative=s.BallDepthVelocity*Simulation.loisTrip().rythme-FRicocheySimulation::LoisTrip::portage(s.Speed);
    const bool bouleArrive=!s.bBallStuck&&!s.bServiceDiffere&&!t.abri&&relative<0.f&&
        s.BallDepth<-relative*kPrioriteBoule;
    bool pris=false;
    for(auto& o:t.objets){
        if(o.genre==G::Aucun)continue;
        const float suite=o.z+(s.Speed-o.vitesse)*dt;
        // Hors vol, il attend aussi qu'un autre trip ait fini de se défaire (touches d'essai) : il ne se mélange à rien.
        const bool autre=!enVol&&e.genre!=G::Aucun&&e.genre!=o.genre;
        const float garde=plan+kGardeObjet,tenu=std::min(o.z+s.Speed*dt,garde);
        o.z=o.passe?suite:autre?std::max(suite,garde):bouleArrive?std::max(suite,tenu):suite;
        o.age+=dt;
        if(!o.passe&&!enVol){
            // Il ne cache jamais la boule : quand elle passe derrière lui dans l'axe du
            // regard, il s'écarte doucement, puis revient. (Contrôle : le cristal en attente
            // devant la vitre était le pire cas de lisibilité de la boule.)
            float cx=0.f,cy=0.f;
            const float oeil=float(s.Travel)-focale(true),zb=float(s.Travel)+s.BallDepth;
            if(!s.bServiceDiffere&&!t.abri&&zb>o.z&&o.z-plan<1500.f&&o.z>oeil+50.f){
                const float k=(o.z-oeil)/(zb-oeil);
                const float bx=float(s.Ball.X)*w*k,by=-float(s.Ball.Y)*h*k; // la boule, vue à la profondeur de l'objet
                const float x0=o.x-o.ex,y0=o.y-o.ey;
                float dx=x0-bx,dy=y0-by;
                const float d=std::hypot(dx,dy);
                if(d<kEcartBoule){
                    if(d<1.f){dx=x0<0.f?-1.f:1.f;dy=0.f;}else{dx/=d;dy/=d;}
                    cx=dx*(kEcartBoule-d);cy=dy*(kEcartBoule-d);
                }
            }
            const float ax=std::clamp(cx-o.ex,-260.f*dt,260.f*dt),ay=std::clamp(cy-o.ey,-260.f*dt,260.f*dt);
            o.ex+=ax;o.ey+=ay;o.x+=ax;o.y+=ay;
            detourTrip(o);
        }
        if(!o.passe&&o.z<=plan){
            if(!pris&&std::abs(o.x-vx)<=demi+kRayonObjet&&std::abs(o.y-vy)<=demi+kRayonObjet&&
               trip::prendre(e,o.genre,o.x,o.y,plan)){
                ++t.bilan.objets;
                t.signaux.push_back({Signal::Objet,int(e.genre),e.niveau});
                pris=true;
                continue;
            }
            o.passe=true; // manqué : cela ne coûte rien, d'autres reviennent
        }
        if(o.z<float(s.Travel)-900.f){o={};t.attente=kPauseObjets;}
    }
    if(pris){t.objets={};t.attente=kPauseObjets;if(!enVol)t.prise=0.f;} // on a choisi : l'autre s'efface ; hors vol, le temps s'étire
    else if(t.prise>=0.f&&((t.prise+=dt)>=kEtireTenue+kEtireReprise||enVol||e.phase==P::Retour||trip::horsJeu(e)))t.prise=-1.f;
    if(t.aucunObjet()){
        const bool pret=(e.phase==P::Sobre||e.phase==P::Penombre)&&e.genre==G::Aucun;
        if(trip::horsJeu(e)){}
        else if(!pret)t.attente=std::max(t.attente,3.f);
        else if((t.attente-=dt)<=0.f)fairevenir(t,e.voyages,float(s.Travel));
    }

    // 3. Le temps de la règle : ondes, envol, atterrissage, pénombre.
    // Enfer : tant que la boule part vers le fond, elle tient la Chose en respect.
    e.eclairee=!s.bBallStuck&&!s.bServiceDiffere&&!t.abri&&relative>0.f;
    e.boule=!s.bServiceDiffere;
    trip::pas(e,dt);
    if(e.phase==P::Fin){
        if(t.phase!=P::Fin)preparerFinTrip();
        if(!e.matin&&finAvant<trip::kChoc&&e.fin>=trip::kChoc)t.signaux.push_back({Signal::Choc,0,0.f});
    }
    if(e.voyages>voyagesAvant){
        ++t.bilan.voyages;
        const float elan=elanVoyages(e.voyages);
        t.vitesse=kDepart.vitesse*elan;
        Simulation.loisTrip().vitesse=t.vitesse;
    }
    if(e.phase==P::Montee&&t.phase!=P::Envol&&e.palier!=palierAvant)
        t.bilan.ondes.push_back(float(t.temps));

    // 4. L'envol : le couloir s'ouvre, la boule part devant, à l'abri.
    if(e.phase==P::Envol&&t.phase!=P::Envol){
        t.percees=0;t.abri=true;t.abriProfondeur=std::max(1.f,s.BallDepth);
        t.ouvrir=true;t.ouverture=1.f;
        t.ruee=0.f;t.choixVol=false;t.objets={};t.anneaux={};t.guirlande=0;t.prochainAnneau=std::max(t.prochainAnneau,1.5f);t.refermer=-1.f;t.pose=-1.f;t.prise=-1.f;
        t.bilan.vols.push_back(float(t.temps));t.bilan.genres.push_back(int(e.genre));
        ++(e.genre==G::Dub?t.bilan.envolsDub:e.genre==G::Enfer?t.bilan.envolsEnfer:t.bilan.envolsPrisme);
        if(t.bilan.envolA<0)t.bilan.envolA=float(t.temps);
    }
    if(t.ouvrir){
        // Les ouvertures grandissent dans la vraie géométrie des cloisons,
        // puis les cloisons dégagées sont retirées : rien à heurter en vol.
        const float k=std::pow(kOuverture,dt/.7f);
        t.ouverture*=k;
        const bool fini=t.ouverture>=kOuverture;
        for(auto& section:LevelPack.Stages){
            for(auto& g:section.Gates)for(auto& trou:g.Holes){
                trou.Width*=k;trou.Height*=k;trou.Amplitude/=k;trou.X/=k;trou.Y/=k;
            }
            // Les obstacles rentrent en eux-mêmes et s'effacent avec les murs.
            const float s=std::max(.02f,(kOuverture-t.ouverture)/(kOuverture-1.f)),r=s/std::max(.02f,(kOuverture-t.ouverture/k)/(kOuverture-1.f));
            for(auto& o:section.Obstacles){o.Z+=.5f*o.Depth*(1.f-r);o.Width*=r;o.Height*=r;o.Depth*=r;}
            if(fini){section.Gates.Reset();section.Obstacles.Reset();}
        }
        if(fini){t.ouvrir=false;t.murs.clear();ResetGateTraversalState();}
    }
    // L'atterrissage (en plein vol vers un nouveau trip, ou Retour) : les murs reviennent, grands ouverts, puis se referment.
    const bool poseDebut=t.phase==P::Envol&&(e.phase==P::Montee||e.phase==P::Retour);
    if(poseDebut){
        t.pose=0.f;t.ruee=0.f;t.choixVol=false;t.objets={};t.prise=-1.f;
        remurerTrip();
    }
    if(t.refermer>=0.f){
        const auto facteur=[](float age){const float u=std::clamp(age/kMursReviennent,0.f,1.f);return 1.f+(kOuverture-1.f)*(1.f-u)*(1.f-u);};
        const float avant=t.refermer>0.f?facteur(t.refermer):1.f;
        t.refermer+=dt;
        const float k=facteur(t.refermer)/avant,r=std::min(1.f,.04f+t.refermer/kMursReviennent)/(avant>1.f?std::min(1.f,.04f+(t.refermer-dt)/kMursReviennent):1.f);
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
        if(t.refermer>=kMursReviennent)t.refermer=-1.f;
    }
    if(t.abri){
        auto& b=Simulation.etatEssai();
        b.bBallStuck=false;b.StuckHoldTime=0.f;b.ExtraBalls.Reset();
        b.BallVelocity=FVector2D::ZeroVector;b.BallSpin=FVector2D::ZeroVector;
        if(e.phase==P::Envol){
            t.abriProfondeur=std::min(kAbriLoin,t.abriProfondeur+1300.f*dt);
            b.Ball=b.Ball*(1.f-1.6f*dt);
            b.BallDepth=t.abriProfondeur;b.BallDepthVelocity=b.Speed+1300.f;
            b.bServiceDiffere=t.abriProfondeur>=kAbriLoin; // trop loin : plus montrée
        }else if(t.pose>=0.f){
            t.pose+=dt;
            const float arrivee=kPosePres*elanVoyages(e.voyages);
            if(t.pose<kPoseBoule){
                // Descente du ciel jusqu'au fond, en arrivant exactement à kRetourBoule.
                const float u=t.pose/kPoseBoule,d=kPoseLoin-arrivee,v1=kRetourBoule*kPoseBoule;
                t.abriProfondeur=arrivee+(1.f-u)*(d*(1.f-u)+v1*u);
                const float dzdt=(-2.f*d*(1.f-u)+v1*(1.f-2.f*u))/kPoseBoule;
                b.Ball=b.Ball*(1.f-1.6f*dt);
                b.BallDepth=t.abriProfondeur;
                b.BallDepthVelocity=(FRicocheySimulation::LoisTrip::portage(b.Speed)+dzdt)/std::max(.1f,Simulation.loisTrip().rythme);
                b.bServiceDiffere=false;
            }else{
                // Atterri : c'est de nouveau une vraie boule, sans saut de place ni de vitesse.
                t.pose=-1.f;
                b.bServiceDiffere=false;
                b.BallDepth=arrivee;
                b.BallDepthVelocity=(FRicocheySimulation::LoisTrip::portage(b.Speed)-kRetourBoule)/std::max(.1f,Simulation.loisTrip().rythme);
                b.BallVelocity=FVector2D(.10f,.07f);
                t.abri=false;
                auto& lois=Simulation.loisTrip();
                lois.abri=false;lois.attente=0.f;
                ResetGateTraversalState();
                if(t.bilan.sobreA<0)t.bilan.sobreA=float(t.temps);
            }
        }
    }
    if(e.phase!=P::Sobre||s.Volleys>0)Simulation.loisTrip().tenue=kTenue;

    // 4 bis. Les murs s'ouvrent : touchés par la boule, ou quand la vitre approche (ouvreA).
    if(!t.ouvrir&&e.phase!=P::Envol&&e.phase!=P::Retour&&!trip::horsJeu(e)){
        const std::uint64_t minCle=PositionInfini*64ULL+1ULL;
        t.murs.erase(std::remove_if(t.murs.begin(),t.murs.end(),[&](const Etat::Mur& mu){return mu.cle<minCle;}),t.murs.end());
        auto ouvrirMur=[&](FRicocheyGateData& g,std::uint64_t cle,float zMur,bool touche){
            if(g.Holes.IsEmpty())return;
            for(auto& mu:t.murs)if(mu.cle==cle){
                if(touche&&!mu.touche){mu.touche=true;++t.bilan.mursTouches;}
                return;
            }
            // Figer l'ouverture à sa valeur effective pour éviter tout saut et empêcher un mode animé de la refermer.
            const float echelleX=float(m.X)/360.f;
            float but=kOuverture;
            for(auto& trou:g.Holes){
                const auto eff=FRicocheyLevelPack::EffectiveOpening(trou,temps(),m);
                trou.Mode="fixed";trou.Amplitude=0.f;
                trou.Width=std::max(1.f,eff.Width);
                trou.Height=std::max(1.f,eff.Height);
                trou.X=echelleX>0.f?eff.X/echelleX:eff.X;
                trou.Y=eff.Y;
                float b=std::max({kOuverture,2.6f*float(m.X)/trou.Width,2.6f*float(m.Y)/trou.Height});
                if(trou.Shape=="triangle")b*=1.8f;
                but=std::max(but,b);
            }
            t.murs.push_back({cle,0.f,1.f,but,touche});
            ++t.bilan.mursOuverts;
            if(touche)++t.bilan.mursTouches;
            t.appelZ=zMur;t.passage=0.f;
        };
        const float seuil=ouvreA(s.Speed);
        for(int k=0;k<2;++k){
            const std::uint64_t sec=PositionInfini+std::uint64_t(k);
            auto& sd=LevelPack.Stage(k?1-CurrentStageIndex:CurrentStageIndex);
            const float base=k?stage().Span:0.f;
            for(int i=0;i<sd.Gates.Num();++i){
                const std::uint64_t cle=sec*64ULL+std::uint64_t(i)+1ULL;
                bool touche=false;
                for(const auto& c:contactsVisuels())
                    if(c.genre==ContactVisuel::Porte&&std::uint64_t(std::max(0,c.origine.secteur))*64ULL+std::uint64_t(c.origine.indice)+1ULL==cle)
                        touche=true;
                // La boule a franchi la cloison entière : le champ est libre
                // derrière elle, pas de ping-pong au dos de la porte.
                const bool franchie=!s.bServiceDiffere&&!s.bBallStuck&&
                    s.Travel+s.BallDepth>base+sd.Gates[i].Z+sd.Gates[i].Thickness+BallRadius;
                if(franchie||touche||base+sd.Gates[i].Z-plan<seuil)
                    ouvrirMur(sd.Gates[i],cle,base+sd.Gates[i].Z,touche);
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
            const float ouverture=std::clamp((kOuvrePres-distance)/(kOuvrePres-125.f),0.f,1.f);
            mu.age=std::min(kOuvreEn,std::max(mu.age+dt,kOuvreEn*ouverture));
            const float u=mu.age/kOuvreEn,l=u*u*(3.f-2.f*u);
            const float cible=std::pow(mu.but,l);
            const float k=cible/std::max(1.f,mu.facteur);
            mu.facteur=cible;
            for(auto& trou:sd->Gates[idx].Holes){
                trou.Width*=k;trou.Height*=k;trou.Amplitude/=k;trou.X/=k;trou.Y/=k;
            }
        }
    }

    // Une grappe de Semis au premier trip. Le service et le couloir de
    // départ restent libres. Aucun tir en cours ne reçoit un bloc devant lui.
    auto& gr=t.grappe;
    if(renvoi&&gr.secteur<0&&e.voyages==0&&e.phase==P::Montee&&!t.abri&&!t.aventure.occupe()&&
       t.ruee<=0.f&&s.ExtraBalls.IsEmpty()&&s.BallDepth<150.f&&s.Speed<kFranchit){
        auto& sd=LevelPack.Stage(CurrentStageIndex);
        const int n=sd.Obstacles.Num();
        const float z=matiere::emplacement(sd,plan);
        if(z>0.f&&ObstacleBrokenStates.Num()==n&&ObstacleTraversalStates.Num()==n&&ObstacleHitPoints.Num()==n){
            gr={s.Stage,n,0.f,s.Ball.X>=0.,s.Ball.Y<=0.};
            for(int i=0;i<matiere::taille;++i){
                const auto b=matiere::trip_pousse(i,0.f,gr.droite,gr.bas);
                sd.Obstacles.Add(murstrip::solide("trip-semis",z,"box",b.x,b.y,b.cote,b.cote,b.cote));
                // Conserver toutes les casses et les traversées déjà acquises.
                ObstacleBrokenStates.Add(false);ObstacleTraversalStates.Add(GateBefore);ObstacleHitPoints.Add(1);
            }
        }
    }
    if(gr.secteur==s.Stage&&gr.age<.42f&&!t.ouvrir&&e.phase==P::Montee){
        auto& obstacles=LevelPack.Stage(CurrentStageIndex).Obstacles;
        gr.age+=dt;
        for(int i=0;i<matiere::taille;++i){
            if(!obstacles.IsValidIndex(gr.debut+i))break;
            auto& o=obstacles[gr.debut+i];
            if(o.Id=="trip-semis")o.Width=o.Height=o.Depth=matiere::trip_pousse(i,gr.age,gr.droite,gr.bas).cote;
        }
    }

    // Les obstacles : ceux que la boule casse, et ceux que la vitre traverse, partent en morceaux.
    for(auto& m:t.eclats)if(m.reste>0.f){m.x+=m.vx*dt;m.y+=m.vy*dt;m.z+=m.vz*dt;m.vy+=260.f*dt;m.reste-=dt;}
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
    if(photoAnneau){
        t.anneaux={};
        t.anneaux[0]={90.f,-20.f,plan+900.f,1.f,-1.f,true,false};
        t.anneaux[1]={50.f,8.f,plan+1550.f,1.f,-1.f,true,false};
        t.anneaux[2]={5.f,-12.f,plan+2200.f,1.f,-1.f,true,false};
        t.anneaux[3]={-40.f,12.f,plan+2850.f,1.f,-1.f,true,false};
    }else if(trip::horsJeu(e)||e.phase==P::Envol||e.phase==P::Retour){
        t.anneaux={};t.guirlande=0;
    }else{
        auto hasard=[&]{
            auto& g=t.tirage;if(!g)g=2463534242u;
            g^=g<<13;g^=g>>17;g^=g<<5;
            return float(g&65535u)/65535.f;
        };
        auto placerAnneau=[&](float zVise,bool suite,float precX,float precY){
            Anneau* libreSlot=nullptr;
            for(auto& a:t.anneaux)if(!a.la){libreSlot=&a;break;}
            if(!libreSlot)return;
            const float marge=kRayonAnneau+14.f;
            const float maxX=std::max(0.f,float(m.X)-marge),maxY=std::max(0.f,float(m.Y)-marge);
            float loX=-maxX,hiX=maxX,loY=-maxY,hiY=maxY;
            if(suite){
                loX=std::max(loX,precX-230.f);hiX=std::min(hiX,precX+230.f);
                loY=std::max(loY,precY-230.f);hiY=std::min(hiY,precY+230.f);
            }
            const float rx=loX+hasard()*(hiX-loX),ry=loY+hasard()*(hiY-loY);
            auto libre=[&](float z,float x,float y){
                for(const auto& [niveau,origine]:{std::pair{&stage(),0.},std::pair{suivant(),double(stage().Span)}}){
                    if(!niveau)continue;
                    for(const auto& g:niveau->Gates){
                        const float f=float(origine)+g.Z,d=f+std::clamp(g.Thickness,40.f,700.f);
                        if(std::max({f-z,z-d,0.f})<=kEcartMurAnneau)return false;
                    }
                    for(int i=0;i<niveau->Obstacles.Num();++i){
                        if(casse(i,origine!=0.))continue;
                        const auto& o=niveau->Obstacles[i];
                        const float f=float(origine)+o.Z,d=f+o.Depth;
                        if(std::max({f-z,z-d,0.f})>260.f)continue;
                        const auto q=FRicocheyLevelPack::EffectiveObstacleCenter(o,temps(),m);
                        const float ampX=o.Mode=="move_x"?o.Amplitude*float(m.X)/360.f:0.f;
                        const float ampY=o.Mode=="move_y"?o.Amplitude:0.f;
                        if(std::abs(float(q.X)-x)<.5f*o.Width+ampX+kRayonAnneau&&
                           std::abs(float(q.Y)-y)<.5f*o.Height+ampY+kRayonAnneau)return false;
                    }
                }
                return true;
            };
            float zChoisi=zVise,xChoisi=rx,yChoisi=ry;
            bool trouve=false;
            for(float dz=0.f;dz<=1600.f;dz+=40.f)
                if(libre(zVise+dz,rx,ry)){zChoisi=zVise+dz;trouve=true;break;}
            if(!trouve){
                const float cx=std::clamp(0.f,loX,hiX),cy=std::clamp(0.f,loY,hiY);
                for(float dz=0.f;dz<=1600.f;dz+=40.f)
                    if(libre(zVise+dz,cx,cy)){zChoisi=zVise+dz;xChoisi=cx;yChoisi=cy;break;}
            }
            *libreSlot={xChoisi,yChoisi,zChoisi,0.f,-1.f,true,false};
        };
        bool enAttente=false;
        for(auto& a:t.anneaux){
            if(!a.la)continue;
            a.age+=dt;
            if(a.pris>=0.f){
                a.pris+=dt;
                if(a.pris>=kAnneauPart)a={};
                continue;
            }
            if(!a.passe&&a.z<=plan){
                if(std::abs(vx-a.x)<=kPriseAnneau&&std::abs(vy-a.y)<=kPriseAnneau){
                    a.pris=0.f;a.passe=true;
                    t.ruee=kDureeRuee;
                    trip::elancer(e,kElanAnneau);
                    ++t.bilan.anneaux;
                    ++t.guirlande;
                    const bool finGuirlande=t.guirlande>=kGuirlande;
                    bonus::payer(t.aventure.bonus,2);if(finGuirlande)trouvailleTrip(a.x,a.y,plan+1100.f,true);
                    t.signaux.push_back({Signal::Anneau,int(e.genre),e.niveau,
                        std::clamp(a.x/std::max(1.f,float(m.X)),-1.f,1.f),
                        std::clamp(a.y/std::max(1.f,float(m.Y)),-1.f,1.f),finGuirlande,t.guirlande});
                    if(!finGuirlande){placerAnneau(plan+kSuiteAnneau,true,a.x,a.y);enAttente=true;}
                    else{t.guirlande=0;t.prochainAnneau=kPauseAnneau+hasard()*kPauseAnneauPlus;}
                    continue;
                }
                a.passe=true;
                ++t.bilan.anneauxManques;
                t.guirlande=0;
                t.prochainAnneau=kPauseAnneau+hasard()*kPauseAnneauPlus;
            }
            if(a.passe&&a.z<float(s.Travel)-900.f){a={};continue;}
            if(!a.passe)enAttente=true;
        }
        // Silence de 3 s autour d'un changement de niveau, d'un envol ou d'un atterrissage.
        const bool apresOnde=e.phase==P::Montee&&e.palierDepuis<3.f;
        const bool avantOnde=e.phase==P::Montee&&e.palierDepuis>=trip::dureeVoulue(e)-3.f&&
            e.elan>=1.f-2.f/trip::renvoisVoulus(e)-kElanAnneau;
        const bool jeuAnneaux=!t.aventure.occupe()&&t.lancee&&!t.abri&&t.pose<0.f&&e.avant==G::Aucun&&!apresOnde&&!avantOnde;
        if(jeuAnneaux&&!enAttente&&(t.prochainAnneau-=dt)<=0.f){
            placerAnneau(plan+kLoinAnneau,false,0.f,0.f);
            t.prochainAnneau=kPauseAnneau+hasard()*kPauseAnneauPlus;
        }
    }

    // Au raccord entre deux briques, une seule normale décide du rebond.
    // Si la sphère touche en même temps une autre brique, celle-ci se
    // brise sur place, sans deuxième inversion. Traiter aussi l'atterrissage
    // et le service qui démarrent parfois dans l'épaisseur d'un solide.
    if(!t.abri&&!s.bServiceDiffere&&!s.bBallStuck&&!trip::horsJeu(e)){
        const auto contacts=[&](const FRicocheyStageData& section,double base,auto& casses,auto& vies){
            if(casses.Num()!=section.Obstacles.Num()||vies.Num()!=casses.Num())return;
            for(int i=0;i<casses.Num();++i){
                const auto& o=section.Obstacles[i];
                if(casses[i]||!o.bBreakable)continue;
                const auto recouvre=[&](const auto& balle){
                    const double z=s.Travel+balle.BallDepth-base;
                    if(z<o.Z||z>o.Z+o.Depth)return false;
                    const FVector2D xy{balle.Ball.X*w,-balle.Ball.Y*h};
                    return FRicocheyLevelPack::ObstacleContainsBall(o,xy,temps(),m,BallRadius);
                };
                if(!recouvre(s)&&std::none_of(s.ExtraBalls.begin(),s.ExtraBalls.end(),recouvre))continue;
                casses[i]=true;vies[i]=0;
                const auto q=FRicocheyLevelPack::EffectiveObstacleCenter(o,temps(),m);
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
            if(ObstacleBrokenStates[i]||plan+devant<o.Z||plan>o.Z+o.Depth)continue;
            const auto q=FRicocheyLevelPack::EffectiveObstacleCenter(o,temps(),m);
            const bool surVitre=std::abs(float(q.X)-vx)<=demi+.40f*o.Width&&std::abs(float(q.Y)-vy)<=demi+.40f*o.Height;
            const bool surAxe=std::abs(float(q.X))<.5f*o.Width+40.f&&std::abs(float(q.Y))<.5f*o.Height+40.f;
            if(!surVitre&&!surAxe)continue;
            ObstacleBrokenStates[i]=true;ObstacleHitPoints[i]=0;
            eclaterTrip(float(q.X),float(q.Y),o.Z,o.Width,o.Height,o.Depth);
        }

    // Les vitres jumelles : actives dès qu'elles existent, mais leur image vient en fondu.
    for(int i=0;i<3;++i){
        const float cible=i+1<trip::vitres(e)?1.f:0.f;
        t.jumelles[i]+=std::clamp(cible-t.jumelles[i],-dt/kFonduJumelle,dt/kFonduJumelle);
    }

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
    const bool paire=t.objets[0].genre!=G::Aucun&&t.objets[1].genre!=G::Aucun;
    const G prefere=jeutrip::prefere(scenario,t,e);
    const Objet* voulu=nullptr;
    for(const auto& o:t.objets){
        if(o.genre==G::Aucun||o.passe||(paire&&o.genre!=prefere))continue;
        if(!voulu||o.z<voulu->z)voulu=&o;
    }
    const Anneau* anneau=nullptr;
    for(const auto& a:t.anneaux){
        if(!a.la||a.passe||a.z<=plan)continue;
        if(!anneau||a.z<anneau->z)anneau=&a;
    }
    const float tObjet=voulu?(voulu->z-plan)/std::max(1.f,voulu->vitesse):1.e9f;
    const float tAnneau=anneau&&s.Speed>50.f?(anneau->z-plan)/s.Speed:1.e9f;
    const bool veutObjet=voulu&&tObjet<.9f&&tObjet<tBoule-.12f;
    const bool veutAnneau=enJeu&&anneau&&tAnneau<.9f&&tAnneau<tBoule-.12f;
    if(piloteRencontreTrip(x,y,tBoule)){}
    else if(veutObjet&&(!veutAnneau||tObjet<=tAnneau)){x=voulu->x;y=voulu->y;}
    else if(veutAnneau){x=anneau->x;y=anneau->y;}
    if(scenario==RobotPrisme&&revient&&Simulation.loisTrip().vitres>=2&&t.approches%3==0){
        // Une fois sur trois, c'est la jumelle qui renvoie : ma vitre se met en face.
        x=-bx;y=by;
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
    if(t.fuit){x=bx>0.f?-cx:cx;y=by>0.f?-cy:cy;}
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
    using G=trip::Genre;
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
    if(rateTrip(scenario)&&revient){
        const float portee=d+r+25.f;
        v.bouleX=std::abs(v.bouleX)<=portee?v.courseX:0.f;
        v.vitesseX=0.f;
    }

    // L'objet : il y va s'il arrive avant la boule, avec le temps de revenir.
    const float plan=float(s.Travel)+FRicocheyOriginalArtSpec::PaddleDepth;
    const bool paire=t.objets[0].genre!=G::Aucun&&t.objets[1].genre!=G::Aucun;
    const G prefere=jeutrip::prefere(scenario,t,e);
    const Objet* voulu=nullptr;
    for(const auto& o:t.objets){
        if(o.genre==G::Aucun||o.passe||(paire&&o.genre!=prefere))continue;
        if(!voulu||o.z<voulu->z)voulu=&o;
    }
    // Aucun retour prévisible avant un véritable choc.
    const float tBoule=vol&&revient?s.BallDepth/std::max(1.f,-relative):1.e9f;
    int cible=0;
    if(voulu){
        const float tObjet=(voulu->z-plan)/std::max(1.f,voulu->vitesse);
        if(tObjet<1.4f&&tObjet<tBoule-.2f){
            cible=1;
            v.bouleX=voulu->x;v.bouleY=-voulu->y;
            v.profondeur=std::max(0.f,voulu->z-plan);
            v.vitesseX=v.vitesseY=0.f;
            v.vitesseProfondeur=-voulu->vitesse;
            v.portee=d+kRayonObjet;
            v.collee=false;v.enJeu=true;
        }
    }
    if(cible==0&&vol&&s.Speed>50.f&&!(rateTrip(scenario)&&revient)){
        const Anneau* anneau=nullptr;
        for(const auto& a:t.anneaux){
            if(!a.la||a.passe||a.z<=plan)continue;
            if(!anneau||a.z<anneau->z)anneau=&a;
        }
        if(anneau){
            const float tAnneau=(anneau->z-plan)/s.Speed;
            if(tAnneau<1.5f&&tAnneau<tBoule-.35f){
                cible=2;
                v.bouleX=anneau->x;v.bouleY=-anneau->y;
                v.profondeur=std::max(0.f,anneau->z-plan);
                v.vitesseX=v.vitesseY=0.f;
                v.vitesseProfondeur=-s.Speed;
                v.portee=kPriseAnneau;
                v.collee=false;v.enJeu=true;
            }
        }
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

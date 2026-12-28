#include "../../heritage/moteur/Private/Physique.hpp"
// Les gardiens, les trouvailles et les charmes dans la partie. Inclus à la fin de Partie.cpp, après PartieTrip.inl.
// La règle des rencontres est dans Rencontre.hpp, celle des bonus dans Bonus.hpp ; ici, on leur prête la vraie boule et la vraie vitre.

// Juste avant le pas : ce que les bonus changent aux lois du jeu.
void Partie::avantRencontreTrip(FRicocheyInputFrame& in)
{
    using namespace jeutrip;
    constexpr float dt=float(FRicocheySimulation::FixedDeltaSeconds);
    auto& a=Trip.aventure;auto& lois=Simulation.loisTrip();auto& b=Simulation.etatEssai();
    const auto& e=trip::courant();
    bonus::Commandes c{dt,a.vitre,a.envers,in.PaddleX,in.PaddleY,a.robot,false};
    bonus::trip_bonus_commandes(a.bonus,a.reglages,c);
    a.alliage.appliquer(a.bonus,a.reglages,c);
    a.vitre=c.vitre;a.envers=c.envers;
    lois.vitre=kDepart.vitre*c.vitre;lois.filet=c.filet;
    in.PaddleX=c.x;in.PaddleY=c.y;
    if(trip::horsJeu(e))return;
    // Filtrer le service avant la physique. Le clic et le front montant
    // d'« avancer » peuvent tous deux décoller la bille dès le pas suivant.
    if((b.bBallStuck||b.bServiceDiffere)&&trip_arene_service(a.boss.phase,a.choix,true)==ServiceArene::Retenu)
        in.bLaunch=in.bAdvance=in.bBoost=false;

    // La course utile de la raquette dépend de sa taille après application des bonus.
    const auto m=monde();
    const float w=float(std::max(40.,m.X-BallRadius)),h=float(std::max(40.,m.Y-BallRadius));
    const bool retenue=b.bBallStuck||b.bServiceDiffere||Trip.abri;
    const float demi=!retenue&&a.reglages.attraction>0.f?demiRaquette():0.f;
    bonus::Vol v{
        b.BallVelocity.X,b.BallVelocity.Y,dt,lois.rythme,lois.croisiere,
        FRicocheySimulation::LoisTrip::portage(b.Speed),lois.avanceMinimale,b.BallDepth,b.BallDepthVelocity,
        b.GlueArmTime,b.PierceTime,w,h,float(b.Ball.X),float(b.Ball.Y),
        float(b.Paddle.X*std::max(40.,m.X-demi)),float(b.Paddle.Y*std::max(40.,m.Y-demi)),
        livre().nuits,e.phase==trip::Phase::Envol,retenue};
    bonus::trip_bonus_vol(a.reglages,v);
    lois.rythme=v.rythme;lois.croisiere=v.croisiere;
    b.GlueArmTime=v.colle;b.PierceTime=v.perce;
    b.BallVelocity.X=v.vx;b.BallVelocity.Y=v.vy;
}

// Un raté : rend vrai s'il ne coûte rien au voyage (un charme le sauve, ou un gardien est là : c'est lui qui compte les coups).
bool Partie::rateRencontreTrip()
{
    using namespace jeutrip;
    auto& a=Trip.aventure;const auto& e=trip::courant();
    if(trip::horsJeu(e)||e.phase==trip::Phase::Envol||e.phase==trip::Phase::Retour)return false;
    const auto suite=trip_arene_rate(a.bonus,a.renvois,a.occupe(),a.boss.phase==rencontre::Rencontre::Joue);
    if(suite.cause!=-1){a.dire(Aventure::Sauve,suite.cause);return true;}
    if(!suite.signal)return false;
    if(suite.blessure){++a.boss.blessures;a.boss.suite=0;++a.blessures;}
    Trip.signaux.push_back({Signal::Rate,int(e.genre),e.niveau});
    return true;
}

// Ce qui casse lâche parfois une trouvaille, et toujours un peu d'éclats.
void Partie::trouvailleTrip(float x,float y,float z,bool sure)
{
    using namespace jeutrip;
    auto& a=Trip.aventure;const auto& e=trip::courant();
    if(trip::horsJeu(e)||e.phase==trip::Phase::Envol||e.phase==trip::Phase::Retour)return;
    // Le premier accès au carnet peut charger un fichier. Attendre la décision du tirage.
    if(!trip_tenter_butin(a.bonus,a.pause,sure,Trip.guirlande>=kGuirlande))return;
    const auto m=monde();
    const float plan=float(etat().Travel)+FRicocheyOriginalArtSpec::PaddleDepth;
    const auto p=trip::produit(e.genre==trip::Genre::Aucun?trip::Genre::Prisme:e.genre,e.variante);
    const Trouvaille t{x,y,z,plan,float(m.X),float(m.Y),int(p),livre().loots,bonus::kMasqueMalus,sure};
    if(trip_arene_trouvaille(a.bonus,a.butin.cibles.data(),a.pause,t))++a.laches;
}

namespace bonus {
struct ContactCoeur {
    float bx,by,x,y,demi;
    int vitres;
};
struct SuiteCoeur {
    int rang,signal;
    bool feu,mainDor,zen;
};
static_assert(sizeof(ContactCoeur)==24 && offsetof(ContactCoeur,vitres)==20);
static_assert(sizeof(SuiteCoeur)==12 && offsetof(SuiteCoeur,zen)==10);
extern "C" SuiteCoeur trip_plein_coeur(Etat&,secret::Renvois&,const ContactCoeur&);
}

void Partie::apresRencontreTrip()
{
    using namespace jeutrip;
    using P=trip::Phase;using G=trip::Genre;using R=rencontre::Rencontre;using D=rencontre::Dit;
    constexpr float dt=float(FRicocheySimulation::FixedDeltaSeconds);
    namespace bt=rencontre::butin;
    auto& t=Trip;auto& a=t.aventure;auto& e=trip::courant();auto& b=Simulation.etatEssai();auto& lois=Simulation.loisTrip();
    const auto m=monde();
    const float w=float(std::max(40.,m.X-BallRadius)),h=float(std::max(40.,m.Y-BallRadius)),demi=demiRaquette();
    auto& programme=a.programme;
    const bool enArene=a.occupe();
    const float plan=float(b.Travel)+FRicocheyOriginalArtSpec::PaddleDepth;
    const rencontre::Monde mo{float(m.X),float(m.Y),BallRadius*a.reglages.boule};
    const rencontre::Vitre v{float(b.Paddle.X*std::max(40.,m.X-demi)),float(-b.Paddle.Y*std::max(40.,m.Y-demi)),demi};
    const auto signaler=[&](Signal::Sorte s,int quoi,float x,float y,bool fort=false){t.signaux.push_back({s,quoi,e.niveau,std::clamp(x/float(m.X),-1.f,1.f),std::clamp(y/float(m.Y),-1.f,1.f),fort});};
    a.message.age+=dt;a.pause-=dt;a.coeur.age+=dt;bonus::pas(a.bonus,dt);a.alliage.pas(dt);
    static const char* butin=std::getenv("TRIP_BUTIN");if(butin)a.bonus.loots[size_t(std::clamp(std::atoi(butin),0,int(bonus::kLoots)-1))]=2.f; // essais : cette trouvaille, tout du long
    // Le carnet : vrai la toute première fois. Un essai qui joue tout seul n'y écrit rien.
    const auto noter=[&](unsigned nuit::Livre::*page,int i){
        auto& l=livre();if(a.robot&&!std::getenv("TRIP_LIVRE"))return false;
        if(l.*page>>i&1u)return false;
        l.*page|=1u<<i;++a.neufs;ecrireLivre(a.robot);return true;};
    // Un clin d'œil trouvé : une fois par nuit, et le livre s'en souvient.
    const auto trouver=[&](int q){
        if(a.trouves>>q&1u)return false;
        a.trouves|=1u<<q;a.dire(Aventure::Secret,q,noter(&nuit::Livre::secrets,q));signaler(Signal::Butin,28,0,0,true);return true;};
    if(a.aide<0)a.aide=livre().nuits>0?0:1; // tant qu'il n'a pas vu l'aube, un cran d'aide
    // La nuit : une heure par trip. Tout est écrit dans le livre dès que la partie s'arrête.
    nuit::suivre(a.laNuit,e);
    if(e.phase==P::Fin&&!a.comptee){
        a.comptee=true;
        nuit::trip_bilan_nuit(livre(),a.laNuit.aube,nuit::minutes(a.laNuit));
        ecrireLivre(a.robot);
    }
    if(!a.butin.active()){rencontre::commencer(a.butin,rencontre::kButin,bt::fiche,0,std::uint32_t(t.graine)|1u,mo);a.butin.phase=R::Joue;a.bonus.tirage=std::uint32_t(t.graine>>13)*2654435761u|1u;}
    for(const auto& ev:evenements())if(ev.Type==ERicocheySimEvent::PaddleCatch&&ev.bVraiRenvoi) [[unlikely]] {
        const float bx=float(ev.Ball.X)*w,by=-float(ev.Ball.Y)*h;
        const bonus::ContactCoeur impact{bx,by,v.x,v.y,demi,trip::vitres(e)};
        const auto suite=bonus::trip_plein_coeur(a.bonus,a.renvois,impact);
        if(suite.rang){
            a.coeur={bx,by,0.f,suite.rang};
            signaler(Signal::Butin,suite.signal,bx,by);
            if(suite.feu){a.dire(Aventure::Trouve,bonus::Feu);signaler(Signal::Butin,27,bx,by,true);}
            if(suite.mainDor&&trouver(secret::MainDor)){
                if(a.bonus.charmes[bonus::MainSure])++a.bonus.souffles;
                else{bonus::choisir(a.bonus,bonus::MainSure);noter(&nuit::Livre::charmes,bonus::MainSure);}
            }
        }
        if(suite.zen&&trouver(secret::Zen))bonus::ramasser(a.bonus,bonus::Filet);
    }

    if(!trip::horsJeu(e)){
        const int minute=nuit::minutes(a.laNuit); // 4 h 20 : 380 minutes après 22 h, au pays de l'herbe
        if(a.minuteVue<380&&minute>=380&&minute<400&&e.genre==G::Dub&&trouver(secret::Quatre)){bonus::payer(a.bonus,kEclatsHeure);bonus::ramasser(a.bonus,bonus::Fumee);}
        a.minuteVue=minute;
        if(a.code&&e.genre!=G::Aucun&&!a.occupe()){ // le code : trois souffles, et un jeton tout de suite
            a.code=false;
            if(trouver(secret::Code)){
                a.bonus.souffles+=3;
                if(e.genre!=G::Enfer&&e.gardien==trip::Gardien::Attendu)
                    trip_jeton_secret(&programme,&a.bonus.tirage,fichesDisponibles());
            }
        }
    }
    // Un trip commence : on sait déjà quel gardien l'attend, son dessin a tout le trip pour se préparer.
    const std::uint32_t cle=e.genre==G::Aucun?0u:1u+std::uint32_t(e.genre)+8u*std::uint32_t(e.variante)+64u*std::uint32_t(e.voyages);
    if(cle&&cle!=a.trip){
        a.salleEnAttente=false;
        a.trip=cle;bonus::nouveauTrip(a.bonus);
        {auto& l=livre();
         if(!nuit::decouvert(l,e.genre,e.variante))++a.neufs;
         nuit::decouvrir(l,e.genre,e.variante);if(const int mi=nuit::minutes(a.laNuit);mi>0)l.record=std::max(l.record,mi);ecrireLivre(a.robot);}
        static const char* force=std::getenv("TRIP_GARDIEN"); // essais
        static const char* salle=std::getenv("TRIP_SALLE");
        const auto* etape=t.parcoursDemo&&unsigned(e.voyages)<std::size(parcours)?&parcours[e.voyages]:nullptr;
        const Debut debut{fichesDisponibles(),int(trip::produit(e.genre,e.variante)),e.variante,
                          etape?etape->duel:(force?std::atoi(force):0),etape?etape->salle:(salle?std::atoi(salle):0),
                          e.genre==G::Enfer,etape||force,etape||salle};
        trip_programmer(&programme,&a.bonus.tirage,&debut);
    }
    // Fermer le couloir seulement quand la bille est revenue à la vitre.
    // Un service vient aussi de z=0. Seul un contact réel peut clore le tir.
    const auto& contacts=evenements();
    const bool aLaVitre=b.bBallStuck||b.bServiceDiffere||
        (b.BallDepth<=BallRadius&&std::any_of(contacts.begin(),contacts.end(),[](const auto& choc){
            return choc.Type==ERicocheySimEvent::PaddleCatch&&choc.bVraiRenvoi;
        }));
    const auto ouvrirSalle=[&](const rencontre::Fiche& f){
        // Laisser finir la pousse des trois blocs du premier échange.
        a.salleEnAttente=t.verrou||!aLaVitre||(t.grappe.secteur==b.Stage&&t.grappe.age<.42f);
        if(a.salleEnAttente)return;
        trip_salle_ouverte(&programme);
        ++a.salles;a.parades=0;e.gardien=trip::Gardien::La;
        rencontre::commencer(a.boss,programme.salle,f,e.voyages+nuit::rangNuit(livre().nuits),std::uint32_t(t.graine)^(a.trip*40503u+977u),mo);
        a.boss.force=a.reglages.force;rencontre::aider(a.boss,a.aide);a.dire(Aventure::Jeton,programme.salle);a.deuxieme=2.4f;
        t.ouvrir=true;t.ouverture=1.f;t.ruee=0.f;t.anneaux={};t.guirlande=0;t.refermer=-1.f;
        signaler(Signal::Rencontre,D::Paru,0,0,true);
    };
    // Le jeton : il passe lentement ; l'attraper ouvre la salle. Manqué, il repasse deux fois.
    if(!a.occupe()&&!trip::horsJeu(e)&&e.phase==P::Montee&&e.gardien==trip::Gardien::Attendu
       &&!a.salleEnAttente&&trip_jeton_passe(&programme,e.niveau,dt)){
        static const char* direct=std::getenv("TRIP_JETON"); // essais, TRIP_JETON=non : la salle s'ouvre sans lui
        if((programme.salle==10||t.parcoursDemo||(direct&&*direct=='n'))&&rencontre::fiche(programme.salle))ouvrirSalle(*rencontre::fiche(programme.salle));
        else{
            const auto pos=trip_position_jeton(&a.bonus.tirage);
            if(trip_butin_jeton(a.butin.cibles.data(),pos))
                signaler(Signal::Butin,24,pos.x,pos.y);
        }
    }
    if(a.salleEnAttente&&aLaVitre&&!a.occupe()&&e.phase==P::Montee)
        if(const auto* f=rencontre::fiche(programme.salle))ouvrirSalle(*f);
    // Le gardien paraît au sommet du trip : les murs s'ouvrent, les anneaux et les lancées s'arrêtent.
    if(!t.verrou&&!a.salleEnAttente&&aLaVitre&&e.gardien==trip::Gardien::La&&!a.occupe()&&a.boss.phase!=R::Fini){
        const auto* f=programme.quoi>=0?rencontre::fiche(programme.quoi):nullptr;
        if(!f)e.gardien=trip::Gardien::Fait;
        else{
            rencontre::commencer(a.boss,programme.quoi,*f,e.voyages+nuit::rangNuit(livre().nuits),std::uint32_t(t.graine)^(a.trip*2654435761u),mo);
            a.boss.force=a.reglages.force;rencontre::aider(a.boss,a.aide);++a.venus;a.dire(Aventure::Paru,programme.quoi);a.deuxieme=2.4f;
            t.ouvrir=true;t.ouverture=1.f;t.ruee=0.f;t.anneaux={};t.guirlande=0;t.refermer=-1.f;
            signaler(Signal::Rencontre,D::Paru,0,0,true);
        }
    }
    if(a.boss.active()){
        // Une victoire laisse finir le dernier rebond. Une fois la bille
        // revenue, la vitre la garde jusqu'à la reprise du couloir.
        const auto service=trip_arene_service(a.boss.phase,a.choix,aLaVitre);
        if(service==ServiceArene::Retenu){
            b.ExtraBalls.Reset();
            Simulation.tenirBouleTrip();
            t.traces[0].vol=t.traces[1].vol=false;
        }
        // Seule la rencontre travaille en centimètres, avec Y vers le bas.
        // Le même tableau fait l'aller-retour. L'effet reste dans la simulation.
        static_assert(kHorsArene==1750.f);
        std::array<rencontre::Boule,rencontre::kBoules> q{};
        const int n=1+std::min(int(b.ExtraBalls.Num()),rencontre::kBoules-1);
        ProjectionArene projection{w,h,lois.rythme,FRicocheySimulation::LoisTrip::portage(b.Speed),n};
        const auto lire=[&](const auto& bille,bool la){
            return rencontre::Boule{float(bille.Ball.X),float(bille.Ball.Y),bille.BallDepth,
                float(bille.BallVelocity.X),float(bille.BallVelocity.Y),bille.BallDepthVelocity,la,a.reglages.feu};
        };
        q[0]=lire(b,!b.bBallStuck&&!b.bServiceDiffere&&!t.abri);
        for(int i=1;i<n;++i)q[size_t(i)]=lire(b.ExtraBalls[i-1],true);
        trip_arene_entrer(&projection,q.data());
        // Fin au chrono, parfois en plein tir. Le fond reste à sa place
        // jusqu'au dernier retour. Aucun nouveau point pendant ce délai.
        if(service==ServiceArene::DernierTir)a.boss.depuis=0.f;
        rencontre::avancer(a.boss,mo,v,q.data(),n,dt);
        if(service==ServiceArene::DernierTir&&trip_arene_dernier_tir(q[0],mo.rayon)){
            const auto& balle=q[0];
            a.boss.dits.push_back({D::Dur,balle.x,balle.y,balle.z});
        }
        std::uint32_t sorties=0;
        if(a.boss.phase==R::Joue||a.boss.phase==R::Gagne||a.boss.phase==R::Perdu){
            sorties=trip_arene_revenir(&projection,q.data());
            const auto ecrire=[](const rencontre::Boule& s,auto& bille){
                bille.Ball={s.x,s.y};bille.BallVelocity={s.vx,s.vy};
                bille.BallDepth=s.z;bille.BallDepthVelocity=s.vz;
            };
            if(q[0].la)ecrire(q[0],b);
            for(int i=1;i<n;++i)ecrire(q[size_t(i)],b.ExtraBalls[i-1]);
        }
        bool revanche=false;
        for(const auto& d:a.boss.dits)switch(d.sorte){
            case D::Dur:
                if(a.boss.quoi==rencontre::kSalleAutomate&&++a.parades>=3)trouver(secret::Echange);
                signaler(Signal::Rencontre,d.sorte,d.x,d.y);
                break;
            case D::Touche:case D::Casse:case D::Prise:bonus::payer(a.bonus,1);
                if(a.boss.quoi==rencontre::kSallePlateformes&&d.genre==rencontre::plateformes::Cache&&trouver(secret::Bloc))++a.bonus.souffles;
                signaler(Signal::Rencontre,d.sorte,d.x,d.y);if(d.sorte==D::Casse&&a.bonus.hasard()<.16f&&a.pause<=0.f)trouvailleTrip(d.x,d.y,plan+d.z,true);break;
            case D::Gagne:case D::Perdu:{
                b.ExtraBalls.Reset();
                const bool salle=a.boss.fiche->salle&&(!a.boss.duel||d.sorte==D::Gagne);
                BilanDuel bilan{a.aide,a.laNuit.souffles,a.vaincus,a.reussies,a.gagne};
                const int message=trip_arene_resultat(a.bonus,bilan,salle,d.sorte==D::Gagne);
                a.aide=bilan.aide;a.laNuit.souffles=bilan.souffles;
                a.vaincus=bilan.vaincus;a.reussies=bilan.reussies;a.gagne=salle&&a.boss.duel?d.sorte==D::Gagne:bilan.gagne;
                const bool neuf=d.sorte==D::Gagne && (salle
                    ? noter(&nuit::Livre::salles,a.boss.quoi-rencontre::kPremiereSalle)
                    : noter(&nuit::Livre::gardiens,a.boss.quoi));
                a.dire(message,a.boss.quoi,neuf);
                signaler(Signal::Rencontre,d.sorte,0,0,true);
                break;}
            case D::Fini:
                b.ExtraBalls.Reset();
                switch(trip_arene_fin(e,a.boss.fiche->salle&&(!a.boss.duel||a.gagne),a.gagne)){
                    case SuiteDuel::Couloir:break;
                    case SuiteDuel::Revanche:revanche=true;break;
                    case SuiteDuel::Charmes:
                        trip_butin_offrir(a.bonus,a.butin.cibles.data(),livre().charmes,a.offre.data(),a.choix);
                        signaler(Signal::Butin,21,0,0);
                        break;
                }
                break;
            default:if(d.sorte==D::Blesse)++a.blessures;signaler(Signal::Rencontre,d.sorte,d.x,d.y);break;
        }
        if(revanche){
            // Le duel pris sur jeton se rejoue lui aussi contre le même adversaire.
            if(a.boss.fiche->salle){
                a.salleEnAttente=true;
                --a.salles;
            }
            a.boss={};
            Simulation.tenirBouleTrip();
        }
        // Repli des fiches de test sans décor. Les salles jouables
        // et les duels ont tous un fond solide en amont de cette limite.
        if(sorties&&a.boss.phase==R::Joue&&!t.abri){
            const auto suite=trip_arene_sorties(a.boss.avant.data(),b.ExtraBalls.Num(),sorties);
            if(suite.relais>=0||suite.service){
                ++t.bilan.sortiesArene;
                t.sansBoule=0.f;t.traces[0].vol=t.traces[1].vol=false;
                if(suite.service){
                    b.bServiceDiffere=true;lois.attente=.18f;
                }else{
                    const auto& x=b.ExtraBalls[suite.relais];
                    b.Ball=x.Ball;b.BallVelocity=x.BallVelocity;b.BallSpin=x.BallSpin;
                    b.BallDepth=x.BallDepth;b.BallDepthVelocity=x.BallDepthVelocity;
                }
            }
            // Les indices sont croissants. Chaque copie lit une source encore intacte.
            for(int i=0;i<suite.nombre;++i)
                if(i!=suite.garder[i])b.ExtraBalls[i]=b.ExtraBalls[suite.garder[i]];
            b.ExtraBalls.SetNum(suite.nombre);
        }
        // La deuxième boule : perdue, elle revient quatre secondes plus tard.
        const bool disponible=a.bonus.charmes[bonus::Jumelle]&&!a.boss.duel&&a.boss.phase==R::Joue
            &&!b.bServiceDiffere&&b.ExtraBalls.IsEmpty()&&q[0].la;
        if(trip_arene_jumelle(&a.deuxieme,dt,disponible))bouleEnPlusTrip(1);
    }

    if(a.choix>=0.f)Simulation.tenirBouleTrip();
    // Ce qui flotte vers lui.
    const float relative=b.BallDepthVelocity*lois.rythme-FRicocheySimulation::LoisTrip::portage(b.Speed);
    const bool bouleArrive=!b.bBallStuck&&!b.bServiceDiffere&&!t.abri&&relative<0.f&&b.BallDepth<-relative*.38f;
    const bool plusRien=trip::horsJeu(e)||e.phase==P::Retour;
    const auto annoncerCharme=[&](int c,float x,float y){
        a.dire(Aventure::Garde,c,noter(&nuit::Livre::charmes,c));
        signaler(Signal::Butin,22,x,y,true);
    };
    if(a.choix>=0.f){
        const int c=trip_butin_delai(a.bonus,a.butin.cibles.data(),e,a.offre.data(),a.choix,dt);
        if(c>=0)annoncerCharme(c,0,0);
    }
    // Le butin n'a ni boule ni rappel de fiche. Quand toutes les cases
    // sont vides, Rust avance les horloges sans parcourir le tableau à nouveau.
    const PasButin pasButin{v,dt,a.choix,a.offre[0],bt::fiche.but,bt::fiche.blessures,
                            bouleArrive,plusRien,a.reglages.attire};
    const int suiteButin=trip_butin_pas(&a.butin,a.butin.cibles.data(),&pasButin);
    if(suiteButin==kCycleButin)rencontre::avancer(a.butin,mo,v,nullptr,0,dt);
    else{
        a.butin.dits.clear();
        if(suiteButin>=0)a.butin.dits.push_back({D::Sorte(suiteButin)});
    }
    const auto* charme = charmeRamasse(a, v.x);
    for(const auto& d:a.butin.dits){
        if(d.sorte!=D::Prise)continue;
        if(d.genre==bt::kJeton){
            const auto* f=programme.salle>=0?rencontre::fiche(programme.salle):nullptr;bonus::payer(a.bonus,3);signaler(Signal::Butin,25,d.x,d.y);
            if(!f||a.occupe()||e.gardien!=trip::Gardien::Attendu)continue;
            ouvrirSalle(*f);
        }
        else if(d.genre==bt::kEclat){bonus::payer(a.bonus,1);signaler(Signal::Butin,20,d.x,d.y);}
        else if(d.genre>=bt::kCharme){
            if (&d != charme) continue;
            const int c=d.genre-bt::kCharme;
            trip_butin_garder(a.bonus,a.butin.cibles.data(),e,a.offre.data(),a.choix,c);
            annoncerCharme(c,d.x,d.y);
        }else{
            const int l=d.genre-bt::kLoot;bonus::ramasser(a.bonus,l);
            a.alliage.prendre(a.bonus,l);
            ++a.ramasses;a.dire(Aventure::Trouve,l,noter(&nuit::Livre::loots,l));signaler(Signal::Butin,l,d.x,d.y);
            if(l==bonus::Triple)bouleEnPlusTrip(2);
        }
    }
    if(a.bonus.souffles>0&&trip_arene_souffle(a.bonus,a.laNuit.souffles,a.message.age,a.message.sorte==Aventure::Souffle)){
        a.dire(Aventure::Souffle,0);signaler(Signal::Butin,23,0,0,true);
    }
    // Il s'envole, ou tout est perdu : le gardien n'attend pas.
    if(a.boss.phase==R::Fini&&(e.gardien!=trip::Gardien::La||a.boss.fiche->salle))a.boss.phase=R::Rien;
    if(plusRien){a.boss.phase=R::Rien;a.choix=-1.f;}

    // Une salle ou un gardien évacue les deux secteurs. La remise
    // en jeu attend la fin du choix de charme, pas la section suivante.
    if(enArene&&!a.occupe()&&!plusRien&&e.phase==P::Montee){
        remurerTrip();
        b.ExtraBalls.Reset();
        if(!b.bBallStuck){
            b.bServiceDiffere=true;lois.attente=.18f;
            t.traces[0].vol=t.traces[1].vol=false;
        }
    }

    // En vol : des ribambelles d'éclats à suivre des yeux et de la vitre.
    if(e.phase==P::Envol)
        trip_butin_envol(a.butin.cibles.data(),a.ribambelle,a.prochaineRibambelle,e.envol,dt);
}

// Une ou deux boules de plus, qui partent de la première en s'écartant.
void Partie::bouleEnPlusTrip(int combien)
{
    if(Trip.aventure.boss.active()&&Trip.aventure.boss.duel)return;
    static_assert(rencontre::kBoules==6);
    auto& b=Simulation.etatEssai();
    const physique::Source source{monde(),physique::principale(b),0.f,Trip.vitesse,
        b.Volleys,b.ExtraBalls.Num(),combien,b.bBallStuck,b.bServiceDiffere,Trip.abri};
    physique::Projectile boules[5]{};
    const int32 n=physique::trip_eventail_rencontre(source,boules);
    for (int32 i=0;i<n;++i) {
        physique::ajouter(b,boules[i]);
        Trip.aventure.boss.avant[size_t(b.ExtraBalls.Num())].la=false;
    }
}

// Le robot parfait : il pare ce qu'on lui lance, choisit un charme, ramasse ce qui passe. Rend vrai s'il a mieux à faire que suivre la boule.
bool Partie::piloteRencontreTrip(float& x,float& y,float tBoule)
{
    using namespace jeutrip;
    auto& a=Trip.aventure;a.robot=true;
    float position[2]{};
    if (!trip_butin_piloter(a.boss.cibles.data(), a.butin.cibles.data(), a.boss.active(), a.choix,
                            a.venus, tBoule, position)) return false;
    x = position[0]; y = position[1];
    return true;
}

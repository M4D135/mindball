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
    a.vitre=c.vitre;a.envers=c.envers;
    lois.vitre=kDepart.vitre*c.vitre;lois.filet=c.filet;
    in.PaddleX=c.x;in.PaddleY=c.y;
    if(trip::horsJeu(e))return;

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
    int qui=-1;
    if(bonus::sauver(a.bonus,qui)){a.dire(Aventure::Sauve,qui);return true;}
    bonus::rate(a.bonus);a.renvois.rate();
    if(!a.occupe())return false;
    if(a.boss.phase==rencontre::Rencontre::Joue){++a.boss.blessures;a.boss.suite=0;++a.blessures;}
    Trip.signaux.push_back({Signal::Rate,int(e.genre),e.niveau});
    return true;
}

// Ce qui casse lâche parfois une trouvaille, et toujours un peu d'éclats.
void Partie::trouvailleTrip(float x,float y,float z,bool sure)
{
    using namespace jeutrip;
    auto& a=Trip.aventure;const auto& e=trip::courant();
    if(trip::horsJeu(e)||e.phase==trip::Phase::Envol||e.phase==trip::Phase::Retour)return;
    if(!sure&&(a.pause>0.f||a.bonus.hasard()>kChanceButin))return;
    const auto m=monde();
    const float plan=float(etat().Travel)+FRicocheyOriginalArtSpec::PaddleDepth;
    const auto p=trip::produit(e.genre==trip::Genre::Aucun?trip::Genre::Prisme:e.genre,e.variante);
    if(sure&&Trip.guirlande>=kGuirlande)bonus::guirlande(a.bonus);
    const int l=bonus::tirerLoot(a.bonus,int(p),sure,livre().loots);
    auto* c=a.butin.creer(rencontre::butin::kLoot+l,std::clamp(x,-float(m.X)+95.f,float(m.X)-95.f),std::clamp(y,-float(m.Y)+85.f,float(m.Y)-85.f),std::clamp(z-plan,260.f,1500.f),42,42,42);
    if(!c)return;
    c->cadeau=true;c->ronde=true;c->solide=false;c->vz=-kVitesseButin;c->finit=.45f;a.pause=kPauseButin;++a.laches;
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
    a.message.age+=dt;a.pause-=dt;a.coeur.age+=dt;bonus::pas(a.bonus,dt);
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
    for(const auto& ev:evenements())if(ev.Type==ERicocheySimEvent::PaddleCatch&&ev.bVraiRenvoi){
        bonus::renvoi(a.bonus);if(a.bonus.actif(bonus::ArcEnCiel))bonus::payer(a.bonus,2);
        // Plein cœur : un éclat ; cinq de suite, la boule s'enflamme.
        const float bx=float(ev.Ball.X)*w,by=-float(ev.Ball.Y)*h;
        float rx=bx-v.x,ry=by-v.y;
        for(int i=1;i<trip::vitres(e);++i){ // renvoyée par une jumelle : c'est son milieu à elle qui compte
            const float jx=(i==2?1.f:-1.f)*v.x,jy=(i==1?1.f:-1.f)*v.y;
            if(std::hypot(bx-jx,by-jy)<std::hypot(rx,ry)){rx=bx-jx;ry=by-jy;}
        }
        a.renvois.renvoi(rx,ry,demi,v.x,v.y);
        if(const int n=a.renvois.coeurs){
            a.coeur={bx,by,0.f,n};bonus::payer(a.bonus,n>2?2:1);signaler(Signal::Butin,26+32*std::min((n-1)%5,4),bx,by);
            if(n%5==0){a.bonus.loots[bonus::Feu]=std::max(a.bonus.loots[bonus::Feu],8.f);a.dire(Aventure::Trouve,bonus::Feu);signaler(Signal::Butin,27,bx,by,true);}
            if(n==10&&trouver(secret::MainDor)){if(a.bonus.charmes[bonus::MainSure])++a.bonus.souffles;else{bonus::choisir(a.bonus,bonus::MainSure);noter(&nuit::Livre::charmes,bonus::MainSure);}}
        }
        if(a.renvois.immobiles>=6&&trouver(secret::Zen))bonus::ramasser(a.bonus,bonus::Filet);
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
        a.trip=cle;bonus::nouveauTrip(a.bonus);
        {auto& l=livre();
         if(!nuit::decouvert(l,e.genre,e.variante))++a.neufs;
         nuit::decouvrir(l,e.genre,e.variante);if(const int mi=nuit::minutes(a.laNuit);mi>0)l.record=std::max(l.record,mi);ecrireLivre(a.robot);}
        static const char* force=std::getenv("TRIP_GARDIEN"); // essais
        static const char* salle=std::getenv("TRIP_SALLE");
        const Debut debut{fichesDisponibles(),int(trip::produit(e.genre,e.variante)),e.variante,
                          force?std::atoi(force):0,salle?std::atoi(salle):0,
                          e.genre==G::Enfer,force!=nullptr,salle!=nullptr};
        trip_programmer(&programme,&a.bonus.tirage,&debut);
    }
    const auto ouvrirSalle=[&](const rencontre::Fiche& f){
        trip_salle_ouverte(&programme);
        ++a.salles;e.gardien=trip::Gardien::La;
        rencontre::commencer(a.boss,programme.salle,f,e.voyages+nuit::rangNuit(livre().nuits),std::uint32_t(t.graine)^(a.trip*40503u+977u),mo);
        a.boss.force=a.reglages.force;rencontre::aider(a.boss,a.aide);a.dire(Aventure::Jeton,programme.salle);a.deuxieme=2.4f;
        t.ouvrir=true;t.ouverture=1.f;t.ruee=0.f;t.anneaux={};t.guirlande=0;t.refermer=-1.f;
        signaler(Signal::Rencontre,D::Paru,0,0,true);
    };
    // Le jeton : il passe lentement ; l'attraper ouvre la salle. Manqué, il repasse deux fois.
    if(!a.occupe()&&!trip::horsJeu(e)&&e.phase==P::Montee&&e.gardien==trip::Gardien::Attendu
       &&trip_jeton_passe(&programme,e.niveau,dt)){
        static const char* direct=std::getenv("TRIP_JETON"); // essais, TRIP_JETON=non : la salle s'ouvre sans lui
        if(direct&&*direct=='n'&&rencontre::fiche(programme.salle))ouvrirSalle(*rencontre::fiche(programme.salle));
        else{
            const auto pos=trip_position_jeton(&a.bonus.tirage);
            if(auto* c=a.butin.creer(bt::kJeton,pos.x,pos.y,1500,50,50,50)){
                c->cadeau=true;c->ronde=true;c->solide=false;c->vz=-400.f;c->finit=.5f;
                signaler(Signal::Butin,24,c->x,c->y);
            }
        }
    }
    // Le gardien paraît au sommet du trip : les murs s'ouvrent, les anneaux et les lancées s'arrêtent.
    if(e.gardien==trip::Gardien::La&&!a.occupe()&&a.boss.phase!=R::Fini){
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
        if(a.boss.quoi==rencontre::kSalleFlipper&&a.boss.phase==R::Joue&&a.secousse.pas(v.x,dt)&&a.boss.p[2]<=0.f){a.boss.p[2]=2.5f;if(!trouver(secret::Tilt)){a.dire(Aventure::Secret,secret::Tilt);signaler(Signal::Rencontre,D::Blesse,0,0,true);}}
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
        rencontre::avancer(a.boss,mo,v,q.data(),n,dt);
        std::uint32_t sorties=0;
        if(a.boss.phase==R::Joue||a.boss.phase==R::Gagne){
            sorties=trip_arene_revenir(&projection,q.data());
            const auto ecrire=[](const rencontre::Boule& s,auto& bille){
                bille.Ball={s.x,s.y};bille.BallVelocity={s.vx,s.vy};
                bille.BallDepth=s.z;bille.BallDepthVelocity=s.vz;
            };
            if(q[0].la)ecrire(q[0],b);
            for(int i=1;i<n;++i)ecrire(q[size_t(i)],b.ExtraBalls[i-1]);
        }
        for(const auto& d:a.boss.dits)switch(d.sorte){
            case D::Touche:case D::Casse:case D::Prise:bonus::payer(a.bonus,1);
                if(a.boss.quoi==rencontre::kSallePlateformes&&d.genre==rencontre::plateformes::Cache&&trouver(secret::Bloc))++a.bonus.souffles;
                signaler(Signal::Rencontre,d.sorte,d.x,d.y);if(d.sorte==D::Casse&&a.bonus.hasard()<.16f&&a.pause<=0.f)trouvailleTrip(d.x,d.y,plan+d.z,true);break;
            case D::Gagne:
                a.aide=std::max(0,a.aide-1); // il s'en sort : la main se retire, un cran à la fois
                if(a.boss.fiche->salle){++a.reussies;++a.bonus.souffles;a.dire(Aventure::Reussi,a.boss.quoi,noter(&nuit::Livre::salles,a.boss.quoi-rencontre::kPremiereSalle));bonus::payer(a.bonus,kEclatsGardien);signaler(Signal::Rencontre,d.sorte,0,0,true);break;}
                ++a.vaincus;a.gagne=true;a.dire(Aventure::Vaincu,a.boss.quoi,noter(&nuit::Livre::gardiens,a.boss.quoi));bonus::payer(a.bonus,kEclatsGardien);signaler(Signal::Rencontre,d.sorte,0,0,true);break;
            case D::Perdu:a.gagne=false;a.aide=std::min(3,a.aide+1);bonus::payer(a.bonus,10);
                if(!a.boss.fiche->salle&&a.laNuit.souffles>1){--a.laNuit.souffles;a.dire(Aventure::Emporte,a.boss.quoi);} // un gardien ne part pas les mains vides, mais il laisse toujours le dernier souffle
                else a.dire(a.boss.fiche->salle?Aventure::Finie:Aventure::Parti,a.boss.quoi);
                signaler(Signal::Rencontre,d.sorte,0,0,true);break;
            case D::Fini:{
                b.ExtraBalls.Reset();
                if(a.boss.fiche->salle){e.gardien=trip::Gardien::Attendu;break;}
                if(!a.gagne){e.gardien=trip::Gardien::Fait;break;}
                a.offre=bonus::proposer(a.bonus,livre().charmes);a.choix=0.f;signaler(Signal::Butin,21,0,0); // deux charmes : on en garde un
                for(int i=0;i<2;++i)if(auto* c=a.butin.creer(bt::kCharme+a.offre[size_t(i)],i?kCoteCharme:-kCoteCharme,0,1500,58,58,58)){c->cadeau=true;c->ronde=true;c->solide=false;c->vz=-900;c->finit=.6f;}
                break;}
            default:if(d.sorte==D::Blesse)++a.blessures;signaler(Signal::Rencontre,d.sorte,d.x,d.y);break;
        }
        // Les salles n'ont plus de cloisons. Un tir passé derrière toutes
        // les cibles sort du terrain. Les autres boules restent en jeu.
        if(sorties&&a.boss.phase==R::Joue&&!t.abri){
            for(int i=n-2;i>=0;--i){
                if(sorties & (1u << (i+1))){
                    b.ExtraBalls.RemoveAt(i);
                    for(int j=i;j<b.ExtraBalls.Num();++j)a.boss.avant[size_t(j+1)]=a.boss.avant[size_t(j+2)];
                }
            }
            if(sorties & 1u){
                ++t.bilan.sortiesArene;
                t.sansBoule=0.f;t.traces[0].vol=t.traces[1].vol=false;
                if(!b.ExtraBalls.IsEmpty()){
                    a.boss.avant[0]=a.boss.avant[size_t(b.ExtraBalls.Num())];
                    const auto x=b.ExtraBalls.Last();b.ExtraBalls.RemoveAt(b.ExtraBalls.Num()-1);
                    b.Ball=x.Ball;b.BallVelocity=x.BallVelocity;b.BallSpin=x.BallSpin;
                    b.BallDepth=x.BallDepth;b.BallDepthVelocity=x.BallDepthVelocity;
                }else{
                    b.bServiceDiffere=true;lois.attente=.18f;
                }
            }
        }
        // La deuxième boule : perdue, elle revient quatre secondes plus tard.
        const bool disponible=a.bonus.charmes[bonus::Jumelle]&&a.boss.phase==R::Joue
            &&!b.bServiceDiffere&&b.ExtraBalls.IsEmpty()&&q[0].la;
        if(trip_arene_jumelle(&a.deuxieme,dt,disponible))bouleEnPlusTrip(1);
    }

    // Ce qui flotte vers lui.
    const float relative=b.BallDepthVelocity*lois.rythme-FRicocheySimulation::LoisTrip::portage(b.Speed);
    const bool bouleArrive=!b.bBallStuck&&!b.bServiceDiffere&&!t.abri&&relative<0.f&&b.BallDepth<-relative*.38f;
    const bool plusRien=trip::horsJeu(e)||e.phase==P::Retour;
    if(a.choix>=0.f&&(a.choix+=dt)>kChoixTombe+8.f){if(a.offre[0]>=0){bonus::choisir(a.bonus,a.offre[0]);a.dire(Aventure::Garde,a.offre[0],noter(&nuit::Livre::charmes,a.offre[0]));signaler(Signal::Butin,22,0,0,true);}for(auto& k:a.butin.cibles)if(k.vive()&&k.genre>=bt::kCharme&&k.genre<bt::kEclat)k.mort=0.f;a.choix=-1.f;a.offre={-1,-1};e.gardien=trip::Gardien::Fait;} // jamais bloqué là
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
            const int c=d.genre-bt::kCharme;bonus::choisir(a.bonus,c);a.dire(Aventure::Garde,c,noter(&nuit::Livre::charmes,c));signaler(Signal::Butin,22,d.x,d.y,true);
            for(auto& k:a.butin.cibles)if(k.vive()&&k.genre>=bt::kCharme&&k.genre<bt::kEclat)k.mort=0.f; // l'autre s'en va
            a.choix=-1.f;a.offre={-1,-1};e.gardien=trip::Gardien::Fait;
        }else{
            const int l=d.genre-bt::kLoot;bonus::ramasser(a.bonus,l);++a.ramasses;a.dire(Aventure::Trouve,l,noter(&nuit::Livre::loots,l));signaler(Signal::Butin,l,d.x,d.y);
            if(l==bonus::Triple)bouleEnPlusTrip(2);
        }
    }
    if(a.bonus.souffles>0&&a.laNuit.souffles<kSoufflesMax&&a.message.age>1.2f&&(a.message.sorte!=Aventure::Souffle||a.message.age>kMessage)){--a.bonus.souffles;a.laNuit.souffles=std::min(kSoufflesMax,a.laNuit.souffles+1);a.dire(Aventure::Souffle,0);signaler(Signal::Butin,23,0,0,true);}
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
    if(e.phase==P::Envol&&e.envol>.10f&&e.envol<.66f){
        if((a.prochaineRibambelle-=dt)<=0.f){
            const int i=a.ribambelle++,k=i/9;const float u=float(i%9)/8.f,f=float(k*37%11)/11.f,s=k&1?-1.f:1.f;
            const float x=s*(230.f*std::sin(1.2f+2.6f*u+6.f*f)),y=(120.f-60.f*f)*std::cos(2.1f*u+4.f*f);
            if(auto* c=a.butin.creer(bt::kEclat,x,y,1250,17,17,17)){c->cadeau=true;c->ronde=true;c->solide=false;c->vz=-720.f;c->a=u;c->finit=.3f;c->marge=9.f;}
            a.prochaineRibambelle=i%9==8?.75f:.13f;
        }
    }
}

// Une ou deux boules de plus, qui partent de la première en s'écartant.
void Partie::bouleEnPlusTrip(int combien)
{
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

// Les gardiens, les trouvailles et les charmes dans la partie. Inclus à la fin de Partie.cpp, après PartieTrip.inl.
// La règle des rencontres est dans Rencontre.hpp, celle des bonus dans Bonus.hpp ; ici, on leur prête la vraie boule et la vraie vitre.

// Juste avant le pas : ce que les bonus changent aux lois du jeu.
void Partie::avantRencontreTrip(FRicocheyInputFrame& in)
{
    using namespace jeutrip;
    constexpr float dt=float(FRicocheySimulation::FixedDeltaSeconds);
    auto& a=Trip.aventure;auto& lois=Simulation.loisTrip();auto& b=Simulation.etatEssai();
    const auto& e=trip::courant();
    a.reglages=bonus::reglages(a.bonus);
    const auto& r=a.reglages;
    a.vitre+=(r.vitre-a.vitre)*(1.f-std::exp(-dt/.12f));
    lois.vitre=kDepart.vitre*a.vitre;
    a.envers+=std::clamp((r.envers&&!a.robot?1.f:0.f)-a.envers,-dt/.35f,dt/.35f);
    const float sens=1.f-2.f*a.envers*a.envers*(3.f-2.f*a.envers);
    in.PaddleX*=sens;in.PaddleY*=sens;
    lois.filet=a.bonus.actif(bonus::Filet);
    if(trip::horsJeu(e))return;
    const float relative=b.BallDepthVelocity*lois.rythme-FRicocheySimulation::LoisTrip::portage(b.Speed);
    float rythme=r.rythme;
    if(r.oeilLent&&relative<0.f&&b.BallDepth<420.f)rythme*=1.f-.28f*std::clamp((420.f-b.BallDepth)/180.f,0.f,1.f); // elle freine en arrivant sur lui
    lois.rythme*=rythme*nuit::bonusNuit(livre().nuits); // une nuit gagnée : la suivante va un peu plus vite
    if(lois.croisiere>0.f&&e.phase!=trip::Phase::Envol)lois.croisiere*=r.avance;
    if(b.bBallStuck||b.bServiceDiffere||Trip.abri)return;
    if(b.BallDepthVelocity>1.f)lois.rythme=std::max(lois.rythme,(FRicocheySimulation::LoisTrip::portage(float(b.Speed))+lois.avanceMinimale)/float(b.BallDepthVelocity)); // les ralentis se cumulent : partie devant, elle ne revient jamais sans avoir rien touché
    if(r.colle)b.GlueArmTime=.1f;
    if(r.feu)b.PierceTime=std::max(b.PierceTime,.1f);
    const auto m=monde();
    const float w=float(std::max(40.,m.X-BallRadius)),h=float(std::max(40.,m.Y-BallRadius));
    if(r.gravite>0.f)b.BallVelocity.Y-=560.f*r.gravite*dt/h;
    if(r.attraction>0.f&&relative<0.f){ // elle revient vers la vitre, sans jamais y être tirée d'un coup
        const float demi=demiRaquette(),vx=float(b.Paddle.X*std::max(40.,m.X-demi)),vy=float(b.Paddle.Y*std::max(40.,m.Y-demi));
        const float reste=std::max(.12f,b.BallDepth/std::max(200.f,-relative));
        const float ax=(vx-float(b.Ball.X)*w)/reste-float(b.BallVelocity.X)*w,ay=(vy-float(b.Ball.Y)*h)/reste-float(b.BallVelocity.Y)*h;
        b.BallVelocity.X+=std::clamp(ax,-420.f,420.f)*dt/w;b.BallVelocity.Y+=std::clamp(ay,-420.f,420.f)*dt/h;
    }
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
    const bool enArene=a.occupe();
    const float plan=float(b.Travel)+FRicocheyOriginalArtSpec::PaddleDepth;
    const rencontre::Monde mo{float(m.X),float(m.Y),BallRadius*a.reglages.boule};
    const rencontre::Vitre v{float(b.Paddle.X*std::max(40.,m.X-demi)),float(-b.Paddle.Y*std::max(40.,m.Y-demi)),demi};
    const auto signaler=[&](Signal::Sorte s,int quoi,float x,float y,bool fort=false){t.signaux.push_back({s,quoi,e.niveau,std::clamp(x/float(m.X),-1.f,1.f),std::clamp(y/float(m.Y),-1.f,1.f),fort});};
    a.message.age+=dt;a.pause-=dt;a.carte.age+=dt;a.coeur.age+=dt;bonus::pas(a.bonus,dt);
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
    if(e.phase==P::Fin&&!a.comptee){a.comptee=true;auto& l=livre();++l.parties;if(a.laNuit.aube)++l.nuits;l.record=std::max(l.record,nuit::minutes(a.laNuit));ecrireLivre(a.robot);}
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
            if(trouver(secret::Code)){a.bonus.souffles+=3;if(e.genre!=G::Enfer&&e.gardien==trip::Gardien::Attendu){if(a.salle<0||a.jeton>1e8f)a.salle=salleDe(a.jouees,a.bonus.hasard());a.jeton=1.5f;a.essais=0;}}
        }
    }
    // Un trip commence : on sait déjà quel gardien l'attend, son dessin a tout le trip pour se préparer.
    const std::uint32_t cle=e.genre==G::Aucun?0u:1u+std::uint32_t(e.genre)+8u*std::uint32_t(e.variante)+64u*std::uint32_t(e.voyages);
    if(cle&&cle!=a.trip){
        a.trip=cle;bonus::nouveauTrip(a.bonus);
        {auto& l=livre();a.carte={int(e.genre),e.variante,e.avant==G::Aucun?-.5f:-1.f,!nuit::decouvert(l,e.genre,e.variante),e.delire};
         if(a.carte.neuf)++a.neufs;
         nuit::decouvrir(l,e.genre,e.variante);if(const int mi=nuit::minutes(a.laNuit);mi>0)l.record=std::max(l.record,mi);ecrireLivre(a.robot);}
        const int p=int(trip::produit(e.genre,e.variante));
        static const char* force=std::getenv("TRIP_GARDIEN"); // essais : toujours celui-là
        a.quoi=force?std::atoi(force):gardienDe(trip::Produit(p),e.variante,a.dernier[size_t(p)],a.bonus.hasard());
        if(a.quoi>=0)a.dernier[size_t(p)]=a.quoi;
        // Un trip sur trois environ passe sans jeton ; jamais de salle d'arcade au fond d'un bad trip.
        static const char* salle=std::getenv("TRIP_SALLE"); // essais : toujours celle-là, tout de suite
        ++a.trips;a.essais=0;a.salle=e.genre==G::Enfer?-1:salle?std::atoi(salle):a.trips%3!=1?salleDe(a.jouees,a.bonus.hasard()):-1;
        a.jeton=a.salle<0||!rencontre::fiche(a.salle)?1e9f:salle?3.f:13.f+9.f*a.bonus.hasard();
    }
    const auto ouvrirSalle=[&](const rencontre::Fiche& f){
        a.jouees|=1u<<unsigned(a.salle-rencontre::kPremiereSalle);a.jeton=1e9f;++a.salles;e.gardien=trip::Gardien::La;
        rencontre::commencer(a.boss,a.salle,f,e.voyages+nuit::rangNuit(livre().nuits),std::uint32_t(t.graine)^(a.trip*40503u+977u),mo);
        a.boss.force=a.reglages.force;rencontre::aider(a.boss,a.aide);a.dire(Aventure::Jeton,a.salle);a.deuxieme=2.4f;
        t.ouvrir=true;t.ouverture=1.f;t.ruee=0.f;t.anneaux={};t.guirlande=0;t.refermer=-1.f;
        signaler(Signal::Rencontre,D::Paru,0,0,true);
    };
    // Le jeton : il passe lentement ; l'attraper ouvre la salle. Manqué, il repasse deux fois.
    if(a.salle>=0&&!a.occupe()&&!trip::horsJeu(e)&&e.phase==P::Montee&&e.gardien==trip::Gardien::Attendu&&e.niveau>1.2f&&a.essais<3&&(a.jeton-=dt)<=0.f){
        a.jeton=13.f;++a.essais;
        static const char* direct=std::getenv("TRIP_JETON"); // essais, TRIP_JETON=non : la salle s'ouvre sans lui
        if(direct&&*direct=='n'&&rencontre::fiche(a.salle))ouvrirSalle(*rencontre::fiche(a.salle));
        else if(auto* c=a.butin.creer(bt::kJeton,(a.bonus.hasard()<.5f?-1.f:1.f)*(60.f+150.f*a.bonus.hasard()),-60.f+120.f*a.bonus.hasard(),1500,50,50,50)){c->cadeau=true;c->ronde=true;c->solide=false;c->vz=-400.f;c->finit=.5f;signaler(Signal::Butin,24,c->x,c->y);}
    }
    // Le gardien paraît au sommet du trip : les murs s'ouvrent, les anneaux et les lancées s'arrêtent.
    if(e.gardien==trip::Gardien::La&&!a.occupe()&&a.boss.phase!=R::Fini){
        const auto* f=a.quoi>=0?rencontre::fiche(a.quoi):nullptr;
        if(!f)e.gardien=trip::Gardien::Fait;
        else{
            rencontre::commencer(a.boss,a.quoi,*f,e.voyages+nuit::rangNuit(livre().nuits),std::uint32_t(t.graine)^(a.trip*2654435761u),mo);
            a.boss.force=a.reglages.force;rencontre::aider(a.boss,a.aide);++a.venus;a.dire(Aventure::Paru,a.quoi);a.deuxieme=2.4f;
            t.ouvrir=true;t.ouverture=1.f;t.ruee=0.f;t.anneaux={};t.guirlande=0;t.refermer=-1.f;
            signaler(Signal::Rencontre,D::Paru,0,0,true);
        }
    }
    if(a.boss.active()){
        if(a.boss.quoi==rencontre::kSalleFlipper&&a.boss.phase==R::Joue&&a.secousse.pas(v.x,dt)&&a.boss.p[2]<=0.f){a.boss.p[2]=2.5f;if(!trouver(secret::Tilt)){a.dire(Aventure::Secret,secret::Tilt);signaler(Signal::Rencontre,D::Blesse,0,0,true);}}
        std::array<rencontre::Boule,rencontre::kBoules> q{};std::array<float,rencontre::kBoules> allure{};
        const float portage=FRicocheySimulation::LoisTrip::portage(b.Speed),rythme=std::max(.1f,lois.rythme);
        const auto lire=[&](const FVector2D& o,const FVector2D& vit,float z,float vz,bool la){return rencontre::Boule{float(o.X)*w,-float(o.Y)*h,z,float(vit.X)*w*rythme,-float(vit.Y)*h*rythme,vz*rythme-portage,la,a.reglages.feu};};
        q[0]=lire(b.Ball,b.BallVelocity,b.BallDepth,b.BallDepthVelocity,!b.bBallStuck&&!b.bServiceDiffere&&!t.abri);
        const int n=1+std::min(int(b.ExtraBalls.Num()),rencontre::kBoules-1);
        for(int i=1;i<n;++i){const auto& x=b.ExtraBalls[i-1];q[size_t(i)]=lire(x.Ball,x.BallVelocity,x.BallDepth,x.BallDepthVelocity,true);}
        for(int i=0;i<n;++i)allure[size_t(i)]=q[size_t(i)].vz;
        rencontre::avancer(a.boss,mo,v,q.data(),n,dt);
        const auto ecrire=[&](const rencontre::Boule& s,float avant,FVector2D& o,FVector2D& vit,float& z,float& vz){
            const float mx=rencontre::kCoteX/w,my=rencontre::kCoteY/h;
            o={s.x/w,-s.y/h};vit={std::clamp(s.vx/(w*rythme),-mx,mx),std::clamp(-s.vy/(h*rythme),-my,my)};z=std::max(1.f,s.z);if((s.vz<0.f)!=(avant<0.f))vz=-vz;};
        if(a.boss.phase==R::Joue||a.boss.phase==R::Gagne){
            if(q[0].la)ecrire(q[0],allure[0],b.Ball,b.BallVelocity,b.BallDepth,b.BallDepthVelocity);
            for(int i=1;i<n;++i){auto& x=b.ExtraBalls[i-1];ecrire(q[size_t(i)],allure[size_t(i)],x.Ball,x.BallVelocity,x.BallDepth,x.BallDepthVelocity);}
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
        if(a.boss.phase==R::Joue&&!t.abri){
            for(int i=b.ExtraBalls.Num()-1;i>=0;--i){
                const auto& x=b.ExtraBalls[i];
                if(x.BallDepth>kHorsArene&&x.BallDepthVelocity>0.f){
                    b.ExtraBalls.RemoveAt(i);
                    for(int j=i;j<b.ExtraBalls.Num();++j)a.boss.avant[size_t(j+1)]=a.boss.avant[size_t(j+2)];
                }
            }
            if(!b.bServiceDiffere&&!b.bBallStuck&&b.BallDepth>kHorsArene&&b.BallDepthVelocity>0.f){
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
        if(a.bonus.charmes[bonus::Jumelle]&&a.boss.phase==R::Joue&&!b.bServiceDiffere&&b.ExtraBalls.IsEmpty()&&q[0].la&&(a.deuxieme-=dt)<=0.f){a.deuxieme=4.f;bouleEnPlusTrip(1);}
    }

    // Ce qui flotte vers lui.
    const float relative=b.BallDepthVelocity*lois.rythme-FRicocheySimulation::LoisTrip::portage(b.Speed);
    const bool bouleArrive=!b.bBallStuck&&!b.bServiceDiffere&&!t.abri&&relative<0.f&&b.BallDepth<-relative*.38f;
    const bool plusRien=trip::horsJeu(e)||e.phase==P::Retour;
    if(a.choix>=0.f&&(a.choix+=dt)>kChoixTombe+8.f){if(a.offre[0]>=0){bonus::choisir(a.bonus,a.offre[0]);a.dire(Aventure::Garde,a.offre[0],noter(&nuit::Livre::charmes,a.offre[0]));signaler(Signal::Butin,22,0,0,true);}for(auto& k:a.butin.cibles)if(k.vive()&&k.genre>=bt::kCharme&&k.genre<bt::kEclat)k.mort=0.f;a.choix=-1.f;a.offre={-1,-1};e.gardien=trip::Gardien::Fait;} // jamais bloqué là
    for(auto& c:a.butin.cibles){
        if(!c.vive())continue;
        if(plusRien){c.genre=0;continue;}
        const float ex=v.x-c.x,ey=v.y-c.y;
        if(c.genre>=bt::kCharme&&c.genre<bt::kEclat){ // un charme attend devant la vitre qu'elle vienne à lui, et que la boule soit passée
            const bool vise=std::abs(ex)<demi+30.f&&std::abs(ey)<demi+60.f&&!bouleArrive,tard=a.choix>kChoixTombe;
            c.b+=std::clamp((vise?1.f:0.f)-c.b,-dt/.2f,dt/.2f);
            if(tard&&c.genre==bt::kCharme+a.offre[0]){c.x+=ex*std::min(1.f,5.f*dt);c.y+=ey*std::min(1.f,5.f*dt);}
            else c.y=10.f*std::sin(c.age*1.9f+c.x);
            c.vz=c.z>kAttenteCharme+4.f?-std::clamp((c.z-kAttenteCharme)*2.6f,60.f,900.f):vise||tard?-420.f:std::clamp((kAttenteCharme-c.z)*4.f,-60.f,60.f);
        }else if(a.reglages.attire||c.genre==bt::kEclat){const float k=std::min(1.f,(a.reglages.attire?3.2f:1.1f)*dt*std::clamp(1.f-c.z/900.f,0.f,1.f));c.x+=ex*k;c.y+=ey*k;}
    }
    a.butin.reste=1e9f; // rien ne presse ici
    rencontre::avancer(a.butin,mo,v,nullptr,0,dt);
    for(const auto& d:a.butin.dits){
        if(d.sorte!=D::Prise)continue;
        if(d.genre==bt::kJeton){
            const auto* f=a.salle>=0?rencontre::fiche(a.salle):nullptr;bonus::payer(a.bonus,3);signaler(Signal::Butin,25,d.x,d.y);
            if(!f||a.occupe()||e.gardien!=trip::Gardien::Attendu)continue;
            ouvrirSalle(*f);
        }
        else if(d.genre==bt::kEclat){bonus::payer(a.bonus,1);signaler(Signal::Butin,20,d.x,d.y);}
        else if(d.genre>=bt::kCharme){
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
    auto& b=Simulation.etatEssai();
    if(b.bBallStuck||b.bServiceDiffere||Trip.abri)return;
    const auto m=monde();
    const float w=float(std::max(40.,m.X-BallRadius)),h=float(std::max(40.,m.Y-BallRadius));
    for(int k=0;k<combien&&b.ExtraBalls.Num()<rencontre::kBoules-1;++k){
        FRicocheySimExtraBall x;x.Ball=b.Ball;x.BallDepth=std::max(20.f,b.BallDepth);
        const float s=(k+b.Volleys)%2?-1.f:1.f;
        x.BallVelocity.X=b.BallVelocity.X+s*210.f/w;x.BallVelocity.Y=b.BallVelocity.Y+(k?-1.f:1.f)*120.f/h;
        x.BallDepthVelocity=std::max(Trip.vitesse,std::abs(b.BallDepthVelocity));x.BallSpin=FVector2D::ZeroVector;
        b.ExtraBalls.Add(x);
        Trip.aventure.boss.avant[size_t(b.ExtraBalls.Num())].la=false;
    }
}

// Le robot parfait : il pare ce qu'on lui lance, choisit un charme, ramasse ce qui passe. Rend vrai s'il a mieux à faire que suivre la boule.
bool Partie::piloteRencontreTrip(float& x,float& y,float tBoule)
{
    using namespace jeutrip;
    auto& a=Trip.aventure;a.robot=true;
    float mieux=std::min(.8f,tBoule-.14f);bool oui=false;
    const auto regarder=[&](const rencontre::Rencontre& r,bool danger){
        for(const auto& c:r.cibles)if(c.vive()&&(danger?c.danger:c.cadeau)&&c.vz<0.f&&c.z>0.f){
            const float u=c.z/-c.vz;
            if(u<mieux){mieux=u;x=c.x+c.vx*u;y=c.y+c.vy*u;oui=true;}
        }
    };
    if(a.boss.active())regarder(a.boss,true);
    if(oui)return true;
    if(a.choix>=0.f){if(tBoule>.45f){x=a.venus%2?kCoteCharme:-kCoteCharme;y=0;return true;}return false;}
    regarder(a.butin,false);
    return oui;
}

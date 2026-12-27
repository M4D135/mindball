// Photos d'essai des trips, sans le déroulement du jeu. Inclus dans la vue du jeu.
//
//   Trip --poses <dossier> <liste> [largeur] [hauteur]
//
// Photographie hors écran le vrai couloir de l'essai, à la section 3, dans des états de trip forcés. Le robot
// joue d'abord quelques secondes, puis la simulation est figée : toutes
// les poses montrent le même instant, on peut les comparer pixel à pixel.
//   liste   : états séparés par des virgules, par exemple
//             sobre,prisme:3,dub:2>3@0.6,prisme:envol:0.4,dub:retour:0.5,penombre
//             (grammaire complète dans ImageTrip.hpp, lirePose).
//   largeur, hauteur : taille de l'image en pixels, 1920 × 1080 par défaut.
// Variables : TRIP_POSES_AVANCE = images (à 60 par seconde) jouées avant de figer, 110 par défaut ;
//             TRIP_SECTION = section de départ (3 par défaut ; 1 : le départ de la partie) ;
//             TRIP_POSES_COULOIR = jeu : l'ancien couloir des poses (mode sans fin du jeu, pilote du jeu) ;
//             TRIP_PLEINE = 1 : pleine définition (la touche N) ; TRIP_MARCHE = 0 à 6 : marche de l'image souple, 0 le plafond ;
//             TRIP_POSES_TRACE = 1 écrit l'état de la simulation toutes les 20 images ;
//             TRIP_POSES_MESURE = images dessinées par pose pour mesurer la carte graphique, 1 par défaut.
// Cette option remplit trip::courant() elle-même et ne sert qu'aux essais.
-(int)photographierPoses:(int)n choix:(char**)a{
    if(!test||profil||audio||self.window)return 3;
    self.paused=YES;limiteQA=~0u;
    NSString* dossier=[NSString stringWithUTF8String:a[0]];
    [NSFileManager.defaultManager createDirectoryAtPath:dossier withIntermediateDirectories:YES attributes:nil error:nil];
    const double largeur=n>2?std::atof(a[2]):1920,hauteur=n>3?std::atof(a[3]):1080;
    // Hors écran, la sortie fait deux pixels par point de la vue.
    self.frame=NSMakeRect(0,0,std::max(64.,largeur/2),std::max(64.,hauteur/2));
    // En mode d'essai, la vue lance d'elle-même une partie ordinaire à sa
    // douzième image (graine au hasard) : on se place après, pour que le
    // couloir photographié soit toujours le même.
    images=std::max(images,13u);
    partie=Partie{ERicocheyBareme::Ferro};
    const char* couloir=std::getenv("TRIP_POSES_COULOIR");
    const bool essaiTrip=!couloir||std::strcmp(couloir,"jeu");
    if(essaiTrip&&!std::getenv("TRIP_SECTION"))setenv("TRIP_SECTION","3",1);
    if(!(essaiTrip?partie.demarrerTrip():partie.demarrerPresentation(1)))return 5;
    scenarioTrip=jeutrip::RobotLibre;robotEssai=essaiTrip;
    partie.fenetre(self.bounds.size.width,self.bounds.size.height);
    effetsVisuels={};reste=0;[self entreesClavierRelachees];
    avance=boost=lance=NO;etat.avance=etat.boost=false;
    partieProfil=false;dernierStageProfil=-1;etat.nouveauRecord=false;
    etat.mode=int(ERicocheyRunMode::Infinite);etat.demo=false;etat.aideEnPause=false;
    etat.ecran=ui::Ecran::Jeu;
    const char* v=std::getenv("TRIP_POSES_AVANCE");
    const int avance60=v?std::atoi(v):110;
    v=std::getenv("TRIP_POSES_MESURE");
    const int mesure=std::max(1,v?std::atoi(v):1);
    v=std::getenv("TRIP_POSES_FILM");
    const int filmPoses=std::max(0,v?std::atoi(v):0);
    for(int i=0;i<avance60&&etat.ecran==ui::Ecran::Jeu;++i){
        trip::recommencer(trip::courant()); // ici le jeu ne décide de rien
        [self drawInMTKView:self];
        if(erreurGPU->load())return 4;
        if(std::getenv("TRIP_POSES_TRACE")&&i%20==0){
            const auto& t=partie.etat();
            printf("trace %d pas %lld trajet %.2f vitre %.4f %.4f boule %.4f %.4f %.2f collee %d vitesse %.2f\n",i,(long long)t.Tick,
                t.Travel,t.Paddle.X,t.Paddle.Y,t.Ball.X,t.Ball.Y,t.BallDepth,int(t.bBallStuck),t.Speed);
        }
    }
    if(etat.ecran!=ui::Ecran::Jeu){fprintf(stderr,"Poses : la partie s'est arrêtée avant la photo.\n");return 5;}
    // Centre de la vitre, dans le repère des fronts : celui du couloir dessiné (y vers le bas).
    const auto& sim=partie.etat();
    const auto monde=partie.monde();
    const float demi=partie.demiRaquette();
    const float vx=float(sim.Paddle.X)*std::max(40.f,float(monde.X)-demi);
    const float vy=-float(sim.Paddle.Y)*std::max(40.f,float(monde.Y)-demi);
    const float vz=float(sim.Travel)+FRicocheyOriginalArtSpec::PaddleDepth;
    const auto mediane=[](std::vector<double> t){
        if(t.empty())return 0.;
        std::sort(t.begin(),t.end());return t[t.size()/2];
    };
    const bool confortDuJoueur=etat.confort;
    etat.pleineDefinition=std::getenv("TRIP_PLEINE")!=nullptr;
    if(essaiTrip)partie.viderObjetsTrip();
    const Partie figee=partie; // la fin déplace le couloir : chaque pose repart du même instant
    int numero=0;
    std::string liste=a[1];
    for(size_t debut=0;debut<=liste.size();){
        auto fin=liste.find(',',debut);
        if(fin==std::string::npos)fin=liste.size();
        const std::string texte=liste.substr(debut,fin-debut);
        debut=fin+1;
        if(texte.empty())continue;
        imagetrip::Pose pose;
        // En fin de pose : +g<gardien>@<secondes>[@rang] le montre après tant de secondes d'une partie simulée ; +c<a>.<b> propose ces deux charmes ; +t : des trouvailles.
        std::string corps=texte;int gardien=-1,rangGardien=1,charmeA=-1,charmeB=-1;float quandGardien=4.f;bool trouvailles=false;int loot=-1,coeur=0,clin=-1;float heureNuit=-1.f;int souffles=3; // +n<heures>[_souffles] : la nuit à cette heure, le lieu qui se présente ; sur la fin, le panneau
        if(const auto g=corps.find("+g");g!=std::string::npos){std::sscanf(corps.c_str()+g+2,"%d@%f@%d",&gardien,&quandGardien,&rangGardien);corps.erase(g);}
        else if(const auto c=corps.find("+c");c!=std::string::npos&&std::isdigit(static_cast<unsigned char>(corps[c+2]))){std::sscanf(corps.c_str()+c+2,"%d.%d",&charmeA,&charmeB);corps.erase(c);}
        else if(const auto c=corps.find("+n");c!=std::string::npos){std::sscanf(corps.c_str()+c+2,"%f.%d",&heureNuit,&souffles);if(const auto p=corps.find('_',c);p!=std::string::npos)souffles=std::atoi(corps.c_str()+p+1);corps.erase(c);}
        else if(const auto c=corps.find("+k");c!=std::string::npos){coeur=std::atoi(corps.c_str()+c+2);corps.erase(c);} // +k<rang> : un renvoi plein cœur
        else if(const auto c=corps.find("+x");c!=std::string::npos){clin=std::atoi(corps.c_str()+c+2);corps.erase(c);} // +x<lequel> : un clin d'œil trouvé
        else if(const auto c=corps.find("+l");c!=std::string::npos){
            loot=bonus::indiceTrouvaille(std::string_view(corps).substr(c+2));
            if(loot<0){fprintf(stderr,"Trouvaille inconnue\n");return 6;}
            trouvailles=true;corps.erase(c);
        }
        else if(corps.size()>2&&corps.compare(corps.size()-2,2,"+b")==0){trouvailles=true;corps.erase(corps.size()-2);}
        if(!imagetrip::lirePose(corps,vx,vy,vz,pose)){fprintf(stderr,"Pose illisible : %s\n",texte.c_str());return 6;}
        std::string nom=texte;
        for(auto& c:nom)if(!std::isalnum(static_cast<unsigned char>(c)))c='-';
        etat.confort=pose.confort;
        partie=figee;
        if(essaiTrip&&pose.etat.phase==trip::Phase::Fin)partie.preparerFinTrip();
        if(essaiTrip&&(gardien>=0||charmeA>=0||trouvailles)){
            auto& a=partie.aventureEssai();const rencontre::Monde m;auto& d=rencontre::dessins();namespace bt=rencontre::butin;
            partie.viderCouloirTrip();d.compiler(rencontre::kButin);
            rencontre::commencer(a.butin,rencontre::kButin,bt::fiche,0,7,m);a.butin.phase=rencontre::Rencontre::Joue;a.bonus.gagnes=137;a.bonus.eclats=37;
            const auto poser=[&](int g,float x,float y,float z,float t){if(auto* c=a.butin.creer(g,x,y,z,t,t,t)){c->ronde=true;c->cadeau=true;c->age=z*.004f;}};
            if(gardien>=0&&rencontre::fiche(gardien)){
                d.compiler(gardien);bool pris=false;
                rencontre::jouer(gardien,rangGardien,1.f,3,[&](const rencontre::Rencontre& r,const rencontre::Boule&,const rencontre::Vitre&){if(!pris&&r.temps>=quandGardien){a.boss=r;pris=true;}});
            }
            if(charmeA>=0){a.offre={charmeA,charmeB};a.choix=3.f;poser(bt::kCharme+charmeA,-jeutrip::kCoteCharme,0,jeutrip::kAttenteCharme,58);poser(bt::kCharme+charmeB,jeutrip::kCoteCharme,0,jeutrip::kAttenteCharme,58);}
            if(trouvailles){const int k=numero*3;poser(1+k%16,-250,-60,420,42);poser(1+(k+1)%16,40,70,620,42);poser(1+(k+2)%16,260,-20,300,42);for(int i=0;i<9;++i)poser(bt::kEclat,-300+75.f*float(i),150.f-40.f*std::sin(.4f*float(i)),260+70.f*float(i),17);
                const int l=loot>=0?loot:k%16;a.bonus.loots[size_t(l)]=6.f;if(loot<0)a.bonus.loots[size_t((k+2)%16)]=3.f;a.dire(jeutrip::Aventure::Trouve,l);a.message.age=.6f;}
        }
        panneauPose=pose.panneau;
        etat.ecran=panneauPose==imagetrip::Panneau::Aucun?ui::Ecran::Jeu:ui::Ecran::Pause;
        etat.avertissement=avertissement::Absent;
        fonduFinTrip=0.f;
        if(essaiTrip&&coeur>0){auto& a=partie.aventureEssai();a.coeur={-70.f,30.f,.16f,coeur};}
        if(essaiTrip&&clin>=0){auto& a=partie.aventureEssai();a.dire(jeutrip::Aventure::Secret,clin);a.message.age=.6f;}
        if(essaiTrip&&heureNuit>=0.f){
            auto& a=partie.aventureEssai();auto& n=a.laNuit;n.heures=std::min(int(heureNuit),nuit::kHeures);n.avance=heureNuit-float(int(heureNuit));n.souffles=souffles;n.aube=n.heures>=nuit::kHeures;
            a.bonus.gagnes=137;a.bonus.eclats=37;
            if(pose.etat.phase==trip::Phase::Fin){a.recordAvant=n.heures>4?120:300;a.neufs=3;etat.ecran=ui::Ecran::Fin;fonduFinTrip=1.f;etat.avertissement=std::getenv("TRIP_CARNET")?avertissement::Carnet:avertissement::Absent;} // TRIP_CARNET=1 : le carnet ouvert
        }
        imagetrip::astralImpose()=pose.astral;
        ++images; // coupure franche pour le garde-fou contre les éclairs (Garde.hpp)
        const auto batPose=imagetrip::battementImpose();
        for(int f=0;f<filmPoses;++f){
            auto et=pose.etat;
            const float recul=float(filmPoses-f)/60.f;
            et.temps=std::max(0.f,et.temps-recul);
            et.horloge=std::max(0.f,et.horloge-recul);
            if(et.effroi>=0.f)et.effroi=et.effroi-recul>=0.f?et.effroi-recul:-1.f;
            for(auto& fr:et.fronts)if(fr.rayon>=0.f)fr.rayon=fr.rayon-trip::kVitesseOnde*recul>=0.f?fr.rayon-trip::kVitesseOnde*recul:-1.f;
            if(batPose){
                const float bpm=et.genre==trip::Genre::Dub?75.f:120.f;
                float m=batPose->mesure-recul*(bpm/60.f);m-=std::floor(m);
                imagetrip::battementImpose()=imagetrip::Battement{std::exp(-4.5f*m),m};
            }
            trip::courant()=et;
            reste=-1.;
            [self drawInMTKView:self];
            if(erreurGPU->load())return 4;
        }
        imagetrip::battementImpose()=batPose;
        const auto depart=gpuEssai.size();
        // Chaque rendu chronométré doit partir du même écho. La première
        // passe lit une texture et écrit l’autre, on conserve donc la source
        // et on refait tout le calcul sans remélanger le résultat précédent.
        const auto perceptionAvant=perceptionTrip.commune;
        const auto echoAvant=perceptionTrip.historique;
        for(int k=0;k<mesure;++k){
            if(k){
                perceptionTrip.commune=perceptionAvant;
                perceptionTrip.commune.derniere+=unsigned(k);
                perceptionTrip.historique=echoAvant;
            }
            trip::courant()=pose.etat;
            reste=-1.; // aucun pas de simulation : l'instant reste le même
            if(k==mesure-1)photoEssai=[dossier stringByAppendingPathComponent:
                [NSString stringWithFormat:@"%02d-%s.png",numero,nom.c_str()]];
            [self drawInMTKView:self];
            if(erreurGPU->load())return 4;
        }
        const std::vector<double> temps(gpuEssai.begin()+long(depart),gpuEssai.end());
        printf("%02d %-28s carte %.2f ms (médiane de %d), au mieux %.2f, au pire %.2f\n",numero,texte.c_str(),
            mediane(temps),mesure,*std::min_element(temps.begin(),temps.end()),*std::max_element(temps.begin(),temps.end()));
        if(panneauPose!=imagetrip::Panneau::Aucun){
            panneauPose=imagetrip::Panneau::Aucun;
            etat.reduireTransparence=NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceTransparency;
        }
        ++numero;
    }
    etat.confort=confortDuJoueur;
    imagetrip::battementImpose().reset();
    imagetrip::astralImpose().reset();
    trip::recommencer(trip::courant());
    printf("%d poses, image de %.0f × %.0f, pas %lld de la simulation, distance %.0f cm ; boule à %.0f cm\n",numero,
        largeur,hauteur,(long long)partie.etat().Tick,partie.etat().Travel,partie.etat().BallDepth);
    return 0;
}

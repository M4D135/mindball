// Photos d'essai des trips, sans le déroulement du jeu. Inclus dans la vue du jeu.
//
//   Mindball --poses <dossier> <liste> [largeur] [hauteur]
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
    imagetrip::SeancePoses seance(etat.confort);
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
        if(!imagetrip::lirePose(texte,vx,vy,vz,pose)){fprintf(stderr,"Pose illisible : %s\n",texte.c_str());return 6;}
        std::string nom=texte;
        for(auto& c:nom)if(!std::isalnum(static_cast<unsigned char>(c)))c='-';
        etat.confort=pose.confort;
        jeutrip::enConfort()=pose.confort;
        partie=figee;
        const auto& q=pose.parametres;
        if(essaiTrip&&!imagetrip::placerRencontre(partie,pose,numero)){
            fprintf(stderr,"Instant indisponible : %s\n",texte.c_str());return 6;
        }
        if(essaiTrip&&(q.option==PoseRencontre||q.option==PoseCharmes||q.option==PoseButin||q.option==PoseTrouvaille)){
            auto& d=rencontre::dessins();
            d.compiler(rencontre::kButin);
            if(q.option==PoseRencontre)d.compiler(q.indice);
        }
        panneauPose=pose.panneau;
        etat.ecran=panneauPose==imagetrip::Panneau::Aucun?ui::Ecran::Jeu:ui::Ecran::Pause;
        etat.avertissement=avertissement::Absent;
        fonduFinTrip=0.f;
        if(essaiTrip&&q.option==PoseNuit&&pose.etat.phase==trip::Phase::Fin){
            etat.ecran=ui::Ecran::Fin;fonduFinTrip=1.f;
            etat.avertissement=std::getenv("TRIP_CARNET")?avertissement::Carnet:avertissement::Absent;
        }
        imagetrip::vuePose()=pose.vue();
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
    printf("%d poses, image de %.0f × %.0f, pas %lld de la simulation, distance %.0f cm ; boule à %.0f cm\n",numero,
        largeur,hauteur,(long long)partie.etat().Tick,partie.etat().Travel,partie.etat().BallDepth);
    return numero ? 0 : 6;
}

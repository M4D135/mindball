#pragma once

// Recette interne du PE. La fenêtre ne devient jamais visible et ne reçoit
// que des messages synthétiques. Le rendu sur texture ne qualifie ni
// la cadence de présentation, ni la sortie waveOut du joueur.
int essaiEndurance(HINSTANCE programme,const std::filesystem::path& log,bool warp){
    std::ofstream out(log);
    if(!out)throw std::runtime_error("Journal endurance inaccessible");
    const auto verifier=[](bool ok,const char* erreur){if(!ok)throw std::runtime_error(erreur);};
    const auto racine=std::filesystem::temp_directory_path()/
        (L"Ricochey-endurance-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    verifier(CreateDirectoryW(racine.c_str(),nullptr)!=0,"Dossier temporaire non isole");
    struct Nettoyer {
        std::filesystem::path chemin;
        ~Nettoyer(){std::error_code ec;std::filesystem::remove_all(chemin,ec);}
    } nettoyage{racine};
    Application a(racine/L"Voyage-Prisme.sauve",true);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    // Seul le banc caché peut imposer le témoin synchrone ou le disque lent.
    a.directV3=std::getenv("RICOCHEY_QA_DEPOT_DIRECT")!=nullptr;
    a.retardV3=std::getenv("RICOCHEY_QA_DEPOT_LENT")?100:0;
    a.mesuresV3.reserve(voyage::sections);
    std::vector<voyage::loot::Point> attendus;
    uint64 trace=14695981039346656037ULL;
    const auto noter=[&](uint64 n){trace=(trace^n)*1099511628211ULL;};
#endif
    a.tailleCapture=true;
    const HWND fenetre=creerFenetre(programme,a);
    struct Fermer {HWND f;~Fermer(){DestroyWindow(f);}} fermer{fenetre};
    verifier(!IsWindowVisible(fenetre)&&!a.profilVitesse&&!a.actif,"Depart hors ecran");
    // Le format physique du vaisseau se fixe au lancement. Seul le client
    // de rendu est ensuite réduit pour le pilote logiciel de la CI.
    SendMessageW(fenetre,WM_SIZE,SIZE_RESTORED,MAKELPARAM(1280,828));
    son::detail::demarrer();
    struct Couper {~Couper(){son::detail::arreter();}} couper;
    son::volumes(.7f,.55f);
#ifdef RICOCHEY_CANDIDAT_VOYAGE
    a.graineRecette=0x5ba9df300001ULL;
    SendMessageW(fenetre,WM_KEYDOWN,'1',0);
    SendMessageW(fenetre,WM_KEYUP,'1',0);
    verifier(a.actif&&a.jeu.voyageLong()&&a.jeu.pointVoyageLoot()&&
        a.jeu.pointVoyageLoot()->graine==a.graineRecette,"Commande Voyage au titre");
    out<<"VOYAGE C1 titre, touche 1 et profil V3 isole"<<std::endl;
#else
    verifier(a.choisirVoyage(Application::R::CreerCapsules,false,{},0x5ba9df300001ULL),
             "Creation du Voyage V3");
#endif
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    verifier(bool(a.fileV3)!=a.directV3,"Mode de sauvegarde inattendu");
    out<<"DEPOT direct="<<a.directV3<<" retard_ms="<<a.retardV3<<std::endl;
#endif
    out<<"ENDURANCE demande="<<(warp?"WARP":"HARDWARE")<<" texture 320x207, pas 120 Hz, PCM sans sortie, sans Present"<<std::endl;
    a.rendu=std::make_unique<win::Moteur>(nullptr,warp,ressources());
    out<<"pilote=D3D_DRIVER_TYPE_"<<(a.rendu->warp()?"WARP":"HARDWARE")<<std::endl;
#ifdef RICOCHEY_VIRAGES_LOCAL
    const auto id=renduvirages::identifierDXGI(a.rendu->peripheriqueQA(),!warp);
    out<<id.ligne<<std::endl;
    verifier(!id.refus,"Adaptateur non admissible pour le test materiel");
#else
    verifier(warp,"Test materiel sans identification DXGI interdit");
#endif
    verifier(a.rendu->warp()==warp,"Repli logiciel non admissible pour le test materiel");
    using Horloge=std::chrono::steady_clock;
    const auto debut=Horloge::now();
    const auto ms=[](auto t){return std::chrono::duration<double,std::milli>(Horloge::now()-t).count();};
    double pirePas=0,pireRendu=0,pirePCM=0,pireReprise=0,pireRaccord=0;
    unsigned images=0,raccords=0,reprises=0,pas=0,sansAvance=0,maxSansAvance=0,avecSon=0,photos=0;
    constexpr int trames=son::detail::frequence/120;
    std::array<float,2*trames> pcm{};
    const auto image=[&](const wchar_t* capture=nullptr){
        if(!capture)SendMessageW(fenetre,WM_SIZE,SIZE_RESTORED,MAKELPARAM(320,207));
        const auto t=Horloge::now();
        a.dessiner(1.f/60.f,true,false);
        // Synchronisation explicite à chaque échantillon, pas de cadence déduite.
        const auto pixels=capture?a.rendu->couleurs(log.parent_path()/capture):a.rendu->couleurs();
        verifier(pixels>100,"Image D3D11 vide");
        pireRendu=std::max(pireRendu,ms(t));
        ++images;
        if(!capture)SendMessageW(fenetre,WM_SIZE,SIZE_RESTORED,MAKELPARAM(1280,828));
    };
    const auto bilan=[&](const char* phase){
        const auto processus=GetCurrentProcess();
        PROCESS_MEMORY_COUNTERS_EX mem{};mem.cb=sizeof mem;
        DWORD poignees=0;
        verifier(GetProcessMemoryInfo(processus,reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),sizeof mem)
                 &&GetProcessHandleCount(processus,&poignees),"Compteurs processus inaccessibles");
        const auto& e=a.jeu.etat();
        out<<phase<<" pas="<<pas<<" tick="<<e.Tick<<" section="<<e.Stage+1<<" z="<<e.Travel<<" vies="<<e.Lives
           <<" images="<<images<<" raccords="<<raccords<<" reprises="<<reprises
           <<" handles="<<poignees<<" GDI="<<GetGuiResources(processus,GR_GDIOBJECTS)
           <<" USER="<<GetGuiResources(processus,GR_USEROBJECTS)<<" prive_Mio="<<mem.PrivateUsage/1048576.
           <<" rss_Mio="<<mem.WorkingSetSize/1048576.<<" max_pas_ms="<<pirePas
           <<" max_raccord_ms="<<pireRaccord<<" max_rendu_lecture_ms="<<pireRendu
           <<" max_mixage_ms="<<pirePCM<<" max_R_ms="<<pireReprise<<" max_stationnaire_pas="<<maxSansAvance
           <<" pcm_non_nul="<<avecSon<<" reel_s="<<ms(debut)/1000.<<std::endl;
    };
    PiloteVoyage pilote;
    unsigned echecsIci=0,serieMax=0;
    const auto avancer=[&](bool rater){
        const auto& e=a.jeu.etat();
        const auto avant=e.Tick;
        const int section=e.Stage;
        const auto z=e.Travel;
        const bool mobile=!rater&&PiloteVoyage::mobile(a.jeu);
        const auto cmd=mobile?pilote.pas(a.jeu,a.w,a.h):a.jeu.pilote();
        // Même grille souris que le client de départ. Les mesures à 320 px ne
        // doivent pas quantifier la visée. Changer légèrement de visée après
        // un échec évite de répéter la même commande au même pas indéfiniment.
        const int ecart=mobile||echecsIci<2?0:(echecsIci%2?1:-1)*(1+int(echecsIci/2)%6);
        const int x=rater?(e.Ball.X>0?0:a.w):std::clamp(int(std::lround((1.+cmd.PaddleX)*a.w*.5))+ecart,0,int(a.w));
        const int y=rater?(e.Ball.Y>0?a.h:0):int(std::lround((1.-cmd.PaddleY)*a.h*.5));
        SendMessageW(fenetre,WM_MOUSEMOVE,0,MAKELPARAM(x,y));
        const bool avancerIci=!mobile||cmd.bAdvance;
        const bool turbo=mobile&&cmd.bBoost;
        if(e.bBallStuck&&a.avanceBis)SendMessageW(fenetre,WM_KEYUP,VK_SPACE,0);
        if(!a.avanceBis&&(avancerIci||e.bBallStuck))SendMessageW(fenetre,WM_KEYDOWN,VK_SPACE,0);
        if(!avancerIci&&a.avanceBis)SendMessageW(fenetre,WM_KEYUP,VK_SPACE,0);
        if(turbo!=a.boost)SendMessageW(fenetre,turbo?WM_KEYDOWN:WM_KEYUP,'S',0);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        a.blocageV3=-1.;
        noter(x);noter(y);noter(a.lancer);noter(a.avanceBis);noter(a.boost);
#endif
        const auto t=Horloge::now();
        verifier(a.pas()&&a.jeu.etat().Tick==avant+1,"Pas de jeu interrompu");
        const double duree=ms(t);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        noter(a.jeu.trajectoireQA());noter(a.jeu.etat().Score);noter(a.jeu.etat().Lives);
#endif
        pirePas=std::max(pirePas,duree);
        ++pas;
        if(section!=a.jeu.etat().Stage){
            echecsIci=0;
            ++raccords;pireRaccord=std::max(pireRaccord,duree);
            // Le jeu doit pouvoir simuler le pas suivant sans attendre le disque.
            verifier(!a.echecV3&&a.lectureV3.point&&a.lectureV3.point==a.jeu.pointVoyageLoot(),"Demande absente");
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            verifier(a.blocageV3>=0.&&a.blocageV3<=duree,"Mesure depot V3 absente");
            attendus.push_back(*a.lectureV3.point);
            out<<"TEMPS section="<<a.jeu.etat().Stage+1<<" pas_ms="<<duree<<" blocage_ms="<<a.blocageV3
               <<" reste_ms="<<duree-a.blocageV3<<std::endl;
#endif
            bilan("SAS");
        }
        sansAvance=!rater&&a.jeu.etat().Travel==z?sansAvance+1:0;
        maxSansAvance=std::max(maxSansAvance,sansAvance);
        const auto mix=Horloge::now();
        son::detail::publierPhaseJouee(son::detail::melanger(pcm.data(),trames));
        pirePCM=std::max(pirePCM,ms(mix));
        if(std::any_of(pcm.begin(),pcm.end(),[](float v){return v!=0.f;}))++avecSon;
        if(!(pas%120)){
            MSG message{};
            while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){
                verifier(message.message!=WM_QUIT,"Fermeture inattendue");
                TranslateMessage(&message);DispatchMessageW(&message);
            }
            verifier(!IsWindowVisible(fenetre)&&a.actif&&!a.pause,"Etat Win32 inattendu");
        }
    };
    const auto acheverCommande=[&]{
#ifdef RICOCHEY_CANDIDAT_VOYAGE
        const auto fin=Horloge::now()+std::chrono::seconds(10);
        while(a.suiteV3){
            verifier(Horloge::now()<fin&&a.avisV3!=win::AvisSauvegarde::Echec,"Commande de navigation non terminee");
            MSG message{};
            while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){
                verifier(message.message!=WM_QUIT,"Fermeture inattendue");
                TranslateMessage(&message);DispatchMessageW(&message);
            }
            a.avancerAttenteV3();
            if(a.suiteV3)MsgWaitForMultipleObjectsEx(0,nullptr,8,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        }
#endif
    };
    const auto rejouer=[&]{
        const auto p=a.lectureV3.point;
        verifier(p.has_value()&&a.jeu.perdu(),"Pas de point de reprise");
        const auto t=Horloge::now();
        SendMessageW(fenetre,WM_KEYDOWN,'R',0);
        SendMessageW(fenetre,WM_KEYUP,'R',0);
        pireReprise=std::max(pireReprise,ms(t));
        acheverCommande();
        verifier(!a.echecV3&&a.depotV3.lire().point==p&&!a.jeu.perdu()&&a.jeu.sauvegardeVoyage()==p->reprise&&a.jeu.etat().Travel==0.
                 &&a.jeu.pointVoyageLoot()==p&&!a.pause&&a.actif,"Reprise R depuis le dernier sas");
        pilote={};
        serieMax=std::max(serieMax,++echecsIci);
        ++reprises;sansAvance=0;
    };
    image();bilan("DEBUT");
    for(int i=0;i<60000&&a.jeu.etat().Stage==0&&!a.jeu.perdu();++i)avancer(false);
    const auto sasDeux=a.lectureV3.point;
    verifier(sasDeux&&sasDeux->reprise.section==1&&a.jeu.etat().Stage==1&&!a.jeu.perdu(),"Sas 2 absent");
    for(int i=0;i<60000&&!a.jeu.perdu()&&a.jeu.etat().Stage==1;++i)
        avancer(a.jeu.etat().Travel>4000.);
    verifier(a.jeu.perdu()&&a.jeu.etat().Stage==1&&a.jeu.etat().Travel>4000.&&
             a.lectureV3.point==sasDeux,"Defaite en courbe ou sauvegarde du sas 2 incorrecte");
    const auto tickFin=a.jeu.etat().Tick;
    for(int i=0;i<120;++i)verifier(!a.pas()&&a.jeu.etat().Tick==tickFin,"Fin instable");
    image(L"fin-partie.bmp");
    verifier(a.cockpit.aideComplete()&&a.cockpit.aideAffichee().find(L"REPRENDRE")!=std::wstring::npos,
             "Aide de reprise manquante");
    bilan("FIN_VIES");
    rejouer();
    verifier(a.jeu.etat().Stage==1&&a.jeu.pointVoyageLoot()==sasDeux,"Mauvais sas apres R");
    avancer(false);image(L"reprise.bmp");bilan("REPRISE");
    constexpr unsigned duree=15*60*120;
    for(unsigned i=1;i<=duree;++i){
        avancer(false);
        constexpr double poses[]{4200.,4950.,5650.};
        constexpr const wchar_t* noms[]{L"virage-entree.bmp",L"virage-milieu.bmp",L"virage-sortie.bmp"};
        if(a.jeu.etat().Stage==1&&photos<std::size(poses)&&a.jeu.etat().Travel>=poses[photos]){
            image(noms[photos]);
            const auto debutCourbe=a.jeu.debutVirageVoyage();
            const auto oeil=a.cadre.vue.oeil;
            verifier(debutCourbe>0.&&std::abs(oeil.w-debutCourbe)<.01&&oeil.x==0.f&&oeil.y==0.f,
                     "Ancre de projection de la courbe absente ou decentrage au sas");
            out<<"PROJECTION ancre="<<oeil.w<<" oeil_z="<<oeil.z<<std::endl;
            ++photos;
            bilan("COURBE");
        }
        if(i%240==0)image();
        if(i%3600==0)bilan("VOL");
        if(a.jeu.perdu())rejouer();
    }
    out<<"SERIE_MAX echecs_au_meme_sas="<<serieMax<<std::endl;
    verifier(raccords>=2&&photos==3&&avecSon&&images>=450&&!a.profilVitesse&&!a.point,"Endurance incomplete");
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    verifier(a.attendreV3()&&a.depotV3.lire().point==a.jeu.pointVoyageLoot(),"Dernier point absent");
    verifier(a.mesuresV3.size()==attendus.size()&&attendus.size()==raccords,"Nombre de depots incorrect");
    for(size_t i=0;i<attendus.size();++i){
        const auto& m=a.mesuresV3[i];
        verifier(m.point==attendus[i],"Ordre ou contenu de sauvegarde incorrect");
        out<<"ECRITURE section="<<m.point.reprise.section+1<<" disque_ms="<<m.depot<<" simulation_ms="<<m.attente<<std::endl;
        for(unsigned char c:voyage::loot::encoder(m.point))noter(c);
    }
    out<<"TRACE pas="<<pas<<" raccords="<<raccords<<" reprises="<<reprises<<" empreinte="<<trace<<std::endl;
    // Cas réduit indépendant, après la vraie endurance. Reprendre le test CPU
    // de la caisse avec le même rendu et le cockpit de la fenêtre cachée.
    bilan("FIN_ENDURANCE");
    const auto sauvegarde=a.depotV3.lire().point;
    a.jeu=Partie{};a.effets={};a.relacher();
    SendMessageW(fenetre,WM_SIZE,SIZE_RESTORED,MAKELPARAM(440,680));
    verifierCaisseVoyage(a.jeu,[&](int n){
        const auto avant=a.jeu.trajectoireQA();
        image(n==1?L"caisse-perte.bmp":n==20?L"caisse-attente.bmp":L"caisse-service.bmp");
        const auto& texte=a.cockpit.aideAffichee();
        const bool aide=texte==L"DÉPLACE LA RAQUETTE POUR SERVIR";
        // Le bas du cockpit redevient vide au service. aideComplete()
        // ne peut être vraie que lorsqu'un texte a été dessiné.
        if(n<21)verifier(aide&&a.cockpit.aideComplete(),"Aide de service manquante ou tronquee");
        else verifier(texte.empty()&&!a.cockpit.aideComplete(),"Consigne de service encore affichee");
        verifier(avant==a.jeu.trajectoireQA()&&!IsWindowVisible(fenetre),"Recette caisse intrusive");
        out<<"CAISSE S38 pas="<<n<<" vies="<<a.jeu.etat().Lives<<" attente="<<a.jeu.etat().bServiceDiffere
           <<" aide="<<aide<<std::endl;
    });
    verifier(sauvegarde==a.depotV3.lire().point,"Caisse a modifie le checkpoint");
#endif
    const auto dernier=a.lectureV3.point;
    SendMessageW(fenetre,WM_KEYDOWN,'T',0);
    acheverCommande();
    verifier(!a.echecV3&&a.depotV3.lire().point==dernier,"Dernier point non conserve au titre");
    verifier(!a.actif&&!a.rendu&&!IsWindowVisible(fenetre),"Retour au titre");
    bilan("PASS");
    return 0;
}

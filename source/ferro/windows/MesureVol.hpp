#pragma once
// Mesure locale du client Windows. Sans relecture en vol (3 captures dans la recette caisse), aucune commande
// adressée au bureau, pas de sortie sur le profil du jeu.
int diagnosticVol(HINSTANCE instance) {
    using namespace chronovol;
    int argc=0;
    auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!argv||argc!=4||std::wstring_view(argv[2])!=L"--journal")return 2;
    const std::wstring_view choix(argv[1]);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    const bool caisse=choix==L"--mesurer-caisse"||choix==L"--mesurer-caisse-warp";
#else
    constexpr bool caisse=false;
#endif
    const bool logiciel=(caisse&&choix==L"--mesurer-caisse-warp")||choix==L"--mesurer-warp"||choix==L"--mesurer-warp-dynamique"||choix==L"--mesurer-warp-file1";
    if(!caisse&&!logiciel&&choix!=L"--mesurer-vol"&&choix!=L"--mesurer-vol-dynamique"&&choix!=L"--mesurer-vol-file1")return 2;
    const bool fileCourte=choix.ends_with(L"-file1");
    dynamique=choix.ends_with(L"-dynamique");
    const unsigned objectif=logiciel?6000u:14400u;
    const std::filesystem::path log=argv[3];LocalFree(argv);
    if(!std::filesystem::equivalent(log.parent_path(),std::filesystem::current_path())||std::filesystem::exists(log))return 3;
    std::ofstream out(log);
    if(!out)return 4;
    std::vector<Ligne> lignes;
    lignes.reserve(30000);
    std::atomic<bool> fini=false;
    std::thread veille([&]{
        std::ofstream rapport("attentes.txt");
        unsigned dernier=0,tours=0;
        while(!fini){
            Sleep(100);
            if(dernier!=numero){dernier=numero;tours=0;}
            else if(++tours==5||tours%10==0)rapport<<dernier<<" "<<phase.load()<<" "<<100*tours<<" ms"<<std::endl;
        }
    });
    int code=0;
    unsigned visibles=0;
    try{
        const auto exiger=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
        LASTINPUTINFO repos{sizeof(LASTINPUTINFO)};
        exiger(GetLastInputInfo(&repos)&&(logiciel||GetTickCount()-repos.dwTime>5000),"PC actif");
        const auto libre=[&]{
            LASTINPUTINFO entree{sizeof(LASTINPUTINFO)};
            return GetLastInputInfo(&entree)&&entree.dwTime==repos.dwTime;
        };
        const auto base=log.parent_path()/L"ProfilMesure";
        exiger(std::filesystem::create_directory(base),"Profil de mesure deja present");
        Application a(base/L"Voyage-Prisme.sauve",true);
        a.tailleCapture=true;a.graineRecette=0x5ba9df300001ULL;
        const HWND f=creerFenetre(instance,a);
        struct Fermer {HWND f; ~Fermer(){if(IsWindow(f))DestroyWindow(f);}} ferme{f};
        SetWindowLongPtrW(f,GWL_EXSTYLE,GetWindowLongPtrW(f,GWL_EXSTYLE)|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW);
        RECT r{0,0,1280,828};
        AdjustWindowRectEx(&r,WS_OVERLAPPEDWINDOW,TRUE,DWORD(GetWindowLongPtrW(f,GWL_EXSTYLE)));
        exiger(SetWindowPos(f,nullptr,18,18,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED),"Taille");
        exiger(a.w==1280&&a.h==828,"Client 1280x828 requis");
        const auto touche=[&](WPARAM c){SendMessageW(f,WM_KEYDOWN,c,0);SendMessageW(f,WM_KEYUP,c,0);};
        touche('1');
        exiger(a.actif&&a.fileV3&&a.jeu.pointVoyageLoot()&&a.jeu.pointVoyageLoot()->graine==a.graineRecette,"Depart V3");
        win::XInput manette;
        phase="initialisation";
        const auto depart=H::now();
        if(logiciel){
            // Le monde reste celui du départ. Le rendu WARP en CI est réduit.
            RECT compact{0,0,640,414};
            AdjustWindowRectEx(&compact,WS_OVERLAPPEDWINDOW,TRUE,DWORD(GetWindowLongPtrW(f,GWL_EXSTYLE)));
            exiger(SetWindowPos(f,nullptr,18,18,compact.right-compact.left,compact.bottom-compact.top,SWP_NOZORDER|SWP_NOACTIVATE),"Taille WARP");
        }
        a.rendu=std::make_unique<win::Moteur>(f,logiciel,ressources());
        const auto gpu=renduvirages::identifierDXGI(a.rendu->peripheriqueQA(),!logiciel);
        out<<(logiciel?"WARP ":"HARDWARE ")<<gpu.ligne<<" dynamique="<<dynamique<<" creation_ms="<<ms(depart)<<" w="<<a.w<<" h="<<a.h<<std::endl;
        exiger(!gpu.refus&&a.rendu->warp()==logiciel,"GPU incorrect");
        {
            // Le réglage est local à ce périphérique de mesure. Le témoin reste en configuration initiale.
            Microsoft::WRL::ComPtr<IDXGIDevice1> dxgi;
            win::verifier(a.rendu->peripheriqueQA()->QueryInterface(IID_PPV_ARGS(&dxgi)),"IDXGIDevice1");
            UINT avant=0,apres=0;
            win::verifier(dxgi->GetMaximumFrameLatency(&avant),"File initiale DXGI");
            if(fileCourte)win::verifier(dxgi->SetMaximumFrameLatency(1),"Limite DXGI");
            win::verifier(dxgi->GetMaximumFrameLatency(&apres),"File effective DXGI");
            out<<"MaximumFrameLatency initial="<<avant<<" effectif="<<apres<<std::endl;
            exiger(apres==(fileCourte?1u:avant),"File non confirmee");
        }
        exiger(libre(),"Retour utilisateur avant affichage");
        // Utiliser la vraie sortie, avec les deux niveaux du jeu à zéro.
        son::volumes(0,0);
        const bool audio=son::ouvrir();
        struct Son {~Son(){son::fermer();}} sonActif;
        son::volumes(0,0);
        out<<"waveOut="<<audio<<" niveaux=0,0"<<std::endl;
        ShowWindow(f,SW_SHOWNOACTIVATE);UpdateWindow(f);
        exiger(IsWindowVisible(f)&&GetForegroundWindow()!=f,"Activation inattendue");
        win::HorlogePas cadence;
        auto debut=H::now(),ancien=debut,titre=debut,perte=debut;
        unsigned pas=0,prises=0,echecs=0,sections=0;
        bool attente=false;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(caisse){
            // Le point d'approche provient du test CPU existant. Ensuite, le
            // client reçoit la position de souris entière et traite chaque pas.
            exiger(a.attendreV3(),"Ecriture initiale");
            const auto sauvegarde=a.depotV3.lire().point;
            a.jeu=Partie{};a.effets={};a.relacher();
            RECT portrait{0,0,440,680};
            AdjustWindowRectEx(&portrait,WS_OVERLAPPEDWINDOW,TRUE,DWORD(GetWindowLongPtrW(f,GWL_EXSTYLE)));
            exiger(SetWindowPos(f,nullptr,18,18,portrait.right-portrait.left,portrait.bottom-portrait.top,SWP_NOZORDER|SWP_NOACTIVATE)&&a.w==440&&a.h==680,"Portrait 440x680");
            verifierCaisseVoyage(a.jeu,[&](int n){
                const auto avant=a.jeu.trajectoireQA();
                const auto& texte=a.cockpit.aideAffichee();
                if(n<21)exiger(texte==L"DÉPLACE LA RAQUETTE POUR SERVIR"&&a.cockpit.aideComplete(),"Aide absente ou tronquee");
                else exiger(texte.empty()&&!a.cockpit.aideComplete(),"Aide encore affichee");
                // Image témoin distincte après Present, sans la chronométrer.
                a.dessiner(0.f,true,false);
                exiger(a.rendu->couleurs(log.parent_path()/("caisse-"+std::to_string(n)+".bmp"))>100,"Capture vide");
                exiger(a.jeu.trajectoireQA()==avant,"Etat modifie par capture");
                out<<"CAISSE S38 pas="<<n<<" vies="<<a.jeu.etat().Lives<<" attente="<<a.jeu.etat().bServiceDiffere
                   <<" aide="<<a.cockpit.aideComplete()<<std::endl;
            },[&](const FRicocheyInputFrame& cmd){
                exiger(libre()&&GetForegroundWindow()!=f&&IsWindowVisible(f)&&!IsIconic(f),"Interruption utilisateur");
                MSG msg;
                while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
                    exiger(msg.message!=WM_QUIT,"Fermeture de la fenetre");
                    TranslateMessage(&msg);DispatchMessageW(&msg);
                }
                const int x=int(std::lround((1.+cmd.PaddleX)*a.w*.5)),y=int(std::lround((1.-cmd.PaddleY)*a.h*.5));
                image={};++numero;
                const auto t=H::now();image.t=ms(debut);
                const auto tick=a.jeu.etat().Tick;
                SendMessageW(f,WM_MOUSEMOVE,0,MAKELPARAM(x,y));
                {Montre m(image.pas,"simulation");exiger(a.pas()&&a.jeu.etat().Tick==tick+1,"Pas interrompu");}
                a.dessiner(1.f/120.f);
                exiger(image.code==S_OK,"Image non presentee");
                ++pas;++visibles;
                const auto& e=a.jeu.etat();
                image.n=1;image.tick=e.Tick;image.z=e.Travel;image.s=e.Stage+1;image.vies=e.Lives;image.bloque=e.bServiceDiffere;
                image.total=ms(t);image.scene-=image.gpu+image.hud;image.hud-=image.transfert+image.gdi;image.gpu-=image.present+image.textures;
                lignes.push_back(image);
                out<<"WIN32 x="<<x<<" y="<<y<<" tick="<<e.Tick<<" vies="<<e.Lives<<" attente="<<e.bServiceDiffere<<" hr="<<image.code<<std::endl;
            });
            exiger(pas==21&&visibles==pas&&a.depotV3.lire().point==sauvegarde,"Recette caisse incomplete");
        }
#endif
        while(!caisse&&pas<objectif&&ms(debut)<160000.){
            if(!libre()||GetForegroundWindow()==f||IsIconic(f)||!IsWindowVisible(f)){out<<"Interruption utilisateur"<<std::endl;code=9;break;}
            auto t=H::now();image={};image.t=ms(debut);++numero;
            {
                Montre m(image.messages,"messages");
                MSG msg;
                while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
                    exiger(msg.message!=WM_QUIT,"Fermeture de la fenetre");
                    TranslateMessage(&msg);DispatchMessageW(&msg);
                }
            }
            const auto maintenant=H::now();
            {
                Montre m(image.pad,"XInput");DWORD source=0;
                const auto pad=manette.echantillon(source);
                a.routerPad(pad,source,false);
            }
            const double elapsed=std::chrono::duration<double>(maintenant-ancien).count();
            ancien=maintenant;cadence.ajouter(elapsed);
            if(attente&&ms(perte)>=600.){
                Montre m(image.reprise,"reprise");
                const auto point=a.lectureV3.point;
                touche('R');
                exiger(a.actif&&!a.jeu.perdu()&&a.jeu.pointVoyageLoot()==point&&a.jeu.etat().Travel==0.,"Reprise incorrecte");
                ++prises;++echecs;attente=false;
            }
            while(cadence.prelever()){
                if(attente)continue;
                Montre m(image.pas,"simulation");
                const auto &e=a.jeu.etat();
                const auto s=e.Stage;
                const bool rater=prises==0&&s==1&&e.Travel>4000.;
                const auto cmd=a.jeu.pilote();
                const int ecart=echecs<2?0:(echecs%2?1:-1)*(1+int(echecs/2)%6);
                const int x=rater?(e.Ball.X>0?0:a.w):std::clamp(int(std::lround((1.+cmd.PaddleX)*a.w*.5))+ecart,0,int(a.w));
                const int y=rater?(e.Ball.Y>0?a.h:0):int(std::lround((1.-cmd.PaddleY)*a.h*.5));
                SendMessageW(f,WM_MOUSEMOVE,0,MAKELPARAM(x,y));
                if(!a.avanceBis)SendMessageW(f,WM_KEYDOWN,VK_SPACE,0);
                if(e.bBallStuck){SendMessageW(f,WM_KEYUP,VK_SPACE,0);SendMessageW(f,WM_KEYDOWN,VK_SPACE,0);}
                exiger(a.pas(),"Aucun pas");
                ++pas;++image.n;
                if(s!=e.Stage){++sections;echecs=0;}
                if(a.jeu.perdu()){attente=true;perte=H::now();}
            }
            if(maintenant-titre>=std::chrono::milliseconds(200)){
                Montre m(image.titre,"titre");titre=maintenant;a.afficherTitreVol();
            }
            exiger(a.actif&&a.w&&a.h,"Client inactif");
            phase="dessin";
            a.dessiner(float(elapsed));
            image.total=ms(t);
            visibles+=image.code==S_OK;
            const auto& e=a.jeu.etat();
            image.tick=e.Tick;image.z=e.Travel;image.s=e.Stage+1;image.vies=e.Lives;
            image.fin=a.jeu.perdu();image.bloque=e.bServiceDiffere;
            image.scene-=image.gpu+image.hud;image.hud-=image.transfert+image.gdi;image.gpu-=image.present+image.textures;
            lignes.push_back(image);
            phase="journal";
            if(numero%300==1||image.total>=100||image.depot||image.reprise)
                out<<numero<<" t="<<image.t<<" tick="<<image.tick<<" s="<<image.s<<" vies="<<image.vies
                   <<" ms="<<image.total<<" scene="<<image.scene<<" commandes="<<image.gpu<<" textures="<<image.textures
                   <<" present="<<image.present<<" hr="<<image.code<<" pas="<<image.pas<<" pad="<<image.pad<<" R="<<image.reprise<<std::endl;
            if(image.code==DXGI_STATUS_OCCLUDED)Sleep(20);
        }
        phase="retour";
        const auto retour=H::now();
        touche('T');
        exiger(!a.actif&&!a.echecV3&&a.depotV3.lire().point==a.lectureV3.point,"Erreur retour titre");
        out<<"BILAN frames="<<lignes.size()<<" pas="<<pas<<" sas="<<sections<<" R="<<prises<<" T_ms="<<ms(retour)<<" duree_ms="<<ms(debut)<<std::endl;
        out<<"Present S_OK="<<visibles<<std::endl;
        if(!code&&!caisse)exiger(pas>=objectif&&sections>=2&&prises&&visibles,"Parcours incomplet ou aucune presentation");
    }catch(const std::exception& e){out<<"ARRET "<<e.what()<<" phase="<<phase.load()<<std::endl;code=5;}
    fini=true;veille.join();
    std::ofstream csv("images.tsv");
    csv<<"t total messages pad pas depot titre R taille scene commandes textures present hr n tick s z vies fin bloque hud transfert gdi\n";
    for(auto& l:lignes)csv<<l.t<<' '<<l.total<<' '<<l.messages<<' '<<l.pad<<' '<<l.pas<<' '<<l.depot<<' '<<l.titre<<' '<<l.reprise<<' '<<l.taille<<' '<<l.scene<<' '<<l.gpu<<' '<<l.textures<<' '<<l.present<<' '<<l.code<<' '<<l.n<<' '<<l.tick<<' '<<l.s<<' '<<l.z<<' '<<l.vies<<' '<<l.fin<<' '<<l.bloque<<' '<<l.hud<<' '<<l.transfert<<' '<<l.gdi<<'\n';
    out<<"FIN code="<<code<<std::endl;
    return code;
}

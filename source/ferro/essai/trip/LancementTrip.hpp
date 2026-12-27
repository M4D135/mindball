// Le vrai lancement de « Trip » (sans argument). Inclus par Mac.mm après l'application.
// Au tout premier lancement, macOS compile les nuanceurs pendant plusieurs secondes. Avant, rien ne s'affichait
// pendant ce temps. Maintenant la fenêtre s'ouvre noire et passe en plein écran tout de suite ; la compilation se
// fait d'un autre fil ; la vue du jeu prend la place du noir quand elle est prête et que le plein écran est installé.
// L'ouverture (la sortie du corps) commence donc toujours à l'écran, jamais pendant l'animation de macOS.
//   TRIP_CACHEE=<secondes>  essai : le même chemin avec une fenêtre jamais montrée, sans son ; le jeu tourne le temps
//                           demandé, à soixante images par seconde, puis dit ce qu'il a fait et sort. TRIP_VUE="1710 1107" :
//                           taille en points ; TRIP_SCENARIO=prisme : qui joue. L'heure d'affichage est calculée (Solidite.hpp).
//   TRIP_GESTES="20:echap 23:echap 30:n 40:plan"  avec TRIP_CACHEE : ce que fait le joueur, et quand (secondes de jeu), par les
//                           méthodes mêmes que macOS appelle : echap, n, r, 1, 2, 3 (clavier), plan (premier plan perdu),
//                           bouton (clic sur la pause), confort (son bouton en pause), taille (vue de 1280 x 720), cmdq, fermer (la fenêtre).
//   TRIP_PAS_FIXE=<images>  avec TRIP_CACHEE : cette partie-là, toujours la même, puis sort (Solidite.hpp).
//   TRIP_AVERTISSEMENT=1    avec TRIP_CACHEE : l'écran d'avertissement n'est pas sauté ; gestes jouer et jouerconfort : ses boutons.
//   TRIP_DERRIERE=1         avec TRIP_CACHEE : le joueur a changé d'application pendant l'attente.
// Le journal de séance s'ouvre ici (Carnet.hpp) ; TRIP_JOURNAL=0 : pas de journal.
#pragma once
// Un geste d'essai en fenêtre cachée (TRIP_GESTES).
static void gesteTrip(const std::string& g,NSWindow* win,Jeu* vue,RicocheyApp* delegue){
    const auto touche=[&](unsigned short code,NSString* c,NSEventModifierFlags avec=0){
        return [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:avec timestamp:CACurrentMediaTime()
            windowNumber:win.windowNumber context:nil characters:c charactersIgnoringModifiers:c isARepeat:NO keyCode:code];
    };
    const auto clic=[&](double x,double y){
        const auto b=vue.bounds.size;
        for(auto type:{NSEventTypeLeftMouseDown,NSEventTypeLeftMouseUp}){
            auto e=[NSEvent mouseEventWithType:type location:NSMakePoint(x*b.width,(1.-y)*b.height) modifierFlags:0 timestamp:CACurrentMediaTime()
                windowNumber:win.windowNumber context:nil eventNumber:0 clickCount:1 pressure:1];
            if(type==NSEventTypeLeftMouseDown)[vue mouseDown:e];else [vue mouseUp:e];
        }
    };
    if(g=="echap")[vue keyDown:touche(53,@"\x1b")];
    else if(g=="n")[vue keyDown:touche(45,@"n")];
    else if(g=="r")[vue keyDown:touche(15,@"r")];
    else if(g=="1")[vue keyDown:touche(18,@"&")];
    else if(g=="2")[vue keyDown:touche(19,@"é")];
    else if(g=="3")[vue keyDown:touche(20,@"\"")];
    else if(g=="plan")[delegue windowDidResignKey:[NSNotification notificationWithName:NSWindowDidResignKeyNotification object:win]];
    else if(g=="bouton")clic(1.-56./vue.bounds.size.width,31./vue.bounds.size.height);
    else if(g=="confort"){const auto c=verreui::dialogue(false,true);clic((c.x+c.w*.5)/956.,(c.y+c.h-64.-49.+19.5)/440.);}
    else if(g=="jouer"||g=="jouerconfort"){
        const auto p=[vue boutonAvertissement:g=="jouer"?avertissement::Jouer:avertissement::JouerConfort];
        if(p.x<0){printf("geste : %s, pas d'avertissement à l'écran\n",g.c_str());fflush(stdout);return;}
        clic(p.x/vue.bounds.size.width,p.y/vue.bounds.size.height);
    }
    else if(g=="taille")[win setContentSize:NSMakeSize(1280,720)];
    else if(g=="cmdq")[NSApp postEvent:touche(12,@"q",NSEventModifierFlagCommand) atStart:NO];
    else if(g=="fermer"){[win close];[NSApp terminate:nil];} // une fenêtre jamais montrée ne compte pas pour la dernière fermée
    else{fprintf(stderr,"Geste inconnu : %s\n",g.c_str());exit(2);}
    printf("geste : %s\n",g.c_str());fflush(stdout);
}
static int ouvrirTrip(NSApplication* app,RicocheyApp* delegue,id<MTLDevice> gpu){
    const char* essai=std::getenv("TRIP_CACHEE");
    const bool cachee=essai!=nullptr;
    const double duree=essai?std::max(1.,std::atof(essai)):0.;
    const double debut=CACurrentMediaTime();
    if(const char* v=std::getenv("TRIP_JOURNAL");!v||std::atoi(v))journal::Carnet::ici()=std::make_shared<journal::Carnet>(debut);
    if(cachee)[app setActivationPolicy:NSApplicationActivationPolicyProhibited];

    auto win=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,1100,690) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|
        NSWindowStyleMaskResizable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    auto barre=[NSMenu new];auto application=[NSMenuItem new];[barre addItem:application];
    auto commandes=[NSMenu new];[commandes addItemWithTitle:@"Quitter " TRIP_NOM action:@selector(terminate:) keyEquivalent:@"q"];
    application.submenu=commandes;app.mainMenu=barre;
    win.delegate=delegue;win.releasedWhenClosed=NO;win.title=@TRIP_NOM;win.contentMinSize=NSMakeSize(400,330);
    win.backgroundColor=NSColor.blackColor;
    if(const char* taille=cachee?std::getenv("TRIP_VUE"):nullptr){
        double w=0,h=0;if(std::sscanf(taille,"%lf%*[ x]%lf",&w,&h)==2&&w>=400&&h>=330)[win setContentSize:NSMakeSize(w,h)];
    }
    auto noir=[[NSView alloc] initWithFrame:NSMakeRect(0,0,1100,690)]; // la fenêtre lui donne sa taille
    noir.wantsLayer=YES;noir.layer.backgroundColor=CGColorGetConstantColor(kCGColorBlack);
    // Après trois secondes de noir seulement : le joueur ne doit pas croire que c'est bloqué.
    auto mot=[NSTextField labelWithString:@"Premier lancement : les images se préparent…"];
    mot.textColor=[NSColor colorWithWhite:.45 alpha:1.];mot.font=[NSFont systemFontOfSize:15];mot.alignment=NSTextAlignmentCenter;
    mot.frame=NSMakeRect(0,330,1100,24);mot.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin|NSViewMaxYMargin;mot.hidden=YES;
    [noir addSubview:mot];
    win.contentView=noir;[win center];
    if(cachee)delegue.pleinEcranRepondu=YES; // jamais montrée, jamais en plein écran
    else{
        // La fenêtre apparaît avant la création du jeu et la lecture du profil.
        auto support=[NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject;
        auto fichier=[[support URLByAppendingPathComponent:@TRIP_DOSSIER isDirectory:YES] URLByAppendingPathComponent:@"Profil.plist"];
        id regles=[NSDictionary dictionaryWithContentsOfURL:fichier error:nil][@"Options"];
        NSDictionary* options=[regles isKindOfClass:NSDictionary.class]?regles:nil;
        auto choix=[&](NSString* cle, bool sinon){
            id v=options[cle];
            return [v isKindOfClass:NSNumber.class]?bool([v boolValue]):sinon;
        };
        bool plein=choix(@"PleinEcran",true);
        if(!plein&&choix(@"Portrait",false)){
            CGFloat h=std::min<CGFloat>(900,win.screen.visibleFrame.size.height-60);
            [win setContentSize:NSMakeSize(h*.65,h)];[win center];
        }
        [win makeKeyAndOrderFront:nil];[app activate];
        if(plein)[win toggleFullScreen:nil];else delegue.pleinEcranRepondu=YES;
    }

    struct Depart {std::atomic_bool pret{false};std::string faute;Jeu* __strong vue=nil;double jeuA=0,nuanceurs=0;bool devant=false;std::vector<std::pair<double,std::string>> gestes;};
    const auto depart=std::make_shared<Depart>();
    const auto echouer=[](const std::string& faute){
        fprintf(stderr,TRIP_NOM " : %s\n",faute.c_str());
        if(auto* c=journal::carnet())c->finir("le jeu n'a pas pu démarrer");
        if(std::getenv("TRIP_CACHEE"))exit(2);
        auto alerte=[NSAlert new];alerte.messageText=@TRIP_NOM " ne peut pas démarrer";
        alerte.informativeText=[NSString stringWithUTF8String:faute.c_str()]?:@"";
        [alerte runModal];[NSApp terminate:nil];
    };
    if(const char* gestes=cachee?std::getenv("TRIP_GESTES"):nullptr){
        double quand=0;char nom[32];int lu=0;
        for(;std::sscanf(gestes," %lf:%31s%n",&quand,nom,&lu)==2;gestes+=lu)depart->gestes.emplace_back(quand,nom);
    }
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        const double t0=CACurrentMediaTime();
        @autoreleasepool{try{imagetrip::prechauffer(gpu);imagetrip::lieux().jouer();}catch(const std::exception& e){depart->faute=e.what();}}
        depart->nuanceurs=CACurrentMediaTime()-t0;
        depart->pret=true;
    });
    // Le joueur a pu changer d'application pendant l'attente : la partie ne part pas sans lui. Tout de suite si le jeu
    // n'est pas l'application active ; si seule la fenêtre n'a pas encore le clavier, macOS a une demi-seconde pour le
    // lui rendre ; et pas pendant le passage en plein écran, où il le retire un instant.
    const auto regarderDevant=[=](double t){
        if(depart->devant||!(cachee||delegue.pleinEcranRepondu||t-debut>8.))return;
        const bool actif=cachee?!std::getenv("TRIP_DERRIERE"):app.isActive;
        if(actif&&(cachee||win.isKeyWindow))depart->devant=true;
        else if(!actif||t-depart->jeuA>.5){depart->devant=true;[depart->vue lancerSansPremierPlan];}
    };
    [NSTimer scheduledTimerWithTimeInterval:1./60. repeats:YES block:^(NSTimer* montre){
        const double t=CACurrentMediaTime();
        if(depart->vue){ // le jeu tourne ; en fenêtre cachée, on attend la fin de l'essai
            regarderDevant(t);
            if(!cachee){if(depart->devant)[montre invalidate];return;}
            while(!depart->gestes.empty()&&t-depart->jeuA>=depart->gestes.front().first){
                const auto g=depart->gestes.front().second;depart->gestes.erase(depart->gestes.begin());
                gesteTrip(g,win,depart->vue,delegue);
            }
            if(t-depart->jeuA>duree){[montre invalidate];exit([depart->vue bilanCache:t-depart->jeuA]);}
            return;
        }
        if(t-debut>3.&&mot.hidden){mot.hidden=NO;if(auto* c=journal::carnet())c->s.tete.ligneMontree=true;}
        // Le plein écran prend une seconde ; s'il ne répond pas, on n'attend pas plus de quatre.
        if(!depart->pret||(!delegue.pleinEcranRepondu&&t-debut<4.))return;
        if(!depart->faute.empty()){[montre invalidate];echouer(depart->faute);return;}
        try{
            auto vue=[[Jeu alloc] initAvecGPU:gpu test:NO];
            delegue.jeu=vue;
            win.contentView=vue;[win makeFirstResponder:vue];[win layoutIfNeeded];
            if(win.styleMask&NSWindowStyleMaskFullScreen)[vue pleinEcranReel:YES];
            if(auto* c=journal::carnet()){
                c->suivi=[vue suiviDuJournal];c->s.tete.nuanceurs=depart->nuanceurs;c->s.tete.pret=CACurrentMediaTime()-debut;
                c->decrire(win,vue,[vue confortDuJournal]);
            }
            if([vue avertissementDu])[vue avertirTrip]; // au premier lancement : la partie part quand il est passé
            else if(cachee)[vue lancerTrip];
            else [vue accueilTrip];
            if(auto* c=journal::carnet())c->ecrire(false);
            if(cachee){
                // Écran éteint, macOS ne demande plus d'images : on bat la mesure à sa place, toujours pareil.
                [vue jouerCache];vue.paused=YES;
                static dispatch_source_t mesure=dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER,0,DISPATCH_TIMER_STRICT,dispatch_get_main_queue());
                dispatch_source_set_timer(mesure,dispatch_time(DISPATCH_TIME_NOW,0),NSEC_PER_SEC/60,0);
                dispatch_source_set_event_handler(mesure,^{[vue draw];if(imagetrip::pasFixe()&&[vue imagesFaites]>=imagetrip::pasFixe())exit([vue bilanCache:imagetrip::pasFixe()/60.]);});
                dispatch_resume(mesure);
            }
            depart->vue=vue;depart->jeuA=CACurrentMediaTime();
            regarderDevant(depart->jeuA); // avant la première image : ni image ni son sans personne devant
            if(imagetrip::dire()){printf("lancement : fenêtre noire à %.2f s, jeu à %.2f s\n",0.,depart->jeuA-debut);fflush(stdout);}
        }catch(const std::exception& e){[montre invalidate];echouer(e.what());}
    }];
    [app run];
    app.delegate=nil;
    return 0;
}

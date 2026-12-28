// Départ, touches et essais hors écran de « Trip ». Inclus dans la vue du jeu.
-(void)accueilTrip{
    [self entreesClavierRelachees];menu.effacerFocus();reste=0;effetsVisuels={};
    etat.demoTrip=false;etat.attenteTitre=0;etat.ecran=ui::Ecran::Titre;
    etat.aideEnPause=false;etat.avertissement=0;etat.avance=etat.boost=false;
    jeutrip::presenter(false);jeutrip::auHasard()=false;
    departSonTrip=NO;son::tripOuverture(0.f);
    if(!partie.enTrip())partie.demarrerTrip();
}
-(void)avancerTitreTrip:(double)dt{
    if(partie.enTrip()&&etat.avancerTitre(dt))[self agir:{ui::Action::Demonstration}];
}
-(void)lancerTrip{
    const bool spectacle=etat.demoTrip;
    if(!spectacle)jeutrip::presenter(false,etat.difficulte,etat.croisiereRapide);
    // Le hasard, seulement pour un vrai joueur : pas pour un essai, un robot, une photo ou la fenêtre cachée.
    jeutrip::auHasard()=!spectacle&&!test&&!robotEssai&&!std::getenv("TRIP_CACHEE");
    if(spectacle){
        partie=Partie{ERicocheyBareme::Ferro};
        if(!partie.demarrerTripParcoursDemo())return;
    }else if(partie.enTrip()&&etat.ecran!=ui::Ecran::Titre)partie.rejouer();
    else{
        partie=Partie{ERicocheyBareme::Ferro};
        if(!partie.demarrerTrip())return;
    }
    partie.fenetre(self.bounds.size.width,self.bounds.size.height);
    effetsVisuels={};reste=0;[self entreesClavierRelachees];
    avance=boost=lance=NO;etat.avance=etat.boost=false;
    partieProfil=false;dernierStageProfil=-1;etat.nouveauRecord=false;
    etat.mode=int(ERicocheyRunMode::Infinite);etat.demo=false;etat.aideEnPause=false;
    etat.ecran=ui::Ecran::Jeu;
    soupleTrip.silence([self instantTrip]); // une seconde sans juger la vitesse du Mac
    departSonTrip=YES;
    if(spectacle)return; // même ouverture et même son que la partie jouée
    if(auto* c=journal::carnet()){c->s.situation(CACurrentMediaTime(),journal::Ecran::Jeu,entreeTrip);c->s.partie(CACurrentMediaTime(),partie.jeuTrip().bilan.parties,entreeTrip,false);}
}
// L'avertissement (Avertissement.hpp, AffichageTrip.hpp) : au vrai lancement, tant que cette version du texte n'a pas été passée.
// Les robots, les photos et la fenêtre cachée le sautent, sauf avec TRIP_AVERTISSEMENT=1.
-(BOOL)avertissementDu{
    if(!profil||((test||std::getenv("TRIP_CACHEE"))&&!std::getenv("TRIP_AVERTISSEMENT")))return NO;
    return profil->options.avertissement<avertissement::kVersion;
}
// Rien ne part avant qu'il soit passé : ni image du jeu, ni ouverture, ni son. Une partie est prête derrière, à l'arrêt, et l'écran la
// couvre entièrement ; elle est jetée au choix.
-(void)avertirTrip{
    partie=Partie{ERicocheyBareme::Ferro};
    if(!partie.demarrerTrip())return;
    partie.fenetre(self.bounds.size.width,self.bounds.size.height);
    [self entreesClavierRelachees];menu.effacerFocus();
    etat.ecran=ui::Ecran::Pause;etat.avertissement=avertissement::AvantDeJouer;etat.langueAvertissement=avertissement::langue();
    // Première fois, et macOS demande de réduire les animations : Confort est allumé, et son bouton est celui qu'on voit d'abord.
    const char* essai=std::getenv("TRIP_REDUIRE"); // essais : fait comme si macOS le demandait (1) ou non (0)
    if((!profil||!profil->options.avertissement)&&(essai?std::atoi(essai)!=0:NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion))etat.confort=true;
}
// Oui si un réglage est à enregistrer. « Jouer » éteint Confort, « Jouer en Confort » l'allume : le bouton dit ce qu'on aura.
-(BOOL)choisirAvertissement:(int)choix{
    if(etat.avertissement!=avertissement::AvantDeJouer){
        if(etat.ecran!=ui::Ecran::Pause&&etat.ecran!=ui::Ecran::Fin)return NO;
        if(choix==avertissement::OuvrirCarnet)etat.avertissement=avertissement::Carnet;
        else if(choix==avertissement::Ouvrir){etat.avertissement=avertissement::Relu;etat.langueAvertissement=avertissement::langue();}
        else if(choix==avertissement::Fermer)etat.avertissement=avertissement::Absent;
        menu.effacerFocus();return NO;
    }
    if(choix!=avertissement::Jouer&&choix!=avertissement::JouerConfort)return NO;
    etat.confort=choix==avertissement::JouerConfort;etat.avertissement=avertissement::Absent;menu.effacerFocus();
    if(profil)profil->options.avertissement=avertissement::kVersion;
    if(!audio&&!test&&!std::getenv("TRIP_CACHEE"))audio=son::ouvrir();
    if(!test&&!std::getenv("TRIP_CACHEE"))[self accueilTrip];
    else{partie=Partie{ERicocheyBareme::Ferro};[self lancerTrip];}
    return YES;
}
// Le bouton choisi au clavier ou à la manette ; sinon celui que l'écran met en avant.
-(void)validerAvertissement{
    auto choix=menu.confirmerFocus(etat.ecran);
    if(choix.action==ui::Action::Aucune)
        choix={ui::Action::Avertissement,etat.avertissement!=avertissement::AvantDeJouer?avertissement::Fermer:etat.confort?avertissement::JouerConfort:avertissement::Jouer};
    [self agir:choix];
}
-(void)toucheAvertissement:(NSEvent*)e{
    if(e.isARepeat)return; // une touche restée enfoncée ne le passe pas
    switch(e.keyCode){
        case 48:menu.tabuler(etat.ecran,e.modifierFlags&NSEventModifierFlagShift?-1:1,etat.vol);break;
        case 123:case 126:menu.tabuler(etat.ecran,-1,etat.vol);break;
        case 124:case 125:menu.tabuler(etat.ecran,1,etat.vol);break;
        case 36:case 76:case 49:[self validerAvertissement];break;
        case 53:if(etat.avertissement!=avertissement::AvantDeJouer)[self choisirAvertissement:avertissement::Fermer];break;
        default:break;
    }
}
-(void)manetteAvertissement:(int)direction valider:(BOOL)valider retour:(BOOL)retour{
    if(direction)menu.tabuler(etat.ecran,direction,etat.vol);
    if(valider)[self validerAvertissement];
    else if(retour&&etat.avertissement!=avertissement::AvantDeJouer)[self choisirAvertissement:avertissement::Fermer];
}
// Essais : le milieu d'un bouton de cet écran, en points, y vers le bas. x négatif : il n'est pas là.
-(NSPoint)boutonAvertissement:(int)choix{
    const auto b=self.bounds.size;
    double x0=1e9,y0=1e9,x1=-1,y1=-1;
    for(double y=2;y<b.height;y+=4)for(double x=2;x<b.width;x+=4){
        const auto c=menu.clic(x,y);
        if(c.action!=ui::Action::Avertissement||c.valeur!=choix)continue;
        x0=std::min(x0,x);y0=std::min(y0,y);x1=std::max(x1,x);y1=std::max(y1,y);
    }
    return x1<0?NSMakePoint(-1,-1):NSMakePoint(.5*(x0+x1),.5*(y0+y1));
}
// L'ouverture s'entend à la première image qui avance, pas avant : au vrai lancement, la première image lit les textures
// et prend du temps, et le son partait seul devant (constat de la relecture).
-(void)sonnerDepartTrip{
    departSonTrip=NO;
    son::lancer();
    // Le son suit l'image à la seconde : l'air s'ouvre quand le couloir paraît, et choc de la fin à 86 %.
    son::tripOuverture(trip::dureeSon(trip::courant()));
    son::tripDureeFin(trip::kChoc*trip::kFin);
}
// Pause : Échap, le bouton, ou la fenêtre qui perd le premier plan. L'image s'arrête, mais le son du corps continue tout
// seul : pendant l'ouverture, l'air s'ouvre donc tout de suite, et la reprise rejoue la sortie du corps, image et son
// ensemble. Pendant les deux secondes de la fin, pas de pause : il n'y a plus rien à perdre et le panneau arrive.
-(void)pauserTrip{
    if(etat.demoTrip){[self accueilTrip];return;}
    const auto& e=trip::courant();
    if(e.phase==trip::Phase::Fin)return;
    if(e.sortie<1.f){departSonTrip=NO;son::tripOuverture(0.f);}
    viseeRelativeTrip=true;manetteActive=NO;lisse={};
    etat.ecran=ui::Ecran::Pause;[self entreesClavierRelachees];
    [self journalArret];
}
// Rejouée de son début : celle du premier départ reste entière, même si personne n'était devant (LancementTrip.hpp).
-(BOOL)reprendreOuvertureTrip{
    if(!partie.enTrip()||trip::courant().sortie>=1.f)return NO;
    auto& e=trip::courant();e.passee=false;trip::poser(e,e.courte); // la même nuit, au même endroit
    reste=0;[self entreesClavierRelachees];
    avance=boost=lance=NO;etat.avance=etat.boost=false;
    etat.ecran=ui::Ecran::Jeu;
    soupleTrip.silence([self instantTrip]);
    departSonTrip=YES;
    if(auto* c=journal::carnet()){c->s.situation(CACurrentMediaTime(),journal::Ecran::Jeu,entreeTrip);c->s.partie(CACurrentMediaTime(),partie.jeuTrip().bilan.parties,entreeTrip,true);}
    return YES;
}
// Au vrai lancement : le joueur a changé d'application pendant l'attente. La partie ne part pas sans lui.
-(void)lancerSansPremierPlan{
    entreeTrip=journal::Cause::SansPremierPlan;
    if(partie.enTrip()&&etat.ecran==ui::Ecran::Jeu)[self pauserTrip];
}
// La flèche de la souris ne sert pas en jeu : la vitre est la main du joueur, et la flèche glissait à côté d'elle, au
// milieu du noir de l'ouverture comme des trips. Elle est transparente au-dessus du jeu, sauf dans le coin du bouton de
// pause ; elle revient en pause, au panneau de fin, et partout hors de la vue. Rien n'est « caché » chez macOS : c'est
// une flèche vide, posée par la fenêtre active seulement ; elle ne peut pas rester perdue.
static NSCursor* flecheVide(){
    static NSCursor* vide=[]{
        auto points=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr pixelsWide:16 pixelsHigh:16 bitsPerSample:8 samplesPerPixel:4
            hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:64 bitsPerPixel:32];
        std::memset(points.bitmapData,0,64*16);
        auto image=[[NSImage alloc] initWithSize:NSMakeSize(16,16)];[image addRepresentation:points];
        return [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(8,8)];
    }();
    return vide;
}
-(int)flecheVoulueTrip{
    if(!partie.enTrip()||etat.ecran!=ui::Ecran::Jeu)return 0;
    return trip::horsJeu(trip::courant())?2:1; // pas de bouton de pause pendant l'ouverture et la fin
}
// Là où la flèche reparaît : le bouton de pause (AffichageTrip.hpp) et un peu autour, à toute taille, couché ou debout. y vers le bas.
-(NSRect)coinPauseTrip{
    const auto s=self.bounds.size;
    if(s.height>s.width)return NSMakeRect(168./440.*s.width,764./956.*s.height,104./440.*s.width,63./956.*s.height);
    return NSMakeRect(848./956.*s.width,0.,108./956.*s.width,62./440.*s.height);
}
-(void)resetCursorRects{
    if(!flecheTrip){[super resetCursorRects];return;}
    const auto b=self.bounds,coin=[self coinPauseTrip];
    if(flecheTrip==2||b.size.width<=coin.size.width||b.size.height<=coin.size.height){[self addCursorRect:b cursor:flecheVide()];return;}
    const double x=NSMaxX(coin),y=NSMaxY(coin); // tout autour de lui, elle reste cachée
    for(const auto r:{NSMakeRect(0.,0.,coin.origin.x,b.size.height),NSMakeRect(x,0.,b.size.width-x,b.size.height),NSMakeRect(coin.origin.x,0.,coin.size.width,coin.origin.y),NSMakeRect(coin.origin.x,y,coin.size.width,b.size.height-y)})
        if(r.size.width>.5&&r.size.height>.5)[self addCursorRect:r cursor:flecheVide()];
}
-(void)suivreFlecheTrip{ // à chaque image ; ne fait rien tant que rien ne change
    const int voulue=[self flecheVoulueTrip];
    if(voulue==flecheTrip)return;
    flecheTrip=voulue;
    if(!self.window)return;
    [self.window invalidateCursorRectsForView:self];
    if(!self.window.isKeyWindow)return;
    // macOS ne relit les rectangles qu'au prochain mouvement de la souris : si elle est immobile sur la vue, on la change ici.
    const auto p=[self convertPoint:self.window.mouseLocationOutsideOfEventStream fromView:nil];
    if(!NSPointInRect(p,self.bounds))return;
    [(voulue==2||(voulue==1&&!NSPointInRect(p,[self coinPauseTrip]))?flecheVide():NSCursor.arrowCursor) set];
}
// Le code des vieilles consoles : on regarde passer les touches, on n'en garde aucune.
-(void)codeTrip:(NSEvent*)e{
    if(e.isARepeat||!partie.enTrip()||etat.ecran!=ui::Ecran::Jeu)return;
    auto k=e.charactersIgnoringModifiers.lowercaseString;using T=secret::Touche;auto& a=const_cast<jeutrip::Etat&>(partie.jeuTrip()).aventure;
    const T t=e.keyCode==126?T::Haut:e.keyCode==125?T::Bas:e.keyCode==123?T::Gauche:e.keyCode==124?T::Droite:[k isEqualToString:@"b"]?T::B:[k isEqualToString:@"a"]?T::A:T::Autre;
    if(a.clavier.frappe(t))a.code=true;
}
-(BOOL)toucheTrip:(NSEvent*)e{
    if(!partie.enTrip())return NO;
    auto k=e.charactersIgnoringModifiers.lowercaseString;
    if([k isEqualToString:@"r"]){if(!e.isARepeat)[self lancerTrip];return YES;}
    // L'image du jeu plafonnée, ou à la définition de l'écran.
    if([k isEqualToString:@"n"]){if(!e.isARepeat)[self agir:{ui::Action::Definition,!etat.pleineDefinition}];return YES;}
    // Ni changement d'orientation de la fenêtre, ni mise à jour dans l'essai.
    if([k isEqualToString:@"d"]||[k isEqualToString:@"u"])return YES;
    // 1, 2 et 3 : rangée des chiffres (avec ou sans majuscule) et pavé numérique.
    const bool un=e.keyCode==18||e.keyCode==83,deux=e.keyCode==19||e.keyCode==84,trois=e.keyCode==20||e.keyCode==85;
    if(un||deux||trois){
        if(!e.isARepeat&&etat.ecran==ui::Ecran::Jeu){
            const auto genre=un?trip::Genre::Prisme:deux?trip::Genre::Dub:trip::Genre::Enfer;
            partie.appelerObjetTrip(genre);
        }
        return YES;
    }
    return NO;
}
// Un clic (ou Espace) passe l'ouverture ; il ne lance pas la boule. Pendant la fin il ne fait rien.
-(BOOL)clicSortieTrip{
    if(!partie.enTrip()||etat.ecran!=ui::Ecran::Jeu)return NO;
    if(partie.passerSortieTrip()){departSonTrip=NO;son::tripOuverture(0.f);return YES;} // l'air s'ouvre tout de suite
    return trip::courant().phase==trip::Phase::Fin;
}
// Panneau de fin : un clic recommence, une fois le panneau vraiment vu. Le carnet s'ouvre et se ferme par son bouton.
-(BOOL)clicFinTrip:(NSEvent*)ev{
    if(!partie.enTrip()||etat.ecran!=ui::Ecran::Fin)return NO;
    const auto p=[self convertPoint:ev.locationInWindow fromView:nil];const auto c=menu.presser(p.x,p.y);
    if(etat.avertissement||c.action==ui::Action::Avertissement){if(c.action!=ui::Action::Aucune)[self agir:c];return YES;}
    if(CACurrentMediaTime()-finTrip>.45){if(c.action==ui::Action::Menu)[self accueilTrip];else [self lancerTrip];}
    return YES;
}
// --photos <dossier> touches : les vraies entrées du joueur, envoyées hors écran
// aux mêmes méthodes que le clavier et la souris. Une ligne par vérification.
-(int)verifierTouchesTrip:(NSString*)dossier{
    using E=ui::Ecran;using P=trip::Phase;using G=trip::Genre;
    int echecs=0,photo=0;
    const auto dire=[&](const char* quoi,bool ok){printf("touches : %s : %s\n",quoi,ok?"oui":"NON");fflush(stdout);echecs+=!ok;};
    const auto touche=[&](unsigned short code,NSString* c,int attente=0){
        for(auto type:{NSEventTypeKeyDown,NSEventTypeKeyUp}){
            auto evt=[NSEvent keyEventWithType:type location:NSZeroPoint modifierFlags:0 timestamp:0
                windowNumber:0 context:nil characters:c charactersIgnoringModifiers:c isARepeat:NO keyCode:code];
            if(type==NSEventTypeKeyDown){
                [self keyDown:evt];
                for(int i=0;i<attente;++i)[self drawInMTKView:self];
            }else [self keyUp:evt];
        }
    };
    const auto souris=[&](NSEventType type,double x,double y){
        return [NSEvent mouseEventWithType:type location:NSMakePoint(x*self.bounds.size.width,y*self.bounds.size.height)
            modifierFlags:0 timestamp:0 windowNumber:0 context:nil eventNumber:0 clickCount:1 pressure:1];
    };
    const auto tourner=[&](double s,NSString* nom=nil){
        const int k=std::max(1,int(s*60+.5));
        for(int i=0;i<k;++i){
            if(nom&&i==k-1)photoEssai=[dossier stringByAppendingPathComponent:[NSString stringWithFormat:@"%02d-%@.png",++photo,nom]];
            [self drawInMTKView:self];
        }
    };
    const auto& e=trip::courant();
    scenarioTrip=jeutrip::RobotLibre;
    {
        const auto initial=etat;
        [self accueilTrip];tourner(.05,@"titre");
        const auto tickTitre=partie.etat().Tick;
        touche(125,@"");touche(36,@"\r");tourner(.05,@"options-jeu");
        dire("le titre attend et ouvre les options au clavier",etat.ecran==E::Options&&partie.etat().Tick==tickTitre);
        const auto appuyer=[&](ui::Action action,int valeur){
            for(int y=3;y<self.bounds.size.height;y+=6)for(int x=3;x<self.bounds.size.width;x+=6){
                const auto choix=menu.clic(x,y);
                if(choix.action==action&&choix.valeur==valeur){
                    [self mouseDown:souris(NSEventTypeLeftMouseDown,x/self.bounds.size.width,1.-y/self.bounds.size.height)];
                    [self mouseUp:souris(NSEventTypeLeftMouseUp,x/self.bounds.size.width,1.-y/self.bounds.size.height)];return true;
                }
            }
            return false;
        };
        bool image=appuyer(ui::Action::Onglet,1);tourner(.05,@"options-image");
        bool audioMenu=appuyer(ui::Action::Onglet,2);tourner(.05,@"options-audio");
        dire("la souris change les pages image et audio",image&&audioMenu&&etat.onglet==2);
        touche(53,@"\x1b");tourner(.05);
        const int record=jeutrip::livre().record;
        etat.autoDemo=false;
        for(int i=0;i<60;++i)[self avancerTitreTrip:.1];
        dire("la démo désactivée ne démarre pas",etat.ecran==E::Titre&&!etat.demoTrip);
        etat.autoDemo=true;
        for(int i=0;i<49;++i)[self avancerTitreTrip:.1];
        [self mouseMoved:souris(NSEventTypeMouseMoved,.36,.25)];
        for(int i=0;i<49;++i)[self avancerTitreTrip:.1];
        dire("un mouvement de souris repousse la démo",etat.ecran==E::Titre&&!etat.demoTrip);
        [self avancerTitreTrip:.1];
        dire("la démo démarre seule après cinq secondes",etat.demoTrip&&jeutrip::demonstration);
        tourner(.5,@"demo");
        dire("le pilote joue dans une copie séparée",etat.demoTrip&&jeutrip::demonstration&&partie.etat().Tick>=58&&!e.passee&&e.sortie>0.f&&e.sortie<.1f);
        jeutrip::livre().record=999;
        EntreePadMac pad{};[self routerManette:pad active:YES];pad.b=true;[self routerManette:pad active:YES];
        pad.b=false;[self routerManette:pad active:YES];[self routerManette:pad active:NO];tourner(.05);
        dire("retour de démo à la manette sans modifier le carnet",!etat.demoTrip&&!jeutrip::demonstration&&etat.ecran==E::Titre&&jeutrip::livre().record==record);
        touche(36,@"\r");tourner(.05);dire("Entrée commence l'intro",etat.ecran==E::Jeu&&e.sortie<.1f);
        touche(53,@"\x1b");tourner(.05,@"pause-titre");
        const bool choix=appuyer(ui::Action::Options,0);tourner(.05);
        touche(53,@"\x1b");tourner(.05);
        dire("retour des options à la pause",choix&&etat.ecran==E::Pause);
        const bool retour=appuyer(ui::Action::Menu,0);tourner(.05);
        dire("la pause permet de rejoindre le titre",retour&&etat.ecran==E::Titre);
        if(std::getenv("TRIP_TEST_ACCUEIL"))return echecs?5:0;
        etat=initial;partie=Partie{ERicocheyBareme::Ferro};
    }
    [self lancerTrip];
    // L'ouverture, qu'un clic passe sans lancer la boule.
    robotEssai=NO;
    dire("la partie s'ouvre par la sortie du corps",e.sortie<.05f&&trip::horsJeu(e));
    tourner(1.,@"ouverture");
    touche(19,@"é");
    dire("aucun objet ne vient pendant l'ouverture",partie.jeuTrip().aucunObjet()&&e.sortie>.05f&&e.sortie<trip::kChezLui);
    [self mouseDown:souris(NSEventTypeLeftMouseDown,.5,.5)];[self mouseUp:souris(NSEventTypeLeftMouseUp,.5,.5)];tourner(.55);
    dire("un clic passe l'ouverture sans lancer la boule",e.sortie==1.f&&partie.etat().bBallStuck);
    // Une pression puis un relâchement sans pas intermédiaire ne doivent
    // pas faire perdre le service, ni simuler un bouton maintenu.
    {
        EntreePadMac touchePad{};
        [self routerManette:touchePad active:YES];
        touchePad.a=true;[self routerManette:touchePad active:YES];
        touchePad.a=false;[self routerManette:touchePad active:YES];
        dire("manette, A bref conserve le service sans avancer",lance&&!manetteAvance);
        lance=NO;
        touchePad.avanceBis=true;[self routerManette:touchePad active:YES];
        const bool depart=lance&&manetteAvance;
        lance=NO;
        [self routerManette:touchePad active:YES];
        dire("manette, la gâchette tenue ne redonne pas le service",depart&&!lance&&manetteAvance);
        touchePad.a=true;[self routerManette:touchePad active:YES];
        dire("manette, A sert aussi pendant le maintien de la gâchette",lance&&manetteAvance);
        lance=NO;
        [self routerManette:touchePad active:NO];
        [self routerManette:touchePad active:YES];
        dire("manette, la gâchette enfoncée avant le retour au jeu reste neutralisée",!lance&&!manetteAvance);
        [self routerManette:{} active:YES];
        touchePad.a=false;
        [self routerManette:touchePad active:YES];
        dire("manette, relâcher puis presser redonne le contrôle",lance&&manetteAvance);
        lance=NO;
        [self routerManette:{} active:YES];
    }
    // Une commande tenue pendant une interruption ne doit pas faire
    // dévier la vitre ni enclencher le turbo à la première image du jeu.
    {
        const auto relative=viseeRelativeTrip;
        bool axe=true,turbo=true,libre=true,independant=true;
        for(bool pause:{false,true})for(double x:{-1.,0.,1.})for(double y:{-1.,0.,1.}){
            if(x==0.&&y==0.)continue;
            [self routerManette:{} active:NO];
            EntreePadMac pad{.axe={x,y},.boostBis=true};
            if(pause){
                [self pauserTrip];
                [self routerManette:pad active:YES];
                pad.menu=true;
                [self routerManette:pad active:YES];
                pad.menu=false;
            }else [self routerManette:pad active:NO];
            [self routerManette:pad active:YES];
            axe&=etat.ecran==ui::Ecran::Jeu&&!manetteActive&&brut.X==0.&&brut.Y==0.;
            turbo&=!manetteBoost;
            // Une nouvelle touche reste immédiatement utilisable, même
            // si l'autre commande n'a pas encore été relâchée.
            const auto v=pad.axe;
            if(pause)pad.boostBis=false;else pad.axe={};
            [self routerManette:pad active:YES];
            pad.axe=v;pad.boostBis=true;
            [self routerManette:pad active:YES];
            independant&=pause?(manetteBoost&&!manetteActive):(!manetteBoost&&manetteActive);
            [self routerManette:{} active:YES];
            [self routerManette:pad active:YES];
            libre&=manetteActive&&brut.X==x&&brut.Y==y&&manetteBoost&&!manetteAvance&&!lance;
        }
        [self routerManette:{} active:NO];
        menu.effacerFocus();
        viseeRelativeTrip=relative;
        dire("manette, le stick tenu à la reprise attend le retour au neutre",axe);
        dire("manette, le turbo tenu à la reprise attend un nouvel appui",turbo);
        dire("manette, le stick et le turbo se réarment séparément",independant);
        dire("manette, les huit directions et le turbo repartent après relâchement",libre);
    }

    // Espace et Q sont deux commandes indépendantes. Les répétitions
    // du système ne sont pas de nouveaux appuis après une pause.
    {
        const auto envoyer=[&](unsigned short code,NSString* c,bool enfoncee,bool repetition=false){
            auto evt=[NSEvent keyEventWithType:enfoncee?NSEventTypeKeyDown:NSEventTypeKeyUp
                location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil
                characters:c charactersIgnoringModifiers:c isARepeat:repetition keyCode:code];
            if(enfoncee)[self keyDown:evt];else [self keyUp:evt];
        };
        envoyer(49,@" ",true);envoyer(12,@"q",true);envoyer(49,@" ",false);
        dire("clavier, relâcher Espace laisse Q actif",avanceTouche&&lance);
        envoyer(12,@"q",false);
        dire("clavier, le dernier relâchement arrête l’avance et garde le service",!avanceTouche&&lance);
        lance=NO;
        envoyer(12,@"q",true);envoyer(49,@" ",true);envoyer(12,@"q",false);
        dire("clavier, relâcher Q laisse Espace actif",avanceTouche&&lance);
        [self entreesClavierRelachees];
        envoyer(49,@" ",true,true);
        dire("clavier, une répétition après la reprise ne relance rien",!avanceTouche&&!lance);
        envoyer(49,@" ",false);
        envoyer(53,@"\x1b",true,true);
        dire("clavier, maintenir Échap ne répète pas la pause",etat.ecran==E::Jeu);
        bool neutre=true;
        for(unsigned short code=123;code<=126;++code){
            manetteActive=YES;lisse={.8,-.4};
            NSString* caractere=[NSString stringWithFormat:@"%C",unichar(
                code==123?NSLeftArrowFunctionKey:code==124?NSRightArrowFunctionKey:
                code==125?NSDownArrowFunctionKey:NSUpArrowFunctionKey)];
            envoyer(code,caractere,true);
            neutre&=!manetteActive&&lisse.X==0.&&lisse.Y==0.;
            envoyer(code,caractere,false);
        }
        dire("clavier, les quatre flèches effacent le mouvement précédent du stick",neutre);
        [self entreesClavierRelachees];
    }
    // La souris tient la vitre ; le clic lance, garder appuyé avance.
    robotEssai=NO;
    [self mouseMoved:souris(NSEventTypeMouseMoved,.75,.25)];tourner(.1);
    const auto vitre=partie.etat().Paddle;
    dire("la souris place la vitre",std::abs(vitre.X-.5)<.02&&std::abs(std::abs(vitre.Y)-.5)<.02);
    dire("la première boule attend sur la vitre",partie.etat().bBallStuck);
    dire("avant le lancement, il ne bouge pas",partie.etat().Speed<1.f);
    touche(123,@"\uf702",6);
    const auto cibleClavier=partie.etat().Paddle;
    tourner(.1);
    dire("relâcher la flèche laisse la vitre en place",cibleClavier.X<vitre.X-.05&&partie.etat().Paddle.X==cibleClavier.X);
    touche(53,@"\x1b");[self mouseMoved:souris(NSEventTypeMouseMoved,.05,.05)];touche(53,@"\x1b");tourner(.1);
    dire("déplacer le pointeur en pause ne déplace pas la vitre",partie.etat().Paddle.X==cibleClavier.X&&partie.etat().Paddle.Y==cibleClavier.Y);
    [self mouseMoved:souris(NSEventTypeMouseMoved,.75,.25)];tourner(.1);
    dire("la souris reprend la main au prochain geste",partie.etat().Paddle.X==vitre.X&&partie.etat().Paddle.Y==vitre.Y);
    [self mouseDown:souris(NSEventTypeLeftMouseDown,.75,.25)];tourner(.05);
    dire("le clic lance la boule",!partie.etat().bBallStuck);
    // Départ : la première cloison est à 9 m. À 0,65 s la vitre a déjà
    // freiné et attend son ouverture. Sonder le maintien avant le freinage.
    tourner(17./60);
    dire("garder appuyé fait foncer",partie.etat().Speed>700.f);
    [self mouseUp:souris(NSEventTypeLeftMouseUp,.75,.25)];tourner(.15);
    dire("relâcher revient à l'allure normale, sans s'arrêter",partie.etat().Speed>100.f&&partie.etat().Speed<600.f);
    tourner(1.);
    const auto& attente=partie.jeuTrip();
    dire("le premier tir excentré laisse la vitre à 6,70 m du mur",attente.verrou&&
         std::abs(attente.verrouZ-partie.etat().Travel-670.)<.02&&partie.etat().Speed==0.f);
    // R, puis les touches 2 et 1.
    touche(15,@"r");tourner(.05);
    dire("R recommence aussitôt",partie.jeuTrip().bilan.parties==2&&partie.etat().bBallStuck&&e.phase==P::Sobre&&etat.ecran==E::Jeu);
    tourner(trip::kSortieCourte-.2);const bool encore=e.sortie<1.f;tourner(.35);
    dire("quand on recommence, l'ouverture est plus courte",trip::kSortieCourte<trip::kSortie-1.f&&encore&&e.sortie==1.f);
    robotEssai=YES;
    touche(19,@"é");tourner(.05);
    dire("2 fait venir le Dub",partie.jeuTrip().objets[0].genre==G::Dub&&partie.jeuTrip().objets[1].genre==G::Aucun);
    tourner(3.,@"dub-pris");
    dire("la vitre prend le Dub : la boule ralentit",e.genre==G::Dub&&e.phase==P::Montee&&trip::facteurBoule(e)<.91f);
    const auto prisesDub=partie.jeuTrip().bilan.objets;
    const float palierDub=e.palier;
    touche(18,@"&");tourner(.05);
    dire("1 fait venir le Prisme",partie.jeuTrip().objets[0].genre==G::Prisme);
    dire("le Dub dure jusqu'au contact avec le Prisme",e.phase==P::Montee&&e.genre==G::Dub&&
        e.palier==palierDub&&trip::vitres(e)==1&&trip::facteurBoule(e)<.91f&&partie.jeuTrip().bilan.objets==prisesDub);
    bool prismePris=false;
    for(int i=0;i<60*9&&!prismePris;++i){[self drawInMTKView:self];prismePris=e.genre==G::Prisme&&e.phase==P::Montee;}
    dire("au contact, le Prisme garde le palier du Dub",prismePris&&trip::vitres(e)==2&&
        e.palier==palierDub&&partie.jeuTrip().bilan.objets==prisesDub+1);
    // Le code des vieilles consoles, tapé pour de vrai : une faute d'abord, puis le bon.
    {
        const auto& a=partie.jeuTrip().aventure;const auto souffles=[&]{return a.bonus.souffles+a.laNuit.souffles;};const int avant=souffles();
        const auto taper=[&](bool faute){for(int k:{126,126,125,125,123,124,123,faute?123:124}){touche((unsigned short)k,@"");tourner(.03);}touche(11,@"b");tourner(.03);touche(0,@"a");tourner(.1);};
        taper(true);dire("un code mal tapé ne donne rien",souffles()==avant);
        taper(false);for(int i=0;i<60*12&&souffles()==avant;++i)[self drawInMTKView:self];
        dire("le code des vieilles consoles donne trois souffles",souffles()==avant+3);tourner(.4,@"code");
    }
    // L'Enfer, dans une partie neuve : la capsule noire vient, la boule devient la lanterne.
    touche(15,@"r");tourner(trip::kSortieCourte+.1);
    touche(20,@"\"");tourner(.6,@"capsule-noire");
    dire("3 fait venir la capsule noire d'Enfer",partie.jeuTrip().objets[0].genre==G::Enfer&&partie.jeuTrip().objets[1].genre==G::Aucun);
    tourner(3.,@"enfer-pris");
    dire("la vitre la prend : la boule est la seule lumière",e.genre==G::Enfer&&trip::lanterne(e));
    touche(53,@"\x1b");tourner(.1);
    dire("Échap met en pause",etat.ecran==E::Pause);
    const auto tick=partie.etat().Tick;tourner(.5,@"pause");
    dire("la pause fige la partie",partie.etat().Tick==tick);
    // Le bouton Confort de la pause : les couleurs changent, le réglage est écrit et relu.
    {
        NSString* plist=[dossier stringByAppendingPathComponent:@"Profil-jetable.plist"];
        [NSFileManager.defaultManager removeItemAtPath:plist error:nil];
        profil.emplace(plist.UTF8String);
        const auto cadre=verreui::dialogue(false,true);
        const double bx=(cadre.x+cadre.w*.5)/956.,by=1.-(cadre.y+cadre.h-64.-49.+19.5)/440.; // la souris compte depuis le bas
        const auto clic=[&]{[self mouseDown:souris(NSEventTypeLeftMouseDown,bx,by)];[self mouseUp:souris(NSEventTypeLeftMouseUp,bx,by)];tourner(.1);};
        const auto relu=[&]{Profil p(plist.UTF8String);return p.lire()&&p.options.confort;};
        clic();
        dire("le bouton Confort de la pause l'allume",etat.confort&&etat.ecran==E::Pause);
        dire("le réglage Confort est enregistré",relu());
        tourner(.1,@"pause-confort");
        touche(53,@"\x1b");tourner(.5,@"enfer-confort");
        const auto tours=partie.etat().Tick;tourner(.2);
        dire("en Confort la partie continue",etat.confort&&partie.etat().Tick>tours);
        touche(53,@"\x1b");tourner(.1);
        clic();
        dire("un second clic l'éteint, et c'est enregistré",!etat.confort&&!relu()&&etat.ecran==E::Pause);
        // Au clavier : Tab jusqu'au bouton, puis Entrée.
        bool vu=false;
        for(int i=0;i<9&&!vu;++i){touche(48,@"\t");tourner(.03);vu=menu.confirmerFocus(E::Pause).action==ui::Action::Confort;}
        dire("Tab atteint le bouton Confort",vu);
        profil.reset();[NSFileManager.defaultManager removeItemAtPath:plist error:nil];
    }
    // L'avertissement : relu depuis la pause, puis avant de jouer, à la souris, au clavier et à la manette.
    {
        using A=avertissement::Choix;
        const auto cliquer=[&](int choix){
            const auto p=[self boutonAvertissement:choix];if(p.x<0)return false;
            const double x=p.x/self.bounds.size.width,y=1.-p.y/self.bounds.size.height;
            [self mouseDown:souris(NSEventTypeLeftMouseDown,x,y)];[self mouseUp:souris(NSEventTypeLeftMouseUp,x,y)];tourner(.05);return true;
        };
        const auto avant=partie.etat().Tick;
        const bool ouvert=cliquer(A::Ouvrir)&&etat.avertissement==avertissement::Relu;tourner(.05,@"avertissement-relu");
        const bool seul=[self boutonAvertissement:A::Jouer].x<0&&[self boutonAvertissement:A::Fermer].x>0;
        touche(15,@"r");touche(18,@"&");const bool calme=etat.ecran==E::Pause&&partie.etat().Tick==avant;
        touche(53,@"\x1b");tourner(.05);
        dire("la ligne « Avertissement » de la pause montre le texte, Échap revient à la pause",ouvert&&seul&&calme&&!etat.avertissement&&etat.ecran==E::Pause);
        cliquer(A::Ouvrir);const bool retour=cliquer(A::Fermer)&&!etat.avertissement&&etat.ecran==E::Pause;
        dire("son bouton Retour aussi, et la partie n'a pas bougé",retour&&partie.etat().Tick==avant);
        const bool carnet=cliquer(A::OuvrirCarnet)&&etat.avertissement==avertissement::Carnet;tourner(.05,@"carnet");
        touche(15,@"r");const bool fige=etat.ecran==E::Pause&&partie.etat().Tick==avant;touche(53,@"\x1b");tourner(.05);
        dire("le carnet s'ouvre depuis la pause, Échap le referme",carnet&&fige&&!etat.avertissement&&etat.ecran==E::Pause);

        const Partie partie0=partie;const auto trip0=e;const auto effets0=effetsVisuels;const auto etat0=etat;const double reste0=reste;
        NSString* plist=[dossier stringByAppendingPathComponent:@"Profil-averti.plist"];
        const auto neuf=[&]{[NSFileManager.defaultManager removeItemAtPath:plist error:nil];profil.emplace(plist.UTF8String);profil->lire();etat.confort=false;};
        const auto relire=[&]{profil.reset();profil.emplace(plist.UTF8String);profil->lire();return profil->options;}; // comme au lancement suivant
        setenv("TRIP_REDUIRE","0",1);
        neuf();const bool sauteSans=![self avertissementDu];setenv("TRIP_AVERTISSEMENT","1",1);
        dire("les essais le sautent, sauf si on le demande",sauteSans&&[self avertissementDu]);
        [self avertirTrip];tourner(1.,@"avertissement");
        dire("avant de jouer : rien ne part, ni partie, ni ouverture, ni son",partie.etat().Tick==0&&etat.ecran==E::Pause&&!departSonTrip&&!audio&&flecheTrip==0);
        touche(53,@"\x1b");touche(15,@"r");[self mouseDown:souris(NSEventTypeLeftMouseDown,.02,.02)];[self mouseUp:souris(NSEventTypeLeftMouseUp,.02,.02)];
        [self perdrePremierPlan];tourner(.05);
        dire("ni Échap, ni R, ni un clic à côté ne le passent",etat.avertissement==avertissement::AvantDeJouer&&[self avertissementDu]);
        cliquer(A::Jouer);
        dire("Jouer lance la partie, ouverture entière, sans Confort",!etat.avertissement&&etat.ecran==E::Jeu&&!etat.confort&&!e.courte&&e.sortie>0.f&&e.sortie<.05f&&partie.jeuTrip().bilan.parties==1);
        const auto un=relire();
        dire("au deuxième lancement il ne revient pas",un.avertissement==avertissement::kVersion&&!un.confort&&![self avertissementDu]);
        profil->options.avertissement=avertissement::kVersion-1;
        dire("si le texte change, il revient",[self avertissementDu]);
        neuf();[self avertirTrip];tourner(.05);cliquer(A::JouerConfort);
        const auto deux=relire();
        dire("Jouer en Confort l'allume et l'enregistre",etat.confort&&etat.ecran==E::Jeu&&deux.confort&&deux.avertissement==avertissement::kVersion&&![self avertissementDu]);
        neuf();[self avertirTrip];tourner(.05);
        touche(48,@"\t");touche(124,@"");tourner(.05,@"avertissement-clavier");touche(36,@"\r");tourner(.05);
        dire("au clavier : Tab, flèche, Entrée",etat.ecran==E::Jeu&&etat.confort&&relire().confort);
        neuf();[self avertirTrip];tourner(.05);
        EntreePadMac pad;[self routerManette:pad active:YES];
        pad.b=true;[self routerManette:pad active:YES];pad.b=false;[self routerManette:pad active:YES];const bool reste1=etat.avertissement==avertissement::AvantDeJouer;
        pad.axe={1.,0.};[self routerManette:pad active:YES];pad.axe={0.,0.};[self routerManette:pad active:YES];
        pad.axe={1.,0.};[self routerManette:pad active:YES];pad.axe={0.,0.};[self routerManette:pad active:YES];
        pad.a=true;[self routerManette:pad active:YES];pad.a=false;[self routerManette:pad active:YES];tourner(.05);
        dire("à la manette : B ne le passe pas, le stick choisit, A valide",reste1&&etat.ecran==E::Jeu&&etat.confort&&relire().confort);
        setenv("TRIP_REDUIRE","1",1);neuf();[self avertirTrip];tourner(.05,@"avertissement-reduire");const bool devance=etat.confort;
        touche(36,@"\r");tourner(.05);
        dire("macOS réduit les animations : Confort d'office, et Entrée le garde",devance&&etat.confort&&relire().confort);
        unsetenv("TRIP_REDUIRE");unsetenv("TRIP_AVERTISSEMENT");
        profil.reset();[NSFileManager.defaultManager removeItemAtPath:plist error:nil];
        partie=partie0;trip::courant()=trip0;effetsVisuels=effets0;etat=etat0;reste=reste0;menu.effacerFocus();manetteActive=NO;departSonTrip=NO;tourner(.05);
    }
    // N : l'image du jeu plafonnée ou pleine ; l'affichage et la souris ne bougent pas.
    {
        const auto petite=imageTrip;
        const auto zoneDe=[&]{const auto c=verreui::dialogue(false,true);return menu.clic((c.x+60.)/956.*self.bounds.size.width,(c.y+c.h-42.)/440.*self.bounds.size.height).action;};
        touche(45,@"n");tourner(.1,@"pause-pleine-definition");
        const auto pleine=imageTrip;
        dire("N donne la pleine définition",etat.pleineDefinition&&pleine.width==2*self.bounds.size.width&&pleine.height==2*self.bounds.size.height&&
            petite.width*petite.height<1.01*imagetrip::kPixels&&petite.width<pleine.width);
        dire("les boutons n'ont pas bougé",zoneDe()==ui::Action::Reprendre);
        touche(45,@"n");tourner(.05);
        dire("N revient à l'image plafonnée",!etat.pleineDefinition&&CGSizeEqualToSize(imageTrip,petite));
    }
    touche(53,@"\x1b");tourner(.1);
    dire("Échap reprend",etat.ecran==E::Jeu);
    // La fin : on laisse tout passer. Deux ratés éteignent, un souffle rallume, trois fois ; les deux derniers le font retomber.
    touche(15,@"r");tourner(.05);
    partie.fuirTrip(true);
    bool penombre=false,aspire=false;int imagesFin=0;float recul=0;
    for(int i=0;i<60*60&&etat.ecran==E::Jeu;++i){
        [self drawInMTKView:self];penombre|=e.phase==P::Penombre&&e.penombre>.5f;
        if(e.phase!=P::Fin)continue;
        ++imagesFin;recul=std::max(recul,partie.reculTrip(false));
        if(!aspire){ // un clic impatient pendant la fin ne doit rien casser
            aspire=true;
            [self mouseDown:souris(NSEventTypeLeftMouseDown,.5,.5)];[self mouseUp:souris(NSEventTypeLeftMouseUp,.5,.5)];
        }
    }
    dire("un raté sobre amène la pénombre",penombre);
    printf("touches : fin de %d images, recul de %.0f cm\n",imagesFin,recul);
    dire("la fin l'aspire en arrière pendant deux secondes, sur soixante mètres",aspire&&imagesFin>=115&&imagesFin<=125&&recul>6000.f);
    dire("trois souffles dépensés, puis il retombe",etat.ecran==E::Fin&&e.phase==P::Fin&&e.rates==2+2*nuit::kSouffles&&partie.jeuTrip().aventure.laNuit.souffles==0);
    // Un clic parti pendant l'échange ne doit pas faire sauter le panneau.
    [self mouseDown:souris(NSEventTypeLeftMouseDown,.5,.9)];[self mouseUp:souris(NSEventTypeLeftMouseUp,.5,.9)];
    const bool tropTot=etat.ecran==E::Fin;
    tourner(.4,@"fin");
    touche(53,@"\x1b");tourner(.05);
    dire("Échap ne quitte pas le panneau de fin",etat.ecran==E::Fin);
    [NSThread sleepForTimeInterval:.5];
    {
        const auto presser=[&](int choix){
            const auto p=[self boutonAvertissement:choix];if(p.x<0)return false;
            const double x=p.x/self.bounds.size.width,y=1.-p.y/self.bounds.size.height;
            [self mouseDown:souris(NSEventTypeLeftMouseDown,x,y)];[self mouseUp:souris(NSEventTypeLeftMouseUp,x,y)];tourner(.05);return true;
        };
        const bool ouvre=presser(avertissement::OuvrirCarnet)&&etat.avertissement==avertissement::Carnet&&etat.ecran==E::Fin;
        [self mouseDown:souris(NSEventTypeLeftMouseDown,.5,.02)];[self mouseUp:souris(NSEventTypeLeftMouseUp,.5,.02)];tourner(.05,@"carnet-fin");
        const bool carnetAffiche=etat.avertissement==avertissement::Carnet&&etat.ecran==E::Fin,ferme=presser(avertissement::Fermer)&&!etat.avertissement&&etat.ecran==E::Fin;
        dire("le carnet s'ouvre et se referme sur le panneau de fin, sans relancer la partie",ouvre&&carnetAffiche&&ferme);
    }
    [self mouseDown:souris(NSEventTypeLeftMouseDown,.5,.9)];[self mouseUp:souris(NSEventTypeLeftMouseUp,.5,.9)];tourner(.05);
    dire("un clic recommence, une fois le panneau vu",tropTot&&etat.ecran==E::Jeu&&e.phase==P::Sobre&&partie.etat().bBallStuck);
    // Enfin R sur le panneau de fin.
    partie.fuirTrip(true);
    for(int i=0;i<60*60&&etat.ecran==E::Jeu;++i)[self drawInMTKView:self];
    touche(15,@"r");tourner(.05);
    dire("R recommence depuis le panneau de fin",etat.ecran==E::Jeu&&e.phase==P::Sobre);

    // --- Ce que les robots n'avaient jamais essayé. ---
    // R pendant l'ouverture : elle repart de son début, en plus court, et la boule attend.
    {
        const auto parties=partie.jeuTrip().bilan.parties;
        tourner(1.);const float avant=e.sortie;
        touche(15,@"r");tourner(1./60);
        dire("R pendant l'ouverture la reprend au début",avant>trip::kDepartCourt+.05f&&avant<.9f&&e.sortie<trip::kDepartCourt+.02f&&partie.jeuTrip().bilan.parties==parties+1&&etat.ecran==E::Jeu);
        tourner(trip::kSortieCourte-.2);const bool encore=e.sortie<1.f;tourner(.35);
        dire("puis elle va au bout, et la boule attend sur la vitre",encore&&e.sortie==1.f&&partie.etat().bBallStuck);
    }
    // Pause pendant l'ouverture : elle n'est pas perdue, la reprise la rejoue du début ; image et son repartent ensemble.
    {
        touche(15,@"r");
        const bool attend=departSonTrip;tourner(1./60);
        dire("le son du départ attend la première image qui avance",attend&&!departSonTrip&&e.sortie>trip::kDepartCourt&&e.sortie<trip::kDepartCourt+.02f);
        tourner(.8);const float avant=e.sortie;
        touche(53,@"\x1b");tourner(.5,@"pause-ouverture");
        const bool pause=etat.ecran==E::Pause&&e.sortie==avant;
        touche(53,@"\x1b");const bool repart=etat.ecran==E::Jeu&&e.sortie==trip::kDepartCourt&&departSonTrip;
        tourner(trip::kSortieCourte+.1);
        dire("Échap pendant l'ouverture met en pause ; la reprise rejoue la sortie du corps",avant>trip::kDepartCourt+.05f&&pause&&repart&&e.sortie==1.f&&partie.etat().bBallStuck);
    }
    // Pause pendant la fin : elle va au bout et le panneau arrive ; la flèche de la souris suit l'écran.
    {
        const bool enJeu=[self flecheVoulueTrip]==1;
        touche(53,@"\x1b");tourner(1./60);const bool enPause=flecheTrip==0;
        touche(53,@"\x1b");tourner(1./60);const bool reprise=flecheTrip==1;
        partie.fuirTrip(true);
        for(int i=0;i<60*60&&e.phase!=P::Fin;++i)[self drawInMTKView:self];
        tourner(.5);const float avant=e.fin;const bool cachee=flecheTrip==2;
        touche(53,@"\x1b");[self perdrePremierPlan];tourner(.2);
        dire("ni Échap ni le premier plan perdu n'arrêtent les deux secondes de la fin",etat.ecran==E::Jeu&&e.fin>avant+.08f);
        for(int i=0;i<60*4&&etat.ecran==E::Jeu;++i)[self drawInMTKView:self];
        tourner(1./60);
        dire("la flèche de la souris : cachée en jeu, pendant l'ouverture et la fin, visible en pause et au panneau de fin",
            enJeu&&enPause&&reprise&&cachee&&etat.ecran==E::Fin&&flecheTrip==0);
        touche(15,@"r");tourner(1./60);
        dire("R repart du panneau, flèche cachée pendant l'ouverture",etat.ecran==E::Jeu&&flecheTrip==2);
        tourner(trip::kSortieCourte+.1);
    }
    // Un duel peut nécessiter plusieurs manches et une prise latérale peut
    // changer le parcours. Attendre le vrai départ du vol, dans la limite
    // d'une partie de huit minutes, sans écrire dans l'état de la simulation.
    const auto atteindreVol=[&](bool prisme){
        int imagesAttendues=0;
        while(imagesAttendues<60*480&&etat.ecran==E::Jeu&&e.phase!=P::Envol&&e.phase!=P::Fin){
            if(prisme&&e.phase==P::Montee&&e.genre!=G::Prisme&&partie.jeuTrip().aucunObjet()&&
               !partie.jeuTrip().aventure.occupe())touche(18,@"&");
            [self drawInMTKView:self];
            ++imagesAttendues;
        }
        printf("arrivée du vol : %.3f s, phase %d, monde %d, palier %.2f, section %d\n",
            imagesAttendues/60.,int(e.phase),int(e.genre),e.niveau,partie.etat().Stage);
        return e.phase==P::Envol&&(!prisme||e.genre==G::Prisme);
    };
    // Pause en plein envol. Le même instant est joué deux fois : tout droit, puis avec trois secondes de pause au milieu.
    {
        scenarioTrip=jeutrip::RobotPrisme;robotEssai=YES;
        touche(18,@"&");
        const bool arrive=atteindreVol(false);
        // Selon le parcours, le vol dure de huit à dix secondes.
        for(int i=0;i<60*3&&e.phase==P::Envol&&e.envol<.25f;++i)[self drawInMTKView:self];
        dire("le robot est en plein envol",arrive&&e.phase==P::Envol&&e.envol>.2f&&e.envol<.5f);
        const Partie partie0=partie;const auto trip0=e;const auto effets0=effetsVisuels;const double reste0=reste;
        // Rembobiner la partie ne restaure pas les textures. Signaler la même
        // coupure avant chaque trajet, jamais à l'entrée ou à la sortie de pause.
        ++images;
        tourner(1.);tourner(1./60,@"envol-sans-pause");
        const auto fin1=partie.etat();const auto trip1=e;
        const auto vue1=perceptionTrip.commune;
        partie=partie0;trip::courant()=trip0;effetsVisuels=effets0;reste=reste0;
        ++images;
        tourner(.5);
        const auto tick1=partie.etat().Tick;const auto avantPause=e;
        touche(53,@"\x1b");tourner(3.,@"envol-en-pause");
        dire("la pause fige l'envol et l'horloge du trip",etat.ecran==E::Pause&&partie.etat().Tick==tick1&&e.envol==avantPause.envol&&
            e.horloge==avantPause.horloge&&e.temps==avantPause.temps&&e.chemin==avantPause.chemin&&e.fronts[0].rayon==avantPause.fronts[0].rayon);
        touche(53,@"\x1b");
        tourner(.5);tourner(1./60,@"envol-apres-pause");
        const auto fin2=partie.etat();
        dire("la reprise repart du même point : partie et trip au même endroit qu'une partie sans pause",e.phase==trip1.phase&&
            fin1.Tick==fin2.Tick&&fin1.Travel==fin2.Travel&&fin1.Ball.X==fin2.Ball.X&&fin1.Ball.Y==fin2.Ball.Y&&fin1.BallDepth==fin2.BallDepth&&
            e.envol==trip1.envol&&e.horloge==trip1.horloge&&e.temps==trip1.temps&&e.chemin==trip1.chemin);
        const auto& vue2=perceptionTrip.commune;
        dire("la reprise conserve la traînée, les effets et le battement de l'envol",
            vue1.pisteTete==vue2.pisteTete&&vue1.force==vue2.force&&vue1.niveauLisse==vue2.niveauLisse&&
            vue1.coeurPhase==vue2.coeurPhase&&vue1.poids==vue2.poids&&vue1.trouve==vue2.trouve);
        // N pendant l'envol : l'image change de définition, le vol continue.
        const auto petite=imageTrip;const float vol=e.envol;
        touche(45,@"n");tourner(.1,@"envol-pleine-definition");
        const bool pleine=imageTrip.width==2*self.bounds.size.width&&imageTrip.height==2*self.bounds.size.height;
        touche(45,@"n");tourner(.1,@"envol-plafonne");
        dire("N pendant l'envol : pleine définition puis retour, le vol continue",pleine&&CGSizeEqualToSize(imageTrip,petite)&&e.phase==P::Envol&&e.envol>vol);
    }
    // 2 pendant un envol : il se pose dans le Dub, sans repasser par le couloir nu.
    {
        scenarioTrip=jeutrip::RobotPrisme;robotEssai=YES;
        touche(15,@"r");tourner(trip::kSortieCourte+.1);touche(18,@"&");
        dire("un envol de Prisme, pour la touche 2",atteindreVol(true));
        scenarioTrip=jeutrip::RobotDub;
        touche(19,@"é");tourner(.1);
        dire("2 pendant un envol fait venir le Dub",partie.jeuTrip().objets[0].genre==G::Dub);
        bool couloir=false,pose=false;
        for(int i=0;i<60*20&&!pose;++i){[self drawInMTKView:self];couloir|=e.phase==P::Retour||e.phase==P::Sobre;pose=e.phase==P::Montee&&e.genre==G::Dub&&e.avant==G::Prisme&&e.niveau==2.f;}
        dire("2 pendant un envol : il se pose dans le Dub sans repasser par le couloir",pose&&!couloir);
    }
    // La vue change de taille en pleine partie, comme quand on quitte le plein écran ou qu'on tire la fenêtre.
    {
        const auto depart=self.frame;
        touche(15,@"r");tourner(trip::kSortieCourte+.1);touche(20,@"\"");tourner(6.);
        bool format=true,avance_=true,joue=e.genre==G::Enfer;
        const NSSize tailles[]{NSMakeSize(1710,1107),NSMakeSize(700,1000),NSMakeSize(500,400),NSMakeSize(1501,733),NSMakeSize(1280,720)};
        for(const auto& t:tailles){
            const auto tick=partie.etat().Tick;
            self.frame=NSMakeRect(0,0,t.width,t.height);
            [self mtkView:self drawableSizeWillChange:CGSizeMake(2*t.width,2*t.height)];
            tourner(.2,[NSString stringWithFormat:@"taille-%.0fx%.0f",t.width,t.height]);
            const auto& c=sceneJeu.vue.projection;
            const double vue=t.width/t.height,image=imageTrip.width/imageTrip.height,camera=c.x/c.y;
            const bool ok=std::abs(image/vue-1.)<.004&&std::abs(camera/vue-1.)<.004&&imageTrip.width*imageTrip.height<1.01*imagetrip::kPixels&&
                (4*t.width*t.height>imagetrip::kPixels||(imageTrip.width==2*t.width&&imageTrip.height==2*t.height));
            printf("touches : vue de %.0f x %.0f points, image du jeu de %.0f x %.0f, format %.4f, caméra %.4f\n",t.width,t.height,imageTrip.width,imageTrip.height,image/vue,camera/vue);
            format&=ok;avance_&=partie.etat().Tick>=tick+20;
        }
        dire("la vue change de taille en pleine partie : l'image suit, rien n'est étiré",format);
        dire("et la partie continue",joue&&avance_&&e.genre==G::Enfer&&etat.ecran==E::Jeu);
        self.frame=depart;[self mtkView:self drawableSizeWillChange:CGSizeMake(2*depart.size.width,2*depart.size.height)];tourner(.1);
    }
    // L'application perd le premier plan : la méthode même que macOS appelle (windowDidResignKey).
    {
        robotEssai=NO;
        [self mouseDown:souris(NSEventTypeLeftMouseDown,.5,.5)];tourner(.2);
        NSObject<NSWindowDelegate>* delegue=[NSClassFromString(@"MindballApp") new];[delegue setValue:self forKey:@"jeu"]; // celui de la vraie fenêtre
        basculePleinEcran=YES;[delegue windowDidResignKey:[NSNotification notificationWithName:NSWindowDidResignKeyNotification object:nil]];
        dire("pendant le passage en plein écran, perdre le premier plan ne met pas en pause",etat.ecran==E::Jeu);
        basculePleinEcran=NO;[delegue windowDidResignKey:[NSNotification notificationWithName:NSWindowDidResignKeyNotification object:nil]];
        const auto tick=partie.etat().Tick;const float horloge=e.horloge;tourner(1.,@"premier-plan-perdu");
        dire("perdre le premier plan met en pause, touches relâchées",etat.ecran==E::Pause&&partie.etat().Tick==tick&&e.horloge==horloge&&!avance&&!avanceTouche);
        touche(53,@"\x1b");tourner(.1);
        dire("Échap reprend la partie où elle était",etat.ecran==E::Jeu&&partie.etat().Tick>tick&&partie.etat().Tick<=tick+14);
        [self mouseUp:souris(NSEventTypeLeftMouseUp,.5,.5)];
    }
    // Le joueur a changé d'application pendant l'attente du lancement : la partie attend son retour (LancementTrip.hpp).
    {
        const auto parties=partie.jeuTrip().bilan.parties;
        partie=Partie{ERicocheyBareme::Ferro};partie.demarrerTrip();[self lancerTrip]; // une partie neuve, comme au lancement
        trip::poser(trip::courant(),false);
        [self lancerSansPremierPlan];
        const bool arret=etat.ecran==E::Pause&&!departSonTrip&&e.sortie==0.f;
        const auto tick=partie.etat().Tick;tourner(1.,@"lancement-sans-premier-plan");
        dire("lancé sans premier plan : la partie attend, en pause, sans image de l'ouverture ni son",arret&&etat.ecran==E::Pause&&partie.etat().Tick==tick&&e.sortie==0.f&&parties>0);
        touche(53,@"\x1b");
        const bool repart=etat.ecran==E::Jeu&&e.sortie==0.f&&departSonTrip;
        tourner(trip::kSortie-.3);const bool longue=e.sortie>.9f&&e.sortie<1.f;tourner(.5);
        dire("il revient, Échap : l'ouverture entière, sept secondes, image et son ensemble",repart&&longue&&e.sortie==1.f&&partie.etat().bBallStuck);
    }
    // Image souple : quatre retards serrés font descendre d'une marche, quatre secondes calmes font remonter.
    {
        const auto haute=imageTrip;
        horlogeTrip+=10.;const double t=horlogeTrip;
        for(int i=0;i<12;++i)[self noterImage:t+i/60. retard:i>=4&&i<8 marche:soupleTrip.marche() cout:20.];
        tourner(.05,@"marche-1");const auto basse=imageTrip;const bool bouton=menu.clic(self.bounds.size.width-56.,31.).action==ui::Action::Pause;
        for(int i=0;i<60*5&&soupleTrip.marche();++i)[self noterImage:t+1.+i/60. retard:false marche:soupleTrip.marche() cout:12.];
        tourner(.05,@"marche-0");
        const double part=basse.width*basse.height/(haute.width*haute.height);
        dire("quatre retards serrés : une marche de moins, 15 % de pixels au plus, l'affichage ne bouge pas",part<1.&&part>=.85&&bouton);
        dire("quatre secondes calmes : retour au plafond",CGSizeEqualToSize(imageTrip,haute));
    }
    // Appui et relâchement entre deux images. Ne consommer le geste qu'une fois,
    // même si une image contient plusieurs pas de simulation.
    {
        robotEssai=NO;
        [self mouseMoved:souris(NSEventTypeMouseMoved,.5,.5)];tourner(.05);
        const auto& s=partie.etat();
        const auto centre=s.Paddle;
        touche(124,@"\uf703");tourner(1./60.);
        const auto pas=s.Paddle.X-centre.X;
        tourner(.1);
        dire("un appui bref à droite déplace la vitre une seule fois",pas>0.&&s.Paddle.X==centre.X+pas&&s.bBallStuck);
        touche(123,@"\uf702");touche(126,@"\uf700");tourner(.05);
        dire("deux appuis brefs sur les deux axes donnent une diagonale",std::abs(s.Paddle.X-centre.X)<1.e-6&&std::abs(s.Paddle.Y-centre.Y-pas)<1.e-6);
        touche(125,@"\uf701");tourner(.05);
        dire("les quatre directions ramènent la vitre au centre",std::abs(s.Paddle.Y-centre.Y)<1.e-6);
        touche(124,@"\uf703");touche(53,@"\x1b");touche(53,@"\x1b");tourner(.05);
        dire("la pause efface une flèche en attente",etat.ecran==E::Jeu&&std::abs(s.Paddle.X-centre.X)<1.e-6);
        touche(123,@"\uf702");[self mouseMoved:souris(NSEventTypeMouseMoved,.75,.5)];tourner(.05);
        dire("un geste de souris annule la flèche en attente",std::abs(s.Paddle.X-.5)<1.e-6);
    }
    printf("touches : %d échec%s, %d photos\n",echecs,echecs>1?"s":"",photo);
    return echecs?5:0;
}
// --photos <dossier> <scénario> <secondes> <écart> [largeur] [hauteur]
// Scénarios : prisme, dub, enfer, libre, rates. Sans fenêtre, sans son, sans sauvegarde.
// Avec TRIP_CADENCE=60, l'image est souple comme dans la vraie fenêtre : TRIP_SOUPLE=0 la fige au plafond, TRIP_FREIN=<k>
// joue sur un Mac k fois plus lent. Sans TRIP_CADENCE, elle reste au plafond.
-(int)photographierTrip:(int)n choix:(char**)a{
    if(!test||profil||audio||self.window)return 3;
    self.paused=YES;limiteQA=~0u;
    const auto lire=[&](int i,double defaut){return n>i?std::atof(a[i]):defaut;};
    NSString* dossier=[NSString stringWithUTF8String:a[0]];
    [NSFileManager.defaultManager createDirectoryAtPath:dossier withIntermediateDirectories:YES attributes:nil error:nil];
    if(n>1&&!std::strcmp(a[1],"touches")){
        // Comme les autres films, les tests d’accueil acceptent aussi le
        // portrait : --photos dossier touches 0 0 360 640 pour 720 × 1280.
        self.frame=NSMakeRect(0,0,std::max(64.,lire(4,1280)),std::max(64.,lire(5,720)));
        return [self verifierTouchesTrip:dossier];
    }
    if(std::getenv("TRIP_AVERTISSEMENT")){ // --photos <dossier> avertissement 0 0 [largeur] [hauteur] : l'écran, dans les trois langues
        self.frame=NSMakeRect(0,0,lire(4,1280),lire(5,720));
        for(const char* confort:{"0","1"})for(const char* l:{"fr","en","es"}){
            setenv("TRIP_LANGUE",l,1);setenv("TRIP_REDUIRE",confort,1);etat.confort=false;
            [self avertirTrip];[self drawInMTKView:self];
            photoEssai=[dossier stringByAppendingPathComponent:[NSString stringWithFormat:@"avertissement-%s%s-%.0fx%.0f.png",l,*confort=='1'?"-reduire":"",self.frame.size.width,self.frame.size.height]];
            [self drawInMTKView:self];
        }
        [self choisirAvertissement:avertissement::Jouer];[self pauserTrip];photoEssai=[dossier stringByAppendingPathComponent:@"pause.png"];[self drawInMTKView:self];[self drawInMTKView:self];
        return 0;
    }
    scenarioTrip=jeutrip::scenario(n>1?a[1]:"libre");
    if(scenarioTrip<0){fprintf(stderr,"Scénario inconnu : prisme, dub, enfer, libre ou rates.\n");return 2;}
    const double duree=lire(2,60),ecart=lire(3,2);
    self.frame=NSMakeRect(0,0,lire(4,1280),lire(5,720));
    etat.pleineDefinition=std::getenv("TRIP_PLEINE")!=nullptr;
    etat.confort=std::getenv("TRIP_CONFORT")!=nullptr;
    // TRIP_FILM_MUSIQUE=1 : la vraie musique, mixée image par image et jetée (aucun haut-parleur) ;
    // sans elle, les battements de l'image restent à zéro hors écran.
    const bool musiqueFilm=std::getenv("TRIP_FILM_MUSIQUE")!=nullptr;
    if(musiqueFilm){
        etat.sonActif=etat.musiqueActive=true;[self appliquerAudio];
        son::detail::demarrer();son::ambiance(true,false,5);
        [NSThread sleepForTimeInterval:4.];
    }
    auto prochainSon=CACurrentMediaTime();
    std::array<float,1600> tamponSon{};
    float crete=0;int audibles=0;
    const auto mixer=[&]{
        if(!musiqueFilm)return;
        const auto t=CACurrentMediaTime(); // jamais plus vite que le temps réel : le synthétiseur suit
        if(t<prochainSon)[NSThread sleepForTimeInterval:prochainSon-t];
        prochainSon=std::max(t,prochainSon)+1./60.;
        son::detail::publierPhaseJouee(son::detail::melanger(tamponSon.data(),800));
        const auto s=son::phaseMusicale();crete=std::max(crete,s.basses);audibles+=s.audible;
        if(std::getenv("TRIP_FILM_JOURNAL"))fprintf(stderr,"son %.4f %.4f %.3f %d\n",s.phaseTemps,s.phaseMesure,s.basses,int(s.audible));
    };
    etat.demoTrip=std::getenv("TRIP_TEST_DEMO")!=nullptr;
    [self lancerTrip];
    if(!etat.demoTrip&&!std::getenv("TRIP_OUVERTURE"))trip::recommencer(trip::courant()); // sans l'ouverture, sauf si on la demande
    if(!etat.demoTrip&&scenarioTrip==jeutrip::RobotDub)partie.appelerObjetTrip(trip::Genre::Dub);
    robotEssai=YES;
    const int images60=int(duree*60),pas=std::max(1,int(ecart*60));
    const int desPhoto=std::getenv("TRIP_PHOTO_DES")?int(60.*std::atof(std::getenv("TRIP_PHOTO_DES"))):0; // pas de photo avant tant de secondes
    const bool filmContinu=pas==1&&std::getenv("TRIP_FILM_CONTINU");
    int photo=0;
    const auto nommer=[&](NSString* suite){
        const auto& e=trip::courant();
        return [dossier stringByAppendingPathComponent:[NSString stringWithFormat:@"%03d-%05.1fs-n%02d-p%d%@.png",
            ++photo,partie.jeuTrip().temps,int(e.niveau*10+.5f),int(e.phase),suite]];
    };
    bool finVue=false;
    const char* texteCadence=std::getenv("TRIP_CADENCE");
    const double cadence=texteCadence?std::atof(texteCadence):0;
    double panneDebut=0;
    double prochaine=0;int attendues=0,tardives=0; // image en retard : dessinée en plus d'un 1/60 s, processeur et carte à la suite
    // TRIP_FREIN=<k> : comme si le Mac était k fois plus lent. Le coût d'une image (processeur puis carte) est multiplié
    // par k. Les images s'enchaînent, sans attendre l'écran : la carte graphique tourne à pleine vitesse, comme celle d'un
    // Mac débordé, et moins de pixels coûtent vraiment moins.
    // TRIP_FREIN_ECRAN=1 : elles partent au contraire à la cadence de l'écran, k fois plus vite. macOS garde alors la main sur
    // la vitesse de la carte et finit juste à temps à toutes les marches : le temps ne dit plus le poids de l'image.
    const double frein=std::getenv("TRIP_FREIN")?std::max(.1,std::atof(std::getenv("TRIP_FREIN"))):1.;
    const bool enchaine=std::getenv("TRIP_FREIN")&&!std::getenv("TRIP_FREIN_ECRAN");
    const double periode=cadence>0?1./cadence:0,periodeVraie=enchaine?0.:periode/frein;
    const bool souple=cadence>0&&imagetrip::marcheImposee()<0&&!etat.pleineDefinition;
    // TRIP_ATTENDRE=<fichier> : tant que ce fichier existe, la partie attend entre deux images. Un guetteur le pose quand un
    // autre programme prend la carte graphique : les temps ne sont pris que dans le calme, et la partie n'en sait rien.
    const char* attendre=std::getenv("TRIP_ATTENDRE");int attentes=0;
    int apres=0,tardivesApres=0;double sommeMarches=0,sommePixels=0;std::map<int,int> parMarche;
    // Temps par image, rangés par état du trip : c'est au sommet qu'ils comptent.
    struct Temps{std::vector<double> cpu,gpu;};
    std::map<std::string,Temps> parEtat;
    // Ce que l'essai a vraiment montré, en images : le contrôle des éclairs (outils/eclairs.sh) refuse un film où ce qu'annonce
    // son nom n'est pas venu.
    std::map<std::string,int> vus;
    const auto noterVus=[&]{
        const auto& e=trip::courant();const auto& b=partie.jeuTrip().aventure.boss;
        constexpr const char* noms[]{"couloir","prisme","dub","enfer"};
        if(e.sortie<1.f)++vus["scene"+std::to_string(e.scene)];
        else if(e.phase==trip::Phase::Fin)++vus[(e.matin?"matin":"fin")+std::to_string(e.scene)];
        else if(e.genre==trip::Genre::Aucun)++vus[noms[0]];
        else ++vus[noms[int(e.genre)]+std::to_string(e.variante)];
        if(b.active())++vus[(b.quoi>=rencontre::kPremiereSalle&&b.quoi<rencontre::kPremiereSalle+rencontre::kSalles?"salle":"gardien")+std::to_string(b.quoi)];
        for(int i=0;i<int(bonus::kLoots);++i)if(partie.jeuTrip().aventure.bonus.actif(bonus::Loot(i)))++vus["butin"+std::to_string(i)];
    };
    for(int i=0;i<images60;++i){
        if(etat.ecran==ui::Ecran::Fin){
            // La partie est finie : montrer le panneau une fois, puis recommencer comme le joueur.
            if(!finVue||filmContinu){
                for(int j=0;j<24;++j){
                    // Au contrôle des éclairs, les 24 images du fondu comptent
                    // et gardent le même intervalle que le reste du film.
                    if(!filmContinu||i>=desPhoto){
                        if(j==23)photoEssai=nommer(@"-fin");
                        else if(filmContinu||(j<20&&std::getenv("TRIP_FONDU_FIN")))
                            photoEssai=nommer([NSString stringWithFormat:@"-fondu-%02d",j]);
                    }
                    mixer();
                    [self drawInMTKView:self];
                    if(filmContinu&&i>=desPhoto)noterVus();
                }
                finVue=true;
            }
            // TRIP_RESTE=<s> : il regarde le panneau, et le jour qui se lève derrière, avant de recommencer.
            static const int regarde=std::getenv("TRIP_RESTE")?int(60.*std::atof(std::getenv("TRIP_RESTE"))):0;
            if(i>=desPhoto)for(int j=0;j<regarde;++j){if(j%pas==pas-1)photoEssai=nommer(@"");mixer();[self drawInMTKView:self];noterVus();}
            [self lancerTrip];
        }
        if(attendre&&!access(attendre,F_OK)){
            ++attentes;
            while(!access(attendre,F_OK))[NSThread sleepForTimeInterval:.1];
            // La carte s'est endormie : trente images du même instant la réveillent, sans avancer la partie ni compter.
            const double garde=reste;
            for(int j=0;j<30;++j){reste=-1.;[self drawInMTKView:self];[NSThread sleepForTimeInterval:std::max(0.,periodeVraie-.012/frein)];}
            reste=garde;prochaine=0;
        }
        if(i%pas==pas-1){if(i>=desPhoto)photoEssai=nommer(@"");else ++photo;}
        mixer();
        const auto mesures=gpuEssai.size();
        const auto debut=CACurrentMediaTime();
        [self drawInMTKView:self];
        if(i>=desPhoto)noterVus();
        if(finMesurePlanifiee){ // l'essai des pannes a usé la patience du jeu
            printf("arrêt propre à l'image %d, %u images perdues d'affilée, %.2f s après la première\n",i,suiviTrip->pannes.suite(),CACurrentMediaTime()-panneDebut);
            return 4;
        }
        if(erreurGPU->load()){
            if(!imagetrip::panneEssai())return 4;
            if(suiviTrip->pannes.suite()==1)panneDebut=CACurrentMediaTime();
        }
        // TRIP_CADENCE=60 : une image tous les 1/60 s, comme à l'écran, au lieu de les enchaîner. La carte graphique
        // règle alors sa vitesse comme pendant une vraie partie.
        const auto fini=CACurrentMediaTime();
        if(cadence>0){
            const double cout=frein*(fini-(prochaine>0&&!enchaine?prochaine:debut)); // depuis l'heure où l'image devait partir
            const bool retard=cout>periode;
            if(prochaine>0){++attendues;tardives+=retard;if(horlogeTrip>5.){++apres;tardivesApres+=retard;}}
            sommeMarches+=marcheTrip;sommePixels+=imageTrip.width*imageTrip.height;++parMarche[marcheTrip];
            if(std::getenv("TRIP_TEMPS"))printf("retard %d marche %d cout %.2f\n",int(retard),marcheTrip,1000.*cout);
            horlogeTrip+=std::max(periode,cout);
            if(souple&&etat.ecran==ui::Ecran::Jeu)[self noterImage:horlogeTrip retard:retard marche:marcheTrip cout:1000.*cout];
            const double cible=std::max(prochaine>0?prochaine+periodeVraie:debut+periodeVraie,fini);
            if(!enchaine)[NSThread sleepUntilDate:[NSDate dateWithTimeIntervalSinceNow:cible-CACurrentMediaTime()]];
            prochaine=CACurrentMediaTime();
        }
        if(gpuEssai.size()>mesures){
            const auto& e=trip::courant();
            using P=trip::Phase;
            std::string cle=e.sortie<1.f?"ouverture":e.phase==P::Fin?"fin":e.phase==P::Penombre?"pénombre":"sobre";
            if(e.genre!=trip::Genre::Aucun){
                cle=e.genre==trip::Genre::Dub?"Dub ":e.genre==trip::Genre::Enfer?"Enfer ":"Prisme ";
                cle+=e.phase==P::Envol?"envol":e.phase==P::Retour?"retour":"niveau "+std::to_string(int(imagetrip::sommet(e)));
            }
            auto& t=parEtat[cle];t.cpu.push_back(cpuEssai.back());t.gpu.push_back(gpuEssai.back());
            if(std::getenv("TRIP_TEMPS"))
                printf("image %d %s niveau %.1f base %.1f envol %.3f retour %.3f carte %.2f ms\n",i,cle.c_str(),e.niveau,e.base,e.envol,e.retour,gpuEssai.back());
        }
    }
    if(etat.ecran==ui::Ecran::Jeu)[self agir:{ui::Action::Pause}];
    // Dans --photos seulement, comparer le panneau opaque de deux machines
    // sans modifier leurs préférences ni désactiver la réduction de transparence.
    if(std::getenv("TRIP_PHOTOS_OPAQUE"))panneauPose=imagetrip::Panneau::Opaque;
    for(int i=0;i<24;++i){
        // Cette image de contrôle est prise après 24 dessins supplémentaires.
        // Toujours l'exclure des mesures, même si la partie finit au dernier pas.
        if(i==23)photoEssai=nommer(filmContinu||etat.ecran==ui::Ecran::Pause?@"-pause":@"-fin");
        [self drawInMTKView:self];
    }
    printf("pause : confort %d, transparence réduite %d\n",int(etat.confort),int(etat.reduireTransparence));
    if(filmContinu)printf("séquence : %d à %d, 60 images/s, puis pause\n",desPhoto+1,photo-1);
    if(musiqueFilm){son::detail::arreter();printf("musique : %d images battues, basses jusqu'à %.2f\n",audibles,crete);}
    const auto mediane=[](std::vector<double> v){
        if(v.empty())return 0.;
        std::sort(v.begin(),v.end());return v[v.size()/2];
    };
    jeutrip::imprimerBilan(partie.jeuTrip(),scenarioTrip,duree,images60,mediane(cpuEssai)+mediane(gpuEssai));
    printf("détail %s : %d photos, processeur %.2f ms, carte %.2f ms par image (médianes), vue de %.0f × %.0f points, image du jeu de %.0f × %.0f pixels, écran de %.0f × %.0f pixels\n",
        jeutrip::nomScenario(scenarioTrip),photo,mediane(cpuEssai),mediane(gpuEssai),self.frame.size.width,self.frame.size.height,
        imageTrip.width,imageTrip.height,2*self.frame.size.width,2*self.frame.size.height);
    printf("vu :");
    for(const auto& [nom,n]:vus)printf(" %s %d,",nom.c_str(),n);
    printf("\n");
    if(cadence>0){
        printf("cadence %.0f images par seconde : %d images, %d en retard (%.1f %%)\n",cadence,attendues,tardives,100.*tardives/std::max(1,attendues));
        printf("souple %s, Mac %.1f fois plus lent : après 5 s, %d en retard sur %d (%.2f %%), marche moyenne %.2f, %.2f million de pixels en moyenne, %u changements de marche, images par marche",
            souple?"oui":"non",frein,tardivesApres,apres,100.*tardivesApres/std::max(1,apres),sommeMarches/std::max(1,attendues+1),sommePixels/std::max(1,attendues+1)/1e6,soupleTrip.changements());
        for(const auto& [m,k]:parMarche)printf(" %d:%d",m,k);
        if(attendre)printf(", %d attentes d'un moment calme",attentes);
        printf("\n");
    }
    if(imagetrip::panneEssai())printf("pannes : %u images perdues sur %u, la partie est allée au bout\n",suiviTrip->pannes.total(),images);
    const auto quantile=[](std::vector<double> v,double q){
        if(v.empty())return 0.;
        std::sort(v.begin(),v.end());return v[std::min(v.size()-1,size_t(q*double(v.size())))];
    };
    for(const auto& [cle,t]:parEtat)
        printf("temps %-16s : %5zu images, processeur %.2f ms (médiane) %.2f (95 %%), carte %.2f ms (médiane) %.2f (95 %%) %.2f (pire)\n",
            cle.c_str(),t.gpu.size(),quantile(t.cpu,.5),quantile(t.cpu,.95),quantile(t.gpu,.5),quantile(t.gpu,.95),quantile(t.gpu,1.));
    return 0;
}

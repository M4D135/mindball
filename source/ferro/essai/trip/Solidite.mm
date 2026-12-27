// Pannes de la carte graphique et image souple de « Trip ». Inclus dans la vue du jeu (Mac.mm).

// Les versions réduites d'une texture sont faites une fois par la carte graphique : si cette commande échoue, on le sait.
-(void)surveillerMips:(id<MTLCommandBuffer>)commande{
    const auto suivi=suiviTrip;const auto controle=erreurGPU;
    [commande addCompletedHandler:^(id<MTLCommandBuffer> fini){
        if(fini.status!=MTLCommandBufferStatusError)return;
        fprintf(stderr,"Metal : %s (textures)\n",fini.error.localizedDescription.UTF8String);
        {const std::lock_guard g(suivi->verrou);suivi->mipsPerdus=suivi->abimee=true;++suivi->erreursTextures;}
        controle->store(true);
    }];
}
// Au début de l'image. Une image a échoué : tout ce qui est gardé d'une image à l'autre est redessiné ou refait.
// Les images de travail (couloir, halo, présences, reflet) sont refaites à chaque image et ne demandent rien.
// Faux : trois secondes d'erreurs sans une seule image réussie, le jeu s'arrête.
-(BOOL)reprendreApresPanne{
    if(!erreurGPU->exchange(false))return YES;
    bool abandon,mips;unsigned suite;
    {
        const std::lock_guard g(suiviTrip->verrou);
        abandon=suiviTrip->pannes.abandon();suite=suiviTrip->pannes.suite();
        mips=std::exchange(suiviTrip->mipsPerdus,false);suiviTrip->abimee=false;
    }
    if(abandon){[self arreterTrip:"La carte graphique ne répond plus."];return NO;}
    affichageTrip=nil;marqueTrip.clear(); // perles et panneaux
    portesGPU.clear();                    // cloisons taillées
    if(mips||CACurrentMediaTime()-chargeeTrip<2.){ // textures lues pendant la panne : leurs versions réduites sont à refaire
        auto commande=[file commandBuffer];auto blit=[commande blitCommandEncoder];
        [blit generateMipmapsForTexture:lumiereHDR];
        for(NSString* nom in surfaces)for(id<MTLTexture> t in surfaces[nom])if(t.mipmapLevelCount>1)[blit generateMipmapsForTexture:t];
        [blit endEncoding];[self surveillerMips:commande];[commande commit];
    }
    // macOS peut refuser une file qui a trop échoué : après trois échecs d'affilée, une file neuve, dès que l'ancienne est vide.
    if(suite>=3){
        int libres=0;
        while(libres<2&&dispatch_semaphore_wait(fileImages,DISPATCH_TIME_NOW)==0)++libres;
        if(libres==2)if(auto neuve=[self.device newCommandQueue])file=neuve;
        while(libres-->0)dispatch_semaphore_signal(fileImages);
    }
    if(imagetrip::dire())printf("panne : image perdue, tout est redessiné (%u d'affilée)\n",suite);
    return YES;
}
// Fin propre : la partie en pause, un message, puis la sortie normale de l'application (réglages enregistrés).
-(void)arreterTrip:(const char*)raison{
    if(finMesurePlanifiee)return;
    finMesurePlanifiee=true;self.paused=YES;
    fprintf(stderr,TRIP_NOM " : %s Le jeu s'arrête.\n",raison);
    if(etat.ecran==ui::Ecran::Jeu)etat.ecran=ui::Ecran::Pause;
    if(test)return; // l'essai hors écran rend son code
    // Écrit avant l'alerte : le joueur peut ne jamais la fermer. Un message qui contient un chemin n'est pas recopié.
    if(auto* c=journal::carnet())c->finir(std::string("arrêt après erreurs : ")+(std::strchr(raison,'/')?std::string("erreur du jeu"):std::string(raison,std::strcspn(raison,"."))));
    if(std::getenv("TRIP_CACHEE")){[self bilanCache:0.];exit(4);} // l'essai en fenêtre cachée aussi, sans rien montrer
    NSString* detail=[NSString stringWithUTF8String:raison]?:@"";
    dispatch_async(dispatch_get_main_queue(),^{
        auto alerte=[NSAlert new];
        alerte.messageText=@TRIP_NOM " doit s’arrêter";
        alerte.informativeText=[detail stringByAppendingString:@"\n\nUn autre programme l’occupe peut-être. Tes réglages sont gardés : tu peux relancer le jeu."];
        [alerte addButtonWithTitle:@"Quitter"];
        [alerte runModal];
        [NSApp terminate:nil];
    });
}
// Image ratée pendant l'essai hors écran (TRIP_PANNE). Pour que la preuve soit franche, tout ce qui est gardé
// est abîmé : images de travail en magenta, perles et panneaux barbouillés, cloisons sans sommets, textures
// lues pendant l'image sans versions réduites. Rend vrai si l'image est perdue.
-(BOOL)panneHorsEcran:(bool)simulee commande:(id<MTLCommandBuffer>)commande{
    const bool ratee=simulee||commande.status!=MTLCommandBufferStatusCompleted;
    for(int i=0;i<2000;++i){ // la suite de la commande arrive d'un autre fil
        {const std::lock_guard g(suiviTrip->verrou);if(!ratee||suiviTrip->abimee)break;}
        [NSThread sleepForTimeInterval:.0005];
    }
    if(!ratee)return NO;
    if(photoEssai){fprintf(stderr,"photo perdue dans la panne : %s\n",photoEssai.lastPathComponent.UTF8String);photoEssai=nil;}
    if(!simulee)return YES;
    auto abime=[file commandBuffer];
    // Seules les surfaces conservées peuvent être salies par une panne.
    id<MTLTexture> cibles[]={sceneHDR,sceneMulti,sceneZ,sceneMultiZ,sceneVoile,presencesHDR,presencesZ,refletHDR,refletZ};
    for(id<MTLTexture> t : cibles){
        if(!t||t.storageMode==MTLStorageModeMemoryless)continue;
        auto passe=[MTLRenderPassDescriptor renderPassDescriptor];
        const bool z=t.pixelFormat==MTLPixelFormatDepth32Float;
        if(z){passe.depthAttachment.texture=t;passe.depthAttachment.loadAction=MTLLoadActionClear;passe.depthAttachment.clearDepth=.3;passe.depthAttachment.storeAction=MTLStoreActionStore;}
        else{passe.colorAttachments[0].texture=t;passe.colorAttachments[0].loadAction=MTLLoadActionClear;
            passe.colorAttachments[0].clearColor=MTLClearColorMake(9,0,9,1);passe.colorAttachments[0].storeAction=MTLStoreActionStore;}
        [[abime renderCommandEncoderWithDescriptor:passe] endEncoding];
    }
    [abime commit];[abime waitUntilCompleted];
    if(auto t=affichageTrip){
        std::vector<uint8_t> laid(size_t(t.width)*t.height*4,0x9f);
        [t replaceRegion:MTLRegionMake2D(0,0,t.width,t.height) mipmapLevel:0 withBytes:laid.data() bytesPerRow:t.width*4];
    }
    for(auto& [cle,porte]:portesGPU)if(porte.buffer)std::memset(porte.buffer.contents,0,porte.buffer.length);
    if(CACurrentMediaTime()-chargeeTrip<2.)for(NSString* nom in surfaces)for(id<MTLTexture> t in surfaces[nom]){
        if(t.storageMode!=MTLStorageModeShared||t.mipmapLevelCount<2)continue;
        for(NSUInteger k=1;k<t.mipmapLevelCount;++k){
            const NSUInteger w=std::max<NSUInteger>(1,t.width>>k),h=std::max<NSUInteger>(1,t.height>>k);
            std::vector<uint8_t> laid(w*h*4,0xff);
            [t replaceRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:k withBytes:laid.data() bytesPerRow:w*4];
        }
        const std::lock_guard g(suiviTrip->verrou);suiviTrip->mipsPerdus=true;
    }
    return YES;
}
// --- Image souple. ---
-(double)instantTrip{return test?horlogeTrip:CACurrentMediaTime();}
// Une image de plus, vue par la règle. TRIP_TEMPS=1 : une ligne à chaque changement de marche.
-(void)noterImage:(double)t retard:(bool)retard marche:(int)marche cout:(double)ms{
    const int avant=soupleTrip.marche();
    if(!soupleTrip.image(t,retard,marche)||!imagetrip::dire())return;
    const int m=soupleTrip.marche();
    const auto taille=size_t(m)<ciblesTrip.marches.size()?ciblesTrip.marches[size_t(m)]:souplesse::Taille{};
    printf("souple : %.1f s, marche %d -> %d (%lu x %lu, %.2f million de pixels), image de %.1f ms, prochaine remontée dans %.0f s\n",
        t,avant,m,taille.largeur,taille.hauteur,taille.pixels()/1e6,ms,soupleTrip.attente());
}
// Au début de chaque image : les changements qui font taire la règle, puis (dans la vraie fenêtre) les images affichées
// depuis la dernière fois. En retard : montrée plus d'une période et demie après la précédente. Deux choses ne comptent pas,
// mesurées image par image sur le vrai chemin du jeu (TRIP_FICHES) :
//   - une image de plus d'une période de carte graphique mais montrée à l'heure : deux images sont toujours en route, la file
//     absorbe (15 % des images en Prisme avec trois autres rendus, pour 1 % de retards) ;
//   - une image montrée tard parce qu'elle est partie tard (Mac occupé), finie en moins de trois quarts de période :
//     moins de pixels n'y changerait rien.
-(void)suivreCadence{
    const std::array<double,5> situation{double(etat.ecran),double(self.bounds.size.width),double(self.bounds.size.height),
        double(basculePleinEcran),double(etat.pleineDefinition)};
    if(situation!=situationTrip){situationTrip=situation;soupleTrip.silence([self instantTrip]);}
    if(test)return; // hors écran, photographierTrip tient la montre
    const auto affichees=suiviTrip->prendre();
    const double cadence=std::max(1.,double((self.window.screen?:NSScreen.mainScreen).maximumFramesPerSecond));
    const double periode=std::max(1./60.,1./cadence);
    [self journalImages:affichees periode:periode];
    const bool juger=etat.ecran==ui::Ecran::Jeu&&!basculePleinEcran&&!etat.pleineDefinition;
    for(const auto& i:affichees){
        const bool tard=i.ecart>1.5*periode,lente=i.carte>periode;
        if(juger&&i.ecart<=.25){++jugeesTrip;tardivesTrip+=tard;lentesTrip+=lente;}
        // Un quart de seconde sans image : fenêtre cachée, changement de bureau, carte figée. Ce n'est pas la charge du jeu.
        if(!juger||i.ecart>.25){soupleTrip.silence(i.t);continue;}
        if(imagetrip::marcheImposee()<0)[self noterImage:i.t retard:tard&&i.travail>.75*periode marche:i.marche cout:1000.*std::max(i.carte,i.ecart)];
    }
}
// TRIP_CACHEE : bilan du vrai chemin du jeu, dans une fenêtre jamais montrée (LancementTrip.hpp).
-(void)jouerCache{
    robotEssai=YES;
    const char* nom=std::getenv("TRIP_SCENARIO");
    scenarioTrip=std::max(0,jeutrip::scenario(nom?nom:"libre"));
    if(scenarioTrip==jeutrip::RobotDub)partie.appelerObjetTrip(trip::Genre::Dub);
    const std::lock_guard g(suiviTrip->verrou);suiviTrip->cachee=true;suiviTrip->battement=CACurrentMediaTime();
}
-(unsigned)imagesFaites{return images;}
-(int)bilanCache:(double)secondes{
    std::sort(ecartsEssai.begin(),ecartsEssai.end());
    const auto part=[&](double q){return ecartsEssai.empty()?0.:ecartsEssai[std::min(ecartsEssai.size()-1,size_t(q*double(ecartsEssai.size())))];};
    if(auto* c=journal::carnet()){
        c->finir("fin de l'essai en fenêtre cachée");
        printf("journal : %u écritures, %u refusées, pire écriture %.2f ms hors du jeu, %.3f ms au plus sur le fil du jeu\n",
            c->ecritures.load(),c->refus.load(),1000.*c->pireDisque.load(),1000.*c->pireFil);
    }
    jeutrip::imprimerBilan(partie.jeuTrip(),scenarioTrip,secondes,int(images),0.);
    [self.window resetCursorRects]; // la flèche vide posée comme macOS la pose : ne doit pas échouer
    const std::lock_guard g(suiviTrip->verrou);
    printf("fenêtre cachée, vue de %.0f x %.0f points : %.1f s, %u images (une toutes les %.1f ms, 95 %% sous %.1f ms), %u perdues, écran %d, dernière image du jeu %.0f x %.0f, trip %d, niveau %.1f, voyages %d\n",
        self.bounds.size.width,self.bounds.size.height,secondes,images,part(.5),part(.95),suiviTrip->pannes.total(),int(etat.ecran),imageTrip.width,imageTrip.height,
        int(trip::courant().genre),double(trip::courant().niveau),int(trip::courant().voyages));
    printf("fenêtre cachée : %u images jugées, %u en retard d'après l'heure calculée (%.2f %%), %u de plus d'une période de carte (%.2f %%), %u changements de marche, marche finale %d\n",
        jugeesTrip,tardivesTrip,100.*tardivesTrip/std::max(1u,jugeesTrip),lentesTrip,100.*lentesTrip/std::max(1u,jugeesTrip),soupleTrip.changements(),soupleTrip.marche());
    if(const char* nom=std::getenv("TRIP_FICHES"))if(FILE* f=std::fopen(nom,"w")){
        std::fprintf(f,"numero debut envoi carte0 carte1 vue marche\n");
        for(const auto& i:suiviTrip->journal)std::fprintf(f,"%llu %.6f %.6f %.6f %.6f %.6f %d\n",i.numero,i.debut,i.envoi,i.carte0,i.carte1,i.vue,i.marche);
        std::fclose(f);
    }
    fflush(stdout);
    return 0;
}

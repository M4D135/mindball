// Départ, touches et photos de l'essai. Inclus dans la vue du jeu.
-(void)lancerEssai:(unsigned)salle{
    const unsigned aide=partie.essai()?partie.essai()->aide:essai::chocsMontres;
    partie=Partie{ERicocheyBareme::Ferro};
    // La même graine donne la même suite de couleurs : on peut comparer.
    if(!partie.demarrerEssai(20261222u+salle,salle))return;
    partie.essai()->aide=aide;
    effetsVisuels={};reste=0;[self entreesClavierRelachees];
    avance=boost=lance=NO;etat.avance=etat.boost=false;
    partieProfil=false;dernierStageProfil=-1;etat.nouveauRecord=false;
    etat.mode=int(ERicocheyRunMode::Infinite);etat.demo=false;etat.aideEnPause=false;
    etat.ecran=ui::Ecran::Jeu;
    son::lancer();
}
-(BOOL)toucheEssai:(NSEvent*)e{
    auto* m=partie.essai();
    if(!m)return NO;
    auto k=e.charactersIgnoringModifiers.lowercaseString;
    if([k isEqualToString:@"a"]){if(!e.isARepeat)m->aide=m->aide?0:essai::chocsMontres;return YES;}
    if([k isEqualToString:@"r"]){if(!e.isARepeat)[self agir:{ui::Action::Rejouer}];return YES;}
    // Rangée des chiffres, avec ou sans majuscule, et pavé numérique.
    static constexpr unsigned short rang[]{18,19,20,21,23,22,26},pave[]{83,84,85,86,87,88,89};
    for(unsigned i=0;i<essai::salles;++i)if(e.keyCode==rang[i]||e.keyCode==pave[i]){
        if(!e.isARepeat)[self lancerEssai:i];
        return YES;
    }
    return NO;
}
// --mesurer [secondes] [salle] : la fenêtre s'ouvre derrière les autres, le robot
// joue, le son est coupé et rien n'est enregistré.
-(void)mesurerEssai:(double)duree salle:(unsigned)salle{
    son::volumes(0,0);
    [self lancerEssai:salle];
    robotEssai=YES;partieProfil=false;
    __weak Jeu* moi=self;
    const auto fin=CACurrentMediaTime()+duree;
    [NSTimer scheduledTimerWithTimeInterval:.5 repeats:YES block:^(NSTimer* t){
        if(CACurrentMediaTime()<fin)return;
        [t invalidate];
        [moi bilanEssai:duree];
        [NSApp terminate:nil];
    }];
}
-(void)bilanEssai:(double)duree{
    const auto q=[](std::vector<double> v,double q){
        if(v.empty())return 0.;
        std::sort(v.begin(),v.end());return v[size_t(double(v.size()-1)*q)];
    };
    const auto& e=partie.essai()->etat();
    printf("fenêtre %.0f × %.0f, %zu images en %.0f s ; écart médian %.2f ms, 99 %% %.2f ms, pire %.1f ms\n",
        self.drawableSize.width,self.drawableSize.height,ecartsEssai.size(),duree,q(ecartsEssai,.5),q(ecartsEssai,.99),q(ecartsEssai,1));
    printf("salle %u, tick %lld, score %llu, sortie son %s\n",e.salle+1,(long long)e.tick,(unsigned long long)e.score,audio?"ouverte":"absente");
    fflush(stdout);
}
// --photos <dossier> [salle] [secondes] [écart en secondes] [aide 0/1] [largeur] [hauteur]
-(int)photographierEssai:(int)n choix:(char**)a{
    if(!test||profil||audio||self.window)return 3;
    self.paused=YES;limiteQA=~0u;
    const auto lire=[&](int i,double defaut){return n>i?std::atof(a[i]):defaut;};
    NSString* dossier=[NSString stringWithUTF8String:a[0]];
    [NSFileManager.defaultManager createDirectoryAtPath:dossier withIntermediateDirectories:YES attributes:nil error:nil];
    const unsigned salle=unsigned(lire(1,1))-1;
    const double duree=lire(2,20),ecart=lire(3,1);
    self.frame=NSMakeRect(0,0,lire(5,1280),lire(6,720));
    [self lancerEssai:salle];
    partie.essai()->aide=lire(4,1)!=0?essai::chocsMontres:0;
    const char* depuis=std::getenv("ESSAI_DEPUIS");
    const int images60=int(duree*60),pas=std::max(1,int(ecart*60)),debut=depuis?int(std::atof(depuis)*60):0;
    robotEssai=YES;
    int photo=0;size_t plus=0;
    for(int i=0;i<images60&&etat.ecran==ui::Ecran::Jeu;++i){
        const auto* m=partie.essai();
        if(i>=debut&&i%pas==pas-1){
            const auto& e=m->etat();
            photoEssai=[dossier stringByAppendingPathComponent:[NSString stringWithFormat:@"%03d-s%u-p%u.png",++photo,e.salle+1,unsigned(e.phase)]];
        }
        [self drawInMTKView:self];
        plus=std::max(plus,cristaux.nombre());
        if(erreurGPU->load())return 4;
    }
    // Les panneaux : pause, ou fin quand la vitre a cédé.
    if(etat.ecran==ui::Ecran::Jeu)[self agir:{ui::Action::Pause}];
    for(int i=0;i<24;++i){
        if(i==23)photoEssai=[dossier stringByAppendingPathComponent:etat.ecran==ui::Ecran::Pause?@"900-pause.png":@"900-fin.png"];
        [self drawInMTKView:self];
    }
    const auto quantile=[](std::vector<double> v,double q){
        if(v.empty())return 0.;
        std::sort(v.begin(),v.end());return v[size_t(double(v.size()-1)*q)];
    };
    const auto& e=partie.essai()->etat();
    printf("salle %u, %d images, %d photos, %zu cristaux au plus ; processeur %.2f ms (99 %% : %.2f), carte %.2f ms (99 %% : %.2f)\n",
        e.salle+1,images60,photo,plus,quantile(cpuEssai,.5),quantile(cpuEssai,.99),quantile(gpuEssai,.5),quantile(gpuEssai,.99));
    printf("renvois %u, cassés %u, poussés %u, plus grosse casse %u, reculs %u, fentes %u, manqués %u, vies %u, score %llu\n",
        e.renvois,e.casses,e.pousses,e.plus_grosse,e.reculs,e.fentes,e.manques,unsigned(e.vies),(unsigned long long)e.score);
    return 0;
}

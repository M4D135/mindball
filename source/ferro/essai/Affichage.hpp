// Affichage de l'essai, inclus dans Menu.mm : nom de la salle, vies, score,
// règle en peu de mots. Mêmes verres et mêmes chiffres que le jeu.
inline FLinearColor encreEssai(int couleur,float a=1.f){const auto t=essai::teinte(couleur);return {t.r,t.g,t.b,a};}

template<class Hit>
void panneauEssai(FDrawCanvas& c,bool portrait,const Etat& e,float w,float h,const essai::Moteur& m,Hit hit){
    const bool pause=e.ecran==Ecran::Pause;
    const auto cadre=verreui::dialogue(portrait);
    const float pw=cadre.w,ph=cadre.h,px=cadre.x,py=cadre.y;
    const auto& s=m.etat();
    const FLinearColor accent=pause?BaliseUI:FLinearColor(.91f,.21f,.31f,1);
    c.Box(0,0,w,h,{0,0,.02f,pause?.32f:.48f});
    c.Verre(px,py,pw,ph,cadre.rayon,accent,false,.62f);
    c.Text(px+22,py+15,FString::Printf("%s %u",traduction("SALLE","ROOM","SALA"),s.salle+1),10,accent,true);
    c.Text(px+22,py+36,pause?Str(T::Pause):(s.fentes>s.manques?traduction("La vitre a cédé","The glass gave way","El cristal cedió"):traduction("Plus de boule","No ball left","Sin bolas")),portrait?25:30,Ink,true);
    c.Line({{px+22,py+87},{px+pw-22,py+87}},RailUI,1.25f);
    if(pause){
        const char* lignes[]{
            traduction("Souris : la vitre   ·   Clic : lancer, puis garder appuyé pour avancer",
                       "Mouse: the glass   ·   Click: serve, then hold to move forward",
                       "Ratón: el cristal   ·   Clic: sacar y mantener para avanzar"),
            traduction("A : montrer ou cacher l'avenir de la boule","A: show or hide the ball's future","A: mostrar u ocultar el futuro de la bola"),
            traduction("1 à 7 : choisir une salle   ·   R : la recommencer","1 to 7: pick a room   ·   R: restart it","1 a 7: elegir una sala   ·   R: reiniciarla")};
        for(int i=0;i<3;++i)c.Text(px+22,py+104+i*25,lignes[i],portrait?11:14,i?EtiquetteUI:Ink);
    }else{
        const auto score=FString::Printf("%03d",int(std::min<uint64_t>(s.score,9999999)));
        c.Text(px+22,py+102,"SCORE",11,EtiquetteUI,true);
        DrawLedDigits(c,px+22,py+125,score,portrait?27.f:33.f,accent);
        const float col=px+pw*.54f;
        const FString faits[]{
            FString::Printf("%s  %u",traduction("Cristaux brisés","Crystals broken","Cristales rotos"),s.casses),
            FString::Printf("%s  %u",traduction("Cristaux poussés","Crystals grown","Cristales crecidos"),s.pousses),
            FString::Printf("%s  %u",traduction("Plus grande casse","Biggest burst","Mayor rotura"),s.plus_grosse)};
        for(int i=0;i<3;++i)c.Text(col,py+104+i*24,faits[i],portrait?11:14,i==2?Ink:EtiquetteUI,i==2);
    }
    const float by=py+ph-64,bw=(pw-56)*.5f;
    boutonUI(c,hit,px+22,by,bw,43,pause?Str(T::Resume):traduction("RECOMMENCER LA SALLE","RETRY THE ROOM","REPETIR LA SALA"),
             accent,portrait?12:14,pause?Action::Reprendre:Action::Rejouer,0,true);
    boutonUI(c,hit,px+34+bw,by,bw,43,traduction("PREMIÈRE SALLE","FIRST ROOM","PRIMERA SALA"),RailUI,portrait?12:14,Action::Menu);
}

template<class Consigne,class Hit>
void dessinerEssai(FDrawCanvas& c,bool portrait,float w,float h,const Etat& etat,const Partie& jeu,Consigne consigne,Hit hit){
    const auto& m=*jeu.essai();
    const auto& s=m.etat();
    const auto nom=m.salle(s.salle).nom;
    const float gauche=portrait?22.f:47.f,haut=portrait?72.f:20.f;
    // Nom de la salle et vies.
    c.Verre(gauche-6,haut-6,166,50,14,BaliseUI,false,.72f);
    c.Text(gauche+4,haut-1,FString::Printf("%u · %s",s.salle+1,nom.c_str()),12,Ink,true);
    for(int i=0;i<5;++i)DrawChromeOrb(c,gauche+14+i*20,haut+29,8.2f,i<int(s.vies));
    // Score et suite de renvois.
    const auto score=FString::Printf("%03d",int(std::min<uint64_t>(s.score,9999999)));
    const float taille=std::min(18.f,150.f/(.88f*score.Len())),large=LedWidth(score.Len(),taille);
    const float droite=portrait?w-22.f:w-116.f;
    c.Verre(droite-large-14,haut-6,large+22,taille+16,13,Orange,false,.76f);
    DrawLedDigits(c,droite-large-3,haut+2,score,taille,{1.f,.42f,.05f});
    if(s.serie>1)c.Centered(droite-large-14,haut+taille+13,large+22,16,FString::Printf("×%u",s.serie),13,Orange,true);
    // L'aide se coupe et se remet : la différence doit se sentir.
    {
        const float x=(w-128.f)*.5f,y=portrait?15.f:17.f;
        const bool active=m.aide>0;
        c.Verre(x,y,128,21,10.5f,active?encreEssai(int(s.file[0])):RailUI,active,.74f);
        c.Centered(x,y,128,21,active?traduction("A · AVENIR VISIBLE","A · FUTURE SHOWN","A · FUTURO VISIBLE"):
            traduction("A · AVENIR CACHÉ","A · FUTURE HIDDEN","A · FUTURO OCULTO"),10,active?Ink:Muted,true);
    }
    if(etat.ecran==Ecran::Jeu){
        const float bx=portrait?186.f:w-90.f,by=portrait?782.f:18.f;
        boutonPause(c,bx,by,68,27);
        hit(c.Rect(bx-6,by-6,80,39),Action::Pause,0);
    }
    const double t=double(s.tick)*FRicocheySimulation::FixedDeltaSeconds;
    // Titre de la salle à l'entrée, au-dessus de la vitre.
    const float depuis=float(t-m.entree());
    if(etat.ecran==Ecran::Jeu&&depuis<2.6f){
        const float a=std::clamp(depuis/.25f,0.f,1.f)*std::clamp((2.6f-depuis)/.7f,0.f,1.f);
        c.Centered(0,h*.17f,w,40,nom,portrait?26:34,{Ink.R,Ink.G,Ink.B,.94f*a},true);
    }
    // La règle, une phrase à la fois, dans les deux premières salles.
    if(etat.ecran==Ecran::Jeu){
        const char* texte=nullptr;int code=0;
        if(s.phase==SemisService){code=1;texte=traduction("CLIQUE POUR LANCER","CLICK TO SERVE","CLIC PARA SACAR");}
        else if(s.phase==SemisManque){code=2;texte=traduction("Raté · une vie en moins","Missed · one life lost","Fallada · una vida menos");}
        else if(s.phase==SemisVol&&s.salle==0){
            if(s.renvois<2){code=3;texte=traduction("LA VITRE DONNE SA COULEUR À LA BOULE","THE GLASS GIVES ITS COLOUR TO THE BALL","EL CRISTAL DA SU COLOR A LA BOLA");}
            else if(!s.casses){code=4;texte=traduction("SA COULEUR CASSE · LES AUTRES POUSSENT","ITS COLOUR BREAKS · OTHERS GROW","SU COLOR ROMPE · LOS OTROS CRECEN");}
            else{code=5;texte=traduction("FAIS PASSER LA BOULE PAR LA PORTE","SEND THE BALL THROUGH THE DOOR","PASA LA BOLA POR LA PUERTA");}
        }else if(s.phase==SemisVol&&s.salle==1&&s.cran==0){
            code=6;texte=traduction("GARDE APPUYÉ POUR T'APPROCHER","HOLD TO MOVE CLOSER","MANTÉN PULSADO PARA ACERCARTE");
        }
        consigne(code,texte);
    }
    if(etat.ecran!=Ecran::Jeu)panneauEssai(c,portrait,etat,w,h,m,hit);
}

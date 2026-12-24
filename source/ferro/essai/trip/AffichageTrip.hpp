// Affichage de l'essai « Ricochey Trip », inclus dans Menu.mm.
// Ni vies, ni score, ni jauge, ni consigne en jeu : seulement les voyages, en
// petites perles. Le lieu et la musique disent le reste.

// Voile 2D de la pénombre. À zéro depuis l'assemblage : le couloir lui-même
// s'assombrit (Trip.metal lit trip::Uniformes.penombre) ; un voile en plus
// compterait l'ombre deux fois.
inline constexpr float kVoilePenombre=0.f;

inline void perlesTrip(FDrawCanvas& c,float x,float y,int voyages,float rayon,float pas,int parLigne){
    for(int i=0;i<std::min(voyages,parLigne*3);++i)
        DrawChromeOrb(c,x+rayon+(i%parLigne)*pas,y+rayon+(i/parLigne)*pas,rayon,true);
}

// Un paragraphe dans la largeur w, en unités du dessin. Rend sa hauteur ; ne dessine rien si montrer est faux.
inline float paragrapheTrip(FDrawCanvas& c,float x,float y,float w,const char* texte,float taille,FLinearColor couleur,bool gras,bool montrer){
    const double corps=taille*c.k*1.16,ligne=std::ceil(corps*1.36); // la même échelle de lettre que FDrawCanvas::ecrire
    auto police=CTFontCreateWithName(gras?CFSTR("HelveticaNeue-Bold"):CFSTR("HelveticaNeue"),corps,nullptr);
    auto chaine=CFStringCreateWithCString(nullptr,texte,kCFStringEncodingUTF8);
    const void* cles[]={kCTFontAttributeName,kCTForegroundColorFromContextAttributeName};
    const void* valeurs[]={police,kCFBooleanTrue};
    auto attributs=CFDictionaryCreate(nullptr,cles,valeurs,2,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
    auto riche=CFAttributedStringCreate(nullptr,chaine,attributs);
    auto coupe=CTTypesetterCreateWithAttributedString(riche);
    const CFIndex fin=CFAttributedStringGetLength(riche);
    const auto lignes=[&](double large){int k=0;for(CFIndex i=0;i<fin;++k)i+=std::max<CFIndex>(1,CTTypesetterSuggestLineBreak(coupe,i,large));return k;};
    // Des lignes de longueur voisine : pas un mot tout seul sur la dernière.
    double large=w*c.sx;
    for(const int voulu=lignes(large);voulu>1&&large>.5*w*c.sx&&lignes(large*.98)==voulu;)large*=.98;
    int n=0;
    for(CFIndex i=0;i<fin;++n){
        const CFIndex k=std::max<CFIndex>(1,CTTypesetterSuggestLineBreak(coupe,i,large));
        if(montrer){
            auto l=CTTypesetterCreateLine(coupe,CFRangeMake(i,k));
            CGContextSaveGState(c.ctx);
            c.encre(couleur);
            CGContextTranslateCTM(c.ctx,x*c.sx,y*c.sy+n*ligne+corps*.98);CGContextScaleCTM(c.ctx,1,-1);
            CGContextSetTextMatrix(c.ctx,CGAffineTransformIdentity);CGContextSetTextPosition(c.ctx,0,0);
            CTLineDraw(l,c.ctx);
            CGContextRestoreGState(c.ctx);
            CFRelease(l);
        }
        i+=k;
    }
    CFRelease(coupe);CFRelease(riche);CFRelease(attributs);CFRelease(chaine);CFRelease(police);
    return float(n*ligne/c.sy);
}

// L'avertissement : un écran plein, sombre et fixe. Il a sa propre mise en page : dans une petite fenêtre le panneau de la pause
// réduirait les lettres avec lui ; ici elles gardent une taille lisible et c'est la place autour qui cède.
template<class Hit>
void ecranAvertissement(FDrawCanvas& plein,float w,float h,const Etat& e,Hit hit){
    plein.Box(0,0,w,h,{.0028f,.0036f,.0075f,1});
    const auto& t=avertissement::kTextes[size_t(std::clamp(e.langueAvertissement,0,2))];
    const double largeur=w*plein.sx,hauteur=h*plein.sy;
    const bool relu=e.avertissement==avertissement::Relu;
    const FLinearColor accent=BaliseUI,doux(.60f,.70f,.80f,1);
    // Deux passes : mesurer, puis dessiner. L'échelle baisse jusqu'à ce que tout tienne.
    double u=std::clamp(std::min(largeur/960.,hauteur/620.),.62,1.55);
    for(int essai=0;essai<24;++essai,u*=.95){
        FDrawCanvas c(plein.ctx,largeur,hauteur,largeur/u,hauteur/u);c.solide=true;
        const float W=float(largeur/u),H=float(hauteur/u),marge=W<620?14.f:32.f,bord=W<620?18.f:38.f;
        const float pw=std::min(W-2*marge,760.f),lw=pw-2*bord;
        const bool colonne=!relu&&lw<430.f; // fenêtre étroite : un bouton par ligne
        const float bw=relu?std::min(lw,260.f):colonne?lw:(lw-16.f)*.5f,bh=46.f;
        const auto mettre=[&](float px,float py,bool montrer){
            const float x=px+bord;float y=py+(W<620?16.f:28.f);
            const auto para=[&](const char* s,float taille,FLinearColor couleur,bool gras,float apres){y+=paragrapheTrip(c,x,y,lw,s,taille,couleur,gras,montrer)+apres;};
            para("RICOCHEY TRIP",10,accent,true,3);
            para(t.titre,27,Ink,true,10);
            if(montrer)c.Line({{x,y},{x+lw,y}},RailUI,1.25f);
            y+=17;
            para(t.contenu,14.5f,Ink,false,10);
            para(t.crises,16.5f,Ink,true,11);
            para(t.medecin,14.5f,Ink,false,9);
            para(t.malaise,14.5f,Ink,false,22);
            if(relu){
                if(montrer)boutonUI(c,hit,px+(pw-bw)*.5f,y,bw,bh,t.retour,accent,15,Action::Avertissement,avertissement::Fermer,true);
                y+=bh;
            }else{
                const float x2=colonne?x:x+bw+16.f,y2=colonne?y+bh+10.f:y;
                if(montrer){
                    boutonUI(c,hit,x,y,bw,bh,t.jouer,e.confort?RailUI:accent,15,Action::Avertissement,avertissement::Jouer,!e.confort);
                    boutonUI(c,hit,x2,y2,bw,bh,t.confort,e.confort?accent:RailUI,15,Action::Avertissement,avertissement::JouerConfort,e.confort);
                }
                y=y2+bh+8.f;
                y+=paragrapheTrip(c,x2+4,y,bw-8,t.noteConfort,11.5f,doux,false,montrer);
            }
            return y+(W<620?14.f:26.f)-py;
        };
        const float ph=mettre(0,0,false);
        if(ph>H-12.f&&essai<23)continue;
        const float px=(W-pw)*.5f,py=std::max(4.f,(H-ph)*.5f);
        c.Verre(px,py,pw,ph,W<620?20.f:29.f,accent,false,.80f,.58f); // plus sombre que celui de la pause : rien ne brille ici
        mettre(px,py,true);
        return;
    }
}

template<class Hit>
void panneauTrip(FDrawCanvas& c,bool portrait,const Etat& e,float w,float h,int voyages,Hit hit){
    const bool pause=e.ecran==Ecran::Pause;
    const auto cadre=verreui::dialogue(portrait,pause);
    const float pw=cadre.w,ph=cadre.h,px=cadre.x,py=cadre.y;
    const FLinearColor accent=BaliseUI;
    c.Box(0,0,w,h,{0,0,.02f,pause?.32f:.40f});
    c.Verre(px,py,pw,ph,cadre.rayon,accent,false,.62f);
    c.Text(px+22,py+15,"RICOCHEY TRIP",10,accent,true);
    c.Text(px+22,py+36,pause?Str(T::Pause):traduction("Fin du voyage","Journey's end","Fin del viaje"),portrait?25:30,Ink,true);
    c.Line({{px+22,py+87},{px+pw-22,py+87}},RailUI,1.25f);
    // En haut à droite, petit : relire l'avertissement.
    if(pause)boutonUI(c,hit,px+pw-22-(portrait?128.f:122.f),py+44,portrait?128.f:122.f,27,traduction("Avertissement","Warning","Advertencia"),
                      RailUI,portrait?12:11,Action::Avertissement,avertissement::Ouvrir);
    const float by=py+ph-64,bw=(pw-56)*.5f;
    if(pause){
        const char* lignes[]{
            traduction("Souris : la vitre   ·   Clic : lancer   ·   Garder appuyé : avancer",
                       "Mouse: the glass   ·   Click: serve   ·   Hold: move forward",
                       "Ratón: el cristal   ·   Clic: sacar   ·   Mantener: avanzar"),
            traduction("Attrape un objet avec la vitre, puis renvoie la boule",
                       "Catch an object with the glass, then return the ball",
                       "Atrapa un objeto con el cristal y devuelve la bola"),
            traduction("1 : le Prisme   ·   2 : le Dub   ·   3 : l’Enfer",
                       "1: Prism   ·   2: Dub   ·   3: Hell",
                       "1: Prisma   ·   2: Dub   ·   3: Infierno"),
            traduction("R : recommencer   ·   Échap : reprendre","R: restart   ·   Esc: resume","R: reiniciar   ·   Esc: seguir"),
            // La définition de l'image du jeu (imagetrip::plafonner) : la ligne dit aussi où on en est.
            e.pleineDefinition?
                traduction("N : image allégée   ·   en ce moment : pleine définition","N: lighter image   ·   now: full resolution","N: imagen ligera   ·   ahora: resolución completa"):
                traduction("N : pleine définition   ·   en ce moment : image allégée","N: full resolution   ·   now: lighter image","N: resolución completa   ·   ahora: imagen ligera")};
        for(int i=0;i<5;++i)c.Text(px+22,py+99+i*22,lignes[i],portrait?10:13,i==1?Ink:EtiquetteUI);
        boutonUI(c,hit,px+22,by,bw,43,Str(T::Resume),accent,portrait?14:16,Action::Reprendre,0,true);
        boutonUI(c,hit,px+34+bw,by,bw,43,traduction("RECOMMENCER","RESTART","REINICIAR"),RailUI,portrait?12:14,Action::Rejouer);
        // Couleurs calmes, rien ne bouge. Le réglage est enregistré.
        boutonUI(c,hit,px+22,by-49,pw-44,39,e.confort?traduction("CONFORT : OUI","COMFORT: ON","CONFORT: SÍ"):traduction("CONFORT : NON","COMFORT: OFF","CONFORT: NO"),
                 e.confort?accent:RailUI,portrait?12:14,Action::Confort,e.confort,e.confort);
    }else{
        const auto compte=voyages==0?FString(traduction("Aucun voyage","No journey","Ningún viaje")):
            voyages==1?FString(traduction("1 voyage","1 journey","1 viaje")):
            FString::Printf(traduction("%d voyages","%d journeys","%d viajes"),voyages);
        c.Text(px+22,py+102,compte,portrait?18:21,Ink,true);
        perlesTrip(c,px+22,py+136,voyages,5.5f,17.f,portrait?18:28);
        boutonUI(c,hit,px+22,by,pw-44,43,traduction("RECOMMENCER   ·   R ou clic","RESTART   ·   R or click","REINICIAR   ·   R o clic"),
                 accent,portrait?13:15,Action::Rejouer,0,true);
    }
}

template<class Hit>
void dessinerTrip(FDrawCanvas& c,bool portrait,float w,float h,const Etat& etat,const Partie& jeu,Hit hit){
    const auto& e=trip::courant();
    if(etat.avertissement){ecranAvertissement(c,w,h,etat,hit);return;} // rien du jeu derrière
    if(e.penombre>.01f&&kVoilePenombre>0.f)c.Box(0,0,w,h,{0,0,.015f,kVoilePenombre*e.penombre});
    // Les voyages faits : une petite perle chacun, tout en bas de l'image. C'est le
    // seul signe à l'écran. Elles se taisent pendant l'ouverture et la fin.
    if(!trip::horsJeu(e)&&etat.ecran==Ecran::Jeu){
        const int n=std::min(e.voyages,portrait?12:20);
        const float pas=11.f,rayon=3.2f,cy=h-(portrait?24.f:13.f);
        for(int i=0;i<n;++i)DrawChromeOrb(c,w*.5f+(i-(n-1)*.5f)*pas,cy,rayon,true);
    }
    if(etat.ecran==Ecran::Jeu){
        const float bx=portrait?186.f:w-90.f,by=portrait?782.f:18.f;
        boutonPause(c,bx,by,68,27);
        hit(c.Rect(bx-6,by-6,80,39),Action::Pause,0);
    }else panneauTrip(c,portrait,etat,w,h,e.voyages,hit);
    (void)jeu;
}

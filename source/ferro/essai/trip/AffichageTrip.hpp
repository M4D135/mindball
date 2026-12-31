// Affichage de l'essai « Trip », inclus dans Menu.mm.
// Les huit étapes sont communes au jeu, à la pause et au bilan.

// Voile 2D de la pénombre. À zéro depuis l'assemblage : le couloir lui-même
// s'assombrit (Trip.metal lit trip::Uniformes.penombre) ; un voile en plus
// compterait l'ombre deux fois.
inline constexpr float kVoilePenombre=0.f;

inline void perlesTrip(FDrawCanvas& c,float x,float y,int voyages,float rayon,float pas,int parLigne){
    for(int i=0;i<std::min(voyages,parLigne*3);++i)
        DrawChromeOrb(c,x+rayon+(i%parLigne)*pas,y+rayon+(i/parLigne)*pas,rayon,true);
}

// Un paragraphe dans la largeur w, en unités du dessin. Rend sa hauteur ; ne dessine rien si montrer est faux.
#ifndef TRIP_TOILE_PORTABLE
inline float paragrapheTrip(FDrawCanvas& c,float x,float y,float w,const char* texte,float taille,FLinearColor couleur,bool gras,bool montrer,bool centre=false){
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
            CGContextTranslateCTM(c.ctx,x*c.sx+(centre?.5*(w*c.sx-CTLineGetTypographicBounds(l,nullptr,nullptr,nullptr)):0.),y*c.sy+n*ligne+corps*.98);CGContextScaleCTM(c.ctx,1,-1);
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
#endif

#include "Accueil.hpp"
#include "AffichageRencontre.hpp"
#include "AffichageCollection.hpp"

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
            para(TRIP_NOM_GRAND,10,accent,true,3);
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

// La sauvegarde compte les étapes terminées. On affiche celle en cours.
inline FString etapeTrip(const nuit::Nuit& n){
    const int numero=nuit::etape(n);
    return FString::Printf("%d/%d",numero,nuit::kHeures);
}

inline void lignePerles(FDrawCanvas& c,float x,float y,const nuit::Nuit& n,float rayon,float pas){
    const auto arc=[&](float cx,float part,const FLinearColor& t,float trait){const int k=std::max(2,int(26*part)+1);const auto ici=[&](int i){const float a=-1.5707963f+6.2831853f*part*float(i)/float(k-1);return FVector2D{cx+rayon*std::cos(a),y+rayon*std::sin(a)};};for(int i=1;i<k;++i)c.Line({ici(i-1),ici(i)},t,trait);};
    for(int i=0;i<nuit::kHeures;++i){const float cx=x+float(i)*pas;
        if(i<n.heures||n.aube)DrawChromeOrb(c,cx,y,rayon,true);
        else{arc(cx,1.f,{Ink.R,Ink.G,Ink.B,.34f},1.1f);if(i==n.heures&&n.avance>.02f)arc(cx,std::min(1.f,n.avance),{BaliseUI.R,BaliseUI.G,BaliseUI.B,.95f},2.f);}}
}

template<class Hit>
void panneauTrip(FDrawCanvas& c,bool portrait,const Etat& e,float w,float h,const jeutrip::Aventure& a,Hit hit){
    const auto& n=a.laNuit;
    const bool pause=e.ecran==Ecran::Pause;
    const bool jour=!pause&&trip::courant().matin&&!portrait;
    const auto cadre=verreui::dialogue(portrait,pause,!pause,jour);
    const float pw=cadre.w,ph=cadre.h,px=cadre.x,py=cadre.y;
    const FLinearColor accent=BaliseUI;
    c.Box(0,0,w,h,{0,0,.02f,pause?.32f:jour?.12f:.40f});
    c.Verre(px,py,pw,ph,cadre.rayon,accent,false,.62f);
    c.Text(px+22,py+15,pause?etapeTrip(n):FString(TRIP_NOM_GRAND),10,accent,true);
    c.Text(px+22,py+36,pause?Str(T::Pause):n.aube?traduction("Victoire","Victory","Victoria"):traduction("Fin","Game over","Fin"),portrait?25:30,Ink,true);
    c.Line({{px+22,py+87},{px+pw-22,py+87}},RailUI,1.25f);
    // En haut à droite, petit : relire l'avertissement.
    if(pause)boutonUI(c,hit,px+pw-22-(portrait?128.f:122.f),py+44,portrait?128.f:122.f,27,traduction("Avertissement","Warning","Advertencia"),
                      RailUI,portrait?12:11,Action::Avertissement,avertissement::Ouvrir);
    // Le carnet : ce qu'il a déjà trouvé.
    {const float L=portrait?92.f:104.f,x=px+pw-22-L-(pause?(portrait?134.f:130.f):0.f);
     boutonUI(c,hit,x,py+44,L,27,traduction("Carnet","Notebook","Cuaderno"),RailUI,portrait?12:11,Action::Avertissement,avertissement::OuvrirCarnet);}
    const float by=py+ph-64,bw=(pw-56)*.5f;
    if(pause){
        const char* lignes[]{
            traduction("Raquette   ·   souris, flèches ou stick","Paddle   ·   mouse, arrows or stick","Pala   ·   ratón, flechas o palanca"),
            traduction("Clic ou Espace pour lancer, maintenir pour accélérer",
                       "Click or press Space to launch, hold to speed up",
                       "Clic o espacio para lanzar, mantén pulsado para acelerar"),
            traduction("1, 2 ou 3    ·    Faire apparaître un objet",
                       "1, 2 or 3    ·    Make an item appear",
                       "1, 2 o 3    ·    Hacer aparecer un objeto"),
            traduction("R  Recommencer    ·    Échap  Reprendre","R  Restart    ·    Esc  Resume","R  Reiniciar    ·    Esc  Reanudar"),
            e.pleineDefinition?
                traduction("N  Réduire la résolution","N  Lower resolution","N  Reducir la resolución"):
                traduction("N  Pleine résolution","N  Full resolution","N  Resolución completa")};
        for(int i=0;i<4;++i)c.Text(px+22,py+95+i*19,lignes[i],portrait?10:12,i<2?Ink:EtiquetteUI);
        boutonUI(c,hit,px+22,by-87,bw,30,"Options",RailUI,12,Action::Options);
        boutonUI(c,hit,px+34+bw,by-87,bw,30,"Menu",RailUI,12,Action::Menu);
        boutonUI(c,hit,px+22,by,bw,43,Str(T::Resume),accent,portrait?14:16,Action::Reprendre,0,true);
        boutonUI(c,hit,px+34+bw,by,bw,43,traduction("RECOMMENCER","RESTART","REINICIAR"),RailUI,portrait?12:14,Action::Rejouer);
        // Couleurs calmes, rien ne bouge. Le réglage est enregistré.
        boutonUI(c,hit,px+22,by-49,pw-44,39,e.confort?traduction("CONFORT : OUI","COMFORT: ON","CONFORT: SÍ"):traduction("CONFORT : NON","COMFORT: OFF","CONFORT: NO"),
                 e.confort?accent:RailUI,portrait?12:14,Action::Confort,e.confort,e.confort);
    }else{
        const auto& l=jeutrip::livre();
        const int avance=nuit::minutes(n),k=nuit::nombreCarnet(l);
        const float g=portrait?13.f:15.f;
        const FLinearColor doux{.74f,.82f,.90f,1};
        c.Text(px+22,py+97,etapeTrip(n),portrait?18:21,Ink,true);
        lignePerles(c,px+30,py+136,n,portrait?5.f:6.f,portrait?22.f:26.f);
        if(n.aube)c.Text(px+22,py+158,FString::Printf(traduction("Victoires  %d","Wins  %d","Victorias  %d"),l.nuits),g,accent,true);
        else if(avance>a.recordAvant&&avance>0)c.Text(px+22,py+158,traduction("Nouveau record","New record","Nuevo récord"),g,accent,true);
        else if(a.recordAvant>=0)c.Text(px+22,py+158,FString::Printf(traduction("Record  %d/%d","Best  %d/%d","Récord  %d/%d"),
            std::min(nuit::kHeures,1+a.recordAvant/60),nuit::kHeures),g,doux,true);
        c.Text(px+22,py+181,FString::Printf(traduction("Lieux  %d/11","Places  %d/11","Lugares  %d/11"),nuit::nombreDecouverts(l)),g,doux,false);
        c.Text(px+22,py+204,a.neufs>0?FString::Printf(traduction("Carnet  %d/%d  (+%d)","Notebook  %d/%d  (+%d)","Cuaderno  %d/%d  (+%d)"),k,nuit::kCarnet,a.neufs):
            FString::Printf(traduction("Carnet  %d/%d","Notebook  %d/%d","Cuaderno  %d/%d"),k,nuit::kCarnet),g,a.neufs>0?accent:doux,a.neufs>0);
        boutonUI(c,hit,px+22,by,bw+20,43,traduction("REJOUER   ·   R","PLAY AGAIN   ·   R","VOLVER A JUGAR   ·   R"),
                 accent,portrait?13:15,Action::Rejouer,0,true);
        boutonUI(c,hit,px+bw+54,by,bw-20,43,"Menu",RailUI,13,Action::Menu);
    }
}

template<class Hit>
void dessinerTrip(FDrawCanvas& c,bool portrait,float w,float h,const Etat& etat,const Partie& jeu,Hit hit){
    const auto& e=trip::courant();
    if(etat.avertissement==avertissement::Carnet){ecranCarnet(c,portrait,w,h,hit);return;}
    if(etat.avertissement){ecranAvertissement(c,w,h,etat,hit);return;} // rien du jeu derrière
    if(etat.ecran==Ecran::Titre||etat.ecran==Ecran::Options){accueilTrip(c,portrait,w,h,etat,hit);return;}
    if(etat.demoTrip){
        c.capsule(18,18,portrait?242:264,29,{.003f,.006f,.025f,.85f});
        c.Centered(18,18,portrait?242:264,29,traduction("DÉMO    ·    Appuyer pour quitter","DEMO    ·    Press to exit","DEMO    ·    Pulsa para salir"),12,BaliseUI,true);
    }
    if(e.penombre>.01f&&kVoilePenombre>0.f)c.Box(0,0,w,h,{0,0,.015f,kVoilePenombre*e.penombre});
    if(!trip::horsJeu(e)&&etat.ecran==Ecran::Jeu){
        const auto& a=jeu.jeuTrip().aventure;
        const auto& n=a.laNuit;
        const float pas=etat.grandHUD?21.f:portrait?15.f:17.f,cy=h-(portrait?22.f:16.f),x=w*.5f-3.5f*pas;
        lignePerles(c,x,cy,n,etat.grandHUD?6.f:4.f,pas);
        for(int i=0;i<n.souffles;++i)c.capsule(x+8.2f*pas+i*8.f,cy-5.f,4.f,10.f,{BaliseUI.R,BaliseUI.G,BaliseUI.B,.92f});
        if(!etat.demoTrip){
            // Les perles comptent les étapes. Ici on suit le trajet jusqu'au gardien.
            const float largeur=etat.grandHUD?132.f:108.f;
            const auto legende=FString::Printf(traduction("ÉTAPE %d/%d","STAGE %d/%d","ETAPA %d/%d"),nuit::etape(n),nuit::kHeures);
            const auto ton=a.boss.active()&&a.boss.duel?FLinearColor{1.f,.72f,.38f,1.f}:BaliseUI;
            c.capsule(18,18,largeur,34,{.008f,.018f,.05f,.89f});
            c.Centered(18,19,largeur,22,legende,etat.grandHUD?14:12,ton,true);
            c.capsule(35,42,largeur-34,3,{1.f,1.f,1.f,.20f});
            const float trajet=a.boss.active()&&a.boss.duel?1.f:std::clamp(n.avance,0.f,1.f);
            if(trajet>0)c.capsule(35,42,std::max(3.f,(largeur-34)*trajet),3,ton);
        }
    }
    if(etat.ecran==Ecran::Jeu&&!etat.demoTrip){
        const float bx=portrait?186.f:w-90.f,by=portrait?782.f:18.f;
        boutonPause(c,bx,by,68,27);
        hit(c.Rect(bx-6,by-6,80,39),Action::Pause,0);
    }else if(etat.ecran!=Ecran::Jeu)panneauTrip(c,portrait,etat,w,h,jeu.jeuTrip().aventure,hit);
    if(etat.ecran==Ecran::Jeu)dessinerAventure(c,portrait,w,h,jeu);
}

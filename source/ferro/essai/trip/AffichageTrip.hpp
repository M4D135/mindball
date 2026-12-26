// Affichage de l'essai « Trip », inclus dans Menu.mm.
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

// La nuit en huit perles : une par heure finie, un cercle pour celles qui restent, un arc pour celle qui passe.
inline void lignePerles(FDrawCanvas& c,float x,float y,const nuit::Nuit& n,float rayon,float pas){
    const auto arc=[&](float cx,float part,const FLinearColor& t,float trait){const int k=std::max(2,int(26*part)+1);const auto ici=[&](int i){const float a=-1.5707963f+6.2831853f*part*float(i)/float(k-1);return FVector2D{cx+rayon*std::cos(a),y+rayon*std::sin(a)};};for(int i=1;i<k;++i)c.Line({ici(i-1),ici(i)},t,trait);};
    for(int i=0;i<nuit::kHeures;++i){const float cx=x+float(i)*pas;
        if(i<n.heures||n.aube)DrawChromeOrb(c,cx,y,rayon,true);
        else{arc(cx,1.f,{Ink.R,Ink.G,Ink.B,.34f},1.1f);if(i==n.heures&&n.avance>.02f)arc(cx,std::min(1.f,n.avance),{BaliseUI.R,BaliseUI.G,BaliseUI.B,.95f},2.f);}}
}

template<class Hit>
void panneauTrip(FDrawCanvas& c,bool portrait,const Etat& e,float w,float h,const jeutrip::Aventure& a,Hit hit){
    const auto& n=a.laNuit;const auto langue=nuit::Langue(traduction("0","1","2")[0]-'0');
    const bool pause=e.ecran==Ecran::Pause;
    const bool jour=!pause&&trip::courant().matin&&!portrait;
    const auto cadre=verreui::dialogue(portrait,pause,!pause,jour);
    const float pw=cadre.w,ph=cadre.h,px=cadre.x,py=cadre.y;
    const FLinearColor accent=BaliseUI;
    c.Box(0,0,w,h,{0,0,.02f,pause?.32f:jour?.12f:.40f});
    c.Verre(px,py,pw,ph,cadre.rayon,accent,false,.62f);
    c.Text(px+22,py+15,TRIP_NOM_GRAND,10,accent,true);
    c.Text(px+22,py+36,pause?Str(T::Pause):n.aube?traduction("L'aube","Dawn","El alba"):traduction("Il retombe","He comes down","El bajón"),portrait?25:30,Ink,true);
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
            traduction("Souris : la vitre   ·   Clic : lancer   ·   Garder appuyé : foncer",
                       "Mouse: the glass   ·   Click: serve   ·   Hold: rush",
                       "Ratón: el cristal   ·   Clic: sacar   ·   Mantener pulsado: acelerar"),
            traduction("Attrape un objet avec la vitre, puis renvoie la boule",
                       "Catch an object with the glass, then return the ball",
                       "Atrapa un objeto con el cristal y devuelve la bola"),
            traduction("1 : le Prisme   ·   2 : le Dub   ·   3 : l’Enfer",
                       "1: Prism   ·   2: Dub   ·   3: Hell",
                       "1: Prisma   ·   2: Dub   ·   3: Infierno"),
            traduction("R : recommencer   ·   Échap : reprendre","R: restart   ·   Esc: resume","R: reiniciar   ·   Esc: seguir"),
            // La définition de l'image du jeu (imagetrip::plafonner) : la ligne dit aussi où on en est.
            e.pleineDefinition?
                traduction("N : image allégée   ·   en ce moment : pleine définition","N: lower detail   ·   now: full resolution","N: menos detalle   ·   ahora: resolución completa"):
                traduction("N : pleine définition   ·   en ce moment : image allégée","N: full resolution   ·   now: lower detail","N: resolución completa   ·   ahora: menos detalle")};
        for(int i=0;i<5;++i)c.Text(px+22,py+99+i*22,lignes[i],portrait?10:13,i==1?Ink:EtiquetteUI);
        boutonUI(c,hit,px+22,by,bw,43,Str(T::Resume),accent,portrait?14:16,Action::Reprendre,0,true);
        boutonUI(c,hit,px+34+bw,by,bw,43,traduction("RECOMMENCER","RESTART","REINICIAR"),RailUI,portrait?12:14,Action::Rejouer);
        // Couleurs calmes, rien ne bouge. Le réglage est enregistré.
        boutonUI(c,hit,px+22,by-49,pw-44,39,e.confort?traduction("CONFORT : OUI","COMFORT: ON","CONFORT: SÍ"):traduction("CONFORT : NON","COMFORT: OFF","CONFORT: NO"),
                 e.confort?accent:RailUI,portrait?12:14,Action::Confort,e.confort,e.confort);
    }else{
        const auto& l=jeutrip::livre();const int m=nuit::minutes(n);const float g=portrait?13.f:15.f;const FLinearColor doux{.74f,.82f,.90f,1};
        const auto heure=nuit::heure(m,langue);
        c.Text(px+22,py+97,n.aube?FString(traduction("Toute la nuit, de 22 h à 6 h","All night, 10 PM to 6 AM","Toda la noche, de 22 a 6")):FString::Printf(traduction("Il était %s","It was %s",m>=180&&m<240?"Era la %s":"Eran las %s"),heure.c_str()),portrait?18:21,Ink,true);
        lignePerles(c,px+30,py+136,n,portrait?5.f:6.f,portrait?22.f:26.f);
        const bool record=m>a.recordAvant&&(a.recordAvant>=0||m>0);float y=py+158;
        if(n.aube||record)c.Text(px+22,y,n.aube?l.nuits<=1?traduction("Ta première nuit entière","Your first full night","Tu primera noche entera"):FString::Printf(traduction("%d nuits entières","%d full nights","%d noches enteras"),l.nuits):traduction("Ton nouveau record","Your new record","Tu nuevo récord"),g,accent,true);
        else if(a.recordAvant>m)c.Text(px+22,y,FString::Printf(traduction("Ton record : %s","Your record: %s","Tu récord: %s"),nuit::heure(a.recordAvant,langue).c_str()),g,doux,true);
        y+=portrait?20:23;const int vus=nuit::nombreDecouverts(l),reste=11-vus;
        c.Text(px+22,y,n.aube?FString(traduction("La prochaine nuit sera plus dure","The next night will be harder","La próxima noche será más dura")):reste>0?FString::Printf(reste==1?traduction("Il reste un lieu que tu n'as jamais vu","One place you have never seen","Queda un lugar que nunca has visto"):
            traduction("Il reste %d lieux que tu n'as jamais vus","%d places you have never seen","Quedan %d lugares que nunca has visto"),reste):FString(traduction("Tu as vu les onze lieux","You have seen all eleven places","Has visto los once lugares")),g,doux,false);
        const int k=nuit::nombreCarnet(l);
        c.Text(px+22,y+(portrait?20:23),a.neufs>0?FString::Printf(traduction("Carnet : %d sur %d   ·   +%d cette nuit","Notebook: %d of %d   ·   +%d tonight","Cuaderno: %d de %d   ·   +%d esta noche"),k,nuit::kCarnet,a.neufs):
            FString::Printf(traduction("Carnet : %d sur %d","Notebook: %d of %d","Cuaderno: %d de %d"),k,nuit::kCarnet),g,a.neufs>0?accent:doux,a.neufs>0);
        boutonUI(c,hit,px+22,by,pw-44,43,traduction("NOUVELLE NUIT   ·   R ou clic","NEW NIGHT   ·   R or click","NUEVA NOCHE   ·   R o clic"),
                 accent,portrait?13:15,Action::Rejouer,0,true);
    }
}

template<class Hit>
void dessinerTrip(FDrawCanvas& c,bool portrait,float w,float h,const Etat& etat,const Partie& jeu,Hit hit){
    const auto& e=trip::courant();
    if(etat.avertissement==avertissement::Carnet){ecranCarnet(c,portrait,w,h,hit);return;}
    if(etat.avertissement){ecranAvertissement(c,w,h,etat,hit);return;} // rien du jeu derrière
    if(e.penombre>.01f&&kVoilePenombre>0.f)c.Box(0,0,w,h,{0,0,.015f,kVoilePenombre*e.penombre});
    // Les voyages faits : une petite perle chacun, tout en bas de l'image. C'est le
    // seul signe à l'écran. Elles se taisent pendant l'ouverture et la fin.
    if(!trip::horsJeu(e)&&etat.ecran==Ecran::Jeu){
        const auto& n=jeu.jeuTrip().aventure.laNuit;const float pas=portrait?15.f:17.f,cy=h-(portrait?22.f:16.f),x=w*.5f-3.5f*pas;
        lignePerles(c,x,cy,n,4.f,pas);
        const auto langue=nuit::Langue(traduction("0","1","2")[0]-'0');const auto s=nuit::heure(nuit::minutes(n)/10*10,langue);
        c.Centered(1,cy-22,w,14,s.c_str(),11,{0,0,.03f,.5f},true);c.Centered(0,cy-23,w,14,s.c_str(),11,{Ink.R,Ink.G,Ink.B,.88f},true);
        for(int i=0;i<n.souffles;++i)c.capsule(x+8.2f*pas+i*8.f,cy-5.f,4.f,10.f,{BaliseUI.R,BaliseUI.G,BaliseUI.B,.92f}); // les souffles qui restent
    }
    if(etat.ecran==Ecran::Jeu){
        const float bx=portrait?186.f:w-90.f,by=portrait?782.f:18.f;
        boutonPause(c,bx,by,68,27);
        hit(c.Rect(bx-6,by-6,80,39),Action::Pause,0);
    }else panneauTrip(c,portrait,etat,w,h,jeu.jeuTrip().aventure,hit);
    if(etat.ecran==Ecran::Jeu)dessinerAventure(c,portrait,w,h,jeu);
}

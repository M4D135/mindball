// Signature de BITUME. Les deux toiles sont en BGRA prémultiplié.
// Le disque garde son diamètre physique même sur un écran très allongé.
extern "C" bool trip_avatar(std::uint8_t*,std::size_t,std::uint32_t,std::uint32_t,double,double,double);

inline void signerTitre(FDrawCanvas& c,double largeur,double hauteur){
    const double diametre=24.*c.k;
    const double centreY=hauteur*c.sy-27.*c.k;
    // Même marge basse et droite. Réserver la largeur du pseudo à côté de l'avatar.
    const double x=largeur*c.sx-(15.+54.+7.)*c.k-diametre, y=centreY-diametre*.5;
#ifdef TRIP_TOILE_PORTABLE
    const double e=c.ctx.dpi;
    trip_avatar(c.ctx.pixels.data(),c.ctx.pixels.size(),c.ctx.w,c.ctx.h,x*e,y*e,diametre*e);
#else
    const double e=CGContextGetCTM(c.ctx).a;
    const auto w=CGBitmapContextGetWidth(c.ctx),h=CGBitmapContextGetHeight(c.ctx);
    if(CGBitmapContextGetBytesPerRow(c.ctx)==w*4 && CGBitmapContextGetBitsPerPixel(c.ctx)==32)
        trip_avatar(static_cast<std::uint8_t*>(CGBitmapContextGetData(c.ctx)),w*h*4,w,h,x*e,y*e,diametre*e);
#endif
    // Couleur papier de la signature (#f2ecdf en sRGB).
    c.Text((x+diametre+7.*c.k)/c.sx,(centreY-9.6*c.k)/c.sy,"m4d135",13,{.888f,.839f,.738f,1},true);
}


// Décor orbital tracé à la définition de la fenêtre. Un seul dessin pour
// Metal et Direct3D, y compris les rectangles actifs et les traductions.
template<class Hit>
void accueilTrip(FDrawCanvas& c,bool portrait,float w,float h,const Etat& e,Hit hit){
    const FLinearColor ciel{.002f,.004f,.016f,1},menthe{.20f,.98f,.85f,1},
        blanc{.91f,.96f,1.f,1};
    const bool titre=e.ecran==Ecran::Titre;
    if(titre){
        // Le fond animé et le mot MINDBALL sont usinés par Composition.metal.
        const float l=portrait?54.f:74.f,t=portrait?606.f:236.f;
        const float large=portrait?332.f:312.f;
        const float pas=portrait?62.f:39.f;
        signerTitre(c,w,h);
        const auto choix=[&](int i,const char* libelle,Action action){
            const float y=t+i*pas,ep=portrait?46.f:32.f;
            const auto encre=i?blanc:ciel;
            if(!i){
                for(int j=0;j<int(ep);++j)c.Box(l-6.f+.24f*(ep-j),y+j,large,1.05f,menthe);
            }else{
                c.Line({{l+2,y+ep},{l+large-12,y+ep}},{.21f,.36f,.56f,.48f},.6f);
            }
            c.Text(l+21,y+(portrait?10.f:7.f),libelle,portrait?18:14,encre,true);
            const float x=l+large-26.f,b=y+.5f*ep;
            c.Line({{x-5,b-4},{x,b},{x-5,b+4}},i?menthe:ciel,2);
            hit(c.Rect(l-6,y,large+8,ep),action,0);
        };
        choix(0,traduction("JOUER","PLAY","JUGAR"),Action::Jouer);
        choix(1,traduction("DÉMO","DEMO","DEMO"),Action::Demonstration);
        choix(2,traduction("OPTIONS","OPTIONS","OPCIONES"),Action::Options);
        choix(3,traduction("QUITTER","QUIT","SALIR"),Action::Quitter);
        return;
    }
    c.Box(0,0,w,h,ciel);
    const float l=portrait?22:142,largeur=w-2*l,top=portrait?95:30,pas=portrait?83:43;
    c.Text(l,top,traduction("Options","Options","Opciones"),27,blanc,true);
    auto bouton=[&](float a,float b,float largeur,const char* mot,Action action,int valeur,bool actif){
        const auto fond=actif?menthe:FLinearColor{.022f,.04f,.092f,1};
        c.capsule(a,b,largeur,32,fond);
        c.Centered(a+3,b,largeur-6,32,mot,13,actif?ciel:blanc,true);
        hit(c.Rect(a,b,largeur,32),action,valeur);
    };
    const char* groupes[]{traduction("Jeu","Game","Juego"),traduction("Image","Display","Imagen"),"Audio"};
    for(int i=0;i<3;++i)bouton(l+i*(largeur+8)/3,top+50,(largeur-16)/3,groupes[i],Action::Onglet,i,i==e.onglet);
    int ligne=0;
    auto reglage=[&](const char* nom,const char* valeur,Action action,int bas,int haut){
        const float b=top+(portrait?126:104)+pas*ligne++,a=l+largeur-(portrait?176:246);
        c.Text(l+2,b+7,nom,portrait?13:14,blanc,true);
        if(bas!=haut){
            bouton(a,b,32,"-",action,bas,false);
            bouton(l+largeur-32,b,32,"+",action,haut,false);
        }
        bouton(a+38,b,largeur+l-a-76,valeur,action,haut,bas==haut&&haut==0);
    };
    auto oui=[&](const char* nom,Action action,bool v){
        reglage(nom,v?traduction("Oui","On","Sí"):traduction("Non","Off","No"),action,!v,!v);
    };
    auto jauge=[&](const char* nom,Action action,int v,int mini,int maxi){
        char txt[24];std::snprintf(txt,sizeof(txt),"%d %%",v);
        reglage(nom,txt,action,std::max(mini,v-10),std::min(maxi,v+10));
    };
    if(e.onglet==0){
        const char* langues[]{"Français","English","Español"};
        reglage(traduction("Langue","Language","Idioma"),langues[std::clamp(e.langue,0,2)],Action::Langue,(e.langue+2)%3,(e.langue+1)%3);
        const char* niveaux[]{traduction("Détente","Relaxed","Suave"),"Normal",traduction("Expert","Expert","Experto")};
        reglage(traduction("Difficulté","Difficulty","Dificultad"),niveaux[std::clamp(e.difficulte,0,2)],Action::Difficulte,(e.difficulte+2)%3,(e.difficulte+1)%3);
        jauge(traduction("Sensibilité","Sensitivity","Sensibilidad"),Action::Sensibilite,e.sensibilite,50,200);
        oui(traduction("Croisière rapide","Fast cruise","Crucero rápido"),Action::CroisiereRapide,e.croisiereRapide);
        oui(traduction("Démo automatique","Auto demo","Demo automática"),Action::AutoDemo,e.autoDemo);
    }else if(e.onglet==1){
        oui(traduction("Plein écran","Fullscreen","Pantalla completa"),Action::PleinEcran,e.pleinEcran);
        oui(traduction("Pleine définition","Full resolution","Resolución nativa"),Action::Definition,e.pleineDefinition);
        oui(traduction("Confort","Comfort","Confort"),Action::Confort,e.confort);
        oui(traduction("Palette alternative","Alternate colors","Paleta alternativa"),Action::Palette,e.palette);
        oui(traduction("Grands indicateurs","Large HUD","HUD grande"),Action::GrandHUD,e.grandHUD);
    }else{
        oui(traduction("Effets sonores","Sound effects","Efectos de sonido"),Action::SonActif,e.sonActif);
        jauge(traduction("Volume des effets","Effects level","Nivel de efectos"),Action::Effets,e.effets,0,100);
        oui(traduction("Musique","Music","Música"),Action::MusiqueActive,e.musiqueActive);
        jauge(traduction("Volume musical","Music level","Nivel de música"),Action::Musique,e.musique,0,100);
    }
    bouton(l,h-(portrait?132:63),portrait?180:146,traduction("Retour","Back","Volver"),Action::Retour,0,false);
}

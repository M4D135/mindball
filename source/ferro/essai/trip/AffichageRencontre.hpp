// Ce que l'écran dit des gardiens et de ce qu'on ramasse. Inclus dans Menu.mm après AffichageTrip.hpp, dont il prend paragrapheTrip.
// La jauge de la rencontre en haut, les trouvailles et les éclats en bas à gauche.
inline FLinearColor teinteTrip(float r,float v,float b,float a){return {r,v,b,a};}
inline void dessinerAventure(FDrawCanvas& c,bool portrait,float w,float h,const Partie& jeu){
    using jeutrip::Aventure;using R=rencontre::Rencontre;
    const auto& a=jeu.jeuTrip().aventure;const auto& e=trip::courant();
    if(trip::horsJeu(e))return;
    const auto mot=[](const char* const* n){return traduction(n[0],n[1],n[2]);};
    const auto nomButin=[&](int i){
        if(e.genre==trip::Genre::Enfer){
            if(i==bonus::Disco)return traduction("BRAISES","EMBERS","BRASAS");
            if(i==bonus::ArcEnCiel)return traduction("SILLAGE","WAKE","ESTELA");
        }
        return mot(bonus::kFichesLoots[i].nom.nom);
    };
    const auto fondu=[](float age,float monte,float tient,float tombe){return std::clamp(age/monte,0.f,1.f)*std::clamp((monte+tient+tombe-age)/tombe,0.f,1.f);};
    const FLinearColor accent=BaliseUI;
    const auto lisible=[&](float y,float haut,const char* s,float corps,const FLinearColor& t,bool gras){c.Centered(1.4f,y+1.4f,w,haut,s,corps,{0,0,.03f,.55f*t.A},gras);c.Centered(0,y,w,haut,s,corps,t,gras);};
    const float travers=float(c.sy/c.sx); // le dessin est étiré à la fenêtre : ce qui se compte en cm du couloir s'y corrige en travers
    const auto& b=a.boss;
    if(b.active()&&b.fiche&&b.phase!=R::Arrive){
        const float k=b.phase==R::Joue?std::min(1.f,b.depuis/.4f):std::max(0.f,1.f-b.depuis/.8f),y=portrait?74.f:20.f,L=portrait?200.f:270.f,x=(w-L)*.5f;
        if(b.duel){
            // Le score lit les mêmes compteurs que les collisions du fond et les ratés.
            const auto& fond=b.cibles[rencontre::kCibles-2];
            const int pour=std::max(0,fond.toutes-fond.vies),contre=b.blessures;
            const int but=std::max(1,fond.toutes),limite=but+b.aide;
            const float milieu=w*.5f;
            const auto bleu=FLinearColor{.28f,.95f,1.f,k};
            const auto orage=FLinearColor{1.f,.53f,.21f,k};
            c.capsule(milieu-111,y,222,34,{.008f,.018f,.05f,.89f*k});
            c.Centered(milieu-102,y,53,33,traduction("TOI","YOU","TÚ"),12,bleu,true);
            c.Centered(milieu+49,y,53,33,traduction("RIVAL","RIVAL","RIVAL"),12,orage,true);
            c.Centered(milieu-43,y-1,36,32,FString::Printf("%d",pour),21,bleu,true);
            c.Centered(milieu+7,y-1,36,32,FString::Printf("%d",contre),21,orage,true);
            c.capsule(milieu-1,y+10,2,14,{.6f,.68f,.84f,k*.62f});
            const auto repere=[&](float origine,int score,int total,FLinearColor ton){
                const float pas=45.f/std::max(total,1);
                for(int i=0;i<total;++i){
                    ton.A=k*(i<score?1.f:.25f);
                    c.capsule(origine+pas*i,y+26,std::max(2.f,pas-2.f),2.6f,ton);
                }
            };
            repere(milieu-98,pour,but,bleu);
            repere(milieu+53,contre,limite,orage);
        }else{
            const float part=b.fiche->but>0?std::clamp(float(b.points)/float(b.fiche->but),0.f,1.f):b.vie();
            c.capsule(x-2,y+19,L+4,11,{0,0,.02f,.55f*k});
            if(part>.004f)c.capsule(x,y+21,std::max(7.f,L*part),7,{accent.R,accent.G,accent.B,.95f*k});
            const int reste=std::max(0,b.fiche->blessures+b.aide-b.blessures); // les coups qu'il peut encore prendre
            if(b.fiche->blessures<9&&k>.5f)for(int i=0;i<reste;++i)DrawChromeOrb(c,x+L+16+i*13.f,y+24.5f,4.6f,true);
            if(b.phase==R::Joue&&b.reste<10.f)c.Centered(0,y+32,w,18,FString::Printf("%d",int(std::ceil(b.reste))),portrait?12:13,{Ink.R,Ink.G,Ink.B,.85f},true);
        }
    }
    // La spécialité accompagne le premier service, sans masquer l'arrivée.
    if(b.duel&&b.phase==R::Joue&&b.depuis<1.6f){
        const char* conseil="";
        switch(b.quoi){
            case 0: conseil=traduction("GARDE LARGE","WIDE GUARD","DEFENSA AMPLIA");break;
            case 1: conseil=traduction("RYTHME ALTERNÉ","CHANGING TEMPO","RITMO ALTERNO");break;
            case 2: conseil=traduction("BONDS LATÉRAUX","SIDE LEAPS","SALTOS LATERALES");break;
            case 3: conseil=traduction("TIRS EN COIN","CORNER SHOTS","TIROS A LA ESQUINA");break;
            case 4: conseil=traduction("RETOURS EN ZIGZAG","ZIGZAG RETURNS","TIROS EN ZIGZAG");break;
            case 5: conseil=traduction("GARDE LENTE","SLOW GUARD","DEFENSA LENTA");break;
            case 6: conseil=traduction("FEINTES CROISÉES","CROSSCOURT FEINTS","FINTAS CRUZADAS");break;
            case 7: conseil=traduction("DÉTENTE TARDIVE","LATE LUNGE","SALTO TARDÍO");break;
            case 8: conseil=traduction("TIRS À CONTRE-PIED","WRONG-FOOT SHOTS","A CONTRAPIÉ");break;
            case 9: conseil=traduction("DÉFENSE CENTRALE","CENTRE DEFENCE","DEFENSA CENTRAL");break;
            case 11: conseil=traduction("UN AXE À LA FOIS","ONE AXIS AT A TIME","UN EJE A LA VEZ");break;
            case 18: conseil=traduction("ANGLES IMPRÉVISIBLES","WILD ANGLES","ÁNGULOS IMPREVISIBLES");break;
        }
        const float k=fondu(b.depuis,.12f,1.08f,.40f);
        lisible(h*.77f,22,conseil,portrait?12:15,{.93f,.97f,1.f,k},true);
    }
    // Deux charmes : un seul se garde.
    if(a.choix>=0.f&&a.offre[0]>=0){
        const float k=std::clamp((a.choix-.7f)/.45f,0.f,1.f),L=portrait?150.f:216.f;
        c.Centered(0,h*(portrait?.20f:.16f),w,30,traduction("CHOISIS UN CHARME","CHOOSE A CHARM","ELIGE UN AMULETO"),portrait?13:19,{Ink.R,Ink.G,Ink.B,k},true);
        const float ecart=std::min(.5f*h*travers*jeutrip::kCoteCharme*1.965f/(511.f+jeutrip::kAttenteCharme)*(portrait?.62f:1.f),.5f*(w-L)-8.f);
        for(int i=0;i<2;++i){
            const auto& n=bonus::kNomsCharmes[a.offre[size_t(i)]];const float cx=w*.5f+(i?ecart:-ecart),y=h*.5f+(portrait?70.f:104.f);
            c.Verre(cx-L*.5f,y,L,62,16,accent,false,.70f,k);
            if(k>.02f){c.Centered(cx-L*.5f,y+7,L,20,mot(n.nom),portrait?12:15,{Ink.R,Ink.G,Ink.B,k},true);
                paragrapheTrip(c,cx-L*.5f+12,y+30,L-24,mot(n.effet),portrait?9.5f:11.f,{.74f,.82f,.90f,k},false,true,true);}
        }
    }
    // Pendant le vol, laisser le choix à l'écran sans les compteurs d'aventure.
    if(e.phase==trip::Phase::Envol)return;
    // Un renvoi plein cœur : un cercle s'ouvre là où la boule est partie, et la suite se compte.
    if(a.coeur.age<jeutrip::kCoeur){
        const float u=a.coeur.age/jeutrip::kCoeur,cm=.5f*h*1.965f/511.f*(portrait?.62f:1.f),cx=w*.5f+a.coeur.x*cm*travers,cy=h*.5f+a.coeur.y*cm;
        const bool feu=a.coeur.rang%5==0;const FLinearColor t=feu?FLinearColor{1.f,.74f,.30f,1.f}:FLinearColor{.86f,.97f,1.f,1.f};
        for(int j=0;j<(feu?2:1);++j){
            const float v=std::clamp(u*1.25f-.22f*float(j),0.f,1.f),R=float(cm*c.sy/c.k)*(46.f+(feu?120.f:66.f)*(1.f-(1.f-v)*(1.f-v))),k=1.f-v*v;
            // Un halo large et pâle, un trait fin dedans : un cercle vif qui s'ouvre ferait un éclair partout où il passe, et rien ne le retient ici.
            if(k>.02f){c.Circle(cx,cy,R,40,{t.R,t.G,t.B,(j?.05f:.10f)*k},j?6.f:11.f);c.Circle(cx,cy,R,40,{t.R,t.G,t.B,(j?.16f:.34f)*k},j?1.f:1.6f);}
        }
        if(a.coeur.rang>1){const auto s=FString::Printf("×%d",a.coeur.rang);const float k=std::min(1.f,(1.f-u)*2.4f),y=cy-cm*62.f-26.f-14.f*u,L=80.f;
            c.Text(cx-L*.5f+1.2f+(a.coeur.rang>9?22.f:27.f),y+1.2f,s,feu?21:17,{0,0,.03f,.5f*k},true);c.Text(cx-L*.5f+(a.coeur.rang>9?22.f:27.f),y,s,feu?21:17,{Ink.R,Ink.G,Ink.B,k},true);}
    }
    // Les deux sens des cinq effets, puis leurs associations. Même ordre
    // que les masques de bonus/alliages.rs, dans les trois langues du jeu.
    if(a.alliage.reste>0.f && a.message.sorte==Aventure::Trouve && a.alliage.objet==a.message.quoi){
        const float u=a.alliage.intensite(a.bonus);
        const float k=fondu(a.message.age,.15f,1.4f,.55f)*std::abs(u);
        if(k>0.f){
            const bool aide=u>0.f;
            const char* const effets[][3]={
                {"Vitre","Glass","Cristal"},{"Bille","Ball","Bola"},{"Temps","Time","Tiempo"},
                {"Avance","Travel","Avance"},{"Champ","Field","Campo"},
                {"Vitre et bille","Glass and ball","Cristal y bola"},
                {"Vitre et temps","Glass and time","Cristal y tiempo"},
                {"Vitre et avance","Glass and travel","Cristal y avance"},
                {"Vitre et champ","Glass and field","Cristal y campo"},
                {"Bille et temps","Ball and time","Bola y tiempo"},
                {"Bille et avance","Ball and travel","Bola y avance"},
                {"Bille et champ","Ball and field","Bola y campo"},
                {"Temps et avance","Time and travel","Tiempo y avance"},
                {"Temps et champ","Time and field","Tiempo y campo"},
                {"Avance et champ","Travel and field","Avance y campo"},
                {"Cinq effets","Five effects","Cinco efectos"}
            };
            const auto legende=FString::Printf("%s   %s   4 s",
                aide?traduction("BONUS","BOOST","BONO"):traduction("MALUS","PENALTY","PENALIZACIÓN"),
                mot(effets[a.alliage.indice]));
            const float y=h*(portrait?.76f:.82f)-23.f;
            const auto ton=aide?teinteTrip(.54f,1.f,.94f,k):teinteTrip(1.f,.63f,.36f,k);
            c.capsule(w*.5f-112.f,y,224.f,20.f,{.008f,.018f,.04f,.88f*k});
            lisible(y,20,*legende,portrait?10.f:11.5f,ton,true);
        }
    }
    // Ce qui vient d'arriver.
    if(a.message.age<jeutrip::kMessage){
        const float k=fondu(a.message.age,.16f,1.45f,.55f),y=h*(portrait?.76f:.82f);const char* gros="";const char* petit="";
        switch(a.message.sorte){
            case Aventure::Trouve:gros=nomButin(a.message.quoi);petit=mot(bonus::kFichesLoots[a.message.quoi].nom.effet);break;
            case Aventure::Garde:gros=mot(bonus::kNomsCharmes[a.message.quoi].nom);break;
            case Aventure::Sauve:gros=traduction("SAUVÉ","SAVED","A SALVO");petit=a.message.quoi>=0?mot(bonus::kNomsCharmes[a.message.quoi].nom):"";break;
            case Aventure::Vaincu:gros=traduction("GARDIEN VAINCU","GUARDIAN DEFEATED","GUARDIÁN VENCIDO");break;
            case Aventure::Parti:gros=traduction("AUCUN CHARME","NO CHARM","SIN AMULETO");break;
            case Aventure::Emporte:case Aventure::Releve:gros=traduction("−1 SOUFFLE","−1 BREATH","−1 ALIENTO");break;
            case Aventure::Reussi:case Aventure::Souffle:gros=traduction("+1 SOUFFLE","+1 BREATH","+1 ALIENTO");break;
            case Aventure::Finie:gros=traduction("FIN DE L’ÉPREUVE","CHALLENGE OVER","FIN DE LA PRUEBA");break;
            case Aventure::Secret:gros=mot(secret::kNoms[a.message.quoi].nom);petit=mot(secret::kNoms[a.message.quoi].effet);break;
            default:break;
        }
        if(a.message.neuf)lisible(y+(*petit?48.f:29.f),16,traduction("Ajout au carnet","Added to notebook","Añadido al cuaderno"),portrait?10:11.5f,{accent.R,accent.G,accent.B,.95f*k},true);
        if(*gros)lisible(y,30,gros,portrait?19:25,{Ink.R,Ink.G,Ink.B,k},true);
        if(*petit)lisible(y+29,20,petit,portrait?11:13,{.80f,.88f,.96f,.95f*k},false);
    }
    // En bas à gauche : ce qui agit encore, et les éclats, qui font un souffle tous les cent.
    const float bx=portrait?16.f:22.f;float by=h-(portrait?40.f:34.f);
    if(a.bonus.gagnes>0){
        const float k=.90f,s=6.f;
        c.Line({{bx+s,by-s},{bx+2*s,by},{bx+s,by+s},{bx,by},{bx+s,by-s}},{accent.R,accent.G,accent.B,k},1.6f);
        c.Text(bx+21,by-7,FString::Printf("%d",a.bonus.gagnes),13,{0,0,.03f,.5f},true);c.Text(bx+20,by-8,FString::Printf("%d",a.bonus.gagnes),13,{Ink.R,Ink.G,Ink.B,k},true);
        c.capsule(bx,by+13,64,3,{1,1,1,.14f});c.capsule(bx,by+13,std::max(3.f,64.f*float(a.bonus.eclats)/float(bonus::prix(a.bonus))),3,{accent.R,accent.G,accent.B,k});
    }
    if(a.percee.age<1.2f){
        const auto& p=a.percee;
        const float k=fondu(p.age,.06f,.76f,.38f);
        const float x=bx+75.f,y=by-9.f-6.f*std::min(p.age*3.f,1.f);
        const auto motPercee=p.objet?traduction("BUTIN","LOOT","BOTÍN"):traduction("PASSAGE","CLEAR","PASO");
        const auto texte=FString::Printf("%s ×%u  +%d",motPercee,p.serie,p.gain);
        c.capsule(x-7,y-3,148,23,{.01f,.025f,.045f,.8f*k});
        c.Text(x,y,texte,13,{accent.R,accent.G,accent.B,k},true);
    }
    by-=30;
    for(int i=0,n=0;i<bonus::kLoots&&n<4;++i){
        const float reste=a.bonus.loots[size_t(i)];if(reste<=0.f)continue;
        const float k=std::min(1.f,reste/.4f),d=std::max(.1f,bonus::kFichesLoots[i].duree*(a.bonus.charmes[bonus::Gourmand]&&!bonus::kFichesLoots[i].malus?2.f:1.f));
        c.Text(bx,by-10,nomButin(i),10.5f,{Ink.R,Ink.G,Ink.B,.92f*k},true);
        const FLinearColor t=bonus::kFichesLoots[i].malus?teinteTrip(1.f,.45f,.32f,k):teinteTrip(accent.R,accent.G,accent.B,k);
        c.capsule(bx,by+5,92,3,{1,1,1,.14f*k});c.capsule(bx,by+5,std::max(3.f,92.f*std::min(1.f,reste/d)),3,t);
        by-=25;++n;
    }
}

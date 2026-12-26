// Ce que l'écran dit des gardiens et de ce qu'on ramasse. Inclus dans Menu.mm après AffichageTrip.hpp, dont il prend paragrapheTrip.
// Peu de mots, jamais au milieu du jeu : le nom du gardien et ce qu'il lui reste en haut, les trouvailles et les éclats en bas à gauche.
inline FLinearColor teinteTrip(float r,float v,float b,float a){return {r,v,b,a};}
inline void dessinerAventure(FDrawCanvas& c,bool portrait,float w,float h,const Partie& jeu){
    using jeutrip::Aventure;using R=rencontre::Rencontre;
    const auto& a=jeu.jeuTrip().aventure;const auto& e=trip::courant();
    if(trip::horsJeu(e))return;
    const auto mot=[](const char* const* n){return traduction(n[0],n[1],n[2]);};
    const auto fondu=[](float age,float monte,float tient,float tombe){return std::clamp(age/monte,0.f,1.f)*std::clamp((monte+tient+tombe-age)/tombe,0.f,1.f);};
    const FLinearColor accent=BaliseUI;
    const auto lisible=[&](float y,float haut,const char* s,float corps,const FLinearColor& t,bool gras){c.Centered(1.4f,y+1.4f,w,haut,s,corps,{0,0,.03f,.55f*t.A},gras);c.Centered(0,y,w,haut,s,corps,t,gras);};
    const auto langue=nuit::Langue(traduction("0","1","2")[0]-'0');
    const float travers=float(c.sy/c.sx); // le dessin est étiré à la fenêtre : ce qui se compte en cm du couloir s'y corrige en travers
    // Le lieu où l'on arrive, et l'heure qu'il est.
    if(a.carte.age>0.f&&a.carte.age<jeutrip::kCarte&&!a.occupe()){
        const float k=fondu(a.carte.age,.6f,2.1f,.7f),y=h*(portrait?.25f:.24f),L=(portrait?46.f:70.f)*std::min(1.f,a.carte.age/.9f);
        lisible(y-22,18,nuit::heure(a.laNuit.heures*60,langue).c_str(),portrait?12:14,{.80f,.88f,.96f,.95f*k},true);
        lisible(y,44,nuit::nomLieu(a.carte.genre,a.carte.variante,langue),portrait?25:36,{Ink.R,Ink.G,Ink.B,k},true);
        c.Line({{w*.5f-L,y+50},{w*.5f+L,y+50}},{accent.R,accent.G,accent.B,.9f*k},1.6f);
        const char* vu=jeutrip::nomDelire(trip::produit(trip::Genre(a.carte.genre),a.carte.variante),a.carte.delire,langue);
        const std::string dit=a.carte.neuf?std::string(traduction("premier passage","first visit","primera visita"))+"  ·  "+vu:std::string(vu);
        lisible(y+55,18,dit.c_str(),portrait?11.5f:13.5f,{.80f,.88f,.96f,.92f*k},false);
    }
    // Le gardien.
    if(a.boss.active()&&a.boss.fiche){
        const auto& b=a.boss;const char* nom=mot(b.fiche->nom);
        if(b.phase==R::Arrive){
            const float k=fondu(b.depuis,.35f,.95f,.40f);
            lisible(h*.20f,44,nom,portrait?27:38,{Ink.R,Ink.G,Ink.B,k},true);
        }else{
            const float k=b.phase==R::Joue?std::min(1.f,b.depuis/.4f):std::max(0.f,1.f-b.depuis/.8f),y=portrait?74.f:20.f,L=portrait?200.f:270.f,x=(w-L)*.5f;
            lisible(y-4,20,nom,portrait?12:13,{Ink.R,Ink.G,Ink.B,.92f*k},true);
            const float part=b.fiche->but>0?std::clamp(float(b.points)/float(b.fiche->but),0.f,1.f):b.vie();
            c.capsule(x-2,y+19,L+4,11,{0,0,.02f,.55f*k});
            if(part>.004f)c.capsule(x,y+21,std::max(7.f,L*part),7,{accent.R,accent.G,accent.B,.95f*k});
            const int reste=std::max(0,b.fiche->blessures+b.aide-b.blessures); // les coups qu'il peut encore prendre
            if(b.fiche->blessures<9&&k>.5f)for(int i=0;i<reste;++i)DrawChromeOrb(c,x+L+16+i*13.f,y+24.5f,4.6f,true);
            if(b.phase==R::Joue&&b.reste<10.f)c.Centered(0,y+32,w,18,FString::Printf("%d",int(std::ceil(b.reste))),portrait?12:13,{Ink.R,Ink.G,Ink.B,.85f},true);
        }
    }
    // Deux charmes : un seul se garde.
    if(a.choix>=0.f&&a.offre[0]>=0){
        const float k=std::clamp((a.choix-.7f)/.45f,0.f,1.f),L=portrait?150.f:216.f;
        c.Centered(0,h*(portrait?.20f:.16f),w,30,traduction("GARDE UN CHARME POUR LA NUIT","KEEP ONE CHARM FOR THE NIGHT","GUARDA UN AMULETO PARA LA NOCHE"),portrait?13:19,{Ink.R,Ink.G,Ink.B,k},true);
        const float ecart=std::min(.5f*h*travers*jeutrip::kCoteCharme*1.965f/(511.f+jeutrip::kAttenteCharme)*(portrait?.62f:1.f),.5f*(w-L)-8.f);
        for(int i=0;i<2;++i){
            const auto& n=bonus::kNomsCharmes[a.offre[size_t(i)]];const float cx=w*.5f+(i?ecart:-ecart),y=h*.5f+(portrait?70.f:104.f);
            c.Verre(cx-L*.5f,y,L,62,16,accent,false,.70f,k);
            if(k>.02f){c.Centered(cx-L*.5f,y+7,L,20,mot(n.nom),portrait?12:15,{Ink.R,Ink.G,Ink.B,k},true);
                paragrapheTrip(c,cx-L*.5f+12,y+30,L-24,mot(n.effet),portrait?9.5f:11.f,{.74f,.82f,.90f,k},false,true,true);}
        }
    }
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
    // Ce qui vient d'arriver.
    if(a.message.age<jeutrip::kMessage){
        const float k=fondu(a.message.age,.16f,1.45f,.55f),y=h*(portrait?.70f:.74f);const char* gros="";const char* petit="";
        switch(a.message.sorte){
            case Aventure::Trouve:gros=mot(bonus::kFichesLoots[a.message.quoi].nom.nom);petit=mot(bonus::kFichesLoots[a.message.quoi].nom.effet);break;
            case Aventure::Garde:gros=mot(bonus::kNomsCharmes[a.message.quoi].nom);petit=traduction("à toi pour toute la nuit","yours for the whole night","tuyo toda la noche");break;
            case Aventure::Sauve:gros=a.message.quoi>=0?mot(bonus::kNomsCharmes[a.message.quoi].nom):"";petit=traduction("rien n'est perdu","nothing is lost","nada se ha perdido");break;
            case Aventure::Vaincu:gros=traduction("VAINCU","DEFEATED","VENCIDO");break;
            case Aventure::Parti:gros=traduction("IL S'EN VA","IT FADES AWAY","SE DESVANECE");petit=traduction("pas de charme cette fois","no charm this time","sin amuleto esta vez");break;
            case Aventure::Emporte:gros=traduction("IL S'EN VA","IT FADES AWAY","SE DESVANECE");petit=traduction("avec un de tes souffles","with one of your breaths","con uno de tus alientos");break;
            case Aventure::Reussi:gros=traduction("ÉPREUVE RÉUSSIE","CHALLENGE CLEARED","PRUEBA SUPERADA");petit=traduction("un souffle de plus","one more breath","un aliento más");break;
            case Aventure::Finie:gros=traduction("PARTIE TERMINÉE","GAME OVER","FIN DE LA PARTIDA");petit=traduction("le voyage continue","the journey goes on","el viaje continúa");break;
            case Aventure::Releve:gros=traduction("TU REPRENDS TON SOUFFLE","YOU CATCH YOUR BREATH","RECUPERAS EL ALIENTO");petit=a.message.quoi<=0?traduction("c'était le dernier","that was the last one","era el último"):a.message.quoi==1?traduction("il t'en reste un","one left","te queda uno"):traduction("la nuit continue","the night goes on","la noche sigue");break;
            case Aventure::Secret:gros=mot(secret::kNoms[a.message.quoi].nom);petit=mot(secret::kNoms[a.message.quoi].effet);break;
            case Aventure::Souffle:gros=traduction("UN SOUFFLE DE PLUS","ONE MORE BREATH","UN ALIENTO MÁS");break;
            default:break;
        }
        if(a.message.neuf)lisible(y+(*petit?48.f:29.f),16,traduction("nouveau dans ton carnet","new in your notebook","nuevo en tu cuaderno"),portrait?10:11.5f,{accent.R,accent.G,accent.B,.95f*k},true);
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
    by-=30;
    for(int i=0,n=0;i<bonus::kLoots&&n<4;++i){
        const float reste=a.bonus.loots[size_t(i)];if(reste<=0.f)continue;
        const float k=std::min(1.f,reste/.4f),d=std::max(.1f,bonus::kFichesLoots[i].duree*(a.bonus.charmes[bonus::Gourmand]&&!bonus::kFichesLoots[i].malus?2.f:1.f));
        c.Text(bx,by-10,mot(bonus::kFichesLoots[i].nom.nom),10.5f,{Ink.R,Ink.G,Ink.B,.92f*k},true);
        const FLinearColor t=bonus::kFichesLoots[i].malus?teinteTrip(1.f,.45f,.32f,k):teinteTrip(accent.R,accent.G,accent.B,k);
        c.capsule(bx,by+5,92,3,{1,1,1,.14f*k});c.capsule(bx,by+5,std::max(3.f,92.f*std::min(1.f,reste/d)),3,t);
        by-=25;++n;
    }
}

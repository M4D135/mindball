// Ce test dessine sans AppKit ni surface Metal. Il vérifie les zones logiques
// de l'accueil et les pixels réellement produits par la verrière.
#include "../Menu.mm"
#include <ImageIO/ImageIO.h>
#include <cassert>
#include <cstdio>

static void sortirImage(CGContextRef ctx,const std::string& chemin){
    auto image=CGBitmapContextCreateImage(ctx);
    auto url=CFURLCreateFromFileSystemRepresentation(nullptr,
        reinterpret_cast<const UInt8*>(chemin.data()),chemin.size(),false);
    auto sortie=CGImageDestinationCreateWithURL(url,CFSTR("public.png"),1,nullptr);
    assert(sortie&&image);
    CGImageDestinationAddImage(sortie,image,nullptr);
    assert(CGImageDestinationFinalize(sortie));
    CFRelease(sortie);CFRelease(url);CGImageRelease(image);
}

int main(int argc,char** argv){
    struct Cas { int w,h; bool portrait; };
    for(const Cas t : {Cas{1280,720,false}, Cas{440,956,true}, Cas{800,600,false}}){
        auto espace=CGColorSpaceCreateDeviceRGB();
        auto ctx=CGBitmapContextCreate(nullptr,t.w,t.h,8,t.w*4,espace,
            CGBitmapInfo(kCGImageAlphaPremultipliedLast)|kCGBitmapByteOrder32Big);
        CGColorSpaceRelease(espace);
        assert(ctx);
        CGContextTranslateCTM(ctx,0,t.h);
        CGContextScaleCTM(ctx,1,-1);
        auto pixels=(unsigned char*) CGBitmapContextGetData(ctx);
        assert(pixels);
        ui::FDrawCanvas toile(ctx,t.w,t.h,t.portrait?440:956,t.portrait?956:440);
        auto vue=[&](float vitesse,bool boost,bool bouclier,bool confort){
            CGContextClearRect(ctx,CGRectMake(0,0,t.w,t.h));
            ui::DrawCockpitFrame(toile,t.portrait?440.f:956.f,t.portrait?956.f:440.f,
                                t.portrait,vitesse,boost,bouclier,confort,false);
            return std::vector<unsigned char>(pixels,pixels+t.w*t.h*4);
        };
        const auto maintenue=vue(1250,true,true,true);
        const auto stop=vue(0,false,false,true), avance=vue(1250,false,false,true);
        const auto turbo=vue(1250,true,false,true), neon=vue(1250,true,true,false);
        size_t silhouette=0, vitesse=0, bouclier=0, couple=0, mode=0;
        for(int y=0;y<t.h;++y)for(int x=0;x<t.w;++x){
            const auto idx=(y*t.w+x)*4;
            if(x>=t.w*.20&&x<t.w*.80&&y>=t.h*.15&&y<t.h*.85)
                assert(maintenue[idx+3]==0&&neon[idx+3]==0&&stop[idx+3]==0);
            silhouette+=maintenue[idx+3]>0;
            vitesse+=x<t.w*.15&&memcmp(&stop[idx],&avance[idx],4)!=0;
            bouclier+=x>t.w*.85&&memcmp(&turbo[idx],&maintenue[idx],4)!=0;
            couple+=x>t.w*.25&&x<t.w*.75&&memcmp(&avance[idx],&turbo[idx],4)!=0;
            mode+=memcmp(&maintenue[idx],&neon[idx],4)!=0;
        }
        assert(silhouette>size_t(t.w*t.h)*.04);
        assert(silhouette<size_t(t.w*t.h)*.18);
        assert(vitesse>15&&bouclier>15&&couple>15&&mode>15);
        printf("Télémétrie : vitesse %zu, bouclier %zu, boost %zu, confort %zu pixels distincts.\n",
               vitesse,bouclier,couple,mode);

        ui::Menu menu;
        ui::Etat etat;
        Partie jeu;
        menu.dessiner(ctx,t.w,t.h,etat,jeu);
        using A=ui::Action;
        auto clic=[&](double x,double y){
            return menu.clic(x*t.w/(t.portrait?440:1280),y*t.h/(t.portrait?956:720));
        };
        using V=ui::Vol;
        assert(etat.vol==V::Voyage&&etat.confirmerVol().action==A::Arcade);
        assert(ui::Etat::directionVol(.20,-.40)==0); // zone morte
        assert(ui::Etat::directionVol(.78,-.34)==1);
        assert(ui::Etat::directionVol(-.88,-.34)==-1);
        assert(ui::Etat::directionVol(.20,-.87)==1);
        assert(ui::Etat::directionVol(.20,.87)==-1);
        etat.orienterVol(ui::Etat::directionVol(.20,-.87));
        assert(etat.vol==V::Infini&&etat.confirmerVol().action==A::Infini);
        etat.orienterVol(ui::Etat::directionVol(-.9,-.3));
        assert(etat.vol==V::Voyage&&etat.confirmerVol().action==A::Arcade);
        etat.infini=false;
        etat.orienterVol(1);
        assert(etat.vol==V::Voyage&&etat.confirmerVol().action==A::Arcade);
        menu.dessiner(ctx,t.w,t.h,etat,jeu);
        assert(clic(t.portrait?235:960,t.portrait?665:488).action==A::Aucune);
        etat.infini=true;
        const std::string formatAccueil=t.portrait?"Vertical-":t.w==800?"Compact-":"Paysage-";
        std::vector<unsigned char> positionInitiale;
        for(int langue=0;langue<3;++langue){
            etat.langue=langue;
            etat.mode=2; // Un ancien indice de profil ne change pas le choix du titre.
            etat.orienterVol(-1);
            menu.dessiner(ctx,t.w,t.h,etat,jeu);
            assert(clic(t.portrait?180:350,t.portrait?472:487).action==A::Arcade);
            assert(clic(t.portrait?235:960,t.portrait?665:488).action==A::Infini);
            assert(clic(t.portrait?60:120,t.portrait?829:633).action==A::Aide);
            assert(clic(t.portrait?195:256,t.portrait?829:633).action==A::Options);
            assert(clic(t.portrait?210:925,t.portrait?240:180).action==A::Aucune);
            assert(clic(t.portrait?389:1182,t.portrait?25:34).action==A::Orientation);
            for(int y=3;y<(t.portrait?956:720);y+=7)for(int x=3;x<(t.portrait?440:1280);x+=7){
                const auto a=clic(x,y).action;
                assert(a==A::Aucune||a==A::Arcade||a==A::Infini||a==A::Aide||a==A::Options||a==A::Orientation);
            }
            if(langue==0){
                positionInitiale.assign(pixels,pixels+t.w*t.h*4);
                if(argc>1)sortirImage(ctx,std::string(argv[1])+"/"+formatAccueil+"Accueil-Voyage.png");
                etat.orienterVol(1);
                menu.dessiner(ctx,t.w,t.h,etat,jeu);
                assert(memcmp(positionInitiale.data(),pixels,positionInitiale.size())!=0);
                if(argc>1)sortirImage(ctx,std::string(argv[1])+"/"+formatAccueil+"Accueil-Infini.png");
            }
        }
        etat.repriseVoyage=105;
        etat.orienterVol(-1);
        menu.dessiner(ctx,t.w,t.h,etat,jeu);
        assert(clic(t.portrait?100:160,t.portrait?545:532).action==A::Arcade);
        assert(clic(t.portrait?346:513,t.portrait?545:532).action==A::NouveauVoyage);
        assert(etat.confirmerVol().action==A::Arcade);
        etat.repriseVoyage=-1;
        printf("%d×%d : deux vols et aucun ancien épisode cliquable, clavier/manette ; %.1f %% de verrière.\n",
               t.w,t.h,100.*silhouette/(t.w*t.h));
        auto clicOptions=[&](double x,double y){
            return menu.clic(x*t.w/(t.portrait?672:1280),
                             y*t.h/(t.portrait?1210:720));
        };
        auto clicBilan=[&](double x,double y){
            return menu.clic(x*t.w/(t.portrait?440:956),
                             y*t.h/(t.portrait?956:440));
        };
        etat.sensibilite=100; etat.effets=51; etat.musique=70;
        const float lg=t.portrait?32:60, ld=t.portrait?32:650, marge=16;
        const float largeur=(t.portrait?608:570)-32;
        const float pilot=t.portrait?450:444, son=t.portrait?652:152, langue=t.portrait?964:444;
        const std::string prefix=t.portrait?"Vertical-":t.w==800?"Compact-":"Paysage-";
        for(int l=0;l<3;++l){
            etat.ecran=ui::Ecran::Options;etat.langue=l;etat.confort=l==0;
            menu.dessiner(ctx,t.w,t.h,etat,jeu);
            assert(clicOptions(lg+35,210).action==A::Confort);
            assert(clicOptions(lg+largeur,210).action==A::Confort);
            assert(clicOptions(lg+35,269).action==A::Palette);
            assert(clicOptions(lg+35,327).action==A::GrandHUD);
            assert(clicOptions(lg+35,372).action==A::PleinEcran);
            assert(clicOptions(lg+marge+16,pilot+76).valeur==95);
            const auto sensibilite=clicOptions(lg+marge+47+(largeur-94)*.5,pilot+76);
            assert(sensibilite.action==A::Sensibilite&&sensibilite.valeur==113);
            const auto difficile=clicOptions(lg+marge+largeur-20,pilot+143);
            assert(difficile.action==A::Difficulte&&difficile.valeur==2);
            assert(clicOptions(ld+marge+20,son+52).action==A::MusiqueActive);
            const auto musique=clicOptions(ld+marge+47+(largeur-94)*.25,son+120);
            assert(musique.action==A::Musique&&musique.valeur==25);
            assert(clicOptions(ld+marge+20,son+169).action==A::SonActif);
            const auto effets=clicOptions(ld+marge+largeur-11,son+241);
            assert(effets.action==A::Effets&&effets.valeur==56);
            const auto espagnol=clicOptions(ld+marge+largeur-12,langue+57);
            assert(espagnol.action==A::Langue&&espagnol.valeur==2);
            assert(clicOptions(t.portrait?596:1158,t.portrait?1130:665).action==A::MiseAJour);
            assert(clicOptions(t.portrait?583:1158,73).action==A::Retour);
            if(argc>1&&l==0)sortirImage(ctx,std::string(argv[1])+"/"+prefix+"Options.png");

            etat.ecran=ui::Ecran::Aide;
            menu.dessiner(ctx,t.w,t.h,etat,jeu);
            assert(clicOptions(t.portrait?583:1158,73).action==A::Retour);
            assert(clicOptions(lg+35,210).action==A::Aucune);
            if(argc>1&&l==0&&t.w==1280)sortirImage(ctx,std::string(argv[1])+"/"+prefix+"Aide.png");

            for(auto e:{ui::Ecran::Pause,ui::Ecran::Fin,ui::Ecran::Victoire}){
                etat.ecran=e;
                CGContextClearRect(ctx,CGRectMake(0,0,t.w,t.h));
                menu.dessiner(ctx,t.w,t.h,etat,jeu);
                assert(clicBilan(t.portrait?105:340,t.portrait?580:310).action==
                    (e==ui::Ecran::Pause?A::Reprendre:A::Rejouer));
                assert(clicBilan(t.portrait?310:610,t.portrait?580:310).action==A::Menu);
                assert(clicBilan(t.portrait?210:480,t.portrait?460:205).action==A::Aucune);
                if(argc>1&&l==0&&t.w==1280)sortirImage(ctx,std::string(argv[1])+"/"+prefix+
                    (e==ui::Ecran::Pause?"Pause":e==ui::Ecran::Victoire?"Victoire":"Fin")+".png");
            }
        }
        printf("Options, mise à jour, langues, reprise, rejouer et retour : 3 langues contrôlées.\n");
        CGContextRelease(ctx);
    }
}

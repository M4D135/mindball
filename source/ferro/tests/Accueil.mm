// Ce test dessine sans AppKit ni surface Metal. Il vérifie les zones logiques
// de l'accueil et les pixels réellement produits par la verrière.
#include "../Menu.mm"
#include "EffacementCockpit.hpp"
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

// Une même partie en mémoire, trois présentations, aucun profil ni entrée système.
// Les images de vol sont les couches du HUD avant la composition de la scène Metal.
static void verifierVerre(CGContextRef ctx,int w,int h,const std::string& prefix,const char* dossier){
    using E=ui::Ecran;
    using A=ui::Action;
    const auto pixels=static_cast<const unsigned char*>(CGBitmapContextGetData(ctx));
    Partie partie;
    partie.fenetre(w,h);
    auto examiner=[&](E ecran,const char* nom,bool infini=false,bool demo=false){
        const auto trace=partie.trajectoireQA();
        const auto tick=partie.etat().Tick;
        auto rendu=[&](bool confort,bool reduit){
            ui::Menu menu;
            ui::Etat vue;
            vue.ecran=ecran;
            vue.vol=infini?ui::Vol::Infini:ui::Vol::Voyage;
            vue.demo=demo;
            vue.confort=confort;
            vue.reduireTransparence=reduit;
            CGContextClearRect(ctx,CGRectMake(0,0,w,h));
            menu.dessiner(ctx,w,h,vue,partie);
            assert(partie.trajectoireQA()==trace&&partie.etat().Tick==tick);
            if(dossier){
                const char* aspect=confort?"Confort":reduit?"Opaque":"Normal";
                sortirImage(ctx,std::string(dossier)+"/"+prefix+nom+"-"+aspect+".png");
            }
            return menu;
        };
        const auto normal=rendu(false,false);
        const std::vector<unsigned char> image(pixels,pixels+w*h*4);
        const auto opaque=rendu(false,true);
        // Mesurer le changement de matière sur les contrôles eux-mêmes. La
        // Démo, sans bouton de jeu, n'affiche qu'un bandeau d'information.
        int modifies=0;
        for(int y=1;y<h;y+=3)for(int x=1;x<w;x+=3){
            const auto a=normal.clic(x,y),b=opaque.clic(x,y);
            assert(a.action==b.action&&a.valeur==b.valeur);
            if(a.action==A::Aucune&&!demo)continue;
            const int i=(y*w+x)*4;
            for(int j=0;j<4;++j)if(std::abs(int(image[i+j])-int(pixels[i+j]))>8){
                ++modifies;
                break;
            }
        }
        if(modifies<=20)std::fprintf(stderr,"%s%s : %d échantillons modifiés par la réduction de transparence.\n",
                                    prefix.c_str(),nom,modifies);
        assert(modifies>20);
        const auto confort=rendu(true,false);
        for(int y=1;y<h;y+=3)for(int x=1;x<w;x+=3){
            const auto a=normal.clic(x,y),b=confort.clic(x,y);
            assert(a.action==b.action);
            if(a.action!=A::Confort)assert(a.valeur==b.valeur);
        }
    };
    assert(partie.demarrerVoyage());
    examiner(E::Titre,"Accueil");
    examiner(E::Carte,"Carte");
    examiner(E::Options,"Options");
    examiner(E::Aide,"Aide");
    examiner(E::Jeu,"Voyage");
    examiner(E::Pause,"Pause");
    examiner(E::Fin,"Fin");
    examiner(E::Victoire,"Victoire");
    assert(partie.demarrerInfiniQA(0x5ba9df300001ULL));
    examiner(E::Jeu,"Infini",true);
    assert(partie.demarrerPresentation());
    examiner(E::Jeu,"Demo",true,true);
    printf("Verre %d×%d : dix écrans, trois présentations, zones de clic et simulation stables.\n",w,h);
}

int main(int argc,char** argv){
    struct Cas { int w,h; bool portrait; };
    for(const Cas t : {Cas{1280,720,false}, Cas{440,956,true}, Cas{800,600,false}, Cas{440,680,true}}){
        auto espace=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        auto ctx=CGBitmapContextCreate(nullptr,t.w,t.h,8,t.w*4,espace,
            CGBitmapInfo(kCGImageAlphaPremultipliedLast)|kCGBitmapByteOrder32Big);
        CGColorSpaceRelease(espace);
        assert(ctx);
        CGContextTranslateCTM(ctx,0,t.h);
        CGContextScaleCTM(ctx,1,-1);
        CGContextSetLineJoin(ctx,kCGLineJoinRound);
        CGContextSetLineCap(ctx,kCGLineCapRound);
        auto pixels=(unsigned char*) CGBitmapContextGetData(ctx);
        assert(pixels);
        ui::FDrawCanvas toile(ctx,t.w,t.h,t.portrait?440:956,t.portrait?956:440);
        if(t.w==1280||(t.w==440&&t.h==680)){
            Partie jeu;
            ui::Menu hud;
            assert(effacementcockpit::parcourir(jeu,t.w,t.h,[&](const effacementcockpit::Lecture& lecture){
                for(int langue=0;langue<3;++langue)for(bool confort:{false,true}){
                    ui::Etat vue;vue.langue=langue;vue.ecran=ui::Ecran::Jeu;vue.confort=confort;
                    CGContextClearRect(ctx,CGRectMake(0,0,t.w,t.h));
                    hud.dessiner(ctx,t.w,t.h,vue,jeu);
                    if(ui::statutEffacement(jeu,vue,jeu.ciblesArcade())!=lecture.texte[langue])return false;
                    if(argc>1&&lecture.reste>=0&&!langue&&confort==t.portrait)
                        sortirImage(ctx,std::string(argv[1])+"/Cockpit-Effacement-"+
                            (confort?"Portrait-Confort-":"Paysage-Normal-")+std::to_string(lecture.reste)+".png");
                    vue.ecran=ui::Ecran::Pause;
                    if(!ui::statutEffacement(jeu,vue,jeu.ciblesArcade()).empty())return false;
                }
                return true;
            }));
            printf("Effacement %d×%d : approche, 4 puis 1 cible, ouverture, reprise ; 3 langues, Normal et Confort.\n",t.w,t.h);
        }
        auto vue=[&](float vitesse,bool boost,bool bouclier,bool confort){
            CGContextClearRect(ctx,CGRectMake(0,0,t.w,t.h));
            ui::DrawCockpitFrame(toile,t.portrait?440.f:956.f,t.portrait?956.f:440.f,
                                t.portrait,vitesse,boost,bouclier,confort,false);
            return std::vector<unsigned char>(pixels,pixels+t.w*t.h*4);
        };
        if(t.w==440&&t.h==680){
            using namespace consignevoyage;
            assert(lire({})==Phase::Normale);
            assert(lire({.premierSas=true})==Phase::Viser);
            assert(lire({.premierSas=true,.cibles=1,.volies=1})==Phase::Renvoyer);
            assert(lire({.premierSas=true,.cibles=6,.volies=2})==Phase::SasInitial);
            assert(lire({.premierSas=true,.sasInitialOuvert=true,.cibles=6})==Phase::Avancer);
            assert(lire({.boss=true,.cibles=1,.requis=2})==Phase::Duel);
            assert(lire({.cloisonBriques=true})==Phase::MurBriques);
            assert(lire({.cloisonBriques=true,.breche=true})==Phase::Breche);
            assert(lire({.billeCollee=true,.cloisonBriques=true,.breche=true})==Phase::Relancer);
            assert(lire({.boss=true,.cibles=2,.requis=2})==Phase::SasBossOuvre);
            assert(lire({.boss=true,.sasBossPassable=true,.cibles=2,.requis=2})==Phase::Avancer);
            assert(lire({.billeCollee=true,.boss=true,.sasBossPassable=true,.cibles=2,.requis=2})==Phase::Relancer);
            Partie vol;assert(vol.demarrerVoyage());vol.fenetre(t.w,t.h);
            ui::Menu hud;ui::Etat etat;etat.ecran=ui::Ecran::Jeu;etat.confort=true;
            auto dessiner=[&]{
                CGContextClearRect(ctx,CGRectMake(0,0,t.w,t.h));
                hud.dessiner(ctx,t.w,t.h,etat,vol);
                return std::vector<unsigned char>(pixels,pixels+t.w*t.h*4);
            };
            for(int langue=0;langue<3;++langue){
                etat.langue=langue;
                auto premier=dessiner();
                vol.collerBilleQA();
                auto colle=dessiner();
                etat.demo=true;            // même état physique, aucun rappel en présentation
                const auto sans=dessiner();
                etat.demo=false;
                unsigned diffs=0,fondRappel=0;
                int minX=t.w,maxX=-1,minY=t.h,maxY=-1;
                for(int y=0;y<t.h;++y)for(int x=0;x<t.w;++x){
                    const auto k=(y*t.w+x)*4;
                    const bool dansRappel=x>=73&&x<367&&y>=611&&y<=631;
                    if(y>=590&&!std::equal(colle.begin()+k,colle.begin()+k+4,sans.begin()+k)){
                        ++fondRappel;
                        assert(dansRappel); // y compris le fond, pas seulement les lettres
                    }
                    if(!std::equal(premier.begin()+k,premier.begin()+k+4,colle.begin()+k)){
                        ++diffs;
                        minX=std::min(minX,x);maxX=std::max(maxX,x);
                        minY=std::min(minY,y);maxY=std::max(maxY,y);
                        // Le texte varie seulement dans le rappel bas
                        // (virtual y 860–887 sur 956), entre les instruments.
                        // La plaque haute, la visée et les compteurs restent identiques.
                        assert(dansRappel);
                    }
                }
                assert(diffs>80&&diffs<=294*21&&fondRappel>3500&&fondRappel<=294*21);
                printf("Rappel langue %d : %u pixels de texte x%d–%d / y%d–%d ; %u pixels avec fond, zéro sur les instruments.\n",
                    langue,diffs,minX,maxX,minY,maxY,fondRappel);
                assert(vol.demarrerVoyage());
            }
            printf("Consignes 440×680 : rappel bas seulement, trois langues, Confort ; 9 transitions sémantiques.\n");
        }
        if(t.w==1280&&t.h==720){
            Partie vol;assert(vol.demarrerVoyage());vol.fenetre(t.w,t.h);
            ui::Menu hud;ui::Etat e;e.ecran=ui::Ecran::Jeu;e.confort=true;
            auto dessiner=[&]{
                CGContextClearRect(ctx,CGRectMake(0,0,t.w,t.h));
                hud.dessiner(ctx,t.w,t.h,e,vol);
                return std::vector<unsigned char>(pixels,pixels+t.w*t.h*4);
            };
            auto clic=FRicocheyInputFrame{};
            Partie::souris(clic,t.w*.5,t.h*.95,t.w,t.h);
            vol.pas(clic); // une vraie commande absolue, pas de pose simulée
            const auto masque=dessiner();
            e.demo=true;const auto sans=dessiner();e.demo=false;
            auto ecartsRappel=[&](const auto& a,const auto& b){
                unsigned n=0;
                for(int y=578;y<=619;++y)for(int x=438;x<=842;++x)
                    n+=memcmp(&a[(y*t.w+x)*4],&b[(y*t.w+x)*4],4)!=0;
                return n;
            };
            assert(ecartsRappel(masque,sans)==0);
            Partie::souris(clic,t.w*.5,t.h*.5,t.w,t.h);
            vol.pas(clic);
            const auto libre=dessiner();
            e.demo=true;const auto sansLibre=dessiner();
            assert(ecartsRappel(libre,sansLibre)>2000);
            printf("Raquette basse : rappel absent au contact, rétabli dès que la vue est libre.\n");
        }
        // Des points de reprise normaux, non une salle QA ni une pose forcée.
        if(t.w==1280||(t.w==440&&t.h==680)){
            Partie vol;vol.fenetre(t.w,t.h);
            ui::Menu hud;ui::Etat e;e.ecran=ui::Ecran::Jeu;
            const char* salles[]{"EFFACEMENT 6","WIPEOUT 6","BORRADO 6"};
            const char* trajets[]{"TRAVERSÉE","TRAVERSE","TRAVESÍA"};
            for(int langue=0;langue<3;++langue){
                e.langue=langue;
                assert(vol.demarrerVoyage());
                hud.dessiner(ctx,t.w,t.h,e,vol);
                assert(std::string(ui::titreVoyage(vol))==salles[langue]);
                for(const int reprise:{7,21}){
                    assert(vol.reprendreVoyage({reprise,0,1234,5,2056,false,2}));
                    assert(vol.etat().Stage==reprise&&vol.chapitreVoyage(reprise)==0&&!vol.ancreVoyage(0));
                    CGContextClearRect(ctx,CGRectMake(0,0,t.w,t.h));
                    hud.dessiner(ctx,t.w,t.h,e,vol);
                    assert(std::string(ui::titreVoyage(vol))==trajets[langue]);
                    if(argc>1)sortirImage(ctx,std::string(argv[1])+"/Reprise-"+
                        std::to_string(t.w)+"-"+std::to_string(reprise+1)+"-"+std::to_string(langue)+".png");
                }
            }
            printf("Reprises secteurs 8 et 22 : les deux traversées n’héritent pas du nom de la salle des six cibles, %d×%d, 3 langues.\n",t.w,t.h);
        }
        const auto maintenue=vue(1250,true,true,true);
        const auto stop=vue(0,false,false,true), avance=vue(1250,false,false,true);
        const auto turbo=vue(1250,true,false,true), neon=vue(1250,true,true,false);
        assert(maintenue==vue(1250,true,true,true)); // restituer le même atelier après changement de mode
        CGContextClearRect(ctx,CGRectMake(0,0,t.w,t.h));
        ui::dessinerCockpit(toile,t.portrait?440.f:956.f,t.portrait?956.f:440.f,
                            t.portrait,1250,true,true,true,false,true,true);
        const std::vector<unsigned char> sansCache(pixels,pixels+t.w*t.h*4);
        size_t silhouette=0, vitesse=0, bouclier=0, couple=0, mode=0, ecarts=0;
        for(int y=0;y<t.h;++y)for(int x=0;x<t.w;++x){
            const auto idx=(y*t.w+x)*4;
            if(x>=t.w*.20&&x<t.w*.80&&y>=t.h*.15&&y<t.h*.85)
                assert(maintenue[idx+3]==0&&neon[idx+3]==0&&stop[idx+3]==0
                       &&avance[idx+3]==0&&turbo[idx+3]==0&&sansCache[idx+3]==0);
            silhouette+=maintenue[idx+3]>0;
            ecarts+=std::abs(int(maintenue[idx])-int(sansCache[idx]))>12
                 ||std::abs(int(maintenue[idx+1])-int(sansCache[idx+1]))>12
                 ||std::abs(int(maintenue[idx+2])-int(sansCache[idx+2]))>12
                 ||std::abs(int(maintenue[idx+3])-int(sansCache[idx+3]))>12;
            vitesse+=x<t.w*.15&&memcmp(&stop[idx],&avance[idx],4)!=0;
            bouclier+=x>t.w*.85&&memcmp(&turbo[idx],&maintenue[idx],4)!=0;
            couple+=x>t.w*.25&&x<t.w*.75&&memcmp(&avance[idx],&turbo[idx],4)!=0;
            mode+=memcmp(&maintenue[idx],&neon[idx],4)!=0;
        }
        assert(silhouette>size_t(t.w*t.h)*.04);
        assert(silhouette<size_t(t.w*t.h)*.18);
        assert(ecarts<silhouette*.012); // pas de facette disparue ni de bande décalée
        printf("Matières : %zu pixels de verrière, %zu écarts cache/rendu direct au-delà de 12/255.\n",silhouette,ecarts);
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
        assert(clic(t.portrait?235:290,t.portrait?667:459).action==A::Aucune);
        etat.infini=true;
        const std::string formatAccueil=t.portrait?(t.h==680?"Mobile-":"Vertical-"):t.w==800?"Compact-":"Paysage-";
        std::vector<unsigned char> positionInitiale;
        for(int langue=0;langue<3;++langue){
            etat.langue=langue;
            etat.mode=2; // Un ancien indice de profil ne change pas le choix du titre.
            etat.orienterVol(-1);
            menu.dessiner(ctx,t.w,t.h,etat,jeu);
            assert(clic(t.portrait?180:290,t.portrait?529:328).action==A::Arcade);
            assert(clic(t.portrait?235:290,t.portrait?667:459).action==A::Infini);
            assert(clic(t.portrait?249:391,t.portrait?814:632).action==A::Aide);
            assert(clic(t.portrait?349:534,t.portrait?814:632).action==A::Options);
            assert(clic(t.portrait?210:925,t.portrait?240:230).action==A::Aucune);
            assert(clic(t.portrait?100:170,t.portrait?814:632).action==A::Demonstration);
            assert(clic(t.portrait?392:1199,t.portrait?32:34).action==A::Orientation);
            for(int y=3;y<(t.portrait?956:720);y+=7)for(int x=3;x<(t.portrait?440:1280);x+=7){
                const auto a=clic(x,y).action;
                assert(a==A::Aucune||a==A::Arcade||a==A::Infini||a==A::Demonstration||a==A::Aide||a==A::Options||a==A::Orientation);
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
        assert(clic(t.portrait?170:190,t.portrait?586:379).action==A::Arcade);
        assert(clic(t.portrait?335:350,t.portrait?586:379).action==A::NouveauVoyage);
        assert(etat.confirmerVol().action==A::Arcade);
        using E=ui::Ecran;
        assert(menu.confirmerFocus(E::Titre).action==A::Aucune);
        assert(menu.tabuler(E::Titre,1,V::Voyage)&&menu.confirmerFocus(E::Titre).action==A::Arcade);
        assert(menu.tabuler(E::Titre,1,V::Voyage)&&menu.confirmerFocus(E::Titre).action==A::NouveauVoyage);
        assert(menu.tabuler(E::Titre,-1,V::Voyage)&&menu.confirmerFocus(E::Titre).action==A::Arcade);
        menu.effacerFocus();
        assert(menu.tabuler(E::Titre,1,V::Infini)&&menu.confirmerFocus(E::Titre).action==A::Infini);
        assert(menu.tabuler(E::Titre,1,V::Infini)&&menu.confirmerFocus(E::Titre).action==A::Demonstration);
        assert(menu.tabuler(E::Titre,1,V::Infini)&&menu.confirmerFocus(E::Titre).action==A::Aide);
        assert(menu.tabuler(E::Titre,1,V::Infini)&&menu.confirmerFocus(E::Titre).action==A::Options);
        const std::vector<unsigned char> sansFocus(pixels,pixels+t.w*t.h*4);
        menu.dessiner(ctx,t.w,t.h,etat,jeu);
        assert(memcmp(sansFocus.data(),pixels,sansFocus.size())!=0); // anneau stationnaire réel
        if(argc>1)sortirImage(ctx,std::string(argv[1])+"/"+formatAccueil+"Titre-Focus-Options.png");
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        // Ce sont les zones CoreGraphics effectivement produites, pas un
        // deuxième calcul au niveau du test.
        auto bateau=[&](float x,float y){return menu.clic(x*t.w/(t.portrait?440.:1280.),
                                                       y*t.h/(t.portrait?956.:720.));};
        const auto candidat=[&](){return bateau(t.portrait?225:980,t.portrait?864:631);};
        assert(candidat().action==A::Aucune);
        etat.proposerVoyageV3=true;etat.vol=V::Voyage;
        for(int langue=0;langue<3;++langue){
            etat.langue=langue;
            for(int sas:{-1,12}){
                etat.repriseVoyageV3=sas;
                menu.effacerFocus();
                menu.dessiner(ctx,t.w,t.h,etat,jeu);
                assert(candidat().action==A::VoyageV3&&candidat().valeur==sas);
                assert(bateau(t.portrait?170:200,t.portrait?500:308).action==A::Arcade);
                assert(etat.confirmerVol().action==A::Arcade);
                assert(menu.confirmerFocus(E::Titre).action==A::Aucune);
                assert(menu.tabuler(E::Titre,1,V::Voyage)&&menu.confirmerFocus(E::Titre).action==A::Arcade);
                assert(menu.tabuler(E::Titre,-1,V::Voyage)&&menu.confirmerFocus(E::Titre).action==A::VoyageV3);
                assert(menu.confirmerFocus(E::Titre).valeur==sas);
                if(argc>1&&sas==12&&((t.w==440&&t.h==680)||t.w==1280)){
                    menu.dessiner(ctx,t.w,t.h,etat,jeu);
                    sortirImage(ctx,std::string(argv[1])+"/"+formatAccueil+"Reprise-Capsules-"+std::to_string(langue)+".png");
                }
            }
        }
        etat.proposerVoyageV3=false;
        menu.effacerFocus();menu.dessiner(ctx,t.w,t.h,etat,jeu);
        assert(candidat().action==A::Aucune);
#endif
        using Route=routevoyage::Action;
        using V3=routevoyage::EtatV3;
        etat.routeVoyageV3=true;etat.vol=V::Voyage;
        auto choixAuPont=[&](float x,float y){return menu.clic(x*t.w/(t.portrait?440.:1280.),
                                                       y*t.h/(t.portrait?956.:720.));};
        const auto principale=[&]{return choixAuPont(175,t.portrait?515:309);};
        const auto annexe=[&]{return choixAuPont(340,t.portrait?587:376);};
        for(int langue=0;langue<3;++langue){
            etat.langue=langue;etat.repriseVoyage=4;etat.sasVoyageV3=-1;
            etat.natureVoyageV3=V3::Absent;menu.effacerFocus();menu.dessiner(ctx,t.w,t.h,etat,jeu);
            assert(principale().valeur==int(Route::ReprendreAncien)&&etat.confirmerVol().valeur==int(Route::ReprendreAncien));
            assert(annexe().action==A::NouveauVoyage&&annexe().valeur==int(Route::CreerCapsules));
            etat.natureVoyageV3=V3::Actif;etat.sasVoyageV3=5;menu.dessiner(ctx,t.w,t.h,etat,jeu);
            assert(principale().valeur==int(Route::ReprendreCapsules)&&etat.confirmerVol().valeur==int(Route::ReprendreCapsules));
            assert(annexe().action==A::NouveauVoyage&&annexe().valeur==int(Route::ReprendreAncien));
            assert(menu.tabuler(E::Titre,1,V::Voyage)&&menu.confirmerFocus(E::Titre).valeur==int(Route::ReprendreCapsules));
            assert(menu.tabuler(E::Titre,1,V::Voyage)&&menu.confirmerFocus(E::Titre).valeur==int(Route::ReprendreAncien));
            if(argc>1&&t.w==440&&t.h==680)sortirImage(ctx,std::string(argv[1])+"/Reprises-V2-V3-"+std::to_string(langue)+".png");
            etat.natureVoyageV3=V3::Termine;etat.sasVoyageV3=-1;
            menu.effacerFocus();menu.dessiner(ctx,t.w,t.h,etat,jeu);
            assert(principale().valeur==int(Route::ReprendreAncien));
            assert(annexe().action==A::NouveauVoyage&&annexe().valeur==int(Route::RecommencerCapsules));
            etat.repriseVoyage=-1;menu.dessiner(ctx,t.w,t.h,etat,jeu);
            assert(principale().valeur==int(Route::RecommencerCapsules));
            assert(etat.confirmerVol().valeur==int(Route::RecommencerCapsules));
            etat.natureVoyageV3=V3::Invalide;etat.repriseVoyage=-1;menu.dessiner(ctx,t.w,t.h,etat,jeu);
            assert(principale().action==A::Aucune&&etat.confirmerVol().action==A::Aucune);
            etat.natureVoyageV3=V3::Absent;menu.dessiner(ctx,t.w,t.h,etat,jeu);
            assert(principale().valeur==int(Route::CreerCapsules));
        }
        etat.routeVoyageV3=false;
        etat.repriseVoyage=-1;
        printf("%d×%d : Voyage, Infini, Démo ; aucun ancien épisode cliquable, clavier/manette ; %.1f %% de verrière.\n",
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
        const float pilot=t.portrait?450:444, son=t.portrait?664:152, langue=t.portrait?974:444;
        const std::string prefix=t.portrait?(t.h==680?"Mobile-":"Vertical-"):t.w==800?"Compact-":"Paysage-";
        for(int l=0;l<3;++l){
            etat.ecran=ui::Ecran::Options;etat.langue=l;etat.confort=l==0;
            menu.dessiner(ctx,t.w,t.h,etat,jeu);
            assert(menu.confirmerFocus(E::Titre).action==A::Aucune); // focus non reporté
            const std::vector<unsigned char> relache(pixels,pixels+t.w*t.h*4);
            const auto appui=menu.presser((lg+35)*t.w/(t.portrait?672:1280),
                                          210.*t.h/(t.portrait?1210:720));
            assert(appui.action==A::Confort&&appui.valeur==clicOptions(lg+35,210).valeur);
            menu.dessiner(ctx,t.w,t.h,etat,jeu);
            assert(memcmp(relache.data(),pixels,relache.size())!=0);
            if(argc>1&&l==0)sortirImage(ctx,std::string(argv[1])+"/"+prefix+"Pression-Confort.png");
            menu.relacher();menu.dessiner(ctx,t.w,t.h,etat,jeu);
            assert(memcmp(relache.data(),pixels,relache.size())==0);
            assert(menu.tabuler(E::Options,1,V::Voyage)&&menu.confirmerFocus(E::Options).action==A::Retour);
            assert(menu.tabuler(E::Options,1,V::Voyage)&&menu.confirmerFocus(E::Options).action==A::Confort);
            if(argc>1&&l==0){
                menu.dessiner(ctx,t.w,t.h,etat,jeu);
                sortirImage(ctx,std::string(argv[1])+"/"+prefix+"Focus-Confort.png");
            }
            int n=0,plusMoins=0;bool updater=false,rapide=false;
            while(menu.tabuler(E::Options,1,V::Voyage)){
                const auto f=menu.confirmerFocus(E::Options);
                if(f.action==A::Retour)break;
                assert(f.valeur!=-1&&n++<45);
                updater|=f.action==A::MiseAJour;rapide|=f.action==A::CroisiereRapide&&f.valeur==1;
                plusMoins+=f.action==A::Sensibilite||f.action==A::Musique||f.action==A::Effets;
            }
#if defined(RICOCHEY_STORE_PREFLIGHT) || defined(RICOCHEY_CANDIDAT_VOYAGE)
            constexpr bool proposeMiseAJour=false;
#else
            constexpr bool proposeMiseAJour=true;
#endif
            assert(updater==proposeMiseAJour&&rapide&&plusMoins==6);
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
            const auto v=clicOptions(lg+marge+20,pilot+183);
            assert(v.action==A::CroisiereRapide&&v.valeur==1);
            assert(clicOptions(ld+marge+20,son+52).action==A::MusiqueActive);
            const auto musique=clicOptions(ld+marge+47+(largeur-94)*.25,son+120);
            assert(musique.action==A::Musique&&musique.valeur==25);
            assert(clicOptions(ld+marge+20,son+169).action==A::SonActif);
            const auto effets=clicOptions(ld+marge+largeur-11,son+241);
            assert(effets.action==A::Effets&&effets.valeur==56);
            const auto espagnol=clicOptions(ld+marge+largeur-12,langue+57);
            assert(espagnol.action==A::Langue&&espagnol.valeur==2);
            assert(clicOptions(t.portrait?596:1158,t.portrait?1130:665).action==
                   (proposeMiseAJour?A::MiseAJour:A::Aucune));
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
                assert(menu.tabuler(e,1,V::Voyage)&&menu.confirmerFocus(e).action==
                    (e==E::Pause?A::Reprendre:A::Rejouer));
                assert(menu.tabuler(e,-1,V::Voyage)&&menu.confirmerFocus(e).action==A::Menu);
                assert(clicBilan(t.portrait?210:480,t.portrait?460:205).action==A::Aucune);
                if(argc>1&&l==0&&t.w==1280)sortirImage(ctx,std::string(argv[1])+"/"+prefix+
                    (e==ui::Ecran::Pause?"Pause":e==ui::Ecran::Victoire?"Victoire":"Fin")+".png");
            }
        }
        printf("Options, mise à jour, langues, reprise, rejouer et retour : 3 langues contrôlées.\n");
        Partie vueDemo;
        vueDemo.fenetre(t.w,t.h);assert(vueDemo.demarrerPresentation());
        etat.ecran=E::Jeu;etat.demo=true;
        for(int langue=0;langue<3;++langue){
            etat.langue=langue;
            etat.planExterieurDemo=true;
            CGContextClearRect(ctx,CGRectMake(0,0,t.w,t.h));
            menu.dessiner(ctx,t.w,t.h,etat,vueDemo);
            const std::vector<unsigned char> badge(pixels,pixels+t.w*t.h*4);
            size_t encre=0;
            for(int i=0;i<t.w*t.h;++i)encre+=badge[i*4+3]>0;
            assert(encre>50&&encre<double(t.w*t.h)*.04);
            menu.tempsEffets(.37f);
            CGContextClearRect(ctx,CGRectMake(0,0,t.w,t.h));
            menu.dessiner(ctx,t.w,t.h,etat,vueDemo);
            assert(memcmp(badge.data(),pixels,badge.size())==0);
            if(argc>1&&t.w==1280)sortirImage(ctx,std::string(argv[1])+"/Demo-Badge-"+std::to_string(langue)+".png");
            etat.planExterieurDemo=false;
            menu.dessiner(ctx,t.w,t.h,etat,vueDemo);
            assert(clicBilan(20,20).action==A::Aucune);
            assert(clicBilan(t.portrait?220:478,t.portrait?795:32).action==A::Aucune);
        }
        etat.demo=false;
        menu.dessiner(ctx,t.w,t.h,etat,vueDemo);
        assert(clicBilan(20,20).action==A::Menu);
        assert(clicBilan(t.portrait?220:478,t.portrait?795:32).action==A::Pause);
        puts("Démo : badge stable et borné en trois langues, aucun faux bouton ; HUD joueur intact.");
        verifierVerre(ctx,t.w,t.h,prefix,argc>1?argv[1]:nullptr);
        CGContextRelease(ctx);
    }
}

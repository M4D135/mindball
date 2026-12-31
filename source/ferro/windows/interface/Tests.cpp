// Exécutable de contrôle séparé. Sur Mac, TRIP_REFERENCE_MAC compare en plus
// la toile portable à celle de Menu.mm sur la même partie et dans le même état.
#include "Hud.hpp"
#include "Toile.hpp"
#include "Consignes.hpp"
#ifdef TRIP_REFERENCE_MAC
#include "Police.hpp"
#endif
#include "../../essai/trip/tests/MainSimulee.hpp"
#include "../../Partie.hpp"
#include "../../essai/trip/Avertissement.hpp"
#include <cassert>
#include <cstdio>

// Une jauge épaisse doit garder la même transparence en son centre et au
// premier pixel plein. Les couches suivantes se composent sur la précédente.
static void verifierAlpha(){
    ui::toile::Image image;
    image.ouvrir(100,50,1.);
    ui::toile::FDrawCanvas c(image,100,50,100,50);
    const auto alpha=[&](int x,int y){return image.pixels[4*(100*y+x)+3];};
    c.capsule(10,10,80,10,{0,0,.02f,.55f});
    assert(alpha(50,10)==140&&alpha(50,15)==140);
    assert(alpha(50,9)==0&&alpha(50,20)==0);
    c.Line({{20,32},{80,32}}, {1,1,1,.25f},6);
    assert(alpha(50,31)==64);
    image.deposer(50,15,{1,0,0,.5f});
    assert(alpha(50,15)==198);
    image.deposer(1,1,{1,1,1,.5f},.5);
    assert(alpha(1,1)==64);
    // À demi-pixel d’épaisseur, la même encre se répartit sur une ligne
    // ou sur deux selon la position du centre.
    c.Line({{20,23.5},{80,23.5}},{1,1,1,1},.5);
    assert(alpha(50,22)==0&&alpha(50,23)==128&&alpha(50,24)==0);
    c.Line({{20,27},{80,27}},{1,1,1,1},.5);
    assert(alpha(50,26)==64&&alpha(50,27)==64);
    c.Line({{20,40.5},{80,40.5}},{1,1,1,1},0.);
    assert(alpha(50,40)==0);
}

// En 720p, le corps de la pause vaut 20 pixels, à triple définition
// dans le masque. Trois lignes étalon, dans les trois langues du jeu.
static void verifierConsignes(){
    using ui::toile::retraitTitrePause;
    assert(retraitTitrePause(L"PAUSE",45.,true)==1);
    assert(retraitTitrePause(L"PAUSA",20.,true)==1);
    assert(retraitTitrePause(L"PAUSA",19.99,true)==0);
    assert(retraitTitrePause(L"PAUSE",45.,false)==0);
    assert(retraitTitrePause(L"1/8",24.,true)==0);
    assert(retraitTitrePause(L"REPRENDRE",24.,true)==0);
    assert(retraitTitrePause(L"PAUSE",0.,true)==0);
    using ui::toile::renfortOutil;
    using ui::toile::encreOutil;
    for(auto nom:{L"Carnet",L"Notebook",L"Cuaderno",L"Avertissement",L"Warning",L"Advertencia"}){
        assert(renfortOutil(nom,19.,true,true)==.25);
        assert(renfortOutil(nom,13.,true,true)==.125);
        assert(renfortOutil(nom,10.,true,true)==0.);
        assert(renfortOutil(nom,19.,false,true)==0.);
        assert(renfortOutil(nom,19.,true,false)==0.);
    }
    for(auto nom:{L"PAUSE",L"1/8",L"REPRENDRE",L"Carnets",L""})
        assert(renfortOutil(nom,19.,true,true)==0.);
    assert(encreOutil(0.,1.,.25)==.25);
    assert(encreOutil(.5,1.,.25)==.625);
    assert(encreOutil(1.,0.,.25)==1.);
    assert(encreOutil(.5,.5,.25)==.5);
    assert(encreOutil(.5,1.,0.)==.5);
    using ui::toile::contrastePause;
    using ui::toile::encrePause;
    assert(contrastePause(L"PAUSA",45.,true,false,1.f)==.50);
    assert(contrastePause(L"1/8",16.,true,false,1.f)==.70);
    assert(contrastePause(L"1/8",10.,true,false,1.f)==0.);
    assert(contrastePause(L"Notebook",19.,true,true,1.f)==0.);
    assert(contrastePause(L"REPRENDRE",24.,true,true,1.f)==.28);
    assert(contrastePause(L"Échap",20.,false,false,.96f)==0.);
    assert(contrastePause(L"Raquette",20.,false,false,1.f)==.55);
    assert(contrastePause(L"chaque choc paie",20.,false,true,1.f)==0.);
    for(const double k:{0.,.28,.50,.55,.70}){
        double avant=0.;
        for(int i=0;i<=9*255;++i){
            const double a=i/(9.*255),v=encrePause(a,k);
            assert(v>=a&&v>=avant&&v<=1.);
            if(!k||i==0||i==9*255)assert(v==a);
            avant=v;
        }
    }
    std::vector<int> pas;
    const auto verifier=[&](std::wstring_view texte,int attendu){
        const int largeur=ui::toile::pasConsigne(texte,60.,pas);
        assert(largeur==attendu&&pas.size()==texte.size());
        int cumul=0;
        for(int p:pas){assert(p>0);cumul+=p;}
        assert(cumul==largeur);
    };
    // Fond, bords, intersection et dernier sous-pixel du masque.
    const unsigned char masque[]{0,0,0,0,180,0,0,0,140,0,0,0,0,0,0,0};
    assert(ui::toile::encreConsigne(masque,8,true,true)==180);
    assert(ui::toile::encreConsigne(masque,8,false,true)==140);
    assert(ui::toile::encreConsigne(masque+4,8,false,true)==180);
    assert(ui::toile::encreConsigne(masque+12,8,false,false)==0);
    const unsigned char gras[]{50,0,0,0,30,0,0,0,220,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
    assert(ui::toile::encreGrasse(gras,0,0,3,false)==220);
    assert(ui::toile::encreGrasse(gras,0,0,3,true)==50);
    assert(ui::toile::encreGrasse(gras+12,0,1,3,true)==50);
    assert(ui::toile::encreGrasse(gras+20,2,1,3,true)==220);
    assert(ui::toile::encreGrasse(gras+12,0,0,1,false)==0);
    assert(ui::toile::pasLegende(L"chaque choc paie",60.,pas)==478);
    assert(ui::toile::pasLegende(L"every hit pays",60.,pas)==371);
    assert(ui::toile::pasLegende(L"cada golpe da premio",60.,pas)==586);
    assert(ui::toile::pasLegende(L"éclats doublés",60.,pas)==390);
    for(auto texte:{L"BREATH",L"1/8",L"arc-en-ciel",L"filet",L"flou",L"e\u0301",L"autre ×2"}){
        assert(!ui::toile::pasLegende(texte,60.,pas)&&pas.empty());
    }
    verifier(L"Clic ou Espace pour lancer, maintenir pour accélérer",1400);
    verifier(L"Click or press Space to launch, hold to speed up",1308);
    verifier(L"Clic o espacio para lanzar, mantén pulsado para acelerar",1521);
    assert(!ui::toile::pasConsigne(L"e\u0301",60.,pas)&&pas.empty());
    assert(!ui::toile::pasConsigne(L"任意",60.,pas)&&pas.empty());
}

// Comparer les origines au menu Mac sur plusieurs échelles, avant le
// dessin des masques par GDI. Pas d'arrondi accumulé en bout de bouton.
static void verifierBoutons(){
    std::vector<int> pas;
    const auto verifier=[&](std::wstring_view mot,int largeur){
        for(const double taille:{11.,14.,20.,22.,24.,32.,51.5}){
            const int total=ui::toile::pasBouton(mot,taille*3.,pas);
            assert(pas.size()==mot.size());
            assert(std::abs(total/3.-largeur*taille/1000.)<=.167);
            int position=0;
            for(int p:pas){assert(p>0);position+=p;}
            assert(position==total);
        }
    };
    for(auto titre:{L"1/8",L"8/8",L"PAUSE",L"PAUSA",L"Étape 1/8",L"Etapa 4/8",L"Stage 8/8"})
        assert(ui::toile::titrePause(titre));
    for(auto autre:{L"0/8",L"9/8",L"8/9",L"Pause",L"Étape 9/8",L"Stage 8/9",L"REPRENDRE",L"FIN",L"Carnet"})
        assert(!ui::toile::titrePause(autre));
    for(wchar_t i=L'1';i<=L'8';++i)verifier(std::wstring(1,i)+L"/8",1483);
    verifier(L"PAUSE",3316);
    verifier(L"PAUSA",3353);
    verifier(L"REPRENDRE",6259);
    verifier(L"RECOMMENCER",8203);
    verifier(L"RESTART",4538);
    verifier(L"COMFORT: OFF",7521);
    verifier(L"REINICIAR",5144);
    verifier(L"CONFORT: SÍ",6335);
    verifier(L"Étape 1/8",4520);
    verifier(L"Etapa 4/8",4520);
    verifier(L"Stage 8/8",4521);
    assert(!ui::toile::pasBouton(L"Étape 9/8",20.,pas)&&pas.empty());
    assert(!ui::toile::pasBouton(L"Stage 1/9",20.,pas)&&pas.empty());
    verifier(L"THE GOAT",5019);
    verifier(L"LE CASSE-BRIQUES",9835);
    verifier(L"LE CHAT QUI SOURIT",10371);
    verifier(L"THE GRINNING CAT",9554);
    verifier(L"EL GATO SONRIENTE",10371);
    verifier(L"THE CATERPILLAR",9148);
    verifier(L"THE WALL OF SOUND",10646);
    verifier(L"THEY'RE COMING DOWN",12296);
    verifier(L"ESTÁN BAJANDO",8502);
    verifier(L"EL COMILÓN",6352);
    verifier(L"EL BUFÓN",5076);
    verifier(L"LE MÉDECIN",6240);
    verifier(L"EL MÉDICO",5629);
    verifier(L"LA PREMIÈRE BALLE",10314);
    verifier(L"SALTA Y AGARRA",8520);
    verifier(L"L'ŒIL KALÉIDOSCOPE",11075);
    verifier(L"Carnet",3241);
    verifier(L"Notebook",4685);
    assert(!ui::toile::pasBouton(L"Cuaderno",20.,pas)&&pas.empty());
    verifier(L"Avertissement",6833);
    verifier(L"Warning",3943);
    verifier(L"Advertencia",5704);
    assert(!ui::toile::pasBouton(L"Carnets",20.,pas)&&pas.empty());
    assert(!ui::toile::pasBouton(L"RE\u0301",20.,pas)&&pas.empty());
}

// Les variantes ne suivent pas l'ordre des bits du carnet. Vérifier chaque
// position contre le choix du jeu, avec une seule découverte retirée.
static void verifierPerles(Partie& jeu){
    auto& l=jeutrip::livre();
    const auto avant=l;
    l={};
    l.lieux=2047u;l.gardiens=1023u|(1u<<18);
    ui::Etat e;
    e.ecran=ui::Ecran::Pause;e.avertissement=avertissement::Carnet;
    auto image=[&](){
        ui::Hud h;
        const auto* p=h.dessiner(956,440,e,jeu);
        assert(p);
        return std::vector<std::uint8_t>(p,p+956*440*4);
    };
    const auto complet=image();
    auto caseRetiree=[&](unsigned& masque,int id,int colonne,int produit,int rang){
        assert(id>=0&&id<19&&(masque>>id&1u));
        masque^=1u<<id;
        const auto partiel=image();
        masque^=1u<<id;
        const int x=42+148*colonne+18*rang,y=124+53*produit;
        bool different=false;
        for(int j=y-3;j<=y+3;++j)for(int i=x-3;i<=x+3;++i){
            const auto k=4*(j*956+i);
            different|=complet[k]!=partiel[k];
        }
        assert(different);
    };
    int precedent=-1,rang=0;
    for(int genre=1;genre<4;++genre)for(int v=0;v<trip::kTableaux[genre];++v){
        const int produit=int(trip::produit(trip::Genre(genre),v));
        if(produit!=precedent)rang=0;
        precedent=produit;
        caseRetiree(l.lieux,nuit::indiceLieu(genre,v),0,produit,rang++);
    }
    for(int g=0;g<5;++g){
        const auto produit=trip::Produit(g);
        const bool variantes=produit==trip::Produit::Datura;
        for(int i=0;i<(variantes?3:2);++i){
            const int id=jeutrip::gardienDe(produit,variantes?i:0,-1,i?.75f:.25f);
            caseRetiree(l.gardiens,id,1,g,i);
        }
    }
    assert(image()==complet);
    l=avant;
}

int main(){
    verifierBoutons();
    verifierConsignes();
    using namespace ui;
    namespace av=avertissement;
#ifdef TRIP_REFERENCE_MAC
    for (bool gras:{false,true}) for (double taille:{10.,18.,22.,46.,96.}) {
        constexpr std::string_view texte="Échap • PAUSE";
        const auto m=toile::ferro_mesure(texte.data(),texte.size(),taille,gras);
        const auto ligne=toile::ferro_ligne(m.largeur,taille,gras);
        assert(m.largeur>0 && ligne.largeur==m.largeur);
        assert(std::abs(m.haut-ligne.haut)<.01 && std::abs(m.bas-ligne.bas)<.01);
    }
#endif
    Partie jeu{ERicocheyBareme::Ferro};
    Hud hud;
    Etat e;
    if(!jeu.demarrerTrip())return 1;
    trip::courant().sortie=1;
    auto& a=jeu.aventureEssai();
    a.laNuit.heures=3;
    a.laNuit.avance=.25f;
    a.laNuit.souffles=2;
    rencontre::Rencontre gardien;
    rencontre::jouer(0,1,1.f,3,[&](const rencontre::Rencontre& r,const rencontre::Boule&,const rencontre::Vitre&){
        if(!gardien.active()&&r.temps>=4.f)gardien=r;
    });
    assert(gardien.active());
    int vues=0;
#if defined(TRIP_REFERENCE_MAC)
    Menu reference;
    long long somme=0,octets=0,ecartsClic=0,nbClic=0;
#endif
    struct Taille{int w,h;double dpi;};
    for(auto [w,h,dpi]:{Taille{956,440,1.},Taille{440,956,1.},Taille{400,330,1.},Taille{1760,1136,2.}}){
        auto voir=[&](Ecran ecran,int panneau=av::Absent){
            e.ecran=ecran;e.avertissement=panneau;
            hud.relacher();hud.effacerFocus();
            auto p=hud.dessiner(w,h,e,jeu,dpi);
            const auto signature=hud.revision();
            assert(signature && p && hud.dessiner(w,h,e,jeu,dpi)==p);
            assert(hud.revision()==signature);
            int visibles=0;
            for(int i=0;i<w*h;++i){
                auto q=p+4*i;
                assert(q[0]<=q[3]&&q[1]<=q[3]&&q[2]<=q[3]);
                if(panneau)assert(q[3]==255);
                visibles+=q[3]>0;
            }
            assert(visibles>0 && (ecran!=Ecran::Jeu || visibles<w*h/2));
#if defined(TRIP_REFERENCE_MAC)
            std::vector<std::uint8_t> v(w*h*4);
            auto espace=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
            auto ctx=CGBitmapContextCreate(v.data(),w,h,8,w*4,espace,
                std::uint32_t(kCGBitmapByteOrder32Little)|kCGImageAlphaPremultipliedFirst);
            CGColorSpaceRelease(espace);
            CGContextTranslateCTM(ctx,0,h);CGContextScaleCTM(ctx,dpi,-dpi);
            CGContextSetLineJoin(ctx,kCGLineJoinRound);CGContextSetLineCap(ctx,kCGLineCapRound);
            reference.dessiner(ctx,w/dpi,h/dpi,e,jeu);
            CGContextRelease(ctx);
            long long delta=0;
            for(std::size_t i=0;i<v.size();++i)delta+=std::abs(int(p[i])-v[i]);
            somme+=delta;octets+=v.size();
            int ecarts=0;
            for(int y=1;y<h;y+=4)for(int x=1;x<w;x+=4){
                auto ca=hud.clic(x,y),cb=reference.clic(x/dpi,y/dpi);
                if(ca.action!=cb.action||ca.valeur!=cb.valeur)++ecarts;
                ++nbClic;
            }
            if(ecarts||double(delta)/v.size()>1.)
                std::printf("%dx%d vue=%d panneau=%d langue=%d, écart %.3f, clics différents %d\n",w,h,int(ecran),panneau,e.langue,double(delta)/v.size(),ecarts);
            if(ecran==Ecran::Pause && !panneau){
                assert(!ecarts);
                assert(double(delta)/v.size()<1.5);
            }
            ecartsClic+=ecarts;
#endif
            ++vues;
        };
        for(int langue=0;langue<3;++langue){
            e.langue=e.langueAvertissement=langue;
            voir(Ecran::Titre);
            assert(hud.tabuler(e.ecran,1)&&hud.confirmerFocus(e.ecran).action==Action::Options);
            assert(hud.tabuler(e.ecran,1)&&hud.confirmerFocus(e.ecran).action==Action::Quitter);
            assert(hud.tabuler(e.ecran,-1)&&hud.confirmerFocus(e.ecran).action==Action::Options);
            assert(hud.tabuler(e.ecran,-1)&&hud.confirmerFocus(e.ecran).action==Action::Jouer);
            for(int page=0;page<3;++page){e.onglet=page;voir(Ecran::Options);}
            voir(Ecran::Pause,av::AvantDeJouer);
            assert(hud.tabuler(e.ecran,1)&&hud.confirmerFocus(e.ecran).valeur==av::Jouer);
            assert(hud.tabuler(e.ecran,-1)&&hud.confirmerFocus(e.ecran).valeur==av::JouerConfort);
            voir(Ecran::Pause,av::Relu);
            assert(hud.tabuler(e.ecran,1)&&hud.confirmerFocus(e.ecran).valeur==av::Fermer);
            voir(Ecran::Pause,av::Carnet);
            assert(hud.tabuler(e.ecran,1)&&hud.confirmerFocus(e.ecran).valeur==av::Fermer);
            voir(Ecran::Pause);
            const auto simple=hud.revision();
            assert(hud.tabuler(e.ecran,-1)&&hud.confirmerFocus(e.ecran).action==Action::Confort);
            assert(hud.dessiner(w,h,e,jeu,dpi)&&hud.revision()!=simple);
            const auto surligne=hud.revision();
            hud.effacerFocus();
            assert(hud.dessiner(w,h,e,jeu,dpi)&&hud.revision()!=surligne);
            const auto sansFocus=hud.revision();
            e.confort=!e.confort;
            assert(hud.dessiner(w,h,e,jeu,dpi)&&hud.revision()!=sansFocus);
            e.confort=!e.confort;
            voir(Ecran::Jeu);
            assert(!hud.tabuler(e.ecran,1));
            const double x=w*(h>w?220./440.:900./956.),y=h*(h>w?795./956.:31./440.);
            assert(hud.presser(x,y).action==Action::Pause);
            assert(hud.clic(w/2,h/2).action==Action::Aucune);
            // Le décor reste visible pendant l’arrivée. Ensuite la jauge
            // apparaît et le nom de la fiche ne change aucun pixel.
            auto pixels=[&]{
                Hud couche;
                const auto* p=couche.dessiner(w,h,e,jeu,dpi);
                return std::vector<std::uint8_t>(p,p+4*w*h);
            };
            const auto vide=pixels();
            e.demoTrip=true;
            const auto demo=pixels();
            assert(demo!=vide);
            // Seul le cartouche et le bouton de pause doivent changer.
            const auto milieu=(h/2)*w*4;
            assert(std::equal(vide.begin()+milieu,vide.begin()+milieu+w*4,demo.begin()+milieu));
            e.demoTrip=false;
            a.boss=gardien;
            a.boss.phase=rencontre::Rencontre::Arrive;
            a.boss.depuis=.75f;
            // L’indicateur de l’étape annonce le duel dès l’arrivée.
            // Le décor et le reste de la toile restent intacts.
            const auto arrivee=pixels();
            assert(arrivee!=vide);
            const int droite=130*w/(h>w?440:956)+1,bas=56*h/(h>w?956:440)+1;
            for(int y=0;y<h;++y){
                const int debut=4*(y*w+(y<bas?droite:0));
                assert(std::equal(vide.begin()+debut,vide.begin()+4*(y+1)*w,arrivee.begin()+debut));
            }
            a.boss=gardien;
            voir(Ecran::Jeu);
            const auto jauge=pixels();
            assert(jauge!=vide&&jauge!=arrivee);
            auto fiche=*gardien.fiche;
            for(auto& nom:fiche.nom)nom="TEST";
            a.boss.fiche=&fiche;
            assert(pixels()==jauge);
            a.boss={};
            voir(Ecran::Fin);
            assert(hud.tabuler(e.ecran,-1)&&hud.confirmerFocus(e.ecran).action==Action::Menu);
            assert(hud.tabuler(e.ecran,-1)&&hud.confirmerFocus(e.ecran).action==Action::Rejouer);
        }
    }
    verifierPerles(jeu);
    verifierAlpha();
    assert(!hud.dessiner(0,0,e,jeu)&&hud.clic(0,0).action==Action::Aucune);
    std::printf("Toile, alpha et navigation : %d vues.\n",vues);
#if defined(TRIP_REFERENCE_MAC)
    std::printf("Toile portable (Rust et CoreText) et référence Mac : écart absolu moyen %.4f/255, %lld écarts sur %lld clics.\n",double(somme)/octets,ecartsClic,nbClic);
#endif
}

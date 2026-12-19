#include "FormatFenetre.hpp"
#include "Partie.hpp"
#include "Scene.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using namespace formatfenetre;
    const auto petit=proposer({1100,690},{604,327},true);
    // L'ancien plan appliquait ensuite min(400,604) sur X : 400×327,
    // donc D ne changeait parfois pas l'orientation de son propre bouton.
    assert(petit.contenu.largeur<petit.contenu.hauteur&&petit.contenu.hauteur<=327);
    for(const auto disponible:{Taille{1248,788},Taille{770,460},Taille{604,327}}){
        auto t=Taille{1100,690};
        for(bool vertical:{true,false,true}){
            const auto v=proposer(t,disponible,vertical);
            assert(portrait(v.contenu)==vertical&&v.contenu.largeur<=disponible.largeur&&
                   v.contenu.hauteur<=disponible.hauteur&&v.contenu.hauteur>2.&&v.contenu.largeur>2.);
            assert(v.minimum.largeur<=v.contenu.largeur&&v.minimum.hauteur<=v.contenu.hauteur);
            t=v.contenu;
        }
    }
    const auto ecranLat=centrer({-1080.,80.},{1080.,450.},{280.,420.});
    assert(ecranLat.x==-680.&&ecranLat.y==95.); // marge/panneau de l'écran utilisé
    assert(figeMonde(true,false)&&figeMonde(false,true)&&!figeMonde(false,false));

    for(auto initial:{Taille{1100,690},Taille{440,680},Taille{960,540}})for(bool rapide:{false,true}){
        Partie p,temoin,ancien;
        assert(p.demarrerVoyage()&&temoin.demarrerVoyage()&&ancien.demarrerVoyage());
        for(auto* q:{&p,&temoin,&ancien}){
            q->fenetre(initial.largeur,initial.hauteur);q->croisiereRapide(rapide);
        }
        const auto monde=p.monde();
        auto fenetre=initial;
        int contacts=0,apresRotation=0,prises=0,visibles=0,billes=0,cibles=0;
        bool divergente=false;
        for(int i=0;i<6200&&!p.perdu();++i){
            if(i==32||i==1120||i==1840){
                const bool vertical=!portrait(fenetre);
                fenetre=proposer(fenetre,i==1840?Taille{604,327}:Taille{1250,788},vertical).contenu;
                const auto empreinte=p.trajectoireQA();
                if(!figeMonde(true,i==1120))p.fenetre(fenetre.largeur,fenetre.hauteur);
                ancien.fenetre(fenetre.largeur,fenetre.hauteur);
                assert(p.trajectoireQA()==empreinte&&p.monde()==monde);
            }
            auto in=temoin.pilote();
            in.bAdvance=!temoin.etat().bBallStuck;in.bBoost=false;
            in.bLaunch=temoin.etat().bBallStuck;
            p.pas(in);temoin.pas(in);ancien.pas(in);
            assert(p.trajectoireQA()==temoin.trajectoireQA()&&p.monde()==monde);
            assert(p.evenements().Num()==temoin.evenements().Num());
            for(int j=0;j<p.evenements().Num();++j){
                const auto a=p.evenements()[j],b=temoin.evenements()[j];
                assert(a.Type==b.Type&&a.Depth==b.Depth&&a.Ball==b.Ball);
                using E=ERicocheySimEvent;
                if(a.Type==E::WallBounce||a.Type==E::PaddleCatch||a.Type==E::GateHit){
                    ++contacts;if(i>1840)++apresRotation;
                }
                prises+=a.Type==E::PowerUp;
            }
            divergente|=ancien.trajectoireQA()!=p.trajectoireQA();
            if(i%71==0&&portrait(fenetre))for(bool confort:{false,true}){
                scene::Scene s;s.construire(p,float(fenetre.largeur),float(fenetre.hauteur),false,confort,
                    nullptr,true,true,true,true,true,true,true,nullptr,true);
                const auto& camera=s.vue;
                const double aspect=fenetre.largeur/fenetre.hauteur;
                const auto marge=[&](double x,double y,double z){
                    const double profondeur=z-camera.oeil.z;
                    if(profondeur<=2.)return 0.;
                    const double u=(x-camera.oeil.x)*camera.projection.z/(profondeur*monde.Y*aspect);
                    const double v=(y-camera.oeil.y)*camera.projection.z/(profondeur*monde.Y);
                    return std::max(std::abs(u),std::abs(v));
                };
                for(const auto& o:s.objets){
                    const auto m=int(o.pose.centre.w);
                    const auto a=o.pose.centre,b=o.pose.taille;
                    if((m==scene::Cadre||m==scene::Verre)&&
                       std::abs(a.z-p.etat().Travel-FRicocheyOriginalArtSpec::PaddleDepth)<.002){
                        const auto gauche=marge(a.x-b.x*.5,a.y-b.y*.5,a.z),droite=marge(a.x+b.x*.5,a.y+b.y*.5,a.z);
                        if(gauche>=1.||droite>=1.)fprintf(stderr,"Cadre %.0fx%.0f→%.0fx%.0f t%lld marges %.3f %.3f oeil=(%.2f %.2f %.2f) foc=%.2f z=%.2f cx=%.2f cy=%.2f confort=%d\n",
                            initial.largeur,initial.hauteur,fenetre.largeur,fenetre.hauteur,(long long)p.etat().Tick,
                            gauche,droite,camera.oeil.x,camera.oeil.y,camera.oeil.z,camera.projection.z,a.z,a.x,a.y,int(confort));
                        assert(gauche<1.&&droite<1.);
                        ++visibles;
                    }
                    if(m==scene::Chrome&&o.forme==scene::Bille&&a.z-camera.oeil.z>2.){
                        assert(marge(a.x,a.y,a.z)<1.);++billes;
                    }
                }
                for(const auto& o:p.stage().Obstacles)if(o.bBreakable&&o.Z+o.Depth*.5-camera.oeil.z>240.){
                    assert(marge(o.X,o.Y,o.Z+o.Depth*.5)<1.);
                    ++cibles;
                }
            }
        }
        printf("Vol %.0fx%.0f (rapide=%d) : %lld pas, %d rebonds/impacts (%d après le dernier D), %d prises ; %d contrôles cadrage de raquette. Ancienne simulation divergente=%d.\n",
            initial.largeur,initial.hauteur,int(rapide),(long long)p.etat().Tick,contacts,apresRotation,prises,visibles,int(divergente));
        printf("Billes %d et cibles %d projetées.\n",billes,cibles);
        assert(divergente&&apresRotation>0&&visibles>20&&billes>20&&cibles>20);
    }
    // Vraie visée normalisée aux coins après bascule d'un monde large.
    Partie main;main.fenetre(1100,690);assert(main.demarrerVoyage());
    const auto viewport=petit.contenu;
    for(double x:{.025,.975})for(double y:{.025,.975}){
        FRicocheyInputFrame in{};
        Partie::souris(in,x*viewport.largeur,y*viewport.hauteur,viewport.largeur,viewport.hauteur);
        for(int i=0;i<50;++i)main.pas(in);
        const auto& e=main.etat();
        assert(std::abs(e.Paddle.X)>.85&&std::abs(e.Paddle.Y)>.85);
        assert((e.Paddle.X>0.)==(x>.5)&&(e.Paddle.Y>0.)==(y<.5));
        const auto oeil=main.vueSecurisee(true);
        const auto monde=main.monde();
        const double z=e.Travel+FRicocheyOriginalArtSpec::PaddleDepth-oeil.z;
        const double aspect=viewport.largeur/viewport.hauteur;
        const auto f=focaleAffichee(main.focale(true),aspect,monde.X,monde.Y,oeil.x,oeil.y,z);
        const auto marge=[&](double centre,double oeil,double portee,double facteur){
            return std::abs(centre-oeil)*f/(z*monde.Y*facteur)+portee*f/(z*monde.Y*facteur);
        };
        const auto demi=main.demiRaquette();
        assert(marge(e.Paddle.X*(monde.X-demi),oeil.x,demi,aspect)<1.);
        assert(marge(-e.Paddle.Y*(monde.Y-demi),oeil.y,demi,1.)<1.);
    }
    puts("Pointeur aux quatre coins du portrait compact : axes corrects, raquette entièrement visible.");

}

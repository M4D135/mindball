#include "BossVoyage.hpp"
#include "Partie.hpp"
#include "RicocheyAutoPilotBrain.h"
#include "RicocheyOriginalArtSpec.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <iomanip>

// Pilote de qualification, jamais activé par le jeu. Le candidat ne peut agir
// que via la souris et Avancer ; aucun changement de balle, vie, vitesse ou
// distance. On limite même le déplacement de la raquette à la vitesse humaine
// déjà employée par la démonstration (2 600 cm/s).
namespace {
constexpr float dt=1.f/120.f;
constexpr float r=FRicocheyOriginalArtSpec::BallGameplayRadius;
constexpr float vitesseMax=FRicocheyAutoPilotBrain::HumanPaddleSpeed;
struct Intention { float x=0,y=0; bool avance=true; };
FRicocheyInputFrame souris(const Partie& p,Intention aim={}){
    const auto& e=p.etat();const auto w=p.monde();
    auto course=[&](double demi){return std::max(40.0,demi-double(p.demiRaquette()));};
    const FVector2D limite(course(w.X),course(w.Y));
    auto dest=[&](double taille,double pos,double vitesse,float offset){
        return std::clamp((pos+vitesse*dt)*std::max(40.,taille-r)-offset,-course(taille),course(taille));
    };
    const FVector2D cible(dest(w.X,e.Ball.X,e.BallVelocity.X,aim.x),dest(w.Y,e.Ball.Y,e.BallVelocity.Y,aim.y));
    const FVector2D origine(e.Paddle.X*limite.X,e.Paddle.Y*limite.Y);
    auto delta=cible-origine;
    double d=std::hypot(delta.X,delta.Y);
    if(d>vitesseMax*dt)delta*=vitesseMax*dt/d;
    FRicocheyInputFrame i{};
    i.bPaddleAbsolute=true;i.bAdvance=aim.avance;
    i.PaddleX=float((origine.X+delta.X)/limite.X);i.PaddleY=float((origine.Y+delta.Y)/limite.Y);
    return i;
}

bool rebondBientot(const Partie& p){
    const auto& e=p.etat();
    return !e.bBallStuck&&e.BallDepthVelocity<0&&e.BallDepth<110.f;
}
bool estCible(const Partie& p,int i){
    return i>=0&&i<p.stage().Obstacles.Num()&&p.stage().Obstacles[i].bBreakable;
}
int casses(const Partie& p,bool boss){
    return boss?p.noyauxDetruits():p.ciblesArcade();
}

Intention viserUnRenvoi(const Partie& p,bool boss,unsigned numero){
    const auto& e=p.etat();
    const int avant=casses(p,boss), stade=e.Stage,vies=e.Lives;
    Intention mieux;
    float meilleur=-1e9;
    // Choisit une zone de contact plausible à l'approche du seul premier
    // renvoi. Chaque évaluation effectue un vrai pas avec la même souris.
    for(int y=-5;y<=5;++y)for(int x=-8;x<=8;++x){
        const Intention v{float(x)*10.f,float(y)*13.f,true};
        auto q=p;
        bool reparti=false,contact=false;
        for(int k=0;k<260;++k){
            const auto in=souris(q,reparti?Intention{}:v);
            q.pas(in);
            if(q.etat().Lives<vies||q.perdu()||q.etat().Stage!=stade)break;
            if(q.impactObstacle()>=0&&estCible(q,q.impactObstacle()))contact=true;
            for(const auto& hit:q.contactsVisuels())
                if(hit.genre!=ContactVisuel::Porte)contact=true;
            if(casses(q,boss)>avant||q.victoire()){
                const float note=2120.f-k-.0002f*(std::abs(v.x)+std::abs(v.y));
                if(note>meilleur){meilleur=note;mieux=v;}break;
            }
            if(q.etat().BallDepthVelocity>0)reparti=true;
            if(reparti&&q.etat().BallDepthVelocity<0){
                const float note=(contact?1000.f-k:-200.f)+
                    .003f*float(((x+18)*47+(y+17)*97+numero*11)%67);
                if(note>meilleur){meilleur=note;mieux=v;}break;
            }
        }
    }
    return mieux;
}

// Comparaison sur la même entrée de jeu: aucun changement du pilote ni
// des états qui règlent les contacts, les portes et les pouvoirs.
void comparer(const Partie& a,const Partie& b) {
    const auto& x=a.etat();const auto& y=b.etat();
    assert(a.trajectoireQA()==b.trajectoireQA());
    assert(x.Travel==y.Travel&&x.Speed==y.Speed&&x.StageTime==y.StageTime&&x.Lives==y.Lives&&
           x.Ball.X==y.Ball.X&&x.Ball.Y==y.Ball.Y&&x.BallDepth==y.BallDepth&&
           x.BallDepthVelocity==y.BallDepthVelocity&&x.Combo==y.Combo&&x.ComboTimer==y.ComboTimer&&
           x.bShield==y.bShield&&x.ScoreMultiplierTime==y.ScoreMultiplierTime&&
           x.GlueArmTime==y.GlueArmTime&&x.FastTime==y.FastTime&&x.PierceTime==y.PierceTime&&
           x.FogTime==y.FogTime&&x.bBallStuck==y.bBallStuck&&x.PaddleBonusScale==y.PaddleBonusScale&&
           a.noyauxDetruits()==b.noyauxDetruits()&&a.victoire()==b.victoire()&&a.perdu()==b.perdu());
    const auto& e=a.evenements();const auto& f=b.evenements();
    assert(e.Num()==f.Num());
    for(int k=0;k<e.Num();++k)assert(e[k].Type==f[k].Type&&e[k].Aux==f[k].Aux&&
        e[k].Strength==f[k].Strength&&e[k].Depth==f[k].Depth&&e[k].Ball.X==f[k].Ball.X&&e[k].Ball.Y==f[k].Ball.Y);
}
struct Rapport{int pas=0,renvois=0,pertes=0,contacts=0;};
struct Trace {
    std::ifstream lecture;
    std::ofstream ecriture;
    Trace(const char* fichier,bool relire){
        if(!fichier)return;
        if(relire)lecture.open(fichier);
        else ecriture.open(fichier);
        if(!lecture.is_open()&&!ecriture.is_open())throw std::runtime_error("Trace inaccessible.");
    }
    bool relit() const {return lecture.is_open();}
    FRicocheyInputFrame commande(FRicocheyInputFrame i={}){
        if(relit()) {
            int avance=0,relance=0;
            if(!(lecture>>i.PaddleX>>i.PaddleY>>avance>>relance)||
                !std::isfinite(i.PaddleX)||!std::isfinite(i.PaddleY)||
                std::abs(i.PaddleX)>1.f||std::abs(i.PaddleY)>1.f||
                (avance!=0&&avance!=1)||(relance!=0&&relance!=1))
                throw std::runtime_error("Trace tronquée ou commande invalide.");
            i.bPaddleAbsolute=true;i.bAdvance=avance!=0;i.bLaunch=relance!=0;
        }
        if(ecriture)ecriture<<std::setprecision(9)<<i.PaddleX<<' '<<i.PaddleY<<' '<<i.bAdvance<<' '<<i.bLaunch<<'\n';
        return i;
    }
    bool epuisementExact(){return !relit()||bool((lecture>>std::ws).eof());}
};
bool arene(int variante,int w,int h,const char* chemin,bool relire=false){
    Partie p, bas{ERicocheyBareme::Ferro};
    // Fixe le décor AVANT le départ normalement initialisé. Aucun appel
    // aux poses QA ou à un reset de la bille pour gagner le duel.
    assert(p.demarrer(ERicocheyRunMode::Episode1,49));
    p.fenetre(w,h);
    p.sectionCoqueQA(bossvoyage::fabriquer(variante));
    assert(bas.demarrer(ERicocheyRunMode::Episode1,49));
    bas.fenetre(w,h);bas.sectionCoqueQA(bossvoyage::fabriquer(variante));
    const int requis=bossvoyage::requis(p.stage());
    assert(p.etat().Travel==0&&p.stage().Gates[0].Holes.IsEmpty());
    Trace trace(chemin,relire);
    bool cibleValidee=false,vuPorteEnCours=false,vuePleine=false,visiteApres=false;
    int brises=0,dernierVol=-1;
    Intention plan{};
    Rapport comptage;
    for(int t=0;t<120*90&&!p.victoire()&&!p.perdu();++t){
        const auto e=p.etat();
        if(!trace.relit()){
            if(rebondBientot(p)&&e.Volleys!=dernierVol&&brises<requis){
                plan=viserUnRenvoi(p,true,e.Volleys);dernierVol=e.Volleys;
            }else if(!rebondBientot(p)){plan={};}
        }
        const auto i=trace.commande(souris(p,plan));
        assert(!i.bGodMode&&std::abs(i.PaddleX)<=1.f&&std::abs(i.PaddleY)<=1.f);
        p.pas(i);bas.pas(i);comparer(p,bas);
        comptage.pas=t+1;comptage.pertes+=std::max(0,e.Lives-p.etat().Lives);
        comptage.contacts+=p.impactObstacle()>=0?1:0;
        comptage.renvois+=p.etat().Volleys>e.Volleys;
        const int maintenant=p.noyauxDetruits();
        if(maintenant!=brises){
            brises=maintenant;
            printf("  %s %dx%d : module %d/%d à %.2fs, vies %d.\n",
                   bossvoyage::nom(variante),w,h,maintenant,requis,(t+1)/120.f,p.etat().Lives);
        }
        const auto& trous=p.stage().Gates[0].Holes;
        if(brises<requis){
            assert(trous.IsEmpty()&&p.etat().Travel<=bossvoyage::butVol+.01);
            vuePleine|=p.etat().Travel>=bossvoyage::butVol-2.f;
        }else{
            cibleValidee=true;
            if(trous.Num()&&trous[0].Width<2*p.monde().X+7.5)vuPorteEnCours=true;
            visiteApres|=p.etat().Travel>bossvoyage::positionPorte+bossvoyage::epaisseurPorte+1;
        }
    }
    printf("Duel %s %dx%d : victoire %d, %d/%d modules, %.2fs, %d renvois, %d impacts, %d pertes ; verrou/animation/franchi %d/%d/%d.\n",
           bossvoyage::nom(variante),w,h,int(p.victoire()),brises,requis,comptage.pas/120.f,
           comptage.renvois,comptage.contacts,comptage.pertes,int(vuePleine),int(vuPorteEnCours),int(visiteApres));
    printf("  Barème oracle → FERRO : %d → %d points, trajectoires identiques.\n",p.etat().Score,bas.etat().Score);
    assert(bas.etat().Score*4<p.etat().Score);
    return p.victoire()&&cibleValidee&&vuePleine&&vuPorteEnCours&&visiteApres&&trace.epuisementExact();
}

bool chapitre(int w,int h,const char* chemin,bool relire=false,bool longue=false,bool score300=false){
    Partie p, bas{ERicocheyBareme::Ferro};
    assert(p.demarrerVoyage()&&bas.demarrerVoyage());
    p.fenetre(w,h);bas.fenetre(w,h);
    Trace trace(chemin,relire);
    // L'ouverture est la vraie campagne, pas l'arène d'essai.
    assert(p.etat().Stage==0&&p.etat().Travel==0&&p.nbStages()==160);
    int dernierVol=-1,derniereSection=0,pertes=0,portes=0,t=0;
    Intention plan{};
    int relances=0,bossFranchis=0,dernierChoix=-120,debutDuel=-1,derniersModules=-1;
    bool ouvertureAnimee=false;
    for(;t<120*60*(score300?5:longue?83:13)&&!p.perdu()&&!p.victoire()&&
         (score300||longue||p.chapitreVoyage(p.etat().Stage)<1);++t){
        const auto avant=p.etat();
        const bool duel=bossvoyage::estBoss(p.stage());
        const int ciblesDuel=duel?bossvoyage::requis(p.stage()):0;
        const int casseDuel=duel?p.noyauxDetruits():0;
        if(duel){
            if(debutDuel<0){
                debutDuel=t;derniersModules=-1;ouvertureAnimee=false;
                printf("  Duel dans la section %d (%s), début à %.1fs.\n",avant.Stage,p.stage().Name.c_str(),t/120.);
            }
            if(casseDuel!=derniersModules){
                derniersModules=casseDuel;
                printf("  Cibles %d/%d à %.2fs ; vies %d.\n",casseDuel,ciblesDuel,(t-debutDuel)/120.,avant.Lives);
            }
            if((t-debutDuel)%600==0)
                printf("  Télémétrie du duel : %.1fs, navette %.1f, bille %.1f, vitesse bille %.1f, volées %d.\n",
                       (t-debutDuel)/120.,avant.Travel,avant.BallDepth,avant.BallDepthVelocity,avant.Volleys);
            if(t-debutDuel>120*160){
                printf("  Duel non résolu en 160s ; position %.1f ; vies %d ; volées %d.\n",avant.Travel,avant.Lives,avant.Volleys);
                break;
            }
        }
        const bool arme=duel?casseDuel<ciblesDuel:p.ancreVoyage(0)&&!p.sortieArcade();
        FRicocheyInputFrame in{};
        if(!trace.relit()&&(duel||p.ancreVoyage(0))){
            if(rebondBientot(p)&&avant.Volleys!=dernierVol&&arme&&t-dernierChoix>=15){
                plan=viserUnRenvoi(p,duel,avant.Volleys);dernierVol=avant.Volleys;dernierChoix=t;
            }else if(!rebondBientot(p)){plan={};}
            in=souris(p,plan);
        }else if(!trace.relit()){
            // Vise avec l'aide de base, mais garde Q tenu. Contrairement au
            // pilote prudent de la démonstration ce scénario ne retient pas
            // l'avance pendant d'interminables rebonds contre une même porte.
            in=p.pilote();in.bBoost=false;in.bAdvance=true;
            if(avant.bBallStuck){in.bLaunch=true;in.bAdvance=false;}
        }
        in=trace.commande(in);
        relances+=in.bLaunch;
        assert(!in.bGodMode);
        p.pas(in);bas.pas(in);comparer(p,bas);
        if(duel&&p.etat().Stage==avant.Stage){
            const auto& trous=p.stage().Gates[0].Holes;
            if(p.noyauxDetruits()<ciblesDuel){
                assert(p.etat().Travel<=bossvoyage::butVol+.01);
                assert(trous.IsEmpty());
            }else if(trous.Num()&&trous[0].Width<2*p.monde().X+7.5)ouvertureAnimee=true;
        }
        pertes+=std::max(0,avant.Lives-p.etat().Lives);
        for(const auto& ev:p.evenements())portes+=ev.Type==ERicocheySimEvent::GatePass;
        if(p.etat().Stage!=derniereSection){
            assert(p.etat().Stage==derniereSection+1&&p.etat().Travel>=0&&p.etat().Travel<18.f);
            assert(p.etat().Tick==avant.Tick+1&&p.etat().Lives==avant.Lives);
            derniereSection=p.etat().Stage;
            dernierVol=-1;plan={};debutDuel=-1;
            if(duel){assert(casseDuel==ciblesDuel&&ouvertureAnimee);++bossFranchis;}
            if(!longue||duel||p.ancreVoyage(p.chapitreVoyage(derniereSection)))
                printf("  Voyage %dx%d, section %d à %.1fs, vies %d.\n",w,h,derniereSection,t/120.,p.etat().Lives);
        }
    }
    printf("Voyage %dx%d : chapitre %d, section %d (%s), profondeur %.1f, %d portes validées, %.2fs, %d pertes, %d relances, %d boss.\n",
           w,h,p.chapitreVoyage(p.etat().Stage)+1,derniereSection,p.stage().Name.c_str(),p.etat().Travel,portes,t/120.f,pertes,relances,bossFranchis);
    printf("Barème Oracle → FERRO : %d → %d points, état physique et événements identiques.\n",p.etat().Score,bas.etat().Score);
    if(score300)return t==36000&&bas.etat().Score*8<p.etat().Score;
    const bool termine=longue?p.victoire()&&bossFranchis==3:p.chapitreVoyage(p.etat().Stage)>=1;
    return termine&&!p.perdu()&&trace.epuisementExact();
}
}

int main(int argc,char** argv){
#ifdef _WIN32
    // UCRT refuse la taille nulle pour un flux tamponné. Ne pas quitter
    // en fast-fail avant le tout premier pas du banc.
    std::setvbuf(stdout,nullptr,_IONBF,0);
#else
    std::setvbuf(stdout,nullptr,_IOLBF,0);
#endif
    const int mode=argc>1?std::stoi(argv[1]):-2;
    const bool portrait=argc>2&&std::string(argv[2])=="compact";
    const char* trace=argc>3?argv[3]:nullptr;
    const int w=portrait?440:1100,h=portrait?680:690;
    const bool relire=argc>4&&std::string(argv[4])=="rejouer";
    printf("Qualification Voyage : mode %d, cadre %dx%d.\n",mode,w,h);
    if(mode==-4)return chapitre(w,h,trace,relire,false,true)?0:1;
    if(mode==-1||mode==-3)return chapitre(w,h,trace,relire,mode==-3)?0:1;
    if(mode>=0&&mode<3)return arene(mode,w,h,trace,relire)?0:1;
    bool ok=true;
    for(int v=0;v<3;++v)for(bool p:{false,true})ok=arene(v,p?440:1100,p?680:690,nullptr)&&ok;
    // Le premier raccord d'ensemble : l'ancre 0 puis les 25 vraies sections.
    for(bool p:{false,true})ok=chapitre(p?440:1100,p?680:690,nullptr)&&ok;
    // Régression indispensable : seul l'enchaînement réel des boss révèle
    // un tick d’ouverture reporté d'une manche à l’autre (compact spectral).
    for(bool p:{false,true})ok=chapitre(p?440:1100,p?680:690,nullptr,false,true)&&ok;
    return ok?0:1;
}

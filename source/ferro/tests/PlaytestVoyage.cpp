#include "BossVoyage.hpp"
#include "ChampRaquetteAudit.hpp"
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
    bool avecBoost;
    Trace(const char* fichier,bool relire,bool boost=false):avecBoost(boost){
        if(!fichier)return;
        if(relire)lecture.open(fichier);
        else ecriture.open(fichier);
        if(!lecture.is_open()&&!ecriture.is_open())throw std::runtime_error("Trace inaccessible.");
    }
    bool relit() const {return lecture.is_open();}
    FRicocheyInputFrame commande(FRicocheyInputFrame i={}){
        if(relit()) {
            int avance=0,relance=0,boost=0;
            if(!(lecture>>i.PaddleX>>i.PaddleY>>avance>>relance)||(avecBoost&&!(lecture>>boost))||
                !std::isfinite(i.PaddleX)||!std::isfinite(i.PaddleY)||
                std::abs(i.PaddleX)>1.f||std::abs(i.PaddleY)>1.f||
                (avance!=0&&avance!=1)||(relance!=0&&relance!=1)||(boost!=0&&boost!=1))
                throw std::runtime_error("Trace tronquée ou commande invalide.");
            i.bPaddleAbsolute=true;i.bAdvance=avance!=0;i.bLaunch=relance!=0;i.bBoost=boost!=0;
        }
        if(ecriture){
            ecriture<<std::setprecision(9)<<i.PaddleX<<' '<<i.PaddleY<<' '<<i.bAdvance<<' '<<i.bLaunch;
            if(avecBoost)ecriture<<' '<<i.bBoost;
            ecriture<<'\n';
        }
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

// Qualificateur isolé : compare des entrées possibles sur des copies du
// vrai état. Il ne modifie ni une raquette ni un mouvement de balle.
struct PrevisionChamp {
    struct Plan {int retenue=0;bool turbo=false;float x=0,y=0;};
    Plan plan{};
    int age=1000,decisions=0,attentes=0;
    bool vise=false,prudent=false,fenetreEntree=false,surveilleObstacles=false;
    std::vector<FRicocheyInputFrame> fenetre;
    std::size_t suivant=0;
    int essaisFenetre=0,fenetresValidees=0;
    double porteAGuider=-1.;
    int stageFenetre=-1,delaiFenetre=0;
    static bool dansSas(const Partie& p,double marge){
        const auto z=p.etat().Travel;
        for(const auto& [niveau,origine]:{std::pair{&p.stage(),0.},std::pair{p.suivant(),double(p.stage().Span)}}){
            if(!niveau)continue;
            for(const auto& g:niveau->Gates){
                const auto a=origine+g.Z,b=a+std::clamp(g.Thickness,40.f,700.f);
                if(z>=a-marge&&z<=b+6.)return true;
            }
        }
        return false;
    }
    static FRicocheyInputFrame commande(const Partie& p,Plan v,int pas,bool viser){
        auto in=p.pilote();
        if(viser&&p.etat().BallDepthVelocity<0&&p.etat().BallDepth<160.)
            in=souris(p,{v.x,v.y,true});
        in.bAdvance=pas>=v.retenue;
        in.bBoost=in.bAdvance&&v.turbo&&dansSas(p,12.);
        if(p.etat().bBallStuck){in.bAdvance=in.bBoost=false;in.bLaunch=true;}
        return in;
    }
    std::optional<FRicocheyInputFrame> fenetreSure(const Partie& p){
        if(!fenetreEntree)return {};
        if(suivant<fenetre.size())return fenetre[suivant++];
        const auto v=p.etat();
        if(v.bBallStuck)return {};
        const auto z=v.Travel;
        const double frein=v.Speed*v.Speed/(2.*1300.)+24.;
        double debut=1e30,fin=0.;
        for(const auto& g:p.stage().Gates)if(g.Z>=z+2.&&g.Z<debut){
            debut=g.Z;fin=g.Z+std::clamp(g.Thickness,40.f,700.f)+10.;
        }
        if(surveilleObstacles){
            for(int j=0;j<p.stage().Obstacles.Num();++j){
                if(p.casse(j))continue;
                const auto& b=p.stage().Obstacles[j];
                if(b.Z<z+2.||b.Z>=debut)continue;
                debut=b.Z;fin=b.Z+b.Depth+18.;
            }
        }
        if(debut-z>std::max(190.,frein+85.))return {};
        if(stageFenetre!=v.Stage||porteAGuider!=debut){delaiFenetre=0;stageFenetre=v.Stage;porteAGuider=debut;}
        if(delaiFenetre>0)--delaiFenetre;
        else{
            ++essaisFenetre;
            constexpr Plan possibles[]={{0,false},{0,true},{18,false},{18,true},{42,false},{42,true},
                {68,false},{68,true},{0,false,-85,0},{0,false,85,0},{0,true,0,-85},{0,true,0,85},
                {32,false,-85,0},{32,false,85,0},{32,true,0,-85},{32,true,0,85}};
            for(auto e:possibles){
                Partie copie=p;
                std::vector<FRicocheyInputFrame> route;
                bool viser=e.x!=0||e.y!=0;
                for(int k=0;k<260;++k){
                    const auto ava=copie.etat();
                    const auto in=commande(copie,e,k,viser);
                    route.push_back(in);copie.pas(in);
                    if(copie.perdu()||copie.etat().Lives<ava.Lives)break;
                    if(copie.etat().Volleys!=ava.Volleys)viser=false;
                    if(copie.etat().Stage!=v.Stage||copie.etat().Travel>=fin){
                        ++fenetresValidees;fenetre=std::move(route);suivant=1;return fenetre.front();
                    }
                }
            }
            delaiFenetre=8;
        }
        // On reste du côté libre en attendant un vrai changement de phase.
        auto in=p.pilote();in.bAdvance=in.bBoost=false;++attentes;
        return in;
    }
    std::vector<FRicocheyInputFrame> repriseService;
    std::size_t pasReprise=0;
    std::optional<FRicocheyInputFrame> chercherService(const Partie& p){
        if(pasReprise<repriseService.size())return repriseService[pasReprise++];
        if(!p.etat().bServiceDiffere)return {};
        const auto m=p.monde();
        auto v=p.etat();
        double rx=std::max(40.,m.X-p.demiRaquette()),ry=std::max(40.,m.Y-p.demiRaquette());
        std::vector<FVector2D> essais{{v.Paddle.X*rx,-v.Paddle.Y*ry},{}};
        for(const auto& [niveau,origine]:{std::pair{&p.stage(),0.},std::pair{p.suivant(),double(p.stage().Span)}}){
            if(!niveau)continue;
            for(const auto& g:niveau->Gates){
                if(origine+g.Z-v.Travel>85.||origine+g.Z+std::clamp(g.Thickness,40.f,700.f)-v.Travel<-85.)continue;
                for(const auto& h:g.Holes){
                    const auto e=FRicocheyLevelPack::EffectiveOpening(h,p.temps()+.26f,m);
                    essais.push_back(FRicocheyLevelPack::OpeningPassCenter(e));
                    essais.emplace_back(e.X,e.Y);
                }
            }
        }
        for(double x:{-.75,-.4,0.,.4,.75})for(double y:{-.75,-.4,0.,.4,.75})essais.emplace_back(rx*x,ry*y);
        for(bool avance:{false,true})for(auto xy:essais){
            auto c=p;std::vector<FRicocheyInputFrame> ordres;
            for(int i=0;i<90;++i){
                auto a=c.etat();FRicocheyInputFrame in{};
                in.bAdvance=avance;in.bPaddleAbsolute=true;
                const double x=a.Paddle.X*rx,y=-a.Paddle.Y*ry;
                in.PaddleX=float((x+std::clamp(xy.X-x,-8.,8.))/rx);
                in.PaddleY=float(-(y+std::clamp(xy.Y-y,-8.,8.))/ry);
                ordres.push_back(in);c.pas(in);
                if(c.perdu()||c.etat().Lives<v.Lives)break;
                if(!c.etat().bServiceDiffere){
                    repriseService=std::move(ordres);pasReprise=1;return repriseService.front();
                }
            }
        }
        return {};
    }
    bool recadrageService=false;
    FRicocheyInputFrame pas(const Partie& p){
        if(recadrageService)if(const auto in=chercherService(p))return *in;
        if(const auto in=fenetreSure(p))return *in;
        const int intervalle=prudent?12:18,horizon=prudent?260:150;
        constexpr Plan essais[]={{0,false},{18,false},{35,false},{60,false},{95,false},
            {0,true},{18,true},{35,true},{60,true},
            {0,false,-65,0},{0,false,65,0},{0,false,0,-65},{0,false,0,65},
            {18,false,-65,0},{18,false,65,0},{35,false,0,-65},{35,false,0,65}};
        const bool dangerRetour=p.etat().BallDepthVelocity<0.&&p.etat().BallDepth<480.;
        if((!dansSas(p,prudent?540.:310.)&&!(prudent&&dangerRetour))||p.etat().bBallStuck){
            age=1000;
            return commande(p,{},0,false);
        }
        if(age>=intervalle){
            ++decisions;
            double meilleur=-1e30;
            const auto v=p.etat();
            for(auto e:essais){
                Partie copie=p;
                int pertes=0,premierePerte=horizon,portes=0;
                bool viser=e.x!=0||e.y!=0;
                for(int k=0;k<horizon;++k){
                    const auto ava=copie.etat();
                    copie.pas(commande(copie,e,k,viser));
                    if(copie.etat().Lives<ava.Lives){
                        pertes+=ava.Lives-copie.etat().Lives;
                        premierePerte=std::min(premierePerte,k);
                    }
                    for(const auto& evt:copie.evenements())portes+=evt.Type==ERicocheySimEvent::GatePass;
                    if(copie.etat().Volleys!=ava.Volleys)viser=false;
                    if(copie.perdu()||copie.victoire()||(!prudent&&copie.etat().Stage!=v.Stage))break;
                }
                const auto& ap=copie.etat();
                const double progression=ap.Stage!=v.Stage?p.stage().Span-v.Travel+100.+(prudent?ap.Travel:0.):ap.Travel-v.Travel;
                const double score=progression + 14.*portes - (prudent?12000.:6000.)*pertes +
                    premierePerte*.15 - e.retenue*.06 - (copie.perdu()?40000.:0.);
                if(score>meilleur){meilleur=score;plan=e;}
            }
            age=0;vise=plan.x!=0||plan.y!=0;
        }
        auto in=commande(p,plan,age++,vise);
        attentes+=!in.bAdvance&&!in.bLaunch;
        return in;
    }
};
// Part de la vraie progression, en amont d'une menace reproductible.
// Chaque branche simule de vraies commandes. Ni pose, capsule ni reprise
// forcée. À marges égales on garde la première branche à vies maximales.
bool eprouverObstacle(const Partie& original,std::vector<FRicocheyInputFrame>* resultat=nullptr,bool privilegieSurvie=false){
    using E=ERicocheySimEvent;
    int meilleuresVies=-1;
    std::vector<FRicocheyInputFrame> meilleur;
    for(int attente:{0,24,48,72,100,150,210,270,330,420,550}){
        Partie p=original;
        PrevisionChamp strategie;
        strategie.prudent=strategie.fenetreEntree=strategie.surveilleObstacles=true;
        champraquette::Resultat audit;
        unsigned prises=0,portes=0;
        std::vector<FRicocheyInputFrame> commandes;
        for(int k=0;k<120*180&&!p.victoire()&&!p.perdu();++k){
            const auto v=p.etat();const auto s=p.stage();
            auto in=strategie.pas(p);
            if(k<attente){in=p.pilote();in.bAdvance=in.bBoost=false;if(v.bBallStuck)in.bLaunch=true;}
            assert(!in.bGodMode);
            commandes.push_back(in);
            p.pas(in);champraquette::lire(audit,p,v,s,"Diagnostic obstacle portrait");
            for(const auto& evt:p.evenements()){prises+=evt.Type==E::PaddleCatch;portes+=evt.Type==E::GatePass;}
            if(p.etat().Stage>original.etat().Stage&&!p.perdu()&&!audit.opaque&&!audit.ligneOpaque){
                printf("Séquence depuis z %.3f, section %d→%d, tick initial %lld, %.2f sec ; vies %d→%d ; %u prises %u portes. Attente initiale %d ticks. Aucun retour opaque.\n",
                       original.etat().Travel,original.etat().Stage+1,p.etat().Stage+1,
                       (long long)original.etat().Tick,(k+1)/120.,original.etat().Lives,p.etat().Lives,prises,portes,attente);
                if(!privilegieSurvie){if(resultat)*resultat=std::move(commandes);return true;}
                if(p.etat().Lives>meilleuresVies){meilleuresVies=p.etat().Lives;meilleur=std::move(commandes);}
                break;
            }
        }
        if(p.etat().Stage==original.etat().Stage)printf("Diagnostic depuis le snapshot : attente %d, arrêt section %d z %.3f, vies %d.\n",attente,p.etat().Stage+1,p.etat().Travel,p.etat().Lives);
    }
    if(resultat&&meilleuresVies>=0)*resultat=std::move(meilleur);
    return meilleuresVies>=0;
}
bool chapitre(int w,int h,const char* chemin,bool relire=false,bool longue=false,bool score300=false,bool auditChamp=false,int piloteContinu=0,int diagnosticSecours=0){
    Partie p, bas{ERicocheyBareme::Ferro};
    assert(p.demarrerVoyage()&&bas.demarrerVoyage());
    p.fenetre(w,h);bas.fenetre(w,h);
    Trace trace(chemin,relire,piloteContinu>=4);
    // L'ouverture est la vraie campagne, pas l'arène d'essai.
    assert(p.etat().Stage==0&&p.etat().Travel==0&&p.nbStages()==160);
    int dernierVol=-1,derniereSection=0,pertes=0,portes=0,t=0;
    Intention plan{};
    int relances=0,bossFranchis=0,dernierChoix=-120,debutDuel=-1,derniersModules=-1;
    bool ouvertureAnimee=false;
    champraquette::Resultat audit;
    uint64 traceConduite=0x9e3779b97f4a7c15ULL;
    PrevisionChamp prevision;prevision.prudent=piloteContinu>=5;prevision.fenetreEntree=piloteContinu>=6;prevision.surveilleObstacles=piloteContinu>=7;
    std::vector<FRicocheyInputFrame> secours;
    std::size_t pasSecours=0;
    int dernierSecours=-1;
    for(;t<120*60*(score300?5:longue?83:13)&&!p.perdu()&&!p.victoire()&&
         (score300||longue||p.chapitreVoyage(p.etat().Stage)<1);++t){
        const auto avant=p.etat();
        // Les seuils de trois menaces attestées sont des repères de preuve,
        // pas des exceptions de physique ou d'autoconduite.
        const bool pointSecours=(avant.Stage==36&&avant.Travel>=3050.)
            ||(diagnosticSecours>=3&&avant.Stage==40&&avant.Travel>=5000.)
            ||(diagnosticSecours>=4&&avant.Stage==48&&avant.Travel>=5520.);
        if(diagnosticSecours&&!trace.relit()&&dernierSecours!=avant.Stage&&pointSecours){
            printf("Snapshot secteur %d : tick %lld, vies %d, z %.3f, Paddle %.4f,%.4f ; demi-cadre %.3f, Bigger %.3f, bille s %.3f vZ %.3f.\n",
                  avant.Stage+1,(long long)avant.Tick,avant.Lives,avant.Travel,avant.Paddle.X,avant.Paddle.Y,
                  p.demiRaquette(),avant.PaddleBonusScale,avant.BallDepth,avant.BallDepthVelocity);
            if(diagnosticSecours==1)return eprouverObstacle(p);
            secours.clear();
            eprouverObstacle(p,&secours,diagnosticSecours>=3&&avant.Stage>=40);
            dernierSecours=avant.Stage;pasSecours=0;
        }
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
        if(piloteContinu>=4&&!trace.relit()&&!duel&&!p.ancreVoyage(0))in=prevision.pas(p);
        if(piloteContinu>0&&piloteContinu<4&&!trace.relit()&&!duel&&!p.ancreVoyage(0)){
            in=p.pilote();in.bAdvance=true;in.bBoost=false;
            const double marge=piloteContinu==1?420.:piloteContinu==2?140.:720.;
            bool avantPlaque=false,plaque=false;
            for(const auto& g:p.stage().Gates){
                const auto a=g.Z,b=a+std::clamp(g.Thickness,40.f,700.f);
                plaque|=avant.Travel>=a-1.&&avant.Travel<b+1.;
                avantPlaque|=avant.Travel<a&&avant.Travel>=a-400.;
            }
            if(avant.BallDepthVelocity<0.&&avant.BallDepth<marge&&!plaque&&avantPlaque)in.bAdvance=false;
            if(avant.bBallStuck){in.bAdvance=in.bBoost=false;in.bLaunch=true;}
        }
        if(pasSecours<secours.size())in=secours[pasSecours++];
        in=trace.commande(in);
        relances+=in.bLaunch;
        assert(!in.bGodMode);
        std::optional<FRicocheyStageData> sectionAudit;
        if(auditChamp)sectionAudit=p.stage();
        p.pas(in);bas.pas(in);comparer(p,bas);
        if(sectionAudit)champraquette::lire(audit,p,avant,*sectionAudit,w==1100?"Voyage paysage":"Voyage portrait");
        if(piloteContinu>=4)
            traceConduite=traceConduite*1315423911ULL+p.trajectoireQA()+uint64(p.etat().Score);
        if(duel&&p.etat().Stage==avant.Stage){
            const auto& trous=p.stage().Gates[0].Holes;
            if(p.noyauxDetruits()<ciblesDuel){
                assert(p.etat().Travel<=bossvoyage::butVol+.01);
                assert(trous.IsEmpty());
            }else if(trous.Num()&&trous[0].Width<2*p.monde().X+7.5)ouvertureAnimee=true;
        }
        if(piloteContinu==6&&auditChamp&&w==440&&avant.Stage==36&&sectionAudit&&sectionAudit->Obstacles.Num()>=3){
            const auto& caisse=sectionAudit->Obstacles[2];
            const auto touche=[&](double z,float temps,float d){
                return z>=caisse.Z-d&&z<=caisse.Z+caisse.Depth+d&&
                    FRicocheyLevelPack::ObstacleContainsBall(caisse,FVector2D::ZeroVector,temps,p.monde(),d);
            };
            const auto dt=float(FRicocheySimulation::FixedDeltaSeconds);
            if(!touche(avant.Travel,p.temps()-dt,18.f)&&touche(p.etat().Travel,p.temps(),18.f)){
                const auto a=FRicocheyLevelPack::EffectiveObstacleCenter(caisse,p.temps()-dt,p.monde());
                const auto b=FRicocheyLevelPack::EffectiveObstacleCenter(caisse,p.temps(),p.monde());
                printf("Entrée de caisse : tick %lld, z %.4f→%.4f ; centre %.3f/%.3f→%.3f/%.3f ; chevauchement seulement par mouvement de la caisse %d.\n",
                    (long long)avant.Tick,avant.Travel,p.etat().Travel,a.X,a.Y,b.X,b.Y,touche(avant.Travel,p.temps(),18.f));
            }
        }
        if(piloteContinu&&p.etat().Lives<avant.Lives){
            using E=ERicocheySimEvent;
            int miss=0,timeout=0;
            for(const auto& evt:p.evenements()){miss+=evt.Type==E::PaddleMiss;timeout+=evt.Type==E::Timeout;}
            if(miss&&avant.Stage==36&&sectionAudit&&sectionAudit->Obstacles.Num()>=3){
                const auto& caisse=sectionAudit->Obstacles[2];
                const auto balle=champraquette::point(avant.Ball,p.monde());
                const auto axe=FRicocheyLevelPack::EffectiveObstacleCenter(caisse,p.temps(),p.monde());
                const auto occlus=[&](FVector2D pt,float marge){return FRicocheyLevelPack::ObstacleContainsBall(caisse,pt,p.temps(),p.monde(),marge);};
                printf("Détail caisse : tick %lld %.3f..%.3f, centre %.2f/%.2f, champ %.3f/%.3f (bonus %.3f), bille %.2f/%.2f dans empreinte XY %d, axe coque dans empreinte XY %d.\n",
                    (long long)avant.Tick,caisse.Z,caisse.Z+caisse.Depth,axe.X,axe.Y,avant.Paddle.X,avant.Paddle.Y,
                    avant.PaddleBonusScale,balle.X,balle.Y,occlus(balle,0.f),occlus(FVector2D::ZeroVector,18.f));
            }
            printf("Perte : section %d→%d ; z=%.2f→%.2f ; bille avant s %.2f v %.2f ; miss=%d timer=%d vie=%d.\n",
                  avant.Stage+1,p.etat().Stage+1,avant.Travel,p.etat().Travel,avant.BallDepth,avant.BallDepthVelocity,
                  miss,timeout,p.etat().Lives);
        }
        pertes+=std::max(0,avant.Lives-p.etat().Lives);
        for(const auto& ev:p.evenements())portes+=ev.Type==ERicocheySimEvent::GatePass;
        if(p.etat().Stage!=derniereSection){
            assert(p.etat().Stage==derniereSection+1&&p.etat().Travel>=0&&p.etat().Travel<18.f);
            // Le changement de secteur ne coûte jamais une vie. Une vie
            // rendue par la récupération d'origine est testée séparément.
            assert(p.etat().Tick==avant.Tick+1);
            const int numero=avant.Stage+1;
            const int retour=numero%4==0&&avant.Lives<5?(numero<=10?2:numero<=20?1:0):0;
            const int attendu=retour?std::min(5,avant.Lives+retour):avant.Lives;
            assert(p.etat().Lives==attendu);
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
    if(auditChamp)champraquette::resume(audit,w==1100?"Voyage paysage":"Voyage portrait");
    if(piloteContinu>=4)printf("Prévision : %d décisions ; %d ticks sans avance dans les sas ; empreinte des ticks/score %016llx.\n",
                               prevision.decisions,prevision.attentes,static_cast<unsigned long long>(traceConduite));
    if(piloteContinu>=6)printf("Fenêtres : %d essais, %d passages engagés.\n",prevision.essaisFenetre,prevision.fenetresValidees);
    if(score300)return t==36000&&bas.etat().Score*8<p.etat().Score;
    const bool termine=longue?p.victoire()&&bossFranchis==3:p.chapitreVoyage(p.etat().Stage)>=1;
    return termine&&!p.perdu()&&trace.epuisementExact()&&(piloteContinu<4||(!audit.opaque&&!audit.ligneOpaque));
}
}

int main(int argc,char** argv){
    std::setvbuf(stdout,nullptr,_IOLBF,0);
    const int mode=argc>1?std::stoi(argv[1]):-2;
    const bool portrait=argc>2&&std::string(argv[2])=="compact";
    const char* trace=argc>3?argv[3]:nullptr;
    const int w=portrait?440:1100,h=portrait?680:690;
    const bool relire=argc>4&&std::string(argv[4])=="rejouer";
    if(mode==-20)return chapitre(440,680,trace,relire,true,false,true,6,4)?0:1;
    if(mode==-19)return chapitre(440,680,trace,relire,true,false,true,6,3)?0:1;
    if(mode==-18)return chapitre(440,680,trace,relire,true,false,true,6,2)?0:1;
    if(mode==-17)return chapitre(440,680,nullptr,false,true,false,true,6,true)?0:1;
    if(mode>=-16&&mode<=-10)return chapitre(w,h,trace,relire,true,false,true,-mode-9)?0:1;
    if(mode==-4)return chapitre(w,h,trace,relire,false,true,true,6)?0:1;
    if(mode==-1||mode==-3)return chapitre(w,h,trace,relire,mode==-3,false,true,6)?0:1;
    if(mode>=0&&mode<3)return arene(mode,w,h,trace,relire)?0:1;
    bool ok=true;
    for(int v=0;v<3;++v)for(bool p:{false,true})ok=arene(v,p?440:1100,p?680:690,nullptr)&&ok;
    // Le premier raccord d'ensemble : l'ancre 0 puis les 25 vraies sections.
    for(bool p:{false,true})ok=chapitre(p?440:1100,p?680:690,nullptr,false,false,false,true,6)&&ok;
    // Régression indispensable : seul l'enchaînement réel des boss révèle
    // un tick d’ouverture reporté d'une manche à l’autre (compact spectral).
    for(bool p:{false,true})ok=chapitre(p?440:1100,p?680:690,nullptr,false,true,false,true,6,p?4:0)&&ok;
    return ok?0:1;
}

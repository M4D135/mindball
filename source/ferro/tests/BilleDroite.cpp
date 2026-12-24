#include "Partie.hpp"
#include "RicocheyOriginalArtSpec.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

#if !defined(RICOCHEY_VOYAGE_VIRAGE) || defined(NDEBUG)
#error Ce test exige le candidat Voyage avec assertions actives.
#endif

namespace {
using E=ERicocheySimEvent;
constexpr double dt=1./120.,rayon=4800.,arc=800.,fin=2*arc;
constexpr double r=FRicocheyOriginalArtSpec::BallGameplayRadius;
struct XYZ {
    double x,y,z;
    XYZ operator+(XYZ b)const{return {x+b.x,y+b.y,z+b.z};}
    XYZ operator-(XYZ b)const{return {x-b.x,y-b.y,z-b.z};}
    XYZ operator*(double k)const{return {x*k,y*k,z*k};}
    double produit(XYZ b)const{return x*b.x+y*b.y+z*b.z;}
    double norme()const{return std::sqrt(produit(*this));}
};
// Oracle géométrique autonome. Construire chaque arc par la corde orientée
// à mi-angle. Aucun appel à la pose, à l'inversion ou au lancer du moteur.
XYZ direction(double angle){return {std::sin(angle),0.,std::cos(angle)};}
XYZ corde(double longueur,double angle){
    return direction(angle)*(2.*rayon*std::sin(longueur/(2.*rayon)));
}
struct Mesure {XYZ p,v;double s;};
Mesure lire(const Partie& jeu,double origine){
    const auto& e=jeu.etat();
    const double s=e.Travel+e.BallDepth-origine;
    const double a=std::clamp(s,0.,arc),b=std::clamp(s-arc,0.,arc);
    const auto milieu=corde(a,.5*a/rayon)+corde(b,(arc-.5*b)/rayon)
                    +XYZ{0,0,s-a-b};
    const auto avant=direction((a-b)/rayon);
    const XYZ droite{avant.z,0,-avant.x};
    const auto m=jeu.monde();
    const double x=m.X-r,y=m.Y-r;
    const double lateral=e.Stage==1?.63:double(.52f+.00022f*e.Speed);
    return {milieu+droite*(e.Ball.X*x)+XYZ{0,e.Ball.Y*y,0},
            avant*e.BallDepthVelocity+droite*(lateral*x*e.BallVelocity.X)
                     +XYZ{0,lateral*y*e.BallVelocity.Y,0},s};
}

struct Bilan {
    int libres=0,courbe=0,turbo=0,murs=0,plusLong=0,age=0;
    int passages[3]{},retours[3]{};
    double dp=0,dv=0,derive=0,ligne=0;
    Mesure debut{};
    void ajouter(const Mesure& a,const Mesure& b,const Partie& jeu){
        if(!age)debut=a;
        ++age;++libres;
        plusLong=std::max(plusLong,age);
        if(b.s>0.&&b.s<fin){++courbe;turbo+=jeu.etat().Speed>500.f;}
        for(int k=0;k<3;++k){
            passages[k]+=a.s<k*arc&&b.s>=k*arc;
            retours[k]+=b.s<k*arc&&a.s>=k*arc;
        }
        // Conserver l'origine du vol entier. Une déviation systématique
        // minuscule ne doit pas se dissimuler entre deux pas consécutifs.
        const auto d=b.p-debut.p;
        const double ep=(b.p-a.p-a.v*dt).norme(),ev=(b.v-a.v).norme();
        const double cumul=(d-debut.v*(age*dt)).norme();
        const double transversal=(d-debut.v*(d.produit(debut.v)/debut.v.produit(debut.v))).norme();
        assert(std::isfinite(ep+ev+cumul+transversal));
        dp=std::max(dp,ep);dv=std::max(dv,ev);
        derive=std::max(derive,cumul);ligne=std::max(ligne,transversal);
    }
    void afficher()const{
        std::printf("libres=%d courbe=%d turbo=%d murs=%d aller=%d/%d/%d retour=%d/%d/%d "
                    "volMax=%d dp=%.9g dv=%.9g cumul=%.9g transversal=%.9g\n",
                    libres,courbe,turbo,murs,passages[0],passages[1],passages[2],
                    retours[0],retours[1],retours[2],plusLong,dp,dv,derive,ligne);
        std::fflush(stdout);
        assert(dp<.0003&&dv<.0003&&derive<.03&&ligne<.003);
    }
};

Partie depart(int l,int h){
    Partie jeu{ERicocheyBareme::Ferro};
    jeu.fenetre(l,h);
    assert(jeu.reprendreVoyageLoot({{1,0,200,9,1470,false,2},0x5ba9df300001ULL}));
    assert(jeu.etat().Stage==1&&jeu.debutVirageVoyage()>0.&&jeu.stage().Magnets.IsEmpty());
    return jeu;
}
bool sansContact(const Partie& jeu){
    if(!jeu.contactsVisuels().IsEmpty())return false;
    for(const auto& evt:jeu.evenements())if(evt.Type!=E::GatePass)return false;
    return true;
}
bool libre(const Partie& jeu){
    return !jeu.etat().bBallStuck&&!jeu.etat().bServiceDiffere;
}

void avancer(Partie& jeu,int mode,int t){
    auto in=jeu.pilote();
    in.bLaunch=jeu.etat().bBallStuck;
    in.bAdvance=!in.bLaunch;
    in.bBoost=in.bAdvance&&(mode==1||(mode==2&&t%180<90));
    jeu.pas(in);
}

// En section 1, l'effet de raquette peut encore dévier latéralement la
// bille. Contrôler Z à l'entrée, puis XYZ à la sortie du virage. Un choc
// réel termine le vol libre et ne dispense pas de contrôler le trajet.
struct Raccord {
    int libres=0;
    double bille=0.,trajet=0.;
};
void entreeCampagne(int l,int h,int mode,Raccord& bilan){
    Partie jeu{ERicocheyBareme::Ferro};
    jeu.fenetre(l,h);
    assert(jeu.demarrerVoyageLoot(true,false,0x5ba9df300001ULL));
    const double longueur=jeu.stage().Span;
    for(int t=0;t<12000&&!jeu.perdu();++t){
        const auto& e=jeu.etat();
        const double trajet=e.Travel;
        const double z=trajet+e.BallDepth+e.BallDepthVelocity*dt;
        const bool enVol=libre(jeu);
        avancer(jeu,mode,t);
        if(e.Stage==0)continue;
        assert(e.Stage==1&&jeu.pointVoyageLoot()&&jeu.pointVoyageLoot()->reprise.section==1);
        const double perte=std::abs(trajet+e.Speed*dt-longueur-e.Travel);
        assert(std::isfinite(perte));
        bilan.trajet=std::max(bilan.trajet,perte);
        if(enVol&&libre(jeu)&&sansContact(jeu)){
            const double ecart=std::abs(z-longueur-e.Travel-e.BallDepth);
            assert(std::isfinite(ecart));
            bilan.bille=std::max(bilan.bille,ecart);
            ++bilan.libres;
        }
        return;
    }
    assert(false&&"Entrée en section 2 non atteinte");
}
void parcours(int l,int h,int mode,Raccord& sortie){
    auto jeu=depart(l,h);
    const double entree=jeu.debutVirageVoyage(),longueur=jeu.stage().Span;
    Bilan bilan;
    for(int t=0;t<4500&&jeu.etat().Stage==1&&!jeu.perdu();++t){
        const auto a=lire(jeu,entree);
        const bool enVol=libre(jeu);
        const double trajet=jeu.etat().Travel;
        avancer(jeu,mode,t);
        const auto& e=jeu.etat();
        const bool raccord=e.Stage==2;
        const auto b=lire(jeu,entree-(raccord?longueur:0.));
        if(raccord){
            const double perte=std::abs(trajet+e.Speed*dt-longueur-e.Travel);
            assert(std::isfinite(perte)&&!jeu.perdu());
            sortie.trajet=std::max(sortie.trajet,perte);
            std::printf("PARCOURS %dx%d mode=%d perte=%.9g ",l,h,mode,perte);
            if(enVol&&libre(jeu)&&sansContact(jeu)){
                const double ecart=(b.p-a.p-a.v*dt).norme();
                assert(std::isfinite(ecart)&&(b.v-a.v).norme()<.0003);
                sortie.bille=std::max(sortie.bille,ecart);
                ++sortie.libres;
                std::printf("S2-S3=%.9g ",ecart);
            }
            bilan.afficher();
            assert(bilan.libres>800&&bilan.courbe>100&&(!mode||bilan.turbo>60));
            for(int n:bilan.passages)assert(n>0);
            assert(jeu.pointVoyageLoot()&&jeu.pointVoyageLoot()->reprise.section==2);
            // Le reliquat en vol ne doit pas décaler la reprise au checkpoint.
            const auto point=*jeu.pointVoyageLoot();
            const auto relu=voyage::loot::decoder(voyage::loot::encoder(point));
            assert(relu==point&&jeu.reprendreVoyageLoot(*relu)&&jeu.etat().Travel==0.);
            assert(jeu.sauvegardeVoyage()==point.reprise);
            return;
        }
        for(const auto& ev:jeu.evenements())if(ev.Type==E::WallBounce)++bilan.murs;
        if(!enVol||!libre(jeu)||!sansContact(jeu)){bilan.age=0;continue;}
        bilan.ajouter(a,b,jeu);
    }
    assert(false&&"Le parcours n'atteint pas la section 3");
}

// Tir axial connu dans le repère monde, à distance des portes réelles.
// QA place seulement le départ. approcheRaquetteQA rétablit ensuite les
// contrôles de collision et de navigation ordinaires avant le premier pas.
void traverse(int l,int h,int sens,bool bord){
    auto jeu=depart(l,h);
    const double origine=jeu.debutVirageVoyage();
    const double s0=sens>0?-90.:fin+90.;
    const float profondeur=sens>0?30.f:2200.f;
    const FVector2D departBille{bord?-.915*sens:0.,.77*sens};
    jeu.poseQA(origine+s0-profondeur,profondeur,0,100);
    jeu.approcheRaquetteQA(departBille,{},profondeur,2100.f*sens);
    const auto m=jeu.monde();
    FRicocheyInputFrame in{};
    in.bPaddleAbsolute=true;
    in.bAdvance=in.bBoost=sens>0;
    // Le tir excentré coupe le cercle extérieur du premier arc par des
    // cordes successives de même longueur. Calcul direct, sans intégrateur.
    const double exterieur=rayon+.92f*(m.X-r),distance=rayon+.915*(m.X-r);
    const double demiCorde=std::sqrt(exterieur*exterieur-distance*distance);
    const double angle=std::acos(distance/exterieur);
    const auto origineMonde=sens>0?XYZ{}:corde(arc,arc/(2.*rayon))*2.;
    double erreur=0.;
    Bilan bilan;
    for(int i=0;i<160;++i){
        const auto a=lire(jeu,origine);
        jeu.pas(in);
        const auto b=lire(jeu,origine);
        assert(jeu.etat().Stage==1&&libre(jeu)&&jeu.contactsVisuels().IsEmpty());
        assert(std::abs(jeu.etat().Ball.X)<=.92f+1.e-7&&std::abs(jeu.etat().Ball.Y)<=.78f+1.e-7);
        if(sansContact(jeu)){
            bilan.ajouter(a,b,jeu);
        }else{
            assert(bord&&jeu.evenements().Num()==1&&jeu.evenements()[0].Type==E::WallBounce);
            assert(jeu.evenements()[0].Aux==1&&std::abs(jeu.etat().Ball.X)>.89);
            assert(std::abs(a.v.norme()-b.v.norme())<.0003);
            ++bilan.murs;bilan.age=0;
        }
        const double vol=(i+1)*2100.*dt-90.;
        int n=0;
        if(bord){
            while((2*n+1)*angle*rayon<arc&&(2*n+1)*demiCorde<=vol)++n;
        }
        assert(bilan.murs==n); // Chaque impact au pas prédit, pas de rebond fictif.
        XYZ q{bord?-.915*(m.X-r):0.,.77*(m.Y-r),vol};
        if(n){
            const double aContact=(2*n-1)*angle;
            q=XYZ{rayon-exterieur*std::cos(aContact),q.y,exterieur*std::sin(aContact)}
                +direction(2*n*angle)*(vol-(2*n-1)*demiCorde);
        }
        const double ecart=(b.p-origineMonde-q*sens).norme();
        assert(ecart<.02&&(b.v-direction(2*n*angle)*(sens*2100.)).norme()<.02);
        erreur=std::max(erreur,ecart);
        if(sens>0?b.s>fin+60.:b.s< -60.)break;
    }
    std::printf("TIR %dx%d sens=%d bord=%d oracle=%.9g ",l,h,sens,int(bord),erreur);
    bilan.afficher();
    assert(bilan.courbe>70&&bilan.murs==(bord?3:0));
    for(int k=0;k<3;++k)assert((sens>0?bilan.passages[k]:bilan.retours[k])==1);
}
}
int main(){
    Raccord debut,sortie;
    for(const auto dims:{FVector2D{1280,828},FVector2D{440,680},FVector2D{1920,1080},FVector2D{800,800}}){
        const int l=int(dims.X),h=int(dims.Y);
        const int avant=debut.libres,apres=sortie.libres;
        for(int mode=0;mode<3;++mode){
            entreeCampagne(l,h,mode,debut);
            parcours(l,h,mode,sortie);
        }
        assert(debut.libres>avant&&sortie.libres>apres);
        for(int sens:{-1,1})for(bool bord:{false,true})traverse(l,h,sens,bord);
    }
    std::printf("RACCORD S1-S2 libres=%d billeZ=%.9g cm trajet=%.9g cm\n",debut.libres,debut.bille,debut.trajet);
    std::printf("RACCORD S2-S3 libres=%d billeXYZ=%.9g cm trajet=%.9g cm\n",sortie.libres,sortie.bille,sortie.trajet);
    std::fflush(stdout);
    return std::max(debut.bille,sortie.bille)<.0003&&
           std::max(debut.trajet,sortie.trajet)<1.e-8?0:1;
}

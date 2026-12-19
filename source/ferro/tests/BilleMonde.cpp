#include "BalayageBilleMonde.hpp"
#include "RicocheyOriginalArtSpec.h"
#include "RicocheySimulation.h"
#include "VolumeBrique.hpp"
#include <cassert>
#include <cstdio>

using namespace volumecouloir;
using namespace billemonde;
namespace {
constexpr float w=414,h=260;
constexpr double vitesse=1120.;
constexpr double r=FRicocheyOriginalArtSpec::BallGameplayRadius;
constexpr double dt=FRicocheySimulation::FixedDeltaSeconds;
using D=DirectionBanc;
double norme(V p){return std::sqrt(dot(p,p));}
void proche(V a,V b,double epsilon=1e-8){assert(norme(a-b)<epsilon);}
std::vector<Triangle> parois(const PoseBanc& pose){
    std::vector<Triangle> triangles;
    for(const auto& face:peau(pose,w,h,coupesBanc()))ajouter(triangles,face);
    return triangles;
}
void quatreSens(D direction){
    const PoseBanc pose(w,h,direction);
    const auto triangles=parois(pose);
    const V a{0,0,500}, v{0,0,vitesse};
    // Comparaison avec l'ancien rail local : le centre dérive de côté
    // avant tout impact, même avec la même progression nominale.
    const auto profond=direction==D::droite||direction==D::gauche?2100.:4440.;
    const auto vieux=placer(pose,{0,0,profond});
    const V droit{0,0,profond};
    assert(norme(droit-vieux)>80.);
    const auto inv=pose.trajet.local({0,0,profond},pose.trajet.situer(profond).section,
                     0.,pose.trajet.longueur(pose.trajet.situer(profond).section));
    assert(inv);
    if(direction==D::droite||direction==D::gauche)
        assert((direction==D::droite?inv->x< -80.:inv->x>80.)&&std::abs(inv->y)<.001);
    else assert((direction==D::monte?inv->y< -60.:inv->y>60.)&&std::abs(inv->x)<.001);
    const auto simple=balayer(a,{0,0,6100},r,triangles);
    assert(simple&&simple->centre.z>profond&&simple->centre.z<6100);
    // La même frappe au premier temps de contact, quel que soit le découpage
    // 120 Hz, y compris si un pas traverse un anneau de raccord.
    int n=0;std::optional<Impact> touche;
    for(;n<610&&!touche;++n){
        const auto p=a+v*(n*dt),q=a+v*((n+1)*dt);
        proche(q-p,v*dt);
        touche=balayer(p,q,r,triangles);
    }
    assert(touche&&n>30);
    proche(touche->centre,simple->centre,1e-6);
    proche(touche->point,simple->point,1e-6);
    assert(std::abs(norme(touche->normale)-1.)<1e-7);
    const auto retour=v-touche->normale*(2.*dot(v,touche->normale));
    assert(std::abs(norme(retour)-vitesse)<1e-6&&dot(v,touche->normale)<0.&&dot(retour,touche->normale)>0.);
    const auto reste=(1.-touche->t)*dt;
    assert(!balayer(touche->centre,touche->centre+retour*reste,r,triangles));
    std::printf("Sens %d : rail vs ligne %.2f cm ; premier mur t%.6fs, monde (%.3f %.3f %.3f), pas %d, reste %.6fs.\n",
               int(direction),norme(droit-vieux),(n-1+touche->t)*dt,
               touche->centre.x,touche->centre.y,touche->centre.z,n,reste);
}
void couture(){
    const PoseBanc pose(w,h,D::droite); // raccord s900 au milieu du sas 870..978
    const auto rep=pose.trajet.repere({0,900.});
    const auto suite=pose.trajet.repere({1,0.});
    assert((rep.centre-suite.centre).norme()<1e-9&&(rep.avant-suite.avant).norme()<1e-9);
    auto ouvert=parois(pose), ferme=ouvert;
    TArray<FRicocheyHoleData> trous;
    FRicocheyHoleData trou;trou.Width=310.;trou.Height=330.;trou.Shape="rect";trous.Add(trou);
    ajouter(ouvert,porte(pose,w,h,108.f,870.,trous));
    trous[0].X=235.;trous[0].Width=120.;
    ajouter(ferme,porte(pose,w,h,108.f,870.,trous));
    assert(!balayer({0,0,720},{0,0,1020},r,ouvert));
    const auto impact=balayer({0,0,720},{0,0,1020},r,ferme);
    assert(impact&&std::abs(impact->centre.z-(870.-r))<1e-6);
    // Dans le même pas, la raquette/caméra n'a rien à faire pour que le
    // détecteur garde les deux côtés du sas actif et le plein volume.
    const auto arriere=balayer({0,0,1020},{0,0,720},r,ferme);
    assert(arriere&&std::abs(arriere->centre.z-(978.+r))<.25);
    assert(!balayer({0,0,1020},{0,0,720},r,ouvert));
    std::printf("Sas autour du joint : frappe avant à %.3f, depuis l'aval à %.3f ; vraie ouverture libre dans les deux sens.\n",
                impact->centre.z,arriere->centre.z);
}
void brique(){
    // Obstacle rigide réellement doté du volume de collision de la
    // brique, placé suivant le repère du couloir à cet arc.
    const PoseBanc pose(w,h,D::droite);
    const auto f=pose(2130.);
    const auto axe=avant(f);
    std::vector<Triangle> triangles;
    for(const auto& g:volume_brique::maillage()){
        const auto point=[&](auto q){return f.placer(q.x*160.,q.y*160.)+axe*(q.z*120.);};
        const auto sommet=[&](auto delta){return point(volume_brique::P{
            g.a.x+delta.x,g.a.y+delta.y,g.a.z+delta.z});};
        triangles.push_back({point(g.a),sommet(g.u),sommet(g.v)});
    }
    const auto a=f.origine-axe*180.,b=f.origine+axe*180.;
    const auto contact=balayer(a,b,r,triangles);
    assert(contact&&contact->t>0.&&contact->t<.5);
    assert(!balayer(a+f.x*130.,b+f.x*130.,r,triangles));
    assert(!balayer({0,0,1800},{0,0,2350},r,triangles));
    std::printf("Brique réelle transportée : impact local %.2f cm, deux lignes libres à côté.\n",
                dot(contact->point-f.origine,axe));
}
void moteurActuel(){
    // Le vrai moteur rectiligne est ici témoin, pas moteur courbe. Son
    // état XY reste fixe alors que sa profondeur croît. Ce n'est que la
    // transposition naïve de cet état dans le tube qui courbe la bille.
    FRicocheySimulation m;
    m.SetWorldHalfExtents({w,h});
    m.Reset("BILLE-MONDE",ERicocheyRunMode::Episode1,ERicocheyBareme::Ferro);
    m.ResetStage(0,false);
    m.SetQaState(0.,500.f,0,0.f);
    m.SetQaPaddleCollisionState({0.,0.},{0.,0.},500.f,vitesse);
    const PoseBanc pose(w,h,D::droite);
    FRicocheyInputFrame in;
    for(int k=0;k<155;++k)m.StepFixed(in);
    const auto& e=m.GetState();
    assert(e.Tick==155&&e.Travel==0.&&e.Ball.X==0.&&e.Ball.Y==0.);
    assert(e.BallDepth>1800&&e.BallDepth<2100&&e.BallDepthVelocity==vitesse);
    const auto deforme=placer(pose,{0,0,e.BallDepth});
    assert(std::abs(deforme.x)>80.);
    std::printf("StepFixed actuel : la bille reste axiale Z=%.3f ; transposition naïve X=%.3f cm sans impact.\n",
                e.BallDepth,deforme.x);
}
void primitives(){
    // Triangle simple pour reconnaître faces, arêtes et pointes sans
    // approximation de la vraie silhouette par son parallélépipède.
    constexpr Triangle mesh[]{{{0,0,0},{100,0,0},{0,100,0}}};
    const auto face=balayer({10,10,-100},{10,10,100},10.,mesh);
    assert(face);proche(face->point,{10,10,0});proche(face->centre,{10,10,-10});
    const auto arete=balayer({30,-6,-100},{30,-6,100},10.,mesh);
    assert(arete);proche(arete->point,{30,0,0});proche(arete->centre,{30,-6,-8});
    const auto coin=balayer({-3,-4,-100},{-3,-4,100},10.,mesh);
    assert(coin);proche(coin->point,{0,0,0});proche(coin->centre,{-3,-4,-std::sqrt(75.)});
    assert(!balayer({-6,-9,-100},{-6,-9,100},10.,mesh));
    assert(!balayer({90,90,-100},{90,90,100},10.,mesh));
}
}
int main(){
    primitives();
    moteurActuel();
    for(auto sens:{D::gauche,D::droite,D::monte,D::descend})quatreSens(sens);
    couture();
    brique();
}

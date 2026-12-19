#include "Partie.hpp"
#include "Portes.hpp"
#include "TrameAmiga.hpp"
#include <cassert>
#include <cstdio>

static bool solide(const std::vector<portes::Sommet>& m,FVector2D q){
 const auto det=[](FVector2D a,FVector2D b){return a.X*b.Y-a.Y*b.X;};
 for(size_t i=0;i+2<m.size();i+=3){
  const auto& a=m[i].p;const auto& b=m[i+1].p;const auto& c=m[i+2].p;
  if(std::max({std::abs(a[2]),std::abs(b[2]),std::abs(c[2])})>.01f)continue;
  const FVector2D u(a[0],a[1]),v(b[0],b[1]),w(c[0],c[1]);
  if(std::abs(det(v-u,w-u))<1.e-6)continue;
  const double x=det(v-u,q-u),y=det(w-v,q-v),z=det(u-w,q-w);
  if(std::min({x,y,z})>=-1.e-6||std::max({x,y,z})<=1.e-6)return true;
 }
 return false;
}
int main(){
 using E=ERicocheySimEvent;
 {
  Partie p;assert(p.demarrerVoyage());
  int portes=0,probes=0;
  for(int s=2;s<5;++s)for(const auto& obj:p.sectionVoyageQA(s).Gates){
   if(!trameamiga::habillage(obj))continue;
   ++portes;
   for(const auto dims:{FVector2D(360,480),FVector2D(462,260),FVector2D(624,260)})
   for(int t=0;t<32;++t){
    TArray<FRicocheyHoleData> trous;
    for(const auto& h:obj.Holes)trous.Add(FRicocheyLevelPack::EffectiveOpening(h,float(t)*h.Period/32.f,dims));
    const auto m=portes::maillage(float(dims.X),float(dims.Y),obj.Thickness,trous);
    assert(!m.empty());
    float fond=0;for(const auto& v:m)fond=std::max(fond,v.p[2]);
    assert(std::abs(fond-obj.Thickness)<.02f);
    bool plein=false,ouvert=false;
    for(int jy=-8;jy<=8;++jy)for(int jx=-8;jx<=8;++jx){
     const FVector2D q(jx*dims.X/9.,jy*dims.Y/9.);
     bool autorise=false,tropProche=false;
     for(const auto& h:trous){
      autorise|=FRicocheyLevelPack::OpeningAdmits(h,q,0.f);
      tropProche|=FRicocheyLevelPack::OpeningAdmits(h,q,-2.f)!=FRicocheyLevelPack::OpeningAdmits(h,q,2.f);
     }
     if(tropProche)continue;
     const bool ferme=solide(m,q);
     if(ferme==autorise){
      printf("Ecarts %s %.0f %.0f phase %d x%.3f y%.3f solide=%d autorise=%d\n",obj.Id.c_str(),dims.X,dims.Y,t,q.X,q.Y,ferme,autorise);
      fflush(stdout);
     }
     assert(ferme!=autorise);++probes;
     plein|=ferme;ouvert|=autorise;
    }
    assert(plein&&ouvert);
   }
  }
  assert(portes==4);
  const auto& enseignement=p.sectionVoyageQA(2);
  unsigned agrandissements=0;
  for(const auto& bonus:enseignement.PowerUps)if(bonus.Kind=="bigger"){
      ++agrandissements;
      for(const auto& porte:enseignement.Gates)
          assert(bonus.Z+48.f<porte.Z||bonus.Z-48.f>porte.Z+porte.Thickness);
  }
  assert(agrandissements>0);
  printf("Obstacles nouveaux: %d portes / %d échantillons face-collision (32 phases, trois formats).\n",portes,probes);
 }

 // Trois essais ciblés par commandes légales constantes. Aucun appel au
 // pilote, aucun changement XY de milieu ni de règle après la reprise.
 struct Cas {int section;bool portrait;float x,y;};
 for(const auto cas:{Cas{2,false,.2f,0.f},Cas{3,true,.2f,.6f},Cas{4,false,0.f,0.f}}){
   Partie p;assert(p.reprendreVoyage({.section=cas.section,.vies=5,.bareme=2}));
   p.fenetre(cas.portrait?440:1100,cas.portrait?680:690);
   const auto& g=p.stage().Gates[cas.section==2?0:1];
   const double fin=g.Z+g.Thickness+64.;
   int portes=0;
   for(int k=0;k<1100&&!p.perdu()&&p.etat().Travel<=fin;++k){
    auto i=FRicocheyInputFrame{};i.bPaddleAbsolute=true;i.PaddleX=cas.x;i.PaddleY=cas.y;i.bAdvance=k>16;i.bLaunch=k==16;
    p.pas(i);
    for(const auto& evt:p.evenements())portes+=evt.Type==E::GatePass;
    assert(p.etat().Lives==5);
   }
   assert(p.etat().Travel>fin&&portes);
   printf("Sans pilote : section %d, %s, coque au-delà du sas (%.1f), %d passages de bille depuis la reprise.\n",
       cas.section+1,cas.portrait?"portrait":"paysage",p.etat().Travel,portes);
 }
}

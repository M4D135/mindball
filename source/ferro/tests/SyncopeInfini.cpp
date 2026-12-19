#include "Infini.hpp"
#include "Partie.hpp"
#include "Portes.hpp"
#include <cassert>
#include <cstdio>
#include <sstream>

static std::string geometrie(const FRicocheyStageData& s){
    std::ostringstream d; d.precision(9);
    d<<s.Span<<';';
    for(const auto& g:s.Gates)
        for(const auto& h:g.Holes)
            d<<g.Z<<','<<g.Thickness<<','<<h.Shape.c_str()<<','<<h.Mode.c_str()<<','<<h.Axis.c_str()<<','
             <<h.X<<','<<h.Y<<','<<h.Width<<','<<h.Height<<','<<h.Amplitude<<','<<h.Period<<','<<h.Phase<<';';
    for(const auto& o:s.Obstacles)
        d<<o.Z<<','<<o.X<<','<<o.Y<<','<<o.Shape.c_str()<<','<<o.Mode.c_str()<<','
         <<o.Width<<','<<o.Height<<','<<o.Depth<<','<<o.Amplitude<<','<<o.Speed<<','<<o.Phase<<';';
    return d.str();
}

// Exacte face d’entrée du maillage que Direct3D dessine (Portes.cpp).
static bool facePleine(const std::vector<portes::Sommet>& m,FVector2D q){
    const auto produit=[](FVector2D a,FVector2D b){return a.X*b.Y-a.Y*b.X;};
    for(size_t i=0;i+2<m.size();i+=3){
        const auto& a=m[i].p;
        const auto& b=m[i+1].p;
        const auto& c=m[i+2].p;
        if(std::max({std::abs(a[2]),std::abs(b[2]),std::abs(c[2])})>.01f)continue;
        const FVector2D u(a[0],a[1]),v(b[0],b[1]),w(c[0],c[1]);
        if(std::abs(produit(v-u,w-u))<.001)continue;
        const double x=produit(v-u,q-u),y=produit(w-v,q-v),z=produit(u-w,q-w);
        if(std::min({x,y,z})>=-.001||std::max({x,y,z})<=.001)return true;
    }
    return false;
}

int main(){
    constexpr FVector2D formats[]={{624,260},{462,260},{390,260},{360,480}};
    unsigned sequences=0,sections=0,maillages=0;
    for(uint64_t seed=0;seed<50;++seed)for(uint64_t i=0;i<96;++i){
        const int salle=infini::salleSyncope(i,seed);
        const auto jeu=infini::secteur(i,seed);
        const auto temoin=infini::secteur(i,seed,false);
        assert(jeu.Theme.AtelierMusical==temoin.Theme.AtelierMusical);
        if(salle<0){
            assert(geometrie(jeu)==geometrie(temoin));
            continue;
        }
        ++sections;
        assert(i>=16&&i%8==uint64_t(salle));
        if(salle==0){
            ++sequences;
            assert(infini::salleSyncope(i+1,seed)==1&&infini::salleSyncope(i+2,seed)==2);
        }
        assert(geometrie(jeu)!=geometrie(temoin));
        assert(jeu.Gates.Num()==3);
        assert(jeu.PowerUps.Num()==temoin.PowerUps.Num());
        assert(jeu.Gates[1].Holes[0].Width<jeu.Gates[2].Holes[0].Width);
        const float rythme1=jeu.Gates[1].Z-jeu.Gates[0].Z;
        const float rythme2=jeu.Gates[2].Z-jeu.Gates[1].Z;
        if(salle==1)assert(std::abs(rythme2-rythme1)<1.f);
        else assert(rythme2-rythme1>600.f);
        for(const auto& ext:formats){
            for(const auto& g:jeu.Gates){
                assert(g.Z>1100.f&&g.Z+g.Thickness<jeu.Span-700.f);
                for(const auto& h:g.Holes)for(int t=0;t<48;++t){
                    const auto e=FRicocheyLevelPack::EffectiveOpening(h,h.Period*t/48.f,ext);
                    assert(FRicocheyLevelPack::OpeningAdmits(e,FVector2D::ZeroVector,48.f));
                    if(t%12==0){
                        const auto m=portes::maillage(float(ext.X),float(ext.Y),g.Thickness,{e});
                        assert(!m.empty()&&m.size()%3==0);
                        float fond=0;
                        for(const auto& v:m)fond=std::max(fond,v.p[2]);
                        assert(std::abs(fond-g.Thickness)<.01f);
                        for(const auto& q:{FVector2D(0,0),FVector2D(46,0),FVector2D(-46,0),
                            FVector2D(0,46),FVector2D(0,-46)})assert(!facePleine(m,q));
                        ++maillages;
                    }
                }
            }
            for(const auto& o:jeu.Obstacles){
                assert(o.Z>1100.f&&o.Z+o.Depth<jeu.Span-700.f);
                for(int t=0;t<48;++t)
                    assert(!FRicocheyLevelPack::ObstacleContainsBall(o,FVector2D::ZeroVector,.15f*float(t),ext,48.f));
            }
        }
    }
    assert(sequences>60&&sections==3*sequences);
    printf("Syncope : 50 graines, %u triptyques (%u salles), 4 formats, 48 phases, %u maillages Direct3D contrôlés.\n",sequences,sections,maillages);

    // Vrais raccords du moteur, du départ jusqu’au 64e, sans pose ni boost.
    // Les graines sont choisies par le test pour garantir que le trajet
    // rencontre cette branche dans chaque format, non pour changer le jeu.
    for(const auto& format:formats){
        uint64_t seed=0;
        while(infini::salleSyncope(16,seed)!=0&&infini::salleSyncope(24,seed)!=0)++seed;
        Partie vol;
        vol.dimensions(format);
        assert(vol.demarrerInfiniQA(seed));
        unsigned traversees=0, passages=0;
        for(int i=0;i<64;++i){
            const auto* futur=vol.suivant();
            assert(futur);
            const auto plan=geometrie(*futur);
            const bool syncope=infini::salleSyncope(i,seed)>=0;
            for(int p=0;p<22000&&vol.etat().Stage==i&&!vol.perdu();++p){
                auto commande=vol.pilote(); commande.bBoost=false;
                if(vol.etat().bBallStuck){commande.bAdvance=false;commande.bLaunch=true;}
                vol.pas(commande);
                if(syncope)
                    for(const auto& e:vol.evenements())passages+=(e.Type==ERicocheySimEvent::GatePass);
            }
            if(vol.etat().Stage!=i+1||vol.perdu())
                fprintf(stderr,"Syncope bloquée : graine %llu format %.0fx%.0f secteur %d salle %d\n",
                        static_cast<unsigned long long>(seed),format.X,format.Y,i+1,infini::salleSyncope(i,seed));
            assert(vol.etat().Stage==i+1&&!vol.perdu()&&!vol.victoire());
            assert(futur==&vol.stage()&&plan==geometrie(vol.stage()));
            traversees+=syncope;
        }
        assert(traversees>=3&&passages>=3);
        printf("Format %.0fx%.0f : 64 raccords, %u salles Syncope jouées, %u passages de bille en salle.\n",
               format.X,format.Y,traversees,passages);
    }
}

#include "Infini.hpp"
#include "Partie.hpp"
#include <cassert>
#include <cstdio>
#include <set>
#include <sstream>

static std::string geometrie(const FRicocheyStageData& s){
    std::ostringstream d; d<<s.Span<<";";
    for(const auto& g:s.Gates)
        for(const auto& h:g.Holes)
            d<<g.Z<<','<<g.Thickness<<','<<h.X<<','<<h.Y<<','<<h.Width<<','<<h.Height
             <<','<<h.Amplitude<<','<<h.Period<<','<<h.Mode.c_str()<<';';
    for(const auto& o:s.Obstacles)
        d<<o.Z<<','<<o.X<<','<<o.Y<<','<<o.Width<<','<<o.Depth<<','<<o.Amplitude<<';';
    return d.str();
}

int main(){
    using M=ERicocheyRunMode;
    std::set<std::string> variantes,couleurs,ouvertures,formes,murs,sols;
    constexpr uint64_t base=infini::Graine;
    const auto premier=geometrie(infini::secteur(0,base));
    assert(premier==geometrie(infini::secteur(0,base)));
    assert(premier!=geometrie(infini::secteur(0,base+1)));
    // Vérifier qu'on ne décale plus simplement la même suite d'ambiances
    // et que chaque groupe conserve toutes les silhouettes sans double au sas.
    std::set<std::array<int,6>> ordres;
    unsigned raccordsAteliers=0, repetitions18=0;
    for(uint64_t seed=0;seed<1024;++seed){
        for(uint64_t groupe=0;groupe<16;++groupe){
            std::array<int,6> ordre{};
            unsigned vus=0;
            for(uint64_t k=0;k<6;++k){
                const int a=infini::atelierDuSecteur(groupe*6+k,seed);
                assert(a>=0&&a<6&&!(vus&(1u<<a)));
                vus|=1u<<a;ordre[k]=a;
                if(groupe){
                    assert(infini::atelierDuSecteur(groupe*6,seed)!=
                           infini::atelierDuSecteur(groupe*6-1,seed));
                }
            }
            if(groupe)++raccordsAteliers;
            if(groupe>=3){
                bool memeOrdre=true;
                for(uint64_t k=0;k<6;++k)
                    memeOrdre&=ordre[k]==infini::atelierDuSecteur((groupe-3)*6+k,seed);
                repetitions18+=memeOrdre;
            }
            ordres.insert(ordre);
        }
    }
    assert(ordres.size()>650&&repetitions18<100);
    printf("Ateliers : %zu ordres, %u raccords sans reprise du même atelier, %u répétitions fortuites à +18.\n",
           ordres.size(),raccordsAteliers,repetitions18);
    // Une entrée indulgente ne doit pas nécessiter une trajectoire parfaite
    // ni un créneau de phase. Tester aussi le format 2,4:1 maximal du moteur.
    unsigned fenetres=0,mobiles=0;
    for(uint64_t seed=0;seed<4096;++seed)for(uint64_t i=0;i<3;++i){
        const auto s=infini::secteur(i,seed);
        const auto& ouverture=s.Gates[0].Holes[0];
        mobiles+=ouverture.Mode=="slider";
        for(const auto w:{FVector2D(624,260),FVector2D(462,260),FVector2D(390,260),FVector2D(360,480)})
            for(int t=0;t<32;++t){
                const auto e=FRicocheyLevelPack::EffectiveOpening(ouverture,t*ouverture.Period/32.f,w);
                for(const auto p:{FVector2D(0,0),FVector2D(-90,0),FVector2D(90,0),
                     FVector2D(-80,-60),FVector2D(-80,60),FVector2D(80,-60),FVector2D(80,60)}){
                    if(!FRicocheyLevelPack::OpeningAdmits(e,p,40.f))
                        fprintf(stderr,"Entrée Infini trop étroite : graine %llu / secteur %llu / monde %.0f %.0f.\n",
                            static_cast<unsigned long long>(seed),static_cast<unsigned long long>(i+1),w.X,w.Y);
                    assert(FRicocheyLevelPack::OpeningAdmits(e,p,40.f));
                }
                ++fenetres;
            }
    }
    assert(mobiles>5000); // Ne pas faire disparaître les variantes coulissantes.
    printf("Entrées : %u fenêtres d’approche, %u sas coulissants dans 4 096 graines et 4 formats.\n",fenetres,mobiles);
    unsigned portes=0, obstacles=0;
    for(uint64_t seed=0;seed<128;++seed)for(uint64_t i=0;i<65;++i){
        const auto s=infini::secteur(i,seed);
        assert(variantes.insert(geometrie(s)).second);
        assert(s.Theme.AtelierMusical==infini::atelierDuSecteur(i,seed));
        couleurs.insert(std::to_string(s.Theme.Hue)+","+std::to_string(s.Theme.Saturation));
        murs.insert(s.Theme.Wall.c_str());sols.insert(s.Theme.Floor.c_str());
        for(const auto& g:s.Gates)for(const auto& h:g.Holes)ouvertures.insert(h.Shape.c_str());
        for(const auto& o:s.Obstacles)formes.insert(o.Shape.c_str());
        for(const FVector2D w:{FVector2D{624,260},FVector2D{462,260},FVector2D{390,260},FVector2D{360,480}}){
            for(const auto& g:s.Gates){
                assert(!g.Holes.IsEmpty()&&g.Z>1100&&g.Z+g.Thickness<s.Span-700);
                for(const auto& h:g.Holes)for(int t=0;t<24;++t){
                    const auto e=FRicocheyLevelPack::EffectiveOpening(h,t*h.Period/24.f,w);
                    // Centre physiquement libre, même avec la marge de la bille.
                    if(!FRicocheyLevelPack::OpeningAdmits(e,FVector2D::ZeroVector,40.f))
                        fprintf(stderr,"Graine %llu, secteur %llu, %s monde %.0fx%.0f phase %d/24 : axe obstrué (centre %.3f,%.3f ouvert %.3fx%.3f)\n",
                            static_cast<unsigned long long>(seed),static_cast<unsigned long long>(i+1),
                            h.Shape.c_str(),w.X,w.Y,t,e.X,e.Y,e.Width,e.Height);
                    assert(FRicocheyLevelPack::OpeningAdmits(e,FVector2D::ZeroVector,40.f));
                    ++portes;
                }
            }
            for(const auto& b:s.Obstacles){
                assert(b.Z>1100&&b.Z+b.Depth<s.Span-700);
                for(int t=0;t<16;++t){
                    assert(!FRicocheyLevelPack::ObstacleContainsBall(b,FVector2D::ZeroVector,float(t)*.43f,w,40.f));
                    ++obstacles;
                }
            }
        }
    }

    assert(couleurs.size()>variantes.size()*99/100&&murs.size()==3&&sols.size()==3&&ouvertures.size()==4&&formes.size()==5);
    printf("Décors : %zu couleurs uniques, %zu matières, %zu sols, %zu ouvertures et %zu silhouettes.\n",
           couleurs.size(),murs.size(),sols.size(),ouvertures.size(),formes.size());
    Partie a,b;
    assert(a.demarrerInfiniQA(base,0)&&b.demarrerInfiniQA(base,0));
    assert(premier==geometrie(a.stage())&&premier==geometrie(b.stage()));
    assert(geometrie(*a.suivant())==geometrie(*b.suivant()));
    for(int n=0;n<12;++n){
        const auto* futur=a.suivant();
        const auto preview=geometrie(*futur);
        bool passage=false;
        for(int p=0;p<22000;++p){
            const auto indice=a.etat().Stage;
            const auto score=a.etat().Score;
            const auto tick=a.etat().Tick;
            a.pas(a.pilote());b.pas(b.pilote());
            const auto& e=a.etat();const auto& f=b.etat();
            assert(e.Tick==f.Tick&&e.Stage==f.Stage&&e.Score==f.Score&&e.Travel==f.Travel&&e.Ball==f.Ball);
            if(e.Stage!=indice){
                assert(futur==&a.stage()&&geometrie(a.stage())==preview);
                assert(e.Tick==tick+1&&e.Score>=score&&e.Stage==indice+1);
                passage=true;break;
            }
        }
        assert(passage&&!a.perdu()&&!a.victoire());
    }
    unsigned sauts=0;
    for(uint64_t seed=0;seed<256;++seed){
        Partie vol;
        constexpr double tailles[][2]={{2500,1000},{1376,774},{800,600},{440,956}};
        vol.fenetre(tailles[seed%4][0],tailles[seed%4][1]);
        const int indiceInitial=(seed%4)*19;
        assert(vol.demarrerInfiniQA(seed,indiceInitial,1));
        for(int n=0;n<8;++n){
            const auto* futur=vol.suivant();
            assert(futur);
            const auto forme=geometrie(*futur);
            const int indice=vol.etat().Stage;
            for(int p=0;p<22000&&vol.etat().Stage==indice&&!vol.perdu();++p){
                auto commande=vol.pilote();
                commande.bBoost=false;
                if(vol.etat().bBallStuck){commande.bAdvance=false;commande.bLaunch=true;}
                vol.pas(commande);
            }
            if(vol.etat().Stage!=indice+1||vol.perdu())
                fprintf(stderr,"Infini graine %llu : blocage au secteur %d\n",
                    static_cast<unsigned long long>(seed),indice+1);
            assert(vol.etat().Stage==indice+1&&!vol.perdu()&&!vol.victoire());
            assert(futur==&vol.stage()&&forme==geometrie(vol.stage()));
            ++sauts;
        }
    }
    printf("Vols procéduraux : %u vrais raccords, secteurs 1, 20, 39 et 58, quatre formats, aucun boost.\n",sauts);
    unsigned phase=0,evenements=0,passages=0;
    for(uint64_t seed=0;seed<32;++seed)for(int i:{3,7})for(const auto monde:{FVector2D(624,260),FVector2D(390,260),FVector2D(360,480)}){
        Partie vol;
        vol.dimensions(monde);
        assert(vol.demarrerInfiniQA(seed,i,1));
        const auto& g=vol.stage().Gates[0];
        const float entree=g.Z, sortie=entree+g.Thickness+64.f;
        const auto trou=g.Holes[0];
        assert(g.Id==(i==3?"derive-ascenseur":"derive-double-guillotine"));
        const int serie=int(std::ceil(trou.Period*120.f));
        float borneInf=2000.f,borneSup=-2000.f,premier=0,avant=0;
        for(int p=0;p<=serie;++p){
            const auto o=FRicocheyLevelPack::EffectiveOpening(trou,float(p)/120.f,monde);
            assert(o.Width==trou.Width&&std::abs(o.X)+o.Width*.5f<=monde.X-22.);
            assert(std::abs(o.Y)+o.Height*.5f<=monde.Y-15.);
            assert(FRicocheyLevelPack::OpeningAdmits(o,FVector2D::ZeroVector,48.f));
            assert(!FRicocheyLevelPack::OpeningAdmits(o,{0,monde.Y-12},18.f));
            if(i==3)assert(o.Height==trou.Height);
            else assert(o.X==0.f&&o.Y==0.f);
            const float valeur=i==3?o.Y:o.Height;
            if(p==0)premier=valeur;
            else assert(std::abs(valeur-avant)<1.6f);
            borneInf=std::min(borneInf,valeur);borneSup=std::max(borneSup,valeur);
            avant=valeur;++phase;
        }
        assert(std::abs(premier-avant)<1.6f);
        assert(borneSup-borneInf>(i==3?102.f:178.f));
        int gatepass=0;
        for(int p=0;p<22000&&vol.etat().Travel<sortie&&!vol.perdu();++p){
            auto input=vol.pilote();input.bBoost=false;
            if(vol.etat().bBallStuck){input.bAdvance=false;input.bLaunch=true;}
            vol.pas(input);
            for(const auto& evt:vol.evenements())if(evt.Type==ERicocheySimEvent::GatePass)++gatepass;
        }
        assert(!vol.perdu()&&vol.etat().Stage==i&&vol.etat().Travel>=sortie&&gatepass);
        evenements+=unsigned(gatepass);++passages;
    }
    printf("Ascenseur et double guillotine : %u pas à 120 Hz ; %u traversées en jeu sans boost ; %u passages de la bille consignés.\n",phase,passages,evenements);
    assert(a.demarrer(M::Infinite)&&b.demarrer(M::Infinite));
    assert(geometrie(a.stage())!=geometrie(b.stage()));
    const auto avant=geometrie(a.stage());
    a.rejouer();
    assert(avant!=geometrie(a.stage())&&a.etat().Stage==0);
    printf("Infini : %zu géométries, %u ouvertures et %u poses cargo contrôlées ; douze raccords rejoués deux fois, graines système distinctes au départ et à la relance.\n",
           variantes.size(),portes,obstacles);
}

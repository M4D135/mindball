#include "Infini.hpp"
#include "Partie.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <vector>

// Indépendant de la palette et des petits déplacements : ordre longitudinal
// des familles réellement rencontrées, ouvertures et cadence de groupes.
// La distance n'est pas injectée dans cette signature de diversité.
static std::string structure(const FRicocheyStageData& s){
    std::vector<std::pair<float,std::string>> ordre;
    for(const auto& g:s.Gates){
        std::string forme="porte";
        for(const auto& h:g.Holes)
            forme+=std::string(":")+h.Shape.c_str()+"/"+h.Mode.c_str()+"/"+h.Axis.c_str();
        ordre.emplace_back(g.Z,forme);
    }
    for(const auto& o:s.Obstacles)
        ordre.emplace_back(o.Z,std::string("cargo:")+o.Shape.c_str()+"/"+o.Mode.c_str());
    std::sort(ordre.begin(),ordre.end());
    std::ostringstream sortie;
    for(const auto& e:ordre)sortie<<e.second<<';';
    return sortie.str();
}

static std::string empreinte(const FRicocheyStageData& s){
    std::ostringstream d; d.precision(9);
    d<<structure(s)<<s.Span<<";";
    for(const auto& g:s.Gates){
        d<<g.Z<<','<<g.Thickness<<';';
        for(const auto& h:g.Holes)
            d<<h.X<<','<<h.Y<<','<<h.Width<<','<<h.Height<<','<<h.Amplitude<<','<<h.Period<<','<<h.Phase<<';';
    }
    for(const auto& o:s.Obstacles)
        d<<o.Z<<','<<o.X<<','<<o.Y<<','<<o.Width<<','<<o.Height<<','<<o.Depth<<','
         <<o.Amplitude<<','<<o.Speed<<','<<o.Angle<<','<<o.Phase<<';';
    return d.str();
}

// Pages résidentes du processus complet sur le Spark, pas un compteur du heap.
static long rssPages(){
#if defined(__linux__)
    std::ifstream f("/proc/self/statm");
    long total=0,rss=0;
    if(f>>total>>rss)return rss;
#endif
    return -1;
}

int main(int argc,char** argv){
    const int longueur=argc>1?std::atoi(argv[1]):64;
    assert(longueur>0&&longueur%32==0&&longueur<=2048);
    constexpr int graines=50, secteurs=65;
    std::set<std::string> plans;
    std::map<std::string,unsigned> structures;
    std::set<std::array<int,4>> suites;
    unsigned repetitionsConsecutives=0, repetitions8=0, maximum=0, syncope=0;
    for(uint64_t seed=0;seed<graines;++seed){
        std::array<std::string,9> passe{};
        std::array<int,4> morceaux{};
        std::array<bool,9> grammaireStandard{};
        for(int i=0;i<secteurs;++i){
            const auto s=infini::secteur(i,seed);
            assert(plans.insert(empreinte(s)).second);
            auto motif=structure(s);
            const bool standard=infini::salleSyncope(i,seed)<0;
            if(standard){
                maximum=std::max(maximum,++structures[motif]);
                if(i>0&&grammaireStandard[(i-1)%9])repetitionsConsecutives+=(motif==passe[(i-1)%9]);
                if(i>=8&&grammaireStandard[(i-8)%9])repetitions8+=(motif==passe[(i-8)%9]);
            }else ++syncope;
            grammaireStandard[i%9]=standard;
            passe[i%9]=std::move(motif);
            morceaux[i%4]=s.Theme.AtelierMusical;
            if(i>=3) suites.insert({morceaux[(i-3)%4],morceaux[(i-2)%4],morceaux[(i-1)%4],morceaux[i%4]});
        }
    }
    assert(structures.size()>=(plans.size()-syncope)*95/100&&maximum<=4&&repetitionsConsecutives<=2);
    printf("Diversité hors palette : %zu/%d géométries exactes, %zu structures standard (%u salles Syncope signées à part), répétition max %u, adjacentes %u, à +8 %u ; %zu séquences de 4 ateliers.\n",
           plans.size(),graines*secteurs,structures.size(),syncope,maximum,repetitionsConsecutives,repetitions8,suites.size());

    using Horloge=std::chrono::steady_clock;
    for(uint64_t seed:{0ULL,1337ULL}){
        Partie vol;
        vol.fenetre(seed?440:1376,seed?956:774);
        assert(vol.demarrerInfiniQA(seed));
        const auto* emplacementA=&vol.stage();
        const auto* emplacementB=vol.suivant();
        auto t=Horloge::now();
        auto tick=vol.etat().Tick;
        uint64_t bilan=0;
        for(int i=0;i<longueur;++i){
            assert(vol.nbStages()==2&&vol.etat().Stage==i);
            assert(vol.suivant() && vol.suivant()!=&vol.stage());
            assert(vol.suivant()==(i%2?emplacementA:emplacementB));
            const auto* futur=vol.suivant();
            const auto forme=empreinte(*futur);
            assert(forme==empreinte(infini::secteur(i+1,seed)));
            const auto avant=vol.etat();
            for(int p=0;p<22000&&vol.etat().Stage==i&&!vol.perdu();++p){
                auto commande=vol.pilote(); commande.bBoost=false;
                if(vol.etat().bBallStuck){commande.bAdvance=false;commande.bLaunch=true;}
                vol.pas(commande);
            }
            const auto apres=vol.etat();
            if(apres.Stage!=i+1||vol.perdu())
                fprintf(stderr,"Échec endurance graine %llu / secteur %d / tick %lld (vies %d).\n",
                        static_cast<unsigned long long>(seed),i+1,static_cast<long long>(apres.Tick),apres.Lives);
            assert(apres.Stage==i+1&&!vol.perdu()&&!vol.victoire());
            assert(apres.Score>=avant.Score&&apres.Tick>avant.Tick);
            assert(futur==&vol.stage()&&forme==empreinte(vol.stage()));
            bilan=bilan*31+vol.trajectoireQA()+apres.Score;
            if((i+1)%32==0){
                const auto fin=Horloge::now();
                const auto duree=std::chrono::duration<double,std::micro>(fin-t);
                printf("graine=%llu secteur=%d ticks=%lld us/pas=%.3f vies=%d score=%d rss_pages=%ld empreinte=%016llx\n",
                       static_cast<unsigned long long>(seed),i+1,static_cast<long long>(apres.Tick-tick),
                       duree.count()/double(apres.Tick-tick),apres.Lives,apres.Score,rssPages(),
                       static_cast<unsigned long long>(bilan));
                fflush(stdout);
                t=Horloge::now();tick=apres.Tick;
            }
        }
    }
}

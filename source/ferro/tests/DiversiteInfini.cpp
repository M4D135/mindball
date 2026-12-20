// Le secteur est produit par Partie, loot compris. La comparaison ignore les
// variations de quelques cm, les noms, les teintes et les identifiants.
// Les couleurs et le motif de sol sont mesurés à la sortie de la vraie scène.
#include "Infini.hpp"
#include "Scene.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Textes=std::vector<std::string>;
void verifier(bool ok,const char* erreur){if(!ok)throw std::runtime_error(erreur);}
struct Empreinte {
    Textes obstacles,portes,ordre;
    int atelier=-1,sol=-1,syncope=-1;
    std::string matiere;
    float lumiere=0;
    scene::V neon;
};
// Compter aussi une rencontre de plus ou de moins. Une substitution
// compte pour un seul écart, même si toutes les couleurs ont changé.
bool ecartUnique(const Textes& a,const Textes& b){
    if(a.size()>b.size())return ecartUnique(b,a);
    if(b.size()-a.size()>1)return false;
    size_t k=0;
    while(k<a.size()&&a[k]==b[k])++k;
    if(k==a.size())return a.size()!=b.size();
    if(a.size()==b.size())++k;
    for(;k<a.size();++k)if(a[k]!=b[k+(b.size()-a.size())])return false;
    return true;
}
struct Bilan {
    unsigned secteurs=0,syncopes=0,suites=0,portesSeules=0,cargosSeuls=0;
    unsigned proches=0,identiques=0,repSyncope=0,solVoisin=0,ambianceVoisine=0;
    std::set<Textes> structures;
    void comparer(const Empreinte& ici,const Empreinte& autre,int distance){
        if(distance==1){
            ++suites;
            verifier(ici.atelier!=autre.atelier,"Atelier musical repete");
            solVoisin+=ici.sol==autre.sol;
            // Même mur, même motif au sol et même lumière. Chaque canal
            // du néon doit en outre rester à moins de 5 % de pleine échelle.
            const auto a=ici.neon,b=autre.neon;
            ambianceVoisine+=ici.sol==autre.sol&&ici.matiere==autre.matiere&&ici.lumiere==autre.lumiere&&
                std::max({std::abs(a.x-b.x),std::abs(a.y-b.y),std::abs(a.z-b.z)})<.05f;
        }
        if(ici.syncope>=0||autre.syncope>=0){
            repSyncope+=ici.ordre==autre.ordre;
            return;
        }
        portesSeules+=ici.portes==autre.portes;
        cargosSeuls+=ici.obstacles==autre.obstacles;
        identiques+=ici.ordre==autre.ordre;
        proches+=ecartUnique(ici.ordre,autre.ordre);
    }
    void afficher(const char* titre)const{
        std::printf("%s secteurs=%u syncope=%u structuresStandard=%zu raccords=%u solIdentique=%u ambianceProche=%u\n",
                    titre,secteurs,syncopes,structures.size(),suites,solVoisin,ambianceVoisine);
        std::printf("%s fenetre8 identiques=%u aUneRencontrePres=%u memesPortes=%u memesCargos=%u memesSyncope=%u\n",
                    titre,identiques,proches,portesSeules,cargosSeuls,repSyncope);
    }
};
}

// Chaque bloc conserve son tirage brut et son nombre de salles. Rejouer
// l'ordre inverse vérifie que la correction n'a besoin d'aucun historique.
static unsigned verifierSyncope(uint64 graine,int longueur){
    int suivant=longueur+16;
    unsigned reports=0;
    for(int i=longueur-1;i>=0;--i){
        const int salle=infini::salleSyncope(i,graine);
        const int brut=infini::positionSyncope(i/32,graine);
        if(salle<0){
            if(i%32==0)verifier((suivant<i+32)==(brut>=0),"Nombre de triptyques modifie");
            continue;
        }
        verifier(i>=16&&i%8==salle&&salle<3,"Position de Syncope");
        if(salle!=0)continue;
        verifier(suivant-i>=16&&infini::salleSyncope(i+1,graine)==1&&
                 infini::salleSyncope(i+2,graine)==2,"Triptyques trop proches ou incomplets");
        suivant=i;
        if(i%32!=brut){
            verifier(i>=32&&brut==0&&i%32==8&&infini::positionSyncope(i/32-1,graine)==24,
                     "Report injustifie");
            ++reports;
        }
    }
    return reports;
}

int main(){
    constexpr int graines=64,longueur=512,fenetre=8;
    Bilan total,profond;
    unsigned reports=0;
    std::set<std::string> matieres,solsAnnonces;
    std::map<std::string,int> trous,formes,mouvements;
    std::set<int> couleurs;
    std::array<int,6> ateliers{};
    std::array<int,3> sols{};
    std::set<float> eclairages;
    Partie jeu;
    scene::Scene vue;
    for(int seed=0;seed<graines;++seed){
        std::array<Empreinte,fenetre> historique;
        const uint64 graine=seed==0?Partie::grainePresentation:uint64(seed-1);
        reports+=verifierSyncope(graine,longueur);
        for(int i=0;i<longueur;++i){
            verifier(jeu.demarrerInfiniQA(graine,i),"Infini");
            const auto& s=jeu.stage();
            vue.construire(jeu,1100,690,false,false);
            Empreinte e;
            e.syncope=infini::salleSyncope(i,graine);
            e.atelier=s.Theme.AtelierMusical;
            verifier(e.atelier>=0&&e.atelier<6,"Atelier");
            ++ateliers[e.atelier];
            for(const auto& d:vue.objets)if(d.secteur==0&&int(d.pose.centre.w)==scene::Sol){
                verifier(e.sol<0,"Sol en double");
                e.sol=int(d.pose.ouvertures[0].rotation.w);
                e.lumiere=d.pose.angles.w;
                e.neon=d.pose.teinte;
            }
            verifier(e.sol>=0&&e.sol<3,"Motif du sol");
            const auto attendu=[](const FString& nom){
                return nom=="grid"?0:nom=="checker"?1:nom=="checker_grid"?2:-1;
            };
            verifier(e.sol==attendu(s.Theme.Floor),"Motif de sol perdu");
            int apercus=0;
            for(const auto& d:vue.objets)if(d.secteur==1&&int(d.pose.centre.w)==scene::Sol){
                ++apercus;
                verifier(jeu.suivant()&&d.pose.ouvertures[0].rotation.w==attendu(jeu.suivant()->Theme.Floor),
                         "Sol incoherent dans l'apercu");
            }
            verifier(apercus==1,"Apercu absent ou en double");
            ++sols[e.sol];
            solsAnnonces.insert(s.Theme.Floor.c_str());
            e.matiere=vue.textures[0].c_str();
            matieres.insert(e.matiere);
            eclairages.insert(e.lumiere);
            auto canal=[](float f){return int(std::round(f*255.f));};
            couleurs.insert(canal(e.neon.x)*65536+canal(e.neon.y)*256+canal(e.neon.z));
            if(seed==0&&i<3)std::printf("Demo S%d theme=%s sol=%d\n",i+1,s.Theme.Floor.c_str(),e.sol);
            // Regrouper un convoi, même si l'ordre Z de ses deux côtés
            // a changé de quelques cm. Les rangs restent identifiés en XY.
            std::vector<std::pair<float,std::string>> rencontres;
            for(const auto& g:s.Gates)for(const auto& h:g.Holes){
                ++trous[h.Shape.c_str()];
                std::string t="P";
                t+=h.Shape.c_str();t+='/';t+=h.Mode.c_str();t+='/';t+=h.Axis.c_str();
                rencontres.emplace_back(g.Z,t);
                e.portes.push_back(t);
            }
            std::vector<std::pair<float,std::string>> cargos;
            for(const auto& o:s.Obstacles){
                ++formes[o.Shape.c_str()];++mouvements[o.Mode.c_str()];
                std::string t=o.X<0?"G":"D";
                t+=o.Y<0?"H":"B";t+=o.Shape.c_str();t+='/';t+=o.Mode.c_str();
                cargos.emplace_back(o.Z,t);
            }
            std::sort(cargos.begin(),cargos.end());
            for(size_t k=0;k<cargos.size();){
                const float debut=cargos[k].first;
                Textes groupe;
                while(k<cargos.size()&&cargos[k].first-debut<230.f)groupe.push_back(cargos[k++].second);
                std::sort(groupe.begin(),groupe.end());
                std::string t="C";
                for(const auto& v:groupe)t+="/"+v;
                rencontres.emplace_back(debut,t);
                e.obstacles.push_back(t);
            }
            std::sort(rencontres.begin(),rencontres.end());
            for(const auto& x:rencontres)e.ordre.push_back(x.second);
            for(auto* b:{&total,&profond}){
                const int debut=b==&total?0:256;
                if(i<debut)continue;
                ++b->secteurs;
                if(e.syncope<0)b->structures.insert(e.ordre);else ++b->syncopes;
                for(int j=1;j<=fenetre&&j<=i-debut;++j)b->comparer(e,historique[(i-j)%fenetre],j);
            }
            historique[i%fenetre]=std::move(e);
        }
    }
    std::printf("Syncope reports=%u blocs=%d distanceMin=16\n",reports,graines*longueur/32);
    total.afficher("S001-S512");
    profond.afficher("S257-S512");
    std::printf("Decor couleursRGB8=%zu matieres=%zu eclairages=%zu themesSol=%zu bandes=%d damier=%d double=%d\n",
                couleurs.size(),matieres.size(),eclairages.size(),solsAnnonces.size(),sols[0],sols[1],sols[2]);
    for(int i=0;i<6;++i)std::printf("Atelier %d nombre=%d\n",i,ateliers[i]);
    for(const auto& x:trous)std::printf("Ouverture %s nombre=%d\n",x.first.c_str(),x.second);
    for(const auto& x:formes)std::printf("Cargo %s nombre=%d\n",x.first.c_str(),x.second);
    for(const auto& x:mouvements)std::printf("Animation %s nombre=%d\n",x.first.c_str(),x.second);
    verifier(reports>0&&total.repSyncope==0,"Repetition de Syncope");
    verifier(total.identiques==0&&total.proches==0,"Repetition de structure");
    verifier(total.structures.size()+total.syncopes==total.secteurs,"Doublon standard");
    verifier(*std::min_element(sols.begin(),sols.end())>0&&couleurs.size()>1000,"Variete des sols et neons");
    verifier(trous.size()==4&&formes.size()==5&&mouvements.size()>=2,"Variete des obstacles");
    verifier(matieres.size()==3&&eclairages.size()==3&&solsAnnonces.size()==3,"Variete des ambiances");
}

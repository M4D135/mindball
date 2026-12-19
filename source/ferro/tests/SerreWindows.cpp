#include "PoseSerre.hpp"
#include <cassert>
#include <cstring>

int main(){
    for(const auto dims:{FVector2D{1100,690},FVector2D{440,680}}){
        Partie jeu;
        assert(poseserre::ouvrir(jeu));
        assert(jeu.etat().Stage==79&&jeu.stage().Status=="serre-voyage");
        jeu.fenetre(dims.X,dims.Y);
        const auto comparer=[&]{
            scene::Scene joueur,pose;
            joueur.construire(jeu,dims.X,dims.Y,false,false);
            pose.construire(jeu,dims.X,dims.Y,false,false,nullptr,true,true,true,true,nullptr,true);
            const auto vaisseau=[](const scene::Dessin& d){
                return d.forme==scene::Bille||d.pose.centre.w==float(scene::Cadre);
            };
            const auto plantes=[](const scene::Scene& s){
                return std::count_if(s.objets.begin(),s.objets.end(),[](const auto& d){
                    return d.forme==scene::ArbreSerre||d.forme==scene::FougereSerre;});
            };
            const auto verreGalerie=[](const scene::Scene& s){
                return std::count_if(s.objets.begin(),s.objets.end(),[&](const auto& d){
                    return d.pose.centre.w==float(scene::Verre)&&std::abs(d.pose.centre.x)>=s.vue.monde.x;});
            };
            const auto cloisons=[](const scene::Scene& s,float retrait){
                return std::count_if(s.objets.begin(),s.objets.end(),[&](const auto& d){
                    return d.secteur==0&&d.pose.centre.w==float(scene::Paroi)
                        &&std::abs(std::abs(d.pose.centre.x)-(s.vue.monde.x+retrait+2.f))<.001f;});
            };
            assert(plantes(joueur)==0&&verreGalerie(joueur)==0&&cloisons(joueur,0.f)==2);
            assert(plantes(pose)>10&&verreGalerie(pose)>0&&cloisons(pose,serre::retrait)==2);
            assert(joueur.portes.size()==pose.portes.size()&&!joueur.portes.empty());
            assert(std::memcmp(&joueur.vue,&pose.vue,sizeof joueur.vue)==0);
            assert(joueur.textures==pose.textures&&!joueur.textures[0].empty());
            const auto idem=[&](auto categorie){
                std::vector<scene::Pose> a,b;
                for(const auto& d:joueur.objets)if(categorie(d))a.push_back(d.pose);
                for(const auto& d:pose.objets)if(categorie(d))b.push_back(d.pose);
                return a.size()==b.size()&&!a.empty()&&!std::memcmp(a.data(),b.data(),a.size()*sizeof(scene::Pose));
            };
            assert(idem(vaisseau)&&idem([](const scene::Dessin& d){return d.porte>=0;})&&
                   idem([](const scene::Dessin& d){return d.pose.centre.w==float(scene::Bonus);}));
            std::printf("S%d %.0fx%.0f Joueur: %zu plantes / %zu verres, QA: %zu plantes / %zu verres; portes, vaisseau, loot, textures inchangés.\n",
                        jeu.etat().Stage+1,dims.X,dims.Y,size_t(plantes(joueur)),size_t(verreGalerie(joueur)),
                        size_t(plantes(pose)),size_t(verreGalerie(pose)));
        };
        comparer();
    }
}

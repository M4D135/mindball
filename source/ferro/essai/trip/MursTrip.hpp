// Les murs et les obstacles de l'essai « Trip ».
// Les vrais secteurs du jeu (Infini.hpp) : cloisons percées, cylindres, cubes, sphères, cônes, pyramides, cassables.
// La première section est écrite à la main : c'est elle qui apprend, sans un mot, que la boule rebondit
// sur un mur et qu'il faut amener la vitre devant son ouverture. La suivante ne bouge pas encore ;
// ce qui coulisse, monte ou se ferme vient à partir de la troisième.
// Repère : celui des secteurs du jeu, y vers le bas, x à l'échelle du couloir étroit (360 cm de demi-largeur) ;
// le moteur écarte lui-même les centres dans un couloir plus large, pas les tailles.
#pragma once
#include "../../Infini.hpp"
#include <algorithm>
#include <cmath>

namespace murstrip {
inline constexpr float kPremierMur = 900.f; // cm devant le départ : la première boule y rebondit
inline constexpr float kPercer = 292.f;     // cm devant la vitre : plus près, un obstacle touché éclate et la boule continue.
                                            // Elle reviendrait sinon en moins de trois dixièmes de seconde, en rafale.
inline constexpr float kMurRetour = 1040.f; // cm devant l'endroit où il se pose après un sommet : un mur l'attend, percé en face
inline constexpr float kReprise = 1750.f;   // cm : au-delà, la section a de nouveau tous ses murs et ses obstacles
inline constexpr float kDevantMur = 215.f;  // cm : les obstacles qui flanquent un mur sont à cette distance devant lui

inline FRicocheyGateData mur(const char* id, float z, const char* forme, float x, float y, float large, float haut, float epais = 110.f) {
    FRicocheyGateData g;
    g.Id = id; g.Color = "69e2ff"; g.Z = z; g.Thickness = epais;
    FRicocheyHoleData t;
    t.Shape = forme; t.X = x; t.Y = y; t.Width = large; t.Height = haut;
    g.Holes.Add(t);
    return g;
}
inline FRicocheyObstacleData solide(const char* id, float z, const char* forme, float x, float y, float large, float haut, float profond, int vies = 1) {
    FRicocheyObstacleData o;
    o.Id = id; o.Color = "69e2ff"; o.Z = z; o.Shape = forme; o.X = x; o.Y = y;
    o.Width = large; o.Height = haut; o.Depth = profond; o.bBreakable = true; o.HitPoints = vies;
    return o;
}

// Deux obstacles devant un mur, du côté où il est plein : la boule qui manque l'ouverture en rencontre souvent un.
inline void flanquer(FRicocheyStageData& s, float z, float cote, int sorte) {
    constexpr const char* formes[4][2] = {{"box", "sphere"}, {"pyramid", "cylinder"}, {"sphere", "cone"}, {"cylinder", "box"}};
    const auto& f = formes[sorte & 3];
    s.Obstacles.Add(solide("trip-flanc-haut", z, f[0], cote * 252, -112, 122, 126, 92));
    s.Obstacles.Add(solide("trip-flanc-bas", z + 70, f[1], cote * 250, 108, 124, 124, 96));
}

// La première section. Au départ la vitre est au centre et la boule part vers la droite : l'ouverture est à gauche.
inline void premiere(FRicocheyStageData& s) {
    s.Gates.Reset(); s.Obstacles.Reset();
    s.Gates.Add(mur("trip-mur-1", kPremierMur, "rect", -176, 14, 400, 400));
    // Par cette ouverture on voit déjà le premier obstacle.
    // Entre lui et le mur, du côté plein : deux obstacles. La première boule passe à côté d'eux.
    flanquer(s, kPremierMur - kDevantMur, 1.f, 0);
    s.Obstacles.Add(solide("trip-solide-1a", 1620, "sphere", -245, 40, 124, 124, 100));
    s.Obstacles.Add(solide("trip-solide-1b", 1690, "box", 215, -60, 116, 130, 92));
    s.Gates.Add(mur("trip-mur-2", 2300, "round", 115, -32, 445, 392));
    // Deux battants désaxés. Le premier tir dans leur intervalle
    // récompense immédiatement une trajectoire vers le centre.
    s.Obstacles.Add(solide("trip-verrou-haut", 2820, "box", 80, -118, 212, 200, 104));
    s.Obstacles.Add(solide("trip-verrou-bas", 2920, "box", -78, 124, 208, 192, 106));
    s.Obstacles.Add(solide("trip-solide-2a", 3230, "cylinder", -235, -85, 122, 122, 90));
    s.Obstacles.Add(solide("trip-solide-2b", 3250, "pyramid", 235, -80, 122, 128, 96));
    s.Obstacles.Add(solide("trip-solide-2c", 3390, "box", -240, 95, 112, 118, 88));
    s.Obstacles.Add(solide("trip-solide-2d", 3370, "sphere", 240, 95, 120, 120, 98));
    s.Gates.Add(mur("trip-mur-3", 4020, "losange", -132, 0, 524, 455));
    s.Obstacles.Add(solide("trip-solide-3a", 4960, "cone", -225, -40, 124, 132, 100));
    s.Obstacles.Add(solide("trip-solide-3b", 5010, "cylinder", 225, 50, 124, 124, 92));
    s.Gates.Add(mur("trip-mur-4", 5470, "rect", 140, 27, 375, 370));
    s.Span = 6140;
}
// Les suivantes. rang : 1 pour la deuxième section de la partie, 2 pour la troisième…
inline void adoucir(FRicocheyStageData& s, int rang) {
    // Une formation de quatre se lit en deux rangs, pas en tas ; derrière une autre, elle n'en garde qu'un.
    for (int i = s.Obstacles.Num() - 1; i >= 0; --i) {
        const auto& o = s.Obstacles[i];
        if (!o.Id.ends_with("-2") && !o.Id.ends_with("-3")) continue;
        bool derriere = false;
        for (const auto& a : s.Obstacles) derriere |= a.Z < o.Z - 400.f && a.Z > o.Z - 1300.f;
        if (derriere) s.Obstacles.RemoveAt(i);
    }
    for (auto& o : s.Obstacles) if (o.Id.ends_with("-2") || o.Id.ends_with("-3")) o.Z += 170.f;
    for (int i = 0; i < s.Gates.Num(); ++i) {
        auto& g = s.Gates[i];
        for (auto& t : g.Holes) {
            if (rang < 2) { // rien ne bouge encore, et les ouvertures sont larges
                t.Mode = "hole"; t.Amplitude = 0;
                t.Width = std::max(t.Width, 600.f); t.Height = std::max(t.Height, 410.f);
            }
            // Une ouverture fixe n'est jamais tout à fait en face : on voit le mur renvoyer la boule, et l'on va la chercher.
            if (t.Mode != "slider" && t.Mode != "double_guillotine" && t.Shape != "triangle") {
                t.Width = std::clamp(t.Width, 600.f, 640.f); t.Height = std::max(t.Height, 420.f);
                const float cote = i % 2 ? -1.f : 1.f;
                t.X = cote * (42.f + .6f * std::abs(t.X));
                bool place = i > 0 && g.Z - kDevantMur > s.Gates[i - 1].Z + 300.f;
                for (const auto& o : s.Obstacles) place &= std::abs(o.Z - g.Z + kDevantMur) > 450.f;
                if (place) flanquer(s, g.Z - kDevantMur, -cote, i + rang);
            }
        }
    }
    // À chaque section sa cadence. On alterne flancs et hauteur.
    // Les guillotines et les ascenseurs de l'Infini gardent leur course.
    const float sens=(rang&1)?1.f:-1.f;
    for(int i=0;i<s.Gates.Num();++i){
        auto& g=s.Gates[i];if(g.Holes.IsEmpty())continue;
        auto& h=g.Holes[0];
        const float cote=(i&1)?-sens:sens;
        if(rang>=2&&(h.Mode=="double_guillotine"||g.Id=="derive-ascenseur"))continue;
        if(i==0){
            h.Shape=rang%3?"rect":"round";
            h.X=165.f*cote;h.Y=rang%4<2?-28.f:28.f;
            h.Width=rang<3?404.f:338.f;h.Height=365.f;
            h.Axis="y";h.Amplitude=rang<3?0.f:32.f;
            h.Mode=rang<3?"fixed":"slider";h.Period=3.8f;
        }else if(h.Shape!="triangle"){
            const bool haut=(rang+i)%3==0;
            h.X=cote*(haut?65.f:126.f);
            h.Y=(i%2?1.f:-1.f)*(haut?77.f:28.f);
            h.Width=h.Shape=="losange"?535.f:haut?455.f:394.f;
            h.Height=haut?307.f:376.f;
            if(h.Mode=="slider")h.Amplitude=std::min(h.Amplitude,36.f);
        }
    }
    // Chicane de fin de section. Les deux ouvertures sont praticables
    // à la raquette mais ne partagent pas d'axe de tir. On conserve une
    // marge de 260 cm derrière la dernière formation, même en mouvement.
    const float fin=s.Span-415.f;
    float dos=0.f;
    for(const auto& o:s.Obstacles)dos=std::max(dos,o.Z+o.Depth);
    for(const auto& g:s.Gates)dos=std::max(dos,g.Z+g.Thickness);
    if(rang>=2&&fin-535.f>dos+260.f){
        auto porte=mur("trip-sas",fin-535.f,"rect",-sens*169.f,-27.f,321.f,355.f,84.f);
        if(rang%3==0){
            auto& h=porte.Holes[0];h.Axis="y";h.Mode="slider";
            h.Amplitude=44.f;h.Period=3.2f;
        }
        s.Gates.Add(porte);
    }
    s.Gates.Add(mur("trip-sortie",fin,rang%3?"rect":"round",
        sens*172.f,32.f,rang<2?384.f:317.f,360.f,88.f));
    // Un rideau ajouré de briques cassables entre les secteurs. Le joueur
    // choisit son passage : milieu libre, diagonale ou cible à abattre.
    if(rang>=2){
        for(int i=0;i<3;i++){
            const int vide=(rang+i)%3;
            for(int j=0;j<3;j++){
                if(j==vide)continue;
                auto b=solide("trip-brique",480.f+30.f*i,"box",
                    (j-1)*181.f,(i-1)*134.f,162.f,115.f,76.f);
                s.Obstacles.Add(b);
            }
        }
    }
    // Une cible en quinconce dans une rangee dégagée. Elle se lit de loin,
    // a sa propre profondeur et s'effrite dès le premier coup. Les deux
    // côtés restent jouables. Aucun objet ajouté dans une porte.
    for (int i=0, rangee=0, n=s.Obstacles.Num(); i<n; ++i) {
        const auto& o=s.Obstacles[i];
        if (!o.Id.ends_with("-0")) continue;
        const int motif=(rang+rangee++)%4;
        const float z=o.Z+435.f;
        if (z+215.f>s.Span) continue;
        bool libre=true;
        for(const auto& g:s.Gates) if(z>g.Z-280.f&&z<g.Z+g.Thickness+215.f)libre=false;
        for(const auto& b:s.Obstacles) if(z>b.Z-190.f&&z<b.Z+b.Depth+95.f)libre=false;
        if(!libre)continue;
        constexpr const char* formes[]={"box","cylinder","sphere","pyramid"};
        auto bloc=solide("trip-noyau",z,formes[motif],motif&1?58.f:-58.f,
                         motif<2?48.f:-48.f,172.f,169.f,100.f);
        if(rang>2){
            bloc.Mode="move_y";bloc.Amplitude=71.f;
            bloc.Speed=1.35f+.16f*motif;bloc.Phase=.75f*rang;
        }
        s.Obstacles.Add(bloc);
    }
    if (rang < 2) for (auto& o : s.Obstacles) { o.Mode = "fixed"; o.Amplitude = 0; o.HitPoints = 1; }
}
} // namespace murstrip

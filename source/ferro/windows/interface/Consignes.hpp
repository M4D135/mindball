#pragma once
#include <cmath>
#include <string_view>
#include <vector>

namespace ui::toile {
// Largeur réservée par le menu Mac en millièmes de corps. GDI dessine
// ses propres lettres. Chaque origine est arrondie après cumul pour éviter
// qu'une fraction de pixel perdue par lettre décale les longues consignes.
inline int largeurConsigne(wchar_t c) {
    constexpr int majuscules[]{648,685,722,704,611,574,759,722,259,519,667,556,871,722,760,648,760,685,648,574,722,611,926,611,648,611};
    constexpr int minuscules[]{537,593,537,593,537,296,574,556,222,222,519,222,853,556,574,593,593,333,500,315,556,500,758,518,500,480};
    if(c>=L'A'&&c<=L'Z')return majuscules[c-L'A'];
    if(c>=L'a'&&c<=L'z')return minuscules[c-L'a'];
    if(c>=L'0'&&c<=L'9')return 556;
    switch(c){
        case L' ':case L'·':case L',':case L'.':case L':':return 278;
        case L'/':return 333;
        case L'à':case L'á':case L'ç':case L'è':case L'é':case L'ê':case L'ë':return 537;
        case L'É':case L'È':return 611;
        case L'í':case L'î':case L'ï':return 222;
        case L'ô':case L'ó':return 574;
        case L'ñ':case L'ù':case L'ú':case L'û':case L'ü':return 556;
        default:return 0;
    }
}

inline int pasConsigne(std::wstring_view texte,double corps,std::vector<int>& pas) {
    pas.clear();
    int position=0;
    double avance=0.;
    for(size_t i=0;i<texte.size();++i){
        const int largeur=largeurConsigne(texte[i]);
        // En présence d'un autre alphabet, d'une marque combinée ou d'un
        // symbole inconnu, laisser toute la ligne au compositeur du système.
        if(!largeur){pas.clear();return 0;}
        avance+=largeur;
        if(texte[i]==L'r'&&i+1<texte.size()){
            switch(texte[i+1]){
                case L',':avance-=92.;break;
                case L'e':case L'o':avance-=18.;break;
                case L'n':avance+=18.;break;
            }
        }
        const int suivant=int(std::lround(avance*corps*.001));
        pas.push_back(suivant-position);
        position=suivant;
    }
    return position;
}

// Même centrage dans la boîte du bouton et même progression des origines
// que sur Mac. Les trois traductions de l’étape ont les mêmes avances,
// à un millième de corps près sur le S initial de Stage.
inline int pasBouton(std::wstring_view texte,double corps,std::vector<int>& pas) {
    constexpr int capitales[]{685,704,741,741,648,593,759,741,295,556,722,593,907,741,778,667,778,722,649,611,741,630,944,667,667,648};
    pas.clear();
    const bool etape=texte.size()==9 && texte[6]>=L'1' && texte[6]<=L'8'
        && texte.substr(7)==L"/8" && (texte.starts_with(L"Étape ")
        || texte.starts_with(L"Stage ") || texte.starts_with(L"Etapa "));
    constexpr int pasEtape[]{648,352,574,611,574,278,556,371,556};
    int position=0, avance=0;
    for(size_t i=0;i<texte.size();++i){
        const wchar_t c=texte[i];
        if(etape) avance+=pasEtape[i]+(i==0&&c==L'S');
        else if(c>=L'A'&&c<=L'Z') avance+=capitales[c-L'A'];
        else if(c==L' '||c==L':') avance+=278;
        else if(c==L'Í') avance+=295;
        else {pas.clear();return 0;}
        if(i+1<texte.size()){
            const wchar_t d=texte[i+1];
            if(c==L'P'&&d==L'A')avance-=74;
            if(c==L'R'&&d==L'T')avance-=18;
            if(c==L'T'&&d==L'A')avance-=92;
            if(c==L'T'&&d==L':')avance-=111;
        }
        const int suivant=int(std::lround(avance*corps*.001));
        pas.push_back(suivant-position);
        position=suivant;
    }
    return position;
}
}

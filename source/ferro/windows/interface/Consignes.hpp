#pragma once
#include <algorithm>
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

// Sous un bonus, les phrases en minuscules ont les mêmes avances que
// les consignes. Pour les noms en capitales, chiffres, ligatures et
// alphabets non mesurés, conserver le placement du système.
inline int pasLegende(std::wstring_view texte,double corps,std::vector<int>& pas) {
    pas.clear();
    if(texte.find(L"fi")!=texte.npos||texte.find(L"fl")!=texte.npos)return 0;
    bool lettre=false;
    for(const auto c:texte){
        if(c>=L'a'&&c<=L'z')lettre=true;
        else if(c!=L' '&&c!=L','&&c!=L'.'&&(c<L'à'||c>L'ü'))return 0;
    }
    return lettre?pasConsigne(texte,corps,pas):0;
}

// Le dessin Arial de repli est plus fin et légèrement plus bas et à droite.
// Reprendre au plus un sous-pixel sur les bords gauche et haut, sans
// déplacer les origines ni épaissir deux fois les intersections.
inline unsigned encreConsigne(const unsigned char* p,int pas,bool droite,bool dessous) {
    unsigned char encre=*p;
    if(droite)encre=std::max(encre,p[4]);
    if(dessous)encre=std::max(encre,p[pas]);
    return encre;
}

// Les capitales grasses d'Arial manquent de poids sur les montants.
// Garder le centre des boutons. Le titre aligné à gauche grandit vers la
// marge, sans décaler la fin du mot. Le masque est à triple définition.
inline unsigned encreGrasse(const unsigned char* p,int x,int y,int largeur,bool centre) {
    unsigned char encre=*p;
    if(x+1<largeur)encre=std::max(encre,p[4]);
    if(centre && x>0)encre=std::max(encre,p[-4]);
    if(!centre && x+2<largeur)encre=std::max(encre,p[8]);
    if(y>0)encre=std::max(encre,p[-4*largeur]);
    return encre;
}

inline bool estEtape(std::wstring_view texte) {
    if(texte.size()==3)return texte[0]>=L'1' && texte[0]<=L'8' && texte.substr(1)==L"/8";
    return texte.size()==9 && texte[6]>=L'1' && texte[6]<=L'8'
        && texte.substr(7)==L"/8" && (texte.starts_with(L"Étape ")
        || texte.starts_with(L"Stage ") || texte.starts_with(L"Etapa "));
}

inline bool titrePause(std::wstring_view texte) {
    return texte==L"PAUSE" || texte==L"PAUSA" || estEtape(texte);
}

// Sur le masque à triple définition, un seul point vers la marge
// compense le bord droit du grand titre en Arial. La mesure reste intacte.
inline int retraitTitrePause(std::wstring_view texte,double corps,bool arial) {
    return arial && corps>=20. && (texte==L"PAUSE" || texte==L"PAUSA") ? 1 : 0;
}

// Au repli sur Arial, les lettres claires perdent du contraste sur le verre.
// Ne renforcer que les bords déjà couverts, sans élargir le masque ni
// modifier l’opacité des pixels pleins. Les petites tailles restent natives.
inline double contrastePause(std::wstring_view texte,double corps,bool gras,bool centre,float alpha) {
    if(alpha<1.f||corps<=10.)return 0.;
    const double intensite=std::min(1.,(corps-10.)/6.);
    if(!gras)return centre?0.:.55*intensite;
    if(!centre)return intensite*(estEtape(texte)?.70:titrePause(texte)?.50:0.);
    // Les boutons secondaires en casse mixte ont un autre dessin.
    for(const wchar_t c:texte)if(c>=L'a'&&c<=L'z')return 0.;
    return .28*intensite;
}

inline double encrePause(double couverture,double contraste) {
    return couverture+contraste*couverture*(1.-couverture);
}

inline bool outilPause(std::wstring_view texte) {
    return texte==L"Cuaderno" || texte==L"Carnet" || texte==L"Notebook"
        || texte==L"Avertissement" || texte==L"Warning" || texte==L"Advertencia";
}

// Les petits libellés en Arial laissent un liseré trop fin à gauche.
// Reprendre au plus un quart de pixel vers la marge, sans bouger la ligne.
inline double renfortOutil(std::wstring_view texte,double corps,bool pause,bool arial) {
    if(!pause||!arial||corps<=10.||!outilPause(texte))return 0.;
    return .25*std::min(1.,(corps-10.)/6.);
}

inline double encreOutil(double ici,double droite,double force) {
    return ici+force*std::max(0.,droite-ici);
}

// Les repères numériques et les deux boutons supérieurs de la pause
// suivent les mêmes avances que sur Mac dans les trois langues.
inline int pasBouton(std::wstring_view texte,double corps,std::vector<int>& pas) {
    constexpr int capitales[]{685,704,741,741,648,593,759,741,295,556,722,593,907,741,778,667,778,722,649,611,741,630,944,667,667,648};
    pas.clear();
    const bool etape=estEtape(texte);
    // Pour « Cuaderno », les avances natives de Windows rapprochent davantage
    // les lettres du dessin Mac sur fond de verre comme sur fond opaque.
    const bool outil=outilPause(texte)&&texte!=L"Cuaderno";
    constexpr int minuscules[]{574,611,574,611,574,333,611,593,258,278,574,258,906,593,611,611,611,389,537,352,593,520,814,537,519,519};
    int position=0, avance=0;
    for(size_t i=0;i<texte.size();++i){
        const wchar_t c=texte[i];
        if(c>=L'A'&&c<=L'Z') avance+=capitales[c-L'A'];
        else if((etape||outil)&&c>=L'a'&&c<=L'z') avance+=minuscules[c-L'a'];
        else if(etape) avance+=c==L'É'?648:c==L' '?278:c==L'/'?371:556;
        else if(c==L' '||c==L':'||c==L'\'') avance+=278;
        else if(c==L'-') avance+=407;
        else if(c==L'Œ') avance+=1093;
        else if(c==L'Á') avance+=capitales[0];
        else if(c==L'É'||c==L'È') avance+=capitales[L'E'-L'A'];
        else if(c==L'Í') avance+=capitales[L'I'-L'A'];
        else if(c==L'Ó') avance+=capitales[L'O'-L'A'];
        else {pas.clear();return 0;}
        if(i+1<texte.size()){
            const wchar_t d=texte[i+1];
            if(c==L'A'&&d==L'v')avance-=18;
            if(c==L'r'&&d==L'n')avance+=18;
            if(c==L'W'&&d==L'a')avance-=37;
            if(c==L'P'&&d==L'A')avance-=74;
            if(c==L'R'&&d==L'T')avance-=18;
            if(c==L'W'&&d==L'A')avance-=24;
            if((c==L'A'||c==L'L')&&d==L'T')avance-=92;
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

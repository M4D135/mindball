// Outil de préparation sur Mac. Les libellés sont ceux que le jeu dessine
// réellement. Aucun fichier de police, alphabet ni écran de jeu dans le paquet.
#include "Hud.hpp"
#include "Police.hpp"
#include "../../essai/trip/tests/MainSimulee.hpp"
#include "../../Partie.hpp"
#include <bit>
#include <fstream>
#include <iostream>
#include <set>

using Octets = std::vector<std::uint8_t>;
using Libelle = std::pair<std::string,bool>;
static std::set<Libelle> textes;

void ui::toile::relever(const FString& s,bool gras){
    textes.emplace(s,gras);
}

// Octet de commande : longueur moins un sur 7 bits. Le bit de poids fort
// signale une plage uniforme. Sinon, les octets de couverture suivent.
static Octets comprimer(const Octets& a){
    Octets r;
    auto plage=[&](size_t i){
        return i+2<a.size()&&a[i]==a[i+1]&&a[i]==a[i+2];
    };
    for(size_t i=0;i<a.size();){
        const size_t debut=i,fin=std::min(i+128,a.size());
        if(plage(i)){
            do ++i;while(i<fin&&a[i]==a[debut]);
            r.push_back(128+i-debut-1);
            r.push_back(a[debut]);
        }else{
            do ++i;while(i<fin&&!plage(i));
            r.push_back(i-debut-1);
            r.insert(r.end(),a.begin()+debut,a.begin()+i);
        }
    }
    return r;
}

static void imprimer(std::ostream& f,const Libelle& libelle){
    using namespace ui::toile;
    const auto& [s,gras]=libelle;
    const int corps=s=="PAUSE"||s=="PAUSA"?192:gras?96:80;
    Police police(corps,gras);
    const auto m=police.mesurer(s);
    Image image;
    // L’accent du Í final dans « CONFORT: SÍ » dépasse l’avance.
    const int marge=corps/8;
    image.ouvrir(int(std::ceil(m.largeur))+2*marge,int(std::ceil(m.haut))+int(std::ceil(m.bas))+2*marge,1.);
    if(s.size()>255||image.w>8192)throw std::runtime_error("Ligne trop longue");
    police.tracer(image,s,marge,marge+std::ceil(m.haut),{1,1,1,1});
    Octets alpha;
    for(size_t i=3;i<image.pixels.size();i+=4)alpha.push_back(image.pixels[i]);
    const auto r=comprimer(alpha);
    static_assert(std::endian::native==std::endian::little&&sizeof(float)==4);
    auto ecrire=[&](auto v){f.write(reinterpret_cast<const char*>(&v),sizeof v);};
    ecrire(std::uint8_t(s.size()));ecrire(std::uint8_t(gras));
    ecrire(std::uint16_t(corps));ecrire(std::uint16_t(image.w));ecrire(std::uint16_t(image.h));
    ecrire(float(m.largeur));ecrire(float(m.haut));ecrire(float(m.bas));
    ecrire(std::uint32_t(r.size()));
    f.write(s.data(),s.size());
    f.write(reinterpret_cast<const char*>(r.data()),r.size());
}

int main(int argc,char** argv){
    if(argc!=2)return 2;
    Partie jeu{ERicocheyBareme::Ferro};
    if(!jeu.demarrerTrip())return 1;
    trip::courant().sortie=1;
    ui::Etat vue;
    vue.ecran=ui::Ecran::Pause;
    for(int langue=0;langue<3;++langue)for(int n=0;n<nuit::kHeures;++n){
        vue.langue=langue;
        vue.confort=n%2!=0;
        jeu.aventureEssai().laNuit.heures=n;
        ui::Hud hud;
        hud.dessiner(956,440,vue,jeu,1.);
        hud.dessiner(440,956,vue,jeu,1.);
    }
    if(textes.empty())return 1;
    std::ofstream f(argv[1],std::ios::binary);
    f.exceptions(std::ios::failbit|std::ios::badbit);
    f.write("RTP1",4);
    for(const auto& l:textes)imprimer(f,l);
    std::cout<<textes.size()<<" libellés, "<<f.tellp()<<" octets\n";
    f.close();
}

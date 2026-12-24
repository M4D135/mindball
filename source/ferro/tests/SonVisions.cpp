// Mixeur du jeu en mémoire. Aucun périphérique ouvert, aucun marqueur déclaré joué.
#include "Effets.hpp"
#include "Son.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

namespace {
using K=ERicocheyPowerUpKind;
constexpr int pas=120, trames=son::detail::frequence/pas, stereo=2*trames;
static_assert(trames*pas==son::detail::frequence);
enum class Mode { Temoin, Normal, Confort, Bascule, SansDub };
struct Piste {
    std::vector<float> pcm;
    std::vector<uint64> marqueurs;
    float pic=0;
};
void verifier(bool ok,const char* raison){
    if(!ok){std::fprintf(stderr,"SonVisions - %s\n",raison);std::exit(1);}
}
Piste rendre(K k,Mode mode,int duree){
    using namespace std::chrono_literals;
    fx::Effets effets;
    Piste p;
    p.pcm.resize(duree*stereo);
    p.marqueurs.resize(duree);
    son::volumes(0,1);
    son::ambiance(true,false,5);
    son::detail::demarrer();
    // Même amorce sèche de 72 000 trames pour remplir l'historique des échos.
    float amorce[stereo]{};
    for(int i=-3*pas/2;i<duree;++i){
        if(i==0&&mode!=Mode::Temoin)effets.bonus(k);
        const bool confort=mode==Mode::Confort||(mode==Mode::Bascule&&i>=2*pas);
        const float dose=effets.deformationSon(confort);
        if(confort)verifier(dose==0,"dose non nulle en Confort");
        // Slow consomme la même enveloppe et le même filtre que Ganja, sans l'arrangement.
        const auto capsule=mode==Mode::SansDub&&i>=0?K::Slow:effets.capsuleSon;
        son::filtreBonus(dose,capsule,son::VarianteCapsule::Classique,confort);
        const auto limite=std::chrono::steady_clock::now()+10s;
        while(!son::detail::musiquePreteQA(trames)){
            verifier(std::chrono::steady_clock::now()<limite,"synthèse bloquée");
            std::this_thread::sleep_for(1ms);
        }
        float* bloc=i<0?amorce:p.pcm.data()+i*stereo;
        const auto marqueur=son::detail::melanger(bloc,trames);
        verifier((marqueur&(uint64(1)<<32))!=0,"bloc musical incomplet");
        if(i>=0)p.marqueurs[i]=marqueur;
        for(int j=0;j<stereo;++j){
            verifier(std::isfinite(bloc[j])&&std::abs(bloc[j])<1.f,"PCM invalide ou saturé");
            p.pic=std::max(p.pic,std::abs(bloc[j]));
        }
        effets.avancer(1.f/pas,confort);
    }
    verifier(!son::phaseMusicale().audible,"une sortie réelle a été déclarée");
    son::detail::arreter();
    return p;
}

double ecart(const Piste& a,const Piste& b,int debut,int fin){
    double somme=0;
    for(int i=debut*stereo;i<fin*stereo;++i){
        const double d=double(a.pcm[i])-b.pcm[i];
        somme+=d*d;
    }
    return std::sqrt(somme/((fin-debut)*stereo));
}
void dub(const Piste& ganja,int duree){
    const auto slow=rendre(K::Ganja,Mode::SansDub,duree);
    // Le premier bloc dont la phase du temps se replie contient le premier battement.
    int battement=1;
    const auto phase=[&](int i){return ganja.marqueurs[i]&65535u;};
    while(battement<pas&&phase(battement)>=phase(battement-1))++battement;
    verifier(battement>1&&battement<pas,"premier battement absent");
    verifier(ecart(ganja,slow,0,battement)==0,"Dub avant le battement");
    const double attaque=ecart(ganja,slow,battement,battement+12);
    const double plateau=ecart(ganja,slow,2*pas,4*pas);
    int basses=0;
    for(int i=2*pas;i<4*pas;++i)
        basses+=(ganja.marqueurs[i]>>40)!=(slow.marqueurs[i]>>40);
    verifier(attaque>.0001&&plateau>.001&&basses>0,"arrangement Dub ou réaction des basses absents");
    std::printf("Ganja / Slow  premier temps %.3f s  RMS attaque %.7f  plateau %.7f  marqueurs de basses distincts %d/%d\n",
                double(battement)/pas,attaque,plateau,basses,2*pas);
}
}

int main(){
    const auto temoin=rendre(K::Other,Mode::Temoin,12*pas);
    verifier(temoin.pic>.01f,"témoin silencieux");
    std::printf("PCM %d Hz stéréo, sans sortie. Pic témoin %.7f\n",son::detail::frequence,temoin.pic);
    Piste bleue;
    for(K k:{K::RealiteBleue,K::RealiteRouge,K::Ganja}){
        const int fin=int(fx::Effets::dureeAudio(k)*pas);
        const int duree=fin+2*pas;
        verifier(duree<=int(temoin.marqueurs.size()),"témoin trop court");
        const auto normal=rendre(k,Mode::Normal,duree);
        const auto confort=rendre(k,Mode::Confort,duree);
        const auto bascule=rendre(k,Mode::Bascule,3*pas);
        verifier(ecart(normal,temoin,0,1)==0,"attaque non nulle au départ");
        const double debut=ecart(normal,temoin,12,32);
        const double plateau=ecart(normal,temoin,2*pas,4*pas);
        const double queue=ecart(normal,temoin,fin-84,fin-54);
        const double apres=ecart(normal,temoin,fin+pas,duree);
        verifier(debut>.0001&&plateau>.001&&queue>.0001&&apres==0,"enveloppe PCM ou extinction incorrecte");
        verifier(ecart(confort,temoin,0,duree)==0,"Confort diffère du témoin");
        verifier(ecart(bascule,normal,0,2*pas)==0&&ecart(bascule,temoin,2*pas,3*pas)==0,
                 "Confort à chaud ne restitue pas le témoin dès la première trame");
        for(int i=0;i<duree;++i){
            verifier((normal.marqueurs[i]&0xffffffffu)==(temoin.marqueurs[i]&0xffffffffu),"tempo décalé");
            verifier(confort.marqueurs[i]==temoin.marqueurs[i],"marqueurs modifiés en Confort");
        }
        const char* nom=k==K::RealiteBleue?"Bleue":k==K::RealiteRouge?"Rouge":"Ganja";
        std::printf("%s %.1f s  pic %.7f  RMS / témoin début %.7f  plateau %.7f  fin %.7f  après %.7f  Confort et bascule OK\n",
                    nom,double(fin)/pas,normal.pic,debut,plateau,queue,apres);
        if(k==K::RealiteBleue)bleue=normal;
        if(k==K::RealiteRouge){
            const auto separation=ecart(normal,bleue,2*pas,4*pas);
            verifier(separation>.001,"rouge et bleue confondues");
            std::printf("Rouge / Bleue  RMS plateau %.7f\n",separation);
        }
        if(k==K::Ganja)dub(normal,duree);
    }
}

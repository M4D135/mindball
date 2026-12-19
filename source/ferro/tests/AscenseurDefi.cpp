#include "ChallengerCourbe.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using namespace challenger;
    using P=ascenseurrecette::Phase;
    // Trois exécutions du vrai défi. La seule différence entre les
    // recettes est l'origine de phase du même panneau mobile.
    float libreY=0.f;
    for(const auto variante:{P::Libre,P::Fermee,P::Fermeture}){
        Defi d(414,260,volumecouloir::DirectionBanc::gauche,variante);
        unsigned contacts=0,statiques=0,pasService=0,choc=0,sorties=0;
        for(unsigned t=0;t<ascenseurrecette::fin&&!d.etat().termine;++t){
            const auto v=d.etat();
            d.pas(ascenseurrecette::commande(*d.porteMobile(),t,414,260));
            const auto& e=d.etat();
            if(d.contacts().empty()&&!e.tenue){
                assert(sasmobilemonde::norme(e.bille-(v.bille+v.vitesse*dt))<1e-8);
                assert(sasmobilemonde::norme(e.vitesse-v.vitesse)<1e-8);
            }
            if(e.tick==74){
                const auto mur=d.porteMobile()->maillage(d.tempsPorte());
                const auto trou=d.porteMobile()->ouverture(d.tempsPorte());
                const auto y=double(trou.Y)-trou.Height*.5;
                const auto visible=std::count_if(mur.begin(),mur.end(),[&](const auto& sommet){
                    return sommet.t[3]>.5f&&std::abs(sommet.p[1]-y)<.0001;
                });
                assert(visible>=4);
                if(variante==P::Libre)libreY=float(y);
                if(variante==P::Fermee)assert(y-libreY>40.);
                std::printf("Image témoin t74 : phase %d, lèvre Y %.5f, %td sommets.\n",int(variante),y,visible);
            }
            if(t>=ascenseurrecette::service)assert(e.arc==v.arc);
            for(const auto& evt:d.contacts()){
                assert(evt.genre!=Event::Budget);
                if(evt.genre==Event::Service){
                    ++pasService;assert(e.tick==ascenseurrecette::service+1);
                    assert(std::abs(evt.position.z-705.333333333)<1e-6&&e.vitesse.z==1120.);
                }
                sorties+=evt.genre==Event::Sortie;
                statiques+=evt.genre==Event::MurOuSas;
                if(evt.genre==Event::Ascenseur){
                    ++contacts;choc=e.tick;
                    const auto instant=d.tempsPorte()-dt+evt.t;
                    const auto porte=d.porteMobile()->ouverture(instant);
                    const auto fin=d.porteMobile()->ouverture(d.tempsPorte());
                    const auto ecart=std::abs(porte.Y-fin.Y);
                    assert(ecart<=d.porteMobile()->vitesseMax()*dt+.001);
                    assert(d.porteMobile()->maillage(instant).size()==d.porteMobile()->maillage(d.tempsPorte()).size());
                    if(variante==P::Fermee){
                        assert(choc==77&&evt.normale.z<-.999&&std::abs(e.vitesse.z+1120.)<1e-8);
                        assert(std::abs(evt.position.z-(827.06536865-R))<1e-6);
                    }else{
                        assert(variante==P::Fermeture&&choc==89&&evt.normale.y>.999);
                        assert(std::abs(evt.position.z-900.)<.003&&std::abs(e.vitesse.z-1120.)<1e-8&&e.vitesse.y>100.);
                    }
                    std::printf("Ascenseur seul : phase %d, tick %u, t %.9f, z %.6f, ouverture Y contact %.9f, trame %.9f.\n",
                                int(variante),choc,evt.t,evt.position.z,porte.Y,fin.Y);
                }
            }
        }
        assert(pasService==1&&statiques==0&&contacts==unsigned(variante!=P::Libre));
        if(variante==P::Fermee)assert(sorties==1&&d.etat().tick==99);
        else assert(sorties==0&&d.etat().tick==ascenseurrecette::fin&&d.etat().bille.z>1100.);
        std::printf("Commandes identiques : variante %d, %u mobile, %u statique, %u sorties, fin z %.3f.\n",
                    int(variante),contacts,statiques,sorties,d.etat().bille.z);
    }
}

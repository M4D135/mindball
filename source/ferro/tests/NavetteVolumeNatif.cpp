#include "ChallengerCourbe.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using namespace challenger;
    using C=navetterecette::Cas;
    Defi ouvert(414,260,volumecouloir::DirectionBanc::gauche,{},C::Ouvert);
    Defi ferme(414,260,volumecouloir::DirectionBanc::gauche,{},C::Ferme);
    Defi pince(414,260,volumecouloir::DirectionBanc::gauche,{},C::Pince);
    std::array<Defi*,3> tous{&ouvert,&ferme,&pince};
    std::array<unsigned,3> bords{},pertes{};
    unsigned rebonds=0,apresPerte=0;
    for(unsigned t=0;t<navetterecette::fin;++t){
        std::vector<std::pair<Event,V>> balle;
        const auto ref=ouvert.etat();
        for(unsigned j=0;j<tous.size();++j){
            auto& d=*tous[j];
            d.pas(navetterecette::commande(C(j),t));
            assert(!d.etat().termine&&d.etat().tick==t+1);
            assert(sasmobilemonde::norme(d.etat().bille-ouvert.etat().bille)<1e-10);
            assert(sasmobilemonde::norme(d.etat().vitesse-ouvert.etat().vitesse)<1e-10);
            std::vector<std::pair<Event,V>> ev;
            for(const auto& evt:d.contacts()){
                assert(evt.genre!=Event::NavetteSuspendue&&evt.genre!=Event::Ascenseur&&evt.genre!=Event::Raquette);
                if(evt.genre==Event::BordNavette){
                    ++bords[j];assert(j==1&&d.etat().tick==106&&d.coqueVisible());
                    assert(d.etat().raquette.origine.z+navetteascenseur::demiEpaisseur<d.porteMobile()->front());
                }else if(evt.genre==Event::PerteNavette){
                    ++pertes[j];assert(j==2&&d.etat().tick==272&&!d.coqueVisible());
                    assert(d.etat().arc+distanceRaquette>d.porteMobile()->front());
                    assert(d.etat().arc+distanceRaquette<d.porteMobile()->front()+d.porteMobile()->epaisseur());
                }else ev.emplace_back(evt.genre,evt.position);
            }
            if(j==0){balle=ev;for(const auto& evt:ev)rebonds+=evt.first==Event::MurOuSas;}
            else{
                assert(balle.size()==ev.size());
                for(unsigned n=0;n<ev.size();++n)
                    assert(ev[n].first==balle[n].first&&sasmobilemonde::norme(ev[n].second-balle[n].second)<1e-10);
            }
        }
        if(!pince.coqueVisible()&&t>=272){
            assert(balle.empty());
            assert(sasmobilemonde::norme(pince.etat().bille-(ref.bille+ref.vitesse*dt))<1e-8);
            ++apresPerte;
        }
    }
    assert(ouvert.etat().arc>ouvert.porteMobile()->front()+ouvert.porteMobile()->epaisseur()&&ouvert.coqueVisible());
    assert(bords[0]==0&&bords[1]==1&&bords[2]==0);
    assert(pertes[0]==0&&pertes[1]==0&&pertes[2]==1&&rebonds==2&&apresPerte==28);
    std::printf("Recettes commande navette : ouvert s %.6f franchi, fermé s %.6f bord t106 unique, pincement s %.6f t272 unique.\n",
               ouvert.etat().arc,ferme.etat().arc,pince.etat().arc);
    const auto& e=pince.etat();
    std::printf("Projectile identique à chaque pas des trois cas : 2 vrais chocs distants, %u pas après perte, XYZ=(%.8f %.8f %.8f).\n",
                apresPerte,e.bille.x,e.bille.y,e.bille.z);
}

#include "ChampRaquetteAudit.hpp"
#include "Partie.hpp"
#include "LootEnVol.hpp"
#include "RicocheyOriginalArtSpec.h"
#include "Son.hpp"
#include <array>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <thread>

int main(){
    using E=ERicocheySimEvent;
    unsigned confirmations=0;
    for(const auto dims:{FVector2D(1376,774),FVector2D(800,600),FVector2D(440,680)}){
        Partie p,temoin;
        p.fenetre(dims.X,dims.Y);temoin.fenetre(dims.X,dims.Y);
        assert(p.demarrerPresentation()&&p.lootEnVol());
        assert(temoin.demarrerPresentation()&&temoin.lootEnVol());
        champraquette::Resultat audit;
        unsigned prises=0, contacts=0, dernierCoup=0, differe=0, pouss=0;
        for(int i=0;i<120*int(Partie::secondesPresentation);++i){
            const auto v=p.etat();
            differe+=v.bServiceDiffere;
            assert(!p.obstructionDemo());
            const auto s=p.stage();
            std::vector<bool> prisesAvant;
            for(int j=0;j<s.PowerUps.Num();++j)prisesAvant.push_back(p.pris(j));
            const auto in=p.pilotePresentation();
            assert(!in.bGodMode&&(!in.bBoost||(!v.bBallStuck&&in.bAdvance)));
            pouss+=in.bBoost;
            p.pas(in);temoin.pas(in);
            champraquette::lire(audit,p,v,s,"Démo capsules en vol");
            assert(p.trajectoireQA()==temoin.trajectoireQA());
            assert(!p.perdu()&&!p.victoire()&&p.etat().Tick==i+1);
            for(const auto& e:p.evenements()){
                if(e.Type==E::ObstacleHit||e.Type==E::GateHit)++contacts;
                if(e.Type!=E::PowerUp)continue;
                assert(v.Stage==p.etat().Stage);
                assert(!v.bBallStuck&&!p.etat().bBallStuck);
                if(!prises){
                    constexpr double r=FRicocheyOriginalArtSpec::BallGameplayRadius;
                    const auto m=p.monde();
                    const auto point=[&](const FRicocheySimulationState& b){
                        return lootvol::P{b.Ball.X*std::max(40.,m.X-r),-b.Ball.Y*std::max(40.,m.Y-r),b.Travel+b.BallDepth};
                    };
                    bool frappe=false;
                    for(int j=0;j<s.PowerUps.Num();++j){
                        if(prisesAvant[j]||!p.pris(j))continue;
                        const auto& b=s.PowerUps[j];
                        const double fraction=lootvol::premierContact(point(v),point(p.etat()),{b.X,b.Y,b.Z},r+lootvol::rayonObjet);
                        if(!std::isfinite(fraction))continue;
                        frappe=true;
                        printf("Contact %gx%g t%d s%d : %s %s XYZ=(%.3f %.3f %.3f), pas fraction %.5f.\n",
                               dims.X,dims.Y,i+1,p.etat().Stage+1,b.Id.c_str(),b.Kind.c_str(),b.X,b.Y,b.Z,fraction);
                    }
                    assert(frappe);
                }
                if(!prises&&p.evenements().Num()==1&&p.contactsVisuels().IsEmpty()){
                    // Le seul événement injecté dans le vrai mixeur est
                    // l'événement physique lu depuis la partie. Pas de jingle
                    // de menu, de périphérique ou d'appel fictif de confirmation.
                    son::detail::demarrer();
                    son::volumes(1.f,0.f);
                    std::array<float,256*2> pcm{};
                    son::detail::melanger(pcm.data(),256);
                    for(float v0:pcm)assert(v0==0.f);
                    son::pas(p,in.bBoost,true);
                    for(unsigned t=0;t<500&&!son::detail::voixPreteQA();++t)
                        std::this_thread::sleep_for(std::chrono::milliseconds(1));
                    assert(son::detail::voixPreteQA());
                    float niveau=0.f;
                    for(int t=0;t<12;++t){
                        son::detail::melanger(pcm.data(),256);
                        for(float v0:pcm)
                            niveau=std::max(niveau,std::abs(v0));
                    }
                    son::detail::arreter();
                    assert(niveau>.001f);
                    ++confirmations;
                }
                ++prises;dernierCoup=i+1;
            }
        }
        assert(p.etat().Stage>=10&&prises>=1&&contacts>30&&pouss>30&&differe<16);
        assert(audit.opaque==0&&audit.ligneOpaque==0);
        printf("Démo vol %gx%g : %lld pas, %d raccords, %d vies, %u prise(s), dernier t%u, %u contacts, %u boosts, %u attente.\n",
               dims.X,dims.Y,(long long)p.etat().Tick,p.etat().Stage,p.etat().Lives,prises,dernierCoup,contacts,pouss,differe);
    }
    printf("Vrai PCM de confirmation lu après une prise, sans autre événement : %u captures.\n",confirmations);
    assert(confirmations==3);
}

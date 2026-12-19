#include "ChampRaquetteAudit.hpp"
#include "Partie.hpp"
#include "LootEnVol.hpp"
#include "LootRaquette.hpp"
#include "RicocheyOriginalArtSpec.h"
#include "Son.hpp"
#include "VitrineDemo.hpp"
#include <array>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <thread>
#include <set>

int main(){
    using E=ERicocheySimEvent;
    unsigned confirmations=0;
    for(const auto dims:{FVector2D(1376,774),FVector2D(800,600),FVector2D(440,680),FVector2D(1100,690),FVector2D(1080,690),FVector2D(1120,690),FVector2D(1100,670),FVector2D(1100,710)}){
        Partie p,temoin;
        p.fenetre(dims.X,dims.Y);temoin.fenetre(dims.X,dims.Y);
        assert(p.demarrerPresentationMiseEnSceneQA()&&p.lootEnVol());
        assert(temoin.demarrerPresentationMiseEnSceneQA()&&temoin.lootEnVol());
        const auto plan=vitrinedemo::composition(p.monde().Y==260.?int(p.monde().X):0);
        champraquette::Resultat audit;
        unsigned prises=0, contacts=0, dernierCoup=0, differe=0, pouss=0;
        std::set<std::string> vues, genres;
        std::array<unsigned,vitrinedemo::capsules.size()> moments{};
        for(int i=0;i<120*int(Partie::secondesPresentation);++i){
            const auto v=p.etat();
            const float demiAvant=p.demiRaquette();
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

                {
                    constexpr double r=FRicocheyOriginalArtSpec::BallGameplayRadius;
                    const auto m=p.monde();
                    const auto point=[&](const FRicocheySimulationState& b){
                        return lootvol::P{b.Ball.X*std::max(40.,m.X-r),-b.Ball.Y*std::max(40.,m.Y-r),b.Travel+b.BallDepth};
                    };
                    bool frappe=false;
                    for(int j=0;j<s.PowerUps.Num();++j){
                        if(prisesAvant[j]||!p.pris(j))continue;
                        const auto& b=s.PowerUps[j];
                        const lootvol::P cible{b.X,b.Y,b.Z};
                        const double bille=(!v.bBallStuck&&!p.etat().bBallStuck&&!v.bServiceDiffere&&!p.etat().bServiceDiffere)?
                            lootvol::premierContact(point(v),point(p.etat()),cible,r+lootvol::rayonObjet):
                            std::numeric_limits<double>::infinity();
                        // Les bonus qui ne redimensionnent pas la raquette
                        // peuvent être comparés directement après la prise.
                        const double bord=demiAvant;
                        constexpr double ep=FRicocheyOriginalArtSpec::PaddleDepth;
                        auto pad=[&](const FRicocheySimulationState& e){return lootvol::P{
                            e.Paddle.X*std::max(40.,m.X-bord),-e.Paddle.Y*std::max(40.,m.Y-bord),e.Travel+ep};};
                        const double raquette=lootvol::contactRaquette(pad(v),pad(p.etat()),cible,{bord,bord,ep*.5});
                        const double fraction=std::min(bille,raquette);
                        if(!std::isfinite(fraction))continue;
                        frappe=true;
                        assert(vues.insert(std::to_string(v.Stage)+":"+b.Id.c_str()).second);
                        genres.insert(b.Kind.c_str());
                        for(std::size_t k=0;k<plan.size();++k){
                            const auto& attendu=plan[k];
                            if(b.Id!=attendu.nom)continue;
                            assert(unsigned(v.Stage)==unsigned(attendu.section));
                            assert(b.X==attendu.x&&b.Y==attendu.y&&b.Z==attendu.z);
                            assert(std::abs(b.X)+r<m.X&&std::abs(b.Y)+r<m.Y);
                            assert(lootvol::emplacementLibre(s,{0,0,b.Z}));
                            moments[k]=i+1;
                        }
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
        assert(p.etat().Stage>=10&&prises>=4&&genres.size()>=4&&contacts>30&&pouss>30&&differe<16);
        if(dims.X==1100&&dims.Y==690){
            assert(p.monde().X==414.&&p.monde().Y==260.);
            assert(vues.contains("0:demo-ramassage-realite-bleue")&&vues.contains("5:demo-vitrine-voile")&&
                   vues.contains("8:demo-vitrine-prisme")&&vues.contains("11:demo-vitrine-rouge"));
        }
        assert(moments[0]>=70*120&&moments[0]<=90*120);
        for(std::size_t k=1;k<moments.size();++k)
            assert(moments[k]>=moments[k-1]+30*120);
        assert(moments.back()>=150*120);
        assert(audit.opaque==0&&audit.ligneOpaque==0);
        printf("Démo vol %gx%g : %lld pas, %d raccords, %d vies, %u prise(s), dernier t%u, %u contacts, %u boosts, %u attente.\n",
               dims.X,dims.Y,(long long)p.etat().Tick,p.etat().Stage,p.etat().Lives,prises,dernierCoup,contacts,pouss,differe);
    }
    printf("Vrai PCM de confirmation lu après une prise, sans autre événement : %u captures.\n",confirmations);
    assert(confirmations==8);
}

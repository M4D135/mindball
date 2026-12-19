#include "Scene.hpp"
#include "RicocheyGamepadControls.h"
#include <cassert>
#include <cstdio>

int main(){
    using Mode=ERicocheyRunMode;
    Partie temoin,jeu;
    assert(temoin.demarrer(Mode::Episode1,0,1)&&jeu.demarrer(Mode::Episode1,0,1));
    fx::Effets vif,confort;
    const fx::V neon{.05f,.6f,1,1};
    unsigned max=0,contacts=0;
    for(int i=0;i<960&&!jeu.perdu();++i){
        const auto in=temoin.pilote();
        temoin.pas(in);jeu.pas(in);
        vif.pas(jeu,neon,false);confort.pas(jeu,neon,true);
        contacts+=unsigned(jeu.contactsVisuels().Num());
        max=std::max(max,vif.nombre());
        assert(vif.nombre()<=fx::Effets::Max&&confort.nombre()==0);
        assert(vif.generation==confort.generation);
        assert(vif.passage==confort.passage&&vif.victoire==confort.victoire);
        const auto& a=temoin.etat();const auto& b=jeu.etat();
        assert(a.Tick==b.Tick&&a.Ball==b.Ball&&a.BallDepth==b.BallDepth&&a.Travel==b.Travel);
        assert(a.Paddle==b.Paddle&&a.Score==b.Score&&a.Stage==b.Stage&&a.Lives==b.Lives);
        assert(temoin.focale()==jeu.focale());
    }
    assert(contacts&&contacts==vif.generation&&max);
    const auto f=vif.lumiere(false), r=confort.lumiere(true);
    assert(f.position.w>=0.f&&f.position.w<=.84f&&r.position.w==0.f);
    const auto palette=vif.teintePalette({.4f,.3f,.2f,1});
    assert(palette.w==1);
    vif.avancer(1,false);
    assert(vif.nombre()==0&&vif.lumiere(false).position.w==0);
    // Le passage garde son événement, distinct de la victoire.
    const int stage=jeu.etat().Stage;
    if(!jeu.perdu()&&stage<48){
        jeu.poseQA(jeu.stage().Span-0.1,100,330,60);
        const FRicocheyInputFrame entree{0,0,true,true,true,false,false};
        for(int i=0;i<120&&jeu.etat().Stage==stage;++i){jeu.pas(entree);vif.pas(jeu,neon,false);}
        assert(jeu.etat().Stage!=stage && vif.passage>=.4f && vif.victoire==0);
    }
    fx::Effets verre;
    verre.pertes(5,0);verre.dernierePerte={.3,-.4};verre.pertes(4,362);
    assert(verre.fissures.size()==1);
    const auto traits=fx::Effets::segments(verre.fissures[0],0,{462,260});
    assert(!traits.empty()&&traits.size()<=30);
    for(const auto& t:traits){
        assert(std::abs(t.a.X)<=462&&std::abs(t.b.Y)<=260&&std::abs(t.relief)<=2.4);
        assert(t.largeur>=.18f&&t.largeur<=.85f);
    }
    verre.avancer(.21f,false);
    assert(verre.fissures.front().flash==0);
    verre.fissures.front().flash=1.f;
    verre.avancer(1.f/120.f,true);
    assert(verre.fissures.front().flash==0.f);
    verre.pertes(5,363);assert(verre.fissures.empty());
    fx::Effets fronts;
    fronts.amorcerOnde({420,90,1200,0});fronts.avancer(.25f,false);
    const auto premierFront=fronts.onde(false);
    fronts.amorcerOnde({-420,80,1640,0});fronts.amorcerOnde({0,0,1800,0});
    assert(fronts.onde(false).z==1200&&fronts.onde(false).w==premierFront.w);
    assert(fronts.onde(false,1).z==1640&&fronts.onde(true,1).w==0);
    fronts.avancer(1.0f,false);
    assert(fronts.onde(false).w==0&&fronts.onde(false,1).w>0);
    puts("Deux fronts se croisent sans réinitialiser une onde encore visible.");
    FRicocheySimEventRecord collision{};
    collision.Type=ERicocheySimEvent::WallBounce;
    collision.Ball={-.92,.25};collision.Depth=480;collision.Aux=1;
    const auto gauche=fx::Effets::impactParoi(collision,140,{462,260});
    assert(std::abs(gauche.x+428.24f)<.01f&&gauche.y==-55&&gauche.z==620);
    collision.Ball={.25,.78};collision.Aux=2;
    const auto haut=fx::Effets::impactParoi(collision,140,{462,260});
    assert(haut.x==105.5f&&std::abs(haut.y+211.6f)<.01f&&haut.z==620);
    fx::Effets origine;origine.amorcerOnde(haut);
    assert(origine.onde(false).x==haut.x&&origine.onde(false).y==haut.y&&origine.onde(false).z==haut.z);
    puts("Onde de choc : seules les collisions déclenchent ; son origine est la surface touchée par la bille.");
    // Vérifier l'activation par le vrai contact : le mode Confort n'a
    // pas à mémoriser une onde qui apparaîtrait en quittant ce mode.
    for(const auto dims:{FVector2D{1100,690},FVector2D{440,680}}){
        Partie jeu{ERicocheyBareme::Ferro};
        jeu.fenetre(dims.X,dims.Y);
        assert(jeu.demarrerVoyage());
        bool mur=false,face=false;
        for(int tick=0;tick<15000&&!jeu.perdu()&&(!mur||!face);++tick){
            auto in=jeu.pilote();in.bBoost=false;in.bAdvance=true;
            if(jeu.etat().bBallStuck){in.bAdvance=false;in.bLaunch=true;}
            const int secteur=jeu.etat().Stage;
            jeu.pas(in);
            if(secteur!=jeu.etat().Stage)continue;
            const auto parcours=jeu.trajectoireQA();
            const auto confronter=[&](fx::V point){
                fx::Effets effet;
                effet.pas(jeu,neon,false);
                bool trouve=false;
                for(int n:{0,1}){
                    const auto o=effet.onde(false,n);
                    trouve|=o.w>0 && std::abs(o.x-point.x)<.001f&&
                        std::abs(o.y-point.y)<.001f&&std::abs(o.z-point.z)<.001f;
                }
                assert(trouve);
                effet.avancer(1.f/120.f,true);
                assert(effet.onde(false,0).w==0.f&&effet.onde(false,1).w==0.f);
                effet.pas(jeu,neon,true);
                effet.avancer(1.f/120.f,false);
                assert(effet.onde(false,0).w==0.f&&effet.onde(false,1).w==0.f);
                assert(jeu.trajectoireQA()==parcours);
            };
            for(const auto& evt:jeu.evenements())if(!mur&&evt.Type==ERicocheySimEvent::WallBounce){
                confronter(fx::Effets::impactParoi(evt,jeu.etat().Travel,jeu.monde()));
                printf("Contact latéral vrai %.0fx%.0f s%d t%lld axes %d.\n",dims.X,dims.Y,secteur+1,
                    (long long)jeu.etat().Tick,evt.Aux);
                mur=true;
            }
            for(const auto& c:jeu.contactsVisuels())if(!face&&c.genre==ContactVisuel::Porte){
                assert(std::abs(c.surface-c.profondeur)>1.f);
                confronter(fx::Effets::position(c.bille,c.surface,jeu.monde()));
                printf("Contact de dalle vrai %.0fx%.0f s%d t%lld (surface %.3f, centre %.3f).\n",dims.X,dims.Y,
                    secteur+1,(long long)jeu.etat().Tick,c.surface,c.profondeur);
                face=true;
            }
        }
        assert(mur&&face);
    }
    // Collision à chaque pas pendant 3 s, bien plus dense qu'un rebond
    // normal : seules des enveloppes lissées et espacées restent visibles.
    fx::Effets cadence;
    int departs=0, dernier=-1000;
    float maxLumiere=0, precedente=0;
    for(int tick=0;tick<360;++tick){
        cadence.avancer(1.f/120.f,false);
        cadence.contact({float(tick),1,1000,0},neon,3,1.f,tick,false);
        if(cadence.ageImpact==0.f){
            assert(tick-dernier>=int(std::ceil(.56f*120.f)));
            dernier=tick;++departs;
        }
        const float lumiere=cadence.lumiere(false).position.w;
        assert(std::abs(lumiere-precedente)<.15f&&lumiere>=0.f&&lumiere<=.84f);
        precedente=lumiere;maxLumiere=std::max(maxLumiere,lumiere);
        assert(cadence.lumiere(true).position.w==0.f);
    }
    assert(departs==6&&maxLumiere>.78f&&cadence.generation==360);
    cadence.avancer(1.f/120.f,true);
    assert(cadence.lumiere(false).position.w==0.f);
    puts("Agressivité : 360 contacts en 3 s, 6 départs visuels au plus, démarrage lissé ; Confort sans impulsion.");
    using B=ERicocheyPowerUpKind;
    fx::Effets arcade;
    const auto repos=arcade.intensiteArcade(0,false);
    assert(repos.x==0&&repos.y==0);
    assert(arcade.intensiteArcade(1,false).y==1);
    assert(arcade.intensiteArcade(1,true).y==0);
    for(const auto dims:{std::pair{1100.f,690.f},std::pair{440.f,680.f}}){
        for(const bool souris:{true,false}){
            Partie vol;
            assert(vol.demarrer(Mode::Episode1,0,1));
            vol.fenetre(dims.first,dims.second);
            vol.poseQA(0,1250,0,139);
            FRicocheyInputFrame in{};
            if(souris)Partie::souris(in,.68,.39,1,1);
            FVector2D lisse{};
            for(int i=0;i<24;++i){
                if(!souris){
                    using Pad=FRicocheyGamepadControls;
                    lisse=Pad::SmoothStick(lisse,Pad::ShapeStick({.58,.41}),1.f/120);
                    in.PaddleX=lisse.X*Pad::MovementGain;
                    in.PaddleY=lisse.Y*Pad::MovementGain;
                }
                vol.pas(in);
            }
            const auto poseRaquette=vol.etat().Paddle;
            assert(poseRaquette.X>.05&&std::abs(poseRaquette.Y)>.05);
            scene::Scene fixe,pousse,vifAvant,vifApres;
            fixe.construire(vol,dims.first,dims.second,false,true);
            vifAvant.construire(vol,dims.first,dims.second,false,false);
            vol.boostVisuelQA(1.f);
            pousse.construire(vol,dims.first,dims.second,false,true);
            vifApres.construire(vol,dims.first,dims.second,false,false);
            assert(fixe.vue.projection.z==pousse.vue.projection.z&&fixe.vue.oeil.z==pousse.vue.oeil.z);
            assert(vifAvant.vue.projection.z>vifApres.vue.projection.z+30&&vifAvant.vue.oeil.z<vifApres.vue.oeil.z-30);
            assert(vol.etat().Paddle==poseRaquette);
            auto projetee=[](const scene::Scene& s){
                const auto o=std::find_if(s.objets.begin(),s.objets.end(),
                    [](const auto& a){return a.pose.centre.w==scene::Verre;});
                assert(o!=s.objets.end());
                const auto& c=s.vue;
                const auto q=o->pose.centre;
                const float f=c.projection.z/((q.z-c.oeil.z)*c.monde.y);
                return std::pair{(q.x-c.oeil.x)*f*c.projection.y/c.projection.x,
                                (q.y-c.oeil.y)*-f};
            };
            assert(projetee(fixe)==projetee(pousse));
        }
    }
    puts("Poussée : cadrage et raquette projetée inchangés en Confort (souris/stick, deux formats) ; zoom intact en Normal.");
    const std::array<B,4> bonus{B::Shield,B::X2,B::Multi,B::Fast};
    scene::Scene visible,neutre;
    for(int i=0;i<4;++i){
        arcade.bonus(bonus[i]);
        assert(arcade.intensiteArcade(0,false).x==0);
        arcade.avancer(.37f,false);
        assert(arcade.intensiteArcade(0,false).w==i);
        assert(arcade.intensiteArcade(0,false).x>.8f);
        assert(arcade.intensiteArcade(1,true).x==0);
        visible.construire(jeu,1100,690,false,false,&arcade);
        neutre.construire(jeu,1100,690,false,false,&arcade,true,true,true,false);
        assert(visible.vue.projection.z==neutre.vue.projection.z);
        assert(visible.objets.size()==neutre.objets.size());
        for(const auto& o:visible.objets)assert(int(o.pose.centre.w)!=scene::Ruban);
        assert(visible.reflet.onde.w==0&&neutre.reflet.onde.w==0); // Un bonus seul n'amorce pas d'onde.
        neutre.construire(jeu,1100,690,false,true,&arcade);
        assert(neutre.reflet.onde.w==0);
        assert(arcade.capsuleActive());
        const auto capsu=arcade.capsuleSon;
        const auto compte=arcade.bonusVisuels;
        arcade.accentArcade(B::Shield);
        assert(arcade.capsuleSon==capsu&&arcade.bonusVisuels==compte);
        arcade.avancer(3.0f,false);
        assert(arcade.doseCapsule(false)>.7f&&arcade.doseCapsule(true)==0);
        arcade.avancer(fx::Effets::dureeCapsule(bonus[i]),false);
        assert(!arcade.capsuleActive()&&arcade.intensiteArcade(0,false).x==0);

    }
    assert(arcade.bonusVisuels==4);
    arcade.accentArcade(B::Fog);arcade.avancer(.36f,false);
    assert(arcade.intensiteArcade(0,false).x>0.f&&!arcade.capsuleActive());
    assert(arcade.doseCapsule(false)==0.f&&arcade.deformationSon(false)==0.f);
    arcade.avancer(1.35f,false);
    assert(arcade.intensiteArcade(0,false).x==0.f);
    using R=fx::Effets::Relief;
    for(const auto [type,relief]:{std::pair{B::Life,R::Conte},std::pair{B::Multi,R::Cristaux},std::pair{B::Bigger,R::Dub},
                                 std::pair{B::Shield,R::Voute},std::pair{B::X2,R::Damier}}){
        assert(fx::Effets::reliefCapsule(type)==relief&&fx::Effets::reliefCapsule(type,false)==R::Optique);
        arcade=fx::Effets{};
        arcade.accentArcade(type);arcade.avancer(.5f,false);
        assert(arcade.doseCapsule(false)==0.f); // jamais au seul changement d'ambiance
        arcade.bonus(type);arcade.avancer(.56f,false);
        assert(arcade.doseCapsule(false)>.95f&&arcade.doseCapsule(true)==0.f);
        arcade.avancer(fx::Effets::dureeCapsule(type),false);
        assert(arcade.doseCapsule(false)==0.f);
    }
    unsigned gels=0,pastilles=0,radio=0;
    for(unsigned i=0;i<13;++i){
        const auto type=static_cast<B>(i);const auto p=fx::Effets::profilCapsule(type);
        gels+=p.capsule;pastilles+=!p.capsule;radio+=p.radio>0;
        for(unsigned j=0;j<i;++j){
            const auto autre=fx::Effets::profilCapsule(static_cast<B>(j));
            assert(p.vision.w!=autre.vision.w);
        }
        arcade.bonus(type);arcade.avancer(.48f,false);
        assert((arcade.deformationSon(false)>0)==(p.radio>0));
        assert(arcade.deformationSon(false)<=.45f&&arcade.deformationSon(true)==0);
        assert(arcade.doseCapsule(false)>.9f);
        arcade.avancer(fx::Effets::dureeAudio(type)-1.0f,false);
        assert(arcade.doseCapsule(false)>.98f); // la vision se prolonge après le retour sonore
        // L'audio prolonge volontairement sa descente : à ~520 ms de
        // la fin, il reste un retour faible avant les 120 ms sèches.
        const float debutQueue=arcade.deformationSon(false);
        if(p.radio>0.f)assert(debutQueue>p.radio*.50f&&debutQueue<p.radio*.65f);
        else assert(debutQueue==0.f);
        float dernier=debutQueue;
        for(int pas=1;pas<=52;++pas){
            arcade.avancer(.010f,false);
            const float audio=arcade.deformationSon(false);
            assert(std::isfinite(audio)&&audio>=0.f&&audio<=dernier+1.e-6f);
            assert(arcade.deformationSon(true)==0.f);
            if(pas==25&&p.radio>0.f)assert(audio>p.radio*.09f&&audio<p.radio*.14f);
            // 100 ms avant le dernier reflet, le vrai état de capsule est
            // encore actif mais l'enveloppe qui pilote le mixeur est sèche.
            if(pas==42)assert(arcade.capsuleActive()&&audio==0.f);
            dernier=audio;
        }
        arcade.avancer(.05f,false);
        assert(arcade.doseCapsule(false)>.98f&&arcade.deformationSon(false)==0.f);
        arcade.avancer(2.5f,false);
        assert(arcade.doseCapsule(false)>0.f&&arcade.doseCapsule(false)<.25f);
        arcade.avancer(1.05f,false); // après l'expiration, même au pas suivant
        assert(!arcade.capsuleActive()&&arcade.deformationSon(false)==0.f&&arcade.deformationSon(true)==0.f);
    }
    assert(gels>4&&pastilles>4&&radio>2&&radio<13);
    std::printf("Capsules : %u gélules, %u comprimés, 13 profils optiques, %u traitements radio bornés.\n",gels,pastilles,radio);

    puts("Arcade : quatre motifs, propagation dans les murs, aucun cadre flottant, confort sans distorsion et aucun changement de caméra.");
    Partie demonstration;
    assert(demonstration.demarrer(Mode::Episode1,4,1));
    demonstration.fenetre(1100,690);
    assert(demonstration.obstructionDemo()==0);
    const float premier=demonstration.stage().Gates[0].Z;
    demonstration.poseQA(premier+demonstration.focale()-34,1000,37,139);
    const auto avant=demonstration.etat();
    assert(demonstration.obstructionDemo()==1);
    assert(demonstration.etat().Travel==avant.Travel&&demonstration.etat().Score==avant.Score&&demonstration.etat().Tick==avant.Tick);
    bool porteOuverte=false,obstacleDansAxe=false;
    for(int i=0;i<50&&(!porteOuverte||!obstacleDansAxe);++i){
        assert(demonstration.demarrer(Mode::Episode1,i,1));
        const auto& etape=demonstration.stage();
        for(const auto& g:etape.Gates){
            if(g.Holes.Num()!=1)continue;
            const auto h=FRicocheyLevelPack::EffectiveOpening(g.Holes[0],demonstration.temps(),demonstration.monde());
            if(!FRicocheyLevelPack::OpeningAdmits(h,FVector2D::ZeroVector,21.f))continue;
            demonstration.poseQA(g.Z+demonstration.focale()-34,1000,37,139);
            if(demonstration.obstructionDemo()==0)porteOuverte=true;
        }
        for(const auto& b:etape.Obstacles){
            if(!FRicocheyLevelPack::ObstacleContainsBall(b,FVector2D::ZeroVector,demonstration.temps(),demonstration.monde(),21.f))continue;
            demonstration.poseQA(b.Z+demonstration.focale()-32,1000,37,139);
            if(demonstration.obstructionDemo()==2)obstacleDansAxe=true;
        }
    }
    assert(porteOuverte&&obstacleDansAxe);
    assert(demonstration.demarrer(Mode::Episode1,4,1));
    demonstration.fenetre(1100,690);
    unsigned tempsDemo=0, chocsDemo=0;
    while(tempsDemo<2400&&!demonstration.perdu()&&!demonstration.obstructionDemo()){
        auto in=demonstration.pilote();
        if(demonstration.etat().bBallStuck){in.bBoost=in.bAdvance=false;in.bLaunch=true;}
        demonstration.pas(in);
        chocsDemo+=unsigned(demonstration.contactsVisuels().Num());
        ++tempsDemo;
    }
    assert(tempsDemo>120&&demonstration.obstructionDemo()!=0&&chocsDemo>0);
    assert(demonstration.etat().Travel-demonstration.focale()<demonstration.stage().Gates[0].Z);
    printf("Trajet normal autopiloté : %u pas, %u vrais contacts, coupure avant traversée.\n",tempsDemo,chocsDemo);
    puts("Démo : coupe avant la porte pleine et l'obstacle ; passage ouvert conservé, aucune écriture dans la simulation.");
    puts("Verre : étoile locale, 30 segments max., éclair bref et réparation à la vie récupérée.");
    printf("Effets : %u contacts, jusqu’à %u éclats, 0 en confort ; simulation et caméra intactes.\n",contacts,max);
}

#include "Scene.hpp"
#include <cassert>
#include <cstdio>

// Les commandes ci-dessous n'emploient ni pose QA ni pilotage de caméra.
static void traverserSas(const FVector2D dim,bool turbo,bool confort,int type){
    Partie jeu;
    jeu.fenetre(dim.X,dim.Y);
    if(type==0)assert(jeu.demarrer(ERicocheyRunMode::Episode1,2,1));
    else assert(jeu.demarrerInfiniQA(0x90b8742cf3ae619dULL,type==1?1:7));
    const auto& section=jeu.stage();
    int indice=-1;
    for(int i=0;i<section.Gates.Num();++i){
        const auto& sas=section.Gates[i];
        if((type==0&&sas.Z>4500.&&sas.Z<4600.)||
           (type==1&&sas.Holes.Num()&&sas.Holes[0].Mode=="slider")||
           (type==2&&sas.Id=="derive-double-guillotine")){indice=i;break;}
    }
    assert(indice>=0);
    const auto& g=section.Gates[indice];
    const auto debut=g.Z,fin=debut+std::clamp(g.Thickness,40.f,700.f);
    auto dernier=jeu.vueSecurisee(confort);
    double maxXY=0.,minH=1e6,maxH=0.;
    unsigned passages=0,centres=0,avant=0,apres=0;
    for(int t=0;t<2700;++t){
        const auto stage=jeu.etat().Stage;
        const double t0=jeu.temps();
        auto in=jeu.pilote();in.bAdvance=true;in.bBoost=turbo;
        if(jeu.etat().bBallStuck){in.bLaunch=true;in.bAdvance=in.bBoost=false;}
        assert(!in.bGodMode&&in.TravelLimit<0.);
        jeu.pas(in);
        if(jeu.perdu()||jeu.etat().Stage!=stage)break;
        const auto v=jeu.vueSecurisee(confort);
        if(v.z>=debut-200.&&v.z<=fin+200.){
            maxXY=std::max(maxXY,std::hypot(v.x-dernier.x,v.y-dernier.y));
            for(int i=1;i<=8;++i){
                const double f=i/8., z=std::lerp(dernier.z,v.z,f);
                if(z<debut||z>fin)continue;
                const auto t1=float(std::lerp(t0,double(jeu.temps()),f));
                const FVector2D oeil{std::lerp(dernier.x,v.x,f),std::lerp(dernier.y,v.y,f)};
                bool ouvre=false,centre=false;
                for(const auto& trou:g.Holes){
                    const auto h=FRicocheyLevelPack::EffectiveOpening(trou,t1,jeu.monde());
                    ouvre|=FRicocheyLevelPack::OpeningAdmits(h,oeil,17.f);
                    centre|=FRicocheyLevelPack::OpeningAdmits(h,{},18.f);
                    minH=std::min(minH,double(h.Height));maxH=std::max(maxH,double(h.Height));
                }
                assert(ouvre);
                ++passages;
                if(centre&&type!=0){assert(std::abs(oeil.X)<1.e-6&&std::abs(oeil.Y)<1.e-6);++centres;}
            }
            avant+=v.z<debut;apres+=v.z>fin;
        }
        dernier=v;
        if(v.z>fin+200.)break;
    }
    printf("Sas %d %.0fx%.0f confort=%d turbo=%d : écart XY %.2f cm/pas, %u/ %u centre/ouverture, hauteur Δ%.2f.\n",
           type,dim.X,dim.Y,int(confort),int(turbo),maxXY,centres,passages,maxH-minH);
    assert(avant&&apres&&passages);
    if(type==0)assert(maxXY<18.);
    else assert(centres>0&&maxXY<18.);
    if(type==2)assert(maxH-minH>1.);
}

static void cameraNormaleAuSas(FVector2D dim,bool confort,int division){
    Partie jeu{ERicocheyBareme::Ferro},temoin{ERicocheyBareme::Ferro};
    assert(jeu.reprendreVoyage({.section=7,.vies=5,.bareme=2}));
    assert(temoin.reprendreVoyage({.section=7,.vies=5,.bareme=2}));
    jeu.fenetre(dim.X,dim.Y);temoin.fenetre(dim.X,dim.Y);
    const auto& g=jeu.stage().Gates[2];
    assert(g.Id=="l07_g02"&&g.Holes.Num()==1&&g.Holes[0].Mode=="elevator");
    const double face=g.Z,fin=face+std::clamp(g.Thickness,40.f,700.f);
    Partie::VueSasMobile memoire;
    scene::Scene joueur,ancienne;
    double bond=0.,bondZ=0.,brut=0.,brutZ=0.;
    int propres=0,derriere=0,passes=0,recule=0;
    for(int t=1;t<=4400&&jeu.etat().Stage==7;++t){
        auto in=jeu.pilote();in.bBoost=false;
        assert(!in.bGodMode&&in.TravelLimit<0.);
        jeu.pas(in);temoin.pas(in);
        assert(jeu.trajectoireQA()==temoin.trajectoireQA());
        if(t%division)continue;
        const double voulu=jeu.etat().Travel-jeu.focale(confort);
        if(voulu<face-300.||voulu>fin+300.)continue;
        const auto old=ancienne.vue.oeil,dernier=joueur.vue.oeil;
        ancienne.construire(temoin,dim.X,dim.Y,false,confort);
        joueur.construire(jeu,dim.X,dim.Y,false,confort,nullptr,true,true,true,true,true,false,true,&memoire);
        const auto a=ancienne.vue.oeil,b=joueur.vue.oeil;
        assert(joueur.vue.projection.z==ancienne.vue.projection.z&&joueur.vue.monde.z==ancienne.vue.monde.z);
        if(propres){
            const auto brutXY=std::hypot(a.x-old.x,a.y-old.y);
            brut=std::max(brut,double(brutXY)/division);
            brutZ=std::max(brutZ,double(a.z-old.z)/division);
            bond=std::max(bond,double(std::hypot(b.x-dernier.x,b.y-dernier.y))/division);
            bondZ=std::max(bondZ,double(b.z-dernier.z)/division);
            recule+=b.z<dernier.z-.01f;
            if(division==1&&brutXY>70.){
                for(const auto& evt:temoin.evenements())
                    assert(evt.Type!=ERicocheySimEvent::GateHit&&evt.Type!=ERicocheySimEvent::GatePass);
                assert(!temoin.chocCoque());
            }
        }
        ++propres;
        if(b.z>=face&&b.z<=fin){
            const auto h=FRicocheyLevelPack::EffectiveOpening(g.Holes[0],jeu.temps(),jeu.monde());
            assert(FRicocheyLevelPack::OpeningAdmits(h,{b.x,b.y},17.99f));
            ++passes;
        }
        if(b.z>fin+50.){++derriere;if(derriere>20)break;}
    }
    assert(propres*division>120&&passes&&derriere&&bond<=10.01&&bondZ<=13.01&&recule==0);
    if(division==1)assert(brut>70.&&brutZ>45.);
    printf("Vrai ascenseur S8 %.0fx%.0f confort=%d lots=%d, max brut %.3f XY / %.3f Z → %.3f XY / %.3f Z ; %d poses dans vraie ouverture, physique/focale identiques.\n",
           dim.X,dim.Y,int(confort),division,brut,brutZ,bond,bondZ,passes);
}

int main(){
    for(auto dim:{FVector2D{1100,690},FVector2D{440,680}})
        for(bool confort:{false,true})for(int lot:{1,4,8})cameraNormaleAuSas(dim,confort,lot);
    for(const auto d:{FVector2D{1100,690},FVector2D{440,680}})
        for(bool turbo:{false,true})for(bool confort:{false,true})
            for(int type=0;type<3;++type)traverserSas(d,turbo,confort,type);
    Partie jeu;
    assert(jeu.demarrer(ERicocheyRunMode::Episode1,0,1));
    jeu.fenetre(1100,690);
    scene::Scene a,b;
    a.construire(jeu,1100,690,false,false);
    for(int i=0;i<120;++i)jeu.pas(jeu.pilote());
    b.construire(jeu,1100,690,false,false);
    assert(jeu.etat().Stage==0);
    const auto avance=b.vue.monde.z-a.vue.monde.z;
    assert(avance>30);
    int statiques=0;
    for(const auto& pose:a.objets){
        const auto mat=int(pose.pose.centre.w);
        if(mat!=scene::Sol&&mat!=scene::Paroi&&mat!=scene::Ligne)continue;
        bool retrouve=false;
        for(const auto& autre:b.objets)if(autre.secteur==pose.secteur&&autre.pose.centre.w==mat&&
            autre.pose.centre.x==pose.pose.centre.x&&autre.pose.centre.y==pose.pose.centre.y&&
            autre.pose.centre.z==pose.pose.centre.z&&autre.pose.taille.z==pose.pose.taille.z&&
            autre.pose.taille.w==pose.pose.taille.w){retrouve=true;break;}
        assert(retrouve);
        ++statiques;
    }
    assert(statiques>=8);
    const auto proj=[](const scene::Camera& c,float x,float z){
        return x*c.projection.z/(c.monde.y*c.projection.x/c.projection.y)/
            (z-c.monde.z+c.projection.z);
    };
    assert(proj(b.vue,100,1500)>proj(a.vue,100,1500));
    // La phase d’une marque de paroi est relative à la tranche. L’objet
    // suivant conserve donc sa matière lorsqu’il devient l’objet courant.
    const float span=jeu.stage().Span;
    for(const auto& objet:b.objets)if(objet.secteur==1&&objet.pose.centre.w==float(scene::Paroi)){
        assert(objet.pose.taille.w==span);
        assert(objet.pose.centre.z-objet.pose.taille.w>0);
    }
    // Une pose identique dans le niveau 2 avant/après le changement de
    // repère conserve texture, matière, néon, joints et perspective.
    jeu.poseQA(span-120,1000,0,139);
    a.construire(jeu,1100,690,false,true);
    Partie relai;
    assert(relai.demarrer(ERicocheyRunMode::Episode1,1,1));
    relai.fenetre(1100,690);
    relai.poseQA(-120,1000,0,139);
    b.construire(relai,1100,690,false,true);
    assert(a.reflet.sections.y==1);
    assert(a.textures[1]==b.textures[0]&&!a.textures[1].empty());
    auto egal=[](scene::V a,scene::V b){return a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w;};
    assert(egal(a.reflet.neon[1],b.reflet.neon[0]));
    assert(egal(a.reflet.tint[1],b.reflet.tint[0]));
    assert(egal(a.reflet.mat[1],b.reflet.mat[0]));
    int stables=0;
    for(const auto& x:a.objets){
        if(x.secteur!=1||(int(x.pose.centre.w)!=scene::Sol&&int(x.pose.centre.w)!=scene::Paroi))continue;
        bool equivalent=false;
        for(const auto& y:b.objets){
            if(y.secteur!=0||x.pose.centre.w!=y.pose.centre.w||x.pose.centre.x!=y.pose.centre.x||x.pose.centre.y!=y.pose.centre.y)continue;
            // La tranche courante peut s'étendre derrière l'origine,
            // mais sa face de fin et sa phase locale ne bougent pas.
            float finX=x.pose.centre.z+x.pose.taille.z*.5f-x.pose.taille.w;
            float finY=y.pose.centre.z+y.pose.taille.z*.5f-y.pose.taille.w;
            equivalent=std::abs(finX-finY)<.001f&&egal(x.pose.teinte,y.pose.teinte)&&
                egal(x.pose.matiere,y.pose.matiere)&&egal(x.pose.ouvertures[0].cadre,y.pose.ouvertures[0].cadre);
            if(equivalent)break;
        }
        assert(equivalent);
        ++stables;
    }
    assert(stables==4);
    std::printf("Raccord 1 → 2 : %d surfaces avec matière, néon, longueur locale et repère UV inchangés.\n",stables);
    constexpr float entree=1650,sortie=1870;
    for(float recul:{290.f,512.f,630.f}){
        const auto transparence=[&](float z){return scene::Scene::opaciteObstacle(z,z-recul,entree,sortie);};
        assert(transparence(entree-300)==1&&transparence(entree-150)==1);
        assert(transparence(entree)==.48f&&transparence(sortie)==.48f);
        assert(transparence(sortie+260)==.48f); // la raquette est passée, pas l'œil
        assert(transparence(sortie+recul)==.48f);
        assert(transparence(sortie+recul+150)==1);
        float avant=1;
        int entrees=0,sorties=0;
        for(int z=int(entree)-300;z<=int(sortie+recul)+300;++z){
            const float a=transparence(float(z));
            if(avant==1&&a<1)++entrees;
            if(avant<1&&a==1)++sorties;
            if(z>=entree&&z-recul<=sortie)assert(a==.48f);
            assert(std::abs(a-avant)<.007f);
            avant=a;
        }
        assert(entrees==1&&sorties==1);
    }
    const auto& gate=jeu.stage().Gates[0];
    jeu.poseQA(gate.Z-20,1000,0,139);
    a.construire(jeu,1100,690,false,true,nullptr,false);
    b.construire(jeu,1100,690,false,true);
    assert(a.objets.size()==b.objets.size()&&a.portes.size()==b.portes.size());
    assert(a.vue.monde.z==b.vue.monde.z);
    int masques=0;
    for(size_t i=0;i<a.objets.size();++i){
        const auto& x=a.objets[i];const auto& y=b.objets[i];
        assert(egal(x.pose.centre,y.pose.centre)&&egal(x.pose.taille,y.pose.taille)&&x.porte==y.porte);
        if(x.pose.teinte.w==y.pose.teinte.w)continue;
        assert(x.porte>=0||int(x.pose.centre.w)==scene::Obstacle);
        assert(x.pose.teinte.w==1.f&&y.pose.teinte.w>=.48f&&y.pose.teinte.w<1.f);
        assert(x.pose.teinte.x==y.pose.teinte.x&&x.pose.teinte.y==y.pose.teinte.y&&x.pose.teinte.z==y.pose.teinte.z);
        ++masques;
    }
    assert(masques>0);
    for(size_t i=0;i<a.portes.size();++i){
        const auto& x=a.portes[i];const auto& y=b.portes[i];
        assert(x.cle==y.cle&&x.largeur==y.largeur&&x.hauteur==y.hauteur&&x.epaisseur==y.epaisseur&&x.trous.Num()==y.trous.Num());
        for(int j=0;j<x.trous.Num();++j)
            assert(x.trous[j].X==y.trous[j].X&&x.trous[j].Y==y.trous[j].Y&&x.trous[j].Width==y.trous[j].Width&&x.trous[j].Height==y.trous[j].Height);
    }
    Partie obstacles;
    bool ordinary=false;
    for(int niveau=0;niveau<50&&!ordinary;++niveau){
        assert(obstacles.demarrer(ERicocheyRunMode::Episode1,niveau,1));
        const auto& data=obstacles.stage().Obstacles;
        if(!data.Num())continue;
        obstacles.fenetre(1100,690);
        obstacles.poseQA(data[0].Z+data[0].Depth*.5f,1000,0,139);
        b.construire(obstacles,1100,690,false,true);
        for(const auto& o:b.objets)if(int(o.pose.centre.w)==scene::Obstacle&&o.pose.teinte.w==.48f)ordinary=true;
    }
    assert(ordinary);
    std::printf("Fondu continu dans les deux sens : 100 → 48 → 100 %% ; positions et ouvertures inchangées.\n");
    FRicocheyHoleData mobile;
    const auto monde=jeu.monde();
    const auto signal=[&](float t){
        return scene::Scene::tempo(mobile,FRicocheyLevelPack::EffectiveOpening(mobile,t,monde),t,monde);
    };
    assert(egal(signal(.5f),{}));
    mobile.Mode="slider";mobile.Axis="x";mobile.Period=4;mobile.Amplitude=150;mobile.Phase=0;
    auto droite=signal(0),gauche=signal(2);
    assert(droite.x>.99f&&gauche.x<-.99f&&droite.y==0&&gauche.y==0&&droite.z>.25f&&droite.w==0);
    mobile.Mode="grow";
    assert(signal(0).w<-.2f&&signal(2).w>.2f&&signal(0).z==0);
    mobile.Mode="porte";mobile.Axis="y";
    assert(egal(signal(1.f),{})&&egal(signal(3.3f),{}));
    assert(signal(2.70f).w<-.6f&&signal(3.95f).w>.6f);
    Partie mobiles;
    assert(mobiles.demarrer(ERicocheyRunMode::Episode1,5,1));
    mobiles.fenetre(1100,690);
    mobiles.poseQA(mobiles.stage().Gates[1].Z-650,1000,0,1.6f);
    a.construire(mobiles,1100,690,false,true,nullptr,true,true,false);
    b.construire(mobiles,1100,690,false,true);
    assert(a.objets.size()==b.objets.size()&&a.portes.size()==b.portes.size());
    bool signalActif=false;
    for(size_t i=0;i<a.objets.size();++i){
        const auto& x=a.objets[i];const auto& y=b.objets[i];
        assert(egal(x.pose.centre,y.pose.centre)&&egal(x.pose.teinte,y.pose.teinte)&&x.porte==y.porte);
        if(x.porte>=0){
            assert(egal(x.pose.ouvertures[0].cadre,{}));
            const auto& c=y.pose.ouvertures[0].cadre;
            if(c.z!=0||c.w!=0)signalActif=true;
            const auto& u=a.portes[x.porte].trous;const auto& v=b.portes[y.porte].trous;
            assert(u.Num()==v.Num());
            for(int j=0;j<u.Num();++j)assert(u[j].X==v[j].X&&u[j].Y==v[j].Y&&u[j].Width==v[j].Width&&u[j].Height==v[j].Height);
        }
    }
    assert(signalActif);
    std::printf("Tempo : sens du coulissement, ouverture/fermeture, pauses et géométrie identique validés.\n");
    std::printf("Caméra +%.2f ; %d éléments de tunnel inchangés ; repère fixe grossi par la perspective.\n",avance,statiques);
}

#include "Scene.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>

static scene::V pigment(const scene::Pose& p,float z){
    const auto& a=p.ouvertures[1].cadre;
    const auto& b=p.ouvertures[1].rotation;
    const float d=raccordneon::fondu(z,p.matiere.x,false)*a.w;
    const float f=raccordneon::fondu(z,p.matiere.y,true)*b.w;
    return {p.teinte.x*(1-d-f)+d*a.x+f*b.x,p.teinte.y*(1-d-f)+d*a.y+f*b.y,
            p.teinte.z*(1-d-f)+d*a.z+f*b.z,1.f};
}
static float delta(scene::V a,scene::V b){
    return std::max({std::abs(a.x-b.x),std::abs(a.y-b.y),std::abs(a.z-b.z)});
}
static void avec(const Partie& p,scene::Scene& s,bool temoin=false,bool confort=false,bool palette=false){
#ifdef _WIN32
    assert(_putenv_s("RICOCHEY_QA_RACCORD_NEON_TEMOIN",temoin?"1":"")==0);
#else
    if(temoin)setenv("RICOCHEY_QA_RACCORD_NEON_TEMOIN","1",1);else unsetenv("RICOCHEY_QA_RACCORD_NEON_TEMOIN");
#endif
    s.construire(p,1100,690,palette,confort);
}
static int controle(const scene::Scene& a,const scene::Scene& b){
    assert(a.objets.size()==b.objets.size()&&a.portes.size()==b.portes.size());
    assert(!std::memcmp(&a.vue,&b.vue,sizeof(a.vue)));
    assert(!std::memcmp(&a.reflet,&b.reflet,sizeof(a.reflet)));
    int touches=0;
    for(size_t i=0;i<a.objets.size();++i){
        const auto& x=a.objets[i];const auto& y=b.objets[i];auto copie=x.pose;
        assert(x.forme==y.forme&&x.secteur==y.secteur&&x.porte==y.porte);
        if(std::memcmp(&x.pose,&y.pose,sizeof(x.pose))){
            assert(x.pose.centre.w==float(scene::Ligne)&&x.pose.taille.x==4.5f&&x.pose.taille.y==4.5f&&x.pose.matiere.z==720.f);
            copie.matiere=y.pose.matiere;copie.ouvertures[1]=y.pose.ouvertures[1];
            assert(!std::memcmp(&copie,&y.pose,sizeof(copie)));
            ++touches;
        }
    }
    for(size_t i=0;i<a.portes.size();++i){
        const auto& x=a.portes[i];const auto& y=b.portes[i];
        assert(x.cle==y.cle&&x.largeur==y.largeur&&x.hauteur==y.hauteur&&x.epaisseur==y.epaisseur&&x.trous.Num()==y.trous.Num());
        for(int j=0;j<x.trous.Num();++j){
            const auto& m=x.trous[j];const auto& n=y.trous[j];
            assert(m.Shape==n.Shape&&m.X==n.X&&m.Y==n.Y&&m.Width==n.Width&&m.Height==n.Height&&m.Rotation==n.Rotation);
        }
    }
    return touches;
}
static const scene::Pose& ligne(const scene::Scene& s,int slot){
    for(const auto& o:s.objets)
        if(o.secteur==slot&&o.pose.centre.w==float(scene::Ligne)&&o.pose.taille.x==4.5f&&o.pose.taille.y==4.5f)return o.pose;
    std::abort();
}
int main(){
    Partie p;
    assert(p.demarrerVoyage());
    std::array<int,7> index{};
    for(int i=0;i<p.nbStages();++i)for(int c:{3,5})if(p.ancreVoyage(c,i))index[c]=i;
    assert(p.nbStages()==160&&index[3]>0&&index[5]>0);
    for(int niveau:{index[3]-1,index[3],index[5]-1,index[5]}){
        assert(p.reprendreVoyage({.section=niveau,.vies=5,.bareme=2}));
        p.fenetre(1100,690);
        printf("Voyage section %d %s -> %d %s : ",niveau+1,*p.stage().Name,niveau+2,*p.suivant()->Name);
        const float span=p.stage().Span;
        p.poseQA(span-52,1090,2500,25);
        const auto etat=p.etat();
        scene::Scene a,b;
        avec(p,a);avec(p,b,true);
        assert(controle(a,b)==8);
        const auto g=ligne(a,0),d=ligne(a,1);
        assert(delta(g.teinte,d.teinte)>.05f); // saut actuel
        assert(delta(pigment(g,span),pigment(d,span))<1e-6f);
        assert(delta(pigment(g,span-720),g.teinte)==0.f);
        assert(delta(pigment(d,span+720),d.teinte)==0.f);
        float maxPas=0.f;
        for(int z=-719;z<=720;++z){
            auto lire=[&](int dz){return pigment(dz<0?g:d,span+dz);};
            maxPas=std::max(maxPas,delta(lire(z-1),lire(z)));
        }
        assert(maxPas<.002f);
        assert(p.etat().Stage==etat.Stage&&p.etat().Travel==etat.Travel&&
              p.etat().Tick==etat.Tick&&p.etat().Score==etat.Score);
        const float old=delta(g.teinte,d.teinte);
        assert(p.reprendreVoyage({.section=niveau+1,.vies=5,.bareme=2}));
        p.poseQA(48,1090,2500,25);
        scene::Scene retour;
        avec(p,retour);
        for(int z=-700;z<=720;z+=20)
            assert(delta(pigment(z<0?g:d,span+z),pigment(ligne(retour,0),float(z)))<2e-6f);
        avec(p,a,false,true);avec(p,b,true,true);assert(controle(a,b)==0);
        avec(p,a,false,false,true);avec(p,b,true,false,true);assert(controle(a,b)==0);
        printf("saut %.6f -> 0, plus fort pas %.6f, rails seuls ; décors Windows conservés sans changement.\n",old,maxPas);
        // Puis franchissement réellement simulé : aucun poseQA, aucun
        // raccourci de niveau. L'assertion de pixels est du ressort Metal.
        assert(p.reprendreVoyage({.section=niveau,.vies=5,.bareme=2}));
        int tick=0,comparatifs=0;
        for(;tick<120*210&&!p.perdu()&&p.etat().Stage==niveau;++tick){
            const auto v=p.etat();
            auto ordre=p.pilote();ordre.bAdvance=true;ordre.bLaunch=v.bBallStuck;
            p.pas(ordre);
            if(tick%8==0&&v.Travel>span-820.f&&p.etat().Stage==niveau){
                avec(p,a);avec(p,b,true);
                assert(controle(a,b)==8);
                ++comparatifs;
            }
        }
        assert(p.etat().Stage==niveau+1&&comparatifs>4);
        avec(p,a);avec(p,b,true);
        assert(controle(a,b)>=4);
        printf("   franchissement réel en %d pas, %d témoins à caméra identique, vies %d.\n",
               tick,comparatifs,p.etat().Lives);
    }
    assert(p.reprendreVoyage({.section=3,.vies=5,.bareme=2}));
    scene::Scene a,b;avec(p,a);avec(p,b,true);assert(controle(a,b)==0);
    puts("Secteurs non concernés et Confort inchangés.");
}

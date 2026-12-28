#include <metal_stdlib>
using namespace metal;
struct Passage {float4 cadre,rotation;};
struct Pose {float4 centre,taille,angles,teinte,matiere;Passage ouvertures[2];};
struct Camera {float4 projection,monde,ambiance,neon,oeil;};
struct Lumiere {float4 position,teinte;};
struct Reflet {float4 tint[2],mat[2],neon[2],sections,raquette,glow,atmosphere,arcade,chroma,optique,onde,ondeBis,rythme,pulsation;};
struct ContactsSol {float4 empreintes[12],parametres[12],compteur,appuis,poidsAppuis;};
struct Sommet {float4 point,normale;};
struct SommetPorte {float4 point,normale,tangente;};
struct Sortie {float4 clip [[position]];float3 monde,normal;float2 uvPorte;float4 tangentePorte;float3 repos;float rasantVision;float2 nervures;};
static float3 tourner(float3 p,float3 a) {
    float3 c=cos(a),s=sin(a);
    p=float3(p.x,c.x*p.y-s.x*p.z,s.x*p.y+c.x*p.z);
    p=float3(c.y*p.x+s.y*p.z,p.y,-s.y*p.x+c.y*p.z);
    return float3(c.z*p.x-s.z*p.y,s.z*p.x+c.z*p.y,p.z);
}
// Déformation du maillage, pas un décalage d'UV. Les bords fixés
// à la coque et les raccords restent à zéro, même en miroir.

// Une onde = trois lobes disposés sur trois rayons du même centre.
// Les lobes ont un support compact disjoint : au creux qui les sépare,
// ni sommet déplacé, ni liseré ajouté. x=relief, y=d(relief)/d(distance).
static float3 trainChoc(float retard){
    const float3 demi=float3(50.f,52.f,54.f);
    const float3 u=(retard-float3(56.f,184.f,312.f))/demi;
    const float3 noyau=max(0.f,1.f-u*u);
    const float3 poids=float3(1.f,.72f,.48f);
    const float3 relief=noyau*noyau;
    return float3(dot(relief,poids),dot(4.f*u*noyau/demi,poids),dot(relief*relief,poids));
}
// Distance au point de contact dans la géométrie au repos. Trois crêtes
// concentriques d'une même onde. Gradient du recul en centimètres.
static float4 reculSolide(float3 q,float4 choc){
    if(choc.w<=.001f)return float4(0.f,0.f,0.f,0.f);
    const float age=choc.w-.001f;
    const float3 delta=q-choc.xyz;
    const float distanceChoc=length(delta);
    const float retard=2030.f*age-distanceChoc;
    if(retard<=0.f||retard>=368.f||age>=1.f)return float4(0.f,0.f,0.f,0.f);
    const float3 profil=trainChoc(retard);
    const float amplitude=smoothstep(0.f,.038f,age)*(1.f-smoothstep(.67f,1.f,age));
    return float4(delta*(profil.y/max(distanceChoc,1.f)),profil.x)*amplitude;
}
static void reliefSolide(thread float3& q,thread float3& n,float3 direction,float limite,float4 premier,float4 second){
    if(limite<=0.f)return;
    const float4 a=reculSolide(q,premier),b=reculSolide(q,second);
    const float recul=limite*(a.w+b.w-a.w*b.w);
    if(recul<=0.f)return;
    const float3 pente=limite*(a.xyz*(1.f-b.w)+b.xyz*(1.f-a.w));
    // Le champ de déplacement est continu, même sur les normales
    // disjointes d'un chanfrein. Les creux restent dans la matière.
    q-=direction*recul;
    n=normalize(n+dot(n,direction)*(pente-n*dot(n,pente)));
}
static float deriveeDouce(float t){return t>0.f&&t<1.f?6.f*t*(1.f-t):0.f;}
// x = recul, y/z = dérivées travers / profondeur. Pas de branche
// coûteuse pour les sommets en dehors de la bande active.
static float3 profilParoi(float3 q,float3 axe,float2 st,float transversal,float longueur,float4 onde,float tempo){
    if(onde.w<=0.f)return float3(0);
    const float age=clamp(onde.w-.001f,0.f,1.f);
    const float3 delta=q-onde.xyz;
    const float dist=length(delta);
    const float retard=2030.f*age-dist;
    const float b=(.5f-abs(st.x))*transversal/46.f;
    const float j=(.5f-abs(st.y))*longueur/52.f;
#if defined(RICOCHEY_QA_ONDE_MONO)
    if(retard<=0.f||retard>=295.f||b<=0.f||j<=0.f||age<=0.f||age>=1.f)return float3(0);
    const float avance=retard/58.f, sortie=(retard-88.f)/207.f;
    const float entree=smoothstep(0.f,1.f,avance), fin=1.f-smoothstep(0.f,1.f,sortie);
    const float w=smoothstep(0.f,1.f,b),u=smoothstep(0.f,1.f,j);
    const float amplitude=68.f*tempo*smoothstep(0.f,.035f,age)*(1.f-smoothstep(.62f,1.f,age));
    const float phase=(retard-58.f)*.021f;
    const float ondeLocale=.55f+.45f*cos(phase),enveloppe=entree*fin;
    const float crete=enveloppe*ondeLocale;
    const float penteRadiale=-(deriveeDouce(avance)/58.f*fin-entree*deriveeDouce(sortie)/207.f)*ondeLocale
        +enveloppe*.45f*.021f*sin(phase);
#else
    if(retard<=0.f||retard>=368.f||b<=0.f||j<=0.f||age<=0.f||age>=1.f)return float3(0);
    const float w=smoothstep(0.f,1.f,b),u=smoothstep(0.f,1.f,j);
#if defined(RICOCHEY_QA_ONDE_FRANCHE)
    const float amplitude=43.f*tempo*smoothstep(0.f,.038f,age)*(1.f-smoothstep(.67f,1.f,age));
#else
    const float amplitude=26.f*tempo*smoothstep(0.f,.038f,age)*(1.f-smoothstep(.67f,1.f,age));
#endif
    const float3 profil=trainChoc(retard);
    const float crete=profil.x,penteRadiale=profil.y;
#endif
    const float d=amplitude*w*u*crete;
    const float dr=amplitude*w*u*penteRadiale;
    const float du=dr*dot(delta,axe)/max(dist,1.f)-sign(st.x)*amplitude*deriveeDouce(b)/46.f*u*crete;
    const float dz=dr*delta.z/max(dist,1.f)-sign(st.y)*amplitude*w*deriveeDouce(j)/52.f*crete;
    return float3(d,du,dz);
}
static float battement(float4 rythme) {
    const float temps=.5f+.5f*cos(2.f*M_PI_F*rythme.x);
    return saturate(rythme.z)*(.22f*temps+.78f*saturate(rythme.w));
}
static void reliefParoi(thread float3& q,thread float3& n,float2 st,int face,
                        constant Pose& p,constant float4* ondes,constant float4& rythme,float force){
    const bool cote=abs(face)==1;
    const float s=face<0?-1.f:1.f;
    const float transversal=cote?p.taille.y:p.taille.x;
    const float3 axe=cote?float3(0,1,0):float3(1,0,0);
    n=cote?float3(-s,0,0):float3(0,-s,0);
    q=p.centre.xyz+n*.5f*(cote?p.taille.x:p.taille.y)+
        axe*(st.x*transversal)+float3(0,0,st.y*p.taille.z);
    // force : 1 dans le jeu ; moins dans l'essai des trips, où l'onde d'impact reste un frisson.
    const float tempo=(1.f-.18f*saturate(rythme.z)+.18f*battement(rythme))*force;
    const float3 a=profilParoi(q,axe,st,transversal,p.taille.z,ondes[0],tempo);
    const float3 b=profilParoi(q,axe,st,transversal,p.taille.z,ondes[1],tempo);
    // Deux contacts indépendants peuvent se croiser sans excès de recul.
#if defined(RICOCHEY_QA_ONDE_MONO)
    const float maxRecul=68.f;
#else
#if defined(RICOCHEY_QA_ONDE_FRANCHE)
    const float maxRecul=43.f;
#else
    const float maxRecul=26.f;
#endif
#endif
    const float d=a.x+b.x-a.x*b.x/maxRecul;
    const float2 pente=a.yz*(1.f-b.x/maxRecul)+b.yz*(1.f-a.x/maxRecul);
    q-=n*d;
    n=normalize(n+axe*pente.x+float3(0,0,pente.y));
}
// Même champ monde pour les quatre faces : les arêtes prennent le
// même déplacement, même quand les normales ou les secteurs diffèrent.
// Aucun vertex ne se rapproche de la zone de jeu. Les colliers des sas
// restent au repos à leur profondeur réelle, indépendamment de la phase.
struct TranseVolume {float4 dose;float4 sas[4];};
// Les mêmes deux rubans en espace tunnel pilotent la coque et la lumière
// sur le solide. Ils ne suivent ni l'écran ni la texture d'une porte.
static float2 phaseTresseDub(float u,float v,float k){
    return float2(k+3.4f*v+1.6f*sin(k*.65f+2.25f*u),
                  k*.81f-4.1f*u+1.25f*cos(k+2.4f*v));
}
// Trois visions. Le code combine la famille de relief et le motif de la
// capsule. Le bit 4 est réservé au témoin de matière sans coloration.
static int sculpture(float variante){
    const int k=int(variante)&~4;
    if(k==17)return 1; // Réalité rouge
    if(k==26)return 2; // Réalité bleue
    if(k==43)return 3; // Dub, distinct du bonus Plus grand
    return 0;
}
// Œil serti, cornes et iris. Le signe naît dans le creux de la matière.
// Extinction avant chaque bord de cellule afin de ne jamais tracer de cadre.
static float2 sceauLunaire(float2 st,float t){
    // Décaler les rangées, varier le diamètre et laisser le signe
    // s'éteindre dans la matière avant que le suivant se dessine.
    st.x+=.37f*sin(2.47f*floor(st.y+.5f));
    const float2 cellule=floor(st+.5f);
    const float phase=cellule.x*2.41f+cellule.y*1.77f+t*.63f;
    const float eveil=.5f+.5f*cos(phase);
    float2 p=(st-cellule)*(2.39f+.37f*sin(cellule.y*1.36f-cellule.x*2.02f));
    p.y+=.055f*sin(phase);
    const float rayon=length(p);
    const float almond=abs(abs(p.y)+.54f*p.x*p.x-.32f);
    const float oeil=(1.f-smoothstep(.025f,.088f,almond))*(1.f-smoothstep(.69f,.81f,abs(p.x)));
    const float iris=1.f-smoothstep(.025f,.071f,abs(rayon-(.174f+.025f*sin(phase))));
    const float croissant=abs(rayon-.625f);
    const float arc=(1.f-smoothstep(.012f,.052f,croissant))*smoothstep(.13f,.53f,abs(p.y));
    const float pointe=abs(p.x)+abs(abs(p.y)-.66f)*.65f;
    const float losange=1.f-smoothstep(.015f,.046f,abs(pointe-.092f));
    const float lentille=1.f-smoothstep(.28f,.82f,rayon);
    return float2(max(oeil,max(iris,max(arc*.72f,losange))),lentille)*(.035f+.83f*smoothstep(.32f,.97f,eveil));
}
// Les deux composantes sont le creux et l'arête lumineuse, calculés
// au même endroit sur la géométrie au repos, en centimètres.
static float2 tailleVision(float3 q,int genre,float t){
    if(genre==1){
        const float u=q.x*.025f+q.y*.013f+q.z*.006f-t*1.21f;
        const float v=q.y*.027f-q.x*.010f+q.z*.008f+t*.75f;
        const float a=sin(u+.8f*sin(v)),b=sin(v-.7f*sin(u));
        const float pan=sqrt(.012f+.988f*min(a*a,b*b));
        return float2(.09f+.88f*pan,1.f-smoothstep(.11f,.26f,pan));
    }
    if(genre==2){
        const float2 sceau=sceauLunaire(float2(q.x/202.f+.17f*q.z/202.f,q.y/171.f+t*.105f),t);
        const float reflets=.5f+.5f*cos(q.x*.027f-q.y*.016f+q.z*.007f-t);
        return float2(.08f+.49f*sceau.y+.20f*sceau.x+.20f*reflets,sceau.x);
    }
    const float houle=sin(.010f*q.x+.006f*q.z-.53f*t);
    const float lit=.026f*q.y+.009f*q.z+1.45f*houle+.60f*t;
    const float creux=.5f-.5f*cos(lit);
    return float2(.09f+.83f*creux,.5f+.5f*sin(lit));
}
static float3 ciselerVision(float3 q,float3 n,float3 dir,float amplitude,int genre,float t){
    // Gradient du relief, même fonction aux trois axes du volume.
    const float h=tailleVision(q,genre,t).x;
    const float3 delta=float3(tailleVision(q+float3(2,0,0),genre,t).x,
                              tailleVision(q+float3(0,2,0),genre,t).x,
                              tailleVision(q+float3(0,0,2),genre,t).x)-h;
    const float3 pente=delta*(.5f*amplitude);
    return normalize(n+dot(n,dir)*(pente-n*dot(n,pente)));
}
static float3 matiereVision(float3 baseVision,float3 q,float3 n,int genre,float age,float dose,float distanceVue,bool paroi,bool cote){
    float2 dessin;
    if(paroi&&genre==2){
        // Gravures défilant d'une travée à l'autre, y compris sur la voûte.
        const float2 st=float2((q.z-age*108.f)/364.f,(cote?q.y:q.x)/206.f);
        dessin=sceauLunaire(st,age);
        dessin=dessin.yx;
    }else dessin=tailleVision(q,genre,age);
    const float ombre=saturate(dessin.x);
    const float liseret=dessin.y;
    const float rasant=.46f+.54f*abs(dot(n,normalize(float3(-.51f,-.31f,-.80f))));
    const float energie=clamp(dot(baseVision,float3(.2126f,.7152f,.0722f)),.06f,.82f);
    float3 pigment;
    if(genre==1){
        pigment=mix(float3(.18f,.014f,.062f),float3(.91f,.24f,.048f),1.f-ombre);
        pigment=mix(pigment,float3(1.f,.62f,.23f),.74f*liseret);
    }else if(genre==2){
        pigment=mix(float3(.024f,.19f,.49f),float3(.025f,.045f,.21f),ombre);
        pigment=mix(pigment,float3(.23f,.94f,.90f),liseret);
    }else{
        pigment=mix(float3(.026f,.14f,.15f),float3(.19f,.55f,.32f),liseret);
        pigment=mix(pigment,float3(.85f,.60f,.21f),.62f*smoothstep(.82f,.99f,liseret));
    }
    const float visibilite=smoothstep(85.f,240.f,distanceVue)*(1.f-smoothstep(2600.f,5300.f,distanceVue));
    const float poids=genre==2?(.34f+.62f*liseret+.12f*ombre):genre==1?.57f:.64f;
    return mix(baseVision,pigment*(.28f+energie*.78f+.22f*rasant),saturate(poids*dose*visibilite));
}
static float2 gonflementCapsule(float3 q,float2 demi,float4 dose){
    const float2 normalise=q.xy/max(demi,float2(1.f));
    const float u=normalise.x,v=normalise.y;
    const float t=dose.y*.91f;
    const float z=q.z*.0037f;
    const int genre=int(dose.z)%4;
    const int reliefVision=sculpture(dose.z);
    if(reliefVision==1){
        // Plis alternés en chevrons inversés dans la profondeur.
        const float travers=abs(u)>.99f?v:u;
        const float bias=1.9f*sqrt(.042f+travers*travers);
        const float a=sin(z*1.63f-t*1.11f+bias);
        const float b=sin(z*1.49f-t*1.08f-bias);
        return .022f+.36f*sqrt(.024f+.976f*float2(a*a,b*b));
    }
    if(reliefVision==2){
        const float travers=abs(u)>.99f?q.y:q.x;
        const float2 sceau=sceauLunaire(float2((q.z-dose.y*108.f)/364.f,travers/206.f),dose.y);
        const float souffle=.5f+.5f*cos(z*.68f-t*.81f+1.3f*u*v);
        const float volume=.055f+.17f*souffle+.117f*sceau.y+.055f*sceau.x;
        return float2(volume,volume);
    }
    if(reliefVision==3){
        // Même respiration sur les quatre faces. Les veines réagissent
        // au son dans la passe rythmique, sans secouer le champ de visée.
        const float vague=.5f+.5f*sin(z*.59f-t*.62f);
        const float rappel=.5f+.5f*cos(z*1.21f-t*.37f+u*v);
        const float volume=.042f+.22f*vague+.032f*rappel;
        return float2(volume,volume);
    }
    const float alt=sin(z+t+1.6f*u*v);
    float2 lobes;
    if(genre==0)lobes=float2(alt,sin(z*.86f+t*1.12f-1.6f*u*v));
    else if(genre==1)lobes=float2(sin(z*1.17f+t+.88f*v),sin(z*1.41f-t+.72f*u));
    else if(genre==2)lobes=float2(sin(z*.79f-t+2.6f*(v*v-u*u)),sin(z*.79f-t+2.6f*(u*u-v*v)));
    else lobes=float2(sin(z+t+2.8f*v),sin(z-t+2.8f*u));
    if(dose.z>=56.f){
        // Multiplicateur : le damier se détache en deux trains de
        // carreaux aux phases opposées, sans modifier la voie vide.
        const float local=abs(u)>.99f?v:u;
        const float pli=sin(local*5.2f+.18f*t);
        const float pentes=2.f*sqrt(.052f+.948f*pli*pli)-1.f;
        const float train=sin(2.42f*z-1.10f*t+.74f*pentes);
        const float trainBis=cos(2.36f*z+1.04f*t-.69f*pentes);
        return .235f+.14f*float2(train*train,trainBis*trainBis)+.06f*pentes;
    }
    if(dose.z>=48.f){
        // Bouclier : des nervures ogivales traversent la matière,
        // comme un plafond de cathédrale sans panneau ni emblème.
        const float crete=abs(u)>.99f?v:u;
        const float voute=1.72f*z-.81f*t+2.35f*sqrt(.042f+crete*crete);
        const float ogive=smoothstep(.04f,.93f,.5f+.5f*cos(voute));
        const float pierre=.5f+.5f*cos(3.44f*z-.58f*t-2.1f*u*v);
        return float2(.073f+.31f*ogive+.05f*pierre,.105f+.38f*ogive+.027f*pierre);
    }
    if(dose.z>=40.f){
        // Dub : deux nappes sculptées se croisent comme les anneaux
        // d'une canopée. Le relief reste dans la matière de la coque.
        const float k=.91f*z-.56f*t;
        const float2 rubans=sin(phaseTresseDub(u,v,k));
        const float ruban=rubans.x,contre=rubans.y;
        const float fibres=.5f+.5f*cos(2.2f*k+4.4f*u*v);
        const float creux=smoothstep(.15f,.93f,ruban*.55f+.45f);
        const float torsion=smoothstep(.15f,.92f,contre*.55f+.45f);
        return float2(.075f+.41f*creux+.055f*fibres,.069f+.35f*torsion+.045f*fibres);
    }
#if !defined(RICOCHEY_QA_TRANSE_TEMOIN)
    if(dose.z>=32.f){
        // Brouillard minéral : trois octaves vives, puis les grandes
        // cavités taillées en facettes. Les arêtes restent continues.
        const float k=5.1f*u*v+z*1.14f-t*.82f;
        const float grain=.53f*sin(k)+.30f*sin(k*2.03f+1.4f)+.17f*sin(k*4.06f-2.1f);
        const float faille=sin(.96f*z+t*.57f+4.4f*v-1.6f*u*u);
        const float biseau=2.f*sqrt(.056f+.944f*faille*faille)-1.f;
        const float pan=sin(z*1.53f+t-3.1f*u);
        return clamp(float2(.38f+.25f*grain+.10f*biseau,
                            .28f+.24f*pan+.09f*biseau),.045f,.64f);
    }else if(dose.z>=8.f&&dose.z<16.f){
        // Conte : une section sur deux penche en accordéon. L'ondulation
        // mord alternativement le sol et le plafond, sans remonter dans le vide.
        const float travers=5.5f*u+z*2.22f-t*1.35f+1.5f*v*v;
        const float premier=sin(travers);
        const float second=sin(.49f*travers+.91f*z-1.4f*v);
        const float pli=2.f*sqrt(.047f+.953f*premier*premier)-1.f;
        const float torsion=sin(3.2f*v-1.9f*z+t+.71f*pli);
        return clamp(float2(.28f+.22f*torsion+.09f*second,
                            .35f+.24f*pli+.11f*second),.045f,.64f);
    }
#endif
    if(dose.z>=32.f){
        // Structure minérale à trois échelles et raccord sans rupture.
        const float k=5.1f*u*v+z*1.14f-t*.82f;
        const float onde=sin(k)+.34f*sin(k*2.03f+1.4f)+.14f*sin(k*4.06f-2.1f);
        const float m=sin(3.1f*v-z*.77f+t*.76f);
        lobes=float2(onde*.65f,.58f*m+.40f*sin(z*1.53f+t-3.1f*u));
    }else if(dose.z>=24.f){
        // Bleu : nappes larges à phases croisées. La section respire en
        // continu autour du vide, et le sol suit les mêmes caustiques.
        const float bulbe=sin(z*.69f-t*.66f+2.25f*(u*u+v*v));
        lobes=float2(.74f*bulbe+.26f*sin(z*1.03f-t+.82f*v),
                     .68f*bulbe+.32f*cos(z*.76f+t-.98f*u));
    }else if(dose.z>=16.f){
        // Rouge : facettes plissées, convergentes et arrondies de biais.
        const float a=sin(z*1.48f-t*1.12f+4.4f*u-1.6f*v);
        const float b=sin(z*1.24f-t*.93f-3.8f*v+1.6f*u);
        lobes=2.f*sqrt(.035f+.965f*float2(a*a,b*b))-1.f;
    }else if(dose.z>=8.f){
        // Le damier plie vraiment. L’accordéon temporel est arrondi aux
        // crêtes pour éviter les coutures et ne pousse jamais vers la bille.
        const float courbe=sin(5.2f*u+z*2.36f-t*1.50f+1.6f*v*v);
        const float pli=2.f*sqrt(.035f+.965f*courbe*courbe)-1.f;
        const float bas=smoothstep(.35f,.86f,v);
        lobes.y=mix(lobes.y,pli,bas*.89f);
        lobes.x=mix(lobes.x,sin(2.7f*v-z*1.9f+t+.55f*pli),.63f);
    }
    const float contre=sin(z*2.08f-t*1.17f+2.16f*u*v);
    return .17f+.135f*lobes+.028f*contre;
}
static float2 champCapsule(float3 q,float2 demi,float4 dose,float attache){
    return q.xy*(1.f+1.14f*dose.x*attache*gonflementCapsule(q,demi,dose));
}
static void transeParoi(thread float3& q,thread float3& n,int face,
                       constant Camera& c,constant TranseVolume& vision){
    if(vision.dose.x<=.001f)return;
    const float avant=q.z-c.oeil.z;
    if(avant<=95.f||avant>=7350.f)return;
    float distance=1200.f,d2=1200.f;
    constexpr float pas=3.f;
    const uint count=uint(vision.dose.w);
    for(uint i=0;i<count;++i){
        const float delta=q.z-vision.sas[i>>2][i&3];
        distance=min(distance,abs(delta));
        d2=min(d2,abs(delta+pas));
    }
    const float attache=smoothstep(95.f,360.f,avant)*(1.f-smoothstep(4900.f,7350.f,avant))*
                         smoothstep(40.f,264.f,distance);
    if(attache<=.0001f)return;
    const float2 demi=c.monde.xy;
    const float2 deplie=champCapsule(q,demi,vision.dose,attache);
    // Normale issue du même champ local, pas d’un faux relief de texture.
    const bool cote=abs(face)==1;
    const float3 axe=cote?float3(0,1,0):float3(1,0,0);
    const float2 transverse=champCapsule(q+pas*axe,demi,vision.dose,attache)-deplie;
    const float attacheZ=smoothstep(95.f,360.f,avant+pas)*(1.f-smoothstep(4900.f,7350.f,avant+pas))*
                         smoothstep(40.f,264.f,d2);
    const float2 longitudinal=champCapsule(q+float3(0,0,pas),demi,vision.dose,attacheZ)-deplie;
    const float3 N=normalize(cross(float3(transverse,0),float3(longitudinal,pas)));
    n=normalize(n+(dot(N,n)<0.f?-N:N)-(cote?float3(sign(n.x),0,0):float3(0,sign(n.y),0)));
    q.xy=deplie;
}
#ifdef RICOCHEY_TRIP
// Relief d'un trip (niveau 3). Même principe que transeParoi : la coque ne
// fait que reculer. Mais le niveau est lu en chaque point (essai/trip/Trip.metal),
// donc le relief arrive avec l'onde et reste derrière elle.
static float2 tripChamp(float3 q,float2 demi,float oeilZ,constant TripU& t,float attache){
    const float forme=tripForme(q,oeilZ,t)*attache;
    if(forme<=.0001f)return q.xy;
    return q.xy*(1.f+forme*tripRelief(q,demi,t));
}
static void tripCoque(thread float3& q,thread float3& n,int face,constant Camera& c,
                      constant TranseVolume& vision,constant TripU& t){
    if(t.reglages.x<.5f||t.confort>.5f||t.genre<.5f)return;
    const float avant=q.z-c.oeil.z;
    if(avant<=95.f||avant>=9400.f)return;
    float distance=1200.f,d2=1200.f;
    constexpr float pas=3.f;
    const uint count=uint(vision.dose.w);
    for(uint i=0;i<count;++i){
        const float delta=q.z-vision.sas[i>>2][i&3];
        distance=min(distance,abs(delta));
        d2=min(d2,abs(delta+pas));
    }
    // Près d'une porte la coque reste au repos : l'ouverture se lit toujours.
    const float attache=smoothstep(95.f,360.f,avant)*(1.f-smoothstep(7600.f,9400.f,avant))*
                         smoothstep(40.f,264.f,distance);
    if(attache<=.0001f)return;
    const float2 demi=c.monde.xy;
    const float2 deplie=tripChamp(q,demi,c.oeil.z,t,attache);
    const bool cote=abs(face)==1;
    const float3 axe=cote?float3(0,1,0):float3(1,0,0);
    const float2 transverse=tripChamp(q+pas*axe,demi,c.oeil.z,t,attache)-deplie;
    const float attacheZ=smoothstep(95.f,360.f,avant+pas)*(1.f-smoothstep(7600.f,9400.f,avant+pas))*
                         smoothstep(40.f,264.f,d2);
    const float2 longitudinal=tripChamp(q+float3(0,0,pas),demi,c.oeil.z,t,attacheZ)-deplie;
    const float3 N=normalize(cross(float3(transverse,0),float3(longitudinal,pas)));
    n=normalize(n+(dot(N,n)<0.f?-N:N)-(cote?float3(sign(n.x),0,0):float3(0,sign(n.y),0)));
    q.xy=deplie;
}
#endif

// Section 2 du Voyage. xy = centre du rail en XZ, zw = cos et sin
// du cap. Le même repère vaut des deux côtés du point d'inflexion.
// Les crêtes changent de forme à mesure que les couches musicales entrent.
// Le profil est continu à la boucle de mesure et reste ancré en XYZ monde.
static float nervure(float u,float z,float mesure,float4 jeu){
    const float t=6.28318530718f*mesure;
    const float onde=z*.0095f-t;
    const float canal=.5f+.5f*cos(onde+2.4f*u+1.25f*sin(t+u*3.f));
    const float fleche=.5f+.5f*cos(2.f*onde-4.5f*sqrt(.015f+u*u));
    const float nacre=.5f+.5f*cos(onde-3.8f*sin(4.f*u-t));
    const float ecaille=.5f+.5f*cos(onde*.84f-.16f*t+2.5f*cos(6.f*u+t));
    const float base=mix(canal,fleche,jeu.y);
    const float ligne=mix(mix(base,nacre,jeu.z),ecaille,jeu.w);
    return ligne*ligne*ligne;
}
// Le maillage s'enfonce uniquement dans la matière. Les angles et les
// colliers des sas restent fixes. La lumière utilise le même relief interpolé.
static float2 scander(thread float3& q,thread float3& n,int face,float2 demi,float avant,
                      float mesure,float4 jeu,constant TranseVolume& vision){
    if(jeu.x<=.001f||avant<=105.f||avant>=4400.f)return float2(0,0);
    const bool cote=abs(face)==1;
    const float largeur=cote?demi.y:demi.x;
    const float u=(cote?q.y:q.x)/largeur;
    float distanceSas=500.f;
    for(uint i=0;i<uint(vision.dose.w);++i)
        distanceSas=min(distanceSas,abs(q.z-vision.sas[i>>2][i&3]));
    const float empreinte=(1.f-smoothstep(.76f,.99f,abs(u)))*smoothstep(105.f,320.f,avant)*
        (1.f-smoothstep(3000.f,4400.f,avant))*smoothstep(42.f,176.f,distanceSas);
    const float gravite=empreinte*jeu.x;
    if(gravite<.0001f)return float2(0,0);
    const float crete=nervure(u,q.z,mesure,jeu);
    const float relief=gravite*(9.f+5.f*jeu.y+3.f*jeu.w);
    const float2 pente=(float2(nervure(u+3.f/largeur,q.z,mesure,jeu),
        nervure(u,q.z+3.f,mesure,jeu))-crete)*(relief/3.f);
    const float3 axe=cote?float3(0,1,0):float3(1,0,0);
    const float sens=face<0?-1.f:1.f;
    q+=(cote?float3(sens,0,0):float3(0,sens,0))*(relief*crete);
    n=normalize(n+axe*pente.x+float3(0,0,pente.y));
    return float2(gravite*crete,clamp(.85f*pente.x+.66f*pente.y,-.18f,.18f));
}
static float3 eclairerNervure(float3 c,float2 relief,float4 jeu){
    float3 reflet=mix(float3(.055f,.35f,.42f),float3(.12f,.46f,.94f),jeu.y);
    reflet=mix(reflet,float3(.68f,.21f,.86f),jeu.z);
    reflet=mix(reflet,float3(.95f,.37f,.065f),jeu.w);
    // La lueur reste locale à la crête. Pas de variation d'exposition.
    return c*(1.f+relief.y-.16f*relief.x)+reflet*(.32f*relief.x);
}

static float4 repereVoyage(float s,float rayon){
    const float demi=rayon==10000.f?1600.f:800.f;
    const float angle=clamp(min(s,2.f*demi-s),0.f,demi)/rayon;
    const float c=cos(angle), b=sin(angle);
    // 1 - cos(a) sans perte de précision à proximité des raccords.
    float2 axe=rayon*float2(b*b/(1.f+c),b);
    if(s>demi){
        const float bm=sin(demi/rayon);
        axe=2.f*rayon*float2(bm*bm/(1.f+cos(demi/rayon)),bm)-axe;
    }
    axe.y+=min(s,0.f)+max(s-2.f*demi,0.f);
    return float4(axe,c,b);
}
static float2 vueVoyage(float2 sommet,float ancreZ,float4 camera,float rayon){
    const float4 objet=repereVoyage(ancreZ-camera.w,rayon);
    const float4 vue=repereVoyage(camera.z-camera.w,rayon);
    // Les parois suivent le rail sommet par sommet. Pour la sphère,
    // ancreZ est le centre de la bille et la rotation reste rigide.
    const float2 relatif=objet.xy+sommet.x*float2(objet.z,-objet.w)
                       +(sommet.y-ancreZ)*objet.wz
                       -(vue.xy+camera.x*float2(vue.z,-vue.w));
    return float2(dot(relatif,float2(vue.z,-vue.w)),dot(relatif,vue.wz));
}
vertex Sortie tunnel(uint n [[vertex_id]],constant Sommet* v [[buffer(0)]],constant Pose& p [[buffer(1)]],constant Camera& c [[buffer(2)]],constant float4& plan [[buffer(3)]],constant float4* ondes [[buffer(4)]],constant float4& rythme [[buffer(5)]],constant TranseVolume& vision [[buffer(8)]],constant float4& pulsation [[buffer(9)]]
#ifdef RICOCHEY_TRIP
    ,constant TripU& trip [[buffer(10)]]
#endif
    ) {
    const float3 a=p.angles.xyz*(M_PI_F/180.f);
    // Seules les portes utilisent le format 48 octets, avec la tangente de
    // tessellation Unreal ; le format partagé des autres maillages reste 32.
    const bool porte=int(p.centre.w)==2;
    constant SommetPorte* g=reinterpret_cast<constant SommetPorte*>(v);
    const uint ig=porte?n:0, iv=porte?0:n;
    const float4 point=porte?g[ig].point:v[iv].point;
    const float4 normale=porte?g[ig].normale:v[iv].normale;
    const float4 tangente=porte?g[ig].tangente:float4(0);
    float3 q=p.centre.xyz+tourner(point.xyz*p.taille.xyz,a);
    float3 norm=normalize(tourner(normale.xyz/max(p.taille.xyz,float3(.01)),a));
    float3 repos=q;
    float rasantVision=0.f;
    float2 nervures=float2(0,0);
    if(ondes[0].w>0.f||ondes[1].w>0.f){
        if(int(p.centre.w)==3){
            const float3 tailleObjet=p.taille.xyz;
            const float limite=min(6.f,.045f*min(tailleObjet.x,min(tailleObjet.y,tailleObjet.z)));
            const float3 coord=2.f*point.xyz;
            const float3 poids=coord*coord;
            const float3 direction=tourner(coord*poids*poids,a);
            reliefSolide(q,norm,direction,limite,ondes[0],ondes[1]);
        }else if(int(p.centre.w)==2){
            const float poids=saturate(abs(normale.z)-1.f);
            const float3 direction=float3(0.f,0.f,sign(normale.z));
            reliefSolide(q,norm,direction,poids*min(4.f,.05f*p.angles.w),ondes[0],ondes[1]);
        }
    }
#if !defined(RICOCHEY_QA_SOLIDES_PLATS)
    // La déformation se fait vers l'intérieur de la matière. Les manches,
    // bords, arêtes et sommets de la bille ne bougent jamais.
    int genreVision=sculpture(vision.dose.z);
    float doseVision=vision.dose.x,ageVision=vision.dose.y;
#ifdef RICOCHEY_TRIP
    // Niveau 3 d'un trip : la même taille dans la matière, lue point par point.
    if(trip.reglages.x>.5f&&trip.confort<.5f&&trip.genre>.5f&&(int(p.centre.w)==2||(int(p.centre.w)==3&&trip.reglages.z<.5f))){
        const float forme=tripForme(repos,c.oeil.z,trip);
        if(forme>.001f){genreVision=tripPrisme(trip)?1:3;doseVision=forme;ageVision=trip.temps*.35f;}
    }
#endif
    if(genreVision!=0&&doseVision>.001f&&(int(p.centre.w)==2||int(p.centre.w)==3)){
        const float3 coord=2.f*point.xyz;
        const float3 carre=coord*coord;
        const float3 dir=int(p.centre.w)==2?float3(0,0,sign(normale.z)):tourner(coord*carre*carre,a);
        const float3 bords=smoothstep(.72f,.995f,abs(coord));
        const float arete=max(bords.x*bords.y,max(bords.x*bords.z,bords.y*bords.z));
        const float masque=int(p.centre.w)==2?saturate(abs(normale.z)-1.f):(1.f-arete);
        const float limite=int(p.centre.w)==2?min(6.f,.073f*p.angles.w):min(7.f,.064f*min(p.taille.x,min(p.taille.y,p.taille.z)));
        const float profondeurVue=repos.z-c.oeil.z;
        const float enveloppe=smoothstep(85.f,240.f,profondeurVue)*(1.f-smoothstep(2600.f,5300.f,profondeurVue));
        const float amplitude=limite*masque*doseVision*enveloppe;
        if(amplitude>.0001f){
            q-=dir*(amplitude*tailleVision(repos,genreVision,ageVision).x);
            const float3 avantGravure=norm;
            norm=ciselerVision(repos,norm,dir,amplitude,genreVision,ageVision);
            // Éclairage rasant borné par la pente ajoutée à ce sommet.
            // Nul sur le contour, sur un solide plat et sans capsule.
            rasantVision=clamp(dot(norm-avantGravure,float3(-1.65f,-1.18f,-.48f)),-.22f,.18f);
        }
    }
#endif
    const int face=int(p.ouvertures[1].rotation.w);
    if(int(p.centre.w)<=1&&face!=0){
#ifdef RICOCHEY_TRIP
        reliefParoi(q,norm,point.xy,face,p,ondes,rythme,trip.reglages.z>.5f?kTripOndeImpact:1.f);
#else
        reliefParoi(q,norm,point.xy,face,p,ondes,rythme,1.f);
#endif
        repos=q;
        nervures=scander(q,norm,face,c.monde.xy,q.z-c.oeil.z,rythme.y,pulsation,vision);
        transeParoi(q,norm,face,c,vision);
#ifdef RICOCHEY_TRIP
        tripCoque(q,norm,face,c,vision,trip);
#endif
    }
    if(int(p.centre.w)==17&&c.ambiance.w<.5f){
        const float age=c.projection.w*.84f+p.matiere.x*6.28318f;
        const float gonfle=sin(age);
        q.xz=p.centre.xz+(q.xz-p.centre.xz)*(1.f+.044f*gonfle)+
            float2(5.f*sin(age*.61f),8.f*cos(age*.62f));
        q.y+=7.f*gonfle+normale.w*point.w*2.f*sin(age*1.1f+point.y*7.f);
    }
    if(int(p.centre.w)==19&&p.matiere.y>.5f&&c.ambiance.w<.5f){
        // The entire keyed axle and its two weights rotate together.
        // On Confort the member stays at its designed resting pose.
        const float pulsation=saturate(rythme.z)*saturate(rythme.w);
        const float phase=c.projection.w*.81f+p.matiere.x*6.28318f;
        const float angle=(.26f+.083f*pulsation)*sin(phase);
        const float d=cos(angle), e=sin(angle);
        const float2 t=q.yz-p.centre.yz;
        q.yz=p.centre.yz+float2(d*t.x-e*t.y,e*t.x+d*t.y);
        norm.yz=float2(d*norm.y-e*norm.z,e*norm.y+d*norm.z);
    }
    if(int(p.centre.w)==14&&rythme.z>.001f){
        // Flexion du haut du feuillage derrière le vitrage : les bacs et
        // le tronc à la base ne bougent pas sous le battement.
        const float haut=smoothstep(.04f,.79f,.5f-point.y);
        const float souffle=sin(2.f*M_PI_F*rythme.y+q.z*.005f);
        q.z+=haut*rythme.z*5.f*souffle;
        q.x+=haut*6.4f*battement(rythme)*sign(q.x);
    }
    if(int(p.centre.w)==8&&p.matiere.w<-31.5f){
        // Même déplacement du point d’ancrage que le relief du mur.
        // On ne projette ni la racine ni les facettes sur l’écran.
        const float3 ancien=q;
        float3 ancre=float3(p.centre.x,q.y,q.z);
        float3 versCentre=float3(-p.matiere.x,0,0);
        transeParoi(ancre,versCentre,p.matiere.x<0.f?-1:1,c,vision);
        const float croissance=smoothstep(.03f,.79f,vision.dose.x);
        q.x=ancre.x+(ancien.x-p.centre.x)*croissance;
        q.y=ancre.y;
    }else if(int(p.centre.w)==8&&p.matiere.w<-30.f){
        // Écart optique reprojecté sur le vrai plan du sas : le relief
        // change l'éclairage et la profondeur, jamais l'ouverture en vue.
        const float k=(q.z-c.oeil.z)/max(1.f,p.taille.w-c.oeil.z);
        q.xy=c.oeil.xy+(q.xy-c.oeil.xy)*k;
    }
    // Caméra de présentation fixe, vraie rotation de la vue sans déplacer le décor.
    // Les coordonnées mondiales et les normales restent les originales
    // pour les lumières, le sas, la bille et toutes les surfaces.
    if(plan.x<-.5f){
        const float3 r=q-c.oeil.xyz;
        const float yaw=plan.z,pitch=plan.w;
        const float x=cos(yaw)*r.x-sin(yaw)*r.z;
        const float z0=sin(yaw)*r.x+cos(yaw)*r.z;
        const float y=cos(pitch)*r.y-sin(pitch)*z0;
        const float z=sin(pitch)*r.y+cos(pitch)*z0;
        const float f=c.projection.z/max(c.monde.y,1.f);
        const float aspect=c.projection.x/max(c.projection.y,1.f);
        return {float4(x*f/aspect,-y*f,(z-2.f)*(12000.f/11998.f),z),q,norm,
                {point.w,normale.w},tangente,repos,rasantVision,nervures};
    }
    float2 relatifXZ=q.xz-c.oeil.xz;
    // Les ferrures du cockpit (15) sont fixées à la caméra.
    float vueY=(plan.x>.5?2*plan.y-q.y:q.y)-c.oeil.y;
    if(c.oeil.w>0.f&&p.centre.w!=15.f){
        const float ancre=p.centre.w==4.f?p.centre.z:q.z;
        if(c.monde.w<10.f) relatifXZ=vueVoyage(q.xz,ancre,c.oeil,4800.f);
        else{
            const float sens=floor(c.monde.w*.1f);
            const float gain=c.monde.w-sens*10.f;
            const float2 axe=sens<1.5f?float2(1.f,0.f):sens<2.5f?float2(0.f,-1.f):sens<3.5f?float2(-1.f,0.f):float2(0.f,1.f);
            const float2 sommet=float2(dot(float2(q.x,vueY+c.oeil.y),axe),q.z);
            const float4 oeilRail=float4(dot(c.oeil.xy,axe),0.f,c.oeil.zw);
            const float2 rail=vueVoyage(sommet,ancre,oeilRail,10000.f);
            const float correction=gain*(rail.x-(sommet.x-oeilRail.x));
            relatifXZ.x+=axe.x*correction;
            vueY+=axe.y*correction;
            relatifXZ.y=mix(relatifXZ.y,rail.y,gain);
        }
    }
    float z=relatifXZ.y;
    float aspect=c.projection.x/max(c.projection.y,1.f);
    float x=relatifXZ.x*c.projection.z/max(c.monde.y*aspect,1.f);
    float y=-vueY*c.projection.z/max(c.monde.y,1.f);
    return {float4(x,y,(z-2.f)*(12000.f/11998.f),z),q,norm,{point.w,normale.w},tangente,repos,rasantVision,nervures};
}
#if defined(RICOCHEY_QA_VOLUME)
// Repères orthonormés en espace monde. Le premier projette la scène,
// le second place un objet rigide (bille, raquette) dans le trajet.
struct RepereVolume {float4 x,y,z;};
vertex Sortie tunnelVolume(uint i [[vertex_id]],constant Sommet* v [[buffer(0)]],
    constant Pose& p [[buffer(1)]],constant Camera& c [[buffer(2)]],
    constant RepereVolume& vue [[buffer(6)]],constant RepereVolume& objet [[buffer(7)]]){
    const bool porte=int(p.centre.w)==2;
    constant SommetPorte* g=reinterpret_cast<constant SommetPorte*>(v);
    const float4 point=porte?g[i].point:v[i].point;
    const float4 n=porte?g[i].normale:v[i].normale;
    const float4 tangente=porte?g[i].tangente:float4(0);
    const float3 a=point.xyz*p.taille.xyz,b=n.xyz/max(p.taille.xyz,float3(.01));
    const float3 q=p.centre.xyz+objet.x.xyz*a.x+objet.y.xyz*a.y+objet.z.xyz*a.z;
    const float3 normale=normalize(objet.x.xyz*b.x+objet.y.xyz*b.y+objet.z.xyz*b.z);
    const float3 relatif=q-c.oeil.xyz;
    const float aspect=c.projection.x/max(c.projection.y,1.f);
    const float z=dot(relatif,vue.z.xyz),f=c.projection.z/max(c.monde.y,1.f);
    return {float4(dot(relatif,vue.x.xyz)*f/aspect,-dot(relatif,vue.y.xyz)*f,
        (z-2.f)*(12000.f/11998.f),z),q,normale,{point.w,n.w},tangente,q,0.f,float2(0,0)};
}
#endif
static float distanceDecoupe(float2 p,constant Passage& h){
    const float2 q=p-h.cadre.xy;
    const float2 d=float2(dot(q,h.rotation.xy),dot(q,float2(-h.rotation.y,h.rotation.x)));
    const float2 r=max(h.cadre.zw,1.f);
    if(h.rotation.z==1.f)return (length(d/r)-1.f)*min(r.x,r.y);
    if(h.rotation.z==2.f)return max(d.y-r.y,abs(d.x)-r.x*.5f*(1.f+d.y/r.y));
    if(h.rotation.z==3.f)return (dot(abs(d),1.f/r)-1.f)*min(r.x,r.y);
    const float2 a=abs(d);
    const float rect=max(a.x-r.x,a.y-r.y);
    const float rayon=h.rotation.w;
    if(rayon<=0.f)return rect;
    const float2 arc=a-r+rayon;
    const float premiere=max(dot(arc,float2(.98078528f,.195090322f)),dot(arc,float2(.195090322f,.98078528f)));
    const float seconde=max(dot(arc,float2(.831469612f,.555570233f)),dot(arc,float2(.555570233f,.831469612f)));
    return max(rect,max(premiere,seconde)-.98078528f*rayon);
}
#ifdef RICOCHEY_TRIP
// Distance au bord de l'ouverture qui arrête le joueur (tripAppel) : sur la face avant de la cloison
// qui l'arrête, ou dans l'épaisseur juste derrière l'arête. 1e6 ailleurs.
static float bordAppel(constant Pose& p,int mat,float3 monde,float3 n,constant TripU& t){
    if(mat!=2||!tripRepereAllume(t)||abs(p.centre.z-tripCloisonRepere(t).z)>1.f)return 1e6f;
    const float a=monde.z-p.centre.z;
    // Le relief d'un trip creuse la face loin de l'ouverture : elle reste la face (angles.w : épaisseur).
    if(abs(n.z)>.9f)return a<.5f*p.angles.w?max(0.f,distanceDecoupe(monde.xy,p.ouvertures[1])):1e6f;
    return max(0.f,distanceDecoupe(monde.xy,p.ouvertures[1]))+max(a,0.f);
}
#endif
static float2 surfaceUV(float3 q,float3 n,float base,float echelle){
    q.z-=base;
    float2 uv=abs(n.x)>.7?q.zy:abs(n.y)>.7?q.xz:q.xy;
    return uv*max(.4f,echelle)/330.f;
}
static float2 paroiUV(float3 q,float3 n,float2 demi,float base,float span,float echelle){
    bool cote=abs(n.x)>.7f;
    float transversal=cote?demi.y:demi.x, position=cote?q.y:q.x;
    span=max(span,1.f);
    return float2((q.z-base)/span*clamp(span/520.f,2.f,48.f),
                  (position+transversal)/(2.f*transversal)*max(1.f,2.f*transversal/520.f))
        /max(echelle,.1f);
}
static int tranche(constant Reflet& e,float z){
    return e.sections.y>.5f&&z>=e.sections.x?1:0;
}
// Source linéaire sur l'arête la plus proche: éclairage et reflet large
// en espace monde. La distance est la même dans la passe miroir.
static float3 eclatRail(float3 q,float3 N,float3 V,float2 demi,float rugosite,float3 F){
    const float2 bord=max(demi-13.f,1.f);
    float2 vers=select(-bord,bord,q.xy>=0.f)-q.xy;
    const float distance2=dot(vers,vers);
    const float3 L=normalize(float3(vers,16.f));
    const float partenaire=clamp(dot(N,L),0.f,1.f);
    const float3 H=normalize(V+L+float3(0,0,.0001f));
    const float spec=powr(max(saturate(dot(N,H)),.0001f),mix(96.f,6.f,rugosite));
    return (.31f*partenaire+1.25f*F*spec)* (1.f/(1.f+distance2/13000.f));
}
static float3 neons(texture2d<float> hdr,float3 r,float lod){
    constexpr sampler equirect(s_address::repeat,t_address::clamp_to_edge,min_filter::linear,mag_filter::linear,mip_filter::linear);
    const float3 ue=float3(r.z,r.x,-r.y);
    float2 uv=float2(.5+atan2(ue.y,ue.x)/(2*M_PI_F),acos(clamp(ue.z,-1.f,1.f))/M_PI_F);
    return hdr.sample(equirect,uv,level(lod)).rgb*2.4f;
}
// Brillance et matière suivent la même frontière causale que les sommets.
static float4 phaseImpact(float3 point,float4 impact){
    if(impact.w<=0.f)return float4(0);
    const float age=clamp(impact.w-.001f,0.f,1.f);
    const float rayon=2030.f*age;
    const float3 delta=point-impact.xyz;
    const float d2=dot(delta,delta);
    if(d2>=rayon*rayon)return float4(0);
    const float retard=rayon-sqrt(d2);
#if defined(RICOCHEY_QA_ONDE_MONO)
    if(retard>=295.f)return float4(0);
    const float enveloppe=smoothstep(0.f,58.f,retard)*(1.f-smoothstep(88.f,295.f,retard))*
        smoothstep(0.f,.035f,age)*(1.f-smoothstep(.62f,1.f,age));
    const float phase=(retard-58.f)*.021f;
    return float4(sin(phase)*enveloppe, (.55f+.45f*cos(phase))*enveloppe,enveloppe,0);
#else
    if(retard>=368.f)return float4(0);
    const float3 profil=trainChoc(retard);
    const float enveloppe=smoothstep(0.f,.038f,age)*(1.f-smoothstep(.67f,1.f,age));
    // Liseré au sommet du relief, pas de rémanence entre deux crêtes.
#if defined(RICOCHEY_QA_ONDE_FRANCHE)
    return float4(clamp(profil.y*20.f,-1.f,1.f)*enveloppe,
        smoothstep(.13f,.87f,profil.x)*enveloppe,profil.x*enveloppe,0);
#else
    return float4(clamp(profil.y*13.f,-1.f,1.f)*enveloppe,
        profil.z*enveloppe,profil.x*enveloppe*.72f,0);
#endif
#endif
}
static float creteContact(float3 point,constant Reflet& environnement){
    return saturate(phaseImpact(point,environnement.onde).y+phaseImpact(point,environnement.ondeBis).y);
}
static float3 peauAuRepos(float3 point,constant Pose& p){
    // L'éclat et le recul lisent le même point de la paroi avant son
    // déplacement. Les arêtes des raccords ne deviennent pas des sources.
    if(p.taille.x<=5.f)point.x=p.centre.x-copysign(.5f*p.taille.x,p.centre.x);
    else if(p.taille.y<=5.f)point.y=p.centre.y-copysign(.5f*p.taille.y,p.centre.y);
    return point;
}
#if defined(RICOCHEY_QA_IMPACT_VIF_ON)
static float amorceChoc(float3 repos,constant Pose& p,float demiLargeur,float4 front){
    // Le WallBounce n'allume pas la lampe locale des portes. Ajouter le
    // tout premier reflet de la surface touchée, depuis le front existant.
    const float age=front.w-.001f;
    if(age<0.f||age>=.058f||p.taille.x>5.f)return 0.f;
    // Le plan de rebond historique de la sphère est en retrait du
    // maillage. Garder l’axe transversal et le Z réels du contact.
    const float limite=.92f*max(40.f,demiLargeur-40.f)+40.f;
    if(abs(abs(front.x)-limite)>.12f||repos.x*front.x<=0.f||abs(abs(repos.x)-demiLargeur)>7.f)return 0.f;
    const float2 d=repos.yz-front.yz;
    const float distance2=dot(d,d);
    if(distance2>2500.f)return 0.f;
    const float atten=1.f-smoothstep(.011f,.058f,age);
    const float coeur=1.f-smoothstep(7.f,15.f,sqrt(distance2));
    // Deux petites arêtes obliques, découpe adoucie en unités du monde.
    const float2 a=float2(d.x*.72f-d.y*.69f,d.y*.72f+d.x*.69f);
    const float rayon=1.f-smoothstep(10.f,42.f,sqrt(distance2));
    const float liseres=max(1.f-smoothstep(1.7f,4.7f,abs(a.x)),
                            .71f*(1.f-smoothstep(1.1f,3.8f,abs(a.y))));
    return atten*max(coeur,liseres*rayon*.86f);
}
#endif
static float traitFractal(float2 p,float longueur,float epaisseur){
    // Trait sur l'axe local +Y : capsule adoucie dans le plan du mur.
    p.y-=clamp(p.y,0.f,longueur);
    return 1.f-smoothstep(epaisseur,epaisseur+3.5f,length(p));
}
static float2 bifurquer(float2 p,float hauteur){
    p=float2(abs(p.x),p.y-hauteur);
    return float2(.9063078f*p.x-.4226183f*p.y,.4226183f*p.x+.9063078f*p.y);
}
static float arbreImpact(float3 point,float3 normale,float4 front){
    // Quatre familles de filaments autour du point de contact. Le champ
    // est ancré au mur : seule la bande d'onde le révèle au passage.
    float3 q=point-front.xyz;
    const bool cote=abs(normale.x)>abs(normale.y);
    float2 st=float2(cote?q.y:q.x,q.z);
    const float angle=atan2(st.x,st.y+1e-5f)+.21f;
    const float secteur=floor(angle*.636619772f+.5f)*1.570796327f-.21f;
    const float co=cos(secteur),si=sin(secteur);
    float2 r=float2(co*st.x-si*st.y,max(0.f,si*st.x+co*st.y));
    // Des cellules plus longues ensuite, sans zoom ni glissement du motif.
    const float cellule=floor(r.y/218.f);
    r.y-=cellule*218.f;
    r.x*=.88f+.12f*fract(cellule*.618033989f);
    const float tronc=traitFractal(r,205.f,4.7f);
    const float2 a=bifurquer(r,34.f);
    const float branche=traitFractal(a,112.f,4.f);
    const float2 b=bifurquer(a,47.f);
    const float rameau=traitFractal(b,69.f,2.7f);
    const float brindille=traitFractal(bifurquer(b,33.f),42.f,1.8f);
    return max(max(.64f*tronc,.85f*branche),max(rameau,.75f*brindille));
}
// Deux densités de gouttes fixées à la vitre. Une calotte sphérique aplatie
// donne une normale analytique et un liseré Fresnel, sans géométrie ni tirage par image.
static float3 eauCellule(int2 v,uint cote){
    uint h=(uint(v.x)*0x9e3779b9u)^(uint(v.y)*0x85ebca6bu)^cote;
    h=(h^(h>>16))*0x7feb352du;h=(h^(h>>15))*0x846ca68bu;h^=h>>16;
    return float3(h&1023u,(h>>10)&1023u,(h>>20)&1023u)/1023.f;
}
static float4 eauVitre(float2 yz,float echelle,float remplissage,uint cote){
    const float2 cellule=yz/echelle;
    const float2 dx=dfdx(cellule),dy=dfdy(cellule);
    const float taillePixel=max(length(dx),length(dy));
    const float3 a=eauCellule(int2(floor(cellule)),cote);
    const float rayon=mix(.046f,.138f,a.z);
    const float2 q=(fract(cellule)-mix(float2(.28f),float2(.72f),a.xy)) /
                   (rayon*float2(mix(1.05f,1.67f,a.y),mix(.76f,1.03f,a.x)));
    const float d=length(q);
    const float aa=clamp(taillePixel/rayon*.5f,.045f,.6f);
    const float masque=(1.f-smoothstep(1.f-aa,1.f+aa,d))*
        (1.f-smoothstep(rayon*.63f,rayon*1.52f,taillePixel))*step(a.z,remplissage);
    return float4(q,sqrt(max(.0f,1.f-dot(q,q))),masque);
}

inline float masqueProjection(float d,float aa){return 1.f-smoothstep(-aa,aa,d);}

// De l'encre excitée entre les joints du plancher FERRO : le décor
// conserve la perspective, l'occlusion et le relief de la vraie dalle.
inline float3 nuancierProjection(float2 xz,float4 mise,float demiLargeur,float distance,float couture){
    float2 uv=float2(xz.x/demiLargeur,(xz.y-mise.x)/465.f);
    const float aa=clamp(max(fwidth(uv.x),fwidth(uv.y)),.009f,.041f);
    if(abs(uv.y)>.48f||abs(uv.x+.33f)>.58f)return 0.f;
    const float age=mise.z;
    const float transmission=saturate(mise.y)*smoothstep(315.f,455.f,distance)*
        (1.f-smoothstep(1290.f,1700.f,distance))*(1.f-.53f*couture);
    if(mise.w<1.5f){
        const float etape=age;
        const float alpha=smoothstep(0.f,.22f,etape)*(1.f-smoothstep(2.18f,2.50f,etape));
        const float mobile=mix(-.57f,.07f,smoothstep(.04f,2.29f,etape));
        float angle=.42f+.18f*cos(etape*18.f);
        float2 bouche=uv-float2(mobile,0);
        const float boucheD=min(bouche.x,abs(bouche.x)*tan(angle)-abs(bouche.y));
        float corps=masqueProjection(max(length(bouche)-.113f,boucheD),aa);
        float3 rgb=corps*float3(1.05f,.64f,.068f);
        for(int i=0;i<3;i++){
            const float jeton=-.27f+.118f*i;
            const float a=1.f-smoothstep(jeton-.077f,jeton-.030f,mobile);
            rgb+=a*masqueProjection(length(uv-float2(jeton,0.f))-.031f,aa)*
                float3(.82f,.66f,.22f);
        }
        // Deux poursuivants en forme de sondes à ailettes, pas de sprites :
        // noyau ogival, échappement ouvert et lasers en diagonale.
        for(int i=0;i<2;i++){
            float2 q=uv-float2(mobile-.217f-i*.145f,(i==0?-.069f:.077f)+.024f*sin(age*7.f+i));
            float losange=abs(q.x)*1.13f+abs(q.y)*.87f-.060f;
            float encoche=max(abs(q.y)-.018f,q.x+.004f);
            float aile=abs(abs(q.y)-.053f)*1.55f+abs(q.x+.026f)-.032f;
            float garde=masqueProjection(min(max(losange,-encoche),aile),aa);
            rgb+=garde*(i==0?float3(.88f,.16f,.48f):float3(.10f,.70f,.84f));
        }
        return rgb*alpha*transmission;
    }
    // Une ligne se vide d'un coup de balai ; aucun carreau n'est projeté
    // en volume et aucune lumière nouvelle ne touche les ouvertures.
    const float t=age;
    const float front=mix(-.90f,.14f,smoothstep(.44f,2.24f,t));
    const float forme=smoothstep(-.86f,-.79f,uv.x)*(1.f-smoothstep(.04f,.11f,uv.x));
    const float sentier=smoothstep(front-.04f,front+.13f,uv.x);
    float3 rgb=0.f;
    for(int i=0;i<3;i++){
        const float y=(i-1)*.142f;
        const float onde=abs(uv.y-y)-.017f-.018f*sin(uv.x*21.f+i);
        const float s=masqueProjection(onde,aa);
        const float balai=exp(-19.f*abs(uv.x-front));
        rgb+=s*(sentier*float3(.14f,.38f,.64f)+balai*float3(.68f,.20f,.75f));
    }
    return rgb*forme*transmission*smoothstep(0.f,.26f,t)*(1.f-smoothstep(2.44f,2.8f,t));
}

// Petites gravures inventées sur le métal (5 x 5), pas un alphabet ou une police.
static constant uint alphabetParoi[8]={0x006f254eu,0x004b2b64u,0x01a38e2bu,0x0053d560u,
                                       0x006457c9u,0x01b4294du,0x008f254bu,0x01c2ab60u};
static uint melangerGravure(uint i){
    i^=i>>16u;i*=0x7feb352du;i^=i>>15u;
    return i^(i>>12u);
}
static float2 pluieGravee(float3 q,float3 normale,float4 horloge){
    const bool cote=abs(normale.x)>.7f;
    // Le temps translate les colonnes sur les parois, jamais au travers
    // du champ de vision. Sur le plafond, elles glissent vers le lointain.
    const float colonne=cote?q.z/38.f:q.x/38.f;
    const float rangee=cote?q.y/30.f:q.z/30.f;
    const float largeur=max(fwidth(colonne),fwidth(rangee));
    const float lisible=1.f-smoothstep(.095f,.27f,largeur);
    if(lisible<.001f)return 0.f;
    const uint id=melangerGravure(as_type<uint>(int(floor(colonne)))+(cote?(normale.x<0.f?73u:91u):211u));
    const float ligne=rangee-horloge.y*(2.3f+float(id&7u)*.23f);
    const float2 cellule=float2(fract(colonne),fract(ligne));
    const float2 grille=(cellule-float2(.18f,.12f))*float2(7.85f,6.6f);
    if(any(grille<0.f)||any(grille>=5.f))return 0.f;
    const uint2 point=uint2(grille);
    const uint index=melangerGravure(id^as_type<uint>(int(floor(ligne))));
    const uint empreinte=(alphabetParoi[index&7u]>>(point.x+5u*point.y))&1u;
    const float2 carre=abs(fract(grille)-.5f);
    const float plein=1.f-smoothstep(.26f,.49f,max(carre.x,carre.y));
    const float queue=fract((ligne+float((id>>8u)&15u))*0.1124f);
    const float train=smoothstep(.10f,.29f,queue)*(1.f-smoothstep(.81f,.99f,queue));
    const float battement=.95f+.05f*saturate(horloge.w)*cos(2.f*M_PI_F*horloge.z);
    const float trace=float(empreinte)*plein*train*lisible*horloge.x*battement;
    return float2(trace,trace*smoothstep(.73f,.90f,queue));
}

// Ciel spatial directionnel FERRO (création procédurale originale).
// Évalué uniquement depuis le rayon monde normalize(monde - oeil) :
// strictement invariant à la translation et fidèle en rotation angulaire.
static float3 cielSpatialFerro(float3 dir,float temps,bool confort,bool qualiteBasse){
    const float3 d=normalize(dir);
    const float3 soleil=normalize(float3(.46f,-.24f,.85f));
    const float3 centrePlanete=normalize(float3(-.52f,-.18f,.83f));
    // Fond profond : discret gradient de bande galactique sans voile uniforme.
    const float gal=abs(dot(d,normalize(float3(.31f,.89f,-.33f))));
    float3 col=float3(.008f,.013f,.024f)+float3(.018f,.028f,.052f)*exp(-gal*6.5f);
    // Champ d'étoiles directionnel stable (atténué près du soleil et des corps opaques).
    const float eblouis=pow(saturate(dot(d,soleil)),7.f);
    if(!qualiteBasse){
        const float3 cel=floor(d*190.f);
        const float h=fract(sin(dot(cel,float3(127.1f,311.7f,74.7f)))*43758.5453f);
        const float3 sous=fract(d*190.f)-.5f;
        const float etoile=smoothstep(.984f,.999f,h)*(1.f-smoothstep(.16f,.42f,length(sous)));
        col+=mix(float3(.68f,.82f,1.f),float3(1.f,.86f,.68f),fract(h*19.3f))*etoile*(.55f*(1.f-.85f*eblouis));
    }
    // Géante gazeuse en perspective angulaire vraie (sphère directionnelle).
    const float rayonAng=.285f;
    const float cosAng=dot(d,centrePlanete);
    const float3 axeNord=normalize(float3(.14f,.97f,.19f));
    const float3 axeEst=normalize(cross(axeNord,centrePlanete));
    const float3 axeUp=cross(centrePlanete,axeEst);
    const float2 proj=float2(dot(d,axeEst),dot(d,axeUp));
    const float r2=dot(proj,proj);
    const float sinR=sin(rayonAng);
    const bool surDisque=cosAng>0.f && r2<sinR*sinR;
    // Anneaux multiples dans un plan incliné propre au repère monde.
    const float3 normaleAnneau=normalize(float3(.22f,.91f,-.35f));
    const float denom=dot(d,normaleAnneau);
    float3 anneauCol=float3(0.f);
    float anneauAlpha=0.f;
    if(abs(denom)>.025f){
        const float tPlan=dot(centrePlanete*2.2f,normaleAnneau)/denom;
        if(tPlan>0.f){
            const float3 pAnneau=d*tPlan-centrePlanete*2.2f;
            const float rAnn=length(pAnneau);
            const float masque=smoothstep(.76f,.82f,rAnn)*(1.f-smoothstep(1.62f,1.72f,rAnn));
            if(masque>.005f){
                const float bandes=.52f+.34f*sin(rAnn*39.f)+.18f*cos(rAnn*87.f);
                const float division=1.f-.72f*exp(-pow((rAnn-1.26f)/.042f,2.f));
                // Ombre portée de la planète sur la branche arrière des anneaux.
                const float dOmbre=dot(pAnneau,soleil);
                const float ombrePlanete=dOmbre<0.f?smoothstep(.58f,.68f,length(pAnneau-soleil*dOmbre)):1.f;
                const bool devantPlanete=tPlan<2.2f;
                if(!surDisque||devantPlanete){
                    anneauAlpha=masque*division*(.38f+.34f*saturate(bandes));
                    anneauCol=mix(float3(.48f,.62f,.78f),float3(.92f,.73f,.52f),saturate(bandes))*
                              (.28f+.72f*ombrePlanete);
                }
            }
        }
    }
    if(surDisque){
        const float zDisque=sqrt(max(0.f,sinR*sinR-r2));
        const float3 nPlanete=normalize(proj.x*axeEst+proj.y*axeUp-zDisque*centrePlanete);
        const float lat=dot(nPlanete,axeNord);
        const float lon=atan2(dot(nPlanete,axeEst),dot(nPlanete,centrePlanete));
        const float derive=confort?0.f:temps*.008f;
        const float cisaillement=sin(lat*16.f+.45f*sin(lon*3.f+lat*7.f+derive));
        const float ceinture=smoothstep(-.6f,.7f,cisaillement);
        const float3 base=mix(float3(.26f,.36f,.48f),float3(.86f,.68f,.49f),ceinture);
        const float jour=smoothstep(-.18f,.62f,dot(nPlanete,soleil));
        const float limbe=pow(1.f-saturate(zDisque/sinR),3.2f);
        float3 planete=base*(.055f+.92f*jour)+float3(.44f,.66f,.92f)*limbe*(.22f+.58f*jour);
        col=mix(planete,anneauCol,anneauAlpha);
    }else{
        // Halo d'atmosphère discret autour du limbe planétaire.
        const float distLimbe=max(0.f,sqrt(max(0.f,r2))-sinR);
        const float haloPlanete=cosAng>0.f?exp(-distLimbe*18.f)*.24f:0.f;
        col+=float3(.32f,.52f,.78f)*haloPlanete;
        col=mix(col,anneauCol,anneauAlpha);
    }
    // Disque solaire sobre (sans strobe ni surexposition).
    const float cosSol=dot(d,soleil);
    const float disqueSol=smoothstep(.9991f,.9997f,cosSol);
    col+=float3(.98f,.78f,.54f)*(pow(saturate(cosSol),42.f)*.42f+disqueSol*1.45f);
    return col;
}

constant int matiereFixe [[function_constant(0)]];
#ifdef RICOCHEY_TRIP
// Matière disco : mosaïque de miroirs taillés, rotation lente inclinée,
// réflexion réelle du studio et des néons via titreRails.
static float3 mb_disco(float3 n, float3 V, float temps) {
    // Axe incliné fixe et rotation lente de la mosaïque sur la sphère.
    float3 axe = normalize(float3(0.55f, 0.75f, 0.38f));
    float angRot = temps * 0.18f;
    float ca = cos(angRot);
    float sa = sin(angRot);
    float3 nr = n * ca + cross(axe, n) * sa + axe * dot(axe, n) * (1.0f - ca);
    nr = normalize(nr);
    const float tau=6.2831853f;
    const float ligne=(asin(clamp(nr.y,-1.f,1.f))/tau+.25f)*28.f;
    const float bande=min(13.f,floor(ligne));
    const float latitude=((bande+.5f)/28.f-.25f)*tau;
    const float colonnes=max(4.f,floor(28.f*cos(latitude)+.5f));
    const float tour=atan2(nr.x,nr.z+.000001f)/tau+.5f;
    float2 cuv=float2(fract(tour+fract(.5f*bande)/colonnes)*colonnes,min(13.9999f,ligne));
    float2 cellule = floor(cuv);
    float2 loc = cuv - cellule;
    float bord = min(min(loc.x, 1.0f - loc.x), min(loc.y, 1.0f - loc.y));
    float joint = 1.0f - smoothstep(0.012f, 0.042f, bord);
    float biseau = smoothstep(0.05f, 0.09f, bord) * (1.0f - smoothstep(0.09f, 0.16f, bord));
    // Variation stable par carreau, sans bruit ni flash.
    float h1 = cellule.x * 0.317f + cellule.y * 0.173f;
    h1 = h1 - floor(h1);
    float h2 = cellule.x * 0.211f - cellule.y * 0.347f;
    h2 = h2 - floor(h2);
    float teinteLente = 0.92f + 0.08f * sin(temps * 0.15f + h1 * 6.28318f);
    // Revenir du repère de la mosaïque au monde après quantification.
    const float longitude=((cellule.x+.5f-fract(.5f*bande))/colonnes-.5f)*tau;
    const float3 facette=float3(sin(longitude)*cos(latitude),sin(latitude),cos(longitude)*cos(latitude));
    const float3 fixee=facette*ca-cross(axe,facette)*sa+axe*dot(axe,facette)*(1.f-ca);
    const float3 nEff=normalize(mix(fixee,n,.035f+.55f*biseau));
    float3 refl = reflect(-V, nEff);
    // Environnement néon et spots colorés du studio, reflet réel.
    float3 monde = titreRails(float3(0.02f, 0.13f, 0.01f) + n * 0.48f, refl, temps);
    float3 spot1 = normalize(float3(-0.72f, -0.88f, -0.21f));
    float3 spot2 = normalize(float3(0.84f, 0.03f, 0.46f));
    float3 spot3 = normalize(float3(-0.61f, -0.58f, 0.78f));
    float k1 = saturate(dot(refl, spot1));
    float k2 = saturate(dot(refl, spot2));
    float k3 = saturate(dot(refl, spot3));
    float3 spots = float3(0.72f, 0.91f, 1.0f) * (pow(k1, 18.0f) * 1.4f + pow(k1, 4.0f) * 0.12f);
    spots += float3(1.0f, 0.12f, 0.032f) * (pow(k2, 42.0f) * 2.6f + pow(k2, 5.0f) * 0.14f);
    spots += float3(0.06f, 0.5f, 1.0f) * (pow(k3, 24.0f) * 2.0f + pow(k3, 3.0f) * 0.12f);
    float ndv = saturate(dot(n, V));
    float fres = pow(1.0f - ndv, 3.0f);
    float3 teinte = mix(float3(0.82f, 0.9f, 1.0f), float3(1.0f, 0.72f, 0.5f), h2);
    teinte = mix(teinte, float3(0.55f, 0.85f, 1.0f), saturate(h1 - 0.65f) * 1.6f);
    float3 miroir = monde * (0.65f + 0.55f * h1) * teinteLente;
    const float3 piste=.53f+.47f*cos(float3(0.f,2.1f,4.2f)+6.28318f*h1+temps*.32f);
    miroir+=piste*(.034f+.24f*h2)*(.48f+.52f*ndv);
    miroir += spots * (0.75f + 0.45f * h1);
    miroir += teinte * (0.045f + 0.06f * h2) * (0.35f + 0.65f * saturate(refl.z * 0.5f + 0.5f));
    // Joints métalliques sombres, biseautés et toujours lisibles.
    float3 jointCol = float3(0.018f, 0.02f, 0.028f) * (0.45f + 0.85f * pow(k1, 8.0f));
    jointCol += float3(0.55f, 0.68f, 0.85f) * biseau * 0.35f;
    float3 res = mix(miroir, jointCol, joint);
    res += float3(0.85f, 0.93f, 1.0f) * biseau * (0.10f + 0.40f * pow(k1, 6.0f)) * (1.0f - joint);
    res += float3(0.35f, 0.55f, 0.85f) * fres * (0.22f + 0.5f * h1);
    return res;
}
// Feu volumétrique : marche radiale dans l'enveloppe, arrêt à la sphère,
// langues séparées, cœur bleu et or, temps fourni figé en mode Confort.
static float4 mb_fournaise(float3 d, float3 v, float t) {
    float r2 = dot(d, d);
    if (r2 > 2.56f || r2 < .33f) { return float4(0.0f, 0.0f, 0.0f, 0.0f); }
    float r = sqrt(r2);
    float zDeb = -sqrt(max(0.000001f, 2.56f - r2));
    float zFin = r < 1.0f ? -sqrt(max(0.000001f, 1.0f - r2)) : sqrt(max(0.000001f, 2.56f - r2));
    float pas = (zFin - zDeb) / 7.0f;
    float3 acc = float3(0.0f, 0.0f, 0.0f);
    float alpha = 0.0f;
    for (int i = 0; i < 7; i++) {
        float z = zDeb + (float(i) + 0.5f) * pas;
        float3 q = d - v * z;
        float rho = length(q);
        // Haut vers y négatif : advection vers le haut et langues plus hautes.
        float haut = 0.5f - q.y * 0.38f;
        float enveloppe = (1.0f - smoothstep(1.28f, 1.58f, rho)) * smoothstep(0.92f, 1.05f, rho);
        // L'advection étire le champ vers le haut et le vrille près de la surface.
        float2 uvA = float2(q.x * 3.8f + q.z * 1.9f+.39f*sin(q.y*4.2f+t*3.1f+q.z), q.y * 1.25f + q.z * 0.8f + t * 1.65f);
        float2 uvB = float2(q.z * 2.9f - q.y * 1.1f + t * 0.55f, q.x * 2.6f + q.y * 1.4f - t * 0.35f);
        float n1 = tripNuage(uvA);
        float n2 = tripNuage(uvB + n1 * 0.65f);
        float champ = n1 * 0.70f + n2 * 0.30f;
        float hauteur=1.09f+.58f*haut*haut+.13f*(n2-.5f);
        enveloppe*=1.f-smoothstep(hauteur-.14f,hauteur+.07f,rho);
        float seuil = 0.49f - 0.07f * haut + 0.10f * (1.0f - enveloppe);
        float densite = smoothstep(seuil, seuil + 0.135f, champ) * enveloppe;
        densite *= 0.55f + 0.45f * (1.f-smoothstep(1.05f, 1.45f, rho));
        float coeur = (1.f-smoothstep(1.12f, 1.38f, rho)) * smoothstep(0.62f, 0.85f, n2);
        float langue = smoothstep(1.08f, 1.34f, rho) * smoothstep(0.45f, 0.72f, n1);
        float3 colCoeur = mix(float3(0.25f, 0.55f, 1.35f), float3(1.45f, 0.85f, 0.18f), smoothstep(0.45f, 0.8f, n1));
        float3 colLangue = mix(float3(1.28f, 0.022f, 0.004f), float3(1.34f, 0.19f, 0.009f), smoothstep(0.4f, 0.75f, n2));
        colLangue = mix(colLangue, float3(1.5f, 0.75f, 0.12f), smoothstep(0.7f, 0.92f, n1));
        float3 col = mix(colLangue, colCoeur, (1.f-langue)*(.13f+coeur*.87f));
        col = mix(col, float3(0.15f, 0.3f, 0.95f), coeur * smoothstep(0.8f, 0.95f, n2) * 0.55f);
        float poids = (1.f-exp(-4.3f*pas*densite)) * (1.0f - alpha) * smoothstep(.72f,.98f,r);
        acc += col * poids;
        alpha += poids;
        if(alpha>.975f)break;
    }
    if (alpha <= 0.0001f) { return float4(0.0f, 0.0f, 0.0f, 0.0f); }
    float maxComp = max(max(acc.r, acc.g), acc.b);
    float facteur = min(1.0f, 1.6f * alpha / max(maxComp, 0.0001f));
    return float4(acc * facteur*.78f, alpha);
}

// Couronne en coordonnées de la bille. L'enveloppe ne sert qu'à borner
// les fragments, les anneaux ont chacun leur plan et passent derrière elle.
static half4 mb_couronne(float3 pointMonde,float3 oeil,constant Pose& p,float t){
    const float3 q=(pointMonde-p.centre.xyz)*(3.24f/p.taille.x);
    const float3 v=normalize(oeil-pointMonde);
    if(dot(q,v)<=0.f)discard_fragment();
    const float3 d=q-dot(q,v)*v;
    const float r=length(d);
    const float4 a=p.ouvertures[0].cadre, b=p.ouvertures[0].rotation;
    const float4 h=p.ouvertures[1].cadre, j=p.ouvertures[1].rotation;
    const float flamme=a.w, turbo=b.z;
    const float3 axe=normalize(float3(.47f*sin(t*1.35f),.86f,.52f+.22f*cos(t*1.35f)));
    const float denom=dot(axe,v);
    const float plan=-dot(axe,d)/(denom<0.f?min(-.045f,denom):max(.045f,denom));
    const float3 localAnneau=d+plan*v;
    const float s=length(localAnneau);
    const float phase=atan2(localAnneau.z,localAnneau.x+.0001f)+t*2.7f;
    const float visible=smoothstep(.045f,.14f,abs(denom))*
        (r>=1.f?1.f:step(sqrt(max(0.f,1.f-r*r)),plan));
    const float orbite=max(max(h.z,h.w),max(max(a.x,b.y),max(h.y,j.z)));
    const float fil=exp(-38.f*abs(s-1.28f))+.33f*exp(-19.f*abs(s-1.37f));
    const float perle=exp(-41.f*abs(s-1.28f))*pow(saturate(.5f+.5f*cos(phase*3.f)),22.f);
    const float anneau=visible*orbite*(fil*(.33f+.18f*cos(phase))+.95f*perle);
    const float silhouette=smoothstep(.93f,1.01f,r)*(1.f-smoothstep(1.43f,1.59f,r));
    const float arc=atan2(d.y,d.x+.0001f);
    float4 feu=float4(0.f);
    if(flamme>.001f)feu=mb_fournaise(d,v,t)*flamme;
    const float turbine=turbo*silhouette*exp(-9.f*abs(r-1.14f))*(.52f+.48f*cos(arc*6.f-t*9.f));
    const float3 rubis=mix(float3(1.f,.23f,.025f),float3(1.f,.83f,.21f),saturate((1.25f-r)*4.5f));
    const float3 argent=mix(float3(.07f,.88f,1.f),float3(1.f,.53f,.12f),h.z);
    const float3 irise=.58f+.42f*cos(phase+float3(0,2.1f,4.2f));
    const float3 lueur=mix(argent,irise,j.z);
    const float halo=exp(-11.f*abs(r-1.f))*silhouette*p.teinte.x;
    const float3 lumiere=anneau*lueur+feu.rgb+float3(.15f,.79f,1.f)*turbine+mix(lueur,rubis,flamme)*(.42f*halo);
    const float4 satellites=mb_satellites(d,v,t,a,b,h,j);
    const float alpha=satellites.a+(1.f-satellites.a)*saturate(anneau+feu.a+.56f*turbine+.2f*halo);
    if(alpha<.006f)discard_fragment();
    return half4(half3(satellites.rgb+(1.f-satellites.a)*lumiere),half(alpha));
}
#endif
#ifdef RICOCHEY_TRIP
static float3 mb_tourne(float3 p, float a1, float a2){
  float c1 = cos(a1);
  float s1 = sin(a1);
  float x = c1 * p.x + s1 * p.z;
  float z = -s1 * p.x + c1 * p.z;
  float c2 = cos(a2);
  float s2 = sin(a2);
  float y = c2 * p.y - s2 * z;
  z = s2 * p.y + c2 * z;
  return float3(x, y, z);
}
static float mb_fres(float3 n, float3 v){
  float f = pow(1.0f - saturate(dot(n, v)), 3.0f);
  return f * 0.85f + 0.15f;
}
static float mb_spec(float3 n, float3 v, float3 l, float pwr, float str){
  float3 h = normalize(v + l);
  return pow(saturate(dot(n, h)), pwr) * str;
}
static float3 mb_arc(float t){
  return float3(0.5f + 0.5f * cos(6.28318f * (t + float3(0.0f, 0.66667f, 0.33333f))));
}
static float mb_fil(float x, float w){
  return smoothstep(0.5f - w, 0.5f, abs(fract(x) - 0.5f));
}
static float mb_grille(float2 p, float w){
  return max(mb_fil(p.x, w), mb_fil(p.y, w));
}
static float3 mb_pert(float3 n, float3 t, float3 b, float2 s, float a){
  float3 p = n + (t * s.x + b * s.y) * a;
  return normalize(p);
}
static float3 mb_bille(float3 chrome, float3 n, float3 V, float temps, float4 a, float4 b, float4 c, float4 d){
  float total = a.x + a.y + a.z + a.w + b.x + b.y + b.z + b.w + c.x + c.y + c.z + c.w + d.x + d.y + d.z + d.w;
  if(total < 0.001f){ return chrome; }
  float3 pr = mb_tourne(n, temps * 0.35f, temps * 0.17f);
  float3 pr2 = mb_tourne(n, -temps * 0.22f + 1.7f, temps * 0.11f);
  float ang = atan2(pr.x, pr.z);
  float ndv = saturate(dot(n, V));
  float rim = pow(1.0f - ndv, 2.0f);
  float3 L1 = normalize(float3(-0.55f, -0.75f, -0.65f));
  float3 L2 = normalize(float3(0.80f, -0.25f, -0.55f));
  float2 uv1 = pr.xy * 3.1f + pr.z * 1.7f;
  float2 uv2 = pr.xz * 3.4f + pr.y * 1.9f;
  float f1 = tripNuage(uv1 * 0.7f + float2(temps * 0.12f, -temps * 0.07f));
  float f2 = tripNuage(pr2.xz * 1.4f + float2(-temps * 0.09f, temps * 0.15f));
  float3 up = abs(n.y) < 0.85f ? float3(0.0f, 1.0f, 0.0f) : float3(1.0f, 0.0f, 0.0f);
  float3 T = normalize(cross(up, n));
  float3 B = cross(n, T);
  float bx = sin(pr.x * 9.0f + f1 * 4.0f) * 0.6f + sin(pr.z * 11.0f - f2 * 3.0f) * 0.4f;
  float by = cos(pr.y * 10.0f + f2 * 4.0f) * 0.6f + sin(pr.x * 8.0f + f1 * 3.0f) * 0.4f;
  float3 pn = mb_pert(n, T, B, float2(bx, by), 0.13f * saturate(0.25f + total * 0.75f));
  float fres = mb_fres(pn, V);
  float specA = mb_spec(pn, V, L1, 42.0f, 1.0f);
  float specB = mb_spec(pn, V, L2, 90.0f, 1.0f);
  float specFine = mb_spec(pn, V, L1, 180.0f, 1.0f);
  float specLarge = mb_spec(pn, V, L1, 14.0f, 1.0f);
  // Verre, émeraude, trichroïsme et lave.
  float3 base = chrome * (1.0f - 0.075f * saturate(total));
  float3 add = float3(0.0f);
  float lobe = pow(0.5f + 0.5f * cos(3.0f * ang + temps * 0.4f), 2.0f);
  float3 triCol = mb_arc(lobe * 0.33f + 0.08f);
  base = mix(base, chrome * float3(0.55f, 0.95f, 1.15f), a.x * 0.28f);
  add += float3(0.55f, 0.95f, 1.20f) * (specLarge * 1.1f + specA * 0.5f + fres * 0.30f) * a.x;
  add += float3(0.85f, 1.10f, 1.30f) * specFine * 0.8f * fres * a.x;
  base = mix(base, chrome * float3(0.65f, 1.10f, 0.75f), a.y * 0.24f);
  add += float3(0.45f, 1.10f, 0.65f) * (specFine * 1.4f + specA * 0.4f + fres * 0.15f) * a.y;
  add += float3(0.30f, 0.90f, 0.55f) * smoothstep(0.55f, 0.85f, f2) * specLarge * a.y;
  base = mix(base, triCol * (0.55f + 0.45f * chrome), a.z * lobe * 0.38f);
  add += triCol * (specA * 0.8f + fres * 0.22f + f1 * 0.10f) * a.z * (0.35f + 0.65f * lobe);
  float lave = tripNuage(uv1 * 1.4f + float2(temps * 0.28f, -temps * 0.18f));
  float lave2 = tripNuage(uv2 * 1.6f + float2(-temps * 0.22f, temps * 0.24f));
  float magma = smoothstep(0.38f, 0.78f, lave * 0.65f + f2 * 0.35f);
  float veine = pow(saturate(1.0f - abs(2.0f * lave - 1.0f)), 3.0f) * smoothstep(0.35f, 0.6f, f1);
  float bulle = mb_grille(uv1 * 2.2f + float2(temps * 0.15f, 0.0f), 0.08f) * smoothstep(0.45f, 0.70f, lave2);
  float3 feuCol = mix(float3(0.55f, 0.03f, 0.0f), float3(1.35f, 0.28f, 0.02f), magma);
  feuCol = mix(feuCol, float3(1.60f, 0.85f, 0.18f), smoothstep(0.65f, 0.92f, lave * 0.6f + lave2 * 0.4f));
  feuCol = mix(feuCol, float3(2.20f, 1.60f, 0.55f), veine * 0.55f);
  feuCol = float3(min(feuCol.r, 1.70f + 0.50f * veine), feuCol.g, feuCol.b);
  base = mix(base, 0.62f * base + float3(0.055f, 0.008f, 0.004f) + feuCol * (0.25f * magma + 0.14f * veine), a.w);
  add += feuCol * (fres * 0.45f + specLarge * 0.30f + veine * 0.50f + bulle * 0.40f) * a.w;
  add += float3(1.00f, 0.45f, 0.08f) * bulle * a.w * 0.60f;
  // Filet, ralenti, turbo et inversion.
  float net = mb_grille(uv1 * 1.8f, 0.12f) * 0.6f + mb_grille(uv2 * 1.8f, 0.12f) * 0.4f;
  base = mix(base, chrome * float3(0.45f, 0.42f, 0.38f) * (1.0f - 0.35f * net), b.x * 0.38f);
  add += float3(1.10f, 0.85f, 0.45f) * net * (0.35f + specA * 0.7f) * b.x;
  add += float3(0.90f, 0.70f, 0.35f) * specFine * 0.5f * b.x;
  base = mix(base, chrome * float3(0.75f, 0.88f, 1.05f) * (0.82f + 0.18f * f1), b.y * 0.34f);
  add += float3(0.70f, 0.88f, 1.10f) * (specLarge * 0.7f + fres * 0.35f) * b.y;
  add += float3(0.40f, 0.60f, 0.80f) * f1 * 0.14f * b.y;
  float stree = pow(0.5f + 0.5f * cos(pr.y * 18.0f + temps * 5.0f + pr.x * 3.0f), 3.0f);
  base = mix(base, chrome * float3(1.10f, 0.45f, 0.12f), b.z * stree * 0.42f);
  add += float3(1.50f, 0.55f, 0.12f) * stree * (0.35f + specA * 0.9f) * b.z;
  add += float3(0.80f, 0.30f, 0.08f) * specFine * 0.6f * b.z;
  float eclair = exp(-19.0f * abs(pr.y - 0.24f * sin(ang * 5.0f + temps)));
  base = mix(base, 0.55f * base + float3(0.21f, 0.028f, 0.36f) * (0.20f + 0.80f * (1.0f - saturate(base))), b.w * 0.45f);
  add += float3(0.88f, 0.12f, 1.45f) * b.w * (eclair * 0.55f + rim * 0.35f + specA * 0.35f);
  // Résine, champ magnétique, armure et gravité.
  float colle = tripNuage(uv2 * 1.1f + float2(temps * 0.05f, 0.0f));
  base = mix(base, mix(float3(0.45f, 0.22f, 0.05f), float3(0.85f, 0.55f, 0.15f), colle) * (0.65f + 0.35f * chrome), c.x * 0.42f);
  add += float3(0.90f, 0.55f, 0.15f) * (specLarge * 0.8f + fres * 0.28f + specFine * 0.3f) * c.x;
  float pole = pr.y * 0.5f + 0.5f;
  float3 magCol = mix(float3(0.90f, 0.12f, 0.12f), float3(0.15f, 0.35f, 0.95f), pole);
  float anneaux = pow(0.5f + 0.5f * cos(pr.y * 22.0f - temps * 1.2f), 3.0f);
  base = mix(base, magCol * (0.55f + 0.45f * chrome), c.y * 0.30f * (0.4f + 0.6f * anneaux));
  add += magCol * (anneaux * 0.6f + specB * 0.8f + fres * 0.18f) * c.y;
  float2 puv = float2(ang * 1.59155f, pr.y * 3.25f);
  puv.x += fract(floor(puv.y) * 0.5f);
  float joint = max(mb_fil(puv.x, 0.06f), mb_fil(puv.y, 0.06f));
  float2 dj = abs(fract(puv + 0.5f) - 0.5f);
  float biseau = exp(-16.0f * abs(min(dj.x, dj.y) - 0.08f));
  float plaque = 0.5f + 0.5f * tripNuage(floor(puv) * 0.37f);
  base = mix(base, chrome * float3(1.05f, 0.72f, 0.52f) * (0.82f + 0.18f * plaque), c.z * 0.38f);
  base *= 1.0f - 0.42f * joint * c.z;
  float3 jointCol = mix(float3(1.38f, 0.37f, 0.028f), feuCol, a.w * magma * 0.75f);
  add += jointCol * joint * (0.22f + specA * 0.54f) * c.z;
  add += float3(0.90f, 0.97f, 1.05f) * specA * (0.35f + 0.65f * plaque) * c.z * 0.7f;
  add += float3(1.20f, 0.80f, 0.55f) * biseau * (0.085f + specFine * 0.45f) * c.z;
  add += feuCol * (1.0f - joint) * a.w * magma * c.z * 0.30f;
  float grav = pow(0.5f + 0.5f * cos(pr.y * 14.0f - temps * 0.8f), 2.0f);
  base = mix(base, chrome * float3(0.45f, 0.28f, 0.60f) * (0.75f + 0.25f * f1), c.w * 0.36f);
  add += float3(0.55f, 0.25f, 0.75f) * (grav * 0.35f + specLarge * 0.45f + fres * 0.22f) * c.w;
  // Coton, miroirs, diffraction et gouttes.
  base = mix(base, float3(0.82f, 0.82f, 0.84f) * (0.75f + 0.25f * f2), d.x * (0.30f + 0.40f * f2));
  add += float3(0.55f, 0.55f, 0.58f) * fres * 0.30f * d.x;
  add += float3(0.90f, 0.90f, 0.92f) * specLarge * 0.35f * d.x;
  if(d.y>.001f)base = mix(base, .71f*mb_disco(n,V,temps), d.y);
  float arcT = pr.y * 0.5f + 0.5f + ang * 0.08f + temps * 0.03f;
  float3 arcCol = mb_arc(arcT);
  base = mix(base, arcCol * (0.55f + 0.45f * chrome), d.z * (0.25f + 0.40f * fres));
  add += arcCol * (fres * 0.55f + specA * 0.45f) * d.z;
  float2 shardUV = float2(pr.x * 5.0f, pr.y * 3.0f - temps * 1.8f);
  float shardCell = tripNuage(floor(shardUV) * 0.41f);
  float goutte = smoothstep(0.85f, 0.95f, tripNuage(shardUV * float2(1.0f, 0.35f)));
  base = mix(base, float3(0.70f, 0.90f, 1.10f) * (0.60f + 0.40f * chrome), d.w * goutte * 0.35f);
  add += float3(1.20f, 1.40f, 1.70f) * goutte * (0.50f + specB * 1.1f) * d.w;
  add += float3(1.00f, 1.20f, 1.50f) * mb_fil(shardUV.x, 0.04f) * step(0.75f, shardCell) * 0.55f * d.w;
  float comp = 1.0f / (1.0f + 0.30f * max(0.0f, total - 1.0f));
  float3 res = base + add * comp * 0.72f;
  res += chrome * rim * (0.10f * min(total, 1.0f));
  float mmax = max(max(res.r, res.g), res.b);
  res *= 1.0f / (1.0f + max(0.0f, mmax - 3.5f) * 0.16f);
  return res;
}
// Finition commune bille et cadre : gravure taillée dans un champ de distance, puis acier noirci (malus) ou irisé (bonus).
// distance signée à la gravure, négative dans le creux. forme = pouvoir, choix = sculpture (angle, pas, profil).
static float mb_trace(float2 p,float forme,float choix){
    const float a=choix*.19635f,co=cos(a),si=sin(a);
    const float f=1.5f+.3f*fmod(choix,3.f);
    const float2 q=float2(co*p.x-si*p.y,si*p.x+co*p.y)*f;
    const float2 c=fract(q)-.5f;
    const float2 m=(fract(q*.125f+.5f)-.5f)*8.f;  // médaillon : un centre par bille, un tous les cinq montants
    const float R=length(m),ang=atan2(m.y,m.x+.0000001f)*.15915494f+.5f;
    const float2 ha=(fract(q*float2(1.f,.57735f))-.5f)*float2(1.f,1.7320508f);
    const float2 hb=(fract(q*float2(1.f,.57735f)-.5f)-.5f)*float2(1.f,1.7320508f);
    const float2 hx=dot(ha,ha)<dot(hb,hb)?ha:hb;
    float d=0.f;
    if(forme<.5f) d=abs(fract(R*.5f)-.5f)*2.f-.15f;  // Géante : anneaux larges
    else if(forme<1.5f) d=length(c)-.17f;  // Minuscule : semis de cupules
    else if(forme<2.5f) d=min(abs(fract(q.x)-.5f),min(abs(fract(.5f*q.x+.866f*q.y)-.5f),abs(fract(.866f*q.y-.5f*q.x)-.5f)))-.07f; // Triple : trame triangulaire
    else if(forme<3.5f) d=(abs(fract(q.y+.9f*abs(c.x))-.5f)-.11f)*.74f;  // Feu : chevrons montants
    else if(forme<4.5f) d=min(abs(fract(q.x+q.y)-.5f),abs(fract(q.x-q.y)-.5f))*.7071f-.06f;  // Filet : maille losange
    else if(forme<5.5f) d=(abs(fract(R*.7f+ang*3.f)-.5f)-.1f)*1.43f;  // Ralenti : spirale à trois filets
    else if(forme<6.5f) d=max(abs(fract(q.y+.4f*q.x)-.5f)*.93f-.08f,abs(fract(q.x*.5f)-.5f)*2.f-.62f); // Turbo : traits de vitesse
    else if(forme<7.5f) d=abs(fract(max(abs(m.x),abs(m.y))*.7f)-.5f)*1.43f-.1f;  // Envers : pyramide inversée en gradins
    else if(forme<8.5f) d=abs(max(dot(abs(hx),float2(.5f,.8660254f)),abs(hx.x))-.5f)-.06f;  // Colle : alvéoles
    else if(forme<9.5f) d=min(max(abs(fract(ang*12.f)-.5f)*.5236f*R-.07f,.55f-R),abs(R-.3f)-.07f);    // Attire : rayons vers un noyau
    else if(forme<10.5f) d=abs(length(fract(q*.5f)-.5f)*2.f-.66f)-.12f;  // GrosseBoule : grands cercles
    else if(forme<11.5f) d=(abs(fract(q.y+.22f*cos(q.x*3.1415927f))-.5f)-.1f)*.85f;  // Gravité : ondes lourdes
    else if(forme<12.5f) d=abs(length(float2(c.x,fract(q.y)))-.5f)-.07f;  // Coton : écailles arrondies
    else if(forme<13.5f) d=.43f-max(abs(fract((q.x+q.y)*.7071f)-.5f),abs(fract((q.x-q.y)*.7071f)-.5f)); // Disco : facettes en pointe de diamant
    else if(forme<14.5f) d=(abs(fract(length(float2(c.x,fract(q.y*.5f)*2.f-.2f))*3.f)-.5f)-.12f)*.333f; // Arc-en-ciel : arcs emboîtés
    else d=length(float2(c.x,max(abs(fract(q.y*.5f+.5f*floor(q.x))-.5f)*2.f-.45f,0.f)))-.13f;  // Pluie : gouttes en quinconce
    return d/f;
}
static float3 mb_armure(float3 chrome,float3 n,float3 V,float2 uv,float4 motif,float t,bool rail){
    const float force=saturate(motif.w)*(rail?1.f:(motif.z<0.f?.96f:.76f));
    if(force<.002f) return chrome;
    const float forme=floor(clamp(motif.x,0.f,15.f)+.5f),choix=floor(clamp(motif.y,0.f,15.f)+.5f);
    const bool malus=motif.z<0.f;
    // Cadre : liseré turquoise central épargné. Bille : gravure éteinte avant le limbe.
    const float zone=rail?smoothstep(.28f,.5f,abs(uv.y)):1.f-smoothstep(.82f,.97f,length(uv));
    const float2 p=rail?uv*float2(.7f,.35f):uv*1.48f;
    // Pente du champ par différences finies, sans dérivée GPU.
    const float e=.01f,d0=mb_trace(p,forme,choix);
    float2 g=float2(mb_trace(p+float2(e,0.f),forme,choix)-d0,mb_trace(p+float2(0.f,e),forme,choix)-d0);
    g/=max(length(g),.000001f);
    const float along=dot(p,float2(-g.y,g.x));
    const float croc=malus?abs(fract(along*9.f)-.5f)*2.f:0.f;
    const float bev=.022f+.007f*floor(choix*.25f);
    const float dd=d0-croc*.026f*force;
    // Profondeur 0 sur l'arête, 1 au fond : flanc en S, fond plat, dièdre net en haut et en bas.
    const float u=saturate(-dd/bev),h=u*u*(3.f-2.f*u);
    const float k=zone*force;
    const float3 n2=normalize(n-float3(g,0.f)*(3.4f*u*(1.f-u)*k));
    const float arete=k/(1.f+dd*dd/(bev*bev*.03f));
    const float creux=k/(1.f+(dd+bev)*(dd+bev)/(bev*bev*.05f));
    // Ombrage en épaisseur : le miroir d'origine est seulement repondéré par la nouvelle normale.
    const float3 L=normalize(V+float3(-.5f,-.65f,0.f));
    const float sp=pow(saturate(dot(reflect(-V,n2),L)),48.f);
    const float lam=clamp(saturate(dot(n2,L))/max(saturate(dot(n,L)),.2f),.78f,1.2f);
    float3 acier=chrome*(lam*(1.f-.15f*h*k)*(1.f-.2f*creux))+chrome*arete*.22f;
    if(malus){
  // Acier noirci, toujours miroir : reflet baissé et refroidi, sans voile.
        acier*=1.f-force*(.1f+.12f*zone)*float3(1.f,1.04f,.9f);
  // Obsidienne au fond : noir vitreux qui garde un reflet net.
        const float fond=smoothstep(.6f,1.f,u)*k;
        acier=mix(acier,acier*float3(.45f,.4f,.55f)+float3(.45f,.42f,.65f)*sp*.5f,fond);
  // Braises dessinées dans les creux : grains réguliers, souffle lent et doux.
        const float grain=1.f-smoothstep(.12f,.36f,abs(fract(along*5.f)-.5f));
        const float souffle=.78f+.22f*sin(t*.9f+floor(along*5.f)*2.4f+forme);
        acier+=float3(1.f,.26f,.04f)*grain*fond*souffle*.3f;
  // Crocs d'acier chaud : pointes portées au rouge sur l'arête.
        acier+=float3(.95f,.36f,.09f)*arete*croc*croc*.42f+float3(.9f,.55f,.3f)*sp*arete*.3f;
    }else{
  // Métal poli irisé : film mince qui suit la pente.
        const float film=dot(n2,V)*1.8f+h*.5f+forme*.13f+choix*.07f;
        const float3 iris=.5f+.5f*cos(6.2831853f*(film+float3(0.f,.33f,.67f)));
        acier*=1.f+(iris-.5f)*(.34f*k+.08f*force);
  // Arêtes alternées or et argent, filet d'argent incrusté au fond.
        const float3 dore=float3(1.f,.7f,.3f),argent=float3(.82f,.88f,1.f);
        const float3 bord=mix(dore,argent,smoothstep(.35f,.65f,abs(fract(along*1.5f)-.5f)*2.f));
        acier+=bord*arete*(.2f+.45f*sp);
        const float incruste=smoothstep(.85f,1.f,u)*k;
        acier=mix(acier,chrome*argent*1.05f+argent*sp*.4f,incruste*.45f);
    }
    // Deux entailles thermiques, bord d’acier et fond incandescent pour les malus.
    if(malus&&!rail){
        const float2 q=float2(abs(uv.x),uv.y);
        const float biais=q.y+.32f*q.x-.02f;
        const float oeil=(1.f-smoothstep(.08f,.12f,abs(biais)))*smoothstep(.05f,.24f,q.x)*(1.f-smoothstep(.52f,.70f,q.x));
        const float fente=titreTrait(biais,.022f)*oeil;
        acier=mix(acier,acier*float3(.28f,.18f,.22f),oeil*k)+float3(1.46f,.165f,.016f)*fente*k;
    }
    return max(acier,float3(0.f,0.f,0.f));
}

// Fibre centrale de la raquette : coeur turquoise continu, matière animée sur les épaules.
static float3 mb_fibre(float3 source, float4 motif, float u, float y, float t) {
    if (motif.w <= 0.001f) return source;
    float k = clamp(motif.w, 0.0f, 1.0f);
    float idf = clamp(motif.x, 0.0f, 15.0f);
    int id = int(idf + 0.5f);
    float ay = abs(y);
    float coeur = 1.0f - smoothstep(0.25f, 0.85f, ay); // 1 au centre, 0 aux bords
    float epaule = smoothstep(0.14f, .8f, ay);
    float s = u * 22.0f + motif.y * 1.7f; // phase le long du profilé
    float p1 = 0.5f + 0.5f * sin(s + t * 2.0f);
    float p2 = 0.5f + 0.5f * sin(s * 2.3f - t * 1.4f + y * 2.0f);
    float p3 = 0.5f + 0.5f * sin(s * 0.6f + t * 0.9f - y * 3.0f);
    float3 c = source;
    float3 feu = float3(1.1f, 0.32f, 0.05f);
    float3 orc = float3(1.05f, 0.55f, 0.10f);
    float3 froid = float3(0.10f, 0.65f, 0.95f);
    float3 chaud = float3(1.10f, 0.45f, 0.08f);
    float3 violet = float3(0.55f, 0.25f, 0.95f);
    float3 rose = float3(1.05f, 0.30f, 0.55f);
    float3 vert = float3(0.25f, 1.0f, 0.45f);
    if (id == 0) c = mix(source, float3(0.75f, 0.95f, 1.05f), p1); // Géante : large et lumineuse
    else if (id == 1) c = mix(source, froid, 0.55f + 0.35f * p2); // Minuscule : fine et bleue
    else if (id == 2) c = mix(source, float3(0.2f, 0.9f, 1.1f), step(0.35f, fract(s * 0.5f))); // Triple : triple bande
    else if (id == 3) c = mix(feu, orc, p1 * p2) * (0.85f + 0.3f * p3); // Feu : front fluide
    else if (id == 4) c = mix(source, float3(0.95f, 0.95f, 1.1f), 0.45f + 0.4f * p2); // Filet : grille claire
    else if (id == 5) c = mix(source, froid, 0.5f + 0.3f * sin(t * 0.7f + s * 0.4f)); // Ralenti : calme lent
    else if (id == 6) c = mix(source, chaud, 0.6f * p1 + 0.4f * p2); // Turbo : flux rapide
    else if (id == 7) c = mix(source, violet, 0.5f + 0.4f * p3); // Envers : retour violet
    else if (id == 8) c = mix(source, rose, 0.55f * p1 + 0.3f * p2); // Colle : rose visqueux
    else if (id == 9) c = mix(source, float3(0.9f, 0.9f, 1.1f), 0.5f * p3 + 0.3f * p1); // Attire : aimant argenté
    else if (id == 10) c = mix(source, orc, 0.55f + 0.35f * p1); // GrosseBoule : masse chaude
    else if (id == 11) c = mix(source, float3(0.35f, 0.45f, 1.1f), 0.5f + 0.4f * p2); // Gravité : bleu profond
    else if (id == 12) c = mix(source, float3(0.95f, 0.85f, 1.05f), 0.45f + 0.3f * p3); // Coton : doux et pâle
    else if (id == 13) { float3 d = mb_arc(t*.28f + floor(u*22.f)*.11f + y * 0.5f); c = mix(source, d, 0.7f + 0.3f * p2); } // Disco : reflets tournants
    else if (id == 14) c = mb_arc(u * 3.0f + t * 0.3f + y * 0.4f); // Arc-en-ciel : roue de teintes
    else c = mix(source, mix(froid, vert, p1), 0.6f * p2 + 0.3f * p3); // Pluie : gouttes bleues
    if (motif.z < 0.0f) c = mix(c, float3(0.55f, 0.08f, 0.03f), 0.65f) * (0.7f + 0.3f * p1); // Malus sombre rouge-orangé
    float3 res = mix(source, c, epaule * k);
    res = mix(res, source, coeur * .65f); // le coeur reste turquoise et continu
    return clamp(res, 0.0f, 1.2f);
}

// Les détails du profil ont une largeur minimale en centimètres pour
// les silhouettes vues de face. Le congé représente le bord poli.
// Montants et traverses en titane satiné miroir. Profil extrudé à congés
// analytiques, bombé léger, gorge chanfreinée qui porte le filet
// électroluminescent. Les angles portent un bloc tourné avec une micro-vis.
// Montant et traverse calculent le bloc d'angle dans le même repère monde :
// leurs recouvrements donnent la même couleur au pixel près.
static float3 mb_cadre(float3 monde,float3 n,float3 V,constant Pose& p,float t){
    const float px=.68f;
    const float3 vv=normalize(V),nf=normalize(n);
    const float3 q=monde-p.centre.xyz;
    const bool montant=p.taille.y>p.taille.x;
    const float3 A=montant?float3(1.f,0.f,0.f):float3(0.f,1.f,0.f);   // travers du profil
    const float3 L=montant?float3(0.f,1.f,0.f):float3(1.f,0.f,0.f);   // sens d'extrusion
    const float hb=max(.5f*(montant?p.taille.x:p.taille.y),.05f);
    const float hl=.5f*(montant?p.taille.y:p.taille.x);
    const float hd=max(.5f*p.taille.z,.05f);
    const float s=dot(q,A),l=dot(q,L),sl=l<0.f?-1.f:1.f;
    // Un montant translucide est raccourci (DessinTrip) : l'angle revient à la traverse seule.
    const bool entier=!(montant&&p.teinte.a<1.f);
    const float bout=entier?hl-2.f*hb:hl;
    const float coin=(entier&&abs(l)>bout)?1.f:0.f;
    const float3 k=q-L*(sl*(hl-hb));                   // repère monde du bloc d'angle
    const float rho=length(k.xy);
    // Congé analytique de rayon r : normale exacte du profil arrondi autour d'un noyau.
    const float r=min(.24f*hb,.94f*hd);
    const float3 c3=coin>.5f?float3(k.x,k.y,q.z):A*s+float3(0.f,0.f,q.z);
    const float3 h3=coin>.5f?float3(hb,hb,hd):A*hb+L*(4.f*hl+1.f)+float3(0.f,0.f,hd);
    const float3 noyau=h3-r;
    const float3 d=c3-clamp(c3,-noyau,noyau);
    float3 w=d-nf*dot(d,nf);
    const float lw=length(w);
    w*=min(1.f,.995f*r/max(lw,1e-4f));
    const float rond=saturate(lw/max(r,1e-4f));        // 0 sur le plat, 1 en bout de congé
    float3 nn=normalize(w+nf*sqrt(max(r*r-dot(w,w),1e-6f)));
    // Relief de la face avant : bombé qui se raccorde au congé, gorge du filet à bouts ronds.
    const float faceAvant=saturate(-2.f*nf.z-1.f)*(1.f-coin);
    const float cw=.30f*hb+.25f*px;                    // demi-largeur du filet
    const float lim=bout-.5f*hb-cw;
    const float3 g3=A*s+L*(sl*max(abs(l)-lim,0.f));
    const float gd=length(g3);
    const float dc=gd-cw;                              // distance signée au bord du filet (cm)
    const float ww=.13f*hb+.5f*px;                     // flanc chanfreiné à 45°
    const float flanc=faceAvant*smoothstep(-.5f*px,.5f*px,dc)*(1.f-smoothstep(ww-.5f*px,ww+.5f*px,dc));
    nn=normalize(nn+A*(faceAvant*.16f*s/hb*(1.f-rond))-g3/max(gd,1e-4f)*(.9f*flanc));
    // Micro-vis à tête bombée dans sa fraisure, au centre du bloc d'angle.
    const float rv=.36f*hb;
    const float tete=coin*(1.f-smoothstep(rv-.5f*px,rv+.5f*px,rho));
    const float fraisure=coin*smoothstep(rv-.5f*px,rv+.5f*px,rho)*(1.f-smoothstep(rv+.12f*hb,rv+.12f*hb+px,rho));
    const float lisible=smoothstep(1.5f,3.5f,hb)*saturate(-2.f*nf.z-1.f);
    const float3 radial=float3(k.x,k.y,0.f);
    nn=normalize(nn+(radial*(.75f*tete/max(rv,1e-3f))-radial*(.7f*fraisure/max(rho,1e-3f)))*lisible);
    // Brossage dans la longueur du profil, tournage concentrique sur le bloc d'angle.
    const float3 B0=coin>.5f?radial/max(rho,.25f*hb)+float3(.02f,0.f,0.f):A;
    const float3 Bt=B0-nn*dot(nn,B0);
    const float3 B=Bt/max(length(Bt),1e-4f);
    const float3 T=cross(nn,B);
    // Reflet du couloir du titre, incliné comme dans titreBille. Le satiné l'adoucit, plus encore sur les congés.
    const float3 r0=reflect(-vv,nn);
    const float3 ray=normalize(float3(r0.x-.115f*r0.z,r0.y+.07f*r0.x,r0.z+.115f*r0.x));
    const float flouSatin=.05f+.3f*rond+.15f*(flanc+tete+fraisure);
    const float3 o=float3(clamp(monde.x*.0016f,-1.f,1.f),clamp(monde.y*.0024f,-.75f,.75f),.01f);
    const float3 rails=.5f*(titreRails(o,normalize(ray+B*flouSatin),t)+titreRails(o,normalize(ray-B*flouSatin),t));
    // Studio analytique aux transitions larges : plafond, boîte à lumière derrière l'objectif, bandeau, rampes.
    const float sg=.12f+.45f*rond;
    const float3 azur=float3(.07f,.42f,1.f),ambre=float3(1.f,.36f,.15f);
    float3 studio=mix(float3(.012f,.016f,.03f),float3(.26f,.31f,.39f),smoothstep(-.1f-sg,.7f+sg,-ray.y));
    studio+=float3(.62f,.67f,.75f)*smoothstep(.6f-sg,.97f,dot(ray,float3(-.30f,-.39f,-.87f)));
    studio+=float3(.92f,.96f,1.f)*(.8f*smoothstep(.7f-sg,.97f,-ray.y));
    studio+=mix(azur,ambre,smoothstep(-.3f,.3f,ray.x))*(.75f*smoothstep(.55f-.5f*sg,.93f,abs(ray.x)));
    // Titane poli à peine nuancé par le joueur. Lobe anisotrope de la lumière clé, élargi au pixel sur les congés.
    const float3 F0=mix(float3(.60f,.57f,.53f),p.teinte.rgb,.18f);
    const float cv=saturate(dot(nn,vv)),m=1.f-cv,f5=m*m*m*m*m;
    const float3 F=F0+(float3(1.f,1.f,1.f)-F0)*(.6f*f5);
    const float3 lk=normalize(float3(-.5f,-.7f,-.6f));
    const float3 h=normalize(lk+vv);
    const float nh=max(dot(nn,h),.15f);
    const float aB=.24f+.4f*rond,aT=mix(.08f+.25f*rond,aB,tete);
    const float hB=dot(h,B)/aB,hT=dot(h,T)/aT;
    const float lobe=exp(-(hB*hB+hT*hT)/(nh*nh))*saturate(dot(nn,lk))*(.05f/(aB*aT));
    // Éteindre le métal au pied du biseau pour détacher les deux arêtes du filet.
    const float cannelure=smoothstep(.35f,.57f,abs(s)/hb)*(1.f-smoothstep(.74f,.95f,abs(s)/hb));
    float3 col=F*(studio*.47f+rails*(.42f-.31f*rond)+float3(1.f,.97f,.92f)*lobe*.65f);
    col*=(1.f-.86f*cannelure*faceAvant);
    col+=p.teinte.rgb*.022f;                            // diffus minimal : la silhouette garde la couleur du joueur
    // Garde : bout des congés et jointures restent sombres, lisibles sur fond clair.
    const float e4=max(abs(k.x),abs(k.y));
    const float ej=coin>.5f?e4-hb:abs(l)-bout;
    const float jointure=exp(-ej*ej/(px*px));
    col*=(1.f-.55f*smoothstep(.6f,1.f,rond))*(1.f-.65f*jointure)*(1.f-.35f*fraisure*lisible);
    // Filet électroluminescent au fond de la gorge, couleur du joueur dominant, sans animation.
    const float dedans=faceAvant*(1.f-smoothstep(-.5f*px,.5f*px,dc));
    const float coeur=1.f-smoothstep(-cw,-.3f*cw,dc);
    const float3 el=p.teinte.rgb*.7f+mix(p.teinte.rgb,float3(1.f,1.f,1.f),.6f)*(.25f*coeur);
    const float4 motif=p.ouvertures[1].cadre;
    const float3 fibre=mb_fibre(el,motif,.5f*l/max(hl,.001f),s/cw,t);
    col=mix(col,fibre,dedans);
    if(motif.w>.001f){
        const float2 uv=float2(.5f*l,s)/hb;
        col=mb_armure(col,nn,vv,uv,motif,t,true);
        col+=fibre*(.17f*flanc*motif.w);
    }
    col+=p.teinte.rgb*(.085f*flanc+.035f*faceAvant*exp(-max(dc,0.f)/hb));
    // Anneau lumineux du bloc d'angle : il prolonge le filet autour de la vis.
    const float ra=rho-.6f*hb,la=max(.06f*hb,.5f*px);
    col+=p.teinte.rgb*(.9f*coin*saturate(-2.f*nf.z-1.f)*exp(-ra*ra/(la*la)));
    // Empreinte hexagonale, dessinée seulement quand elle couvre assez de pixels.
    const float hx=max(abs(k.x)*.866f+abs(k.y)*.5f,abs(k.y))-.15f*hb;
    col*=1.f-.85f*tete*lisible*smoothstep(3.f,5.f,hb)*(1.f-smoothstep(-.5f*px,.5f*px,hx));
    return col;
}

// Vitre en verre feuilleté extra-clair. Le centre réduit son opacité,
// modulée par le fondu. Biseau réfractant, double liseré des deux feuilles, caustique et
// reflet studio de Fresnel s'ajoutent sans couvrir : la lumière ajoutée est
// divisée par alpha, puis le mélange prémultiplié la restitue telle quelle.
static float4 mb_vitre(float3 monde,float3 n,float3 V,constant Pose& p,float t){
    const float px=.68f;
    const float3 vv=normalize(V),nf=normalize(n);
    const float devant=saturate(-2.f*nf.z-1.f);        // seule la face tournée vers l'œil reçoit les effets
    const float2 g=monde.xy-p.centre.xy;
    const float2 hg=max(.5f*p.taille.xy,float2(1.f,1.f));
    const float2 aBord=hg-abs(g);
    const float e=min(aBord.x,aBord.y);                // distance au bord (cm)
    const float wb=clamp(.06f*min(hg.x,hg.y),2.f*px,4.f);
    const float facette=devant*(1.f-smoothstep(wb-.5f*px,wb+.5f*px,e));
    // Direction du bord le plus proche, onglet adouci sur la diagonale.
    const float wx=smoothstep(-px,px,aBord.y-aBord.x);
    const float3 dehors=normalize(float3((g.x<0.f?-1.f:1.f)*wx,(g.y<0.f?-1.f:1.f)*(1.f-wx),0.f));
    const float3 nn=normalize(nf+dehors*(facette*(.28f+.2f*saturate(1.f-e/wb))));
    const float cv=saturate(dot(nn,vv)),m=1.f-cv,f5=m*m*m*m*m;
    const float F=.04f+.96f*f5;
    // Reflet studio de Fresnel et couloir du titre.
    const float3 r0=reflect(-vv,nn);
    const float3 ray=normalize(float3(r0.x-.115f*r0.z,r0.y+.07f*r0.x,r0.z+.115f*r0.x));
    const float3 o=float3(clamp(monde.x*.0016f,-1.f,1.f),clamp(monde.y*.0024f,-.75f,.75f),.01f);
    const float3 azur=float3(.07f,.42f,1.f),ambre=float3(1.f,.36f,.15f);
    float3 studio=mix(float3(.01f,.012f,.022f),float3(.30f,.36f,.45f),smoothstep(-.15f,.8f,-ray.y));
    studio+=float3(.85f,.9f,1.f)*smoothstep(.6f,.97f,dot(ray,float3(-.30f,-.39f,-.87f)));
    studio+=mix(azur,ambre,smoothstep(-.3f,.3f,ray.x))*(.7f*smoothstep(.5f,.92f,abs(ray.x)));
    const float3 miroir=F*(studio+.6f*titreRails(o,ray,t));
    // Bandes de la boîte à lumière : elles glissent avec le regard, jamais avec le temps.
    const float xi=(g.x+.55f*g.y)/hg.x+2.2f*(ray.x+.3f*ray.y);
    const float bandeStudio=.05f*exp(-5.f*xi*xi)+.03f*exp(-40.f*(xi-.6f)*(xi-.6f));
    // Rayures de polissage : arcs rares, à peine visibles dans la bande de lumière.
    const float rr=length(g+float2(1.9f,2.6f)*hg.x);
    const float arc=abs(fract(rr*.09f)-.5f)/.09f;
    const float rayure=exp(-arc*arc/(px*px))*smoothstep(.6f,.95f,sin(.13f*g.x-.09f*g.y+.5f*rr));
    // Biseau réfractant : le couloir y paraît, dévié vers le bord.
    const float3 tr=refract(-vv,nn,.667f);
    const float3 vu=titreRails(o,normalize(tr+dehors*(.35f*facette)+float3(.0001f,0.f,0.f)),t);
    // Feuille arrière : la même arête, vue à travers l'épaisseur (parallaxe réfractée).
    const float2 gb=g-vv.xy*(.3f*p.taille.z)/max(-vv.z,.25f);
    const float eb=min(hg.x-abs(gb.x),hg.y-abs(gb.y));
    const float lc=max(.08f*wb,.6f*px);
    const float u1=e-wb-.6f*lc,u2=eb-wb;
    const float contreJour=.35f+.65f*saturate(dot(dehors.xy,float2(.58f,.81f))+.35f);
    const float caustique=devant*contreJour*(exp(-u1*u1/(lc*lc))+.45f*exp(-u2*u2/(2.f*lc*lc)));
    // Composition : centre limpide, biseau plus dense, comme une épaisseur de verre vue de biais.
    const float a0=p.teinte.a;
    const float fondu=saturate(3.f*a0);                // les effets disparaissent avec le fondu
    const float3 corps=mix(p.teinte.rgb,float3(.96f,.97f,1.f),.16f)*.34f;
    const float3 epaisseur=mix(p.teinte.rgb,float3(.42f,.82f,.76f),.45f);
    const float alpha=min(.6f,a0*(.57f+1.93f*facette)+fondu*(.2f*facette+.35f*devant*f5));
    float3 pre=corps*(a0*(.57f+1.93f*facette));
    pre+=fondu*(epaisseur*(vu+.25f)*(.2f*facette)+devant*(miroir+bandeStudio*(1.f-facette)+rayure*(.4f*bandeStudio+.01f))
               +mix(p.teinte.rgb,float3(1.f,1.f,1.f),.55f)*(.55f*caustique));
    return float4(pre/max(alpha,1e-3f),alpha);
}

#endif
fragment half4 surface(Sortie v [[stage_in]],constant Pose& p [[buffer(1)]],constant Camera& c [[buffer(2)]],
    constant Reflet& environnement [[buffer(3)]],constant Lumiere& impact [[buffer(4)]],constant float4& plan [[buffer(5)]],constant ContactsSol& contacts [[buffer(6)]],constant float4& projectionSol [[buffer(7)]],constant TranseVolume& vision [[buffer(8)]],constant float4& glyphes [[buffer(9)]],
#ifdef RICOCHEY_TRIP
    constant TripU& trip [[buffer(10)]],
#endif
    texture2d<float> couleur [[texture(0)]],texture2d<float> relief [[texture(1)]],texture2d<float> orme [[texture(2)]],
    texture2d<float> couleurA [[texture(3)]],texture2d<float> couleurB [[texture(4)]],texture2d<float> hdr [[texture(5)]],texture2d<float> miroirSol [[texture(6)]]) {
    constexpr sampler repeatTex(address::repeat,min_filter::linear,mag_filter::linear,mip_filter::linear,max_anisotropy(4));
    const int mat=matiereFixe>=0?matiereFixe:int(p.centre.w);
    if(plan.x>.5&&v.monde.y>plan.y+.015f)discard_fragment();
#ifdef RICOCHEY_TRIP
    // L'œil du reflet du sol est sous le sol : le regard des trips part de là.
    float3 oeilTrip=c.oeil.xyz;
    if(plan.x>.5f)oeilTrip.y=2.f*plan.y-oeilTrip.y;
    if(mat==26)return mb_couronne(v.monde,oeilTrip,p,trip.confort>.5f?0.f:trip.horloge);
    if(lieuQuitte){ // le ciel du vol quitté, là où le trip suivant n'est pas encore posé (Trip.metal)
        const float3 vers=v.monde-oeilTrip;const float loin=max(length(vers),1.f);
        const float4 q=tripQuitteCiel(vers/loin,loin,mat==23||mat==3?v.monde:v.repos,oeilTrip,mat==23?float2(462.f,260.f):c.monde.xy,mat==23,mat==3,trip);
        if(q.a<=.001f)discard_fragment();
        return half4(half3(q.rgb*q.a),half(q.a));
    }
    if(mat==23)return half4(half3(tripFond(normalize(v.monde-oeilTrip),v.monde,oeilTrip,trip)),1.h);
#endif
    const float3 n=normalize(v.normal);
    const float vueZ=max(0.f,v.monde.z-c.monde.z);
    const int ici=tranche(environnement,v.monde.z);
    const float3 neon=environnement.neon[ici].rgb;
    const float4 arcade=environnement.arcade;
#ifdef RICOCHEY_TRIP
    float ride=0.f;
    if(mat<=3&&c.ambiance.w<.5f){
        for(int i=0;i<2;++i){
            const float4 chocEau=i==0?environnement.onde:environnement.ondeBis;
            if(chocEau.w<=0.f)continue;
            const float3 deltaEau=v.repos-chocEau.xyz;
            const float u=length(deltaEau)-chocEau.w*1010.f;
            const float passage=exp(-abs(u+28.f)*.019f)*(1.f-smoothstep(.14f,.86f,chocEau.w));
            ride+=sin(u*.082f)*passage*(1.f-smoothstep(30.f,115.f,abs(dot(deltaEau,n))));
        }
    }
    // Un obstacle prend la matière du monde où il est (Murs.metal).
    if(matiereFixe==3&&trip.reglages.z>.5f){
        const float3 vu=tripSolide(v.monde,n,oeilTrip,c.monde.xy,p.centre.xyz,p.taille.xyz,p.angles.xyz*(M_PI_F/180.f),
                                   p.ouvertures[0].cadre.xyz,trip,hdr);
        return half4(half3((vu*(1.f+.23f*ride)+float3(.045f,.09f,.12f)*max(ride,0.f))*p.teinte.a),half(p.teinte.a));
    }
    // Là où le trip remplace toute la matière (l'autre monde de l'envol, la nuit d'Enfer), la matière
    // du jeu n'est pas calculée : même image, le tiers du temps en moins (voir tripCouvre).
    if(trip.reglages.x>.5f&&(mat<=3||mat==8||mat==9)&&tripCouvre(v.repos,oeilTrip.z,trip)){
        const float4 atmosTrip=environnement.atmosphere;
        const bool loinTrip=atmosTrip.w>.5f;
        const float brumeTrip=clamp(exp(-vueZ*(loinTrip?atmosTrip.x*(1.f+9.f*atmosTrip.y):(c.ambiance.x>.5f?.0016f:.00022f))),.54f,1.f);
        float3 airTrip=float3(.030,.026,.055);
        if(loinTrip)airTrip=mix(airTrip,.008f+neon*.055f,smoothstep(1550.f,6700.f,vueZ)*.72f);
        const int sorte=mat==0?(p.taille.x<=5.f?0:1):mat==1?2:mat==2?3:mat==3?4:5;
        const float3 vu=tripSurface(float3(0.f),airTrip,brumeTrip,v.repos+n*ride*4.f,v.monde+n*ride*4.f,n,oeilTrip,c.monde.xy,sorte,0.f,trip,hdr);
        return half4(half3(tripAppel(vu*(1.f+.13f*ride)+float3(.035f,.09f,.10f)*max(ride,0.f),bordAppel(p,mat,v.monde,n,trip),v.monde,trip)*p.teinte.a),half(p.teinte.a));
    }
#endif
    const float intensite=min(1.f,.85f*arcade.x+.65f*arcade.y);
    const float phase=c.projection.w*.85f;
    const float2 trace=mat==0&&glyphes.x>.001f?pluieGravee(peauAuRepos(v.monde,p),n,glyphes):float2(0.f);
    float3 teinte=p.teinte.rgb;
    if(mat==22){
        const bool qualiteBasse=p.matiere.x>.5f||environnement.atmosphere.w>1.5f;
        const float3 sky=cielSpatialFerro(v.monde-c.oeil.xyz,c.projection.w,c.ambiance.w>.5f,qualiteBasse);
        return half4(half3(sky),1.h);
    }
    if(mat==20){
        const float3 oeil=normalize(c.oeil.xyz-v.monde);
        const float3 cle=normalize(float3(-sign(v.monde.x)*.58f,-.58f,-.57f));
        const float diffuse=.33f+.62f*saturate(dot(n,cle));
        const float3 demi=normalize(cle+oeil);
        const float satin=pow(saturate(dot(n,demi)),22.f);
        if(p.matiere.y<-.5f){
            const float s=(v.monde.z-p.taille.w)/1100.f;
            const float baie=1.f-smoothstep(.15f,.48f,abs(fract(s+.15f)-.5f));
            const float joint=smoothstep(.465f,.49f,abs(fract(s)-.5f));
            const float vignette=1.f-.53f*abs(v.monde.y)/max(1.f,c.monde.y);
            teinte*= (.28f+.47f*baie)*(1.f-.52f*joint)*vignette;
            teinte+=float3(.091f,.016f,.12f)*baie*.54f;
        }else{
            const float code=floor(v.uvPorte.x+.001f);
            const float3 acajou=float3(.27f,.10f,.074f);
            const float3 encre=float3(.016f,.025f,.043f);
            const float3 marque=mix(float3(.36f,.61f,.48f),float3(.78f,.51f,.20f),p.matiere.x);
            if(code==2.f){
                // Reflective curved CRT with an original phosphor vector
                // showing only in-world, not a render target or sprite.
                const float2 uv=float2(fract(v.uvPorte.x)/.48f,v.uvPorte.y)*2.f-1.f;
                const float t=c.ambiance.w>.5f?0.f:.69f*c.projection.w;
                const float seed=p.matiere.x*6.28318f;
                const float tt=t+seed;
                const float angle=sin(tt*.37f)*.38f;
                const float2 q=float2(cos(angle)*uv.x-sin(angle)*uv.y,sin(angle)*uv.x+cos(angle)*uv.y);
                const float2 a=abs(q);
                const float d=abs(a.x*.9f+a.y*1.35f-.48f);
                const float anneau=abs(length(q+float2(.21f*sin(tt),.09f))-.31f);
                const float onde=abs(q.y-.31f*sin(4.f*q.x+tt*.72f));
                const float aa=clamp(1.6f*max(fwidth(q.x),fwidth(q.y)),.025f,.10f);
                const float spectre=max(1.f-smoothstep(.020f,.020f+aa,d),.72f*(1.f-smoothstep(.018f,.018f+aa,anneau)));
                const float trajectoire=(1.f-smoothstep(.021f,.02f+aa,onde))*(1.f-smoothstep(.51f,.89f,a.x));
                const float grille=max(abs(fract(q.x*4.f)-.5f),abs(fract(q.y*4.f)-.5f));
                const float trace=smoothstep(.43f,.49f,grille);
                const float balayage=mix(.80f+.20f*cos(174.f*uv.y),.95f,smoothstep(.018f,.082f,fwidth(uv.y)));
                const float coin=1.f-.58f*smoothstep(.48f,1.42f,length(uv));
                const float3 brillance=min(neons(hdr,reflect(-oeil,n),4.f),float3(.32f))*(.16f+.28f*satin);
                teinte=encre+brillance+coin*balayage*(spectre*marque*.65f+
                    float3(.17f,.31f,.57f)*(.23f*trajectoire+.072f*trace));
            }else if(code==4.f)teinte=encre*.57f;
            else{
                const float2 u=surfaceUV(v.monde,n,p.taille.w,1.f);
                const float fibres=.955f+.045f*sin(177.f*u.x+2.8f*sin(19.f*u.y)+sin(31.f*u.y));
                teinte=(code==3.f?marque*.72f:code==1.f?acajou*1.16f:acajou*.51f)*diffuse*fibres;
                teinte+=float3(.32f,.25f,.40f)*satin*.43f;
                if(code==3.f)teinte+=marque*.13f;
            }
        }
    }else if(mat==19){
        const float basse=c.ambiance.w>.5f?0.f:saturate(environnement.rythme.z)*saturate(environnement.rythme.w);
        if(p.matiere.y<-.5f){
            const float2 uv=surfaceUV(v.monde,n,p.taille.w,1.f);
            const float stries=smoothstep(.22f,.47f,abs(fract(uv.x*4.f)-.5f));
            const float lampe=1.f-smoothstep(.015f,.37f,abs(fract((v.monde.z-p.taille.w)/1240.f)-.5f));
            const float poussiere=.94f+.06f*sin(uv.x*96.f)*sin(uv.y*117.f);
            const float montant=abs(n.x)*smoothstep(.45f,.48f,abs(fract(uv.x*2.f)-.5f));
            teinte*=poussiere*(.24f+.10f*stries+.60f*lampe)*(1.f-.35f*montant);
            teinte+=float3(.12f,.048f,.017f)*smoothstep(.41f,.93f,lampe);
        }else{
            const int code=int(v.uvPorte.x+.5f);
            const float3 oeil=normalize(c.oeil.xyz-v.monde);
            const float3 cle=normalize(float3(-sign(v.monde.x)*.64f,-.63f,-.34f));
            const float3 demi=normalize(cle+oeil);
            const float lumiere=.20f+.70f*saturate(dot(n,cle))+.20f*(1.f-abs(n.y));
            const float satin=pow(saturate(dot(n,demi)),code==1?17.f:code==2?52.f:34.f);
            const float2 uv=surfaceUV(v.monde,n,p.taille.w,1.f);
            const float grain=sin(uv.x*143.f+3.f*sin(uv.y*8.f))*sin(uv.y*51.f);
            const float abrasion=.94f+.045f*grain;
            const float patine=smoothstep(.22f,.81f,.5f+.31f*cos(10.f*uv.x+2.8f*uv.y)+.16f*grain);
            const float3 cuivre=mix(float3(.29f,.117f,.060f),float3(.62f,.260f,.129f),patine);
            const float3 coloris=code==1?cuivre:code==2?float3(.61f,.65f,.67f):
                                 code==4?float3(.057f,.055f,.052f):float3(.115f,.14f,.155f);
            const float3 especulaire=code==1?float3(.94f,.57f,.36f):float3(.68f,.78f,.83f);
            float3 lointain=0.f;
            if(vueZ<2400.f&&(code==1||code==2)){
                const float f=1.f-smoothstep(1500.f,2400.f,vueZ);
                const float fresnel=pow(1.f-saturate(dot(oeil,n)),4.f);
                lointain=min(neons(hdr,reflect(-oeil,n),code==1?4.f:2.4f),float3(.55f))*f*(.16f+.33f*fresnel);
            }
            teinte=coloris*lumiere*abrasion+especulaire*(satin*.68f+lointain);
            if(code==1)teinte+=float3(.12f,.023f,.006f)*(.21f+.24f*basse);
            if(code==3)teinte=float3(1.f,.56f,.10f)*(.68f+.28f*basse);
        }
    }else if(mat==17){
        const bool bras=v.uvPorte.x>.5f;
        const float3 oeil=normalize(c.oeil.xyz-v.monde);
        const float irise=pow(1.f-saturate(abs(dot(n,oeil))),2.1f);
        const float fibre=saturate(.50f+.50f*cos(v.uvPorte.y*50.26548f));
        const float distance=1.f-smoothstep(750.f,5500.f,vueZ);
        const float halo=bras?.10f+.16f*(1.f-v.uvPorte.y):.17f+.47f*irise+.15f*fibre;
        const float3 sousPeau=float3(.032f,.13f,.24f)*(.7f+.3f*abs(n.y));
        teinte=(sousPeau+p.teinte.rgb*halo)*mix(.44f,1.f,distance);
    }else if(mat==18){
        // Caustique large ancrée à la paroi du bassin, distincte du
        // verre. Pas de brume ajoutée à l'intérieur du tunnel.
        const float2 yz=float2(v.monde.y,v.monde.z-p.taille.w);
        const float age=c.ambiance.w>.5f?0.f:.17f*c.projection.w;
        const float veine=abs(sin(yz.x*.022f+sin(yz.y*.012f+age))+
                              .62f*cos(yz.y*.028f+yz.x*.018f-age));
        const float caustique=(1.f-smoothstep(.04f,.42f,veine))*.065f;
        const float niveau=1.f-smoothstep(-c.monde.y*.93f,c.monde.y*.78f,v.monde.y);
        teinte=p.teinte.rgb*mix(.25f,.86f,niveau)*(1.f-.21f*p.matiere.x)+
            float3(.025f,.24f,.27f)*caustique;
    }else     if(mat==16){
        // Vitrail usiné du Vortex. La pulsation ne s'applique qu'aux
        // nuances de laiton/cyan dans la pièce ; jamais de flash global.
        const int code=int(v.uvPorte.x+.5f), insert=code%10, famille=code/10;
        const bool doux=c.ambiance.w>.5f, passage=p.matiere.z>.5f;
        const float dose=doux?0.f:saturate(p.matiere.y);
        const float revele=famille>0&&famille==int(p.matiere.x)?dose:0.f;
        if(passage&&revele<=.001f)discard_fragment();
        const float3 albedo=insert==0?float3(.025f,.034f,.048f):insert==1?float3(.124f,.074f,.046f):
            insert==2?float3(.047f,.164f,.158f):insert==3?float3(.16f,.053f,.103f):float3(.017f,.020f,.034f);
        const float3 lum=famille==1?float3(.12f,.65f,.73f):famille==2?float3(.74f,.47f,.15f):
            famille==3?float3(.40f,.25f,.76f):float3(.16f,.49f,.65f);
        const float rough=clamp(v.uvPorte.y,.26f,.80f);
        const float3 vue=normalize(c.oeil.xyz-v.monde);
        const float3 environnementMetal=neons(hdr,reflect(-vue,n),2.f+5.f*rough);
        const float diffuse=.57f+.43f*abs(dot(n,normalize(float3(-.72f,-.50f,-.45f))));
        const float fr=.15f+.52f*pow(1.f-abs(dot(vue,n)),4.f);
        const float accent=insert==2||insert==3?1.f:0.f;
        const float souffle=doux?0.f:.07f*accent*saturate(environnement.rythme.z)*
            sin(2.f*M_PI_F*(environnement.rythme.y+(v.monde.z-p.taille.w)*.00023f));
        const float chronologie=mix(1.f,.72f,smoothstep(1650.f,5200.f,max(0.f,v.monde.z-c.monde.z)));
        const float calque=famille>0?.57f:1.f;
        const float3 teinteMetal=albedo*(diffuse+.015f*sin(2.4f*v.monde.y)+souffle)*chronologie*calque;
        const float3 refletMetal=min(environnementMetal,float3(.48f))*fr*(doux?.32f:.48f)*calque;
        const float3 coloration=lum*revele*(insert==4?.025f:insert==0?.24f:.61f);
        const float alpha=passage?.61f*revele:1.f;
        return half4(half3((teinteMetal+refletMetal+coloration)*alpha),half(alpha));
    }
    if(mat==21){
        const float3 vue=normalize(c.oeil.xyz-v.monde);
        const float3 R=reflect(-vue,n);
        const float cosinus=saturate(dot(vue,n));
        const float fresnel=pow(1.f-cosinus,4.f);
        const float metal=clamp(p.matiere.y,0.f,.90f);
        const float rugosite=clamp(p.matiere.x,.09f,.94f);
        const float3 hdrLocal=min(neons(hdr,R,1.f+6.f*rugosite),float3(1.42f));
        if(p.matiere.w>5.5f){
            if(dot(vue,n)<=0.f)discard_fragment(); // une traversée optique, pas deux couches sombres
            const float3 gris=mix(p.teinte.rgb*.24f,hdrLocal,.43f+.41f*fresnel);
            const float alpha=p.teinte.a*(.46f+.70f*fresnel);
            return half4(half3(gris*alpha),half(alpha));
        }
        const float3 lumiere=normalize(float3(-.44f,-.79f,-.32f));
        const float diffus=.15f+.48f*saturate(dot(n,lumiere));
        const float3 N=normalize(lumiere+vue);
        const float brillant=pow(saturate(dot(n,N)),mix(76.f,13.f,rugosite));
        const float3 latence=float3(.28f,.42f,.66f)*max(0.f,dot(n,float3(.80f,-.35f,.48f)))*.12f;
        const float conducteur=.035f+.31f*metal;
        const float grain=p.matiere.w>3.5f?.0f:.017f*sin(v.monde.y*1.6f)*sin(v.monde.z*.43f);
        const float3 teinte=p.teinte.rgb*(diffus+grain+.17f*p.matiere.z)+
            (hdrLocal*(conducteur*(.30f+fresnel*.42f))+brillant*.14f+latence);
        return half4(half3(max(0.f,teinte)),1.h);
    }
    float alpha=p.teinte.a;
    if(mat==17||mat==18||mat==19||mat==20){}
    else if(mat==6&&p.matiere.x<-.5f&&abs(n.x)>.8f&&n.x*v.monde.x<0.f){
        const float3 oeil=normalize(c.oeil.xyz-v.monde);
        const float rasant=pow(1.f-saturate(dot(oeil,n)),4.f);
        const float joint=1.f-smoothstep(0.f,7.f,abs(fract((v.monde.z-p.taille.w)/1350.f+.5f)*1350.f-675.f));
        const float3 reflet=min(neons(hdr,reflect(-oeil,n),3.7f),float3(.45f));
        teinte=p.teinte.rgb+reflet*(rasant*.34f)+float3(.09f,.18f,.24f)*(.23f*joint);
        alpha+=rasant*.105f+joint*.06f;
    }
    else if(mat==6&&p.matiere.x>.5f&&abs(n.x)>.8f&&n.x*v.monde.x<0.f){
        const float2 yz=float2(v.monde.y,v.monde.z-p.taille.w);
        const uint sel=v.monde.x>0.f?0x8bcfc463u:0xc0ad3367u;
        const float4 large=eauVitre(yz,37.f,.79f,sel);
        const float4 fin=eauVitre(yz+float2(7.7f,15.f),16.f,.71f,sel^0x9e3779b9u);
        const float4 goutte=large.w>=fin.w*.67f?large:float4(fin.xyz,fin.w*.67f);
        const float densite=goutte.w*(1.f-smoothstep(3300.f,6800.f,vueZ));
        if(densite>.001f){
            const float3 oeil=normalize(c.oeil.xyz-v.monde);
            const float3 N=normalize(float3(n.x*(.52f+.48f*goutte.z),goutte.x*.73f,goutte.y*.73f));
            const float fresnel=.022f+.6f*powr(1.f-saturate(dot(N,oeil)),4.f);
            const float3 r=reflect(-oeil,N);
            const float3 reflet=min(neons(hdr,r,2.1f),float3(1.3f));
            const float3 lampe=normalize(float3(n.x*.43f,-.81f,-.39f));
            const float lobe=smoothstep(.72f,.977f,dot(r,lampe));
            const float calme=c.ambiance.w>.5f?.55f:1.f;
            const float brillant=(.25f+.75f*fresnel)*calme;
            // Une réflexion froide ponctuelle en haut et une petite
            // caustique sous la calotte. Pas de pulsation par image.
            const float filament=(1.f-smoothstep(.068f,.23f,abs(goutte.x+.42f+.18f*goutte.y)))*
                smoothstep(-.78f,-.43f,goutte.y)*(1.f-smoothstep(.02f,.39f,goutte.y));
            const float caustique=smoothstep(.49f,.87f,goutte.x)*(1.f-smoothstep(.25f,.76f,abs(goutte.y-.32f)));
            const float3 lumiere=float3(.79f,.93f,.96f)*(lobe*.57f+filament*.74f)+
                float3(.51f,.79f,.58f)*caustique*.29f;
            teinte=mix(p.teinte.rgb*.68f,.40f*reflet*brillant+lumiere*calme,densite);
            alpha+=densite*(.15f+.09f*max(lobe,filament))*calme;
        }else teinte*=.42f+.58f*abs(dot(n,normalize(float3(-.5,-.7,-.6))));
    }else if(mat==15){
        // Ferrures liées à la caméra mais réellement projetées. Chaque
        // face d'usinage possède une normale, une nuance et une rugosité.
        const int acier=int(v.uvPorte.x+.5f);
        const float3 albedo=acier==1?float3(.092f,.112f,.135f):acier==2?float3(.205f,.154f,.098f):
            acier==3?float3(.021f,.029f,.038f):float3(.055f,.071f,.086f);
        const float rugosite=clamp(v.uvPorte.y,.23f,.84f);
        const float3 vue=normalize(c.oeil.xyz-v.monde);
        const float3 reflet=neons(hdr,reflect(-vue,n),1.2f+rugosite*6.f);
        const float clef=.32f+.68f*abs(dot(n,normalize(float3(-.44f,-.55f,-.71f))));
        const float fresnel=.1f+.5f*pow(1.f-abs(dot(vue,n)),4.f);
        const float doux=c.ambiance.w>.5f?.57f:1.f;
        const float brosse=sin((v.monde.y-c.oeil.y)*.93f+.13f*sin((v.monde.x-c.oeil.x)*.42f));
        const float3 surface=albedo*(clef+.023f*brosse)+min(reflet,float3(.64f))*fresnel*doux*(acier==3?.09f:.62f);
        if(p.matiere.w<.5f)return half4(half3(surface),1.h);

        // Microrelief dans le repère des pièces. Les stries de l'outil
        // disparaissent à moins d'un pixel, pas de moiré sur le petit écran.
        const float3 local=v.monde-p.centre.xyz;
        const float rainure=local.y*1.32f+local.x*.15f;
        const float empreinte=length(float2(dfdx(rainure),dfdy(rainure)));
        const float grain=(1.f-smoothstep(.70f,2.50f,empreinte))*sin(rainure+.18f*sin(local.x*.79f));
        const float traitement=acier==1?.17f:acier==2?.08f:acier==3?.01f:.12f;
        const float3 cleAtelier=normalize(float3(-sign(local.x)*.46f,-.58f,-.66f));
        const float sol=clamp(dot(n,cleAtelier),0.f,1.f);
        const float3 direction=reflect(-vue,n);
        // Le rayon réfléchi traverse la paroi latérale ; les rails ont
        // réellement leurs centres sur les quatre coins du volume Scene.
        // La proximité au rail s'élargit avec la rugosité (lobe satiné).
        const float cote=direction.x<0.f?-1.f:1.f;
        const float distance=max(0.f,(cote*(c.monde.x-1.f)-v.monde.x)*cote)/
            max(.13f,abs(direction.x));
        const float hauteur=v.monde.y+direction.y*distance;
        const float proximite=min(abs(hauteur-c.monde.y+1.f),abs(hauteur+c.monde.y-1.f));
        const float largeur=52.f+145.f*rugosite+distance*.062f;
        const float ligne=(1.f-smoothstep(.12f,1.22f,proximite/largeur))*
            smoothstep(.06f,.31f,abs(direction.x))/(1.f+distance*.00091f);
        const float retour=.46f+.32f*(1.f-saturate(dot(n,vue)));
        // Les coins du tunnel donnent la couleur ; la condition Confort
        // garde seulement une réponse diffuse neutre, moins lumineuse.
        const float3 rail=c.ambiance.w>.5f?float3(.15f,.17f,.19f):
            min(neon,float3(1.38f))*.76f+float3(.08f,.095f,.13f);
        const float metal=acier==1?1.f:acier==2?.84f:acier==3?.06f:.38f;
        float3 refletUsine=reflet;
        const bool anisotrope=c.ambiance.w<.5f&&acier!=3;
        if(anisotrope){
            // Le brossage linéaire étale le lobe dans une seule direction,
            // pas une alternance peinte d'albédo. Les deux taps conservent
            // la même énergie ; la bande longue suit les stries de la pièce.
            const float3 fil=float3(.112f,1.f,0.f);
            const float3 tangent=fil-n*dot(n,fil);
            const float3 t=dot(tangent,tangent)>.012f?normalize(tangent):normalize(cross(n,float3(0,0,1)));
            const float3 axe=normalize(t-direction*dot(t,direction)+float3(1.e-5f));
            const float ouverture=.052f+.33f*rugosite;
            const float mip=1.05f+rugosite*4.2f;
            const float3 dessus=neons(hdr,normalize(direction+axe*ouverture),mip);
            const float3 dessous=neons(hdr,normalize(direction-axe*ouverture),mip);
            refletUsine=mix(reflet,(dessus+dessous)*.5f,acier==1?.72f:acier==2?.61f:.49f);
        }
        const float3 film=albedo*(.46f+sol*.52f+grain*traitement*doux*(anisotrope?.35f:1.f));
        const float3 ciel=min(refletUsine,float3(.64f))*metal*(.255f+.245f*fresnel)*doux;
        const float3 bord=rail*(.235f+.19f*grain)*metal*ligne*retour*doux;
        // Filet brossé au bord du chanfrein, éclairé par la même source.
        const float3 satine=rail*metal*(acier==1?.116f:.048f)*
            smoothstep(.15f,.83f,1.f-abs(dot(n,vue)))*doux;
        return half4(half3(film+ciel+bord+satine),1.h);
    }
    else if(mat==1){
        // AddFloorInstances d’Unreal : six colonnes et rangées de 220 cm,
        // avec bandes pour les thèmes sans damier. Calcul à position fixe.
        float2 grille=float2((v.monde.x+c.monde.x)/(2*c.monde.x)*6.f,(v.monde.z-p.taille.w)/220.f);
        float2 striesUV=v.monde.xz;
#if defined(RICOCHEY_QA_VOLUME)
        if(p.matiere.w>1.5f){
            grille=float2((v.uvPorte.x+c.monde.x)/(2*c.monde.x)*6.f,v.uvPorte.y/220.f);
            striesUV=v.uvPorte;
        }
#endif
        int colonne=clamp(int(floor(grille.x)),0,5);
        int rangee=max(0,int(floor(grille.y)));
        float motifSol=p.ouvertures[0].rotation.w;
        const bool clair=motifSol>1.5f?(colonne/2+rangee/2)%2==0:
                         motifSol>.5f?(colonne+rangee)%2==0:colonne%3==1;
        const float3 sol=clair?float3(.12,.13,.06)+p.teinte.rgb*float3(.42,.42,.20):
            float3(.055,.062,.085)+p.teinte.rgb*float3(.20,.20,.24);
        const float2 cellule=abs(fract(grille)-.5);
        const float distanceJoint=max(cellule.x,cellule.y);
        const float couture=smoothstep(.485-fwidth(distanceJoint),.5,distanceJoint);
        const float stries=sin(striesUV.x*.16+striesUV.y*.007)*sin(striesUV.y*.19);
        const float rugosite=clamp((clair?.20:.14)+.022*stries+.20*couture,.08,.5);
        const float metal=clair?.58:.74;
        // Pour le reflet et le Fresnel, exprimer le rayon dans la tangente
        // de la dalle. Le miroir horizontal cesse d'être fiable sur les pentes.
        float3 rayonSol=v.monde-c.oeil.xyz;
        float penteSol=0.f;
        if(c.oeil.w>0.f&&c.monde.w>=10.f){
            const float sensSol=floor(c.monde.w*.1f);
            const float gainSol=c.monde.w-sensSol*10.f;
            const float2 axeSol=sensSol<1.5f?float2(1.f,0.f):sensSol<2.5f?float2(0.f,-1.f):sensSol<3.5f?float2(-1.f,0.f):float2(0.f,1.f);
            const float4 dalle=float4(dot(v.monde.xy,axeSol),0.f,v.monde.z,c.oeil.w);
            const float2 cameraSol=float2(dot(c.oeil.xy,axeSol),c.oeil.z);
            const float2 localSol=-vueVoyage(cameraSol,c.oeil.z,dalle,10000.f);
            const float correctionSol=gainSol*(localSol.x-dot(rayonSol.xy,axeSol));
            rayonSol.xy+=axeSol*correctionSol;
            rayonSol.z=mix(rayonSol.z,localSol.y,gainSol);
            penteSol=smoothstep(2.f,85.f,abs(axeSol.y*correctionSol));
        }
        const float3 vue=normalize(rayonSol);
        const float3 F0=mix(float3(.04),sol,metal);
        const float F=pow(1-clamp(abs(dot(n,vue)),0.f,1.f),5.f);
        const float3 env=neons(hdr,reflect(vue,n),rugosite*7.f);
        float3 ref=env*.45;
        if(plan.x<.5&&plan.z>0&&plan.w>0){
            constexpr sampler refletSol(address::clamp_to_edge,min_filter::linear,mag_filter::linear,mip_filter::linear);
            float2 uv=v.clip.xy/plan.zw;
            const float variation=sin(v.monde.x*.044+v.monde.z*.013) * sin(v.monde.z*.09);
            uv.x+=variation*(.0008+rugosite*.004);
            if(intensite>.001f){
                // Le damier garde sa géométrie. Seule sa réflexion ondule.
                float peripherie=smoothstep(.04f,.43f,abs(uv.x-.5f));
                uv.x+=peripherie*intensite*.010f*sin(v.monde.z*.009f-v.monde.x*.021f-phase*3.f);
            }
            const float3 miroir=miroirSol.sample(refletSol,uv,level(.65+rugosite*5.f+couture*1.5)).rgb;
            // Le plan montre les objets réellement rendus, l'environnement
            // assure le repli doux pour la lumière hors du champ.
            const float masque=smoothstep(.50,.54,uv.y)*(1-.42*couture);
            ref=mix(ref,miroir,masque*.82*(1.f-penteSol));
        }
        float abris=1;
        for(int i=0;i<int(contacts.compteur.x);++i){
            float4 e=contacts.empreintes[i];
            float2 u=(v.monde.xz-e.xy)/e.zw;
            float imitation=exp(-dot(u,u)*1.9f);
            abris*=1.f-contacts.parametres[i].x*imitation;
        }
        teinte=sol*(.54+.016*stries-.16*couture)*abris+ref*(F0+(1-F0)*F)*.84*mix(.76,1.f,abris);
        if(c.ambiance.w<.5f){
            const float crete=creteContact(
#if !defined(RICOCHEY_QA_ONDE_AXIALE)
                peauAuRepos(v.monde,p),
#else
                v.monde,
#endif
                environnement);
#if defined(RICOCHEY_QA_ONDE_FRANCHE) || defined(RICOCHEY_QA_ONDE_MONO)
            teinte+=neon*(.28f*crete);
#else
            teinte=teinte*(1.f+.17f*crete)+neon*(.082f*crete);
#endif
            if(projectionSol.w>.5f&&plan.x<.5f)
                teinte+=nuancierProjection(v.monde.xz,projectionSol,c.monde.x,projectionSol.x-c.oeil.z,couture);
        }
    } else if(mat<=3){
        float3 uDir=abs(n.x)>.7?float3(0,0,1):float3(1,0,0);
        float3 vDir=abs(n.y)>.7?float3(0,0,1):float3(0,1,0);
        float2 uv=mat==2?v.uvPorte*p.matiere.x:surfaceUV(v.monde,n,p.taille.w,p.matiere.x);
        if(mat==0){
            uv=paroiUV(v.monde,n,c.monde.xy,p.taille.w,p.ouvertures[0].cadre.x,p.matiere.x);
            uDir=float3(0,0,1);
            vDir=abs(n.x)>.7f?float3(0,1,0):float3(1,0,0);
        }
        const bool manche=mat==2&&v.tangentePorte.w>.5f;
        if(mat==2){
            uDir=v.tangentePorte.xyz;
            vDir=manche?float3(0,0,1):float3(0,1,0);
        }
        float onde=0.f, crete=0.f, ramifications=0.f;
#ifdef RICOCHEY_TRIP
        // Dans l'essai des trips l'onde d'impact est un frisson (kTripOndeImpact, Trip.metal).
        const float forceOnde=trip.reglages.z>.5f?kTripOndeImpact:1.f;
#else
        const float forceOnde=1.f;
#endif
        if(mat==0&&c.ambiance.w<.5f){
            for(int index=0;index<2;++index){
                const float4 front=index==0?environnement.onde:environnement.ondeBis;
                const float4 locale=phaseImpact(
#if !defined(RICOCHEY_QA_ONDE_AXIALE)
                    peauAuRepos(v.monde,p),
#else
                    v.monde,
#endif
                    front);
                onde+=locale.x;crete+=locale.y;
                // Avant le front (et après sa traînée), aucune lumière ni
                // même évaluation du motif. L'effet ne bouge aucun sommet.
                if(locale.z>.001f)
                    ramifications=max(ramifications,locale.z*arbreImpact(v.monde,n,front));
                const float signature=.75f+.43f*clamp(environnement.optique.y,0.f,1.3f);
                uv+=float2(.27f,.071f)*locale.x*signature*forceOnde;
            }
            onde=clamp(onde,-1.f,1.f)*forceOnde;crete=saturate(crete)*forceOnde;ramifications*=forceOnde;
        }
        float2 xy=relief.sample(repeatTex,uv).rg*2-1;
        // La tôle est brossée, pas cannelée : calmer la normale fine à
        // mesure qu'un motif devient plus petit à l'écran. L'onde 3D garde
        // son énergie séparée et ne blanchit pas le matériau au repos.
        const float empreinte=mat<=2?max(length(dfdx(uv)),length(dfdy(uv))):0.f;
        const float finesse=1.f-smoothstep(.03f,.20f,empreinte);
        xy*=mat==0?mix(.38f,.94f,finesse):manche?.62f:mat==2?mix(.52f,1.f,finesse):1.f;
        if(mat==0)xy+=float2(.30f,.11f)*onde; // relief à l'échelle de la dalle, sans toucher à la géométrie des portes
        float z=sqrt(max(.035f,1.f-dot(xy,xy)));
        float3 N=normalize(n*z+xy.x*uDir+xy.y*vDir);
        float eclairement=1.f;
        if(mat==2) {
            // FarScale / NearScale et atténuation du pawn Unreal.
            const float profondeur=saturate(1-(p.centre.z-c.monde.z)/3400.f);
            eclairement=mix(.68f,.98f,profondeur*profondeur);
        }
        const float3 base=couleur.sample(repeatTex,uv).rgb*p.teinte.rgb*eclairement;
        const float4 masque=orme.sample(repeatTex,uv);
        float2 coin=max(c.monde.xy-abs(v.monde.xy),0.f);
        float3 versOeil=normalize(c.oeil.xyz-v.monde);
        const float poidsMetal=smoothstep(.8f,1.f,p.matiere.z);
        const float metal=clamp(masque.b*p.matiere.z,0.f,1.f);
        const float rugosite=clamp(masque.g*(mat==0?.68f:p.matiere.y*mix(1.f,.42f,poidsMetal))*(1.f-.22f*trace.x),.065f,1.f);
        const float ambient=mix(1.04f,.34f,poidsMetal);
        const float3 F0=mix(float3(.04),base,metal);
        const float refletF=pow(1-clamp(abs(dot(N,versOeil)),0.f,1.f),5.f);
        const float3 F=F0+(1-F0)*refletF;
        const float3 lampe=normalize(float3(.18,-.60,-.78));
        const float spec=pow(max(0.f,dot(reflect(-versOeil,N),lampe)),mix(125.f,4.f,rugosite));
        const float diffuse=.17+.47*max(0.f,abs(dot(N,lampe)));
        const float3 rail=eclatRail(v.monde,N,versOeil,c.monde.xy,rugosite,F)*neon;
        const float3 versPad=environnement.raquette.xyz-v.monde;
        const float d2=dot(versPad,versPad);
        const float pad=max(0.f,dot(N,versPad))*rsqrt(max(1.f,d2))*
            environnement.raquette.w/(1.f+d2/46000.f);
        const float3 local=rail*(manche?.24f:1.f)+environnement.glow.rgb*.20f*pad;
        teinte=(base*(1-metal)*diffuse+local*mix(.38f+base,float3(1.f),metal))*masque.r;
        teinte+=base*(ambient*.82f+masque.a*p.matiere.w)*mix(.55f,1.f,masque.r);
        const float3 ciel=neons(hdr,reflect(-versOeil,N),rugosite*7.f);
        teinte+=F*(.22+.77*spec)*(.72+.13*c.ambiance.y)*(manche?.45f:1.f);
        // Sur une paroi, le jeu normal au mur est nul par définition :
        // la pénombre vient du raccord mesuré dans le plan du panneau.
        const float distanceJoint=mat==0?(abs(n.x)>.7f?coin.y:coin.x):
                                              min(coin.x,coin.y);
        const float bandeAO=mat==0?.87f-.21f*exp(-distanceJoint/29.f):
                                     1.f-.28f*exp(-distanceJoint/26.f);
        float appui=1.f;
        if(mat==0&&contacts.appuis.w>0){
            const float3 d=abs(contacts.appuis.xyz-v.monde.z)/92.f;
            const float3 ombre=select(float3(0),contacts.poidsAppuis.xyz/(1.f+d*d),float3(0,1,2)<contacts.appuis.w);
            appui=1.f-.36f*max(ombre.x,max(ombre.y,ombre.z));
        }
        teinte=(teinte+F*ciel*(manche?.11f:.30f))*bandeAO*appui;
        // Matériau original à relief et couches de profondeur (strates internes
        // décalées par parallaxe de vue, filtrées par fwidth, coupées en qualité basse).
        if((mat==0||mat==1)&&environnement.atmosphere.w<1.5f){
            const float3 vueTang=float3(dot(versOeil,uDir),dot(versOeil,vDir),max(.32f,abs(dot(versOeil,N))));
            const float2 uvProf=uv-(vueTang.xy/vueTang.z)*.022f;
            const float aaStrate=clamp(max(length(dfdx(uvProf)),length(dfdy(uvProf)))*3.4f,.015f,.60f);
            const float coupeFinesse=(1.f-smoothstep(.045f,.17f,aaStrate))*smoothstep(.24f,.58f,abs(dot(versOeil,N)));
            if(coupeFinesse>.005f){
                const float strate=sin(uvProf.x*14.f+1.2f*sin(uvProf.y*7.f))*cos(uvProf.y*11.f);
                const float fissureProf=1.f-smoothstep(.025f,.075f+aaStrate,abs(fract(uvProf.x*3.2f+.15f*sin(uvProf.y*5.f))-.5f));
                const float profondeurCouche=(.048f*strate+.082f*fissureProf)*coupeFinesse*(1.f-rugosite*.55f);
                teinte+=mix(base,neon,.26f)*profondeurCouche*bandeAO*appui;
            }
        }
        if(mat==0){
            const float3 nuance=mix(neon,environnement.chroma.rgb,.30f*arcade.x);
#if defined(RICOCHEY_QA_IMPACT_VIF_ON)
            if(c.ambiance.w<.5f&&plan.x<.5f){
                const float3 repos=peauAuRepos(v.monde,p);
                const float vif=max(amorceChoc(repos,p,c.monde.x,environnement.onde),
                                    amorceChoc(repos,p,c.monde.x,environnement.ondeBis));
                // Éclat de matière, jamais source lumineuse ou flash écran.
                teinte+=mix(nuance,float3(.90f,.83f,.66f),.50f)*(.91f*vif);
            }
#endif
#if defined(RICOCHEY_QA_ONDE_FRANCHE) || defined(RICOCHEY_QA_ONDE_MONO)
            teinte+=nuance*crete*.52f;
#if !defined(RICOCHEY_QA_ONDE_MONO)
            teinte+=mix(neon,float3(.44f,.83f,1.f),.24f)*(.38f*crete);
#endif
            teinte*=1.f+.17f*ramifications;
            teinte+=nuance*.34f*ramifications;
#else
            // Brillance de la matière mouillée/usinée, pas un trait posé
            // par-dessus le décor : les creux gardent la texture intacte.
            teinte*=1.f+(.28f+.24f*spec)*crete+.09f*ramifications;
            teinte+=nuance*(.23f*crete+.13f*ramifications)*bandeAO*appui;
#endif
        }
#if !defined(RICOCHEY_QA_ONDE_AXIALE)
        // Le même front est visible depuis le contact de la bille sur la
        // porte ou l'obstacle, pas depuis une deuxième origine sur un rail.
        if((mat==2||mat==3)&&c.ambiance.w<.5f)
#if defined(RICOCHEY_QA_ONDE_MONO)
            teinte+=neon*(.28f*creteContact(v.repos,environnement));
#elif defined(RICOCHEY_QA_ONDE_FRANCHE)
            teinte+=mix(neon,float3(.34f,.78f,1.f),.24f)*(.38f*creteContact(v.repos,environnement));
#else
        {
            // Le liseré n'existe que sur les vrais fragments de la surface.
            // La lèvre et toutes les coupes, même les ouvertures multiples,
            // gardent une réflexion assourdie ancrée à leur vraie normale.
#ifdef RICOCHEY_TRIP
            const float crete=creteContact(v.repos,environnement)*(trip.reglages.z>.5f?kTripOndeFace:1.f);
#else
            const float crete=creteContact(v.repos,environnement);
#endif
            const float incidence=manche?(.26f+.18f*abs(n.z)):(.46f+.54f*abs(n.z));
            const float prise=crete*incidence*(.70f+.30f*masque.r);
            teinte*=1.f+(.34f+.22f*spec)*prise;
            teinte+=mix(neon,base,.33f)*(.24f*prise);
        }
#endif
#endif
        if(manche){
            const float a=clamp(v.monde.z-p.centre.z,0.f,p.angles.w);
            const float distanceBord=min(a,p.angles.w-a);
            // La coupe reste dans l'épaisseur de la cloison. Pas de
            // lèvre lumineuse qui ferait lire un deuxième cadre à l'arrière.
            const float peau=1.f-smoothstep(0.f,13.f,a);
            teinte*=1.f-.37f*smoothstep(0.f,155.f,distanceBord);
            // Léger satiné du côté d'entrée uniquement ; même matériau,
            // non émissif. L'arrière reste en retrait sans liseré ajouté.
            teinte+=teinte*.085f*peau;
        }
        if(mat==2){
            if(manche&&p.ouvertures[0].rotation.w>.5f){
                // Deux demi-coquilles de métal sur la manche réelle.
                // La normale de la face avant et la découpe du sas ne
                // sont jamais modifiées ; aucun embout ne masque le trou.
                const Passage trou=p.ouvertures[1];
                const float2 xy=float2(v.monde.x,-v.monde.y)-trou.cadre.xy;
                const float2 locale=float2(dot(trou.rotation.xy,xy),dot(float2(-trou.rotation.y,trou.rotation.x),xy));
                const float2 radial=locale/max(trou.cadre.zw,float2(1.f));
                const float longueur=max(.001f,length(radial));
                const float2 e=radial/longueur;
                const float longitudinal=saturate((v.monde.z-p.centre.z)/max(1.f,p.angles.w));
                const float angle=atan2(e.y,e.x);
                const float t=cos(floor((angle+M_PI_F*.111111f)*2.864789f)*.34906585f);
                const float arc=smoothstep(.22f,.66f,abs(e.y));
                const float interieur=smoothstep(.03f,.105f,longitudinal)*(1.f-smoothstep(.79f,.97f,longitudinal))*
                    (1.f-smoothstep(.035f,.09f,abs(longueur-1.f)));
                const float joint=1.f-smoothstep(.012f,.032f,abs(longitudinal-(.36f+.17f*abs(e.x))));
                const float3 bronze=float3(.31f,.218f,.124f)*(.64f+.36f*t);
                const float3 acier=float3(.12f,.18f,.211f)*(.89f+.11f*t);
                const float3 cuivre=mix(acier,bronze,arc*(e.y<0.f?.86f:.45f));
                teinte=mix(teinte,cuivre,interieur*.61f);
                teinte*=1.f-.26f*joint*interieur;
            }
            const float4 tempo=p.ouvertures[0].cadre;
            const float fermeture=max(-tempo.w,0.f), ouverture=max(tempo.w,0.f);
            const float proche=1.f-smoothstep(1700.f,4900.f,vueZ);
            constant Passage& trou=p.ouvertures[1];
            if((tempo.z+abs(tempo.w))>.002f&&proche>0.f&&min(trou.cadre.z,trou.cadre.w)>5.f){
                const float2 q=v.monde.xy-trou.cadre.xy;
                const float2 direction=manche?n.xy:q*rsqrt(max(dot(q,q),1.f));
                const float alignement=saturate(.5f+.5f*dot(direction,tempo.xy));
                const float attention=tempo.z*alignement*alignement+.95f*fermeture+.53f*ouverture;
                const float3 ton=mix(neon,float3(1.f,.43f,.12f),.82f*fermeture);
                // Une réflexion sur la dalle, pas une ligne ni une pièce
                // ajoutée. La zone teintée suit le contour déjà découpé.
                float facteur=0.f;
                if(manche)facteur=1.f-smoothstep(3.f,34.f,v.monde.z-p.centre.z);
                else if(abs(n.z)>.9f&&v.monde.z-p.centre.z<1.f)
                    facteur=1.f-smoothstep(0.f,29.f,max(0.f,distanceDecoupe(v.monde.xy,trou)));
                teinte+=ton*(attention*proche*facteur*(c.ambiance.w>.5f?.14f:.49f));
            }
        }

    } else if(mat==4){
        // Rayon réfléchi du point visible vers les véritables dimensions du tunnel.
        // La bille et le plan du sol ont des reflets distincts. Sur la bille,
        // on échantillonne la matière réellement touchée par le rayon.
#ifdef RICOCHEY_TRIP
        const float3 vue=normalize(v.monde-oeilTrip);
#else
        const float3 vue=normalize(v.monde-c.oeil.xyz);
#endif
        const float3 r=reflect(vue,n);
        float tx=abs(r.x)<.0001f?1e6f:((r.x<0?-1.f:1.f)*c.monde.x-v.monde.x)/r.x;
        float ty=abs(r.y)<.0001f?1e6f:((r.y<0?-1.f:1.f)*c.monde.y-v.monde.y)/r.y;
        tx=tx>0?tx:1e6f;ty=ty>0?ty:1e6f;
        const float distance=min(tx,ty);
        const float3 q=v.monde+r*min(distance,8500.f);
        const float3 normale=tx<ty?float3(1,0,0):float3(0,1,0);
        const int secteur=tranche(environnement,q.z);
        const float2 uv=paroiUV(q,normale,c.monde.xy,secteur?environnement.sections.x:0.f,
            environnement.neon[secteur].w,environnement.mat[secteur].x);
        const float3 mur=(secteur?couleurB.sample(repeatTex,uv,level(1)).rgb:couleurA.sample(repeatTex,uv,level(1)).rgb)
            *environnement.tint[secteur].rgb;
        const float2 coin=max(c.monde.xy-abs(q.xy),0.f);
        const float hv=exp(-max(coin.x,coin.y)/17.f);
        const float3 lumiere=mur*(tx<ty?.55:.83)+environnement.neon[secteur].rgb*(.035+1.6*hv);
        const float3 ciel=neons(hdr,r,0.35);
        const float3 tunnel=mix(float3(.018,.021,.04),lumiere,exp(-distance*.00028));
        teinte=tunnel*.58+ciel*float3(.96,.97,1)*.42;
#ifndef RICOCHEY_TRIP
        // Les trois positions sont celles de BallKey/Rim/Fill dans Unreal.
        // Le rayon apparent du reflet est calculé ici, sans Lumen.
        const float g=c.ambiance.w>.5?0.f:1.15f*c.projection.w;
        const float3 cle=float3(-112+sin(g)*28,-126-cos(g*.83)*20,-155);
        const float3 contour=float3(105+cos(g*.91)*24,92-sin(g*1.07)*18,122);
        const float3 remplissage=float3(150+cos(g*.72)*30,10-sin(g*.76)*26,-28);
        const float3 d=v.monde-p.centre.xyz;
        const float ks=dot(normalize(cle-d),r),rs=dot(normalize(contour-d),r),fs=dot(normalize(remplissage-d),r);
        teinte+=float3(.86,.94,1)*smoothstep(.894,.966,ks)*1.04;
        teinte+=mix(neon,float3(.70,.82,1),.24)*smoothstep(.921,.982,rs)*.66;
        teinte+=mix(float3(1,.34,.64),neon,.28)*smoothstep(.828,.956,fs)*.39;
#endif
    } else if(mat==14){
        const float feuille=v.uvPorte.x;
        const float nervure=saturate(v.uvPorte.y);
        const float3 lampe=normalize(float3(.21f,-.89f,-.39f));
        const float soleil=.43f+.59f*abs(dot(n,lampe));
        // Translucidité de la feuille et nervure douce, sans transparence
        // géométrique : deux passes et tri des feuilles restent inutiles.
        const float3 tige=float3(.21f,.105f,.041f)*(.66f+.18f*abs(n.y));
        const float3 cire=mix(p.teinte.rgb*.57f,p.teinte.rgb*1.23f,nervure);
        teinte=mix(tige,cire*(.93f+.13f*max(0.f,-dot(n,lampe))),feuille)*soleil;
        teinte+=float3(.07f,.13f,.012f)*feuille*nervure*nervure;
        if(p.matiere.x>.5f){
            const float pigment=clamp(nervure-.18f,0.f,.67f);
            const float3 T=normalize(c.oeil.xyz-v.monde);
            const float face=abs(dot(n,lampe));
            const float3 feuilleCire=mix(float3(.73f,.92f,1.14f),float3(1.36f,1.05f,.69f),pigment);
            const float nervureFine=smoothstep(.57f,.86f,nervure);
            const float eclat=powr(max(.0001f,abs(dot(normalize(T+lampe+float3(0,0,.001f)),n))),18.f);
            const float3 feuilles=feuilleCire*p.teinte.rgb*(.43f+.59f*face)+
                .068f*eclat*float3(.87f,1.f,.72f)+.029f*nervureFine*float3(.62f,.91f,.38f);
            const float3 relatif=v.monde-p.centre.xyz;
            const float rainure=sin(relatif.x*.43f+relatif.z*.38f+.46f*sin(relatif.y*.11f));
            const float grain=.8f+.17f*rainure+.025f*sin(relatif.z*2.1f+relatif.y*.50f);
            const float pixels=fwidth(relatif.x)+fwidth(relatif.z);
            const float3 bois=float3(.12f,.077f,.043f)*(.45f+.55f*face)*mix(grain,.84f,smoothstep(1.5f,6.f,pixels));
            teinte=mix(bois,feuilles,feuille);
        }
    } else if(mat==13){
        const bool flanc=abs(n.x)>.7f;
        const float2 ecran=flanc?(v.monde.zy-p.centre.zy)/p.taille.zy:(v.monde.xy-p.centre.xy)/p.taille.xy;
        const float2 uv=clamp(ecran+.5f,0.f,1.f);
        const float2 a=uv-.5f;
        const float grille=max(abs(fract(a.x*7.f)-.5f),abs(fract(a.y*6.f)-.5f));
        const float maillage=smoothstep(.44f,.49f,grille);
        const float onde=1.f-smoothstep(.045f,.11f,abs(a.y-.13f*sin(a.x*9.f+c.projection.w)));
        const float verre=1.f-smoothstep(.31f,.70f,length(a));
        teinte=p.teinte.rgb*(.082f+verre*(.14f+.23f*maillage+.56f*onde));
        teinte+=float3(.09f,.15f,.22f)*smoothstep(.38f,.48f,abs(a.x));
    } else if(mat==7){
        const bool capsule=p.matiere.x>.5f;
        const float2 uv=v.uvPorte;
        const float3 V=normalize(c.oeil.xyz-v.monde);
        const float3 reflet=neons(hdr,reflect(-V,n),1.8f);
        const float NdotV=saturate(dot(n,V));
        const float limbe=1.f-NdotV;
        const float3 papier=capsule?mix(float3(.92f,.88f,.79f),p.teinte.rgb,smoothstep(-.035f,.025f,uv.x)):
            mix(p.teinte.rgb,float3(.94f,.93f,.87f),.46f);
        const float joint=capsule?(1.f-smoothstep(.008f,.042f,abs(uv.x))):
            (1.f-smoothstep(.025f,.072f,abs(uv.x)))*smoothstep(.55f,.94f,abs(n.z));
        const float3 key=normalize(float3(-.39f,-.61f,-.69f));
        const float lumiere=.37f+.63f*saturate(dot(n,key));
        float signature=0.f;
        if(capsule){
            const float lettre=p.matiere.y;
            const float barre=sin(uv.x*47.f+lettre*.29f);
            signature=(1.f-smoothstep(.09f,.30f,abs(uv.y)))*smoothstep(.25f,.80f,uv.x)*(.5f+.5f*barre);
        }
        teinte=papier*(lumiere+.18f)*(1.f-.27f*joint-.16f*signature)+reflet*(.16f+.40f*limbe*limbe);
#ifdef RICOCHEY_TRIP
        if(p.matiere.w>.5f){
            // Enfer : la même capsule, noire et vernie. Un coeur rouge sombre bat au
            // travers : deux coups rapprochés puis un silence, en fondu, jamais un éclair.
            const float u=fract(c.projection.w*.92f);
            const float bat=c.ambiance.w>.5f?.45f:exp(-pow((u-.12f)/.075f,2.f))+.62f*exp(-pow((u-.36f)/.095f,2.f));
            const float dedans=smoothstep(.80f,.995f,NdotV)*(1.f-smoothstep(.06f,.36f,abs(uv.x)));
            teinte=float3(.010f,.007f,.009f)*(lumiere+.3f)+reflet*(.05f+.34f*limbe*limbe)
                  +float3(.62f,.050f,.034f)*(.20f+.80f*bat)*(.80f*dedans+.34f*joint);
        }
#endif
        const int forme=int(p.matiere.z);
        if(forme==2||forme==3){
            // Comprimés fictifs moulés : rainure sur la face du rond,
            // empreinte géométrique sur l'hexagone. Aucun texte ni marque.
            const float2 q=uv;
            const float grille=max(abs(q.x),abs(q.y)*.86f);
            const float gravure=forme==2?joint:
                (1.f-smoothstep(.011f,.027f,abs(grille-.175f)))*smoothstep(.38f,.84f,NdotV);
            teinte*=1.f-.24f*gravure;
            teinte=mix(teinte,teinte*.88f+float3(.047f,.051f,.048f),limbe*.45f);
        }else if(forme==4){
            // Fiole : corps ambré/teinté, bague et bouchon distincts.
            const float couvercle=smoothstep(.28f,.36f,uv.x);
            const float bague=1.f-smoothstep(.02f,.062f,abs(uv.x+.14f));
            const float3 verre=mix(p.teinte.rgb*.57f,float3(.66f,.88f,.95f),limbe*.57f);
            teinte=mix(verre*(.46f+.66f*lumiere)+reflet*(.18f+.36f*limbe),
                       float3(.52f,.59f,.61f)*lumiere+reflet*.22f,max(couvercle,bague));
        }else if(forme==5){
            const float ceinture=1.f-smoothstep(.062f,.100f,abs(uv.x));
            const float variation=.69f+.27f*saturate(dot(n,key))+.17f*limbe;
            teinte=p.teinte.rgb*variation*(1.f-.32f*ceinture)+reflet*(.19f+.26f*limbe);
        }
    } else if(mat==10){
        const float3 rayon=normalize(v.monde-c.oeil.xyz);
        const float r=length(cross(p.centre.xyz-c.oeil.xyz,rayon))/max(.5f*p.taille.x,.001f);
        if(r>=1.f)discard_fragment();
        teinte=p.teinte.rgb*(1.f-.55f*smoothstep(.22f,1.f,r));
    } else if(mat==11||mat==12){
        teinte=p.teinte.rgb;
    } else if(mat==9||mat==5) {
        teinte=mix(p.teinte.rgb,float3(.96,.97,1),mat==9?.27:.16);
        if(mat==9)teinte*=1.f+.24f*battement(environnement.rythme);
#if defined(RICOCHEY_QA_ONDE_AXIALE)
        if(mat==9&&environnement.sections.w>.001f){
            const float amplitude=environnement.sections.w;
            const float distance=abs(v.monde.z-environnement.sections.z);
            const float onde=310.f*(1.f-sqrt(amplitude));
            const float remanence=(1.f-smoothstep(36.f,160.f,abs(distance-onde)))*amplitude;
            teinte+=neon*(.43f*remanence);
        }
#else
        if(mat==9&&c.ambiance.w<.5f)
#if defined(RICOCHEY_QA_ONDE_FRANCHE) || defined(RICOCHEY_QA_ONDE_MONO)
            teinte+=neon*(.24f*creteContact(v.repos,environnement));
#else
            teinte+=neon*(.10f*creteContact(v.repos,environnement));
#endif
#endif
    } else {
        teinte*=.42+.58*abs(dot(n,normalize(float3(-.5,-.7,-.6))));
    }
#ifdef RICOCHEY_TRIP
    if((mat==5||mat==6)&&p.ouvertures[1].rotation.w>.5f){
        const float3 vers=normalize(oeilTrip-v.monde);
        const float t=trip.confort>.5f?0.f:trip.horloge;
        if(mat==5)teinte=mb_cadre(v.monde,n,vers,p,t);
        else{
            const float4 verre=mb_vitre(v.monde,n,vers,p,t);
            teinte=verre.rgb;
            alpha=verre.a;
        }
    }
    // Le verre emporte avec lui le point du renvoi. Crête claire et
    // creux sombre ont le même profil, sans éclair de la dalle entière.
    if(mat==6&&p.ouvertures[0].cadre.w==1.f&&c.ambiance.w<.5f){
        const float4 vague=p.ouvertures[0].cadre;
        const float u=length(v.monde.xy-p.centre.xy-vague.xy)-vague.z*350.f;
        const float eau=sin(.177f*u)*exp(-abs(u+15.f)*.035f)*(1.f-smoothstep(.15f,.97f,vague.z));
        teinte=mix(teinte,float3(.005f,.06f,.15f),max(-eau,0.f));
        teinte+=float3(.78f,1.3f,1.42f)*max(eau,0.f);
        alpha=min(.64f,alpha+.43f*abs(eau));
    }
#endif
    if(mat==3&&p.ouvertures[1].rotation.w>.5f){
        // Céramique de la cloison du Déphaseur. Le joint et le rectangle
        // embouti appartiennent à chaque brique, sans masque d'ouverture.
        const float3 q=(v.monde-p.centre.xyz)/max(p.taille.xyz,float3(1.f));
        const float e=max(abs(q.x),abs(q.y));
        const float joint=smoothstep(.417f,.492f,e)*abs(n.z);
        const float gravure=smoothstep(.26f,.275f,e)*(1.f-smoothstep(.293f,.305f,e))*abs(n.z);
        const float biseautage=smoothstep(.395f,.429f,e)*(1.f-smoothstep(.455f,.484f,e))*abs(n.z);
        teinte*=1.f-.46f*joint-.18f*gravure;
        teinte+=p.teinte.rgb*(.16f*biseautage+.085f*gravure);
    }
    if(impact.position.w>.0001f&&mat<=3){
        const float3 delta=impact.position.xyz-v.monde;
        const float d=length(delta);
        const float atteinte=1.f-smoothstep(0.f,max(.001f,impact.teinte.w),d);
        const float inclinaison=.18+.82*abs(dot(n,delta/max(d,1.f)));
        const float attenuation=1.f+dot(delta,delta)/90000.f;
        teinte+=impact.teinte.rgb*(impact.position.w*.48f*atteinte*atteinte*inclinaison/attenuation);
    }
    if(mat==8&&p.matiere.w<-31.5f){
        const float3 regard=normalize(c.oeil.xyz-v.monde);
        const float3 source=normalize(float3(-sign(v.monde.x)*.71f,-.35f,-.55f));
        const float biais=.5f+.5f*sin(v.monde.z*.008f+v.uvPorte.x*.92f+2.f*n.y-vision.dose.y*.73f);
        const float3 teintePierre=mix(float3(.068f,.78f,.69f),float3(.74f,.95f,.30f),biais*biais);
        const float eclat=powr(max(.0001f,saturate(dot(n,normalize(source+regard)))),21.f);
        teinte=(.35f+.72f*abs(dot(n,source)))*teintePierre+eclat*float3(.91f,1.05f,.83f);
    }else if(mat==8&&p.matiere.w<-30.f){
        const float3 oeil=normalize(c.oeil.xyz-v.monde);
        const float3 lampe=normalize(float3(-.25f,-.41f,-.91f));
        const float eclat=pow(saturate(dot(n,normalize(lampe+oeil))),18.f);
        const float ton=.5f+.5f*sin(v.uvPorte.x*13.f+vision.dose.y*.7f);
        teinte=(.38f+.52f*abs(dot(n,lampe)))*mix(float3(.20,.05,.27),float3(1.02,.37,.62),ton)
              +eclat*float3(.88,.52,.33);
    }
    const float4 atmos=environnement.atmosphere;
    const bool profondeur=atmos.w>.5f;
    const float densite=profondeur?atmos.x*(1.f+9.f*atmos.y):(c.ambiance.x>.5f?.0016f:.00022f);
    const float brume=clamp(exp(-vueZ*densite),.54f,1.f);
    float3 air=float3(.030,.026,.055);
    if(profondeur&&mat<10){
        // Pas de voile blanc : l'éclairage du matériau décroît au loin,
        // mais les liserés restent lisibles et la brume reprend la tranche.
        const float recul=smoothstep(1550.f,6700.f,vueZ);
        const float reculLigne=mat==9?.35f:1.f;
        teinte*=mix(1.f,atmos.z,recul*reculLigne);
        air=mix(air,.008f+neon*.055f,recul*.72f);
    }
    const bool cloisonVision=mat==2&&v.tangentePorte.w<.49f;
    const bool solideVision=mat==3||cloisonVision;
    if((mat<=1||solideVision)&&vision.dose.x>.001f&&int(vision.dose.z)%8<4){
        // Nouvelle lumière en espace monde. Pas de voile posé sur l’écran :
        // la profondeur, les normales déplacées et les matières la modulent.
        const float3 prismesA[4]={float3(.97,.15,.63),float3(.91,.34,.06),
                                  float3(.49,.13,.98),float3(.10,.80,.62)};
        const float3 prismesB[4]={float3(.10,.50,1),float3(.46,.13,.87),
                                  float3(.12,.83,.94),float3(.71,.91,.16)};
        const int genre=clamp(int(vision.dose.z)%4,0,3);
        const float flux=.5f+.5f*sin(v.monde.z*.0046f-vision.dose.y*.92f+
                                    1.65f*v.monde.x/max(c.monde.x,1.f));
        const bool damier=vision.dose.z>=56.f;
        const bool voute=vision.dose.z>=48.f&&!damier;
        const bool dub=vision.dose.z>=40.f&&!damier&&!voute;
        const bool fractal=vision.dose.z>=32.f&&!dub;
        const bool bleu=vision.dose.z>=24.f&&!fractal;
        const bool rouge=vision.dose.z>=16.f&&!bleu;
        const bool conte=vision.dose.z>=8.f&&!rouge&&!bleu;
        const float tresse=.5f+.5f*cos(v.monde.z*.0061f+
                            7.4f*v.monde.y/max(c.monde.y,1.f)-vision.dose.y*.64f);
        const float3 pigment=damier?mix(float3(.45f,.13f,.01f),float3(1.f,.67f,.18f),flux):
            voute?mix(float3(.055f,.19f,.32f),float3(.70f,.89f,.99f),.51f*flux+.49f*tresse):
            dub?mix(float3(.025f,.43f,.12f),float3(.65f,.91f,.17f),
                                       smoothstep(.20f,.90f,.65f*tresse+.35f*flux)):
            fractal?mix(float3(.016f,.47f,.44f),float3(.77f,.89f,.40f),flux):
            bleu?mix(float3(.055,.15,.57),float3(.63,.91,1.),flux*flux):
            rouge?mix(float3(.43,.025,.048),float3(1.,.47,.075),flux*flux):
            conte?mix(float3(.14,.08,.23),float3(1.,.80,.65),flux):
            mix(prismesA[genre],prismesB[genre],flux);
        const float niveau=clamp(dot(max(teinte,0.f),float3(.2126,.7152,.0722)),.04f,.78f);
        const float irisation=.47f+.25f*abs(n.z)+.18f*flux;
        if(!solideVision){
            teinte=mix(teinte,pigment*(.28f+niveau*1.35f),saturate(vision.dose.x*irisation));
        }else{
            // Vagues de relief éclairées sur la matière à sa profondeur
            // réelle. Pas de changement du clip/stencil, ni du chanfrein
            // intérieur du sas, donc l'ouverture, le contact et la boule
            // occultée sont vrais même au maximum du mirage.
            const float3 q=v.monde;
            const float d=distance(q,c.oeil.xyz);
            const float visible=smoothstep(85.f,250.f,d)*(1.f-smoothstep(4300.f,6800.f,d));
            float a=q.x*.020f+q.y*.015f+q.z*.006f-1.10f*vision.dose.y;
            float b=q.y*.027f-q.x*.011f-q.z*.009f+.72f*vision.dose.y;
            if(dub){
                const float2 uv=q.xy/max(c.monde.xy,float2(1.f));
                const float k=.91f*(q.z*.0037f)-.56f*(vision.dose.y*.91f);
                const float2 rubans=phaseTresseDub(uv.x,uv.y,k);
                // Double tresse à échelle du passage, avec une cannelure
                // plus fine dans la matière. Aucun volume ajouté aux sas.
                a=2.4f*rubans.x;b=2.4f*rubans.y;
            }
            const float t=sin(a)*.56f+sin(b)*.29f+sin(a*2.07f+b*.62f)*.15f;
            const float S=saturate(vision.dose.x*visible);
            const float3 tangent=normalize(float3(1.f,.10f,.23f)-n*dot(n,float3(1.f,.10f,.23f))+.001f);
            const float3 bitangent=cross(n,tangent);
            const float3 nv=normalize(n+S*(tangent*cos(a)*.48f+bitangent*cos(b)*.31f));
            const float lampe=.35f+.65f*abs(dot(nv,normalize(float3(-.41f,-.37f,-.83f))));
            const float ombre=.54f+.44f*smoothstep(-.8f,.78f,t);
            float3 pierre=pigment*(.20f+lampe*(.33f+.80f*niveau))*ombre;
            if(dub){
                // Une seule créne­lure claire et une ombre sur son revers,
                // éclairées depuis un côté du vrai passage. Renforcer le
                // contraste local sans relever l'exposition ni ajouter
                // d'oscillation, de decal ou de déplacement de bord.
                const float relief=smoothstep(-.44f,.56f,t);
                const float rasant=smoothstep(.22f,.80f,lampe);
                const float crete=relief*(.37f+.63f*rasant);
                const float3 ombreDub=pigment*(.18f+.36f*niveau);
                const float3 lumiereDub=mix(pigment,float3(.60f,.76f,.34f),.30f)*
                    (.54f+.59f*niveau);
                pierre=mix(ombreDub,lumiereDub,crete);
            }
            teinte=mix(teinte,pierre,S*(cloisonVision?.69f:.81f));
        }
    }
    const int gravure=sculpture(vision.dose.z);
    if(gravure!=0&&vision.dose.x>.001f&&int(vision.dose.z)%8<4&&(mat<=1||solideVision)){
        teinte=matiereVision(teinte,v.repos,n,gravure,vision.dose.y,vision.dose.x,
                             v.repos.z-c.oeil.z,mat<=1,p.taille.x<=5.f);
        teinte*=1.f+v.rasantVision;
    }
    if(trace.x>.001f){
        // Seulement paroi/voûte. La tôle, la pénombre et le miroir restent
        // le support physique ; aucune modification de profondeur.
        const float clair=clamp(dot(max(teinte,0.f),float3(.2126,.7152,.0722)),.04f,.6f);
        const float coinVu=.70f+.30f*abs(dot(n,normalize(c.oeil.xyz-v.monde)));
        teinte=mix(teinte,teinte*float3(.72f,1.04f,.84f),trace.x*.66f);
        teinte+=float3(.035f,.46f,.19f)*trace.x*(.52f+.42f*clair)*coinVu+
                float3(.065f,.27f,.10f)*trace.y*coinVu;
    }
    if(mat<=1)teinte=eclairerNervure(teinte,v.nervures,environnement.pulsation);
#ifdef RICOCHEY_TRIP
    // Tout le couloir se transforme, onde après onde. La boule (4), la vitre
    // (5, 6), les objets à prendre (7), les étincelles et les fissures restent
    // tels quels : ils doivent rester les plus lisibles.
    if(mat<=3)teinte=teinte*(1.f+.18f*ride)+float3(.025f,.055f,.065f)*max(ride,0.f);
    if(trip.reglages.x>.5f&&mat!=4&&mat!=5&&mat!=6&&mat!=7&&mat!=10&&mat!=11){
        const int sorte=mat==0?(p.taille.x<=5.f?0:1):mat==1?2:mat==2?3:mat==3?4:5;
        const float3 vu=tripSurface(max(teinte,0.f),air,brume,v.repos+n*ride*4.f,v.monde+n*ride*4.f,n,oeilTrip,c.monde.xy,sorte,
                                    mat==2||mat==3?v.rasantVision:0.f,trip,hdr);
        return half4(half3(tripAppel(vu*(1.f+.13f*ride)+float3(.035f,.09f,.10f)*max(ride,0.f),bordAppel(p,mat,v.monde,n,trip),v.monde,trip)*alpha),half(alpha));
    }
#endif
    float3 final=mix(air,max(teinte,0.f),brume);
#ifdef RICOCHEY_TRIP
    if(mat==4){
        // L'écart entre le rayon et le centre est le rayon projeté sur le disque
        // du titre. Pas de couture au pôle ni de facettes du maillage dans les néons.
        const float3 V=normalize(oeilTrip-v.monde);
        const float3 axe=normalize(cross(V,float3(0.f,1.f,0.f)));
        const float3 delta=(v.monde-p.centre.xyz)*(2.f/max(.01f,p.taille.x));
        const float2 uv=float2(dot(delta,axe),dot(delta,cross(axe,V)));
        const float temps=trip.confort>.5f?0.f:trip.horloge;
        const float3 chrome=titreBille(uv,temps);
        // Les murs se reflètent sous les sources du studio. Le film du jeu
        // expose déjà les hautes lumières et leur ajoute une diffusion.
        const float2 f=uv*0.235f+float2(.194f,.132f);
        const float3 eclat=float3(.025f,.39f,.98f)*(.66f*titreTrait(f.y+.065f*f.x,.0018f)*titreTrait(f.x,.18f)
            +.22f*titreTrait(length(f),.073f))+float3(1.f)*1.25f*titreTrait(length(f),.009f);
        final=(chrome+eclat)*.405f+final*.035f+float3(.025f,.032f,.046f);
    }
    if(mat==4&&trip.lanterne>.001f){
        // Enfer : la boule est la lanterne, dès que l'onde l'a dépassée.
        const float ici=trip.lanterne*trip.feu.x*saturate(tripNiveau(p.centre.xyz,c.oeil.z,trip,150.f).x);
        final=mix(final,enferBoule(final,n,normalize(oeilTrip-v.monde),trip),ici);
    }
    if(mat==4){
        final=mb_bille(final,n,normalize(oeilTrip-v.monde),trip.confort>.5f?0.f:trip.horloge,
            p.ouvertures[0].cadre,p.ouvertures[0].rotation,p.ouvertures[1].cadre,p.ouvertures[1].rotation);
        if(p.matiere.w>.001f){
            const float3 V=normalize(oeilTrip-v.monde);
            const float3 axe=normalize(cross(V,float3(0.f,1.f,0.f)));
            final=mb_armure(final,n,V,float2(dot(n,axe),dot(n,cross(axe,V))),p.matiere,trip.confort>.5f?0.f:trip.horloge,false);
        }
    }
#endif
    return half4(half3(final*alpha),half(alpha));
}
#ifdef RICOCHEY_TRIP
// Le cadre de la vitre quand elle file (essai/trip/JeuTrip.hpp, kLancee) : la teinte de `surface`, mais une lumière
// qui ne s'écarte pas de plus de matiere.y de ce qu'il recouvre. matiere.x : 0 tel quel, 1 entièrement retenu.
fragment half4 cadreVif(Sortie v [[stage_in]],half4 dessous [[color(0)]],constant Pose& p [[buffer(1)]],
    constant Camera& c [[buffer(2)]],constant TripU& trip [[buffer(10)]]){
    const float3 poids=float3(.2126f,.7152f,.0722f),fond=float3(dessous.rgb);
    const float3 teinte=mb_cadre(v.monde,normalize(v.normal),normalize(c.oeil.xyz-v.monde),p,trip.confort>.5f?0.f:trip.horloge);
    const float l=max(dot(teinte,poids),1e-4f),lf=dot(fond,poids);
    const float vise=clamp(l,max(0.f,lf-p.matiere.y),lf+p.matiere.y);
    return half4(half3(mix(fond,teinte*mix(1.f,vise/l,p.matiere.x),p.teinte.a)),dessous.a);
}
#endif
fragment half4 profondeurObstacle(Sortie v [[stage_in]],constant float4& plan [[buffer(5)]]){
    if(plan.x>.5f&&v.monde.y>plan.y+.015f)discard_fragment();
    return half4(0);
}

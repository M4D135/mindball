// Adaptateur Direct3D de la scène FERRO ; ne réinterprète ni caméra ni collision.
struct Ouverture {float4 cadre,rotation;};
cbuffer Objet : register(b0) {
    float4 centre, taille, angles, teinte, matiere;
    Ouverture ouvertures[2];
};
cbuffer Vue : register(b1) {float4 projection, monde, ambiance, neon, oeil;};
cbuffer Lumiere : register(b2) {
    float4 tons[2], mats[2], neons[2], sections, raquette, glow, atmosphere, arcade, chroma, optique, onde, ondeBis, rythme, pulsation;
};
cbuffer Geometrie : register(b3) {float4 centreMaillage, tailleMaillage, commandeRelief;};
cbuffer EmpreintesSol : register(b4) {float4 empreintes[12], parametres[12], compteur, appuis, poidsAppuis;};
cbuffer ParametresPasse : register(b5) {float4 miroir, composition, impact, eclat;};
cbuffer TranseVolume : register(b6) {float4 visionDose;float4 visionSas[4];float4 visionReglages;float4 visionGlyphes;};
cbuffer RefractionCapsule : register(b7) {
    float4 refractionProfil, refractionSignature;
    float4 refractionBilles[6], refractionCadres[2], refractionSas[4];
};
// Le chemin pilote ne contient ni registre ni condition caméra QA.
#if defined(RICO_CAMERA_DEMO_QA)
cbuffer BaseCameraDemo : register(b8) {float4 demoDroite,demoVerticale,demoAvant;};
#define SOMMET_TUNNEL tunnelDemo
#define MATIERE_TUNNEL surfaceDemo
#else
#define SOMMET_TUNNEL tunnel
#define MATIERE_TUNNEL surface
#endif
Texture2D couleur : register(t0);
Texture2D relief : register(t1);
Texture2D environnement : register(t2);
SamplerState repete : register(s0);
Texture2D courantMiroir : register(t3);
Texture2D sceneHDR : register(t4);
Texture2D haloHDR : register(t5);
SamplerState equirect : register(s1);
SamplerState bordTexture : register(s2);
struct Entree {float4 positionLocale : POSITION; float4 normale : NORMAL;};
struct Sortie {float4 clip : SV_Position; float3 position : TEXCOORD0; float3 normale : TEXCOORD1; float2 uv : TEXCOORD2; float3 repos : TEXCOORD3; float rasantVision : TEXCOORD4; float2 nervures : TEXCOORD5;};
float3 tourner(float3 p,float3 a) {
    float3 c=cos(a), s=sin(a);
    p=float3(p.x,c.x*p.y-s.x*p.z,s.x*p.y+c.x*p.z);
    p=float3(c.y*p.x+s.y*p.z,p.y,-s.y*p.x+c.y*p.z);
    return float3(c.z*p.x-s.z*p.y,s.z*p.x+c.z*p.y,p.z);
}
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
static void reliefSolide(inout float3 q,inout float3 n,float3 direction,float limite,float4 premier,float4 second){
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
    if(onde.w<=0.f)return float3(0,0,0);
    const float age=clamp(onde.w-.001f,0.f,1.f);
    const float3 delta=q-onde.xyz;
    const float dist=length(delta);
    const float retard=2030.f*age-dist;
    const float b=(.5f-abs(st.x))*transversal/46.f;
    const float j=(.5f-abs(st.y))*longueur/52.f;
    if(retard<=0.f||retard>=368.f||b<=0.f||j<=0.f||age<=0.f||age>=1.f)return float3(0,0,0);
    const float w=smoothstep(0.f,1.f,b),u=smoothstep(0.f,1.f,j);
    const float amplitude=26.f*tempo*smoothstep(0.f,.038f,age)*(1.f-smoothstep(.67f,1.f,age));
    const float3 profil=trainChoc(retard);
    const float crete=profil.x,penteRadiale=profil.y;
    const float d=amplitude*w*u*crete;
    const float dr=amplitude*w*u*penteRadiale;
    const float du=dr*dot(delta,axe)/max(dist,1.f)-sign(st.x)*amplitude*deriveeDouce(b)/46.f*u*crete;
    const float dz=dr*delta.z/max(dist,1.f)-sign(st.y)*amplitude*w*deriveeDouce(j)/52.f*crete;
    return float3(d,du,dz);
}
static float battement(float4 rythme) {
    const float temps=.5f+.5f*cos(2.f*3.14159265359f*rythme.x);
    return saturate(rythme.z)*(.22f*temps+.78f*saturate(rythme.w));
}
static void reliefParoi(inout float3 q,inout float3 n,float2 st,int face,
                        float4 centreP,float4 tailleP,float4 ondeA,float4 ondeB,float4 rythme){
    const bool cote=abs(face)==1;
    const float s=face<0?-1.f:1.f;
    const float transversal=cote?tailleP.y:tailleP.x;
    const float3 axe=cote?float3(0,1,0):float3(1,0,0);
    n=cote?float3(-s,0,0):float3(0,-s,0);
    q=centreP.xyz+n*.5f*(cote?tailleP.x:tailleP.y)+
        axe*(st.x*transversal)+float3(0,0,st.y*tailleP.z);
    const float tempo=1.f-.18f*saturate(rythme.z)+.18f*battement(rythme);
    const float3 a=profilParoi(q,axe,st,transversal,tailleP.z,ondeA,tempo);
    const float3 b=profilParoi(q,axe,st,transversal,tailleP.z,ondeB,tempo);
    // Deux contacts indépendants peuvent se croiser sans excès de recul.
    const float maxRecul=26.f;
    const float d=a.x+b.x-a.x*b.x/maxRecul;
    const float2 pente=a.yz*(1.f-b.x/maxRecul)+b.yz*(1.f-a.x/maxRecul);
    q-=n*d;
    n=normalize(n+axe*pente.x+float3(0,0,pente.y));
}
// Mêmes phases monde que la coque et la lumière du pilote Mac.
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
        pigment=lerp(float3(.18f,.014f,.062f),float3(.91f,.24f,.048f),1.f-ombre);
        pigment=lerp(pigment,float3(1.f,.62f,.23f),.74f*liseret);
    }else if(genre==2){
        pigment=lerp(float3(.024f,.19f,.49f),float3(.025f,.045f,.21f),ombre);
        pigment=lerp(pigment,float3(.23f,.94f,.90f),liseret);
    }else{
        pigment=lerp(float3(.026f,.14f,.15f),float3(.19f,.55f,.32f),liseret);
        pigment=lerp(pigment,float3(.85f,.60f,.21f),.62f*smoothstep(.82f,.99f,liseret));
    }
    const float visibilite=smoothstep(85.f,240.f,distanceVue)*(1.f-smoothstep(2600.f,5300.f,distanceVue));
    const float poids=genre==2?(.34f+.62f*liseret+.12f*ombre):genre==1?.57f:.64f;
    return lerp(baseVision,pigment*(.28f+energie*.78f+.22f*rasant),saturate(poids*dose*visibilite));
}
static float2 gonflementCapsule(float3 q,float2 demi,float4 dose){
    const float2 normalise=q.xy/max(demi,float2(1.f,1.f));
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
    const float contre=sin(z*2.08f-t*1.17f+2.16f*u*v);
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
        const float k=.91f*z-.56f*t;
        const float2 rubans=sin(phaseTresseDub(u,v,k));
        const float ruban=rubans.x,contre=rubans.y;
        const float fibres=.5f+.5f*cos(2.2f*k+4.4f*u*v);
        const float creux=smoothstep(.15f,.93f,ruban*.55f+.45f);
        const float torsion=smoothstep(.15f,.92f,contre*.55f+.45f);
        return float2(.075f+.41f*creux+.055f*fibres,.069f+.35f*torsion+.045f*fibres);
    }
    if(visionReglages.x>.5f&&dose.z>=32.f){
        const float k=5.1f*u*v+z*1.14f-t*.82f;
        const float grain=.53f*sin(k)+.30f*sin(k*2.03f+1.4f)+.17f*sin(k*4.06f-2.1f);
        const float faille=sin(.96f*z+t*.57f+4.4f*v-1.6f*u*u);
        const float biseau=2.f*sqrt(.056f+.944f*faille*faille)-1.f;
        const float pan=sin(z*1.53f+t-3.1f*u);
        return clamp(float2(.38f+.25f*grain+.10f*biseau,
                            .28f+.24f*pan+.09f*biseau),.045f,.64f);
    }else if(visionReglages.x>.5f&&dose.z>=8.f&&dose.z<16.f){
        const float travers=5.5f*u+z*2.22f-t*1.35f+1.5f*v*v;
        const float premier=sin(travers);
        const float second=sin(.49f*travers+.91f*z-1.4f*v);
        const float pli=2.f*sqrt(.047f+.953f*premier*premier)-1.f;
        const float torsion=sin(3.2f*v-1.9f*z+t+.71f*pli);
        return clamp(float2(.28f+.22f*torsion+.09f*second,
                            .35f+.24f*pli+.11f*second),.045f,.64f);
    }
    if(dose.z>=32.f){
        const float k=5.1f*u*v+z*1.14f-t*.82f;
        const float onde=sin(k)+.34f*sin(k*2.03f+1.4f)+.14f*sin(k*4.06f-2.1f);
        const float m=sin(3.1f*v-z*.77f+t*.76f);
        lobes=float2(onde*.65f,.58f*m+.40f*sin(z*1.53f+t-3.1f*u));
    }else if(dose.z>=24.f){
        const float bulbe=sin(z*.69f-t*.66f+2.25f*(u*u+v*v));
        lobes=float2(.74f*bulbe+.26f*sin(z*1.03f-t+.82f*v),
                     .68f*bulbe+.32f*cos(z*.76f+t-.98f*u));
    }else if(dose.z>=16.f){
        const float a=sin(z*1.48f-t*1.12f+4.4f*u-1.6f*v);
        const float b=sin(z*1.24f-t*.93f-3.8f*v+1.6f*u);
        lobes=2.f*sqrt(.035f+.965f*float2(a*a,b*b))-1.f;
    }else if(dose.z>=8.f){
        const float courbe=sin(5.2f*u+z*2.36f-t*1.50f+1.6f*v*v);
        const float pli=2.f*sqrt(.035f+.965f*courbe*courbe)-1.f;
        const float bas=smoothstep(.35f,.86f,v);
        lobes.y=lerp(lobes.y,pli,bas*.89f);
        lobes.x=lerp(lobes.x,sin(2.7f*v-z*1.9f+t+.55f*pli),.63f);
    }
    return .17f+.135f*lobes+.028f*contre;
}
static float2 champCapsule(float3 q,float2 demi,float4 dose,float attache){
    return q.xy*(1.f+1.14f*dose.x*attache*gonflementCapsule(q,demi,dose));
}
static void transeParoi(inout float3 q,inout float3 n,int face){
    if(visionDose.x<=.001f)return;
    const float avant=q.z-oeil.z;
    if(avant<=95.f||avant>=7350.f)return;
    float distance=1200.f,d2=1200.f;
    const float pas=3.f;
    const uint count=uint(visionDose.w);
    for(uint i=0;i<count;++i){
        const float delta=q.z-visionSas[i>>2][i&3];
        distance=min(distance,abs(delta));
        d2=min(d2,abs(delta+pas));
    }
    const float attache=smoothstep(95.f,360.f,avant)*(1.f-smoothstep(4900.f,7350.f,avant))*
                         smoothstep(40.f,264.f,distance);
    if(attache<=.0001f)return;
    const float2 demi=monde.xy;
    const float2 deplie=champCapsule(q,demi,visionDose,attache);
    // Normale issue du même champ local, pas d’un faux relief de texture.
    const bool cote=abs(face)==1;
    const float3 axe=cote?float3(0,1,0):float3(1,0,0);
    const float2 transverse=champCapsule(q+pas*axe,demi,visionDose,attache)-deplie;
    const float attacheZ=smoothstep(95.f,360.f,avant+pas)*(1.f-smoothstep(4900.f,7350.f,avant+pas))*
                         smoothstep(40.f,264.f,d2);
    const float2 longitudinal=champCapsule(q+float3(0,0,pas),demi,visionDose,attacheZ)-deplie;
    const float3 N=normalize(cross(float3(transverse,0),float3(longitudinal,pas)));
    n=normalize(n+(dot(N,n)<0.f?-N:N)-(cote?float3(sign(n.x),0,0):float3(0,sign(n.y),0)));
    q.xy=deplie;
}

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
    const float base=lerp(canal,fleche,jeu.y);
    const float ligne=lerp(lerp(base,nacre,jeu.z),ecaille,jeu.w);
    return ligne*ligne*ligne;
}
// Le maillage s'enfonce uniquement dans la matière. Les angles et les
// colliers des sas restent fixes. La lumière utilise le même relief interpolé.
static float2 scander(inout float3 q,inout float3 n,int face,float2 demi,float avant,
                      float mesure,float4 jeu){
    if(jeu.x<=.001f||avant<=105.f||avant>=4400.f)return float2(0,0);
    const bool cote=abs(face)==1;
    const float largeur=cote?demi.y:demi.x;
    const float u=(cote?q.y:q.x)/largeur;
    float distanceSas=500.f;
    for(uint i=0;i<uint(visionDose.w);++i)
        distanceSas=min(distanceSas,abs(q.z-visionSas[i>>2][i&3]));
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
    float3 reflet=lerp(float3(.055f,.35f,.42f),float3(.12f,.46f,.94f),jeu.y);
    reflet=lerp(reflet,float3(.68f,.21f,.86f),jeu.z);
    reflet=lerp(reflet,float3(.95f,.37f,.065f),jeu.w);
    // La lueur reste locale à la crête. Pas de variation d'exposition.
    return c*(1.f+relief.y-.16f*relief.x)+reflet*(.32f*relief.x);
}

static float4 repereVoyage(float s){
    const float rayon=4800.f, demi=800.f;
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
static float2 vueVoyage(float2 sommet,float ancreZ,float4 camera){
    const float4 objet=repereVoyage(ancreZ-camera.w);
    const float4 vue=repereVoyage(camera.z-camera.w);
    // Les parois suivent le rail sommet par sommet. Pour la sphère,
    // ancreZ est le centre de la bille et la rotation reste rigide.
    const float2 relatif=objet.xy+sommet.x*float2(objet.z,-objet.w)
                       +(sommet.y-ancreZ)*objet.wz
                       -(vue.xy+camera.x*float2(vue.z,-vue.w));
    return float2(dot(relatif,float2(vue.z,-vue.w)),dot(relatif,vue.wz));
}
Sortie SOMMET_TUNNEL(Entree entree) {
    Sortie v;
    float3 a=radians(angles.xyz);
    float3 q=centreMaillage.xyz+tourner(entree.positionLocale.xyz*tailleMaillage.xyz,a);
    float3 n=normalize(tourner(entree.normale.xyz/max(tailleMaillage.xyz,float3(.01f,.01f,.01f)),a));
    v.repos=q;
    v.rasantVision=0.f;
    v.nervures=float2(0,0);
    if(commandeRelief.y>.5f&&(onde.w>0.f||ondeBis.w>0.f)){
        if((int)centre.w==3){
            const float3 tailleObjet=tailleMaillage.xyz;
            const float limite=min(6.f,.045f*min(tailleObjet.x,min(tailleObjet.y,tailleObjet.z)));
            const float3 coord=2.f*entree.positionLocale.xyz;
            const float3 poids=coord*coord;
            const float3 direction=tourner(coord*poids*poids,a);
            reliefSolide(q,n,direction,limite,onde,ondeBis);
        }else if((int)centre.w==2){
            const float poids=saturate(abs(entree.normale.z)-1.f);
            const float3 direction=float3(0.f,0.f,sign(entree.normale.z));
            reliefSolide(q,n,direction,poids*min(4.f,.05f*angles.w),onde,ondeBis);
        }
    }
    // La déformation se fait vers l'intérieur de la matière. Les manches,
    // bords, arêtes et sommets de la bille ne bougent jamais.
    const int genreVision=sculpture(visionDose.z);
    if(visionReglages.w<.5f&&visionReglages.y<.5f && genreVision!=0&&visionDose.x>.001f&&(int(centre.w)==2||int(centre.w)==3)){
        const float3 coord=2.f*entree.positionLocale.xyz;
        const float3 carre=coord*coord;
        const float3 dir=int(centre.w)==2?float3(0,0,sign(entree.normale.z)):tourner(coord*carre*carre,a);
        const float3 bords=smoothstep(.72f,.995f,abs(coord));
        const float arete=max(bords.x*bords.y,max(bords.x*bords.z,bords.y*bords.z));
        const float masque=int(centre.w)==2?saturate(abs(entree.normale.z)-1.f):(1.f-arete);
        const float limite=int(centre.w)==2?min(6.f,.073f*angles.w):min(7.f,.064f*min(tailleMaillage.x,min(tailleMaillage.y,tailleMaillage.z)));
        const float profondeurVue=v.repos.z-oeil.z;
        const float enveloppe=smoothstep(85.f,240.f,profondeurVue)*(1.f-smoothstep(2600.f,5300.f,profondeurVue));
        const float amplitude=limite*masque*visionDose.x*enveloppe;
        if(amplitude>.0001f){
            q-=dir*(amplitude*tailleVision(v.repos,genreVision,visionDose.y).x);
            const float3 avantGravure=n;
            n=ciselerVision(v.repos,n,dir,amplitude,genreVision,visionDose.y);
            // Éclairage rasant borné par la pente ajoutée à ce sommet.
            // Nul sur le contour, sur un solide plat et sans capsule.
            v.rasantVision=clamp(dot(n-avantGravure,float3(-1.65f,-1.18f,-.48f)),-.22f,.18f);
        }
    }
    if((int)commandeRelief.x!=0){
        reliefParoi(q,n,entree.positionLocale.xy,(int)commandeRelief.x,centreMaillage,tailleMaillage,onde,ondeBis,rythme);
        v.repos=q;
        v.nervures=scander(q,n,(int)commandeRelief.x,monde.xy,q.z-oeil.z,rythme.y,pulsation);
        transeParoi(q,n,(int)commandeRelief.x);
    }
    if((int)centre.w==14&&rythme.z>.001f){
        const float haut=smoothstep(.04f,.79f,.5f-entree.positionLocale.y);
        const float souffle=sin(6.28318530718f*rythme.y+q.z*.005f);
        q.z+=haut*rythme.z*5.f*souffle;
        q.x+=haut*2.7f*battement(rythme)*sign(q.x);
    }
    if((int)centre.w==8&&matiere.w< -31.5f){
        const float3 ancien=q;
        float3 ancre=float3(centre.x,q.y,q.z);
        float3 versCentre=float3(-matiere.x,0,0);
        transeParoi(ancre,versCentre,matiere.x<0.f?-1:1);
        const float croissance=smoothstep(.03f,.79f,visionDose.x);
        q.x=ancre.x+(ancien.x-centre.x)*croissance;
        q.y=ancre.y;
    }else if((int)centre.w==8&&matiere.w< -30.f){
        // Reprojection sur le plan du vrai sas, pas d'intrusion à l'écran
        // par les volumes plus proches/lointains de cette arche optique.
        const float k=(q.z-oeil.z)/max(1.f,taille.w-oeil.z);
        q.xy=oeil.xy+(q.xy-oeil.xy)*k;
    }
    v.position=q;
    v.normale=n;
    float2 relatifXZ=q.xz-oeil.xz;
    // Les ferrures du cockpit (15) sont fixées à la caméra.
    if(oeil.w>0.f&&centre.w!=15.f)
        relatifXZ=vueVoyage(q.xz,centre.w==4.f?centre.z:q.z,oeil);
    float z=relatifXZ.y;
    float aspect=projection.x/max(projection.y,1.f);
    const float y=(miroir.x>.5f?2.f*miroir.y-q.y:q.y)-oeil.y;
    v.clip=float4(relatifXZ.x*projection.z/max(monde.y*aspect,1.f),-y*projection.z/max(monde.y,1.f),
        (z-2)*(12000.0f/11998.0f),z);
#if defined(RICO_CAMERA_DEMO_QA)
    if(demoDroite.w>.5f&&miroir.x<=.5f&&ambiance.w<=.5f){
        const float3 relatif=q-oeil.xyz;
        const float camX=dot(relatif,demoDroite.xyz),camY=dot(relatif,demoVerticale.xyz);
        const float camZ=dot(relatif,demoAvant.xyz);
        v.clip=float4(camX*projection.z/max(monde.y*aspect,1.f),-camY*projection.z/max(monde.y,1.f),
                      (camZ-2)*(12000.0f/11998.0f),camZ);
    }
#endif
    v.uv=float2(entree.positionLocale.w,entree.normale.w);
    return v;
}
#undef SOMMET_TUNNEL
float3 ciel(float3 r,float lod){
    const float3 ue=float3(r.z,r.x,-r.y);
    const float2 uv=float2(.5f+atan2(ue.y,ue.x)/6.28318530718f,acos(clamp(ue.z,-1.f,1.f))/3.14159265359f);
    return environnement.SampleLevel(equirect,uv,lod).rgb*2.4f;
}
float3 couleurFilm(float3 c) {
    c=max(c,float3(0,0,0));
    return saturate((c*(2.51f*c+.03f))/(c*(2.43f*c+.59f)+.14f));
}
static float4 intensiteImpact(float3 surfaceLocale,float4 source){
    if(source.w<=0.f)return float4(0,0,0,0);
    const float age=clamp(source.w-.001f,0.f,1.f);
    const float rayon=2030.f*age;
    const float3 delta=surfaceLocale-source.xyz;
    const float d2=dot(delta,delta);
    if(d2>=rayon*rayon)return float4(0,0,0,0);
    const float retard=rayon-sqrt(d2);
    if(retard>=368.f)return float4(0,0,0,0);
    const float3 profil=trainChoc(retard);
    const float enveloppe=smoothstep(0.f,.038f,age)*(1.f-smoothstep(.67f,1.f,age));
    // Liseré au sommet du relief, pas de rémanence entre deux crêtes.
    return float4(clamp(profil.y*13.f,-1.f,1.f)*enveloppe,
        profil.z*enveloppe,profil.x*enveloppe*.72f,0);
}
// Le rayon repart du plan avant déplacement des sommets, comme le relief.
static float3 peauAuRepos(float3 q){
    if(taille.x<=5.f)q.x=centre.x-(centre.x<0.f?-1.f:1.f)*.5f*taille.x;
    else if(taille.y<=5.f)q.y=centre.y-(centre.y<0.f?-1.f:1.f)*.5f*taille.y;
    return q;
}
static const uint alphabetParoi[8]={0x006f254eu,0x004b2b64u,0x01a38e2bu,0x0053d560u,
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
    if(lisible<.001f)return float2(0,0);
    const uint id=melangerGravure(asuint(int(floor(colonne)))+(cote?(normale.x<0.f?73u:91u):211u));
    const float ligne=rangee-horloge.y*(2.3f+float(id&7u)*.23f);
    const float2 cellule=float2(frac(colonne),frac(ligne));
    const float2 grille=(cellule-float2(.18f,.12f))*float2(7.85f,6.6f);
    if(any(grille<0.f)||any(grille>=5.f))return float2(0,0);
    const uint2 pixelGlyphe=uint2(grille);
    const uint index=melangerGravure(id^asuint(int(floor(ligne))));
    const uint empreinte=(alphabetParoi[index&7u]>>(pixelGlyphe.x+5u*pixelGlyphe.y))&1u;
    const float2 carre=abs(frac(grille)-.5f);
    const float plein=1.f-smoothstep(.26f,.49f,max(carre.x,carre.y));
    const float queue=frac((ligne+float((id>>8u)&15u))*0.1124f);
    const float train=smoothstep(.10f,.29f,queue)*(1.f-smoothstep(.81f,.99f,queue));
    const float battement=.95f+.05f*saturate(horloge.w)*cos(2.f*3.14159265359f*horloge.z);
    const float trace=float(empreinte)*plein*train*lisible*horloge.x*battement;
    return float2(trace,trace*smoothstep(.73f,.90f,queue));
}

float4 MATIERE_TUNNEL(Sortie v) : SV_Target {
    const int mat=(int)centre.w;
    if(miroir.x>.5f)clip(miroir.y+.015f-v.position.y);
    const int secteur=(sections.y>.5f && v.position.z>=sections.x)?1:0;
    float3 q=v.position;
    float3 n=normalize(v.normale);
    float3 vue=normalize(oeil.xyz-q);
#if defined(RICO_CAMERA_DEMO_QA)
    if(mat==21){
        const float3 lumiere=normalize(float3(-.44f,-.58f,-.66f));
        const float rugosite=saturate(matiere.x),metal=saturate(matiere.y);
        const float ndv=saturate(abs(dot(n,vue)));
        const float3 environnement=ciel(reflect(-vue,n),1.2f+6.f*rugosite);
        const float fresnel=.08f+.55f*pow(1.f-ndv,4.f);
        const float3 reflet=min(environnement,float3(.60f,.70f,.80f))*(fresnel*(.20f+.70f*metal));
        const float3 pigment=teinte.rgb*(.34f+.63f*saturate(dot(n,lumiere))+matiere.z);
        const float alpha=teinte.a;
        return float4((pigment+reflet)*alpha,alpha);
    }
#endif
    if(mat==15){
        const int acier=int(v.uv.x+.5f);
        const float3 albedo=acier==1?float3(.092f,.112f,.135f):acier==2?float3(.205f,.154f,.098f):
            acier==3?float3(.021f,.029f,.038f):float3(.055f,.071f,.086f);
        const float rugosite=clamp(v.uv.y,.23f,.84f);
        const float3 reflet=ciel(reflect(-vue,n),1.2f+rugosite*6.f);
        const float clef=.32f+.68f*abs(dot(n,normalize(float3(-.44f,-.55f,-.71f))));
        const float fresnel=.1f+.5f*pow(1.f-abs(dot(vue,n)),4.f);
        const float doux=ambiance.w>.5f?.57f:1.f;
        const float brosse=sin((q.y-oeil.y)*.93f+.13f*sin((q.x-oeil.x)*.42f));
        const float3 acierRendu=albedo*(clef+.023f*brosse)+min(reflet,float3(.64f,.64f,.64f))*fresnel*doux*(acier==3?.09f:.62f);
        if(matiere.w<.5f)return float4(acierRendu,1.f);
        // Stries dans le repère du métal, filtrées avant de devenir sous-pixel.
        const float3 piece=q-centre.xyz;
        const float rainure=piece.y*1.32f+piece.x*.15f;
        const float empreinte=length(float2(ddx(rainure),ddy(rainure)));
        const float grain=(1.f-smoothstep(.70f,2.50f,empreinte))*sin(rainure+.18f*sin(piece.x*.79f));
        const float traitement=acier==1?.17f:acier==2?.08f:acier==3?.01f:.12f;
        const float3 cleAtelier=normalize(float3(-sign(piece.x)*.46f,-.58f,-.66f));
        const float sol=saturate(dot(n,cleAtelier));
        const float3 direction=reflect(-vue,n);
        // Rails émis par Scene au centre de chaque coin (+/-monde moins 1).
        const float cote=direction.x<0.f?-1.f:1.f;
        const float trajet=max(0.f,(cote*(monde.x-1.f)-q.x)*cote)/max(.13f,abs(direction.x));
        const float hauteur=q.y+direction.y*trajet;
        const float proximite=min(abs(hauteur-monde.y+1.f),abs(hauteur+monde.y-1.f));
        const float largeur=52.f+145.f*rugosite+trajet*.062f;
        const float ligne=(1.f-smoothstep(.12f,1.22f,proximite/largeur))*
            smoothstep(.06f,.31f,abs(direction.x))/(1.f+trajet*.00091f);
        const float retour=.46f+.32f*(1.f-saturate(dot(n,vue)));
        const float3 railCockpit=ambiance.w>.5f?float3(.15f,.17f,.19f):
            min(neons[secteur].rgb,float3(1.38f,1.38f,1.38f))*.76f+float3(.08f,.095f,.13f);
        const float metal=acier==1?1.f:acier==2?.84f:acier==3?.06f:.38f;
        const float3 film=albedo*(.46f+sol*.52f+grain*traitement*doux);
        const float3 cielCockpit=min(reflet,float3(.64f,.64f,.64f))*metal*(.255f+.245f*fresnel)*doux;
        const float3 bordCockpit=railCockpit*(.235f+.19f*grain)*metal*ligne*retour*doux;
        const float3 satine=railCockpit*metal*(acier==1?.116f:.048f)*
            smoothstep(.15f,.83f,1.f-abs(dot(n,vue)))*doux;
        return float4(film+cielCockpit+bordCockpit+satine,1.f);
    }
    float3 voisin=float3((q.x<0?-1:1)*max(monde.x-13.f,1.f),(q.y<0?-1:1)*max(monde.y-13.f,1.f),q.z+80);
    if(mat==8&&matiere.w< -31.5f){
        const float3 source=normalize(float3(-sign(q.x)*.71f,-.35f,-.55f));
        const float biais=.5f+.5f*sin(q.z*.008f+v.uv.x*.92f+2.f*n.y-visionDose.y*.73f);
        const float3 teintePierre=lerp(float3(.068f,.78f,.69f),float3(.74f,.95f,.30f),biais*biais);
        const float eclat=pow(max(.0001f,saturate(dot(n,normalize(source+vue)))),21.f);
        const float3 dorure=(.35f+.72f*abs(dot(n,source)))*teintePierre+eclat*float3(.91f,1.05f,.83f);
        const float alpha=saturate(teinte.a);
        // Le même mélange air/matière local que Metal, sans élargir le masque.
        const bool profond=atmosphere.w>.5f;
        const float densite=profond?atmosphere.x*(1.f+9.f*atmosphere.y):(ambiance.x>.5f?.0016f:.00022f);
        const float facteur=clamp(exp(-max(0.f,q.z-monde.z)*densite),.54f,1.f);
        return float4(lerp(float3(.030f,.026f,.055f),dorure,facteur)*alpha,alpha);
    }else if(mat==8&&matiere.w< -30.f){
        const float3 lampe=normalize(float3(-.25f,-.41f,-.91f));
        const float speculaire=pow(saturate(dot(n,normalize(lampe+vue))),18.f);
        const float ton=.5f+.5f*sin(v.uv.x*13.f+visionDose.y*.7f);
        const float3 ceramique=(.38f+.52f*abs(dot(n,lampe)))*lerp(float3(.20,.05,.27),float3(1.02,.37,.62),ton)
            +speculaire*float3(.88,.52,.33);
        const float alpha=saturate(teinte.a);
        return float4(ceramique*alpha,alpha);
    }
    float3 l=normalize(voisin-q);
    float3 h=normalize(l+vue+float3(0,0,.001f));
    float rail=1/(1+dot(voisin.xy-q.xy,voisin.xy-q.xy)/56000);
    float spec=pow(max(.0001f,saturate(dot(n,h))),mat==4?16.0f:36.0f);
    float g=pow(1.f-saturate(dot(n,vue)),3.f);
    float3 c=teinte.rgb;
    const float3 repos=mat<=1?peauAuRepos(q):v.repos;
    const float4 front=(mat<=3||mat==9)&&ambiance.w<.5f
        ?intensiteImpact(repos,onde)+intensiteImpact(repos,ondeBis):float4(0,0,0,0);
    const float crete=saturate(front.y);
    if(mat==1){
        const float spanX=max(2.f*monde.x,1.f);
        const float2 grille=float2((q.x+monde.x)/spanX*6.f,(q.z-taille.w)/220.f);
        const int colonne=clamp(int(floor(grille.x)),0,5);
        const int rangee=max(0,int(floor(grille.y)));
        const float motifSol=ouvertures[0].rotation.w;
        const bool clair=motifSol>1.5f?(colonne/2+rangee/2)%2==0:
                         motifSol>.5f?(colonne+rangee)%2==0:colonne%3==1;
        const float3 sol=clair?float3(.12f,.13f,.06f)+c*float3(.42f,.42f,.20f):
            float3(.055f,.062f,.085f)+c*float3(.20f,.20f,.24f);
        const float2 cellule=abs(frac(grille)-.5f);
        const float distanceJoint=max(cellule.x,cellule.y);
        const float couture=smoothstep(.485f-fwidth(distanceJoint),.5f,distanceJoint);
        const float stries=sin(q.x*.16f+q.z*.007f)*sin(q.z*.19f);
        const float rugosite=clamp((clair?.20f:.14f)+.022f*stries+.20f*couture,.08f,.5f);
        const float3 F0=lerp(float3(.04f,.04f,.04f),sol,clair?.58f:.74f);
        const float F=pow(1.f-saturate(abs(dot(n,vue))),5.f);
        float3 ref=ciel(reflect(-vue,n),rugosite*7.f)*.45f;
        if(miroir.x<.5f&&miroir.z>0.f&&miroir.w>0.f){
            float2 uv=v.clip.xy/miroir.zw;
            const float variation=sin(q.x*.044f+q.z*.013f)*sin(q.z*.09f);
            uv.x+=variation*(.0008f+rugosite*.004f);
            const float intensite=min(1.f,.85f*arcade.x+.65f*arcade.y);
            const float peripherie=smoothstep(.04f,.43f,abs(uv.x-.5f));
            uv.x+=peripherie*intensite*.010f*sin(q.z*.009f-q.x*.021f-projection.w*2.55f);
            const float3 refl=courantMiroir.SampleLevel(bordTexture,uv,.65f+rugosite*5.f+couture*1.5f).rgb;
            const float masque=smoothstep(.50f,.54f,uv.y)*(1.f-.42f*couture);
            ref=lerp(ref,refl,masque*.82f);
        }
        float abris=1.f;
        [loop] for(int i=0;i<min((int)compteur.x,12);++i){
            const float4 e=empreintes[i];
            const float2 u=(q.xz-e.xy)/e.zw;
            abris*=1.f-parametres[i].x*exp(-dot(u,u)*1.9f);
        }
        c=sol*(.54f+.016f*stries-.16f*couture)*abris+ref*(F0+(1.f-F0)*F)*.84f*lerp(.76f,1.f,abris);
        c+=neons[secteur].rgb*(.28f*crete);
    } else if(mat<=3 || mat==8) {
        float2 uv = abs(n.x)>.7f?q.zy:abs(n.y)>.7f?q.xz:q.xy;
        // Joints en espace monde. La phase de déplacement ne peut pas
        // faire décoller un rail ; seule la matière se déforme avec le bonus.
        float bord=smoothstep(.35f,.86f,max(abs(q.x-oeil.x)/max(monde.x,1.f),abs(q.y-oeil.y)/max(monde.y,1.f)));
        if(arcade.x>.001f && mat<=2){
            float phase=(q.z-oeil.z)*(.011f+abs(optique.x)*.028f)+arcade.z*optique.w*1.7f;
            uv+=float2(sin(phase+uv.y*.017f)*optique.y,cos(phase+uv.x*.019f)*optique.z)
                 *arcade.x*bord*37.f;
        }
        const bool cote=abs(n.x)>.7f;
        const float transversal=cote?monde.y:monde.x;
        const float position=cote?q.y:q.x;
        const float span=max(ouvertures[0].cadre.x,1.f);
        float2 carteUV=(mat<=1)?float2((q.z-taille.w)/span*clamp(span/520.f,2.f,48.f),
            (position+transversal)/(2.f*transversal)*max(1.f,2.f*transversal/520.f))/max(matiere.x,.1f):
            uv*max(.4f,matiere.x)/330.f;
        carteUV+=.0012f*(uv-(abs(n.x)>.7f?q.zy:abs(n.y)>.7f?q.xz:q.xy));
        if(mat==0){
            const float signature=.75f+.43f*clamp(optique.y,0.f,1.3f);
            carteUV+=float2(.27f,.071f)*clamp(front.x,-1.f,1.f)*signature;
        }
        const float3 pigment=couleur.Sample(repete,carteUV).rgb;
        const float3 normalMap=relief.Sample(repete,carteUV).xyz*2.f-1.f;
        const float3 axeU=mat<=1?float3(0,0,1):(cote?float3(0,0,1):float3(1,0,0));
        const float3 tangente=normalize(axeU-n*dot(n,axeU)+float3(.00001f,0,0));
        const float3 normale=normalize(n*max(.4f,normalMap.z)+.75f*(tangente*normalMap.x+cross(n,tangente)*normalMap.y));
        const bool manche=mat==2&&abs(n.z)<.5f;
        if(manche){
            // Le vrai chant de la dalle reste diffus et s'assombrit
            // entre ses deux faces. Ni reflet spéculaire, ni lèvre arrière.
            const float a=clamp(q.z-centre.z,0.f,angles.w);
            const float bordProche=min(a,angles.w-a);
            c*=pigment*(.24f+.42f*rail+.35f*saturate(dot(normale,l)));
            c*=1.f-.37f*smoothstep(0.f,155.f,bordProche);
            // Satiné du seul côté d'entrée, sans reflet ni liseré arrière.
            c+=c*.085f*(1.f-smoothstep(0.f,13.f,a));
        }else{
            c*=pigment*(.24f+.42f*rail+.35f*saturate(dot(normale,l)));
            c+=.49f*rail*neons[secteur].rgb*max(spec,pow(max(.0001f,saturate(dot(normale,h))),28.f));
            if(mat==2)c+=.07f*g*neons[secteur].rgb;
        }
        if(mat==0)c+=lerp(neons[secteur].rgb,chroma.rgb,.30f*arcade.x)*crete*.52f;
        if(mat==2||mat==3){
            // Comme en Metal, moduler la matière éclairée puis poser le
            // liseré sur la crête. En amont du pigment, il disparaissait
            // sur les faces sombres de la porte et de la caisse.
            const float incidence=manche?(.26f+.18f*abs(n.z)):(.46f+.54f*abs(n.z));
            const float prise=crete*incidence*(.70f+.30f*pigment.r);
            c*=1.f+(.34f+.22f*spec)*prise;
            c+=lerp(neons[secteur].rgb,pigment,.33f)*(.24f*prise);
        }
    } else if(mat==14) {
        const float feuille=v.uv.x,nervure=saturate(v.uv.y);
        const float3 lampe=normalize(float3(.21f,-.89f,-.39f));
        const float soleil=.43f+.59f*abs(dot(n,lampe));
        const float3 tige=float3(.21f,.105f,.041f)*(.66f+.18f*abs(n.y));
        const float3 cire=lerp(c*.57f,c*1.23f,nervure);
        c=lerp(tige,cire*(.93f+.13f*max(0.f,-dot(n,lampe))),feuille)*soleil;
        c+=float3(.07f,.13f,.012f)*feuille*nervure*nervure;
    } else if(mat==4) {
        float3 r=reflect(-vue,n);
        float panneau=smoothstep(.74f,.97f,abs(r.x)*.65f+abs(r.y)*.65f);
        c=.035f+.17f*neons[secteur].rgb+.86f*panneau*neons[secteur].rgb;
        c+=ciel(r,1.4f)*.28f+spec*2+g*.3f;
    } else if(mat==7) {
        const int forme=int(matiere.z);
        if(forme>0){
            const float2 uv=v.uv;
            const bool capsule=matiere.x>.5f;
            const float NdotV=saturate(dot(n,vue));
            const float limbe=1.f-NdotV;
            const float3 reflet=ciel(reflect(-vue,n),1.8f);
            const float3 papier=capsule?lerp(float3(.92f,.88f,.79f),c,smoothstep(-.035f,.025f,uv.x)):
                lerp(c,float3(.94,.93,.87),.46f);
            const float joint=capsule?(1.f-smoothstep(.008f,.042f,abs(uv.x))):
                (1.f-smoothstep(.025f,.072f,abs(uv.x)))*smoothstep(.55f,.94f,abs(n.z));
            const float3 cle=normalize(float3(-.39f,-.61f,-.69f));
            const float lumiere=.37f+.63f*saturate(dot(n,cle));
            const float signature=capsule?(1.f-smoothstep(.09f,.30f,abs(uv.y)))*
                smoothstep(.25f,.80f,uv.x)*(.5f+.5f*sin(uv.x*47.f+matiere.y*.29f)):0.f;
            c=papier*(lumiere+.18f)*(1.f-.27f*joint-.16f*signature)+reflet*(.16f+.40f*limbe*limbe);
            if(forme==2||forme==3){
                const float grille=max(abs(uv.x),abs(uv.y)*.86f);
                const float gravure=forme==2?joint:
                    (1.f-smoothstep(.011f,.027f,abs(grille-.175f)))*smoothstep(.38f,.84f,NdotV);
                c*=1.f-.24f*gravure;
                c=lerp(c,c*.88f+float3(.047f,.051f,.048f),limbe*.45f);
            }else if(forme==4){
                const float couvercle=smoothstep(.28f,.36f,uv.x);
                const float bague=1.f-smoothstep(.02f,.062f,abs(uv.x+.14f));
                const float3 verre=lerp(teinte.rgb*.57f,float3(.66f,.88f,.95f),limbe*.57f);
                c=lerp(verre*(.46f+.66f*lumiere)+reflet*(.18f+.36f*limbe),
                       float3(.52f,.59f,.61f)*lumiere+reflet*.22f,max(couvercle,bague));
            }else if(forme==5){
                const float ceinture=1.f-smoothstep(.062f,.100f,abs(uv.x));
                const float variation=.69f+.27f*saturate(dot(n,cle))+.17f*limbe;
                c=teinte.rgb*variation*(1.f-.32f*ceinture)+reflet*(.19f+.26f*limbe);
            }
        }else{
        float bande=1-.58f*(1-smoothstep(.018f,.056f,abs(v.uv.x)));
        if(matiere.x>.5f)
            c=lerp(c*.25f,c*1.6f,smoothstep(-.037f,.038f,v.uv.x))*bande;
        else
            c*=.93f+.11f*smoothstep(.015f,.065f,abs(v.uv.y-v.uv.x*.37f));
        c *= .53f+.48f*saturate(dot(n,l));
        c += spec*.7f+g*.24f;
        }
    } else if(mat==10){
        const float3 rayon=normalize(q-oeil.xyz);
        const float r=length(cross(centre.xyz-oeil.xyz,rayon))/max(.5f*taille.x,.001f);
        if(r>=1.f)discard;
        c=teinte.rgb*(1.f-.55f*smoothstep(.22f,1.f,r));
    } else if(mat==6) {
        c *= .4f+.7f*g;
    } else {
        c *= .95f+rail*.22f;
        if(mat==9)c+=neons[secteur].rgb*(.24f*crete);
    }
    if(mat==3&&ouvertures[1].rotation.w>.5f){
        const float3 local=(q-centre.xyz)/max(taille.xyz,float3(1.f,1.f,1.f));
        const float e=max(abs(local.x),abs(local.y));
        const float joint=smoothstep(.417f,.492f,e)*abs(n.z);
        const float gravure=smoothstep(.26f,.275f,e)*(1.f-smoothstep(.293f,.305f,e))*abs(n.z);
        const float biseautage=smoothstep(.395f,.429f,e)*(1.f-smoothstep(.455f,.484f,e))*abs(n.z);
        c*=1.f-.46f*joint-.18f*gravure;
        c+=teinte.rgb*(.16f*biseautage+.085f*gravure);
    }
    if(impact.w>.0001f&&mat<=3){
        const float3 delta=impact.xyz-q;
        const float distanceImpact=length(delta);
        const float atteinte=1.f-smoothstep(0.f,max(.001f,eclat.w),distanceImpact);
        const float inclinaison=.18f+.82f*abs(dot(n,delta/max(distanceImpact,1.f)));
        const float attenuation=1.f+dot(delta,delta)/90000.f;
        c+=eclat.rgb*(impact.w*.48f*atteinte*atteinte*inclinaison/attenuation);
    }
    // Garder le niveau des noirs de la version rendue précédente tant
    // que les masques ORME n'ont pas été transférés. Le miroir reste HDR.
    const float d=max(0.f,q.z-oeil.z);
    const float brume=(1.f-exp(-d*.00021f))*.83f;
    const float3 fond=float3(.009f,.014f,.026f)+.052f*neons[secteur].rgb;
    c=lerp(c,fond,brume);
    if(arcade.x>.001f && mat<=2){
        float bord=smoothstep(.34f,.9f,max(abs(q.x)/max(monde.x,1.f),abs(q.y)/max(monde.y,1.f)));
        float onde=.5f+.5f*sin(q.z*(.013f+abs(optique.x)*.027f)+q.y*.025f-arcade.z*21);
        c+=chroma.rgb*bord*onde*arcade.x*.32f;
    }
    // La face est plane à une extrémité de l'épaisseur réelle de la porte.
    // Ne jamais altérer la lèvre, le chant ni les triangles du passage.
    const bool cloisonVision=mat==2&&abs(n.z)>.5f&&
        min(abs(v.repos.z-centre.z),abs(v.repos.z-centre.z-angles.w))<.035f;
    const bool solideVision=mat==3||cloisonVision;
    if((mat<=1||(solideVision&&visionReglages.y<.5f))&&visionDose.x>.001f&&int(visionDose.z)%8<4){
        const float3 prismesA[4]={float3(.97,.15,.63),float3(.91,.34,.06),
                                  float3(.49,.13,.98),float3(.10,.80,.62)};
        const float3 prismesB[4]={float3(.10,.50,1),float3(.46,.13,.87),
                                  float3(.12,.83,.94),float3(.71,.91,.16)};
        const int genre=clamp(int(visionDose.z)%4,0,3);
        const float flux=.5f+.5f*sin(q.z*.0046f-visionDose.y*.92f+1.65f*q.x/max(monde.x,1.f));
        const bool damier=visionDose.z>=56.f;
        const bool voute=visionDose.z>=48.f&&!damier;
        const bool dub=visionDose.z>=40.f&&!voute&&!damier;
        const bool fractal=visionDose.z>=32.f&&!dub;
        const bool bleu=visionDose.z>=24.f&&!fractal;
        const bool rouge=visionDose.z>=16.f&&!bleu;
        const bool conte=visionDose.z>=8.f&&!rouge&&!bleu;
        const float tresse=.5f+.5f*cos(q.z*.0061f+7.4f*q.y/max(monde.y,1.f)-visionDose.y*.64f);
        const float3 pigment=damier?lerp(float3(.45f,.13f,.01f),float3(1.f,.67f,.18f),flux):
            voute?lerp(float3(.055f,.19f,.32f),float3(.70f,.89f,.99f),.51f*flux+.49f*tresse):
            dub?lerp(float3(.025f,.43f,.12f),float3(.65f,.91f,.17f),
                                     smoothstep(.20f,.90f,.65f*tresse+.35f*flux)):
            fractal?lerp(float3(.016f,.47f,.44f),float3(.77f,.89f,.40f),flux):
            bleu?lerp(float3(.055,.15,.57),float3(.63,.91,1.),flux*flux):
            rouge?lerp(float3(.43,.025,.048),float3(1.,.47,.075),flux*flux):
            conte?lerp(float3(.14,.08,.23),float3(1,.80,.65),flux):
            lerp(prismesA[genre],prismesB[genre],flux);
        const float niveau=clamp(dot(max(c,0.f),float3(.2126,.7152,.0722)),.04f,.78f);
        const float irisation=.47f+.25f*abs(n.z)+.18f*flux;
        if(!solideVision)
            c=lerp(c,pigment*(.28f+niveau*1.35f),saturate(visionDose.x*irisation));
        else {
            const float distanceSurface=length(q-oeil.xyz);
            const float visible=smoothstep(85.f,250.f,distanceSurface)*(1.f-smoothstep(4300.f,6800.f,distanceSurface));
            float phaseA=q.x*.020f+q.y*.015f+q.z*.006f-1.10f*visionDose.y;
            float phaseB=q.y*.027f-q.x*.011f-q.z*.009f+.72f*visionDose.y;
            if(dub){
                const float2 uv=q.xy/max(monde.xy,float2(1.f,1.f));
                const float k=.91f*(q.z*.0037f)-.56f*(visionDose.y*.91f);
                const float2 rubans=phaseTresseDub(uv.x,uv.y,k);
                phaseA=2.4f*rubans.x;phaseB=2.4f*rubans.y;
            }
            const float vague=sin(phaseA)*.56f+sin(phaseB)*.29f+sin(phaseA*2.07f+phaseB*.62f)*.15f;
            const float forceSurface=saturate(visionDose.x*visible);
            const float3 axeSurface=float3(1.f,.10f,.23f);
            const float3 tangenteVision=normalize(axeSurface-n*dot(n,axeSurface)+.001f);
            const float3 normaleVision=normalize(n+forceSurface*(tangenteVision*cos(phaseA)*.48f+cross(n,tangenteVision)*cos(phaseB)*.31f));
            const float lampe=.35f+.65f*abs(dot(normaleVision,normalize(float3(-.41f,-.37f,-.83f))));
            const float ombre=.54f+.44f*smoothstep(-.8f,.78f,vague);
            float3 pierre=pigment*(.20f+lampe*(.33f+.80f*niveau))*ombre;
            if(dub){
                const float relief=smoothstep(-.44f,.56f,vague);
                const float rasant=smoothstep(.22f,.80f,lampe);
                const float crete=relief*(.37f+.63f*rasant);
                const float3 ombreDub=pigment*(.18f+.36f*niveau);
                const float3 lumiereDub=lerp(pigment,float3(.60f,.76f,.34f),.30f)*
                    (.54f+.59f*niveau);
                pierre=lerp(ombreDub,lumiereDub,crete);
            }
            c=lerp(c,pierre,forceSurface*(cloisonVision?.69f:.81f));
        }
    }
    const int gravure=sculpture(visionDose.z);
    if(gravure!=0&&visionDose.x>.001f&&int(visionDose.z)%8<4&&
       (mat<=1||(solideVision&&visionReglages.y<.5f))){
        c=matiereVision(c,v.repos,n,gravure,visionDose.y,visionDose.x,
                        v.repos.z-oeil.z,mat<=1,taille.x<=5.f);
        c*=1.f+v.rasantVision;
    }
    const float a=saturate(teinte.a);
    if(mat==0 && visionGlyphes.x>.001f){
        const float2 grave=pluieGravee(repos,n,visionGlyphes);
        const float clair=saturate(dot(c,float3(.21f,.72f,.07f)));
        const float biais=.4f+.6f*abs(dot(n,normalize(float3(.45f,.68f,.41f))));
        c=lerp(c,c*float3(.72f,1.04f,.84f),grave.x*.66f);
        c+=float3(.035f,.46f,.19f)*grave.x*(.52f+.42f*clair)*biais+
           float3(.065f,.27f,.10f)*grave.y*biais;
    }
    if(mat<=1)c=eclairerNervure(c,v.nervures,pulsation);
    return float4(c*a,a);
}


struct CompositionVert {float4 clip : SV_Position; float2 uv : TEXCOORD0;};
CompositionVert plein(uint rang : SV_VertexID){
    CompositionVert v;
    v.uv=float2((rang<<1)&2,rang&2);
    v.clip=float4(v.uv*float2(2.f,-2.f)+float2(-1.f,1.f),0.f,1.f);
    return v;
}
float4 halo(CompositionVert v) : SV_Target {
    const float2 texel=1.f/max(floor(composition.zw*.25f),float2(1.f,1.f));
    float3 c=float3(0,0,0);
    float poids=0.f;
    [unroll] for(int yi=-2;yi<=2;++yi)[unroll] for(int xi=-2;xi<=2;++xi){
        const float2 delta=float2(xi,yi);
        const float w=exp(-.34f*dot(delta,delta));
        const float3 e=sceneHDR.SampleLevel(bordTexture,v.uv+delta*texel*1.6f,0).rgb;
        const float l=max(e.r,max(e.g,e.b));
        const float contribution=max(0.f,l-.86f)/max(l,.001f);
        c+=e*(contribution*w);poids+=w;
    }
    return float4(c/poids,1.f);
}
static float hashPixel(float2 p){
    float3 v=frac(float3(p.xyx)*.1031f);
    v+=dot(v,v.yzx+33.33f);
    return frac((v.x+v.y)*v.z);
}
float4 etalonnage(CompositionVert v) : SV_Target {
    // Le viseur, la bille et le HUD ne servent jamais d'entrée au mirage.
    // La scène HDR change seulement en bordure, avant le compositing du HUD.
    float3 c=float3(sceneHDR.SampleLevel(bordTexture,v.uv,0).rgb);
    float3 lueur=float3(haloHDR.SampleLevel(bordTexture,v.uv,0).rgb)*.19f;
    const float capsule=saturate(refractionProfil.x);
    const float intensite=saturate(.98f*capsule);
    float3 particules=0.f;
    if(intensite>.001f){
        const float2 q=v.uv-.5f;
        const float distance=length(q*float2(1.05f,1.f));
        const float exterieur=smoothstep(.300f,lerp(.590f,.477f,capsule),distance);
        // Les six sphères partagent la réserve : un côté du prisme
        // ne peut pas récupérer la silhouette d'une autre bille.
        float marge=1.f;
        if(exterieur>.001f){
            for(int i=0;i<min(6,int(refractionProfil.w));++i){
                const float4 b=refractionBilles[i];
                const float distance=length((v.uv-b.xy)*float2(1.15f,1.f));
                marge=min(marge,distance-b.z);
                if(marge<=0.f)break;
            }
            // Le contour de visée garde sa position et ses pixels jusque
            // dans la bande externe. Ne pas protéger toute la vitre.
            if(refractionProfil.x>.001f)for(int i=0;i<2;++i){
                const float4 b=refractionCadres[i];
                if(b.z<=0.f)break;
                const float2 d=abs(v.uv-b.xy)-b.zw;
                const float bordure=abs(max(d.x,d.y))-.019f;
                marge=min(marge,bordure);
            }
            if(capsule>.001f)for(int i=0;i<4;++i){
                const float4 b=refractionSas[i];
                if(b.z<=0.f)break;
                const float2 d=abs(v.uv-b.xy)-b.zw;
                // Toute l'ouverture et son contour restent lisibles.
                // Cette distance borne aussi les lectures des traînées.
                marge=min(marge,max(d.x,d.y)-.018f);
            }
        }
        const int variante=int(refractionProfil.z+.5f);
        const bool rougeVision=variante==33;
        const bool bleueVision=variante==34;
        const bool dubVision=variante==35;
        const float retenue=dubVision?.40f:bleueVision?.68f:rougeVision?.78f:1.f;
        const float force=exterieur*smoothstep(0.f,.117f,marge)*intensite*retenue;
        if(force>.001f){
            const float phase=refractionProfil.y*(dubVision?.34f:bleueVision?.70f:1.f);
            const float2 normale=q/max(.001f,length(q));
            const float2 tangent=float2(-normale.y,normale.x);
            const float signature=.96f*capsule;
            // La capsule seule pilote la réfraction Win32.
            // Motifs distincts : respiration du dôme, plaques en cascade,
            // lentilles jumelles ou courants d'air qui replient les parois.
            const int motif=variante%4;
            const float distorsion=variante>=8&&variante<32?capsule:0.f;
            const float densite=13.f+.47f*refractionSignature.w;
            const float anneau=sin(distance*densite-phase*1.53f);
            const float spirale=sin(dot(normale,float2(.69f,-.48f))*2.8f
                +distance*(densite*.73f)+phase*1.37f);
            const float plaques=sin(28.f*q.y+9.f*q.x-phase*1.65f);
            const float jumeau=sin(16.f*q.x-17.f*q.y+phase*1.40f);
            float pli=anneau,torsion=spirale;
            if(motif==1){pli=plaques;torsion=jumeau*.48f;}
            if(motif==2){pli=.61f*anneau+.39f*jumeau;torsion=spirale*q.x*2.f;}
            if(motif==3){pli=.55f*spirale+.45f*plaques;torsion=anneau;}
            // Les capsules (pas la poussée, ni l’accent de chapitre) ouvrent
            // quatre visions. Trois octaves lisses, aucun découpage stroboscopique.
            float figure=0.f;
            float3 pigment=0.f;
            if(capsule>.001f){
                const float theta=atan2(q.y,q.x);
                const float vivant=phase*1.38f;
                const float expansion=distance*26.f-vivant;
                float motifBas=0.f,motifHaut=0.f;
                switch(motif){
                    case 1:{ // Décalages VHS, balayage diagonal ambre et fuchsia.
                        const float x=q.y*39.f+q.x*13.f-vivant;
                        const float y=q.x*18.f-vivant*.31f;
                        motifBas=sin(x+1.40f*sin(y));
                        motifHaut=sin(x*2.08f+.73f*sin(y*2.1f));
                        pigment=lerp(float3(.92f,.075f,.39f),float3(1.f,.67f,.14f),.5f+.5f*sin(x*.31f));
                        break;
                    }
                    case 2:{ // Yeux jumelés : les deux champs s’enroulent sans objets fictifs.
                        const float2 a=q-float2(.19f,-.085f),b=q+float2(.19f,-.085f);
                        const float u=length(a)*37.f-vivant,v=length(b)*35.f-vivant*.83f;
                        motifBas=sin(u)*cos(v);
                        motifHaut=cos(u*2.1f+v*.45f)*sin(v*1.9f);
                        pigment=lerp(float3(.59f,.16f,.97f),float3(.12f,.88f,.95f),.5f+.5f*cos(u-v));
                        break;
                    }
                    case 3:{ // Filaments biologiques bleu-vert à double torsade.
                        const float x=17.f*q.x+19.f*q.y+sin(q.y*13.f-vivant)*2.65f;
                        const float y=21.f*q.y-10.f*q.x+sin(q.x*12.f+vivant)*2.25f;
                        motifBas=sin(x)*sin(y);
                        motifHaut=sin(x*2.13f+.45f*y)*cos(y*1.94f);
                        pigment=lerp(float3(.046f,.74f,.85f),float3(.61f,.93f,.18f),.5f+.5f*sin(x*.42f-y*.36f));
                        break;
                    }
                    default:{ // Kaléidoscope prismatique, six pétales à octaves imbriquées.
                        const float pliage=cos(theta*6.f-vivant*.58f);
                        motifBas=cos(expansion+pliage*2.48f);
                        motifHaut=cos(expansion*2.f+2.f*cos(theta*12.f+vivant*.63f));
                        pigment=.55f+.40f*cos(float3(0,2.0944f,4.1888f)+theta*3.f+distance*8.f-vivant*.8f);
                        break;
                    }
                }
                figure=.67f*motifBas+.24f*motifHaut+.09f*sin(2.f*motifBas+expansion*3.1f);
                pli=lerp(pli,figure,.82f*capsule);
                torsion=lerp(torsion,motifHaut,.75f*capsule);
            }
            // La vision reste en périphérie et toutes les lectures sont
            // ensuite bornées par les masques de bille, raquette et ouverture.
            if(rougeVision){
                const float facette=sin(13.f*abs(q.x)+26.f*q.y-phase*1.27f);
                pli=.77f*(2.f*sqrt(.025f+.975f*facette*facette)-1.f);
                torsion=facette*.25f;
            }else if(bleueVision){
                const float halo=cos(19.f*distance-phase*.83f);
                pli=.32f*halo;
                torsion=.52f*sin(8.f*q.y+phase*.67f);
            }else if(dubVision){
                pli=.23f*sin(7.f*q.y+phase*.94f);
                torsion=.16f*cos(8.f*q.x-phase*.81f);
                figure*=.46f;
            }
            const float radial=signature*(.052f*refractionSignature.x+(.084f+.115f*capsule)*pli);
            const float axial=signature*((.060f+.088f*capsule)*refractionSignature.y*torsion);
            const float biais=variante>=16?1.f:-1.f;
            const float etirement=distorsion*.082f*sin(9.f*q.y+6.f*q.x+phase*.91f);
            float2 delta=(normale*(radial*(1.f+.70f*distorsion)+etirement*biais)+
                          tangent*(axial*(1.f+1.21f*distorsion)-etirement*.71f))*force*(1.f+.42f*capsule);
            // Même en additionnant les trois canaux, on parcourt moins
            // que la distance libre vers n'importe quel disque protégé.
            const float reserve=max(0.f,marge)*lerp(.38f,.59f,max(distorsion,capsule*.81f));
            delta*=min(1.f,reserve/max(.0001f,length(delta)));
            const float spectre=signature*(.018f+.037f*saturate(refractionSignature.z)+.037f*distorsion)*force;
            float2 divergence=(normale*.72f+tangent*.28f)*spectre;
            divergence*=min(1.f,(reserve*.45f)/max(.0001f,length(divergence)));
            const float2 uvReplie=v.uv+delta;
            const float3 coeur=float3(sceneHDR.SampleLevel(bordTexture,uvReplie,0).rgb);
            const float3 ambre=float3(sceneHDR.SampleLevel(bordTexture,uvReplie+divergence,0).rgb);
            const float3 azur=float3(sceneHDR.SampleLevel(bordTexture,uvReplie-divergence,0).rgb);
            const float3 front=float3(ambre.r,coeur.g,azur.b);
            const float3 echo=float3(sceneHDR.SampleLevel(bordTexture,v.uv-delta*lerp(.74f,.99f,distorsion),0).rgb);
            // Deux images réellement distinctes mais gain convexe : pas
            // d'ajout de blanc violent ni d'inversion brusque de luminosité.
            const float fantome=signature*force*(motif==2?lerp(.43f,.55f,capsule):lerp(.31f,.41f,capsule));
            c=lerp(c,lerp(front,echo,fantome),saturate(force*(.83f+.48f*signature+.64f*capsule+.31f*distorsion)));
            if(capsule>.001f){
                // Pigmentation liée au motif (pas un filtre uniforme). Mélange
                // convexe en HDR, aucun clignotement noir/blanc ni gain global.
                const float cretes=smoothstep(.15f,.82f,figure);
                const float creux=smoothstep(.19f,.81f,-figure);
                const float niveau=clamp(dot(c,float3(.2126f,.7152f,.0722f)),.07f,.80f);
                const float3 prisme=pigment*(.31f+.91f*niveau);
                c=lerp(c*(1.f-.19f*force*capsule*creux),prisme,.77f*force*capsule*cretes);
            }
            const float3 haloCourt=float3(haloHDR.SampleLevel(bordTexture,uvReplie-divergence,0).rgb);
            const float3 haloLong=float3(haloHDR.SampleLevel(bordTexture,uvReplie+divergence,0).rgb);
            lueur=lerp(lueur,float3(haloLong.r,(haloLong.g+haloCourt.g)*.5f,haloCourt.b)*.20439394f,.81f*force);
            const float2 g=v.uv*float2(63.f,39.f);
            const float2 cellule=floor(g);
            const float h=hashPixel(cellule);
            const float2 proche=frac(g)-.5f-.23f*float2(sin(phase*1.9f+h*62.f),cos(phase*1.4f+h*42.f));
            const float noyau=(1.f-smoothstep(.040f,.19f,length(proche)))*smoothstep(.75f,.96f,h);
            const float couronne=smoothstep(.12f,.19f,length(proche))*(1.f-smoothstep(.19f,.28f,length(proche)))*smoothstep(.92f,.996f,h);
            const float3 teinte=.61f+.39f*cos(float3(0,2.094f,4.189f)+phase*.9f+h*6.283f);
            const float interference=.54f+.46f*sin(phase*.89f+distance*38.f+q.x*q.y*16.f);
            const float3 ondeContinue=.68f+.32f*cos(float3(0,2.094f,4.189f)+distance*18.f+phase*.9f);
            particules=(1.f-.83f*capsule)*(teinte*force*(.62f*noyau+.24f*couronne)+
                       .105f*ondeContinue*force*interference);
        }
    }
    return float4(couleurFilm(c+lueur+particules),1.f);
}

// Le cockpit s'affiche après la lumière et le halo du vaisseau : ni la
// distorsion lumineuse ni l'exposition ne modifient ses indications.
Texture2D cockpitGDI : register(t6);
float4 surimpression(CompositionVert v) : SV_Target {
    const float4 vitre=cockpitGDI.SampleLevel(bordTexture,v.uv,0);
    const float3 c=vitre.rgb;
    const float valeurUI=max(c.r,max(c.g,c.b));
    const float2 pente=float2(ddx(vitre.a),ddy(vitre.a));
    const float2 pas=float2(ddx(v.uv.x),ddy(v.uv.y));
    if(valeurUI<.0001f)discard;
    // Le texte et Confort restent stables. Aucun prélèvement hors des plaques.
    [branch] if(vitre.a<.12f||valeurUI>.58f)return float4(c,1.f);
    const float biseau=saturate((vitre.a-.50f)*2.2f);
    const float2 uv=v.uv+clamp(pente*28.f,-5.f,5.f)*biseau*pas;
    const float2 rayon=(5.5f-3.f*biseau)*pas;
    // Échantillons bilinéaires du décor et halo déjà réduit par la composition.
    float3 fond=sceneHDR.SampleLevel(bordTexture,uv,0).rgb*2.f;
    fond+=sceneHDR.SampleLevel(bordTexture,uv+rayon,0).rgb;
    fond+=sceneHDR.SampleLevel(bordTexture,uv-rayon,0).rgb;
    fond+=sceneHDR.SampleLevel(bordTexture,uv+rayon*float2(-1,1),0).rgb;
    fond+=sceneHDR.SampleLevel(bordTexture,uv+rayon*float2(1,-1),0).rgb;
    fond=couleurFilm(fond/6.f+.16f*haloHDR.SampleLevel(bordTexture,uv,0).rgb);
    const float transmission=saturate(vitre.a*2.f)*(1.f-smoothstep(.15f,.58f,valeurUI));
    return float4(c+fond*transmission*(.105f+.19f*biseau),1.f);
}

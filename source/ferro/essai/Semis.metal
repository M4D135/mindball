// Essai « les rebonds qui construisent » : verre taillé, éclats, boule teintée
// et trajet annoncé. Repères et constantes communs à Jeu.metal, sans y toucher.
#include <metal_stdlib>
using namespace metal;

struct Camera {float4 projection,monde,ambiance,neon,oeil;};
struct Reflet {float4 tint[2],mat[2],neon[2],sections,raquette,glow,atmosphere,arcade,chroma,optique,onde,ondeBis,rythme,pulsation;};
struct Cristal {
    float4 centre;  // xyz, couleur
    float4 demi;    // demi-côtés, faces cachées en bits
    float4 origine; // départ de la casse, avancement des éclats de 0 à 1
    float4 vie;     // âge, note, axe de pousse, sens
    float4 divers;  // graine, allumage, joints en bits, biseau
};
struct Image {
    float4 boule;       // xyz, présence
    float4 teinteBoule; // rgb, force de sa lumière
    float4 vitre;       // xyz, demi-côté
    float4 temps;       // secondes, phase du temps musical, basses, confort
    float4 teintes[5];
};
struct Coin {float4 coin,normale;};
struct Maille {float4 point,normale;};

static float3 hasard(float3 p){
    p=fract(p*float3(.1031f,.1030f,.0973f));
    p+=dot(p,p.yxz+33.33f);
    return fract((p.xxy+p.yxx)*p.zyx);
}
static float4 projeter(float3 q,constant Camera& c,constant float4& plan){
    const float z=q.z-c.oeil.z;
    const float aspect=c.projection.x/max(c.projection.y,1.f);
    const float x=(q.x-c.oeil.x)*c.projection.z/max(c.monde.y*aspect,1.f);
    const float vueY=(plan.x>.5f?2.f*plan.y-q.y:q.y)-c.oeil.y;
    const float y=-vueY*c.projection.z/max(c.monde.y,1.f);
    return float4(x,y,(z-2.f)*(12000.f/11998.f),z);
}
static float3 neons(texture2d<float> hdr,float3 r,float lod){
    constexpr sampler equirect(s_address::repeat,t_address::clamp_to_edge,filter::linear,mip_filter::linear);
    const float3 ue=float3(r.z,r.x,-r.y);
    const float2 uv=float2(.5f+atan2(ue.y,ue.x)/(2*M_PI_F),acos(clamp(ue.z,-1.f,1.f))/M_PI_F);
    return hdr.sample(equirect,uv,level(lod)).rgb*2.4f;
}
// Ce qu'un rayon rencontre dans le couloir : parois, liserés, lumières.
static float3 decor(float3 p,float3 r,float lod,constant Camera& c,constant Reflet& e,
                    texture2d<float> murA,texture2d<float> murB,texture2d<float> hdr){
    constexpr sampler motif(address::repeat,filter::linear,mip_filter::linear);
    float tx=abs(r.x)<.0001f?1e6f:((r.x<0?-1.f:1.f)*c.monde.x-p.x)/r.x;
    float ty=abs(r.y)<.0001f?1e6f:((r.y<0?-1.f:1.f)*c.monde.y-p.y)/r.y;
    tx=tx>0?tx:1e6f;ty=ty>0?ty:1e6f;
    const float d=min(tx,ty);
    const float3 q=p+r*min(d,8500.f);
    const int s=e.sections.y>.5f&&q.z>=e.sections.x?1:0;
    const float2 uv=(tx<ty?q.zy:q.zx)*(1.f/440.f);
    const float3 mur=(s?murB.sample(motif,uv,level(2.f+lod)).rgb:murA.sample(motif,uv,level(2.f+lod)).rgb)*e.tint[s].rgb;
    const float2 coin=max(c.monde.xy-abs(q.xy),0.f);
    const float hv=exp(-max(coin.x,coin.y)/(17.f+9.f*lod));
    const float3 lumiere=mur*(tx<ty?.42f:.62f)+e.neon[s].rgb*(.030f+1.45f*hv);
    const float3 tunnel=mix(float3(.014f,.017f,.030f),lumiere,exp(-d*.00030f));
    return tunnel*.72f+min(neons(hdr,r,lod),float3(3.2f))*.40f;
}

// Retient l'excès de lumière sans délaver : la teinte ne bouge pas.
static float3 retenir(float3 c,float seuil,float plafond){
    const float m=max(c.r,max(c.g,c.b));
    if(m<=seuil)return c;
    const float e=plafond-seuil;
    return c*((seuil+e*(1.f-exp(-(m-seuil)/e)))/m);
}

struct SCristal {
    float4 clip [[position]];
    float3 monde;
    float3 normale [[flat]];
    float3 centre [[flat]];
    float3 demi [[flat]];
    float4 vie [[flat]];    // couleur, âge, note, allumage
    float4 divers [[flat]]; // graine, éclat, joints, opacité propre
};
// Sort de sa face d'appui, dépasse un peu, se pose.
static float pousser(float t){
    t=clamp(t/.34f,0.f,1.f);
    const float u=t-1.f;
    return 1.f+2.35f*u*u*u+1.35f*u*u;
}
static bool dos(float3 n,float3 p,constant Camera& c,constant float4& plan){
    float3 oeil=c.oeil.xyz;
    if(plan.x>.5f)oeil.y=2.f*plan.y-oeil.y;
    return dot(n,p-oeil)>=0.f;
}
vertex SCristal cristalSommet(uint n [[vertex_id]],uint i [[instance_id]],
    constant Coin* maille [[buffer(0)]],constant Cristal* cristaux [[buffer(1)]],
    constant Camera& c [[buffer(2)]],constant float4& plan [[buffer(3)]]){
    constant Cristal& k=cristaux[i];
    const Coin v=maille[n];
    const uint caches=uint(k.demi.w+.5f),besoin=uint(v.normale.w+.5f);
    SCristal s;
    s.clip=float4(2,2,2,1);
    float3 demi=k.demi.xyz,centre=k.centre.xyz;
    const float age=k.vie.x;
    if(age<.62f){
        const int axe=int(k.vie.z+.5f);
        const float sens=k.vie.w;
        float3 e=float3(mix(.34f,1.f,smoothstep(0.f,.20f,age)));
        e[axe]=age<=0.f?0.f:pousser(age);
        const float base=centre[axe]-sens*demi[axe];
        demi*=e;
        centre[axe]=base+sens*demi[axe];
    }
    s.normale=normalize(v.normale.xyz);
    s.centre=centre;s.demi=demi;
    s.vie=float4(k.centre.w,age,k.vie.y,k.divers.y);
    s.divers=float4(k.divers.x,0.f,k.divers.z,0.f);
    s.monde=centre;
    if((caches&besoin)!=0u||demi.x*demi.y*demi.z<=1.f)return s;
    // Biseau sur les arêtes libres ; les faces jointes vont jusqu'au bord.
    const float b=min(k.divers.w,.40f*min(demi.x,min(demi.y,demi.z)));
    const int face=int(v.coin.w+.5f)/2;
    float3 p=v.coin.xyz*demi;
    for(int j=0;j<3;++j){
        if(j==face)continue;
        const uint bit=1u<<uint(2*j+(v.coin[j]>0.f?1:0));
        if((caches&bit)==0u)p[j]-=v.coin[j]*b;
    }
    s.monde=centre+p;
    if(dos(s.normale,s.monde,c,plan))return s;
    s.clip=projeter(s.monde,c,plan);
    return s;
}

// Chaque couleur a sa taille : table, cannelures, losanges, ondes. On la
// reconnaît donc aussi sans distinguer les teintes.
static float2 taille(float2 u,int genre,thread float& arete){
    float2 p=0.f;
    float m=0.f;
    if(genre==1){
        const float2 a=abs(u);
        const float r=max(a.x,a.y);
        m=1.f-smoothstep(0.f,.05f,abs(r-.44f));
        if(r>.44f){
            p=a.x>a.y?float2(sign(u.x),0.f):float2(0.f,sign(u.y));
            m=max(m,1.f-smoothstep(0.f,.05f,abs(a.x-a.y)));
        }
        p*=.40f;
    }else if(genre==2){
        const float t=fract(u.x*2.f+.5f)*2.f-1.f;
        p.x=.66f*t;
        m=smoothstep(.88f,1.f,abs(t));
    }else if(genre==3){
        const float2 t=fract(float2(u.x+u.y,u.x-u.y)*1.05f+.5f)*2.f-1.f;
        const float2 f=abs(t.x)>abs(t.y)?float2(sign(t.x),0.f):float2(0.f,sign(t.y));
        p=(f.x*float2(1,1)+f.y*float2(1,-1))*.30f;
        const float2 a=abs(t);
        m=max(smoothstep(.90f,1.f,max(a.x,a.y)),1.f-smoothstep(0.f,.09f,abs(a.x-a.y)));
    }else{
        const float r=length(u);
        const float t=fract(r*2.1f)*2.f-1.f;
        p=u/max(r,.06f)*t*.52f;
        m=smoothstep(.86f,1.f,abs(t));
    }
    arete=m;
    return p;
}
struct Facette {float3 n;float arete;};
static Facette facetter(float3 n,float3 local,float3 demi,int genre,float nettete){
    const float3 a=abs(n);
    float3 t1,t2;float2 u;
    const float3 r=local/max(demi,float3(1.f));
    if(a.z>.8f){t1=float3(1,0,0);t2=float3(0,1,0);u=r.xy;}
    else if(a.x>.8f){t1=float3(0,0,1);t2=float3(0,1,0);u=r.zy;}
    else if(a.y>.8f){t1=float3(0,0,1);t2=float3(1,0,0);u=r.zx;}
    else return {n,1.f}; // biseau : plan net
    float arete;
    const float2 p=taille(u,genre,arete)*nettete;
    return {normalize(n+t1*p.x+t2*p.y),arete*nettete};
}
constant float3 lampe=float3(-.45f,-.72f,-.53f);

fragment half4 cristalPixel(SCristal v [[stage_in]],constant Camera& c [[buffer(2)]],
    constant Reflet& e [[buffer(3)]],constant float4& plan [[buffer(5)]],constant Image& im [[buffer(10)]],
    texture2d<float> murA [[texture(3)]],texture2d<float> murB [[texture(4)]],texture2d<float> hdr [[texture(5)]]){
    if(plan.x>.5f&&v.monde.y>plan.y+.015f)discard_fragment();
    const int genre=clamp(int(v.vie.x+.5f),0,4);
    const float3 col=im.teintes[genre].rgb;
    const bool doux=im.temps.w>.5f;
    float3 oeil=c.oeil.xyz;
    if(plan.x>.5f)oeil.y=2.f*plan.y-oeil.y;
    const float3 V=normalize(v.monde-oeil);
    const float3 local=v.monde-v.centre;
    const float vueZ=max(0.f,v.monde.z-c.oeil.z);
    // Au loin les facettes se fondent au lieu de scintiller.
    const float pixels=length(fwidth(local))/max(1.f,min(v.demi.x,v.demi.y));
    const float nettete=1.f-smoothstep(.035f,.20f,pixels);
    const Facette f=facetter(v.normale,local,v.demi,genre,nettete);
    const float3 N=f.n;
    const float cosinus=saturate(-dot(N,V));
    const float fresnel=.045f+.955f*pow(1.f-cosinus,5.f);

    // Le rayon entre, traverse, puis se réfléchit contre la face du fond.
    float3 T=refract(V,N,1.f/1.46f);
    if(dot(T,T)<.01f)T=V;
    const float3 sens=select(float3(-1.f),float3(1.f),T>=0.f);
    const float3 trajets=(sens*v.demi*1.001f-local)/(T+sens*1e-5f);
    const float d=max(0.f,min(trajets.x,min(trajets.y,trajets.z)));
    const float3 fond=local+T*d;
    const float3 nf=trajets.x<=min(trajets.y,trajets.z)?float3(-sens.x,0,0):
                    trajets.y<=trajets.z?float3(0,-sens.y,0):float3(0,0,-sens.z);
    const Facette g=facetter(nf,fond,v.demi,genre,nettete*.9f);
    const float3 T2=reflect(T,g.n);
    const float3 absorption=exp(-(float3(1.03f)-col)*(d+66.f)*(1.f/80.f));
    const float3 vu=decor(v.monde+T*d,T,1.6f,c,e,murA,murB,hdr);
    const float3 renvoi=decor(v.monde+T*d,T2,1.2f,c,e,murA,murB,hdr);
    const float3 dessus=decor(v.monde,reflect(V,N),.5f,c,e,murA,murB,hdr);
    const float3 traverse=retenir((vu*.74f+renvoi*.98f)*absorption,.30f,.62f);

    // Lumière prise dans la masse : cœur, plans de fracture, boule proche.
    float coeur=0.f,fracture=0.f,proche=0.f;
    const float3 h=hasard(float3(v.divers.x,v.divers.x*1.7f+3.f,v.divers.x*2.3f+9.f));
    const float3 planA=normalize(h-.5f)*.052f,planB=normalize(h.zxy-.5f)*.043f;
    for(int i=0;i<4;++i){
        const float3 p=local+T*d*((float(i)+.5f)*.25f);
        const float3 q=p/v.demi;
        const float centre=exp(-1.5f*dot(q,q));
        coeur+=centre;
        const float a=1.f-abs(sin(dot(p,planA)+h.x*9.f)),b=1.f-abs(sin(dot(p,planB)+h.y*7.f));
        fracture+=(pow(a,22.f)+pow(b,28.f))*(.35f+centre);
        const float3 vers=v.centre+p-im.boule.xyz;
        proche+=1.f/(1.f+dot(vers,vers)*(1.f/(150.f*150.f)));
    }
    coeur*=.25f;fracture*=.25f;proche*=.25f;
    const float basses=doux?0.f:im.temps.z;
    const float naissance=v.vie.y<1.2f?exp(-v.vie.y*4.2f):0.f;
    const float note=v.vie.z*v.vie.z;
    const float allumage=saturate(v.vie.w);
    float3 masse=col*(.10f+.34f*coeur+.16f*basses*coeur);
    masse+=mix(col,float3(1.f),.35f)*fracture*(.22f+.16f*nettete);
    masse+=(col*.80f+im.teinteBoule.rgb*.20f)*proche*proche*.62f*im.teinteBoule.w*im.boule.w;
    masse+=mix(col,float3(1.f),.10f)*(naissance*.60f+note*1.35f)*(.45f+coeur);
    if(allumage>0.f){
        const float onde=doux?.7f:.62f+.38f*sin(im.temps.x*7.f-length(local)*.018f);
        masse+=mix(col,float3(1.f),.30f)*allumage*onde*(.55f+.8f*f.arete+.35f*coeur);
    }
    const float3 demiVecteur=normalize(normalize(lampe)-V);
    const float eclat=pow(saturate(dot(N,demiVecteur)),110.f)*1.35f+pow(saturate(dot(N,demiVecteur)),18.f)*.10f;
    const float lisere=f.arete*(.05f+.17f*pow(1.f-cosinus,2.f));
    // Le reflet garde un peu de la couleur : la matière se lit sous tout angle.
    float3 teinte=(1.f-fresnel)*(traverse+masse)+retenir(dessus,.40f,.80f)*mix(float3(1.f),col,.42f)*fresnel*1.1f;
    teinte+=mix(col,float3(.9f,.96f,1.f),.38f)*lisere;
    teinte=retenir(teinte,.46f,.90f+note*.5f)+float3(.92f,.97f,1.f)*eclat*.62f;

    // Joint sombre et fin entre deux couleurs voisines.
    const uint joints=uint(v.divers.z+.5f);
    if(joints!=0u){
        const float3 bord=v.demi-abs(local);
        float ombre=1.f;
        for(int j=0;j<3;++j){
            const uint bit=1u<<uint(2*j+(local[j]>0.f?1:0));
            if((joints&bit)!=0u&&abs(v.normale[j])<.5f)ombre=min(ombre,smoothstep(.8f,3.4f,bord[j]));
        }
        teinte*=mix(.30f,1.f,ombre);
    }
    // Même brume que le couloir, un peu retenue pour lire les couleurs au loin.
    const float brume=clamp(exp(-vueZ*e.atmosphere.x*.75f),.58f,1.f);
    teinte=mix(float3(.012f,.014f,.026f)+e.neon[0].rgb*.02f,max(teinte,0.f),brume);
    float alpha=mix(.91f,1.f,saturate(fresnel*1.4f+f.arete*.2f));
    // Ce qui passe entre la vitre et l'œil s'efface.
    if(v.vie.w>=0.f&&plan.x<.5f)
        alpha*=smoothstep(c.oeil.z+70.f,im.vitre.z+36.f,v.monde.z);
    return half4(half3(teinte*alpha),half(alpha));
}

// ---- Éclats : la case se défait en morceaux qui gardent sa matière.
constant uint morceaux=18;
vertex SCristal eclatSommet(uint n [[vertex_id]],uint i [[instance_id]],
    constant Coin* maille [[buffer(0)]],constant Cristal* cristaux [[buffer(1)]],
    constant Camera& c [[buffer(2)]],constant float4& plan [[buffer(3)]]){
    constant Cristal& k=cristaux[i/morceaux];
    const uint m=i%morceaux;
    const Coin v=maille[n];
    const float e=k.origine.w,t=e*.55f;
    const float3 h=hasard(float3(float(m)*3.7f+1.f,k.divers.x*5.f+float(m),k.divers.x+7.f));
    const float3 h2=hasard(h*97.f+float(m));
    const float3 grille=float3(float(m%3),float((m/3)%2),float(m/6));
    const float3 nombre=float3(3,2,3);
    const float3 demi=k.demi.xyz;
    const float3 place=((grille+.5f)/nombre*2.f-1.f)*demi+(h-.5f)*demi*.22f;
    float3 d=demi/nombre*(.80f+.36f*h2);
    d*=1.f-smoothstep(.42f,1.f,e);
    float3 vers=k.centre.xyz+place-k.origine.xyz;
    vers=normalize(vers+(h-.5f)*150.f+float3(0,0,.01f));
    const float vitesse=(330.f+560.f*h2.x)*(1.f-.42f*e);
    float3 p=k.centre.xyz+place+vers*vitesse*t+float3(0.f,980.f*t*t*.5f,0.f);
    const float b=.16f*min(d.x,min(d.y,d.z));
    const int face=int(v.coin.w+.5f)/2;
    float3 q=v.coin.xyz*d;
    for(int j=0;j<3;++j)if(j!=face)q[j]-=v.coin[j]*b;
    // Un éclat, pas un dé : allongé, effilé d'un bout, vrillé.
    const int l=int(h.x*2.999f),l1=(l+1)%3,l2=(l+2)%3;
    const float bout=.5f+.5f*v.coin[l],fin=mix(1.f,.10f+.55f*h2.y,bout);
    q[l]*=1.25f+.75f*h2.z;
    q[l1]=q[l1]*fin+d[l1]*(h.y-.5f)*bout;q[l2]=q[l2]*fin*(.45f+.5f*h.z)+d[l2]*(h.z-.5f)*bout;
    const float3 axe=normalize(h2-.5f+float3(.001f));
    const float angle=t*(5.f+9.f*h.y)*(h.x>.5f?1.f:-1.f),co=cos(angle),si=sin(angle);
    const auto tourner=[&](float3 a){return a*co+cross(axe,a)*si+axe*dot(axe,a)*(1.f-co);};
    SCristal s;
    s.clip=float4(2,2,2,1);
    s.normale=tourner(normalize(v.normale.xyz));
    s.centre=p;s.demi=d;
    s.monde=p+tourner(q);
    s.vie=float4(k.centre.w,9.f,0.f,0.f);
    s.divers=float4(h.z,e,0.f,0.f);
    if(e>=1.f||d.x<.4f||dos(s.normale,s.monde,c,plan))return s;
    s.clip=projeter(s.monde,c,plan);
    return s;
}
fragment half4 eclatPixel(SCristal v [[stage_in]],constant Camera& c [[buffer(2)]],
    constant Reflet& e [[buffer(3)]],constant float4& plan [[buffer(5)]],constant Image& im [[buffer(10)]],
    texture2d<float> murA [[texture(3)]],texture2d<float> murB [[texture(4)]],texture2d<float> hdr [[texture(5)]]){
    if(plan.x>.5f&&v.monde.y>plan.y+.015f)discard_fragment();
    const float3 col=im.teintes[clamp(int(v.vie.x+.5f),0,4)].rgb;
    float3 oeil=c.oeil.xyz;
    if(plan.x>.5f)oeil.y=2.f*plan.y-oeil.y;
    // La pièce est déformée : sa vraie normale vient de l'image.
    const float3 V=normalize(v.monde-oeil);
    float3 N=normalize(cross(dfdx(v.monde),dfdy(v.monde)));
    if(dot(N,V)>0.f)N=-N;
    const float cosinus=saturate(-dot(N,V)),fresnel=.05f+.95f*pow(1.f-cosinus,5.f);
    float3 T=refract(V,N,1.f/1.46f);
    if(dot(T,T)<.01f)T=V;
    const float3 vu=decor(v.monde,T,1.8f,c,e,murA,murB,hdr);
    const float3 dessus=decor(v.monde,reflect(V,N),.8f,c,e,murA,murB,hdr);
    const float3 absorption=exp(-(float3(1.03f)-col)*(1.05f+.012f*length(v.demi)));
    const float chaud=exp(-v.divers.y*5.f);
    const float3 demiVecteur=normalize(normalize(lampe)-V);
    float3 teinte=(1.f-fresnel)*(vu*absorption*1.05f+col*(.16f+.80f*chaud*(.4f+.6f*v.divers.x)))+dessus*mix(float3(1.f),col,.40f)*fresnel*1.1f;
    teinte=retenir(teinte,.50f,1.05f)+float3(.95f,.98f,1.f)*pow(saturate(dot(N,demiVecteur)),70.f)*1.2f;
    const float brume=clamp(exp(-max(0.f,v.monde.z-c.oeil.z)*e.atmosphere.x*.75f),.58f,1.f);
    teinte=mix(float3(.012f,.014f,.026f),max(teinte,0.f),brume);
    const float alpha=plan.x<.5f?smoothstep(c.oeil.z+50.f,c.oeil.z+210.f,v.monde.z):1.f;
    return half4(half3(teinte*alpha),half(alpha));
}

// ---- La boule : la sphère chromée du jeu reçoit un cœur de couleur.
struct SBoule {float4 clip [[position]];float3 monde,normale;};
vertex SBoule bouleSommet(uint n [[vertex_id]],constant Maille* maille [[buffer(0)]],
    constant Camera& c [[buffer(2)]],constant float4& plan [[buffer(3)]],constant Image& im [[buffer(10)]]){
    SBoule s;
    s.normale=normalize(maille[n].normale.xyz);
    s.monde=im.boule.xyz+maille[n].point.xyz*80.9f;
    s.clip=projeter(s.monde,c,plan);
    return s;
}
fragment half4 boulePixel(SBoule v [[stage_in]],constant Camera& c [[buffer(2)]],
    constant float4& plan [[buffer(5)]],constant Image& im [[buffer(10)]],constant float& cachee [[buffer(11)]]){
    if(plan.x>.5f&&v.monde.y>plan.y+.015f)discard_fragment();
    float3 oeil=c.oeil.xyz;
    if(plan.x>.5f)oeil.y=2.f*plan.y-oeil.y;
    const float3 V=normalize(v.monde-oeil),N=normalize(v.normale);
    const float face=saturate(-dot(N,V));
    if(face<=0.f)discard_fragment();
    const float3 col=im.teinteBoule.rgb;
    if(cachee>.5f){
        // Vue à travers la matière : un disque net, sans halo.
        const float bord=1.f-smoothstep(.20f,.52f,face);
        const float a=.20f+.46f*bord;
        return half4(half3(mix(col,float3(1.f),.35f)*a),half(a*.72f));
    }
    const float coeur=pow(face,1.7f);
    const float reflet=pow(saturate(dot(reflect(V,N),-normalize(lampe))),38.f);
    float3 teinte=col*(.20f+.62f*coeur)+float3(1.f)*(.16f*pow(face,14.f)+.55f*reflet);
    float alpha=saturate(.50f+.34f*coeur);
    // Bord sombre et net : la boule se détache d'un verre de sa couleur.
    const float bord=1.f-smoothstep(.13f,.36f,face);
    teinte=mix(teinte,col*.035f,bord*.88f);
    alpha=mix(alpha,.94f,bord);
    return half4(half3(teinte),half(alpha));
}

// ---- Le trajet annoncé : un filet de lumière et ses points de choc.
struct Trait {float4 a,b,teinte;}; // xyz + largeur, xyz + abscisse, rgb + force
struct STrait {float4 clip [[position]];float2 uv;float4 teinte [[flat]];float2 suite [[flat]];};
vertex STrait traitSommet(uint n [[vertex_id]],uint i [[instance_id]],constant Trait* traits [[buffer(1)]],
    constant Camera& c [[buffer(2)]],constant float4& plan [[buffer(3)]]){
    constant Trait& t=traits[i];
    constexpr float2 coins[6]={{0,-1},{1,-1},{1,1},{0,-1},{1,1},{0,1}};
    const float2 k=coins[n%6];
    const float4 a=projeter(t.a.xyz,c,plan),b=projeter(t.b.xyz,c,plan);
    const float aspect=c.projection.x/max(c.projection.y,1.f);
    float2 dir=(b.xy/max(b.w,1.f)-a.xy/max(a.w,1.f))*float2(aspect,1.f);
    dir=length(dir)<1e-5f?float2(1,0):normalize(dir);
    const float2 normale=float2(-dir.y,dir.x);
    const float4 p=mix(a,b,k.x);
    // Largeur réelle, jamais sous deux points d'écran.
    const float large=max(t.a.w*c.projection.z/max(c.monde.y,1.f)/max(p.w,1.f),2.6f/max(c.projection.y,1.f));
    STrait s;
    s.clip=p;
    s.clip.xy+=normale*float2(1.f/aspect,1.f)*large*k.y*p.w;
    s.uv=float2(k.x,k.y);
    s.teinte=t.teinte;
    s.suite=float2(t.b.w,distance(t.a.xyz,t.b.xyz));
    return s;
}
fragment half4 traitPixel(STrait v [[stage_in]],constant Image& im [[buffer(10)]],constant float& part [[buffer(11)]]){
    const float profil=1.f-v.uv.y*v.uv.y;
    const float s=v.suite.x+v.uv.x*v.suite.y;
    const float marche=im.temps.w>.5f?.75f:.55f+.45f*smoothstep(.10f,.55f,fract(s*(1.f/190.f)-im.temps.x*1.9f));
    const float i=profil*profil*v.teinte.w*marche*part;
    return half4(half3((v.teinte.rgb*.85f+.30f*pow(profil,6.f))*i),half(i*.30f));
}
struct Repere {float4 centre,teinte,forme;}; // xyz + rayon, rgb + force, genre + avancement
struct SRepere {float4 clip [[position]];float2 uv;float4 teinte [[flat]];float4 forme [[flat]];};
vertex SRepere repereSommet(uint n [[vertex_id]],uint i [[instance_id]],constant Repere* reperes [[buffer(1)]],
    constant Camera& c [[buffer(2)]],constant float4& plan [[buffer(3)]]){
    constant Repere& r=reperes[i];
    constexpr float2 coins[6]={{-1,-1},{1,-1},{1,1},{-1,-1},{1,1},{-1,1}};
    const float2 k=coins[n%6]*1.6f;
    SRepere s;
    float4 p=projeter(r.centre.xyz,c,plan);
    const float aspect=c.projection.x/max(c.projection.y,1.f);
    const float rayon=max(r.centre.w*c.projection.z/max(c.monde.y,1.f),7.f/max(c.projection.y,1.f)*p.w);
    p.xy+=k*float2(rayon/aspect,rayon);
    s.clip=p;s.uv=k;s.teinte=r.teinte;s.forme=r.forme;
    return s;
}
fragment half4 reperePixel(SRepere v [[stage_in]],constant float& part [[buffer(11)]]){
    const int genre=int(v.forme.x+.5f);
    const float r=length(v.uv),l=max(fwidth(r),.012f);
    float i=0.f;
    if(genre==0){ // arrivée : un cercle fixe et un cercle qui se referme
        i=.80f*(1.f-smoothstep(.035f,.035f+2.f*l,abs(r-1.f)));
        const float approche=1.f+.56f*saturate(v.forme.y);
        i+=.62f*(1.f-smoothstep(.022f,.022f+2.f*l,abs(r-approche)))*(1.f-saturate(v.forme.y));
    }else if(genre==1){ // choc qui fera pousser : petit anneau
        i=.75f*(1.f-smoothstep(.10f,.10f+2.f*l,abs(r-.62f)));
    }else if(genre==2){ // couleur brisée : losange plein
        const float d=abs(v.uv.x)+abs(v.uv.y);
        i=.95f*(1.f-smoothstep(.72f,.72f+2.f*l,d));
    }else if(genre==3){ // la porte : quatre pointes
        const float d=pow(abs(v.uv.x),.52f)+pow(abs(v.uv.y),.52f);
        i=1.25f*(1.f-smoothstep(1.04f,1.16f,d));
    }
    i*=v.teinte.w*part;
    return half4(half3(mix(v.teinte.rgb,float3(1.f),.12f)*i),half(i*.60f));
}

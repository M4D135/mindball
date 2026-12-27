// BITUME macOS 0.2.14 · Piste.metal, composition sur textures prémultipliées.
#include <metal_stdlib>
using namespace metal;

constant float2 coin[6]={{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
constexpr sampler bord(address::clamp_to_edge,filter::linear,mip_filter::linear);
inline float carre(float x){return x*x;}
inline float puissance4(float x){return carre(carre(x));}
inline float puissance5(float x){return puissance4(x)*x;}
inline float puissance8(float x){return carre(puissance4(x));}
struct Glyph {float4 pos [[position]];float2 uv;};
vertex Glyph tableau(uint id [[vertex_id]],constant float4& cadre [[buffer(0)]]){
    float2 uv=coin[id%6];
    return {float4((cadre.xy+uv*cadre.zw)*float2(2,-2)+float2(-1,1),0,1),uv};
}
#ifdef RICOCHEY_TRIP
// Le titre est rendu à la résolution de l'écran. Le couloir se prolonge
// dans le chrome par le même calcul d'intersection que le rayon primaire.
static float titreGrain(float2 p){
    float3 q=fract(p.xyx*float3(.1031f,.1030f,.0973f));
    q+=dot(q,q.yzx+33.33f);
    return fract((q.x+q.y)*q.z);
}
static float titreTrait(float x,float largeur){
    return 1.f/(1.f+x*x/(largeur*largeur));
}
static float3 titreRails(float3 o,float3 rayon,float t){
    const float3 azur=float3(.024f,.45f,1.f), ambre=float3(1.f,.122f,.026f);
    const float3 dir=rayon+float3(.000013f,.000013f,.000013f);
    const float2 dim=float2(1.38f,1.f);
    const float2 rencontre=(dim*sign(dir.xy)-o.xy)/dir.xy;
    const float trajet=min(rencontre.x,rencontre.y);
    const float3 q=o+trajet*dir;
    const bool paroi=rencontre.x<rencontre.y;
    const float u=paroi?q.y:q.x/1.38f;
    const float z=q.z+.34f*t;
    const float loin=abs(q.z);
    const float a=abs(u),b=abs(fract(z*.285f)-.5f);
    const float3 teinte=mix(azur,ambre,smoothstep(-.21f,.31f,q.x+.23f*q.y));
    const float paix=1.f/(1.f+.014f*loin*loin);
    const float caisson=smoothstep(.03f,.05f,b)*(1.f-smoothstep(.475f,.496f,b));
    const float neon=paroi?.57f:.74f;
    const float l=abs(a-neon);
    const float tube=titreTrait(l,.010f)*2.9f+titreTrait(l,.055f)*.38f+titreTrait(l,.29f)*.065f;
    const float fenetre=titreTrait(a-.37f,.013f)*1.6f+titreTrait(a-.45f,.004f)*.90f;
    const float coude=titreTrait(1.f-a,.023f);
    float3 mat=float3(.005f,.008f,.025f)*(.3f+.7f*caisson);
    mat+=teinte*(tube*(.24f+.76f*caisson)+coude*1.7f+fenetre*caisson);
    mat+=(teinte+.14f)*titreTrait(b-.03f,.0045f)*(.08f+1.6f*smoothstep(.46f,.95f,a));
    mat+=teinte*titreTrait(a-.25f,.095f)*.18f*smoothstep(.15f,.46f,b);
    mat+=float3(.44f,.67f,1.f)*smoothstep(.955f,.981f,-dir.y)*.65f;
    const float battement=abs(fract(z*.05f-t*.05f)-.5f);
    mat+=teinte*(.18f+.3f*caisson)*titreTrait(battement,.025f);
    mat+=float3(.06f,.12f,.28f)*titreTrait(a-.72f,.55f)*titreTrait(b-.31f,.18f);
    return mat*paix+mix(float3(.025f,.09f,.25f),float3(.95f,.56f,.29f),saturate((loin-10.f)*.04f))*(1.f-paix);
}
static float3 titreBille(float2 uv,float t){
    const float3 n=normalize(float3(uv,-sqrt(max(.0000001f,1.f-dot(uv,uv)))));
    const float3 r=reflect(float3(0.f,0.f,1.f),n);
    const float3 ray=normalize(float3(r.x-.115f*r.z,r.y+.07f*r.x,r.z+.115f*r.x));
    const float3 monde=titreRails(float3(.02f,.13f,.01f)+n*.48f,ray,t);
    const float ciel=smoothstep(-.09f,.02f,-ray.y+.09f*ray.x);
    const float3 base=mix(float3(.011f,.013f,.025f),float3(.057f,.112f,.22f),ciel);
    const float horizon=titreTrait(ray.y-.15f*ray.x,.022f);
    const float3 cle=normalize(float3(-.72f+.12f*sin(t*.4f),-.88f,-.21f));
    const float3 retour=normalize(float3(.84f,.03f,.46f));
    const float3 contour=normalize(float3(-.61f,-.58f,.78f));
    const float k=saturate(dot(r,cle)),a=saturate(dot(r,retour)),b=saturate(dot(r,contour));
    const float3 studio=mix(float3(.006f,.009f,.021f),float3(.26f,.39f,.55f),ciel);
    const float ceinture=abs(ray.y-.16f*ray.x);
    const float latitude=abs(ray.y+.23f*ray.x-.42f);
    const float panneaux=(1.f-smoothstep(.014f,.039f,latitude))*smoothstep(-.7f,.1f,ray.x);
    const float voile=smoothstep(-.6f,.87f,ray.z);
    const float3 azur=float3(.07f,.42f,1.f),orPale=float3(1.f,.36f,.15f);
    float3 miroir=base*.12f+studio*(.12f+.94f*abs(ray.y))+monde*(.38f+.67f*voile);
    miroir*=.12f+.88f*smoothstep(.05f,.37f,ceinture);
    miroir+=float3(.72f,.91f,1.f)*panneaux*1.64f;
    miroir+=mix(azur,orPale,smoothstep(-.35f,.35f,ray.x))*(1.f-smoothstep(.005f,.023f,abs(ceinture-.18f)))*1.13f;
    miroir+=float3(.61f,.78f,1.f)*smoothstep(.68f,.738f,-ray.y)*smoothstep(.95f,.89f,-ray.y)*.87f;
    miroir+=float3(.75f,.89f,1.f)*(smoothstep(.97f,.983f,k)*4.5f+pow(k,14.f)*.73f);
    miroir+=float3(1.f,.12f,.032f)*(pow(a,48.f)*3.f+.14f*pow(a,5.f));
    miroir+=float3(.06f,.5f,1.f)*(pow(b,25.f)*2.3f+.12f*pow(b,3.f));
    miroir+=float3(.024f,.038f,.064f)*horizon;
    const float rebord=pow(1.f+n.z,5.5f);
    miroir+=mix(float3(.12f,.94f,1.8f),float3(2.f,.31f,.056f),smoothstep(-.3f,.6f,n.x))*rebord*2.7f;
    return miroir;
}
// Lettrage d'arcade usiné. Une distance signée commune détermine
// le chanfrein, l'ombre portée, la tranche et la normale de la face.
static float titreBoite(float2 p,float2 r){
    const float2 d=abs(p)-r;
    return length(max(d,0.f))+min(0.f,max(d.x,d.y));
}
// MINDBALL. Une unité par hauteur de capitale, de gauche à droite.
// Chaque groupe partage ses fûts et ses évidements. Les contours
// voisins se recouvrent pour garder le halo continu entre deux lettres.
static float titreLogo(float2 p){
    p.x-=.207f*(1.f-p.y);
    const float y=p.y-.5f;
    float d=titreBoite(float2(p.x-1.23f,y),float2(.13f,.5f));
    if(p.x<1.72f){
        const float u=abs(p.x-.51f);
        const float fut=titreBoite(float2(u-.383f,y),float2(.127f,.5f));
        const float aile=titreBoite(float2(u+.525f*p.y-.349f,p.y-.394f),float2(.137f,.394f));
        d=min(d,min(fut,aile));
    }
    if(p.x>.72f&&p.x<3.04f){
        const float x=p.x-1.88f;
        const float fut=titreBoite(float2(abs(x)-.314f,y),float2(.126f,.5f));
        const float biais=titreBoite(float2(x-y*.625f,y),float2(.138f,.5f));
        d=min(d,min(fut,biais));
    }
    if(p.x>1.68f&&p.x<4.04f){
        const float2 q=float2(p.x-2.40f,p.y);
        const float fut=titreBoite(q-float2(.132f,.5f),float2(.132f,.5f));
        const float dos=titreBoite(q-float2(.42f,.5f),float2(.158f,.238f))-.262f;
        const float vide=titreBoite(q-float2(.42f,.5f),float2(.069f,.183f))-.093f;
        d=min(d,max(min(fut,dos),-vide));
    }
    if(p.x>2.65f&&p.x<4.91f){
        const float x=p.x-3.37f;
        const float fut=titreBoite(float2(x-.13f,y),float2(.13f,.5f));
        const float2 q=float2(x,abs(y));
        const float dos=titreBoite(q-float2(.41f,.232f),float2(.22f,.078f))-.19f;
        const float vide=titreBoite(q-float2(.404f,.207f),float2(.101f,.041f))-.054f;
        d=min(d,max(min(fut,dos),-vide));
    }
    if(p.x>3.5f&&p.x<5.86f){
        const float x=abs(p.x-4.68f);
        const float flanc=titreBoite(float2(x-.316f*p.y-.006f,y),float2(.138f,.5f));
        const float barre=titreBoite(float2(x,p.y-.694f),float2(.233f,.097f));
        d=min(d,min(flanc,barre));
    }
    if(p.x>4.47f){
        const float u=abs(p.x-5.685f)-.36f;
        const float v=abs(p.x-5.88f)-.36f;
        d=min(d,titreBoite(float2(u,y),float2(.135f,.5f)));
        d=min(d,titreBoite(float2(v,p.y-.884f),float2(.33f,.116f)));
    }
    return d;
}
static float3 titreTrip(float2 uv,float4 cadre){
    const float t=cadre.y,aspect=cadre.z;
    const bool debout=aspect<1.f;
    float2 p=(uv-(debout?float2(.5f,.253f):float2(.73f,.485f)))*float2(aspect,1.f);
    if(debout)p*=1.35f/aspect;
    const float2 pointFuite=float2(-.112f,-.06f)+float2(.021f*sin(t*.29f),.018f*cos(t*.27f));
    const float2 e=p-pointFuite;
    const float2 q=float2(.965f*e.x-.262f*e.y,.262f*e.x+.965f*e.y);
    const float3 o=float3(.16f*sin(t*.23f),.04f,.1f);
    const float3 d=normalize(float3(q,.415f));
    float3 fond=titreRails(o,d,t);
    const float3 bleu=float3(.025f,.39f,.98f),feu=float3(1.f,.132f,.028f);
    const float halo=titreTrait(length(e),.34f);
    fond=fond*.46f+bleu*.16f*halo+feu*.18f*titreTrait(length(p-float2(.32f,.06f)),.19f);
    const float2 centre=float2(.009f*sin(t*.48f),-.01f*cos(t*.55f));
    const float2 bille=(p-centre)/.235f;
    const float dist=length(bille);
    const float3 lueur=mix(bleu,feu,smoothstep(-.02f,.15f,p.x));
    fond+=lueur*(.11f*titreTrait(dist-1.f,.19f)+.67f*titreTrait(dist-1.f,.022f));
    if(dist<1.008f){
        const float3 chrome=titreBille(bille,t);
        fond=mix(chrome,fond,smoothstep(.996f,1.004f,dist));
    }
    const float2 f=p-centre+float2(.194f,.132f);
    fond+=bleu*(1.9f*titreTrait(f.y+.065f*f.x,.0018f)*titreTrait(f.x,.18f)+.47f*titreTrait(length(f),.073f));
    fond+=float3(1.f)*3.1f*titreTrait(length(f),.009f);
    const float dVoile=debout?1.f-smoothstep(.355f,.546f,uv.y):smoothstep(.17f,.746f,uv.x);
    const float2 bord=uv*2.f-1.f;
    fond*=1.f-.36f*saturate(dot(bord,bord));
    fond=mix(float3(.002f,.004f,.012f)+bleu*.012f*halo,fond,.052f+.948f*dVoile);
    // Poussières de verre, éclairées tangentiellement.
    float2 grille=p*31.f+float2(t*.28f,t*.16f);
    const float hasard=titreGrain(floor(grille));
    const float2 centreGrain=fract(grille)-float2(.2f+.6f*hasard,.5f+.18f*sin(hasard*31.f));
    fond+=lueur*titreTrait(length(centreGrain),.026f)*smoothstep(.76f,.99f,hasard)*smoothstep(.96f,1.35f,dist)*dVoile;
    float2 l=(uv-(debout?float2(.094f,.452f):float2(.074f,.252f)))*(debout?float2(8.33f,9.5f):float2(14.55f,5.55f));
    const float aa=clamp(.52f*max(abs(dfdx(l.x)),abs(dfdy(l.y))),.002f,.027f);
    if(l.x>-.35f&&l.x<7.18f&&l.y>-.6f&&l.y<1.62f){
        const float u=titreLogo(l);
        const float s=titreLogo(l-float2(.038f,.071f));
        fond+=float3(.018f,.091f,.23f)*exp(-9.f*abs(u));
        if(s<0.f)fond=mix(float3(.004f,.008f,.019f),bleu*.65f,titreTrait(s+.012f,.008f));
        if(u<aa){
            const float dx=titreLogo(l+float2(.003f,0.f))-u,dy=titreLogo(l+float2(0.f,.003f))-u;
            const float3 n=normalize(float3(float2(dx,dy)*smoothstep(-.039f,-.003f,u),.0014f));
            const float z=l.y+.017f*l.x+.024f*sin(l.x*2.7f+t*.32f);
            float3 argent=mix(float3(.51f,.74f,1.f),float3(1.f),saturate(z*2.22f));
            argent=mix(argent,float3(.04f,.12f,.28f),smoothstep(.514f,.559f,z));
            argent+=float3(.56f,.85f,1.f)*smoothstep(.52f,1.13f,z);
            argent+=bleu*.41f*titreTrait(z-.665f,.09f);
            argent+=float3(1.f)*titreTrait(l.x+.52f*l.y-3.59f-3.7f*sin(.38f*t),.136f)*.76f;
            argent=mix(argent,mix(float3(.018f,.069f,.14f),float3(1.8f),saturate(.38f-.73f*n.y-.38f*n.x)),smoothstep(-.041f,-.022f,u));
            argent+=float3(.38f,.76f,1.f)*titreTrait(u+.005f,.003f);
            fond=mix(fond,argent,1.f-smoothstep(-aa,aa,u));
        }
    }
    const float3 ecran=fond/(1.f+.57f*fond);
    return max(0.f,ecran+float3(.003f)*(titreGrain(uv*float2(2160.f,1120.f))-.5f));
}

// presence : 0..1, le panneau de fin d'un voyage arrive en fondu.
fragment half4 pixel(Glyph f [[stage_in]],texture2d<half> image [[texture(0)]],constant float4& spectacle [[buffer(2)]]){
    const float presence=spectacle.x;
#else
constant float presence=1.f;
fragment half4 pixel(Glyph f [[stage_in]],texture2d<half> image [[texture(0)]]){
#endif
    float4 couleur=float4(image.sample(bord,f.uv));
#ifdef RICOCHEY_TRIP
    if(spectacle.w>.5f){
        const float3 fond=titreTrip(f.uv,spectacle);
        const float3 dessus=clamp(couleur.rgb/max(.001f,couleur.a),0.f,1.f);
        return half4(half3(mix(fond,pow(dessus,float3(2.2f)),couleur.a)),1.h);
    }
#endif
    if(couleur.a<=0)return half4(0);
    float3 c=clamp(couleur.rgb/couleur.a,0.f,1.f);
    float3 lin=select(c/12.92,pow((c+.055)/1.055,float3(2.4)),c>.04045);
    return half4(half3(lin*couleur.a),half(couleur.a))*half(presence);
}

kernel void halo(texture2d<half,access::sample> scene [[texture(0)]],
                 texture2d<half,access::write> lumiere [[texture(1)]],uint2 p [[thread_position_in_grid]]){
    const uint2 dimensions=uint2(lumiere.get_width(),lumiere.get_height());
    if(any(p>=dimensions))return;
    const float2 pixel=1.f/float2(dimensions);
    const float2 uv=(float2(p)+.5)*pixel;
    float3 c=0;
    float poids=0;
    for(int y=-2;y<=2;++y)for(int x=-2;x<=2;++x){
        const float2 decalage=float2(x,y);
        const float w=exp(-.34*dot(decalage,decalage));
        const float3 e=float3(scene.sample(bord,uv+decalage*pixel*1.6).rgb);
        const float l=max(e.r,max(e.g,e.b));
        const float contribution=max(0.f,l-.86f)/max(l,.001f);
        c+=e*(contribution*w);poids+=w;
    }
    lumiere.write(half4(half3(c/poids),1),p);
}
struct Reglage {float4 base,onde,bonus;float4 billes[6],cadres[2],sas[4];};
static float hashPixel(float2 p){
    float3 v=fract(float3(p.xyx)*.1031f);
    v+=dot(v,v.yzx+33.33f);
    return fract((v.x+v.y)*v.z);
}
#ifdef RICOCHEY_TRIP
// La même image, que le garde-fou contre les éclairs lit avant qu'elle soit montrée (essai/trip/Garde.metal, avec « etalonner »).
static float3 imageFinie(Glyph f,texture2d<half> scene,texture2d<half> lumiere,constant Reglage& r){
#else
fragment half4 etalonner(Glyph f [[stage_in]],texture2d<half> scene [[texture(0)]],
                        texture2d<half> lumiere [[texture(1)]],
                        constant Reglage& r [[buffer(1)]]){
#endif
    // Le viseur, la bille et le HUD ne servent jamais d'entrée au mirage.
    // La scène HDR change seulement en bordure, avant le compositing du HUD.
    float3 c=float3(scene.sample(bord,f.uv).rgb);
    float3 lueur=float3(lumiere.sample(bord,f.uv).rgb)*.66f;
    const float capsule=saturate(r.base.w);
    const float intensite=saturate(.89f*r.onde.x+.61f*r.onde.y+.98f*capsule);
    float3 particules=0.f;
    if(intensite>.001f){
        const float2 q=f.uv-.5f;
        const float distance=length(q*float2(1.05f,1.f));
        const float exterieur=smoothstep(mix(.300f,.226f,capsule),mix(.590f,.477f,capsule),distance);
        // Les six sphères partagent la réserve : un côté du prisme
        // ne peut pas récupérer la silhouette d'une autre bille.
        float marge=1.f;
        if(exterieur>.001f){
            for(int i=0;i<min(6,int(r.base.z));++i){
                const float4 b=r.billes[i];
                const float distance=length((f.uv-b.xy)*float2(1.15f,1.f));
                marge=min(marge,distance-b.z);
                if(marge<=0.f)break;
            }
            // Le contour de visée garde sa position et ses pixels jusque
            // dans la bande externe. Ne pas protéger toute la vitre.
            if(r.base.w>.001f)for(int i=0;i<2;++i){
                const float4 b=r.cadres[i];
                if(b.z<=0.f)break;
                const float2 d=abs(f.uv-b.xy)-b.zw;
                const float bordure=abs(max(d.x,d.y))-.019f;
                marge=min(marge,bordure);
            }
            if(capsule>.001f)for(int i=0;i<4;++i){
                const float4 b=r.sas[i];
                if(b.z<=0.f)break;
                const float2 d=abs(f.uv-b.xy)-b.zw;
                // Toute l'ouverture et son contour restent lisibles.
                // Cette distance borne aussi les lectures des traînées.
                marge=min(marge,max(d.x,d.y)-.018f);
            }
        }
        const int variante=int(r.onde.w+.5f);
        const bool rougeVision=variante==33;
        const bool bleueVision=variante==34;
        const bool dubVision=variante==35;
        const float retenue=dubVision?.40f:bleueVision?.68f:rougeVision?.78f:1.f;
        const float force=exterieur*smoothstep(0.f,.117f,marge)*intensite*retenue;
        if(force>.001f){
            const float phase=r.onde.z*(dubVision?.34f:bleueVision?.70f:1.f);
            const float2 normale=q/max(.001f,length(q));
            const float2 tangent=float2(-normale.y,normale.x);
            const float signature=saturate(max(r.onde.x,.96f*capsule));
            const float autoroute=saturate(r.onde.y);
            // Motifs distincts : respiration du dôme, plaques en cascade,
            // lentilles jumelles ou courants d'air qui replient les parois.
            const int motif=variante%4;
#if defined(RICOCHEY_QA_TRANSE_TEMOIN)
            const float distorsion=0.f;
#else
            const float distorsion=variante>=8&&variante<32?capsule:0.f;
#endif
            const float densite=13.f+.47f*r.bonus.w;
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
                        pigment=mix(float3(.92f,.075f,.39f),float3(1.f,.67f,.14f),.5f+.5f*sin(x*.31f));
                        break;
                    }
                    case 2:{ // Yeux jumelés : les deux champs s’enroulent sans objets fictifs.
                        const float2 a=q-float2(.19f,-.085f),b=q+float2(.19f,-.085f);
                        const float u=length(a)*37.f-vivant,v=length(b)*35.f-vivant*.83f;
                        motifBas=sin(u)*cos(v);
                        motifHaut=cos(u*2.1f+v*.45f)*sin(v*1.9f);
                        pigment=mix(float3(.59f,.16f,.97f),float3(.12f,.88f,.95f),.5f+.5f*cos(u-v));
                        break;
                    }
                    case 3:{ // Filaments biologiques bleu-vert à double torsade.
                        const float x=17.f*q.x+19.f*q.y+sin(q.y*13.f-vivant)*2.65f;
                        const float y=21.f*q.y-10.f*q.x+sin(q.x*12.f+vivant)*2.25f;
                        motifBas=sin(x)*sin(y);
                        motifHaut=sin(x*2.13f+.45f*y)*cos(y*1.94f);
                        pigment=mix(float3(.046f,.74f,.85f),float3(.61f,.93f,.18f),.5f+.5f*sin(x*.42f-y*.36f));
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
                pli=mix(pli,figure,.82f*capsule);
                torsion=mix(torsion,motifHaut,.75f*capsule);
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
            const float radial=.020f*autoroute+signature*(.052f*r.bonus.x+(.084f+.115f*capsule)*pli);
            const float axial=signature*((.060f+.088f*capsule)*r.bonus.y*torsion)+.015f*autoroute*spirale;
            // Le Conte étire l'écho en biais ; la brume plie et sépare
            // les facettes radialement. Aucun décalage n'atteint les cibles.
            const float biais=variante>=16?1.f:-1.f;
            const float etirement=distorsion*.082f*sin(9.f*q.y+6.f*q.x+phase*.91f);
            float2 delta=(normale*(radial*(1.f+.70f*distorsion)+etirement*biais)+
                          tangent*(axial*(1.f+1.21f*distorsion)-etirement*.71f))*force*(1.f+.42f*capsule);
            // Même en additionnant les trois canaux, on parcourt moins
            // que la distance libre vers n'importe quel disque protégé.
            // .59*(1+.45) < 1/1.15, même pour le masque elliptique des billes.
            const float reserve=max(0.f,marge)*mix(.38f,.59f,max(distorsion,capsule*.81f));
            delta*=min(1.f,reserve/max(.0001f,length(delta)));
            const float spectre=signature*(.018f+.037f*saturate(r.bonus.z)+.037f*distorsion)*force;
            float2 divergence=(normale*.72f+tangent*.28f)*spectre;
            divergence*=min(1.f,(reserve*.45f)/max(.0001f,length(divergence)));
            const float2 uvReplie=f.uv+delta;
            const float3 coeur=float3(scene.sample(bord,uvReplie).rgb);
            const float3 ambre=float3(scene.sample(bord,uvReplie+divergence).rgb);
            const float3 azur=float3(scene.sample(bord,uvReplie-divergence).rgb);
            const float3 front=float3(ambre.r,coeur.g,azur.b);
            const float3 echo=float3(scene.sample(bord,f.uv-delta*mix(.74f,.99f,distorsion)).rgb);
            // Deux images réellement distinctes mais gain convexe : pas
            // d'ajout de blanc violent ni d'inversion brusque de luminosité.
            const float fantome=signature*force*(motif==2?mix(.43f,.55f,capsule):mix(.31f,.41f,capsule));
            c=mix(c,mix(front,echo,fantome),saturate(force*(.83f+.48f*signature+.64f*capsule+.31f*distorsion)));
            if(capsule>.001f){
                // Pigmentation liée au motif (pas un filtre uniforme). Mélange
                // convexe en HDR, aucun clignotement noir/blanc ni gain global.
                const float cretes=smoothstep(.15f,.82f,figure);
                const float creux=smoothstep(.19f,.81f,-figure);
                const float niveau=clamp(dot(c,float3(.2126f,.7152f,.0722f)),.07f,.80f);
                const float3 prisme=pigment*(.31f+.91f*niveau);
                c=mix(c*(1.f-.19f*force*capsule*creux),prisme,.77f*force*capsule*cretes);
            }
            const float3 haloCourt=float3(lumiere.sample(bord,uvReplie-divergence).rgb);
            const float3 haloLong=float3(lumiere.sample(bord,uvReplie+divergence).rgb);
            lueur=mix(lueur,float3(haloLong.r,(haloLong.g+haloCourt.g)*.5f,haloCourt.b)*.71f,.81f*force);
            const float2 g=f.uv*float2(63.f,39.f);
            const float2 cellule=floor(g);
            const float h=hashPixel(cellule);
            const float2 proche=fract(g)-.5f-.23f*float2(sin(phase*1.9f+h*62.f),cos(phase*1.4f+h*42.f));
            const float noyau=(1.f-smoothstep(.040f,.19f,length(proche)))*smoothstep(.75f,.96f,h);
            const float couronne=smoothstep(.12f,.19f,length(proche))*(1.f-smoothstep(.19f,.28f,length(proche)))*smoothstep(.92f,.996f,h);
            const float3 teinte=.61f+.39f*cos(float3(0,2.094f,4.189f)+phase*.9f+h*6.283f);
            const float interference=.54f+.46f*sin(phase*.89f+distance*38.f+q.x*q.y*16.f);
            const float3 ondeContinue=.68f+.32f*cos(float3(0,2.094f,4.189f)+distance*18.f+phase*.9f);
            particules=(1.f-.83f*capsule)*(teinte*force*(.62f*noyau+.24f*couronne)+
                       .105f*ondeContinue*force*interference);
        }
    }
    c+=lueur+particules;
    c*=exp2(r.base.x);
    const float l=dot(c,float3(.2126,.7152,.0722));
    c=max(float3(l)+(c-l)*1.16f,0.f);
    const float3 film=(c*(2.51*c+.03))/(c*(2.43*c+.59)+.14);
    const float vignette=1.f-r.base.y*clamp(dot(f.uv-.5,f.uv-.5)*2,0.f,1.f);
    const float3 final=(film-.18)*1.20+.18;
#ifdef RICOCHEY_TRIP
    return clamp(final*vignette,0.f,1.f);
#else
    return half4(half3(clamp(final*vignette,0.f,1.f)),1);
#endif
}

// Verre de navigation, jamais appliqué au tunnel en vol. Lit la scène
// HDR déjà disponible sans copie ni nouvelle texture plein écran.
fragment half4 verrePanneau(Glyph f [[stage_in]],texture2d<half> scene [[texture(0)]],
                            constant float4& cadre [[buffer(0)]],
                            constant float4& mesure [[buffer(1)]]
#ifdef RICOCHEY_TRIP
                            ,constant float& presence [[buffer(2)]]
#endif
                            ){
    const float2 taille=mesure.xy, px=cadre.zw/taille; // un pixel de l'écran
    const float2 p=(f.uv-.5f)*taille;
    const float2 d=abs(p)-(taille*.5f-mesure.z);
    const float sd=length(max(d,0.f))+min(max(d.x,d.y),0.f)-mesure.z;
    const float masque=1.f-smoothstep(-1.25f,0.f,sd);
    if(masque<=0.f)return half4(0.f);
    const float epaule=smoothstep(-18.f,-1.f,sd);
    // Normale du bord arrondi, y compris au raccord des coins. Le verre
    // réfracte le décor sans décaler le texte, composé ensuite par le HUD.
    const float2 cote=max(d,0.f);
    const float2 axe=d.x>d.y?float2(1.f,0.f):float2(0.f,1.f);
    const float2 direction=sign(p)*(length(cote)>.001f?cote/max(.001f,length(cote)):axe);
    const float2 uv=cadre.xy+f.uv*cadre.zw-direction*epaule*px*6.f;
    // Diffusion en neuf points, poids séparables [1 2 1] / 4.
    const float rayon=clamp(mesure.z*.24f,3.f,10.f);
    const float2 dx=float2(rayon*px.x,0.f),dy=float2(0.f,rayon*px.y);
    float3 c=float3(scene.sample(bord,uv).rgb)*.25f;
    c+=(float3(scene.sample(bord,uv-dx).rgb)+float3(scene.sample(bord,uv+dx).rgb)+
        float3(scene.sample(bord,uv-dy).rgb)+float3(scene.sample(bord,uv+dy).rgb))*.125f;
    c+=(float3(scene.sample(bord,uv-dx-dy).rgb)+float3(scene.sample(bord,uv+dx-dy).rgb)+
        float3(scene.sample(bord,uv-dx+dy).rgb)+float3(scene.sample(bord,uv+dx+dy).rgb))*.0625f;
    c*=exp2(mesure.w);
    c=(c*(2.51f*c+.03f))/(c*(2.43f*c+.59f)+.14f);
    const float l=dot(c,float3(.2126f,.7152f,.0722f));
    c=mix(c,float3(l),.38f)*.38f+float3(.025f,.045f,.058f);
    return half4(half3(c*masque),half(masque))*half(presence);
}

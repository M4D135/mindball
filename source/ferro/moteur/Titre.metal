// Le titre est rendu à la résolution de l'écran. Le couloir se prolonge
// dans le chrome par le même calcul d'intersection que le rayon primaire.
static float titreGrain(float2 p){
    float3 q=fract(p.xyx*float3(.1031f,.1030f,.0973f));
    q+=dot(q,q.yzx+33.33f);
    return fract((q.x+q.y)*q.z);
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

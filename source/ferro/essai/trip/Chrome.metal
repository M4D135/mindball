// Studio commun au titre, à la bille en jeu et à la vitre. Couleurs linéaires HDR.
#include <metal_stdlib>
using namespace metal;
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
    miroir+=float3(.61f,.78f,1.f)*smoothstep(.68f,.738f,-ray.y)*(1.f-smoothstep(.89f,.95f,-ray.y))*.87f;
    miroir+=float3(.75f,.89f,1.f)*(smoothstep(.97f,.983f,k)*4.5f+pow(k,14.f)*.73f);
    miroir+=float3(1.f,.12f,.032f)*(pow(a,48.f)*3.f+.14f*pow(a,5.f));
    miroir+=float3(.06f,.5f,1.f)*(pow(b,25.f)*2.3f+.12f*pow(b,3.f));
    miroir+=float3(.024f,.038f,.064f)*horizon;
    const float rebord=pow(saturate(1.f+n.z),5.5f);
    miroir+=mix(float3(.12f,.94f,1.8f),float3(2.f,.31f,.056f),smoothstep(-.3f,.6f,n.x))*rebord*2.7f;
    return miroir;
}

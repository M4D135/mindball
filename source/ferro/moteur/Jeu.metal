#include <metal_stdlib>
using namespace metal;
struct Passage {float4 cadre,rotation;};
struct Pose {float4 centre,taille,angles,teinte,matiere;Passage ouvertures[2];};
struct Camera {float4 projection,monde,ambiance,neon;};
struct Sommet {float4 point,normale;};
struct Sortie {float4 clip [[position]];float3 monde,normal;};
static float3 tourner(float3 p,float3 a) {
    float3 c=cos(a),s=sin(a);
    p=float3(p.x,c.x*p.y-s.x*p.z,s.x*p.y+c.x*p.z);
    p=float3(c.y*p.x+s.y*p.z,p.y,-s.y*p.x+c.y*p.z);
    return float3(c.z*p.x-s.z*p.y,s.z*p.x+c.z*p.y,p.z);
}
vertex Sortie tunnel(uint n [[vertex_id]],constant Sommet* v [[buffer(0)]],constant Pose& p [[buffer(1)]],constant Camera& c [[buffer(2)]]) {
    const float3 a=p.angles.xyz*(M_PI_F/180.f);
    float3 q=p.centre.xyz+tourner(v[n].point.xyz*p.taille.xyz,a);
    float3 norm=normalize(tourner(v[n].normale.xyz/max(p.taille.xyz,float3(.01)),a));
    float z=q.z-c.monde.z+c.projection.z;
    float aspect=c.projection.x/max(c.projection.y,1.f);
    float x=q.x*c.projection.z/max(c.monde.y*aspect,1.f);
    float y=-q.y*c.projection.z/max(c.monde.y,1.f);
    return {float4(x,y,(z-2.f)*(12000.f/11998.f),z),q,norm};
}
static float bordTrou(float2 u,float a){
    if(a==1)return length(u)-1;
    if(a==3)return abs(u.x)+abs(u.y)-1;
    if(a==2)return max(abs(u.y)-1,abs(u.x)-(u.y+1)*.5);
    return max(abs(u.x),abs(u.y))-1;
}
fragment half4 surface(Sortie v [[stage_in]],constant Pose& p [[buffer(1)]],constant Camera& c [[buffer(2)]],
    texture2d<float> couleur [[texture(0)]],texture2d<float> relief [[texture(1)]]) {
    constexpr sampler repeatTex(address::repeat,min_filter::linear,mag_filter::linear,mip_filter::linear,max_anisotropy(4));
    int mat=int(p.centre.w);
    float anneau=0;
    if(mat==2) for(int i=0;i<2;++i){
        Passage h=p.ouvertures[i];if(h.rotation.w==0)continue;
        float2 k=v.monde.xy-h.cadre.xy;
        float2 u=float2(dot(k,float2(h.rotation.x,h.rotation.y)),dot(k,float2(-h.rotation.y,h.rotation.x)))/max(h.cadre.zw,float2(1.f));
        float d=bordTrou(u,h.rotation.z);
        if(d<0)discard_fragment();
        anneau=max(anneau,exp(-max(0.f,d)*18));
    }
    const float3 n=normalize(v.normal);
    const float vueZ=max(0.f,v.monde.z-c.monde.z);
    float3 teinte=p.teinte.rgb;
    if(mat<=2){
        float3 uDir=abs(n.x)>.7?float3(0,0,1):float3(1,0,0);
        float3 vDir=abs(n.y)>.7?float3(0,0,1):float3(0,1,0);
        float3 point=v.monde;point.z-=p.taille.w; // coordonnée de la tranche, jamais liée à la caméra
        float2 uv=float2(dot(point,uDir),dot(point,vDir))*max(.4f,p.matiere.x)/330;
        float3 nm=relief.sample(repeatTex,uv).rgb*2-1;
        float3 N=normalize(n+nm.x*uDir*.52+nm.y*vDir*.52);
        float3 base=couleur.sample(repeatTex,uv).rgb;
        base*=mix(float3(.78),max(p.teinte.rgb,.1f),.45);
        float2 coin=max(c.monde.xy-abs(v.monde.xy),0.f);
        float rails=exp(-max(coin.x,coin.y)/65.f);
        float eclairage=.32+.42*abs(dot(N,normalize(float3(-.25,-.6,-.75))));
        float3 versOeil=normalize(float3(-v.monde.xy,c.monde.z-c.projection.z-v.monde.z));
        float3 reflet=reflect(-versOeil,N);
        float metal=clamp(p.matiere.z,0.f,1.f);
        float spec=pow(max(0.f,dot(reflet,normalize(float3(.15,.55,-.82)))),18.f/max(.55f,p.matiere.y));
        teinte=base*eclairage*(.9+.08*c.ambiance.y) + spec*mix(float3(.12),c.neon.rgb,.5)*(.35+metal*.65);
        teinte+=c.neon.rgb*(.18*rails + .04*p.matiere.w);
        if(mat==2)teinte=mix(teinte,normalize(c.neon.rgb+.14)*.94,anneau*.86);
        if(mat==1&&n.y<-.5){
            float cases=fmod(floor(point.x/115.f)+floor(point.z/115.f)+10000.f,2.f);
            int motif=int(p.ouvertures[0].rotation.w);
            if(motif==1||motif==2)teinte*=mix(.62,1.05,cases);
            if(motif==3)teinte=mix(teinte,c.neon.rgb,cases*.18);
        }
    } else if(mat==4){
        const float3 vue=normalize(float3(v.monde.xy,v.monde.z-c.monde.z+c.projection.z));
        const float3 r=reflect(vue,n);
        float plafond=smoothstep(.22,.85,abs(r.y));
        float lampe=pow(max(0.f,dot(r,normalize(float3(-.26,-.32,-1.f)))),16.f);
        teinte=mix(float3(.055,.075,.12),float3(.62,.69,.79),plafond)
              +c.neon.rgb*(.15+.28*pow(1-abs(dot(vue,n)),2.f))+lampe*.72;
    } else if(mat==9||mat==5) {
        teinte=mix(p.teinte.rgb,float3(.96,.97,1),mat==9?.27:.16);
    } else {
        teinte*=.42+.58*abs(dot(n,normalize(float3(-.5,-.7,-.6))));
    }
    const float brume=exp(-vueZ*(c.ambiance.x>.5?.0018:.00021));
    const float3 final=mix(float3(.013,.016,.034),clamp(teinte,0.f,1.f),brume);
    return half4(half3(final*p.teinte.a),half(p.teinte.a));
}

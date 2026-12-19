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
fragment half4 pixel(Glyph f [[stage_in]],texture2d<half> image [[texture(0)]]){
    float4 couleur=float4(image.sample(bord,f.uv));
    if(couleur.a<=0)return half4(0);
    float3 c=clamp(couleur.rgb/couleur.a,0.f,1.f);
    float3 lin=select(c/12.92,pow((c+.055)/1.055,float3(2.4)),c>.04045);
    return half4(half3(lin*couleur.a),half(couleur.a));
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
struct Reglage {float4 base,onde,bille,bonus;};
static float hashPixel(float2 p){
    float3 v=fract(float3(p.xyx)*.1031f);
    v+=dot(v,v.yzx+33.33f);
    return fract((v.x+v.y)*v.z);
}
fragment half4 etalonner(Glyph f [[stage_in]],texture2d<half> scene [[texture(0)]],
                        texture2d<half> lumiere [[texture(1)]],
                        constant Reglage& r [[buffer(1)]]){
    // L'image de jeu, la projection et les collisions restent exactes.
    // On déforme uniquement la couche optique au-dessus, avant le HUD.
    float3 c=float3(scene.sample(bord,f.uv).rgb);
    float3 lueur=float3(lumiere.sample(bord,f.uv).rgb)*.66f;
    const float intensite=saturate(.9f*r.onde.x+.76f*r.onde.y);
    float3 particules=0.f;
    if(intensite>.001f){
        const float2 q=f.uv-.5f;
        const float distance=length(q*float2(1.12f,1.f));
        const float exterieur=smoothstep(.31f,.64f,distance);
        const float autourBille=smoothstep(.055f,.165f,length((f.uv-r.bille.xy)*float2(1.2f,1.f)));
        const float force=exterieur*autourBille*intensite;
        if(force>.001f){
            const float phase=r.onde.z;
            const float2 tangent=float2(-q.y,q.x);
            const float radial=.021f+.020f*r.bonus.x*r.onde.x;
            const float torsion=.022f+.019f*r.bonus.y*r.onde.x;
            const float densite=23.f+r.bonus.w*.40f*r.onde.x;
            const float2 delta=(q*radial+tangent*torsion*sin(distance*densite-phase*1.7f))*force;
            const float3 court=float3(lumiere.sample(bord,f.uv-delta).rgb);
            const float3 longu=float3(lumiere.sample(bord,f.uv+delta).rgb);
            lueur=mix(lueur,float3(longu.r,lueur.g/.66f,court.b)*.78f,(.66f+.18f*r.bonus.z*r.onde.x)*force);
            const float2 g=f.uv*float2(63.f,39.f);
            const float2 cellule=floor(g);
            const float h=hashPixel(cellule);
            const float2 proche=fract(g)-.5f-.23f*float2(sin(phase*1.9f+h*62.f),cos(phase*1.4f+h*42.f));
            const float noyau=(1.f-smoothstep(.040f,.19f,length(proche)))*smoothstep(.75f,.96f,h);
            const float couronne=smoothstep(.12f,.19f,length(proche))*(1.f-smoothstep(.19f,.28f,length(proche)))*smoothstep(.92f,.996f,h);
            const float3 teinte=.61f+.39f*cos(float3(0,2.094f,4.189f)+phase*.9f+h*6.283f);
            const float interference=.54f+.46f*sin(phase*.89f+distance*38.f+q.x*q.y*16.f);
            particules=teinte*force*(.62f*noyau+.24f*couronne+.16f*interference);
        }
    }
    c+=lueur+particules;
    c*=exp2(r.base.x);
    const float l=dot(c,float3(.2126,.7152,.0722));
    c=max(float3(l)+(c-l)*1.16f,0.f);
    const float3 film=(c*(2.51*c+.03))/(c*(2.43*c+.59)+.14);
    const float vignette=1.f-r.base.y*clamp(dot(f.uv-.5,f.uv-.5)*2,0.f,1.f);
    const float3 final=(film-.18)*1.20+.18;
    return half4(half3(clamp(final*vignette,0.f,1.f)),1);
}

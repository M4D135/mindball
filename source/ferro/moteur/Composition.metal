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
    // Le viseur, la bille et le HUD ne servent jamais d'entrée au mirage.
    // La scène HDR change seulement en bordure, avant le compositing du HUD.
    float3 c=float3(scene.sample(bord,f.uv).rgb);
    float3 lueur=float3(lumiere.sample(bord,f.uv).rgb)*.66f;
    const float intensite=saturate(.89f*r.onde.x+.61f*r.onde.y);
    float3 particules=0.f;
    if(intensite>.001f){
        const float2 q=f.uv-.5f;
        const float distance=length(q*float2(1.05f,1.f));
        const float exterieur=smoothstep(.300f,.590f,distance);
        const float distanceBille=length((f.uv-r.bille.xy)*float2(1.15f,1.f));
        const float autourBille=smoothstep(.075f,.192f,distanceBille);
        const float force=exterieur*autourBille*intensite;
        if(force>.001f){
            const float phase=r.onde.z;
            const float2 normale=q/max(.001f,length(q));
            const float2 tangent=float2(-normale.y,normale.x);
            const float signature=saturate(r.onde.x);
            const float autoroute=saturate(r.onde.y);
            // Motifs distincts : respiration du dôme, plaques en cascade,
            // lentilles jumelles ou courants d'air qui replient les parois.
            const int motif=int(r.onde.w+.5f);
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
            const float radial=.020f*autoroute+signature*(.052f*r.bonus.x+.084f*pli);
            const float axial=signature*(.060f*r.bonus.y*torsion)+.015f*autoroute*spirale;
            float2 delta=(normale*radial+tangent*axial)*force;
            // Une frange doit rester une frange, pas rééchantillonner la
            // bille ou la copie du joueur éloignée dans le tunnel.
            const float reserve=max(0.f,distanceBille-.075f)*.38f;
            delta*=min(1.f,reserve/max(.0001f,length(delta)));
            const float spectre=signature*(.018f+.037f*saturate(r.bonus.z))*force;
            float2 divergence=(normale*.72f+tangent*.28f)*spectre;
            divergence*=min(1.f,(reserve*.45f)/max(.0001f,length(divergence)));
            const float2 uvReplie=f.uv+delta;
            const float3 coeur=float3(scene.sample(bord,uvReplie).rgb);
            const float3 ambre=float3(scene.sample(bord,uvReplie+divergence).rgb);
            const float3 azur=float3(scene.sample(bord,uvReplie-divergence).rgb);
            const float3 front=float3(ambre.r,coeur.g,azur.b);
            const float3 echo=float3(scene.sample(bord,f.uv-delta*.74f).rgb);
            // Deux images réellement distinctes mais gain convexe : pas
            // d'ajout de blanc violent ni d'inversion brusque de luminosité.
            const float fantome=signature*force*(motif==2?.43f:.31f);
            c=mix(c,mix(front,echo,fantome),saturate(force*(.83f+.48f*signature)));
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
            particules=teinte*force*(.62f*noyau+.24f*couronne)+.105f*ondeContinue*force*interference;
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

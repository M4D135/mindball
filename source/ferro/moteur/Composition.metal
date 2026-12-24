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
// presence : 0..1, le panneau de fin d'un voyage arrive en fondu.
fragment half4 pixel(Glyph f [[stage_in]],texture2d<half> image [[texture(0)]],constant float& presence [[buffer(2)]]){
#else
constant float presence=1.f;
fragment half4 pixel(Glyph f [[stage_in]],texture2d<half> image [[texture(0)]]){
#endif
    float4 couleur=float4(image.sample(bord,f.uv));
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

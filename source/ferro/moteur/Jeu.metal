#include <metal_stdlib>
using namespace metal;
struct Passage {float4 cadre,rotation;};
struct Pose {float4 centre,taille,angles,teinte,matiere;Passage ouvertures[2];};
struct Camera {float4 projection,monde,ambiance,neon,oeil;};
struct Lumiere {float4 position,teinte;};
struct Reflet {float4 tint[2],mat[2],neon[2],sections,raquette,glow,atmosphere,arcade,chroma,optique,onde,ondeBis,rythme;};
struct ContactsSol {float4 empreintes[12],parametres[12],compteur,appuis,poidsAppuis;};
struct Sommet {float4 point,normale;};
struct SommetPorte {float4 point,normale,tangente;};
struct Sortie {float4 clip [[position]];float3 monde,normal;float2 uvPorte;float4 tangentePorte;};
static float3 tourner(float3 p,float3 a) {
    float3 c=cos(a),s=sin(a);
    p=float3(p.x,c.x*p.y-s.x*p.z,s.x*p.y+c.x*p.z);
    p=float3(c.y*p.x+s.y*p.z,p.y,-s.y*p.x+c.y*p.z);
    return float3(c.z*p.x-s.z*p.y,s.z*p.x+c.z*p.y,p.z);
}
// Déformation du maillage, pas un décalage d'UV. Les bords fixés
// à la coque et les raccords restent à zéro, même en miroir.
static float deriveeDouce(float t){return t>0.f&&t<1.f?6.f*t*(1.f-t):0.f;}
// x = recul, y/z = dérivées travers / profondeur. Pas de branche
// coûteuse pour les sommets en dehors de la bande active.
static float3 profilParoi(float3 q,float3 axe,float2 st,float transversal,float longueur,float4 onde,float tempo){
    if(onde.w<=0.f)return float3(0);
    const float age=clamp(onde.w-.001f,0.f,1.f);
    const float3 delta=q-onde.xyz;
    const float dist=length(delta);
    const float r=dist-2030.f*age;
    const float t=(abs(r)-96.f)/306.f;
    const float b=(.5f-abs(st.x))*transversal/46.f;
    const float j=(.5f-abs(st.y))*longueur/52.f;
    if(t>=1.f||b<=0.f||j<=0.f||age<=0.f||age>=1.f)return float3(0);
    const float w=smoothstep(0.f,1.f,b),u=smoothstep(0.f,1.f,j);
    const float amplitude=68.f*tempo*smoothstep(0.f,.065f,age)*(1.f-smoothstep(.56f,1.f,age));
    const float phase=r*.0175f;
    const float ondeLocale=.52f+.48f*cos(phase);
    const float enveloppe=1.f-smoothstep(0.f,1.f,t);
    const float d=amplitude*w*u*enveloppe*ondeLocale;
    const float dr=amplitude*w*u*(-deriveeDouce(t)*sign(r)/306.f*ondeLocale-enveloppe*.48f*.0175f*sin(phase));
    const float du=dr*dot(delta,axe)/max(dist,1.f)-sign(st.x)*amplitude*deriveeDouce(b)/46.f*u*enveloppe*ondeLocale;
    const float dz=dr*delta.z/max(dist,1.f)-sign(st.y)*amplitude*w*deriveeDouce(j)/52.f*enveloppe*ondeLocale;
    return float3(d,du,dz);
}
static float battement(float4 rythme) {
    return saturate(rythme.z)*(.5f+.5f*cos(2.f*M_PI_F*rythme.x));
}
static void reliefParoi(thread float3& q,thread float3& n,float2 st,int face,
                        constant Pose& p,constant float4* ondes,constant float4& rythme){
    const bool cote=abs(face)==1;
    const float s=face<0?-1.f:1.f;
    const float transversal=cote?p.taille.y:p.taille.x;
    const float3 axe=cote?float3(0,1,0):float3(1,0,0);
    n=cote?float3(-s,0,0):float3(0,-s,0);
    q=p.centre.xyz+n*.5f*(cote?p.taille.x:p.taille.y)+
        axe*(st.x*transversal)+float3(0,0,st.y*p.taille.z);
    const float tempo=1.f-.18f*saturate(rythme.z)+.18f*battement(rythme);
    const float3 a=profilParoi(q,axe,st,transversal,p.taille.z,ondes[0],tempo);
    const float3 b=profilParoi(q,axe,st,transversal,p.taille.z,ondes[1],tempo);
    // Deux crêtes peuvent se croiser sans arracher la paroi ni dépasser 68 cm.
    const float d=a.x+b.x-a.x*b.x/68.f;
    const float2 pente=a.yz*(1.f-b.x/68.f)+b.yz*(1.f-a.x/68.f);
    q-=n*d;
    n=normalize(n+axe*pente.x+float3(0,0,pente.y));
}
vertex Sortie tunnel(uint n [[vertex_id]],constant Sommet* v [[buffer(0)]],constant Pose& p [[buffer(1)]],constant Camera& c [[buffer(2)]],constant float4& plan [[buffer(3)]],constant float4* ondes [[buffer(4)]],constant float4& rythme [[buffer(5)]]) {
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
    const int face=int(p.ouvertures[1].rotation.w);
    if(int(p.centre.w)==0&&face!=0)reliefParoi(q,norm,point.xy,face,p,ondes,rythme);
    if(int(p.centre.w)==14&&rythme.z>.001f){
        // Flexion du haut du feuillage derrière le vitrage : les bacs et
        // le tronc à la base ne bougent pas sous le battement.
        const float haut=smoothstep(.04f,.79f,.5f-point.y);
        const float souffle=sin(2.f*M_PI_F*rythme.y+q.z*.005f);
        q.z+=haut*rythme.z*5.f*souffle;
        q.x+=haut*2.7f*battement(rythme)*sign(q.x);
    }
    float z=q.z-c.oeil.z;
    float aspect=c.projection.x/max(c.projection.y,1.f);
    float x=(q.x-c.oeil.x)*c.projection.z/max(c.monde.y*aspect,1.f);
    float vueY=(plan.x>.5?2*plan.y-q.y:q.y)-c.oeil.y;
    float y=-vueY*c.projection.z/max(c.monde.y,1.f);
    return {float4(x,y,(z-2.f)*(12000.f/11998.f),z),q,norm,{point.w,normale.w},tangente};
}
static float distanceDecoupe(float2 p,constant Passage& h){
    const float2 q=p-h.cadre.xy;
    const float2 d=float2(dot(q,h.rotation.xy),dot(q,float2(-h.rotation.y,h.rotation.x)));
    const float2 r=max(h.cadre.zw,1.f);
    if(h.rotation.z==1.f)return (length(d/r)-1.f)*min(r.x,r.y);
    if(h.rotation.z==2.f)return max(d.y-r.y,abs(d.x)-r.x*.5f*(1.f+d.y/r.y));
    if(h.rotation.z==3.f)return (dot(abs(d),1.f/r)-1.f)*min(r.x,r.y);
    return max(abs(d.x)-r.x,abs(d.y)-r.y);
}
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
fragment half4 surface(Sortie v [[stage_in]],constant Pose& p [[buffer(1)]],constant Camera& c [[buffer(2)]],
    constant Reflet& environnement [[buffer(3)]],constant Lumiere& impact [[buffer(4)]],constant float4& plan [[buffer(5)]],constant ContactsSol& contacts [[buffer(6)]],
    texture2d<float> couleur [[texture(0)]],texture2d<float> relief [[texture(1)]],texture2d<float> orme [[texture(2)]],
    texture2d<float> couleurA [[texture(3)]],texture2d<float> couleurB [[texture(4)]],texture2d<float> hdr [[texture(5)]],texture2d<float> miroirSol [[texture(6)]]) {
    constexpr sampler repeatTex(address::repeat,min_filter::linear,mag_filter::linear,mip_filter::linear,max_anisotropy(4));
    int mat=int(p.centre.w);
    if(plan.x>.5&&v.monde.y>plan.y+.015f)discard_fragment();
    const float3 n=normalize(v.normal);
    const float vueZ=max(0.f,v.monde.z-c.monde.z);
    const int ici=tranche(environnement,v.monde.z);
    const float3 neon=environnement.neon[ici].rgb;
    const float4 arcade=environnement.arcade;
    const float intensite=min(1.f,.85f*arcade.x+.65f*arcade.y);
    const float phase=c.projection.w*.85f;
    float3 teinte=p.teinte.rgb;
    if(mat==1){
        // AddFloorInstances d’Unreal : six colonnes et rangées de 220 cm,
        // avec bandes pour les thèmes sans damier. Calcul à position fixe.
        int colonne=clamp(int(floor((v.monde.x+c.monde.x)/(c.monde.x*2.f)*6.f)),0,5);
        int rangee=max(0,int(floor((v.monde.z-p.taille.w)/220.f)));
        bool clair=p.ouvertures[0].rotation.w>.5?(colonne+rangee)%2==0:colonne%3==1;
        const float3 sol=clair?float3(.12,.13,.06)+p.teinte.rgb*float3(.42,.42,.20):
            float3(.055,.062,.085)+p.teinte.rgb*float3(.20,.20,.24);
        const float2 grille=float2((v.monde.x+c.monde.x)/(2*c.monde.x)*6.f,(v.monde.z-p.taille.w)/220.f);
        const float2 cellule=abs(fract(grille)-.5);
        const float distanceJoint=max(cellule.x,cellule.y);
        const float couture=smoothstep(.485-fwidth(distanceJoint),.5,distanceJoint);
        const float stries=sin(v.monde.x*.16+v.monde.z*.007)*sin(v.monde.z*.19);
        const float rugosite=clamp((clair?.20:.14)+.022*stries+.20*couture,.08,.5);
        const float metal=clair?.58:.74;
        const float3 vue=normalize(v.monde-c.oeil.xyz);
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
            ref=mix(ref,miroir,masque*.82);
        }
        float abris=1;
        for(int i=0;i<int(contacts.compteur.x);++i){
            float4 e=contacts.empreintes[i];
            float2 u=(v.monde.xz-e.xy)/e.zw;
            float imitation=exp(-dot(u,u)*1.9f);
            abris*=1.f-contacts.parametres[i].x*imitation;
        }
        teinte=sol*(.54+.016*stries-.16*couture)*abris+ref*(F0+(1-F0)*F)*.84*mix(.76,1.f,abris);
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
        float onde=0.f, crete=0.f;
        if(mat==0&&c.ambiance.w<.5f){
            for(int index=0;index<2;++index){
            const float4 front=index==0?environnement.onde:environnement.ondeBis;
            if(front.w<=0.f)continue;
            const float age=clamp(front.w-.001f,0.f,1.f);
            const float dist=length(v.monde-front.xyz);
            const float delta=dist-2030.f*age;
            const float enveloppe=(1.f-smoothstep(105.f,380.f,abs(delta)))*
                smoothstep(0.f,.055f,age)*(1.f-smoothstep(.57f,1.f,age));
            onde+=sin(delta*.024f)*enveloppe;
            crete+=.5f*enveloppe*(1.f+sin(delta*.024f+.52f));
            const float signature=.75f+.43f*clamp(environnement.optique.y,0.f,1.3f);
            uv+=float2(.27f,.071f)*sin(delta*.024f)*enveloppe*signature;
            }
            onde=clamp(onde,-1.f,1.f);crete=saturate(crete);
        }
        float2 xy=relief.sample(repeatTex,uv).rg*2-1;
        xy*=mat==0?1.18f:1.f;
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
        const float rugosite=clamp(masque.g*(mat==0?.68f:p.matiere.y*mix(1.f,.42f,poidsMetal)),.065f,1.f);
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
        const float3 local=rail+environnement.glow.rgb*.20f*pad;
        teinte=(base*(1-metal)*diffuse+local*mix(.38f+base,float3(1.f),metal))*masque.r;
        teinte+=base*(ambient*.82f+masque.a*p.matiere.w)*mix(.55f,1.f,masque.r);
        const float3 ciel=neons(hdr,reflect(-versOeil,N),rugosite*7.f);
        teinte+=F*(.22+.77*spec)*(.72+.13*c.ambiance.y);
        const float bandeAO=1.f-.28f*exp(-min(coin.x,coin.y)/26.f);
        float appui=1.f;
        if(mat==0&&contacts.appuis.w>0){
            const float3 d=abs(contacts.appuis.xyz-v.monde.z)/92.f;
            const float3 ombre=select(float3(0),contacts.poidsAppuis.xyz/(1.f+d*d),float3(0,1,2)<contacts.appuis.w);
            appui=1.f-.36f*max(ombre.x,max(ombre.y,ombre.z));
        }
        teinte=(teinte+F*ciel*.30f)*bandeAO*appui;
        if(mat==0)teinte+=mix(neon,environnement.chroma.rgb,.30f*arcade.x)*crete*.52f;
        if(manche){
            const float a=clamp(v.monde.z-p.centre.z,0.f,p.angles.w);
            const float distanceBord=min(a,p.angles.w-a);
            // Un seul profil intégré : léger retour brillant du matériau
            // sur la lèvre, puis pénombre au fond. Pas de néon ni d'objet
            // ajouté dans l'ouverture, et pas de déplacement des sommets.
            const float penombre=smoothstep(4.f,180.f,distanceBord);
            const float bord=1.f-smoothstep(1.f,14.f,distanceBord);
            const float lustre=bord*(.07f+.37f*(1-rugosite));
            teinte=teinte*(1.f-.42f*penombre)+lustre*F*(.72f*ciel+.35f*neon);
        }
        if(mat==2){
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
        const float3 vue=normalize(v.monde-c.oeil.xyz);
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
    } else if(mat==10||mat==11||mat==12){
        teinte=p.teinte.rgb;
    } else if(mat==9||mat==5) {
        teinte=mix(p.teinte.rgb,float3(.96,.97,1),mat==9?.27:.16);
        if(mat==9)teinte*=1.f+.14f*battement(environnement.rythme);
        if(mat==9&&environnement.sections.w>.001f){
            const float amplitude=environnement.sections.w;
            const float distance=abs(v.monde.z-environnement.sections.z);
            const float onde=310.f*(1.f-sqrt(amplitude));
            const float remanence=(1.f-smoothstep(36.f,160.f,abs(distance-onde)))*amplitude;
            teinte+=neon*(.43f*remanence);
        }
    } else {
        teinte*=.42+.58*abs(dot(n,normalize(float3(-.5,-.7,-.6))));
    }
    if(impact.position.w>.0001f&&mat<10){
        const float3 delta=impact.position.xyz-v.monde;
        const float d=length(delta);
        const float atteinte=max(0.f,1.f-d/1500.f);
        const float inclinaison=.18+.82*abs(dot(n,delta/max(d,1.f)));
        const float attenuation=1.f+dot(delta,delta)/90000.f;
        teinte+=impact.teinte.rgb*(impact.position.w*1.35f*atteinte*atteinte*inclinaison/attenuation);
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
    const float3 final=mix(air,max(teinte,0.f),brume);
    return half4(half3(final*p.teinte.a),half(p.teinte.a));
}
fragment half4 profondeurObstacle(Sortie v [[stage_in]],constant float4& plan [[buffer(5)]]){
    if(plan.x>.5f&&v.monde.y>plan.y+.015f)discard_fragment();
    return half4(0);
}

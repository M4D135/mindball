// Adaptateur Direct3D de la scène FERRO ; ne réinterprète ni caméra ni collision.
struct Ouverture {float4 cadre,rotation;};
cbuffer Objet : register(b0) {
    float4 centre, taille, angles, teinte, matiere;
    Ouverture ouvertures[2];
};
cbuffer Vue : register(b1) {float4 projection, monde, ambiance, neon, oeil;};
cbuffer Lumiere : register(b2) {
    float4 tons[2], mats[2], neons[2], sections, raquette, glow, atmosphere, arcade, chroma, optique, onde;
};
cbuffer Geometrie : register(b3) {float4 centreMaillage, tailleMaillage, commandeRelief;};
cbuffer EmpreintesSol : register(b4) {float4 empreintes[12], parametres[12], compteur, appuis, poidsAppuis;};
Texture2D couleur : register(t0);
Texture2D relief : register(t1);
Texture2D environnement : register(t2);
SamplerState repete : register(s0);
SamplerState equirect : register(s1);
struct Entree {float4 positionLocale : POSITION; float4 normale : NORMAL;};
struct Sortie {float4 clip : SV_Position; float3 position : TEXCOORD0; float3 normale : TEXCOORD1; float2 uv : TEXCOORD2;};
float3 tourner(float3 p,float3 a) {
    float3 c=cos(a), s=sin(a);
    p=float3(p.x,c.x*p.y-s.x*p.z,s.x*p.y+c.x*p.z);
    p=float3(c.y*p.x+s.y*p.z,p.y,-s.y*p.x+c.y*p.z);
    return float3(c.z*p.x-s.z*p.y,s.z*p.x+c.z*p.y,p.z);
}
static float deriveeDouce(float t){return t>0.f&&t<1.f?6.f*t*(1.f-t):0.f;}
static void reliefParoi(inout float3 q,inout float3 n,float2 st,int face,
                        float4 centreP,float4 tailleP,float4 ondeP){
    const bool cote=abs(face)==1;
    const float s=face<0?-1.f:1.f;
    const float transversal=cote?tailleP.y:tailleP.x;
    const float3 axe=cote?float3(0,1,0):float3(1,0,0);
    n=cote?float3(-s,0,0):float3(0,-s,0);
    q=centreP.xyz+n*.5f*(cote?tailleP.x:tailleP.y)+
        axe*(st.x*transversal)+float3(0,0,st.y*tailleP.z);
    const float age=clamp(ondeP.w-.001f,0.f,1.f);
    const float3 delta=q-ondeP.xyz;
    const float dist=length(delta);
    const float r=dist-2030.f*age;
    const float t=(abs(r)-96.f)/306.f;
    const float b=(.5f-abs(st.x))*transversal/46.f;
    const float j=(.5f-abs(st.y))*tailleP.z/52.f;
    if(t>=1.f||b<=0.f||j<=0.f||age<=0.f||age>=1.f)return;
    const float w=smoothstep(0.f,1.f,b),u=smoothstep(0.f,1.f,j);
    const float amplitude=68.f*smoothstep(0.f,.065f,age)*(1.f-smoothstep(.56f,1.f,age));
    const float phase=r*.0175f;
    const float ondeLocale=.52f+.48f*cos(phase);
    const float enveloppe=1.f-smoothstep(0.f,1.f,t);
    const float d=amplitude*w*u*enveloppe*ondeLocale;
    const float dr=amplitude*w*u*(-deriveeDouce(t)*sign(r)/306.f*ondeLocale-enveloppe*.48f*.0175f*sin(phase));
    const float du=dr*dot(delta,axe)/max(dist,1.f)-sign(st.x)*amplitude*deriveeDouce(b)/46.f*u*enveloppe*ondeLocale;
    const float dz=dr*delta.z/max(dist,1.f)-sign(st.y)*amplitude*w*deriveeDouce(j)/52.f*enveloppe*ondeLocale;
    q-=n*d; // vers l'extérieur seulement : la paroi ne mord jamais sur le gabarit
    n=normalize(n+axe*du+float3(0,0,dz));
}
Sortie tunnel(Entree entree) {
    Sortie v;
    float3 a=radians(angles.xyz);
    float3 q=centreMaillage.xyz+tourner(entree.positionLocale.xyz*tailleMaillage.xyz,a);
    float3 n=normalize(tourner(entree.normale.xyz/max(tailleMaillage.xyz,float3(.01f,.01f,.01f)),a));
    if((int)commandeRelief.x!=0)
        reliefParoi(q,n,entree.positionLocale.xy,(int)commandeRelief.x,centreMaillage,tailleMaillage,onde);
    v.position=q;
    v.normale=n;
    float z=q.z-oeil.z;
    float aspect=projection.x/max(projection.y,1.f);
    v.clip=float4((q.x-oeil.x)*projection.z/max(monde.y*aspect,1.f),-(q.y-oeil.y)*projection.z/max(monde.y,1.f),
        (z-2)*(12000.0f/11998.0f),z);
    v.uv=float2(entree.positionLocale.w,entree.normale.w);
    return v;
}
float3 ciel(float3 r,float lod){
    const float3 ue=float3(r.z,r.x,-r.y);
    const float2 uv=float2(.5f+atan2(ue.y,ue.x)/6.28318530718f,acos(clamp(ue.z,-1.f,1.f))/3.14159265359f);
    return environnement.SampleLevel(equirect,uv,lod).rgb*2.4f;
}
float3 couleurFilm(float3 c) {
    c=max(c,float3(0,0,0));
    return saturate((c*(2.51f*c+.03f))/(c*(2.43f*c+.59f)+.14f));
}
float4 surface(Sortie v) : SV_Target {
    const int mat=(int)centre.w;
    const int secteur=(sections.y>.5f && v.position.z>=sections.x)?1:0;
    float3 q=v.position;
    float3 n=normalize(v.normale);
    float3 vue=normalize(oeil.xyz-q);
    float3 voisin=float3((q.x<0?-1:1)*max(monde.x-13.f,1.f),(q.y<0?-1:1)*max(monde.y-13.f,1.f),q.z+80);
    float3 l=normalize(voisin-q);
    float3 h=normalize(l+vue+float3(0,0,.001f));
    float rail=1/(1+dot(voisin.xy-q.xy,voisin.xy-q.xy)/56000);
    float spec=pow(max(.0001f,saturate(dot(n,h))),mat==4?16.0f:36.0f);
    float g=pow(1.f-saturate(dot(n,vue)),3.f);
    float3 c=teinte.rgb;
    if(mat==1){
        const float spanX=max(2.f*monde.x,1.f);
        const float2 grille=float2((q.x+monde.x)/spanX*6.f,(q.z-taille.w)/220.f);
        const int colonne=clamp(int(floor(grille.x)),0,5);
        const int rangee=max(0,int(floor(grille.y)));
        const bool clair=ouvertures[0].rotation.w>.5f?(colonne+rangee)%2==0:colonne%3==1;
        const float3 sol=clair?float3(.12f,.13f,.06f)+c*float3(.42f,.42f,.20f):
            float3(.055f,.062f,.085f)+c*float3(.20f,.20f,.24f);
        const float2 cellule=abs(frac(grille)-.5f);
        const float distanceJoint=max(cellule.x,cellule.y);
        const float couture=smoothstep(.485f-fwidth(distanceJoint),.5f,distanceJoint);
        const float stries=sin(q.x*.16f+q.z*.007f)*sin(q.z*.19f);
        const float rugosite=clamp((clair?.20f:.14f)+.022f*stries+.20f*couture,.08f,.5f);
        const float3 F0=lerp(float3(.04f,.04f,.04f),sol,clair?.58f:.74f);
        const float F=pow(1.f-saturate(abs(dot(n,vue))),5.f);
        const float3 ref=ciel(reflect(-vue,n),rugosite*7.f)*.45f;
        float abris=1.f;
        [loop] for(int i=0;i<min((int)compteur.x,12);++i){
            const float4 e=empreintes[i];
            const float2 u=(q.xz-e.xy)/e.zw;
            abris*=1.f-parametres[i].x*exp(-dot(u,u)*1.9f);
        }
        c=sol*(.54f+.016f*stries-.16f*couture)*abris+ref*(F0+(1.f-F0)*F)*.84f*lerp(.76f,1.f,abris);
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
        const float3 pigment=couleur.Sample(repete,carteUV).rgb;
        const float3 normalMap=relief.Sample(repete,carteUV).xyz*2.f-1.f;
        const float3 axeU=mat<=1?float3(0,0,1):(cote?float3(0,0,1):float3(1,0,0));
        const float3 tangente=normalize(axeU-n*dot(n,axeU)+float3(.00001f,0,0));
        const float3 normale=normalize(n*max(.4f,normalMap.z)+.75f*(tangente*normalMap.x+cross(n,tangente)*normalMap.y));
        c *= pigment*(.24f+.42f*rail+.35f*saturate(dot(normale,l)));
        c += .49f*rail*neons[secteur].rgb*max(spec,pow(max(.0001f,saturate(dot(normale,h))),28.f));
        if(mat==2) c+=.07f*g*neons[secteur].rgb;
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
        float bande=1-.58f*(1-smoothstep(.018f,.056f,abs(v.uv.x)));
        if(matiere.x>.5f)
            c=lerp(c*.25f,c*1.6f,smoothstep(-.037f,.038f,v.uv.x))*bande;
        else
            c*=.93f+.11f*smoothstep(.015f,.065f,abs(v.uv.y-v.uv.x*.37f));
        c *= .53f+.48f*saturate(dot(n,l));
        c += spec*.7f+g*.24f;
    } else if(mat==6) {
        c *= .4f+.7f*g;
    } else {
        c *= .95f+rail*.22f;
        if(mat==9&&sections.w>.001f){
            float anneau=310.f*(1.f-sqrt(sections.w));
            float remanence=(1.f-smoothstep(36.f,160.f,abs(abs(q.z-sections.z)-anneau)))*sections.w;
            c+=neons[secteur].rgb*(.43f*remanence);
        }
    }
    const float d=max(0.f,q.z-oeil.z);
    const float brume=(1-exp(-d*.00021f))*.83f;
    float3 fond=float3(.009f,.014f,.026f)+.052f*neons[secteur].rgb;
    c=lerp(c,fond,brume);
    if(arcade.x>.001f && mat<=2){
        float bord=smoothstep(.34f,.9f,max(abs(q.x)/max(monde.x,1.f),abs(q.y)/max(monde.y,1.f)));
        float onde=.5f+.5f*sin(q.z*(.013f+abs(optique.x)*.027f)+q.y*.025f-arcade.z*21);
        c+=chroma.rgb*bord*onde*arcade.x*.32f;
    }
    const float a=saturate(teinte.a);
    return float4(couleurFilm(c)*a,a);
}

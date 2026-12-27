// Voile.metal : les deux passes plein écran des trips, après le couloir. Ajouté en
// dernier à la source du nuanceur. Elles ne dessinent rien elles-mêmes : elles
// appellent les fonctions d'Astral.metal et d'Enfer.metal, dans cet ordre :
//   1. présences, à demi-définition : astralPresence, enferPresence ;
//   2. image : onde (déplacement) → couloir → présences → voile d'Enfer → voile astral
//      (corde, pénombre) → ouverture ou fin.
struct VoileSortie {float4 clip [[position]];float2 uv;};
vertex VoileSortie voileSommet(uint i [[vertex_id]]){
    const float2 p=float2(i==1?3.f:-1.f,i==2?3.f:-1.f);
    VoileSortie s;s.clip=float4(p,0.f,1.f);s.uv=float2(.5f+.5f*p.x,.5f-.5f*p.y);
    return s;
}
// Distance le long du regard, depuis la profondeur de la passe du couloir (projection du sommet « tunnel »).
static float voileDistance(float z,float3 dir){
    constexpr float K=12000.f/11998.f;
    return z>=.999999f?1.e5f:2.f*K/max(K-z,1e-7f)*length(dir);
}
static TripVue voileVue(float2 uv,float2 taille,constant Camera& c,constant TripU& t){
    TripVue v;
    v.uv=uv;v.format=c.projection.x/max(c.projection.y,1.f);
    v.ecran=(uv*2.f-1.f)*float2(v.format,1.f);
    v.focale=c.projection.z/max(c.monde.y,1.f);
    v.oeil=c.oeil.xyz;
    v.regard=normalize(float3(v.ecran/v.focale,1.f));
    v.distance=1.e5f;
    v.demi=c.monde.xy;
    v.pixel=2.f/(v.focale*max(taille.y,1.f));
    // Le poids astral suit l'onde du trip, lue un peu devant la vitre ; il s'éteint au niveau 1.
    v.astral=tripAstral(t)?1.f-saturate(tripNiveau(float3(0.f,0.f,t.vitre.z+260.f),v.oeil.z,t,460.f).x):0.f;
    return v;
}
// La même fonction donne six pipelines, chacun sans le code qui ne peut pas servir à cet instant : la carte
// graphique réserve la place du plus gros calcul même quand il est sauté (1,7 ms par image en plein écran).
// Le jeu choisit (imagetrip::genrePresences) ; l'image est la même. enferCouloir et enferVol lisent aussi ces constantes.
struct VoilePresence {float4 couleur [[color(0)]];float distance [[color(1)]];};
fragment VoilePresence voilePresences(VoileSortie s [[stage_in]],constant Camera& c [[buffer(0)]],constant TripU& t [[buffer(1)]],
                                      depth2d<float> z [[texture(0)]]){
    const float2 taille=float2(z.get_width(),z.get_height());
    TripVue v=voileVue(s.uv,t.feu.zw,c,t);
    // Sur chaque axe à demi-définition exacte, le centre tombe entre deux
    // texels. L’autre dimension de la fenêtre peut être impaire.
    const float2 texel=float2(t.feu.z*2.f==taille.x?s.clip.x*2.f:s.uv.x*taille.x,
                              t.feu.w*2.f==taille.y?s.clip.y*2.f:s.uv.y*taille.y);
    v.distance=voileDistance(z.read(uint2(min(texel,taille-1.f))),float3(v.ecran/v.focale,1.f));
    float prof=1.e5f;
    float4 p=float4(0.f);
    if(avecAstral&&tripAstral(t))p=astralPresence(v,t,prof);
    if((avecChair||avecGouffre)&&(tripEnfer(t)||tripAvant(t)==3)){const float4 e=enferPresence(v,t,prof);p=p*(1.f-e.a)+e;}
    VoilePresence r;r.couleur=max(p,0.f);r.distance=v.distance;
    return r;
}
// À demi-définition, les arêtes des arches et des voûtes font des marches. On les lisse le long de l'arête, jamais en travers.
static float4 voileLisse(texture2d<float> presences,float2 uv,float2 petite,float4 p){
    constexpr sampler lisse(filter::linear,address::clamp_to_edge);
    // La demi-définition n'occupe qu'un coin de sa texture : on lit dans ce coin, sans en sortir.
    const float2 px=1.f/float2(presences.get_width(),presences.get_height()),fin=(petite-.5f)*px;const float3 k=float3(.35f,.50f,.15f);uv=clamp(uv*petite*px,.5f*px,fin);
    const float a=sqrt(max(dot(presences.sample(lisse,clamp(uv+px*float2(-.75f,-.75f),.5f*px,fin)).rgb,k),0.f)),b=sqrt(max(dot(presences.sample(lisse,clamp(uv+px*float2(.75f,-.75f),.5f*px,fin)).rgb,k),0.f)),
                c=sqrt(max(dot(presences.sample(lisse,clamp(uv+px*float2(-.75f,.75f),.5f*px,fin)).rgb,k),0.f)),d=sqrt(max(dot(presences.sample(lisse,clamp(uv+px*float2(.75f,.75f),.5f*px,fin)).rgb,k),0.f));
    const float bas=min(min(a,b),min(c,d)),haut=max(max(a,b),max(c,d));
    if(haut-bas<.05f*haut+.004f)return p;
    float2 sens=float2(c+d-a-b,a+c-b-d);
    sens=clamp(sens/max(min(abs(sens.x),abs(sens.y))+.06f*(a+b+c+d)*.25f,1e-4f),-5.f,5.f)*px;
    const float4 pres=.5f*(presences.sample(lisse,clamp(uv-sens*.1667f,.5f*px,fin))+presences.sample(lisse,clamp(uv+sens*.1667f,.5f*px,fin)));
    const float4 loin=.5f*pres+.25f*(presences.sample(lisse,clamp(uv-sens*.5f,.5f*px,fin))+presences.sample(lisse,clamp(uv+sens*.5f,.5f*px,fin)));
    const float l=sqrt(max(dot(loin.rgb,k),0.f));
    return mix(p,l<bas||l>haut?pres:loin,smoothstep(.05f,.14f,(haut-bas)/max(haut,1e-4f)));
}
fragment half4 voileImage(VoileSortie s [[stage_in]],constant Camera& c [[buffer(0)]],constant TripU& t [[buffer(1)]],
                          texture2d<float> vue [[texture(0)]],depth2d<float> z [[texture(1)]],
                          texture2d<float> presences [[texture(2)]],texture2d<float> distances [[texture(3)]]){
    constexpr sampler lisse(filter::linear,address::clamp_to_edge);
    const float2 taille=float2(vue.get_width(),vue.get_height());
    TripVue v=voileVue(s.uv,taille,c,t);
    const float2 onde=astralOnde(v,t);
    const bool bouge=any(onde!=0.f);
    const float2 uv=clamp(s.uv+onde,0.f,1.f);
    const uint2 ici=uint2(min(uv*taille,taille-1.f));
    v.distance=voileDistance(z.read(ici),float3(v.ecran/v.focale,1.f));
    float3 image=bouge?vue.sample(lisse,uv).rgb:vue.read(ici).rgb;
    // Demi-définition vers pleine : on ne mélange que les voisins posés à la même distance.
    const float2 petite=t.feu.zw;
    const float2 g=uv*petite-.5f,k=floor(g),f=g-k;
    float4 p=float4(0.f);float poids=0.f,saut=0.f;
    for(int i=0;i<4;++i){
        const float2 o=float2(i&1,i>>1);
        const uint2 q=uint2(clamp(k+o,0.f,petite-1.f));
        const float d=distances.read(q).r;
        const float w=((o.x>.5f?f.x:1.f-f.x)*(o.y>.5f?f.y:1.f-f.y)+.002f)/(.01f+abs(d-v.distance)/max(v.distance,1.f));
        p+=w*presences.read(q);poids+=w;saut=max(saut,abs(d-v.distance)/max(v.distance,1.f));
    }
    p/=max(poids,1e-6f);
    if((tripEnfer(t)||tripAvant(t)==3)&&saut<.06f)p=voileLisse(presences,uv,petite,p);
    image=image*(1.f-saturate(p.a))+p.rgb;
    if(tripEnfer(t)||tripAvant(t)==3)image=enferVoile(v,image,vue,t);
    if(tripAstral(t)){
        image=astralVoile(v,image,vue,t);
        if(t.sortie<1.f)image=astralOuverture(v,image,vue,t);
        if(t.phase>4.5f)image=astralFin(v,image,vue,t);
    }
    return half4(half3(max(image,0.f)),1.h);
}

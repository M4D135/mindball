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
    v.distance=voileDistance(z.read(uint2(min(s.uv*taille,taille-1.f))),float3(v.ecran/v.focale,1.f));
    float prof=1.e5f;
    float4 p=float4(0.f);
    if(avecAstral&&tripAstral(t))p=astralPresence(v,t,prof);
    if((avecChair||avecGouffre)&&tripEnfer(t)){const float4 e=enferPresence(v,t,prof);p=p*(1.f-e.a)+e;}
    VoilePresence r;r.couleur=max(p,0.f);r.distance=v.distance;
    return r;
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
    float4 p=float4(0.f);float poids=0.f;
    for(int i=0;i<4;++i){
        const float2 o=float2(i&1,i>>1);
        const uint2 q=uint2(clamp(k+o,0.f,petite-1.f));
        const float d=distances.read(q).r;
        const float w=((o.x>.5f?f.x:1.f-f.x)*(o.y>.5f?f.y:1.f-f.y)+.002f)/(.01f+abs(d-v.distance)/max(v.distance,1.f));
        p+=w*presences.read(q);poids+=w;
    }
    p/=max(poids,1e-6f);
    image=image*(1.f-saturate(p.a))+p.rgb;
    if(tripEnfer(t))image=enferVoile(v,image,vue,t);
    if(tripAstral(t)){
        image=astralVoile(v,image,vue,t);
        if(t.sortie<1.f)image=astralOuverture(v,image,vue,t);
        if(t.phase>4.5f)image=astralFin(v,image,vue,t);
    }
    return half4(half3(max(image,0.f)),1.h);
}

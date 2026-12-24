// Le garde-fou contre les éclairs. Compilé à la suite de Composition.metal (NuanceursTrip.hpp) ; réglages et mémoire : Garde.hpp.
//
// Ce que le joueur fait de sa main change tout ce qui défile : aucun décor ne peut promettre seul de ne pas clignoter. On regarde donc
// l'image finie comme le fait le contrôle (outils/eclairs.hpp) : des cases de 8 points sur une image de 1024, leurs changements de
// lumière de 0,10 ou plus, et la surface qu'ils couvrent dans un rectangle de 341 x 256. Quand une zone approche de trois éclairs par
// seconde, l'image y laisse une traînée au lieu de sauter, tant que dure le danger. Partout ailleurs, et le reste du temps, pas un point
// ne change. La boule et le cadre de la vitre restent nets : on joue avec.
struct GardeU{
    uint2 grille;float2 maille;              // cases en largeur et en hauteur ; taille d'une case, en part de l'image
    float dt,maintenant,neuf,compte;         // s ; s ; 1 à la première image ; changements dans la seconde pour qu'une case compte
    float2 surface,battements;               // part du rectangle, puis changements d'ensemble : où l'on commence, où l'on est à fond
    float fondu,lache,nombre,coupe;          // s : durée de la traînée à pleine force ; s : retour à rien ; nombre de boules ; 1 : sans lui
    float4 billes[6];                        // xy : centre ; z : rayon, en part de la hauteur ; w : 1 nette, 0 dans la traînée
    float4 rafale;                           // xy : une case compte aussi avec x changements en y secondes ; z : largeur / hauteur de l'image ;
                                             // w : 1 il agit, 0 il regarde seulement
    float4 vitre,creux;                      // xy : centre ; zw : demi-taille hors tout. xy : demi-taille du trou ; z : 1 nette, 0 dans la traînée
};
struct GardeCase{
    float force,bas,haut,sens,monte,descend; // 0 rien, 1 à fond ; derniers extrêmes, dernier sens ; dates de la dernière montée, descente
    float sensZone;uint k,kZone;             // le rectangle autour de la case : dernier sens
    uint suite;                              // images de suite où la traînée passe par cette case
    float dates[8],datesZone[8];             // les derniers changements de la case, et ceux du rectangle
};
constant float3 kGardeLum=float3(.2126f,.7152f,.0722f);
constant int kGardeL=43,kGardeH=32,kGardeP=8; // le rectangle du contrôle, en cases ; une case, en points

static int gardeCompter(device const float* dates,float depuis){int n=0;for(int i=0;i<8;++i)n+=dates[i]>depuis?1:0;return n;}
static float gardePente(float2 b,float v){return smoothstep(b.x,b.y,v);}

// La lumière moyenne de chaque case de l'image finie.
kernel void gardeMesure(texture2d<half> scene [[texture(0)]],texture2d<half> lumiere [[texture(1)]],constant Reglage& r [[buffer(1)]],
                        constant GardeU& g [[buffer(2)]],device float* mesure [[buffer(3)]],uint2 p [[thread_position_in_grid]]){
    float3 s=0.f;const int n=6;Glyph f;f.pos=0.f;
    for(int y=0;y<n;++y)for(int x=0;x<n;++x){
        f.uv=min((float2(p)+(float2(x,y)+.5f)/float(n))*g.maille,.9999f);
        s+=imageFinie(f,scene,lumiere,r);
    }
    mesure[p.y*g.grille.x+p.x]=dot(s,kGardeLum)/float(n*n);
}
// Les changements de chaque case. champ : elle clignote ; elle vient de monter ; elle vient de descendre.
kernel void gardeCompte(constant GardeU& g [[buffer(2)]],device const float* mesure [[buffer(3)]],device GardeCase* cases [[buffer(4)]],
                        device float4* champ [[buffer(5)]],uint c [[thread_position_in_grid]]){
    device GardeCase& q=cases[c];
    const float v=mesure[c];
    if(g.neuf>.5f){
        q.force=0.f;q.bas=q.haut=v;q.sens=q.sensZone=0.f;q.monte=q.descend=-9.f;q.k=q.kZone=q.suite=0;
        for(int i=0;i<8;++i)q.dates[i]=q.datesZone[i]=-9.f;
    }
    float s=0.f;
    if(q.sens>=0.f){q.haut=max(q.haut,v);if(q.haut-v>=.10f&&v<.80f)s=-1.f;}
    if(s==0.f&&q.sens<=0.f){q.bas=min(q.bas,v);if(v-q.bas>=.10f&&q.bas<.80f)s=1.f;}
    if(s!=0.f){
        q.sens=s;q.dates[q.k&7]=g.maintenant;++q.k;
        if(s<0.f){q.bas=v;q.descend=g.maintenant;}else{q.haut=v;q.monte=g.maintenant;}
    }
    const bool trop=gardeCompter(q.dates,g.maintenant-1.1f)>=int(g.compte)||gardeCompter(q.dates,g.maintenant-g.rafale.y)>=int(g.rafale.x);
    champ[c]=float4(trop?1.f:0.f,
        q.monte>g.maintenant-.1f?1.f:0.f,q.descend>g.maintenant-.1f?1.f:0.f,0.f);
}
// La somme de ces trois champs dans le rectangle : en largeur d'abord, en hauteur dans la passe suivante.
kernel void gardeLargeur(constant GardeU& g [[buffer(2)]],device const float4* champ [[buffer(5)]],device float4* lignes [[buffer(6)]],
                         uint2 p [[thread_position_in_grid]]){
    const int L=int(g.grille.x),x0=clamp(int(p.x)-kGardeL/2,0,max(0,L-kGardeL));
    float4 s=0.f;for(int x=x0;x<min(L,x0+kGardeL);++x)s+=champ[p.y*g.grille.x+uint(x)];
    lignes[p.y*g.grille.x+p.x]=s;
}
// La force du garde-fou autour de chaque case.
kernel void gardeForce(constant GardeU& g [[buffer(2)]],device GardeCase* cases [[buffer(4)]],device const float4* lignes [[buffer(6)]],
                       uint2 p [[thread_position_in_grid]]){
    const int H=int(g.grille.y),y0=clamp(int(p.y)-kGardeH/2,0,max(0,H-kGardeH));
    float4 s=0.f;for(int y=y0;y<min(H,y0+kGardeH);++y)s+=lignes[uint(y)*g.grille.x+p.x];
    s/=341.f*256.f/64.f;
    device GardeCase& q=cases[p.y*g.grille.x+p.x];
    const float sens=s.y>=.2f&&s.y>s.z?1.f:s.z>=.2f&&s.z>s.y?-1.f:0.f; // la zone monte ou descend d'un bloc
    if(sens!=0.f&&sens!=q.sensZone){q.sensZone=sens;q.datesZone[q.kZone&7]=g.maintenant;++q.kZone;}
    const float but=g.rafale.w*max(gardePente(g.surface,s.x),gardePente(g.battements,float(gardeCompter(q.datesZone,g.maintenant-1.1f))));
    q.force=max(but,q.force-g.dt/g.lache);
}
// Elle passe en fondu d'une case à l'autre, sans jamais faiblir dans la case qui la demande. Seules les cases touchées, et leurs
// voisines, entrent dans la liste de la passe suivante : le reste du temps, elle ne coûte rien.
kernel void gardeListe(device atomic_uint* liste [[buffer(8)]]){
    atomic_store_explicit(&liste[0],0u,memory_order_relaxed);
    atomic_store_explicit(&liste[1],1u,memory_order_relaxed);atomic_store_explicit(&liste[2],1u,memory_order_relaxed);
}
kernel void gardeFondre(constant GardeU& g [[buffer(2)]],device GardeCase* cases [[buffer(4)]],device atomic_uint* liste [[buffer(8)]],
                        device uint* actives [[buffer(9)]],texture2d<float,access::write> forces [[texture(3)]],
                        uint2 p [[thread_position_in_grid]]){
    const int2 fin=int2(g.grille)-1;const uint c=p.y*g.grille.x+p.x;float s=0.f,autour=0.f;
    for(int y=-2;y<=2;++y)for(int x=-2;x<=2;++x){
        const int2 q=clamp(int2(p)+int2(x,y),int2(0),fin);
        const float f=cases[uint(q.y)*g.grille.x+uint(q.x)].force;autour=max(autour,f);
        if(abs(x)<2&&abs(y)<2)s+=f*((x?1.f:2.f)*(y?1.f:2.f)/16.f);
    }
    forces.write(max(s,cases[c].force),p);
    if(autour>0.f){++cases[c].suite;actives[atomic_fetch_add_explicit(&liste[0],1u,memory_order_relaxed)]=c;}
    else cases[c].suite=0;
}
// La traînée : l'image d'avant s'efface peu à peu sous la nouvelle, point par point. Ce qui en reste est la correction ; a : la lumière
// de l'image du moment, pour reconnaître ses détails.
kernel void gardeTrainee(texture2d<half> scene [[texture(0)]],texture2d<half> lumiere [[texture(1)]],
                         texture2d<half,access::write> correction [[texture(2)]],texture2d<float> forces [[texture(3)]],
                         constant Reglage& r [[buffer(1)]],constant GardeU& g [[buffer(2)]],device const GardeCase* cases [[buffer(4)]],
                         device half4* memoire [[buffer(7)]],device const uint* actives [[buffer(9)]],
                         uint groupe [[threadgroup_position_in_grid]],uint i [[thread_index_in_threadgroup]]){
    const uint c=actives[groupe];
    const uint2 taille=g.grille*uint(kGardeP),p=uint2(c%g.grille.x,c/g.grille.x)*uint(kGardeP)+uint2(i%uint(kGardeP),i/uint(kGardeP));
    device half4& m=memoire[p.y*taille.x+p.x];
    const float force=forces.sample(bord,(float2(p)+.5f)/float2(taille)).r;
    if(force<=1e-3f){m=0.h;correction.write(half4(0.h),p);return;}
    // Une lecture couvre quatre points de l'image du jeu ; il en faut quatre en pleine définition.
    float3 vrai=0.f;Glyph f;f.pos=0.f;const int n=scene.get_width()>2*taille.x?2:1;
    for(int k=0;k<n*n;++k){
        f.uv=min((float2(p)+(float2(k%n,k/n)+.5f)/float(n))*g.maille/float(kGardeP),.9999f);
        vrai+=imageFinie(f,scene,lumiere,r);
    }
    vrai/=float(n*n);
    const float3 montre=m.a>.5h&&cases[c].suite>1?mix(vrai,float3(m.rgb),exp(-g.dt/(g.fondu*force))):vrai;
    m=half4(half3(montre),1.h);
    correction.write(half4(half3(montre-vrai),half(dot(vrai,kGardeLum))),p);
}

fragment half4 etalonner(Glyph f [[stage_in]],texture2d<half> scene [[texture(0)]],texture2d<half> lumiere [[texture(1)]],
                         texture2d<half> correction [[texture(2)]],texture2d<float> forces [[texture(3)]],
                         constant Reglage& r [[buffer(1)]],constant GardeU& g [[buffer(3)]]){
    const float3 c=imageFinie(f,scene,lumiere,r);
    const float2 ici=f.uv/(float2(g.grille)*g.maille);
    if(g.coupe>.5f||forces.sample(bord,ici).r<=0.f)return half4(half3(c),1);
    const float4 lu=float4(correction.sample(bord,ici));
    if(all(lu.rgb==0.f))return half4(half3(c),1);
    float part=1.f;
    for(int i=0;i<int(g.nombre);++i){
        const float4 b=g.billes[i];
        part*=1.f-b.w*(1.f-smoothstep(b.z,b.z*1.3f+.004f,length((f.uv-b.xy)*float2(g.rafale.z,1.f))));
    }
    const float2 d=abs(f.uv-g.vitre.xy),dehors=(d-g.vitre.zw)*float2(g.rafale.z,1.f),dedans=(d-g.creux.xy)*float2(g.rafale.z,1.f);
    // Seulement là où l'on voit sa couleur, un turquoise : un mur peut en cacher une partie.
    part*=1.f-g.creux.z*smoothstep(-.007f,-.001f,max(dedans.x,dedans.y))*(1.f-smoothstep(.001f,.007f,max(dehors.x,dehors.y)))
        *smoothstep(.03f,.10f,min(c.g,c.b)-c.r);
    // Là où la traînée efface un objet, elle efface aussi ses arêtes : sans cela il en resterait un dessin au trait.
    const float trait=(dot(c,kGardeLum)-lu.a)*smoothstep(.015f,.09f,max3(abs(lu.r),abs(lu.g),abs(lu.b)));
    return half4(half3(clamp(c+part*(lu.rgb-trait),0.f,1.f)),1);
}

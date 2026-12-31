// Le garde-fou contre les éclairs. Compilé à la suite de Composition.metal (NuanceursTrip.hpp) ; réglages et mémoire : Garde.hpp.
//
// Ce que le joueur fait de sa main change tout ce qui défile : aucun décor ne peut promettre seul de ne pas clignoter. On regarde donc
// l'image finie comme le fait le contrôle (ferro-rust/ressources/examples/mesurer/eclairs.rs) : des cases de 8 points sur une image de 1024, leurs changements de
// lumière de 0,10 ou plus, leurs entrées et sorties d'un rouge saturé, et la surface qu'ils couvrent dans un rectangle de 341 x 256. Quand une zone approche de trois éclairs par
// seconde, l'image y laisse une traînée au lieu de sauter, tant que dure le danger. Partout ailleurs, et le reste du temps, pas un point
// ne change. Seules les parois filent : ce avec quoi l'on joue (obstacles, trouvailles, gardiens, boule, cadre de la vitre) reste net et ne
// laisse pas de traînée derrière lui. On regarde ensuite l'image rendue de la même façon : si elle approche encore de la limite, les objets
// gardent leur forme et leur couleur, mais leur lumière se rapproche de celle de la traînée ; et elle s'allonge.
struct GardeU{
    uint2 grille;float2 maille;              // cases en largeur et en hauteur ; taille d'une case, en part de l'image
    float dt,maintenant,neuf,compte;         // s ; s ; 1 à la première image ; changements dans la seconde pour qu'une case compte
    float2 surface,battements;               // part du rectangle, puis changements d'ensemble : où l'on commence, où l'on est à fond
    float fondu,lache,nombre,coupe;          // s : durée de la traînée à pleine force ; s : retour à rien ; nombre de boules ; 1 : sans lui
    float4 billes[6];                        // xy : centre ; z : rayon, en part de sa distance ; w : 1 telle quelle, 0 sa lumière est contenue
    float4 rafale;                           // xy : une case compte aussi avec x changements en y secondes ; z : largeur / hauteur de l'image ;
                                             // w : 1 il agit, 0 il regarde seulement
    float4 vitre,creux;                      // xy : centre ; zw : demi-taille hors tout. xy : demi-taille du trou ; w : 1 la main secoue
    float4 objets;                           // x : 1 ils restent nets, 2 ou 3 avec des jumelles de la vitre (gauche-droite, puis haut-bas aussi) ; y : profondeur de la vitre ; z : cm devant la paroi ; w : ce que la traînée gagne quand il insiste
    float4 cadre;                            // de la vitre. x : 1 on le voit ; y : 1 la main va et vient, sa lumière est contenue ; zw : ce que le
                                             // regard s'écarte, au bord de l'image, par cm de profondeur
    float4 devant[2];                        // pour chaque boule, en cm depuis l'œil : ce qui est plus près passe devant elle
};
struct GardeVue{float4 projection,monde,ambiance,neon,oeil;}; // la caméra du jeu
struct GardeCase{
    float force,bas,haut,sens,monte,descend; // 0 rien, 1 à fond ; derniers extrêmes, dernier sens ; dates de la dernière montée, descente
    float sensZone;uint k,kZone;             // le rectangle autour de la case : dernier sens
    uint suite;                              // images de suite où la mémoire tourne
    float dates[8],datesZone[8];             // les derniers changements de la case, et ceux du rectangle
    // Le rouge, compté à part, des deux façons du contrôle : R-V-B qui change de plus de 1/16 (extrêmes, sens, vif : il était saturé), et la
    // teinte qui entre dans un rouge saturé ou en sort (dedans ; u'v' de l'extrême). Puis les dates, comme ci-dessus.
    float rBas,rHaut,rSens,vif,dedans,u,v,rMonte,rDescend,rZone;uint rK,tK,rKZone;
    float rDates[8],tDates[8],rDatesZone[8];
};
constant float3 kGardeLum=float3(.2126f,.7152f,.0722f);
constant int kGardeL=43,kGardeH=32,kGardeP=8; // le rectangle du contrôle, en cases ; une case, en points

static int gardeCompter(device const float* dates,float depuis){int n=0;for(int i=0;i<8;++i)n+=dates[i]>depuis?1:0;return n;}
static float gardePente(float2 b,float v){return smoothstep(b.x,b.y,v);}
static float2 gardeTeinte(float3 c){ // u'v' ; un peu de blanc ajouté : le noir n'a pas de couleur
    c+=.005f;const float X=dot(c,float3(.4124f,.3576f,.1805f)),Y=dot(c,kGardeLum),Z=dot(c,float3(.0193f,.1192f,.9505f));
    return float2(4.f*X,9.f*Y)/(X+15.f*Y+3.f*Z);
}
constant float2 kGardeRouge=float2(.4507f,.5229f); // le rouge pur

// La couleur moyenne de chaque case de l'image finie ; a : sa lumière.
kernel void gardeMesure(texture2d<half> scene [[texture(0)]],texture2d<half> lumiere [[texture(1)]],constant Reglage& r [[buffer(1)]],
                        constant GardeU& g [[buffer(2)]],device float4* mesure [[buffer(3)]],uint2 p [[thread_position_in_grid]]){
    float3 s=0.f;const int n=6;Glyph f;f.pos=0.f;
    for(int y=0;y<n;++y)for(int x=0;x<n;++x){
        f.uv=min((float2(p)+(float2(x,y)+.5f)/float(n))*g.maille,.9999f);
        s+=imageFinie(f,scene,lumiere,r);
    }
    s/=float(n*n);mesure[p.y*g.grille.x+p.x]=float4(s,dot(s,kGardeLum));
}
// Les changements de chaque case. champ : elle clignote ; elle vient de monter ; elle vient de descendre ; de même pour le rouge, les deux
// dans un seul nombre (kGardeDeux pour une descente) : le rectangle n'a que 1376 cases.
constant float kGardeDeux=2048.f;
kernel void gardeCompte(constant GardeU& g [[buffer(2)]],device const float4* mesure [[buffer(3)]],device GardeCase* cases [[buffer(4)]],
                        device float4* champ [[buffer(5)]],uint c [[thread_position_in_grid]]){
    device GardeCase& q=cases[c];
    const float v=mesure[c].a;const float3 rvb=mesure[c].rgb;
    const bool vif=rvb.r>=.02f&&rvb.r>=.8f*(rvb.r+rvb.g+rvb.b);const float e=max(0.f,rvb.r-rvb.g-rvb.b);const float2 teinte=gardeTeinte(rvb);
    if(g.neuf>.5f){
        q.force=0.f;q.bas=q.haut=v;q.sens=q.sensZone=0.f;q.monte=q.descend=-9.f;q.k=q.kZone=q.suite=0;
        q.rBas=q.rHaut=e;q.rSens=q.rZone=0.f;q.vif=q.dedans=vif?1.f:0.f;q.u=teinte.x;q.v=teinte.y;q.rMonte=q.rDescend=-9.f;q.rK=q.tK=q.rKZone=0;
        for(int i=0;i<8;++i)q.dates[i]=q.datesZone[i]=q.rDates[i]=q.tDates[i]=q.rDatesZone[i]=-9.f;
    }
    float s=0.f;
    if(q.sens>=0.f){q.haut=max(q.haut,v);if(q.haut-v>=.10f&&v<.80f)s=-1.f;}
    if(s==0.f&&q.sens<=0.f){q.bas=min(q.bas,v);if(v-q.bas>=.10f&&q.bas<.80f)s=1.f;}
    if(s!=0.f){
        q.sens=s;q.dates[q.k&7]=g.maintenant;++q.k;
        if(s<0.f){q.bas=v;q.descend=g.maintenant;}else{q.haut=v;q.monte=g.maintenant;}
    }
    s=0.f;
    if(q.rSens>=0.f){q.rHaut=max(q.rHaut,e);if(vif)q.vif=1.f;if(q.rHaut-e>.0625f&&q.vif>.5f)s=-1.f;}
    if(s==0.f&&q.rSens<=0.f){q.rBas=min(q.rBas,e);if(e-q.rBas>.0625f&&vif)s=1.f;}
    if(s!=0.f){
        q.rSens=s;q.rDates[q.rK&7]=g.maintenant;++q.rK;
        if(s<0.f){q.rBas=e;q.vif=0.f;q.rDescend=g.maintenant;}else{q.rHaut=e;q.vif=1.f;q.rMonte=g.maintenant;}
    }
    // La teinte la plus loin du rouge depuis qu'on en est sorti, la plus proche depuis qu'on y est.
    const bool dedans=q.dedans>.5f;const float2 la=float2(q.u,q.v);
    if(dedans?distance(teinte,kGardeRouge)<distance(la,kGardeRouge):distance(teinte,kGardeRouge)>distance(la,kGardeRouge)){q.u=teinte.x;q.v=teinte.y;}
    if((dedans||vif)&&distance(teinte,float2(q.u,q.v))>.2f){
        q.dedans=dedans?0.f:1.f;q.u=teinte.x;q.v=teinte.y;q.tDates[q.tK&7]=g.maintenant;++q.tK;
        if(dedans)q.rDescend=g.maintenant;else q.rMonte=g.maintenant;
    }
    const int seconde=max3(gardeCompter(q.dates,g.maintenant-1.1f),gardeCompter(q.rDates,g.maintenant-1.1f),gardeCompter(q.tDates,g.maintenant-1.1f));
    const float t=g.maintenant-g.rafale.y;const int bref=max3(gardeCompter(q.dates,t),gardeCompter(q.rDates,t),gardeCompter(q.tDates,t));
    const bool trop=seconde>=int(g.compte)||bref>=int(g.rafale.x);
    champ[c]=float4(trop?1.f:0.f,
        q.monte>g.maintenant-.1f?1.f:0.f,q.descend>g.maintenant-.1f?1.f:0.f,
        (q.rMonte>g.maintenant-.1f?1.f:0.f)+(q.rDescend>g.maintenant-.1f?kGardeDeux:0.f));
}
// La somme de ces champs dans le rectangle : en largeur d'abord, en hauteur dans la passe suivante.
kernel void gardeLargeur(constant GardeU& g [[buffer(2)]],device const float4* champ [[buffer(5)]],device float4* lignes [[buffer(6)]],
                         uint2 p [[thread_position_in_grid]]){
    const int L=int(g.grille.x),x0=clamp(int(p.x)-kGardeL/2,0,max(0,L-kGardeL));
    float4 s=0.f;for(int x=x0;x<min(L,x0+kGardeL);++x)s+=champ[p.y*g.grille.x+uint(x)];
    lignes[p.y*g.grille.x+p.x]=s;
}
// La force du garde-fou autour de chaque case. Dès qu'une zone s'en approche, l'alerte est donnée : la mémoire se met à tourner.
kernel void gardeForce(constant GardeU& g [[buffer(2)]],device GardeCase* cases [[buffer(4)]],device const float4* lignes [[buffer(6)]],
                       device atomic_uint* liste [[buffer(8)]],uint2 p [[thread_position_in_grid]]){
    const int H=int(g.grille.y),y0=clamp(int(p.y)-kGardeH/2,0,max(0,H-kGardeH));
    float4 s=0.f;for(int y=y0;y<min(H,y0+kGardeH);++y)s+=lignes[uint(y)*g.grille.x+p.x];
    const float cases4=341.f*256.f/64.f,rougeBas=floor(s.w/kGardeDeux),rougeHaut=s.w-kGardeDeux*rougeBas;s/=cases4;
    device GardeCase& q=cases[p.y*g.grille.x+p.x];
    const float sens=s.y>=.2f&&s.y>s.z?1.f:s.z>=.2f&&s.z>s.y?-1.f:0.f; // la zone monte ou descend d'un bloc
    if(sens!=0.f&&sens!=q.sensZone){q.sensZone=sens;q.datesZone[q.kZone&7]=g.maintenant;++q.kZone;}
    const float rouge=rougeHaut>=.2f*cases4&&rougeHaut>rougeBas?1.f:rougeBas>=.2f*cases4&&rougeBas>rougeHaut?-1.f:0.f;
    if(rouge!=0.f&&rouge!=q.rZone){q.rZone=rouge;q.rDatesZone[q.rKZone&7]=g.maintenant;++q.rKZone;}
    const int ensemble=max(gardeCompter(q.datesZone,g.maintenant-1.1f),gardeCompter(q.rDatesZone,g.maintenant-1.1f));
    // Une main qui secoue la vitre fait tout clignoter : on n'attend pas de l'avoir compté.
    const float but=g.rafale.w*max(max(gardePente(g.surface,s.x),gardePente(g.battements,float(ensemble))),g.creux.w);
    // La force monte en deux images à 60 Hz, et en cinq sur l'image rendue (coupe : la seconde série) : rien ne saute dans la traînée.
    q.force=max(min(but,q.force+g.dt/(g.coupe>.5f?.07f:.03f)),q.force-g.dt/g.lache);
    if(q.force>0.f||s.x>.01f||ensemble>=2)atomic_store_explicit(&liste[4],1u,memory_order_relaxed);
}
// Elle passe en fondu d'une case à l'autre, sans jamais faiblir dans la case qui la demande : étendue de quatre cases, puis lissée sur
// autant. De même pour l'insistance, qui vient de l'image rendue (cases de « rendu »).
constant int kGardeF=4;
// La mémoire tourne pour toute l'image à la fois, tant que dure l'alerte et deux secondes après ; le reste du temps, elle ne coûte rien.
// Case par case, chacune partirait d'une autre image : on verrait les jointures. liste : groupes à lancer ; [3] ms restantes ; [4] l'alerte.
kernel void gardeListe(constant GardeU& g [[buffer(2)]],device uint* liste [[buffer(8)]]){
    const uint reste=g.neuf>.5f?0u:liste[3]-min(liste[3],uint(g.dt*1000.f+.5f));
    liste[3]=g.neuf<=.5f&&liste[4]?2000u:reste;liste[4]=0u;
    liste[0]=liste[3]?g.grille.x*g.grille.y:0u;liste[1]=liste[2]=1u;
}
kernel void gardeEtendre(constant GardeU& g [[buffer(2)]],device const GardeCase* cases [[buffer(4)]],device float4* champ [[buffer(5)]],
                         device const GardeCase* rendu [[buffer(11)]],uint2 p [[thread_position_in_grid]]){
    const int2 a=max(int2(p)-kGardeF,0),b=min(int2(p)+kGardeF,int2(g.grille)-1);float2 s=0.f;
    for(int y=a.y;y<=b.y;++y)for(int x=a.x;x<=b.x;++x){
        const uint n=uint(y)*g.grille.x+uint(x);
        s=max(s,float2(cases[n].force,g.neuf>.5f?0.f:rendu[n].force)); // à la première image, « rendu » est vide
    }
    champ[p.y*g.grille.x+p.x]=float4(s,0.f,0.f);
}
kernel void gardeFondre(constant GardeU& g [[buffer(2)]],device GardeCase* cases [[buffer(4)]],device const float4* champ [[buffer(5)]],
                        device const uint* liste [[buffer(8)]],
                        texture2d<float,access::write> forces [[texture(3)]],uint2 p [[thread_position_in_grid]]){
    const int2 fin=int2(g.grille)-1;const uint c=p.y*g.grille.x+p.x;float2 s=0.f;
    for(int y=-kGardeF;y<=kGardeF;++y)for(int x=-kGardeF;x<=kGardeF;++x){
        const int2 q=clamp(int2(p)+int2(x,y),int2(0),fin);
        s+=champ[uint(q.y)*g.grille.x+uint(q.x)].xy*float((kGardeF+1-abs(x))*(kGardeF+1-abs(y)));
    }
    s.x=max(s.x,s.y); // L’insistance persiste même après le recul du signal brut.
    forces.write(float4(s/float((kGardeF+1)*(kGardeF+1)*(kGardeF+1)*(kGardeF+1)),0.f,0.f),p);
    cases[c].suite=liste[3]?cases[c].suite+1u:0u;
}
// Ce que le joueur suit des yeux, jamais dans la traînée : les boules et le cadre de sa vitre, là où ils sont dessinés. x : 1 c'en est ;
// y : ce que sa lumière est contenue. La bille en vol garde son contour. Seule une alerte sur l’image rendue modère son reflet. z : au travers du
// cadre, 1 au milieu, -1 sur ses deux bords, autant de l'un que de l'autre (moins s'il est épais) : le trait qu'on y dessine alors.
// Le cadre : seulement là où l'on voit sa couleur, un turquoise ; un mur peut en cacher une partie.
// « marge » : où finit la boule, en points de la traînée au-delà de son bord. Large pour ne rien en laisser dans les mémoires, juste pour l'écran.
static float gardeBoule(float2 uv,int i,constant GardeU& g){ // du regard au bord de la boule, en points : une ellipse loin du milieu de l'image
    const float3 v=float3((uv*2.f-1.f)*g.cadre.zw,1.f),m=float3((g.billes[i].xy*2.f-1.f)*g.cadre.zw,1.f);
    return (length(cross(v,m))/length(v)-g.billes[i].z)*float(kGardeP)/max(2.f*g.cadre.w*g.maille.y,1e-6f);
}
static bool gardeCachee(int i,float loin,constant GardeU& g){return loin<g.devant[i/4][i%4];}
static float gardeLoin(float z01){constexpr float K=12000.f/11998.f;return 2.f*K/max(K-z01,1e-7f);} // de la profondeur du jeu aux cm depuis l'œil
static float3 gardeMain(float2 uv,float3 c,float insiste,float2 marge,float loin,constant GardeU& g){ // « loin » : à combien de cm est ce qu'on voit ici
    float3 main=0.f;
    for(int i=0;i<int(g.nombre);++i){
        if(gardeCachee(i,loin,g))continue;
        const float la=1.f-smoothstep(marge.x,marge.y,gardeBoule(uv,i,g)),tient=max(1.f-g.billes[i].w,.88f*smoothstep(.05f,.69f,insiste));
        if(la>main.x||(la==main.x&&tient<main.y))main=float3(la,tient,0.f);
    }
    const float2 d=abs(uv-g.vitre.xy),dehors=(d-g.vitre.zw)*float2(g.rafale.z,1.f),dedans=(d-g.creux.xy)*float2(g.rafale.z,1.f);
    const float cadre=g.cadre.x*smoothstep(-.004f,-.001f,max(dedans.x,dedans.y))*(1.f-smoothstep(.001f,.004f,max(dehors.x,dehors.y)))
        *smoothstep(.03f,.10f,min(c.g,c.b)-c.r);
    if(cadre<=main.x)return main;
    const float la=max(max(dedans.x,dedans.y),0.f),large=la+max(-max(dehors.x,dehors.y),0.f),travers=abs(2.f*la/max(large,1e-4f)-1.f);
    return float3(cadre,max(insiste,g.cadre.y),(1.f-2.f*smoothstep(.35f,.65f,travers))*min(1.f,.0135f/max(large,1e-4f)));
}
// 1 : quelque chose se tient devant les parois du couloir. La profondeur le dit ; quelques points autour, parce que la perception ondule.
// Ce que la vitre porte n'en est pas : son cadre et la boule sont ci-dessus. Ses jumelles en miroir (Prisme) non plus : leurs traits sont
// translucides, le mur y resterait net au milieu des autres qui filent. Seulement leurs cadres, dans leur épaisseur : un anneau ou un
// obstacle qui traverse le plan de la vitre reste un objet, sinon il s'effacerait un instant sous les yeux, et c'est un éclair.
static bool gardeBande(float2 e,constant GardeU& g){ // e : l'écart au milieu d'une vitre ; entre son bord et celui de son trou
    return max(e.x-g.vitre.z,e.y-g.vitre.w)<.01f&&max(e.x-g.creux.x,e.y-g.creux.y)>-.01f;
}
static float gardeDevant(float2 uv,depth2d<float> profondeur,constant GardeVue& c,constant GardeU& g){
    constexpr sampler pres(filter::nearest,address::clamp_to_edge);
    const float2 pas=g.maille/float(kGardeP)*5.f,portee=float2(c.projection.x/max(c.projection.y,1.f),1.f)*max(c.monde.y,1.f)/c.projection.z;
    const float2 miroir=1.f-c.oeil.xy/(portee*max(g.objets.y,1.f))-g.vitre.xy; // le milieu de la jumelle, de l'autre côté de l'axe du couloir
    int proches=0;for(int i=0;i<int(g.nombre);++i)if(gardeBoule(uv,i,g)<10.f)proches|=1<<i; // la boule toute proche n'est pas un objet non plus
    float s=0.f,lus=0.f;
    for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){
        const float2 q=clamp(uv+float2(x,y)*pas,0.f,1.f),d=(q*2.f-1.f)*portee; // ce que le regard s'écarte par cm de profondeur
        const float z=gardeLoin(profondeur.sample(pres,q));
        const float2 reste=c.monde.xy-abs(c.oeil.xy+d*z); // ce qui le sépare des parois, tout droit
        bool vitre=false;
        if(abs(z-g.objets.y)<6.f){
            const float2 e=abs(q-g.vitre.xy),m=abs(q-miroir);
            vitre=gardeBande(e,g)||(g.objets.x>1.5f&&gardeBande(float2(m.x,e.y),g))||(g.objets.x>2.5f&&(gardeBande(float2(e.x,m.y),g)||gardeBande(m,g)));
        }
        bool boule=false;for(int i=0;proches>>i;++i)boule=boule||((proches>>i&1)&&gardeBoule(q,i,g)<1.5f&&!gardeCachee(i,z,g));
        if(!boule){s+=vitre?0.f:smoothstep(.4f*g.objets.z,g.objets.z,min(reste.x,reste.y));lus+=1.f;}
    }
    return smoothstep(.05f,.55f,s/max(lus,3.f));
}
// Un objet qui insiste : sa lumière reste à moins de « ecart » de celle de la traînée. En dessous de 0,10 rien ne compte comme un éclair,
// et l'on voit toujours l'obstacle venir. Plus clair qu'elle, il s'assombrit ; plus sombre, il laisse passer sa couleur : jamais rien
// au-delà de 1, que l'écran couperait.
static float3 gardeTenir(float3 vrai,float3 plein,float ecart){
    const float a=dot(vrai,kGardeLum),b=dot(plein,kGardeLum),d=abs(a-b),reste=ecart/(ecart+d); // l'écart devient d x reste
    return a>b?vrai*((b+d*reste)/a):mix(vrai,plein,1.f-reste);
}
// Là où l'image rendue insiste encore, plus de rouge saturé : c'est la couleur alors, et non la lumière, qui ferait l'éclair. Sa
// luminance ne change pas (ce que le rouge perd, le vert et le bleu le rendent) : pâlir ne fait donc pas d'éclair non plus.
static float3 gardePalir(float3 c,float force){
    const float manque=.36f*c.r-c.g-c.b;
    return manque>0.f?c+float3(-1.11110f,.3f,.3f)*manque*force:c;
}
// Le cadre contenu : la lumière de la paroi à 0,045 près en moyenne, mais un trait clair entre deux bords sombres. Une case du contrôle
// n'y voit rien passer ; l'œil, lui, ne perd pas sa vitre, sur un décor clair comme sur un sombre.
// Un cadre fait 9 points sur une image de 1024 : sur la plus petite case, de 8, le trait ajoute au plus 0,03. Une main qui secoue l'efface.
static float3 gardeTrait(float3 vrai,float3 paroi,float travers){
    const float a=dot(vrai,kGardeLum),l=dot(gardeTenir(vrai,paroi,.045f),kGardeLum),v=l+max(0.f,min(min(l,1.f-l),.18f))*travers;
    return v<=a?vrai*(v/max(a,1e-4f)):mix(vrai,float3(1.f),(v-a)/max(1.f-a,1e-4f));
}
// La traînée : l'image d'avant s'efface peu à peu sous la nouvelle, point par point. Ce qui en reste est la correction ; a : la lumière
// de l'image du moment, pour reconnaître ses détails. Deux mémoires : celle des parois, où les objets ne s'écrivent pas, et celle de tout.
kernel void gardeTrainee(texture2d<half> scene [[texture(0)]],texture2d<half> lumiere [[texture(1)]],
                         texture2d<half,access::write> correction [[texture(2)]],texture2d<float> forces [[texture(3)]],
                         constant Reglage& r [[buffer(1)]],constant GardeU& g [[buffer(2)]],device const GardeCase* cases [[buffer(4)]],
                         device const half4* memoire [[buffer(7)]],device half4* neuve [[buffer(9)]],
                         device half4* memoireTout [[buffer(12)]],constant GardeVue& vue [[buffer(10)]],depth2d<float> profondeur [[texture(4)]],
                         uint c [[threadgroup_position_in_grid]],uint i [[thread_index_in_threadgroup]]){
    const uint2 taille=g.grille*uint(kGardeP),p=uint2(c%g.grille.x,c/g.grille.x)*uint(kGardeP)+uint2(i%uint(kGardeP),i/uint(kGardeP));
    const half4 m=memoire[p.y*taille.x+p.x];device half4& tout=memoireTout[p.y*taille.x+p.x];
    const float2 forceInsiste=forces.sample(bord,(float2(p)+.5f)/float2(taille)).rg;const float force=saturate(forceInsiste.x),insiste=saturate(forceInsiste.y);
    // Une lecture couvre quatre points de l'image du jeu ; il en faut quatre en pleine définition.
    float3 vrai=0.f;Glyph f;f.pos=0.f;const int n=force>0.f&&scene.get_width()>2*taille.x?2:1;
    for(int k=0;k<n*n;++k){
        f.uv=min((float2(p)+(float2(k%n,k/n)+.5f)/float(n))*g.maille/float(kGardeP),.9999f);
        vrai+=imageFinie(f,scene,lumiere,r);
    }
    vrai/=float(n*n);
    const float2 ici=(float2(p)+.5f)*g.maille/float(kGardeP);
    constexpr sampler pres(filter::nearest,address::clamp_to_edge);const float loin=g.objets.x>.5f?gardeLoin(profondeur.sample(pres,ici)):1e9f;
    const float3 main=gardeMain(ici,vrai,insiste,float2(.5f,2.5f),loin,g),vu=gardeMain(ici,vrai,insiste,float2(0.f,1.f),loin,g); // pour les mémoires, pour l'écran
    const float devant=vu.x<1.f&&g.objets.x>.5f?gardeDevant(ici,profondeur,vue,g):0.f,net=max(main.x,devant),garde=exp(-g.dt/(g.fondu*(1.f+g.objets.w*insiste)*(1.f+.55f*force)));
    const float gardeTout=exp(-g.dt/(.5f*(1.f+force)));
    const bool suite=cases[c].suite>1;
    // Sous un objet, la paroi se complète avec ce qu'on en voit autour, de proche en proche (a : 1 vue, moins si elle est devinée). Laissée
    // telle qu'elle était avant lui, elle réapparaîtrait vieillie : la vitre et la boule laisseraient derrière elles une empreinte. Les traits
    // du couloir filent tous vers le centre de l'image : c'est surtout le long d'eux qu'on regarde, sinon la vitre les couperait en tirets.
    // Secouée, elle repasse sans cesse au même endroit : on regarde alors partout autour, pour un fond plus doux.
    const float su=suite?smoothstep(0.f,.5f,float(m.a)):0.f;float3 paroi=su>.02f?float3(m.rgb):vrai;bool sure=main.x<.5f;
    if(net<.05f){paroi=mix(vrai,paroi,garde*su);neuve[p.y*taille.x+p.x]=half4(half3(paroi),1.h);}
    else{
        const float2 rayon=(ici-.5f)*float2(taille),axe=rayon/max(length(rayon),1.f);
        constexpr float2 autour[8]={float2(8,0),float2(-8,0),float2(14,0),float2(-14,0),float2(0,9),float2(0,-9),float2(5,9),float2(-5,-9)};
        float4 s=0.f;float vue=0.f;
        if(suite)for(int k=0;k<8;++k){
            const float2 a=autour[k];const uint2 q=uint2(clamp(int2(round(float2(p)+axe*a.x+float2(-axe.y,axe.x)*a.y)),int2(0),int2(taille)-1));
            const float4 v=float4(memoire[q.y*taille.x+q.x]);const float w=v.a*v.a*v.a*v.a*(k<4?1.f:mix(.06f,1.f,g.creux.w));s+=float4(v.rgb*w,w);vue=max(vue,v.a);
        }
        if(s.a>1e-6f){paroi=s.rgb/s.a;sure=true;}
        neuve[p.y*taille.x+p.x]=half4(half3(paroi),half(.93f*vue));
    }
    // Tout ce qu'on voit, sauf la boule et le cadre : derrière eux, ce qu'on y voyait avant, un mur ou un anneau, puis peu à peu la paroi.
    const bool connu=tout.a>.5h&&suite;const float3 avant=connu?float3(tout.rgb):paroi;
    const float3 plein=mix(connu?mix(vrai,avant,garde):vrai,mix(paroi,avant,gardeTout),main.x);tout=half4(half3(plein),sure||connu?1.h:0.h);
    const float calme=mix(max(max(insiste,g.creux.w),force),vu.y,vu.x); // une main qui secoue : tout se calme
    // Un objet se compare à cette traînée, où il est encore ; la boule et le cadre aussi : c'est ce qu'on reverra dès qu'ils seront passés.
    const float trait=vu.z*(1.f-g.creux.w);
    float3 tenu=trait!=0.f?gardeTrait(vrai,plein,trait):gardeTenir(vrai,plein,.029f);
    if(vu.x>0.f && trait==0.f){
        // Comprimer la luminance sans imprimer les couleurs de la paroi sur
        // le chrome. Une marge pour les creux et les reflets du studio.
        const float l=dot(vrai,kGardeLum),fond=dot(plein,kGardeLum);
        const float cible=fond+.17f*(l-.34f);
        const float3 ajuste=cible<l?vrai*(max(0.f,cible)/max(.0001f,l)):
            mix(vrai,float3(1.f),saturate((cible-l)/max(.0001f,1.f-l)));
        tenu=mix(tenu,ajuste,vu.x);
    }
    // Même référence de lumière en zone instable quand la profondeur bascule entre paroi et objet.
    const float3 montre=gardePalir(mix(vrai,mix(mix(paroi,tenu,force),mix(vrai,tenu,calme),max(vu.x,devant)),force),force*insiste);
    correction.write(half4(half3(montre-vrai),half(dot(vrai,kGardeLum))),p);
}

// La couleur et la lumière de chaque case de l'image rendue.
kernel void gardeRendu(constant GardeU& g [[buffer(2)]],device const float4* mesure [[buffer(3)]],device const GardeCase* cases [[buffer(4)]],
                       device float4* montree [[buffer(13)]],texture2d<half,access::read> correction [[texture(2)]],uint2 p [[thread_position_in_grid]]){
    const uint c=p.y*g.grille.x+p.x;float3 s=0.f;
    if(cases[c].suite>0)for(uint y=0;y<4;++y)for(uint x=0;x<4;++x)s+=float3(correction.read(p*uint(kGardeP)+uint2(x,y)*2+1).rgb)/16.f;
    montree[c]=mesure[c]+float4(s,dot(s,kGardeLum));
}

fragment half4 etalonner(Glyph f [[stage_in]],texture2d<half> scene [[texture(0)]],texture2d<half> lumiere [[texture(1)]],
                         texture2d<half> correction [[texture(2)]],texture2d<float> forces [[texture(3)]],depth2d<float> profondeur [[texture(4)]],
                         constant Reglage& r [[buffer(1)]],constant GardeU& g [[buffer(3)]]){
    const float3 c=imageFinie(f,scene,lumiere,r);
    const float2 ici=f.uv/(float2(g.grille)*g.maille);
    const float2 force=forces.sample(bord,ici).rg;
    if(g.coupe>.5f||force.x<=0.f)return half4(half3(c),1);
    const float4 lu=float4(correction.sample(bord,ici));
    if(all(lu.rgb==0.f))return half4(half3(c),1);
    constexpr sampler pres(filter::nearest,address::clamp_to_edge);const float loin=g.objets.x>.5f?gardeLoin(profondeur.sample(pres,f.uv)):1e9f;
    const float3 main=gardeMain(f.uv,c,saturate(force.y),float2(0.f,1.f),loin,g);
    const float part=1.f-main.x*(1.f-smoothstep(0.f,.3f,main.y)); // telle quelle, elle garde ses bords au point près
    // Là où la traînée efface un objet, elle efface aussi ses arêtes : sans cela il en resterait un dessin au trait.
    const float trait=(1.f-main.x)*(dot(c,kGardeLum)-lu.a)*smoothstep(.015f,.09f,max3(abs(lu.r),abs(lu.g),abs(lu.b)));
    return half4(half3(clamp(c+part*(lu.rgb-trait),0.f,1.f)),1);
}

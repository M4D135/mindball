// Murs.metal : ce sur quoi la boule rebondit, hors des cloisons du jeu.
//   1. le voile tendu en travers du couloir, là où elle fait demi-tour quand aucun mur ne l'arrête (rideauPixel) ;
//   2. les obstacles, dans la matière de chaque monde (tripSolide), et leurs morceaux quand ils cassent.
// Ajouté à la source du nuanceur après Enfer.metal et Astral.metal, dont il reprend les matières.
// Ici tout est dans le repère du couloir : x à droite, y VERS LE BAS, z profondeur, en cm.

// ── 1. Le voile ──────────────────────────────────────────────────────────────
// On doit le voir AVANT que la boule n'arrive : son bord luit sur les quatre parois (tripLisiere, Trip.metal), sa
// surface est légère, le couloir reste visible derrière. Au choc il répond au point touché, et il est redevenu
// lisse 0,6 s plus tard. En Confort rien n'y bouge : une tache claire vient et s'en va.
constant float RIDEAU_CALME=.60f;
struct RideauPoint {
    float2 xy,demi;   // place dans le plan ; demi-section du couloir
    float2 m;         // depuis le dernier choc, cm
    float  bord;      // jusqu'à la paroi la plus proche, cm
    float  age,vie;   // s depuis ce choc ; ce qu'il en reste, 1 puis 0 (0 : rien)
    float  grain;     // cm par pixel
    float3 regard;
    float  temps,battement;
    float  approche;  // 0..1 : la boule arrive
    bool   calme;
};
// Couleur prémultipliée, opacité.
static float4 rideauPose(float4 dessous,float3 lumiere,float a){return float4(dessous.rgb*(1.f-a)+lumiere,dessous.a+a*(1.f-dessous.a));}
// Le reflet de la boule dans une surface polie : elle vient à sa propre rencontre, et les deux se touchent au choc.
static float2 rideauReflet(float3 oeil,float3 regard,constant TripU& t){
    if(t.boule.w<=0.f||t.boule.z>t.rideau.x)return float2(0.f);
    const float3 vb=float3(t.boule.xy,2.f*t.rideau.x-t.boule.z)-oeil;
    const float le=dot(vb,regard);
    const float3 d=(regard*le-vb)/t.boule.w;
    const float r=length(d),px=t.reglages.y*le/t.boule.w;
    return float2(1.f-smoothstep(1.f-px,1.f+px,r),saturate(.5f-.55f*d.y-.25f*d.x));
}

// Astral : une eau-miroir. Rides lentes ; au choc, des cercles s'écartent.
static float4 rideauAstral(RideauPoint p,float3 oeil,constant TripU& t){
    const float3 vive=astVive(astChakra(t.rideau.x+t.chemin));
    // Pente de l'eau : deux houles croisées, puis les cercles du choc.
    float2 g=float2(0.f);
    if(!p.calme){
        const float a=p.temps*.55f;
        g+=.05f*float2(cos(p.xy.x*.021f+p.xy.y*.013f+a),sin(p.xy.y*.026f-p.xy.x*.011f-a*1.2f));
        g+=.03f*float2(sin(p.xy.x*.047f-p.xy.y*.031f-a*1.7f),cos(p.xy.y*.052f+p.xy.x*.024f+a*1.5f));
    }
    float cercles=0.f;
    if(p.vie>0.f&&!p.calme){
        const float r=length(p.m),front=26.f+560.f*p.age,x=(r-front)/(44.f+60.f*p.age);
        const float onde=exp(-x*x)*p.vie;
        g+=p.m/max(r,1.f)*sin((r-front)*.115f)*onde*.95f;
        cercles=onde*pow(.5f+.5f*cos((r-front)*.115f),3.f);
    }
    // La lumière du bout glisse sur les pentes, en longs reflets horizontaux.
    const float ligne=p.xy.y*.030f+g.y*5.5f+.35f*sin(p.xy.x*.006f+p.temps*.21f);
    const float reflets=pow(.5f+.5f*sin(ligne*3.1f+g.x*6.f),7.f);
    float4 c=float4(0.f);
    c=rideauPose(c,(vive*.030f+float3(.012f,.024f,.050f)),.20f);                                 // le corps de l'eau
    c.rgb+=mix(AST_ARGENT,vive,.25f)*(.075f*reflets+.020f+.10f*saturate(dot(g,float2(-.5f,-.8f))));
    const float2 b=rideauReflet(oeil,normalize(p.regard+float3(g*.045f,0.f)),t);
    c=rideauPose(c,mix(float3(.26f,.32f,.48f),AST_ARGENT*.85f,b.y)*(b.x*.42f),b.x*.42f);
    c.rgb+=mix(AST_ARGENT,AST_CLARTE,.35f)*(.42f*cercles);
    c.rgb+=AST_ARGENT*(.20f*p.vie*exp(-dot(p.m,p.m)/(70.f*70.f)));
    return c;
}
// Prisme : une plaque de cristal. Grandes facettes ; au choc, une étoile de facettes s'allume et s'éteint.
static float4 rideauPrisme(RideauPoint p,float3 oeil,constant TripU& t){
    // Pavage de triangles : trois familles de droites.
    const float pas=118.f;
    const float3 u=float3(p.xy.x*1.1547f,p.xy.x*.57735f+p.xy.y,-p.xy.x*.57735f+p.xy.y)/pas;
    const float3 k=floor(u),f=abs(fract(u)-.5f);
    const float h=tripHash(k.xy+k.z*3.7f+11.f),h2=tripHash(k.zy*1.9f+k.x*5.1f+3.f);
    const float px=p.grain/pas,trait=1.f-smoothstep(.012f+px*.4f,.020f+px*1.3f,.5f-max(f.x,max(f.y,f.z)));
    const float feu=pow(.5f+.5f*sin(6.2832f*(h+p.regard.x*.9f+p.regard.y*.7f)+p.temps*.30f),5.f);
    const float3 teinte=prismeFleur(h2*.55f+.05f+t.rideau.x*.00006f);
    float4 c=float4(0.f);
    c=rideauPose(c,teinte*(.035f+.060f*h),.15f+.07f*h);
    c.rgb+=mix(teinte,float3(.80f,.92f,1.f),.45f)*(.13f*feu+(.04f+.10f*h2)*trait);
    const float2 b=rideauReflet(oeil,normalize(p.regard+float3((h-.5f)*.030f,(h2-.5f)*.030f,0.f)),t);
    c=rideauPose(c,mix(float3(.24f,.32f,.50f),float3(.75f,.88f,1.f),b.y)*(b.x*.38f),b.x*.38f);
    if(p.vie>0.f&&!p.calme){
        const float r=length(p.m),tour=atan2(p.m.y,p.m.x)*(12.f/6.2831853f)+.3f,s=floor(tour),v=abs(fract(tour)-.5f);
        const float long_=(150.f+190.f*tripHash(float2(s,7.f+t.rideau.w)))*(1.f-exp(-9.f*p.age));
        const float dedans=smoothstep(long_+6.f,long_-10.f,r*(1.f+.9f*v));
        const float rang=floor(r/62.f),clair=tripHash(float2(s+31.f,rang+t.rideau.w*1.7f));
        const float arete=exp(-pow((.5f-v)*r*.5236f/max(2.2f,p.grain),2.f))+exp(-pow((abs(fract(r/62.f)-.5f)-.5f)*62.f/max(2.f,p.grain),2.f));
        c.rgb+=mix(prismeSpectre(s/12.f+.1f*rang)*.8f+.2f,float3(.86f,.95f,1.f),.55f)*(dedans*p.vie*(.10f+.34f*clair*clair+.40f*min(arete,1.f)));
        c.rgb+=float3(.85f,.94f,1.f)*(.26f*p.vie*exp(-dot(p.m,p.m)/(52.f*52.f)));
    }
    return c;
}
// Dub : la grande membrane d'une enceinte. Elle pompe sur la basse ; au choc elle s'enfonce, et un anneau de poussière s'en va.
static float4 rideauDub(RideauPoint p,constant TripU& t){
    const float R=.955f*min(p.demi.x,p.demi.y);
    const float recul=p.vie>0.f&&!p.calme?p.vie*cos(p.age*17.f):0.f;                              // une seule poussée, vite amortie
    const float r=length(p.xy)/R*(1.f-.018f*p.battement+.030f*recul),px=p.grain/R;
    const float2 vers=p.xy/max(length(p.xy),1.f);
    const float jour=.55f-.45f*vers.y;                                                          // la lumière vient du haut
    float4 c=float4(0.f);
    if(r>1.06f){
        // Autour, la façade : du bois sombre, à peine posé.
        c=rideauPose(c,float3(.050f,.030f,.014f),.20f);
    }else if(r>.86f){
        // La suspension de caoutchouc : un boudin qui prend la lumière.
        const float b=(r-.96f)/.10f,rond=sqrt(max(0.f,1.f-b*b));
        c=rideauPose(c,kDubOr*(.070f*rond+.16f*pow(rond,3.f)*smoothstep(-.2f,.7f,-b*vers.y+.25f)),.34f*rond);
    }else if(r>.27f){
        // Le cône : des nervures fines, plus sombre vers le fond.
        const float n=pow(.5f+.5f*cos(r*R*.30f),6.f)*(1.f-smoothstep(2.f,7.f,p.grain));
        c=rideauPose(c,kDubOr*((.020f+.075f*r)*(1.15f-jour)+.050f*n),.24f);
    }else{
        const float b=r/.27f,rond=sqrt(max(0.f,1.f-b*b));
        c=rideauPose(c,float3(1.f,.74f,.42f)*(.055f+.13f*rond*jour+.10f*smoothstep(.86f,.97f,b)),.36f);
    }
    c.rgb+=kDubOr*(.18f*(exp(-pow((r-1.06f)/max(.008f,px),2.f))+.8f*exp(-pow((r-.86f)/max(.006f,px),2.f))));
    if(p.vie>0.f){
        const float d=length(p.m);
        c.rgb+=float3(1.f,.72f,.40f)*(.24f*p.vie*exp(-d*d/(78.f*78.f)));
        if(!p.calme){
            // L'anneau de poussière : des grains d'or chassés du point touché.
            const float front=34.f+430.f*p.age,x=(d-front)/(16.f+46.f*p.age);
            float grains=0.f;
            for(int i=0;i<2;++i){
                const float C=i==0?17.f:10.f;const float2 q=p.m*(1.f-.25f*p.age)/C+t.rideau.w*7.3f+float(i)*31.f,k=floor(q);
                const float a=tripHash(k),b2=tripHash(k+19.7f),R2=(.06f+.13f*b2)*C;
                const float e=length((q-k-.25f-.5f*float2(a,tripHash(k+5.3f)))*C);
                grains+=step(.35f,a)*(1.f-smoothstep(R2,R2+max(p.grain,1.f),e))*(.5f+.8f*b2);
            }
            c=rideauPose(c,float3(1.f,.80f,.50f)*(exp(-x*x)*(.70f*grains+.045f)*p.vie),.10f*exp(-x*x)*p.vie);
        }
    }
    return c;
}
// Enfer : une peau tendue. La lanterne l'éclaire ; au choc elle se creuse, puis une main ou un visage pousse derrière.
static float rideauPeau(float2 xy,RideauPoint p,constant TripU& t,thread float& creux){
    creux=0.f;
    const float2 q=xy*.012f;
    float h=17.f*mc_fbm(q+4.f,3)+.7f*pow(1.f-abs(2.f*mc_bruit(xy*float2(.016f,.021f)+9.f)-1.f),9.f); // bosses et veines
    // Tirée vers les parois : des plis partent du bord.
    const float2 b=p.demi-abs(xy);
    const float tord=1.5f*mc_bruit(xy*.02f);
    h+=6.f*(sin(xy.y*.115f+tord)*exp(-b.x/50.f)*saturate(b.y/60.f)+sin(xy.x*.115f+tord)*exp(-b.y/50.f)*saturate(b.x/60.f));
    if(p.vie<=0.f||p.calme)return h;
    const float2 m=xy-t.choc.xy;
    const float d2=dot(m,m);
    h-=34.f*exp(-p.age*9.f)*exp(-d2/(66.f*66.f));                                                 // le creux du choc
    // Ce qui est derrière pousse là où elle a touché, puis se retire.
    const float pousse=smoothstep(.03f,.17f,p.age)*smoothstep(RIDEAU_CALME,.34f,p.age);
    if(pousse>.002f&&d2<270.f*270.f){
        const bool main=fmod(t.rideau.w,2.f)>.5f;
        const float2 l=float2(m.x,-m.y)/(main?122.f:138.f);
        float c2=0.f;
        const float forme=main?mc_main(l+float2(0.f,.15f),.25f)*82.f:max(mc_visage(l,.55f,1.f,c2)+.12f,0.f)*118.f;
        const float bout=smoothstep(270.f,190.f,sqrt(d2));
        h+=forme*pousse*bout;creux=c2*pousse*bout;
    }
    return h;
}
static float4 rideauEnfer(RideauPoint p,float3 oeil,constant TripU& t){
    float creux=0.f,rien=0.f;
    const float e=max(1.4f,.8f*p.grain);
    const float h=rideauPeau(p.xy,p,t,creux);
    const float2 g=float2(rideauPeau(p.xy+float2(e,0.f),p,t,rien),rideauPeau(p.xy+float2(0.f,e),p,t,rien))-h;
    const float3 n=normalize(float3(-g/e,-1.f));                                                 // elle nous fait face
    const float veine=smoothstep(.60f,.92f,1.f-abs(2.f*mc_bruit(p.xy*float2(.017f,.013f)+2.f)-1.f));
    const float3 peau=mix(float3(.36f,.245f,.190f),float3(.17f,.045f,.050f),.62f*veine)*(1.f-.55f*creux);
    const MC_Matiere m=mc_vernis(n,peau,.52f,.45f,.9f,1.f-.7f*creux);
    float4 c=float4(0.f,0.f,0.f,.45f);
    if(t.boule.w>0.f&&t.lanterne>.002f){
        const float3 L=t.boule.xyz-float3(p.xy,t.rideau.x-max(h,0.f)),V=-p.regard;
        const float d=max(length(L),1.f);
        c.rgb+=enferEclairer(m,V,L/d,max(d-t.boule.w,0.f)+26.f,ENFER_FORCE*t.lanterne*t.feu.x)*.27f;
    }
    // Ce qui pousse derrière prend une lumière rasante : on le reconnaît d'un coup d'œil.
    if(p.vie>0.f&&!p.calme){
        const float la=smoothstep(.03f,.15f,p.age)*smoothstep(RIDEAU_CALME,.36f,p.age)*smoothstep(290.f,170.f,length(p.m));
        const float pente=clamp(dot(g/e,float2(.55f,.80f)),-1.2f,1.2f);
        c.rgb=max(c.rgb*(1.f-.45f*la*saturate(-pente)-.35f*la*creux)+float3(.20f,.165f,.150f)*(la*saturate(pente)),0.f);
    }
    // Une lueur froide passe au travers, même quand la boule est loin : la peau se devine tout de suite.
    const float fond=(.55f+.45f*n.y*-1.f)*(.60f+.40f*veine);
    c.rgb+=float3(.016f,.015f,.017f)*fond+float3(.085f,.030f,.026f)*(exp(-p.bord/60.f)*.45f);
    c.rgb*=.55f+.75f*smoothstep(-.35f,.45f,-n.y*1.2f-n.x*.8f);
    if(p.vie>0.f&&p.calme)c.rgb+=float3(.10f,.09f,.09f)*p.vie*exp(-dot(p.m,p.m)/(80.f*80.f));
    return c;
}

fragment half4 rideauPixel(Sortie v [[stage_in]],constant Camera& c [[buffer(2)]],constant TripU& t [[buffer(10)]]){
    if(v.normal.z>-.5f)discard_fragment();                       // une seule face
    const float3 oeil=c.oeil.xyz;
    const float force=t.rideau.y*t.rideau.y*(3.f-2.f*t.rideau.y)*(tripAvant(t)>0?1.f-tripQuitte(v.monde,oeil.z,t):1.f);
    if(force<=.002f)discard_fragment();
    RideauPoint p;
    const float dist=distance(v.monde,oeil);
    p.xy=v.monde.xy;p.demi=c.monde.xy;p.m=p.xy-t.choc.xy;p.regard=(v.monde-oeil)/dist;
    p.bord=min(p.demi.x-abs(p.xy.x),p.demi.y-abs(p.xy.y));
    p.age=t.rideau.z;
    const float reste=p.age<0.f?0.f:saturate(1.f-p.age/RIDEAU_CALME);
    p.calme=t.confort>.5f;
    p.vie=reste*reste*(p.calme?smoothstep(0.f,.12f,p.age):smoothstep(0.f,.035f,p.age));
    p.grain=t.reglages.y*dist;p.temps=p.calme?0.f:t.horloge;p.battement=p.calme?0.f:t.battement;
    p.approche=t.boule.w>0.f?saturate(1.f-(t.rideau.x-t.boule.z)/700.f):0.f;
    const float n=tripNiveau(v.monde,oeil.z,t,150.f).x,k=saturate(n);
    float4 r=float4(0.f);
    if(k<.999f)r=rideauAstral(p,oeil,t)*(1.f-k);
    if(k>.001f)r+=(tripPrisme(t)?rideauPrisme(p,oeil,t):tripEnfer(t)?rideauEnfer(p,oeil,t):rideauDub(p,t))*k;
    // Là où elle va toucher, il s'éclaire un peu avant qu'elle n'arrive.
    if(t.boule.w>0.f&&p.approche>0.f&&!tripEnfer(t)){
        const float2 vb=p.xy-t.boule.xy;
        r.rgb+=tripLisiereTeinte(k,t)*(.11f*p.approche*p.approche*exp(-dot(vb,vb)/(95.f*95.f)));
    }
    // Le bord : un trait clair le long des quatre parois, et ce qu'il éclaire.
    const float trait=exp(-pow(max(p.bord-1.5f,0.f)/max(3.2f,1.3f*p.grain),2.f));
    r=rideauPose(r,tripLisiereTeinte(k,t)*(.62f*trait+.11f*exp(-p.bord/34.f)),.55f*trait);
    // Très monté, le trip charge l'image : le voile garde sa place, sans plus.
    r.rgb*=(1.f-.45f*t.penombre)*(1.f-smoothstep(4.4f,5.f,n));
    return half4(half4(r)*half(force));
}

// ── 2. Les obstacles ─────────────────────────────────────────────────────────
// Les volumes du jeu (boule, bloc, cylindre, cône, pyramide), chacun dans la matière du monde où il est :
// solide de géométrie sacrée, cristal taillé, enceinte ou bobine, crâne, os ou poche de chair. Ils sont toujours plus
// clairs au bord que ce qu'il y a derrière eux. Un morceau d'obstacle cassé (quoi.z = 1) garde la même matière.
struct Solide {
    float3 local,u;   // place dans l'objet : en cm ; de -1 à 1 sur chaque axe
    float3 nl;        // normale, dans le repère de l'objet
    float3 taille,angles;
    int    forme;     // scene::Forme : 0 boule, 2 cylindre, 3 cône, 4 pyramide, autre : bloc
    float  graine;
    bool   morceau;
};
static float3 solideRetour(float3 p,float3 a){ // l'inverse de « tourner »
    const float3 c=cos(a),s=sin(a);
    p=float3(c.z*p.x+s.z*p.y,-s.z*p.x+c.z*p.y,p.z);
    p=float3(c.y*p.x-s.y*p.z,p.y,s.y*p.x+c.y*p.z);
    return float3(p.x,c.x*p.y+s.x*p.z,-s.x*p.y+c.x*p.z);
}
// Le plan de la face où l'on est, en cm.
static float2 solidePlan(Solide s){
    const float3 a=abs(s.nl);
    return a.z>max(a.x,a.y)?s.local.xy:a.x>a.y?s.local.zy:s.local.xz;
}
// Distance à l'arête la plus proche d'un bloc, en cm (grande pour une forme ronde).
static float solideArete(Solide s){
    if(s.forme==0||s.forme==2||s.forme==3)return 1e3f;
    const float3 d=(1.f-abs(s.u))*.5f*s.taille;
    const float petit=min(d.x,min(d.y,d.z)),grand=max(d.x,max(d.y,d.z));
    return s.forme==4?max(d.y<d.z?min(d.x,d.z):petit,0.f):max(d.x+d.y+d.z-petit-grand,0.f);
}
// Astral : un volume de lumière laiteuse, la fleur de vie gravée dessus.
static float3 solideAstral(Solide s,TripPoint p,constant TripU& t){
    const float3 vive=astVive(astChakra(p.repos.z+p.chemin));
    const float face=saturate(-dot(p.regard,p.normale)),haut=.5f-.5f*p.normale.y;
    const float3 lait=mix(AST_ARGENT,AST_CLARTE,.30f+.45f*haut);
    const float cote=saturate(dot(p.normale,normalize(float3(-.55f,-.70f,-.45f))));           // la lumière vient d'en haut à gauche
    float3 c=lait*(.030f+.150f*cote*cote)+vive*(.030f+.060f*(1.f-haut));
    // La fleur de vie : des cercles égaux dont chacun passe par le centre de ses voisins.
    const float R=s.morceau?13.f:.27f*min(s.taille.x,s.taille.y);
    const float2 q=solidePlan(s)/R;
    const float2 b=float2(q.x-q.y*.57735f,q.y*1.1547f),k=floor(b);
    float d=1.f;
    for(int i=-1;i<=2;++i)for(int j=-1;j<=2;++j){
        const float2 o=k+float2(i,j),m=q-float2(o.x+.5f*o.y,.8660254f*o.y);
        d=min(d,abs(length(m)-1.f));
    }
    const float g=p.grain/R,trait=exp(-pow(d/max(.045f,.8f*g),2.f))*min(1.f,.075f/max(g,.02f));
    // Quand il file sous l'œil, le dessin fond dans sa moyenne : le solide devient laiteux, ses arêtes s'adoucissent.
    const float flou=.8f*p.file,vif=1.f-.7f*p.file;
    c=c*(1.f-.35f*mix(exp(-d*7.f),.52f,flou))+mix(AST_CLARTE,float3(1.f),.25f)*((.20f+.34f*cote)*mix(min(trait,1.f),.44f,flou));
    const float bord=solideArete(s);
    c+=mix(AST_CLARTE,AST_ARGENT,.4f)*(.62f*vif*exp(-bord/max(2.6f,1.2f*p.grain))+.10f*exp(-bord/16.f));
    c+=mix(AST_ARGENT,vive,.25f)*(.62f*mix(1.f,vif,.5f)*pow(1.f-face,2.6f));
    return c*(.94f+.06f*sin(p.horloge*1.3f+s.graine*40.f));
}
// Prisme : un cristal taillé. La normale est celle de grandes facettes.
static float3 solidePrisme(Solide s,TripPoint p,texture2d<float> hdr){
    float3 nf=s.nl;float2 id=float2(0.f);float arete=1e3f;
    if(s.forme==0||s.forme==2||s.forme==3){
        // L'axe de la taille est penché : on ne voit jamais une rosace de face.
        const float3 biais=s.forme==0?float3(.95f,.50f+1.5f*s.graine,0.f):float3(0.f);
        const float3 nt=tourner(s.nl,biais);
        const float tour=atan2(nt.y,nt.x)*(8.f/6.2831853f),el=asin(clamp(nt.z,-1.f,1.f))*(5.f/3.1415927f);
        const float decale=fmod(abs(floor(el+.5f)),2.f)*.5f;
        const float a=floor(tour+decale)+.5f-decale,e=floor(el+.5f);
        id=float2(a,e);
        const float an=a*6.2831853f/8.f,en=e*3.1415927f/5.f;
        nf=solideRetour(float3(cos(an)*cos(en),sin(an)*cos(en),sin(en)),biais);
        if(s.forme==2&&abs(s.nl.z)>.7f){                        // le bout d'un cylindre : une table et sa couronne
            const float r=length(s.u.xy),t8=atan2(s.u.y,s.u.x)*(8.f/6.2831853f),a8=(floor(t8)+.5f)*6.2831853f/8.f;
            const float pan=r*cos((fract(t8)-.5f)*6.2831853f/8.f);
            const bool table=pan<.56f;
            id=table?float2(9.f,1.f):float2(floor(t8),2.f);
            nf=table?float3(0.f,0.f,sign(s.nl.z)):normalize(float3(cos(a8)*.75f,sin(a8)*.75f,sign(s.nl.z)));
            arete=min(abs(pan-.56f),table?1.f:abs(abs(fract(t8)-.5f)-.5f)*r*.785f)*.5f*min(s.taille.x,s.taille.y);
        }else{
            const float2 f=float2(abs(fract(tour+decale)-.5f),abs(fract(el+.5f)-.5f));
            arete=min((.5f-f.x)*.785f*max(length(nt.xy),.1f),(.5f-f.y)*.628f)*.5f*min(s.taille.x,s.taille.y);
        }
    }else{
        // Un bloc : chaque face est une table bordée de biseaux.
        const float3 a=abs(s.nl);
        const float2 h=a.z>max(a.x,a.y)?s.taille.xy:a.x>a.y?s.taille.zy:s.taille.xz;
        const float2 q=solidePlan(s),d=.5f*h-abs(q);
        const float large=.24f*min(h.x,h.y);
        const bool biseau=min(d.x,d.y)<large;
        const float2 vers=d.x<d.y?float2(sign(q.x),0.f):float2(0.f,sign(q.y));
        if(biseau)nf=normalize(s.nl+.62f*(a.z>max(a.x,a.y)?float3(vers,0.f):a.x>a.y?float3(0.f,vers.y,vers.x):float3(vers.x,0.f,vers.y)));
        id=biseau?vers+3.f:float2(1.f);
        arete=min(min(abs(min(d.x,d.y)-large),min(d.x,d.y)),biseau?abs(d.x-d.y)*.7071f:1e3f);
    }
    const float3 N=normalize(tourner(nf,s.angles));
    const float h=tripHash(id*3.1f+s.graine*17.f),face=max(-dot(p.regard,N),.03f);
    const float fresnel=.06f+.94f*pow(1.f-face,4.f);
    const float3 r=reflect(p.regard,N),d=refract(p.regard,N,1.f/1.5f);
    const float3 teinte=prismeFleur(.03f+.30f*h+s.graine*.7f);
    // Le feu de la pierre : ce que la culasse renvoie, décalé d'une couleur à l'autre.
    float3 feu;
    for(int i=0;i<3;++i)feu[i]=pow(.5f+.5f*sin(6.2832f*(h+(1.7f+.10f*float(i))*d.z+1.3f*d.x+1.1f*d.y+.42f*dot(s.u,float3(h-.5f,.7f-h,.3f)*2.f))+p.temps*.35f+float(i)*.5f),3.f);
    const float cote=saturate(dot(N,normalize(float3(-.55f,-.70f,-.45f))));
    float3 c=teinte*(.030f+.22f*cote*cote)+feu*mix(float3(1.f),teinte*2.2f,.85f)*(.05f+.20f*h);
    c+=prismeCouloir(p.repos,r,p.demi,p.temps)*(.14f+.55f*fresnel)+min(neons(hdr,r,1.5f),float3(1.3f))*(.05f+.35f*fresnel);
    c+=float3(.80f,.92f,1.f)*((.16f+.40f*cote)*exp(-pow(arete/max(1.2f,.7f*p.grain),2.f)));
    const float fuite=1.f-saturate(-dot(p.regard,p.normale));
    return c+float3(.62f,.82f,1.f)*(.50f*pow(fuite,3.f)+.34f*exp(-solideArete(s)/max(1.8f,.9f*p.grain)));
}
// Dub : les blocs sont des enceintes, les formes rondes des haut-parleurs et des bobines de cuivre.
static float3 solideDub(Solide s,TripPoint p){
    DubMatiere m;
    float pli=0.f;
    const float nuit=dubNuit(p);
    const bool devant=s.nl.z<-.55f,rond=s.forme==0||s.forme==2||s.forme==3;
    const float R=(rond?.5f:.41f)*min(s.taille.x,s.taille.y);
    const float2 vers=s.local.xy/max(length(s.local.xy),.5f);
    const float r=length(s.local.xy)/R*(1.f-.05f*p.battement);
    float bord=0.f,chaud=0.f;
    if((devant||s.forme==0&&s.nl.z<-.2f)&&r<1.f&&s.forme!=4&&!s.morceau){
        // Le haut-parleur : cercle de laiton, suspension, cône, pastille.
        const float px=p.grain/R;
        float3 pente=float3(0.f);
        if(r>.90f){m.teinte=float3(.62f,.43f,.20f);m.rude=.22f;m.cire=1.8f;pente.xy=vers*(r-.95f)*9.f;}
        else if(r>.72f){const float b=(r-.81f)/.09f;m.teinte=float3(.085f,.075f,.065f);m.rude=.45f;m.cire=.8f;pente.xy=vers*b*.9f;}
        else if(r>.27f){m.teinte=float3(.26f,.165f,.085f)*(.80f+.20f*cos(r*R*1.1f)*(1.f-smoothstep(.02f,.06f,px)));m.rude=.55f;m.cire=.5f;pente.xy=-vers*.62f;}
        else{m.teinte=float3(.66f,.46f,.22f);m.rude=.25f;m.cire=1.6f;pente.xy=vers*(r/.27f)*.8f;}
        m.n=normalize(p.normale+tourner(pente,s.angles));
        chaud=.10f*exp(-pow((r-.90f)/.05f,2.f))+.05f*p.battement*(1.f-r);
    }else if(rond){
        // La bobine : du fil de cuivre serré.
        const float pas=s.morceau?3.5f:6.5f,x=(s.forme==0?s.local.z*.8f+s.local.y*.2f:s.local.z)/pas,f=fract(x)-.5f,net=1.f-smoothstep(.25f,.6f,p.grain/pas);
        m.teinte=mix(float3(.52f,.255f,.115f),float3(.70f,.38f,.18f),tripHash(float2(floor(x),3.f)))*(1.f-.45f*net*smoothstep(.30f,.5f,abs(f)));
        m.n=normalize(p.normale+tourner(float3(0.f,0.f,f*1.5f*net),s.angles));
        m.rude=.28f;m.cire=1.9f;
    }else{
        // Le caisson : noyer clair, arêtes de laiton.
        const float2 q=solidePlan(s);
        m.teinte=dubBois(q.yx,.31f+s.graine,p.grain,pli)*1.35f+float3(.150f,.086f,.034f);
        m.n=normalize(p.normale+float3(pli*.03f));m.rude=.26f;m.cire=1.f;
        bord=exp(-pow(solideArete(s)/max(3.f,1.1f*p.grain),2.f));
        m.teinte=mix(m.teinte,float3(.70f,.48f,.23f),bord*.85f);
    }
    float3 c=dubEclairer(p,m,nuit)*mix(1.10f,1.45f,nuit);
    const float fuite=1.f-saturate(-dot(p.regard,p.normale));
    c+=kDubOr*(.30f*pow(fuite,3.f)+chaud+.10f*bord);
    return c;
}
// Enfer : crânes (les boules), paquets d'os (les blocs), poches de chair (cylindres et cônes).
static float3 solideEnfer(Solide s,TripPoint p,constant TripU& t){
    const float3 lieu=s.local+s.graine*float3(431.f,277.f,113.f);
    const float temps=p.calme>.5f?0.f:p.horloge;
    MC_Matiere m;float lueur=0.f;
    if(s.forme==0&&!s.morceau){
        const float H=.5f*s.taille.y,e=max(.014f,.8f*p.grain/H);
        const float2 q=float2(s.local.x*(s.taille.y/s.taille.x),-s.local.y)/H*1.02f;
        float creux=0.f,x=0.f;
        const float devant=smoothstep(-.10f,-.50f,s.nl.z);
        const float h=mc_visage(q,.35f,0.f,creux);
        const float2 g=(float2(mc_visage(q+float2(e,0.f),.35f,0.f,x),mc_visage(q+float2(0.f,e),.35f,0.f,x))-h)/e;
        const float3 nn=normalize(p.normale+tourner(float3(-g.x,g.y,0.f)*.75f*devant*smoothstep(1.02f,.80f,length(q)),s.angles));
        m=mc_matiere_os(lieu,nn,temps);
        m.couleur=max(m.couleur,float3(.20f,.165f,.120f))*mix(1.35f,.05f,smoothstep(.22f,.75f,creux)*devant);
        m.creux=1.f-.92f*smoothstep(.15f,.70f,creux)*devant;
        // Une braise au fond des orbites.
        lueur=devant*smoothstep(.80f,1.f,creux)*exp(-pow(length(float2(abs(q.x)-.27f,q.y-.13f))/.060f,2.f));
    }else if(s.forme==2||s.forme==3){
        const float2 q=solidePlan(s)*.05f+s.graine*19.f;
        const float gros=mc_fbm(q,3),veine=smoothstep(.62f,.95f,1.f-abs(2.f*mc_bruit(q*1.3f+3.f)-1.f));
        const float bat=.5f+.5f*sin(temps*2.1f+s.graine*30.f);
        const float3 nn=mc_gratter(lieu/15.f,p.normale,.42f);
        m=mc_vernis(nn,mix(float3(.46f,.150f,.120f),float3(.24f,.040f,.060f),.75f*veine)*(.75f+.5f*gros),.34f,.95f,1.f,.55f+.45f*gros);
        lueur=.10f*bat*(1.f-veine)*gros;
    }else{
        // Des os longs, couchés les uns sur les autres.
        const float2 q=solidePlan(s)+s.graine*70.f;
        const float pas=s.morceau?11.f:25.f,ligne=q.y/pas+.16f*sin(q.x*.045f+s.graine*50.f),rang=floor(ligne),v=fract(ligne)*2.f-1.f;
        const float z=q.x/(4.6f*pas)+tripHash(float2(rang,5.f)),bout=abs(fract(z)-.5f)*2.f;
        const float large=mix(.58f,1.02f,smoothstep(.66f,.92f,bout)),w=v/large,plein=1.f-smoothstep(.86f,1.02f,abs(w));
        const float a=clamp(w,-.96f,.96f);
        const float3 axe=abs(s.nl.y)>.6f?float3(0.f,0.f,1.f):float3(0.f,1.f,0.f);
        const float3 nn=normalize(p.normale*sqrt(1.f-a*a)+tourner(axe,s.angles)*a*.85f);
        m=mc_matiere_os(lieu*.8f+rang*13.f,nn,temps);
        m.couleur=mix(float3(.045f,.008f,.007f),max(m.couleur,float3(.17f,.140f,.100f))*1.25f,plein);
        m.creux=mix(.15f,1.f,plein)*(1.f-.5f*smoothstep(.93f,1.f,bout));
    }
    float3 c=float3(0.f);
    if(p.rayon>0.f&&p.lanterne>.002f){
        const float3 L=p.boule-p.repos;const float d=max(length(L),1.f);
        c+=enferEclairer(m,-p.regard,L/d,max(d-p.rayon,0.f),ENFER_FORCE*p.lanterne*p.feu);
    }
    // Loin de la boule, un liseré froid garde leur silhouette.
    const float fuite=1.f-saturate(-dot(p.regard,p.normale));
    c+=m.couleur*float3(.16f,.19f,.23f)*(.40f+.60f*saturate(-m.normale.y))*m.creux;
    c+=float3(.100f,.125f,.150f)*(.95f*pow(fuite,2.2f)+.55f*exp(-solideArete(s)/max(3.f,p.grain)));
    return c+float3(.75f,.16f,.06f)*lueur*.55f;
}

// Un obstacle, ou un de ses morceaux. Appelé par Jeu.metal (matière 3) à la place de la matière du jeu.
float3 tripSolide(float3 monde,float3 normale,float3 oeil,float2 demi,float3 centre,float3 taille,float3 angles,float3 quoi,
                  constant TripU& t,texture2d<float> hdr){
    TripPoint p;
    const float3 versPoint=monde-oeil;
    const float dist=max(length(versPoint),1.f);
    if(dot(versPoint,normale)>0.f)normale=-normale;               // la pyramide et le cône du jeu ont des faces tournées vers le dedans
    const float2 etat=tripNiveau(monde,oeil.z,t,150.f);
    const float n=etat.x;const bool calme=t.confort>.5f;
    p.repos=monde;p.normale=normale;p.regard=versPoint/dist;p.demi=demi;p.distance=dist;p.bord=0.f;
    float3 rien;
    if(tripPasPose(monde,oeil.z,demi,t,rien))return rien;
    const bool enVol=n>4.995f&&!calme;
    const float aube=enVol?0.f:tripAube(n,t);
    const float loin=!enVol&&n<4.9f?astralLointain(dist):0.f;
    float3 ailleurs=float3(0.f);
    if(enVol||aube>0.f||(n>4.f&&!calme)||(loin>.001f&&n>3.f))ailleurs=tripAilleurs(p.regard,t);
    if(enVol)return ailleurs*tripOmbreBoule(p.regard,dist,oeil,t,n);
    p.temps=calme?0.f:t.temps;p.battement=calme?0.f:t.battement;p.mesure=calme?0.f:t.mesure;p.niveau=n;p.crete=etat.y;p.sorte=4;
    p.grain=t.reglages.y*dist/max(abs(dot(p.regard,normale)),.30f);
    p.oeil=oeil;p.boule=t.boule.xyz;p.rayon=t.boule.w;p.lanterne=t.lanterne;p.feu=t.feu.x;p.chose=t.chose;
    p.chemin=t.chemin;p.horloge=t.horloge;p.calme=t.confort;p.file=tripFile(dist,t);
    Solide s;
    s.angles=angles;s.taille=max(taille,float3(1.f));
    s.local=solideRetour(monde-centre,angles);s.u=2.f*s.local/s.taille;s.nl=normalize(solideRetour(normale,angles));
    s.forme=int(quoi.x+.5f);s.graine=quoi.y;s.morceau=quoi.z>.5f;
    const float k=aube>0.f?0.f:saturate(n);
    float3 c=k<.9995f?solideAstral(s,p,t):float3(0.f);
    if(k>.0005f)c=mix(c,tripPrisme(t)?solidePrisme(s,p,hdr):tripEnfer(t)?solideEnfer(s,p,t):solideDub(s,p),k);
    // La cassure garde la couleur locale sans le reflet vif de la bille.
    if(s.morceau)c*=.62f/(1.f+max(c.r,max(c.g,c.b))*.8f);
    else if(etat.y>.0005f&&!calme)c*=1.f+.30f*etat.y;
    if(aube>0.f)c=mix(c,ailleurs,aube);
    else if(n>4.f&&!calme)c=mix(c,ailleurs,smoothstep(4.55f,5.f,n));
    if(loin>.001f)c=mix(c,tripBoutAvec(p.regard,n,ailleurs,t),loin);
    if(!tripEnfer(t))c*=tripOmbreBoule(p.regard,dist,oeil,t,max(n,.6f));
    if(tripAvant(t)>0){
        float pointe=0.f;
        const float ecart=tripEcartPose(monde,oeil.z,demi,t,pointe);
        c=tripBordPose(c,ecart,pointe,monde,demi,t);
    }
    if(n>.0005f){const float exces=max(0.f,c.r-.55f*(c.r+c.g+c.b));c.gb+=exces*1.1f+.004f*step(.0001f,exces);}
    return tripPenombre(max(c,0.f),t.penombre*.72f,t);
}

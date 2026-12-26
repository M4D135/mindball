// Dub.metal : le moment calme. Image du trip « Dub ».
//
// Ce fichier est ajouté à la source du nuanceur du jeu au chargement. Pour le
// reprendre sans recompiler : copier Dub.metal dans un dossier, le modifier,
// puis lancer le jeu avec RICOCHEY_TRIP_NUANCEURS=<ce dossier>.
//
// Repère : x à droite, y VERS LE BAS, z profondeur, en centimètres.
// TripPoint et les outils communs sont décrits dans Trip.metal.
//
// L'idée : un salon d'écoute en bois, à la fin du jour. Un soleil bas passe à
// travers une pergola et des feuilles, par le haut et par la droite. La nuit
// vient au niveau 4 : la lune se lève du même côté, le plafond ne garde que ses
// poutres, la toile des murs s'ouvre sur les haut-parleurs.
//   1 la lumière   couleur d'origine baignée d'or et d'ombre verte
//   2 la matière   noyer ciré en chevrons, murs tendus de toile, lattes au plafond
//   3 la forme     la toile et les bois respirent lentement, avec la basse
//   4 le lieu      murs d'enceintes (vrai creux), pergola, nuit, brume
//   5 l'envol      mer de nuages, lune, tours d'enceintes au loin
//
// Les cinq fonctions appelées par Trip.metal gardent leurs signatures. Pas de
// fwidth : les bords s'adoucissent avec p.grain (cm par pixel) ou « pixel ».

constant float3 kDubSoleil=float3(.560f,-.480f,.675f);   // direction vers le soleil (unitaire)
constant float3 kDubLune=float3(.2794f,-.2328f,.9315f);  // direction vers la lune (unitaire)
constant float3 kDubOr=float3(1.00f,.65f,.33f);          // lampes des arêtes du plafond
constant float kDubCase=260.f;                           // cm : une enceinte par case
constant float kDubCadre=21.f;                           // cm : largeur du cadre de bois d'une case

// ------------------------------------------------------------------ lumière

static float dubNuit(TripPoint p){return smoothstep(3.f,4.f,p.niveau);}

// Le soleil passe entre les poutres d'une pergola, puis dans des feuilles qui
// bougent à peine. flou : demi-largeur du bord des taches.
static float dubFeuilles(float3 q,float2 demi,float temps,float grain){
    const float t=(q.y+demi.y+260.f)/(-kDubSoleil.y);
    const float2 h=q.xz+kDubSoleil.xz*t;
    const float flou=.045f+grain/260.f;
    const float f=abs(fract(h.y/520.f)-.5f);                       // 0 au milieu d'un jour
    const float poutre=1.f-smoothstep(.36f-flou,.36f+flou,f);
    if(poutre<=.002f)return 0.f;
    const float2 vent=float2(sin(temps*.21f),cos(temps*.17f))*14.f;
    const float gros=tripBruit((h+vent)*.0052f+float2(temps*.006f,0.f));
    const float moyen=tripBruit((h+vent*1.8f)*.0165f+float2(3.f,11.f));
    const float fin=tripBruit((h+vent*2.6f)*.041f+float2(9.f,2.f));
    const float v=.52f*gros+.31f*moyen+.17f*mix(fin,.5f,smoothstep(3.f,14.f,grain));
    // Au loin les taches se fondent en une lumière égale : pas de camouflage au bout du sol.
    return poutre*mix(smoothstep(.40f,.62f,v),.55f,.85f*smoothstep(5.f,24.f,grain));
}

// Les deux arêtes du plafond portent une ligne de lumière dorée, plus forte par
// endroits : le couloir a un rythme de clair et d'ombre en profondeur.
static float dubRails(float3 q,float3 n,float2 demi){
    const float2 r=demi-float2(18.f,15.f);
    const float2 g=float2(-r.x,-r.y)-q.xy,d=float2(r.x,-r.y)-q.xy;
    const float a=max(dot(n.xy,g)+3.f,0.f)/(dot(g,g)+900.f);
    const float b=max(dot(n.xy,d)+3.f,0.f)/(dot(d,d)+900.f);
    return (a+b)*165.f*(.68f+.32f*cos(q.z*(6.2831853f/520.f)));
}

// Lumière reçue par un point du couloir. ombre : 0..1, ce qui passe du soleil.
static float3 dubLumiere(float3 q,float3 n,float2 demi,float nuit,float soleil){
    const float bas=.5f+.5f*n.y;                                   // 1 : la surface regarde le sol
    const float3 jourA=mix(float3(.150f,.205f,.165f),float3(.270f,.190f,.105f),bas);
    const float3 nuitA=mix(float3(.060f,.118f,.135f),float3(.062f,.074f,.066f),bas);
    // Creux des angles, sous le plafond et au ras du sol.
    const float2 m=min(demi-abs(q.xy),float2(170.f))/170.f;
    const float coin=mix(.50f,1.f,smoothstep(0.f,1.f,max(min(m.x,m.y),abs(n.z)>.6f?.6f:max(m.x,m.y)*min(1.f,m.x+m.y))));
    float3 e=mix(jourA,nuitA,nuit)*coin;
    e+=kDubOr*dubRails(q,n,demi)*mix(.95f,.85f,nuit);
    e+=float3(3.05f,2.02f,1.02f)*(soleil*saturate(dot(n,kDubSoleil))*(1.f-nuit));
    e+=float3(.42f,.62f,.66f)*(saturate(dot(n,kDubLune)*1.15f+.05f)*nuit);
    return e;
}

// Ce que l'on voit dans une surface cirée : le couloir lui-même, sans le relire.
// Le rayon part de q, sort de la boîte, et l'on peint la face touchée.
static float3 dubSalle(float3 q,float3 r,float2 demi,float rude,float nuit){
    const float2 mur=(select(-demi,demi,r.xy>0.f)-q.xy)/select(r.xy,float2(1e-4f),abs(r.xy)<1e-4f);
    const float t=clamp(min(mur.x,mur.y),0.f,9000.f);
    const float3 h=q+r*t;
    // Le rayon sort par le plafond ; bord doux là où il passe du mur au plafond.
    const float haut=r.y<0.f?smoothstep(.80f,1.30f,mur.x/max(mur.y,1.f)):0.f;
    float3 c=mix(float3(.115f,.070f,.030f),float3(.026f,.030f,.026f),nuit);
    if(haut>0.f){
        const float3 ciel=float3(.018f,.060f,.070f)+float3(.10f,.115f,.075f)*exp(-abs(r.y)*3.2f);
        const float poutre=smoothstep(.43f,.48f,abs(fract(h.z/1040.f)-.5f));
        c=mix(c,mix(c*.8f,mix(ciel,float3(.018f,.014f,.010f),poutre*(1.f-saturate(rude*1.4f))),nuit),haut);
    }
    // Lignes de lumière, élargies par la rugosité et par le chemin.
    const float2 d=float2(abs(h.x)-demi.x+16.f,h.y+demi.y-14.f);
    const float l=11.f+rude*(26.f+.34f*t);
    c+=kDubOr*(2.3f*(11.f/l)*exp(-dot(d,d)/(l*l)));
    // Clarté du bout du couloir.
    const float loin=1.f-exp(-max(h.z-q.z,0.f)/3400.f);
    c=mix(c,mix(float3(.66f,.44f,.200f),float3(.120f,.145f,.115f),nuit),loin*loin);
    // Soleil ou lune en reflet large.
    const float s=saturate(dot(r,nuit>.5f?kDubLune:kDubSoleil));
    c+=mix(float3(1.f,.62f,.25f)*.34f,float3(.62f,.70f,.60f)*.9f,nuit)*pow(s,mix(90.f,14.f,rude))*(nuit>.5f?haut:1.f);
    return c;
}

// L'horizon : le même pour l'air du couloir et pour l'autre monde, donc sans couture.
static float3 dubHorizon(float3 d,float nuit){
    const float cote=saturate(.5f+.75f*d.x);
    const float3 soir=float3(.43f,.283f,.165f)*(.70f+.45f*cote);
    const float3 noir=float3(.108f,.081f,.058f)*(.40f+.80f*cote)+float3(.018f,.046f,.050f);
    return mix(soir,noir,nuit);
}
// Brume : l'air prend la couleur du soir, une nappe traîne au ras du sol.
static float3 dubAir(TripPoint p,float3 c,float nuit,float force){
    const float u=p.distance/6200.f;
    const float loin=1.f-exp(-u*sqrt(u));
    c=mix(c,dubHorizon(p.regard,nuit),loin*.90f);
    if(force>0.f){
        const float h=p.demi.y-p.repos.y;
        const float banc=tripBruit(float2(p.repos.x*.0052f+p.temps*.035f,p.repos.z*.0030f-p.temps*.055f));
        const float nappe=exp(-h/mix(46.f,62.f,nuit))*smoothstep(.18f,.85f,banc)*(1.f-exp(-p.distance/1500.f));
        c=mix(c,mix(float3(.36f,.285f,.170f),float3(.090f,.130f,.128f),nuit),saturate(nappe*force));
    }
    // L'étalonnage du jeu écrase au noir ce qui passe sous 0,04 et sature le reste :
    // l'air garde donc un peu de lumière, vert d'ombre le soir, bleu la nuit.
    const float gris=tripLum(c);
    c=mix(float3(gris),c,mix(.84f,.92f,nuit));                     // l'étalonnage resserre encore les couleurs
    return c+mix(float3(.022f,.038f,.031f),float3(.021f,.035f,.042f),nuit)*exp(-gris*7.f);
}

// ------------------------------------------------------------------ niveau 1

float3 dubCouleur(TripPoint p,float3 jeu){
    const float l=tripLum(jeu);
    if(p.sorte==5){
        // Les arêtes lumineuses virent à l'or ; le petit décor devient laiton sombre.
        const float vif=smoothstep(.30f,.80f,l);
        const float nuit=dubNuit(p);
        const float3 laiton=float3(.130f,.118f,.076f)*dubLumiere(p.repos,p.normale,p.demi,nuit,.25f)*(.8f+.6f*l)+
            dubSalle(p.repos,reflect(p.regard,p.normale),p.demi,.45f,nuit)*.10f;
        const float3 c=dubAir(p,mix(jeu,mix(laiton,float3(1.05f,.72f,.36f)*(.55f+.45f*l),vif),.95f),nuit,0.f);
        return mix(c,dubHorizon(p.regard,1.f),nuit*smoothstep(3300.f,5000.f,p.distance));
    }
    // La matière du jeu reste lisible (carreaux, joints), mais sa peinture
    // s'efface : ombre de sous-bois, demi-teinte olive, clair de miel.
    const float v=saturate(l/.55f);
    float3 peau=mix(float3(.040f,.078f,.056f),float3(.165f,.225f,.148f),smoothstep(0.f,.45f,v));
    peau=mix(peau,float3(.42f,.375f,.255f),smoothstep(.40f,1.f,v));
    const float soleil=dot(p.normale,kDubSoleil)>.02f?dubFeuilles(p.repos,p.demi,p.temps,p.grain):0.f;
    float3 c=peau*dubLumiere(p.repos,p.normale,p.demi,0.f,soleil);
    c+=.07f*l*float3(.80f,.86f,.58f);                              // un reste des lumières du jeu
    return dubAir(p,c,0.f,0.f);
}

// ------------------------------------------------------------------ matières

struct DubMatiere{float3 teinte;float3 n;float rude;float cire;};

// Bois : le fil court le long de uv.x (cm). Rend la teinte ; pli : ondulation du fil.
static float3 dubBois(float2 uv,float graine,float grain,thread float& pli){
    const float2 q=uv+float2(graine*917.f,graine*331.f);
    // Cernes : de longues flammes déformées, comme une planche sciée à plat.
    const float large=tripBruit(float2(q.x*.0042f,q.y*.050f));
    const float cerne=q.y*.20f+large*5.2f+1.4f*tripBruit(float2(q.x*.013f,q.y*.13f));
    const float net=1.f-smoothstep(1.1f,3.2f,grain);
    const float dents=fract(cerne);
    const float anneau=mix(.42f,smoothstep(0.f,.72f,dents)*(1.f-smoothstep(.80f,1.f,dents)),net);
    // Fibres fines, fondues dès qu'elles passent sous le pixel.
    const float finesse=1.f-smoothstep(.12f,.55f,grain);
    const float fibre=finesse>.01f?mix(.5f,tripBruit(float2(q.x*.055f,q.y*3.1f)),finesse):.5f;
    pli=(anneau-.42f)*.55f+(fibre-.5f)*.75f;
    const float loin=1.f-smoothstep(2.6f,7.5f,grain);              // au loin, une seule teinte moyenne
    const float ton=mix(.52f,.62f*anneau+.20f*large+.36f*(fibre-.5f)+.15f,loin);
    return mix(float3(.196f,.120f,.070f),float3(.078f,.043f,.026f),saturate(ton))*mix(1.f,.80f+.42f*tripHash(float2(graine*57.f,3.f)),loin);
}

// Case d'un mur de côté : xy en cm depuis le centre de la case, z : distance au bord.
static float3 dubCase(float3 q){
    const float2 f=(fract(q.zy/kDubCase)-.5f)*kDubCase;
    return float3(f,.5f*kDubCase-max(abs(f.x),abs(f.y)));
}
static float2 dubNumero(float3 q){return floor(q.zy/kDubCase);}
// Une colonne sur trois est en lattes (niveaux 2 et 3), puis en petites enceintes.
static bool dubColonneB(float2 numero){return fract(numero.x/3.f)>.6f;}

// Souffle d'une case, 0..1 : une respiration lente qui descend le couloir.
static float dubSouffle(float z,float temps,float battement){
    return saturate(.46f+.34f*sin(z*.0031f-temps*.85f)+.24f*battement);
}

// Niveau 3 : les lignes du bois ondulent sur le côté, comme vues à travers l'eau.
// Le dessin bouge, la paroi non : les arêtes du couloir et les rebonds restent justes.
static float dubNage(float3 q,float2 demi,float temps,float niveau){
    const float forme=saturate(niveau-2.f);
    if(forme<=0.f)return q.x;
    const float u=q.x/demi.x;
    return q.x+forme*(1.f-u*u)*(30.f*sin(q.z*.0046f-temps*.52f+u*.8f)+13.f*sin(q.z*.0113f-temps*.71f-u*2.3f));
}

static DubMatiere dubMur(TripPoint p){
    DubMatiere m;m.n=p.normale;
    const float3 c=dubCase(p.repos);
    const float2 numero=dubNumero(p.repos);
    const float px=p.grain;
    float pli;
    if(c.z<kDubCadre+px){
        // Cadre de noyer : onglets dans les coins, chant arrondi vers le creux.
        const bool debout=abs(c.x)>abs(c.y);
        const float2 fil=debout?c.yx:c.xy;
        m.teinte=dubBois(fil*float2(1.f,1.25f),tripHash(numero+(debout?float2(sign(c.x),0.f):float2(7.f,sign(c.y)))),px,pli);
        const float onglet=abs(abs(c.x)-abs(c.y));
        m.teinte*=mix(.45f,1.f,smoothstep(0.f,.7f+px,onglet));
        m.teinte*=mix(.35f,1.f,smoothstep(0.f,1.2f+px,c.z));       // joint entre deux cases
        const float chant=smoothstep(kDubCadre-7.f,kDubCadre,c.z)-.8f*(1.f-smoothstep(1.f,4.f,c.z));
        const float2 vers=debout?float2(-sign(c.x),0.f):float2(0.f,-sign(c.y));
        m.n=normalize(p.normale+float3(0.f,vers.y,vers.x)*(chant*.75f)+float3(0.f,fil.x>0.f?.01f:-.01f,pli*.10f));
        m.rude=.30f;m.cire=1.f;
        // Filet de laiton au bord du creux.
        const float filet=smoothstep(kDubCadre-2.6f-px,kDubCadre-2.4f,c.z)*(1.f-smoothstep(kDubCadre-px,kDubCadre+px,c.z));
        m.teinte=mix(m.teinte,float3(.34f,.235f,.115f),filet*.85f);
        return m;
    }
    // Le cadre porte une ombre dans le creux : plus forte en haut, où est la lampe.
    const float2 aux=.5f*kDubCase-kDubCadre-abs(c.xy);
    float ao=.45f+.55f*smoothstep(0.f,26.f,aux.x);
    ao*=.40f+.60f*smoothstep(0.f,c.y<0.f?46.f:20.f,aux.y);
    if(dubColonneB(numero)){
        // Lattes debout, demi-rondes, séparées par un vide noir.
        const float pas=10.9f,u=c.x/pas,f=fract(u)-.5f,k=1.f-smoothstep(1.4f,5.f,px);
        m.teinte=dubBois(float2(c.y,c.x*1.3f),tripHash(float2(floor(u),numero.x+numero.y*31.f)),px,pli);
        const float vide=smoothstep(.36f,.36f+.05f+px/pas,abs(f));
        m.teinte=mix(m.teinte,m.teinte*mix(.62f,.05f,k),mix(.28f,vide,k));
        m.n=normalize(p.normale+float3(0.f,0.f,f*2.1f*k));
        m.rude=.38f;m.cire=.8f*(1.f-.8f*vide*k);
    }else{
        // Toile d'enceinte : deux fils tressés, un fil d'or sur quatre.
        const float2 t=float2(c.x+c.y,c.x-c.y)*.7071f;
        const float gros=1.f-smoothstep(.8f,3.4f,px),fin=1.f-smoothstep(.22f,.9f,px);
        const float2 g=t/6.4f,h=t/1.6f;
        const float natte=sin(g.x*6.2831853f)*sin(g.y*6.2831853f)*gros;
        const float trame=sin(h.x*6.2831853f)*sin(h.y*6.2831853f)*fin;
        const float usure=tripBruit(c.xy*.021f+numero*5.3f);
        m.teinte=float3(.036f,.066f,.050f)*(.78f+.36f*usure)*(1.f+.34f*natte+.42f*trame);
        const float fil=max(0.f,sin(g.x*3.1415927f))*max(0.f,sin(g.y*3.1415927f));
        m.teinte+=float3(.070f,.050f,.024f)*mix(.25f,fil*fil,gros)*(1.f+.5f*trame);
        m.rude=.95f;m.cire=.10f;
        // Niveau 3 : la toile est tendue sur une membrane ; quand elle se creuse,
        // le cercle de l'enceinte se devine dessous.
        const float forme=saturate(p.niveau-2.f);
        if(forme>.01f){
            const float s=dubSouffle(numero.x*kDubCase,p.temps,p.battement)*forme;
            const float r=length(c.xy)/92.f;
            const float2 e=c.xy/max(length(c.xy),1.f);
            const float bosse=exp(-(r-.95f)*(r-.95f)*60.f);
            const float pente=(r-.95f)*bosse*3.0f+.55f*r*(1.f-smoothstep(.55f,1.05f,r));
            m.n=normalize(p.normale+float3(0.f,e.y,e.x)*(-.62f*pente*s));
            ao*=1.f-.40f*s*(1.f-smoothstep(.15f,1.0f,r));
            m.teinte*=1.f+.40f*s*bosse;
        }
    }
    m.teinte*=ao;m.cire*=ao;
    return m;
}

static DubMatiere dubSol(TripPoint p){
    // Parquet en chevrons : les lames pointent vers le fond du couloir.
    DubMatiere m;
    const float large=132.f,lame=23.f;
    const float x=dubNage(p.repos,p.demi,p.temps,p.niveau);
    const float u=x/large,rang=floor(u),f=fract(u);
    const bool pair=fmod(abs(rang),2.f)<.5f;
    const float monte=(pair?f:1.f-f)*large;
    const float v=(p.repos.z+monte)/lame,numero=floor(v),g=fract(v);
    float pli;
    m.teinte=dubBois(float2(monte*1.4142f,(g-.5f)*lame*.7071f),tripHash(float2(rang*3.7f,numero)),p.grain,pli);
    const float px=p.grain/lame,pxl=p.grain/large;
    // Le chanfrein ne se lit que de près ; au loin il se fond dans la teinte.
    const float net=1.f-smoothstep(.05f,.26f,px);
    const float2 bords=float2(min(g,1.f-g),min(f,1.f-f)*large/lame);
    const float joint=min(smoothstep(0.f,.012f+.8f*px,bords.x),smoothstep(0.f,.022f+.8f*px,bords.y));
    m.teinte*=mix(.86f,mix(.42f,1.f,joint),net);
    const float chanfrein=(1.f-smoothstep(.0f,.10f,bords.x))*(g<.5f?-1.f:1.f)*net;
    // Chaque lame est posée à un cheveu près : le reflet se casse d'une lame à l'autre.
    const float2 pose=(float2(tripHash(float2(numero,rang)),tripHash(float2(rang,numero+9.f)))-.5f)*.030f*net;
    m.n=normalize(p.normale+float3(pose.x+pli*.022f,0.f,pose.y+chanfrein*.16f+pli*.022f));
    m.rude=.16f+.10f*tripBruit(p.repos.xz*.011f)+saturate(pxl*2.f)*.1f;
    m.cire=mix(.92f,joint,net);
    return m;
}

static DubMatiere dubPlafond(TripPoint p){
    // Lattes dans le sens du couloir, demi-rondes, sur un fond sombre ; une poutre
    // tous les 520 cm (celles qui resteront quand la nuit s'ouvrira).
    DubMatiere m;
    float pli;
    const float f=(fract(p.repos.z/520.f)-.5f)*520.f,poutre=abs(f)-234.f;
    if(poutre>0.f){
        m.teinte=dubBois(float2(p.repos.x,f),floor(p.repos.z/520.f+.5f)*.37f,p.grain,pli)*.85f;
        const float bord=1.f-smoothstep(0.f,5.f+p.grain,poutre);
        m.teinte*=mix(1.f,.55f,bord);
        m.n=normalize(p.normale+float3(0.f,0.f,(f>0.f?-1.f:1.f)*bord*.7f));
        m.rude=.34f;m.cire=.8f;
        return m;
    }
    const float x=dubNage(p.repos,p.demi,p.temps,p.niveau);
    const float pas=34.f,u=x/pas,g=fract(u)-.5f,px=p.grain/pas;
    m.teinte=dubBois(float2(p.repos.z,x),tripHash(float2(floor(u),floor(p.repos.z/520.f+.5f))),p.grain,pli);
    const float k=1.f-smoothstep(.12f,.5f,px);
    const float vide=smoothstep(.385f,.43f+px,abs(g));
    m.teinte*=mix(.80f,mix(1.f,.06f,vide),k);
    const float ombre=smoothstep(0.f,-34.f,poutre);                // la poutre fait de l'ombre à côté d'elle
    m.teinte*=.45f+.55f*ombre;
    m.n=normalize(p.normale+float3(g*1.15f*k+pli*.05f,0.f,0.f));
    m.rude=.34f;m.cire=.75f*(1.f-vide*k)*(.4f+.6f*ombre);
    return m;
}

static DubMatiere dubPorte(TripPoint p){
    DubMatiere m;
    float pli;
    if(abs(p.normale.z)<.6f){
        // L'épaisseur de l'ouverture : érable clair, pour que le passage se lise.
        const float2 uv=float2(p.repos.z,abs(p.normale.x)>abs(p.normale.y)?p.repos.y:p.repos.x);
        m.teinte=dubBois(uv.yx,.31f,p.grain,pli)*1.35f+float3(.130f,.086f,.042f);
        m.n=p.normale;m.rude=.30f;m.cire=1.f;
        return m;
    }
    // Façade en marqueterie : des rayons de placage qui partent du centre, en
    // miroir deux à deux ; un filet de laiton court le long des bords.
    const float2 q=p.repos.xy;
    const float r=length(q),a=atan2(q.y,q.x)/6.2831853f*28.f;
    const float secteur=floor(a),g=fract(a)-.5f;
    const float large=max(r*6.2831853f/28.f,1.f);                  // cm : largeur du rayon ici
    const float sens=fmod(abs(secteur),2.f)<.5f?1.f:-1.f;
    m.teinte=dubBois(float2(r,(g*sens+.5f)*large*1.05f),fmod(abs(floor(secteur*.5f)),7.f)*.13f+.05f,p.grain,pli);
    m.teinte*=1.12f+.30f*sens;
    m.teinte*=mix(.42f,1.f,smoothstep(0.f,.7f+p.grain,(.5f-abs(g))*large));
    m.n=normalize(p.normale+float3(-q.y,q.x,0.f)/max(r,1.f)*(sens*.055f+pli*.05f));
    m.rude=.26f;m.cire=1.f;
    const float2 b=p.demi-abs(q);
    const float bord=min(b.x,b.y);
    const float filet=smoothstep(15.f-p.grain,15.f,bord)*(1.f-smoothstep(18.f,18.f+p.grain,bord));
    m.teinte=mix(m.teinte,float3(.34f,.235f,.115f),filet*.9f);
    m.teinte*=.55f+.45f*smoothstep(0.f,60.f,bord);
    return m;
}

static DubMatiere dubObstacle(TripPoint p){
    // Blocs de bois blond ciré : plus clairs que le décor, on les voit venir.
    DubMatiere m;
    float pli;
    const float2 uv=tripPlan(p);
    m.teinte=dubBois(uv.yx,.71f,p.grain,pli)*1.15f+float3(.235f,.135f,.045f);
    m.n=normalize(p.normale+float3(pli*.03f));
    m.rude=.24f;m.cire=1.f;
    return m;
}

static float3 dubEclairer(TripPoint p,DubMatiere m,float nuit){
    const float soleil=nuit<.99f&&dot(m.n,kDubSoleil)>.02f?dubFeuilles(p.repos,p.demi,p.temps,p.grain):0.f;
    float3 l=dubLumiere(p.repos,m.n,p.demi,nuit,soleil);
    if(p.sorte>=3){
        // Portes et obstacles nous font face, dos au soleil : le couloir derrière nous
        // les éclaire un peu, pour qu'on les voie venir, de nuit surtout.
        const float devant=saturate(-dot(p.regard,m.n));
        l+=mix(float3(.40f,.31f,.20f),float3(.30f,.33f,.31f),nuit)*devant*(p.sorte==4?1.25f:.80f);
    }
    float3 c=m.teinte*l;
    if(m.cire>.02f){
        const float face=saturate(-dot(p.regard,m.n));
        const float f=.035f+.965f*pow(1.f-face,5.f)*(1.f-.72f*m.rude);
        float3 r=reflect(p.regard,m.n);
        c+=dubSalle(p.repos,r,p.demi,m.rude,nuit)*(f*m.cire);
    }
    return c;
}

// ------------------------------------------------------------------ niveau 2

float3 dubMatiere(TripPoint p,float3 couleur,texture2d<float> hdr){
    // Trip.metal mélange « couleur » et ce que l'on rend ici, dans la proportion w.
    // Un fondu montrerait deux images l'une sur l'autre aux demi-niveaux ; on veut
    // que chaque pièce se change d'un coup, à son tour : le sol et le plafond
    // d'abord (1,5), les murs ensuite (2).
    const float w=saturate(p.niveau-1.f);
    float tour;
    if(p.sorte==0)tour=.52f+.36f*tripHash(dubNumero(p.repos)+float2(3.f,1.f));
    else if(p.sorte==2){
        const float u=p.repos.x/132.f,rang=floor(u),f=fract(u);
        const float monte=(fmod(abs(rang),2.f)<.5f?f:1.f-f)*132.f;
        tour=.03f+.30f*tripHash(float2(rang+5.f,floor((p.repos.z+monte)/23.f)));
    }else if(p.sorte==1)tour=.08f+.30f*tripHash(float2(floor(p.repos.x/34.f),floor(p.repos.z/520.f+.5f)));
    else tour=.22f;
    const float venu=smoothstep(tour,tour+.11f,w);
    if(venu<=0.f)return couleur;
    const float nuit=dubNuit(p);
    DubMatiere m;
    if(p.sorte==0)m=dubMur(p);
    else if(p.sorte==1)m=dubPlafond(p);
    else if(p.sorte==2)m=dubSol(p);
    else if(p.sorte==3)m=dubPorte(p);
    else m=dubObstacle(p);
    float3 c=dubEclairer(p,m,nuit);
    c=dubAir(p,c,nuit,p.sorte==4?0.f:.62f);
    return couleur+(c-couleur)*(venu/max(w,.001f));
}

// ------------------------------------------------------------------ niveau 3

float2 dubRelief(float3 repos,float2 demi,float temps,float battement){
    if(abs(repos.x)>demi.x*.985f){
        // La toile de chaque case se creuse et se rend, le bois du cadre ne bouge pas.
        const float2 numero=dubNumero(repos);
        if(dubColonneB(numero))return float2(0.f);
        const float3 c=dubCase(repos);
        const float2 u=saturate(1.f-c.xy*c.xy/(109.f*109.f));
        return float2(.062f*u.x*u.y*dubSouffle(numero.x*kDubCase,temps,battement),0.f);
    }
    // Plafond et sol : une houle lente qui part de nous ; elle s'éteint aux murs.
    const float u=repos.x/demi.x;
    const float bord=(1.f-u*u)*(1.f-u*u*u*u);
    const float a=repos.z*.0040f-temps*.62f;
    const float houle=.5f+.5f*sin(a+1.5f*sin(u*2.1f+temps*.13f));
    const float ruban=.5f+.5f*sin(repos.z*.0071f-temps*.44f-u*3.6f);
    const float souffle=.88f+.20f*battement;
    if(repos.y<0.f){
        // Les lattes se gonflent entre les poutres, qui restent droites.
        const float entre=cos(min(abs(fract(repos.z/520.f)-.5f)/.45f,1.f)*1.5707963f);
        return float2(0.f,bord*entre*entre*(.060f*houle+.030f*ruban)*souffle);
    }
    return float2(0.f,bord*(.052f*houle+.030f*ruban)*souffle);
}

// ------------------------------------------------------------------ niveau 4

// Profil d'un haut-parleur : profondeur en cm sous le plan du caisson, r = 1 au
// bord du saladier. pousse : de combien la membrane avance sur la basse.
static float dubProfil(float r,float pousse){
    if(r>1.08f)return 4.f;
    if(r>.94f){const float a=(r-1.01f)/.07f;return 3.2f*a*a;}
    if(r>.80f){const float a=(r-.87f)/.07f;return 8.f-6.5f*sqrt(max(0.f,1.f-a*a));}
    const float fond=47.f-pousse,haut=9.f-.6f*pousse;
    const float b=(min(r,.80f)-.27f)/.53f;
    if(r>.27f)return mix(fond,haut,max(b,0.f)*(1.22f-.22f*b));
    const float a=r/.27f;
    return fond-13.f*sqrt(max(0.f,1.f-.92f*a*a));
}
struct DubHaut{float2 centre;float rayon;};
// Le haut-parleur le plus proche dans la case (q en cm depuis le centre de la case).
static DubHaut dubHaut(float2 q,bool petits){
    DubHaut h;
    if(petits){h.centre=select(float2(-53.f),float2(53.f),q>0.f);h.rayon=45.f;}
    else{h.centre=0.f;h.rayon=95.f;}
    return h;
}
// Profondeur du mur d'enceintes au point q de la case ; 0 : le cadre de bois.
static float dubCreux(float2 q,bool petits,float pousse){
    const float bord=.5f*kDubCase-max(abs(q.x),abs(q.y));
    if(bord<kDubCadre)return 0.f;
    const DubHaut h=dubHaut(q,petits);
    const float e=petits?.48f:1.f;
    return 9.f+e*dubProfil(length(q-h.centre)/h.rayon,pousse);
}

static float3 dubEnceinte(TripPoint p,float2 numero){
    const bool petits=dubColonneB(numero);
    const float cote=sign(p.repos.x),px=p.grain;
    const float3 W=float3(-cote,0.f,0.f);
    float3 c0=dubCase(p.repos);
    float2 q=c0.xy;
    const float pousse=9.f*p.battement*(petits?.35f:1.f);
    // Vrai creux : le regard continue derrière le plan du mur jusqu'à la membrane.
    const float proche=1.f-smoothstep(3.5f,11.f,px);
    float d=0.f;
    if(proche>.01f){                                               // rien n'est à moins de 9 cm sous le cadre
        const float2 pas=p.regard.zy/max(abs(p.regard.x),.16f)*proche;
        const float saut=petits?3.0f:5.6f;
        float avant=0.f;
        d=9.f-saut;
        for(int i=0;i<9;++i){
            d+=saut;
            const float ecart=dubCreux(q+pas*d,petits,pousse)-d;
            if(ecart<=0.f){
                float a=avant,b=d;
                for(int j=0;j<4;++j){const float m=.5f*(a+b);if(dubCreux(q+pas*m,petits,pousse)>m)a=m;else b=m;}
                d=.5f*(a+b);
                break;
            }
            avant=d;
        }
        q+=pas*d;
    }
    const float bord=.5f*kDubCase-max(abs(q.x),abs(q.y));
    const DubHaut h=dubHaut(q,petits);
    const float2 v=q-h.centre;
    const float lr=max(length(v),.01f),r=lr/h.rayon,pr=px/h.rayon;
    const float2 e=v/lr;
    const float ech=petits?.48f:1.f;
    const float3 lieu=float3(p.repos.x-W.x*dubCreux(q,petits,pousse),p.repos.y+(q.y-c0.y),p.repos.z+(q.x-c0.x));
    if(bord<kDubCadre+.6f){
        // Le chant intérieur du cadre, vu dans l'épaisseur.
        const bool debout=abs(q.x)>abs(q.y);
        const float3 n=debout?float3(0.f,0.f,-sign(q.x)):float3(0.f,-sign(q.y),0.f);
        const float3 bois=float3(.145f,.072f,.032f)*mix(1.f,.35f,saturate(d/9.f));
        return bois*dubLumiere(lieu,normalize(n+.35f*W),p.demi,1.f,0.f);
    }
    // Normale : pente du profil.
    const float k=1.f-smoothstep(.02f,.09f,pr);
    const float pente=(dubProfil(r+.012f,pousse)-dubProfil(max(r-.012f,0.f),pousse))/(.024f*h.rayon)*ech*mix(.45f,1.f,k);
    const float3 n=normalize(W+float3(0.f,e.y,e.x)*clamp(pente,-2.6f,2.6f));
    // Matières, du bord vers le centre.
    float3 teinte=float3(.040f,.052f,.046f)*(.82f+.36f*tripBruit(q*.9f)*(1.f-smoothstep(.3f,1.2f,px)));  // caisson gainé, vert noir
    float rude=.62f,cire=.5f;
    if(r<1.08f+pr){
        const float saladier=smoothstep(.935f-pr,.945f,r)*(1.f-smoothstep(1.075f,1.085f+pr,r));
        const float bague=smoothstep(.79f-pr,.80f+pr,r)*(1.f-smoothstep(.935f,.945f+pr,r));
        const float noyau=1.f-smoothstep(.265f,.275f+pr,r);
        const float papier=1.f-smoothstep(.79f,.80f+pr,r);
        // Papier du cône : brun fumé, cannelé en rond, avec ses fibres.
        const float cannele=1.f-smoothstep(.012f,.05f,pr);
        const float ang=atan2(v.y,v.x);
        const float fibre=tripBruit(float2(ang*9.f+numero.x,r*7.f));
        const float3 cone=float3(.118f,.098f,.074f)*(.78f+.38f*fibre)*(1.f-.30f*cannele*(.5f+.5f*cos(r*88.f)));
        teinte=mix(teinte,cone,papier);
        rude=mix(rude,.72f,papier);cire=mix(cire,.35f,papier);
        teinte=mix(teinte,float3(.016f,.016f,.017f),bague);rude=mix(rude,.40f,bague);cire=mix(cire,.9f,bague);
        teinte=mix(teinte,float3(.20f,.142f,.075f),noyau);rude=mix(rude,.30f,noyau);cire=mix(cire,2.2f,noyau);
        teinte=mix(teinte,float3(.21f,.155f,.088f),saladier);rude=mix(rude,.30f,saladier);cire=mix(cire,3.0f,saladier);
        // Huit vis sur le saladier.
        const float va=(fract(ang/6.2831853f*8.f)-.5f)*6.2831853f/8.f*1.01f;
        const float vis=length(float2(va,r-1.01f))/.026f;
        teinte*=mix(1.f,.25f,(1.f-smoothstep(.75f,1.f+pr*30.f,vis))*cannele);
    }
    // Le creux garde l'ombre ; la lampe est en haut, donc le haut du cône est à l'ombre.
    const float prof=dubCreux(q,petits,pousse);
    const float ao=mix(1.f,.55f,saturate((prof-12.f)/(46.f*ech)));
    const float ab=smoothstep(0.f,20.f,bord-kDubCadre);
    const float dessus=dubCreux(q+float2(0.f,-24.f*ech),petits,pousse);
    const float ombre=1.f-.58f*saturate((prof-dessus-3.f)/(20.f*ech))*k;
    float3 lum=dubLumiere(lieu,n,p.demi,1.f,0.f);
    float3 c=teinte*(lum*(ombre*(.45f+.55f*ab))*ao);
    if(px<9.f){
    const float face=saturate(-dot(p.regard,n));
    const float f=.045f+.955f*pow(1.f-face,5.f)*(1.f-.72f*rude);
    const float3 metal=mix(float3(1.f),float3(1.f,.76f,.46f),saturate(cire-1.f));
    c+=dubSalle(lieu,reflect(p.regard,n),p.demi,rude,1.f)*metal*(f*cire*ao*ombre*(1.f-smoothstep(5.f,9.f,px)));
    }
    // La basse réchauffe le fond du cône, à peine.
    c+=float3(.115f,.060f,.018f)*((.18f+.55f*p.battement)*exp(-r*r*5.f)*(petits?.5f:1.f));
    return c;
}

TripLieu dubLieu(TripPoint p,float k){
    TripLieu l=tripLieuFerme();
    const float k1=saturate(k),k2=saturate(k-1.f);
    // Le fond : la coque s'efface dans la nuit, d'abord très loin, puis plus près.
    const float seuil=mix(8600.f,4300.f,k1)*(1.f-.60f*k2);
    const float loin=smoothstep(seuil*.80f,seuil*1.15f,p.distance);
    l.ciel=loin;
    // Le fond lointain de Trip.metal monte avec le niveau : on l'accompagne, sans couture.
    l.verre=float3(mix(1.f,k1,loin));
    if(p.sorte==1){
        // Les lattes du plafond s'en vont une à une, du fond vers nous. Les poutres
        // restent : une pergola sur la nuit. Elles partent les dernières.
        // Le relief a déplacé la coque : on revient au vrai plan du plafond (l'œil est
        // dans l'axe du couloir), pour que les poutres soient droites.
        const float plus=p.demi.y/max(-p.regard.y,.02f)-p.distance;
        const float3 q=p.repos+float3(0.f,0.f,plus*p.regard.z*step(0.f,-p.regard.y));
        const float g=(fract(q.z/1040.f)-.5f)*1040.f;             // 0 : milieu d'un jour
        const float poutre=smoothstep(494.f-p.grain,494.f+p.grain,abs(g));
        const float latte=tripHash(float2(floor(dubNage(p.repos,p.demi,p.temps,p.niveau)/34.f),floor(p.repos.z/520.f+.5f)));
        const float d=p.distance-mix(7600.f,-900.f,k1);
        const float parti=smoothstep(-160.f,160.f,d+620.f*(latte-.5f));
        const float bois=smoothstep(-200.f,200.f,p.distance-mix(9000.f,300.f,k2));
        l.ciel=max(loin,mix(parti,bois*step(.001f,k2),poutre));
        // La poutre a une épaisseur : par le jour ouvert on voit sa joue, au-dessus.
        const float dz=494.f-g;
        const float monte=dz*max(-p.regard.y,0.f)/max(p.regard.z,.05f);
        if(poutre<.99f&&dz>0.f&&monte<36.f&&parti>.01f){
            float pli;
            const float x=p.regard.x*(p.distance+plus)+p.regard.x/max(p.regard.z,.05f)*dz;
            float3 b=dubBois(float2(x,monte),floor(q.z/1040.f+1.f)*.74f,p.grain,pli);
            b*=float3(.075f,.120f,.135f)+kDubOr*1.2f*(exp(-max(p.demi.x-abs(x),0.f)/110.f)+.07f);
            b*=mix(1.f,.60f,monte/36.f);
            const float joue=1.f-smoothstep(35.f-p.grain,36.f,monte);
            l.couleur=dubAir(p,b,1.f,0.f);
            l.part=joue*parti*(1.f-bois*step(.001f,k2));
            l.ciel=max(loin,l.ciel*(1.f-joue*(1.f-bois*step(.001f,k2))));
        }
    }else if(p.sorte==0){
        const float3 c=dubCase(p.repos);
        const float2 numero=dubNumero(p.repos);
        // La toile s'ouvre comme un iris, une enceinte sur deux d'abord.
        const float tour=step(.5f,tripHash(numero+float2(11.f,4.f)));
        const float o=saturate(k1*2.f-tour);
        const float r=length(c.xy);
        const float iris=o*165.f;
        const float ouvert=(1.f-smoothstep(iris-4.f-p.grain,iris+p.grain,r))*step(.002f,o);
        const float cadre=smoothstep(kDubCadre-p.grain*.5f,kDubCadre+p.grain*.5f,c.z);
        const float voit=ouvert*cadre;
        if(voit>.002f&&loin<.995f){
            float3 e=dubEnceinte(p,numero);
            // Lisière de la toile qui se retire : un ourlet sombre.
            e*=mix(.35f,1.f,smoothstep(0.f,16.f,iris-r));
            l.couleur=dubAir(p,e,1.f,.62f);
            l.part=voit;
        }
    }else if(p.sorte==2){
        // La nappe de brume mange le parquet, du fond vers nous, en bancs.
        const float banc=tripNuage(p.repos.xz*.0021f+float2(p.temps*.012f,-p.temps*.02f));
        l.ciel=max(loin*.85f,k2*smoothstep(.62f,.40f,banc-.30f*saturate(p.distance/4200.f)));
    }else l.ciel=0.f;
    return l;
}

// ------------------------------------------------------------------ envol

// Ciel de nuit au-dessus de l'horizon.
static float3 dubCiel(float3 d,float temps,float pixel){
    const float haut=max(-d.y,0.f);
    float3 c=mix(float3(.0200f,.0560f,.0660f),float3(.0210f,.0370f,.0560f),smoothstep(0.f,.62f,haut));
    // Reste du jour sur l'horizon : or, puis vert d'eau.
    c+=float3(.150f,.085f,.040f)*exp(-haut*15.f)*(.45f+.55f*saturate(.55f+.75f*d.x));
    c+=float3(.020f,.050f,.044f)*exp(-haut*5.5f);
    const float vl=dot(d,kDubLune);
    const float2 voute=d.xy/max(d.z,.12f);
    // Voie lactée : un voile en travers, à peine plus clair.
    const float axe=dot(voute-float2(-.42f,-.62f),float2(.80f,.60f));
    const float bande=exp(-axe*axe*9.f);
    const float voie=bande>.02f?bande*smoothstep(.25f,.75f,tripNuage(voute*4.2f+float2(2.f,7.f))):0.f;
    c+=float3(.018f,.030f,.034f)*voie*smoothstep(.05f,.40f,haut);
    // Étoiles : peu nombreuses, de tailles et de teintes différentes.
    for(int i=0;i<2;++i){
        const float maille=i==0?46.f:105.f;
        const float2 g=voute*maille,id=floor(g);
        const float h=tripHash(id+float(i)*37.f);
        if(h>.90f){
            const float2 o=float2(tripHash(id+3.1f),tripHash(id+8.7f))*.6f+.2f;
            const float taille=max((i==0?.055f:.075f)*(.5f+h*.5f),pixel*maille*.75f);
            const float e=length(fract(g)-o)/taille;
            const float force=(h-.90f)*10.f;
            c+=mix(float3(.70f,.86f,1.f),float3(1.f,.86f,.62f),tripHash(id+5.5f))*
               (exp(-e*e*1.4f)*force*force*(i==0?.95f:.42f)*smoothstep(.05f,.32f,haut)*(1.f-smoothstep(.985f,.997f,vl)));
        }
    }
    // Lune : un vrai globe, taches grises, bord assombri, halo doux.
    c+=float3(.36f,.37f,.27f)*(pow(saturate(vl),420.f)*.26f+pow(saturate(vl),60.f)*.090f+pow(saturate(vl),10.f)*.030f);
    if(vl>.9960f){
        const float3 X=normalize(cross(float3(0,1,0),kDubLune)),Y=cross(kDubLune,X);
        const float2 m=float2(dot(d,X),dot(d,Y))/.0585f;
        const float rr=length(m);
        const float bord=1.f-smoothstep(1.f-pixel*26.f,1.f+pixel*8.f,rr);
        if(bord>0.f){
            const float z=sqrt(max(0.f,1.f-rr*rr));
            const float2 s=m/(1.f+.55f*z);
            const float mers=smoothstep(.44f,.66f,tripNuage(s*2.1f+float2(4.6f,1.3f)));
            const float detail=tripNuage(s*8.5f+float2(1.f,6.f));
            const float jour=saturate(dot(float3(m,z),normalize(float3(-.42f,-.30f,.86f)))*1.25f+.06f);
            const float3 sol=mix(float3(.80f,.74f,.57f),float3(.43f,.43f,.39f),mers)*(.80f+.40f*detail);
            c=mix(c,sol*(.10f+.92f*jour),bord);
        }
    }
    // Longs nuages fins devant la lune et sur l'horizon.
    const float etage=smoothstep(.02f,.14f,haut)*(1.f-smoothstep(.30f,.62f,haut));
    if(etage<=.004f)return c;
    const float2 u=float2(d.x/max(haut+.16f,.05f),1.f/(haut+.16f));
    const float tord=tripBruit(float2(u.x*.9f,u.y*1.7f)+4.f);
    const float fil=tripNuage(float2(u.x*.80f+temps*.006f+tord*.5f,u.y*1.9f+tord))*.62f+
                    .38f*tripNuage(float2(u.x*3.1f-temps*.004f+tord*1.6f,u.y*8.5f+tord*2.2f));
    const float voile=smoothstep(.46f,.70f,fil)*etage;
    const float3 blanc=float3(.036f,.058f,.064f)+float3(.42f,.39f,.29f)*(pow(saturate(vl),26.f)*.50f);
    return mix(c,blanc,voile*.62f);
}

// Bruit de valeur et sa pente : x valeur 0..1, yz dérivées.
static float3 dubBruitD(float2 p){
    const float2 i=floor(p),f=fract(p),u=f*f*(3.f-2.f*f),du=6.f*f*(1.f-f);
    const float a=tripHash(i),b=tripHash(i+float2(1,0)),c=tripHash(i+float2(0,1)),e=tripHash(i+float2(1,1));
    const float k=a-b-c+e;
    return float3(a+(b-a)*u.x+(c-a)*u.y+k*u.x*u.y,du*float2(b-a+k*u.y,c-a+k*u.x));
}
// Racine arrondie d'une valeur absolue et sa pente : dos ronds, creux doux, comme des moutons.
static float2 dubMouton(float n,float doux){
    const float a=2.f*n-1.f,m=sqrt(a*a+doux);
    return float2(m,2.f*a/m);
}
// La basse : une longue houle ronde qui part de sous nous et s'éteint au loin.
static float dubHoule(float r,float mesure){
    const float u=fract(r/2100.f-mesure+.5f)-.5f;
    return exp(-u*u*34.f)*smoothstep(120.f,1100.f,r)*exp(-r/5200.f);
}
// Sa hauteur, en cm. À 88, le relief des nuages changeait d'ombre à chaque temps de la basse : quatre éclairs par seconde (outils/eclairs.sh).
constant float kDubHoule=44.f;
// Hauteur de la mer de nuages, en cm : les grandes formes seulement.
static float dubMer(float2 q,float temps,float2 oeil,float mesure){
    const float grand=tripBruit(q*.00054f+float2(temps*.004f,0.f));
    const float moyen=2.f*tripBruit(q*.00170f+float2(-temps*.007f,3.f)+grand*.8f)-1.f;
    return grand*215.f+sqrt(moyen*moyen+.012f)*115.f+18.f+kDubHoule*dubHoule(distance(q,oeil),mesure);
}
// La même avec les moutons fins et la pente : x hauteur, yz pente. finesse : 0..1.
static float3 dubMerFine(float2 q,float temps,float2 oeil,float mesure,float finesse){
    const float3 grand=dubBruitD(q*.00054f+float2(temps*.004f,0.f));
    const float2 pg=grand.yz*.00054f;
    const float3 moyen=dubBruitD(q*.00170f+float2(-temps*.007f,3.f)+grand.x*.8f);
    const float2 pm=moyen.yz*.00170f+(moyen.y+moyen.z)*.8f*pg,mm=dubMouton(moyen.x,.012f);
    float3 h=float3(grand.x*215.f+mm.x*115.f,pg*215.f+mm.y*115.f*pm);
    const float r=max(distance(q,oeil),1.f);
    const float vague=kDubHoule*dubHoule(r,mesure);
    const float u=fract(r/2100.f-mesure+.5f)-.5f;
    h+=float3(vague,(q-oeil)/r*(vague*-68.f*u/2100.f));
    if(finesse<=.01f){h.x+=18.f;return h;}
    const float3 petit=dubBruitD(q*.0060f+float2(temps*.010f,9.f)+moyen.x*.9f);
    const float2 pp=petit.yz*.0060f+(petit.y+petit.z)*.9f*pm,mp=dubMouton(petit.x,.022f);
    h+=float3(mp.x*64.f*finesse+18.f*(1.f-finesse),mp.y*64.f*finesse*pp);
    if(finesse>.4f){
        const float f=(finesse-.4f)/.6f;
        const float3 mini=dubBruitD(q*.0125f+float2(5.f,temps*.016f)+petit.x);
        const float2 mi=dubMouton(mini.x,.045f);
        h+=float3((mi.x-.45f)*26.f*f,mi.y*26.f*f*(mini.yz*.0125f+(mini.y+mini.z)*pp));
        const float3 duvet=dubBruitD(q*.0340f+float2(1.f,temps*.022f)+mini.x*.8f);
        h+=float3((duvet.x-.5f)*7.f*f,duvet.yz*(.0340f*7.f*f));
    }
    return h;
}

// Tours d'enceintes au loin : rend la distance, ou -1. face : ce que l'on touche.
static float dubTours(float3 o,float3 d,thread float2& face,thread float3& n){
    float mieux=1e9f;
    const float debut=floor(o.z/3100.f);
    for(int i=0;i<4;++i){
        const float id=debut+float(i);
        for(int s=0;s<2;++s){
            const float cote=s==0?-1.f:1.f;
            const float h1=tripHash(float2(id,cote*3.f+7.f)),h2=tripHash(float2(id*1.7f+2.f,cote+11.f));
            const float3 centre=float3(cote*(2300.f+2100.f*h1),0.f,(id+.30f+.45f*h2)*3100.f);
            const float3 demi=float3(330.f+190.f*h2,1250.f+1500.f*h1*h1,330.f);
            const float3 inv=1.f/select(d,float3(1e-4f),abs(d)<1e-4f);
            const float3 a=(centre-demi-o)*inv,b=(centre+demi-o)*inv;
            const float3 lo=min(a,b),hi=max(a,b);
            const float t0=max(lo.x,max(lo.y,lo.z)),t1=min(hi.x,min(hi.y,hi.z));
            if(t0>60.f&&t0<t1&&t0<mieux){
                mieux=t0;
                const float3 q=o+d*t0-centre;
                if(lo.z>=lo.x&&lo.z>=lo.y){n=float3(0,0,-1);face=float2(q.x/demi.x,(q.y+demi.y)/demi.x);}
                else if(lo.x>=lo.y){n=float3(-sign(d.x),0,0);face=float2(q.z/demi.z,(q.y+demi.y)/demi.z);}
                else{n=float3(0,-sign(d.y),0);face=float2(9.f);}
            }
        }
    }
    return mieux>9e8f?-1.f:mieux;
}

float3 dubEnvol(float3 regard,float envol,float retour,float temps,float battement,float mesure,float pixel){
    const float3 d=normalize(regard);
    const float haut=-d.y;
    // On glisse lentement ; on descend au ras des nuages, puis ils remontent vers nous.
    const float altitude=mix(660.f,565.f,smoothstep(0.f,.40f,envol))+26.f*sin(temps*.38f)-34.f*smoothstep(0.f,.8f,retour);
    const float3 oeil=float3(160.f*sin(temps*.11f),-altitude,temps*42.f+envol*3000.f+retour*(1.f-.5f*retour)*560.f);
    // Confort : le jeu demande une image figée (temps nul) et la pose en lavis sur les
    // parois. Un dégradé de nuit suffit ; la lune et les tours y feraient des fantômes.
    if(temps==0.f&&battement==0.f&&mesure==0.f)
        return mix(float3(.120f,.105f,.070f),float3(.022f,.052f,.064f),smoothstep(-.10f,.50f,haut));
    const float3 horizon=dubHorizon(d,1.f);
    float t=1e9f;
    float3 c=0.f;
    // --- Nuages : on suit le regard jusqu'à la surface, puis on affine.
    if(haut<.012f){
        const float chute=max(d.y,1e-4f);
        const float t0=max((altitude-510.f)/chute,0.f),t1=min((altitude+4.f)/chute,15000.f);
        if(t0<14000.f){
            // Pas réglé sur la hauteur qui reste : court près des crêtes, long au-dessus des
            // creux. On suit les grandes formes, puis on se pose sur les moutons fins.
            float s=t0;
            for(int i=0;i<15&&s<t1;++i){
                const float3 q=oeil+d*s;
                const float reste=-q.y-dubMer(q.xz,temps,oeil.xz,mesure);
                if(reste<s*pixel*1.5f)break;
                s+=max(reste/(chute+.40f),s*.004f+3.f);
            }
            t=min(s,t1);
        }
    }
    float2 face=0.f;float3 nt=0.f;
    const float tt=haut<.60f?dubTours(oeil,d,face,nt):-1.f;
    if(tt>0.f&&tt<t){
        // --- Tour : presque une ombre, un filet de lune, des membranes tièdes.
        float3 mur=float3(.0260f,.0430f,.0490f)+float3(.050f,.064f,.064f)*saturate(dot(nt,kDubLune)*1.5f+.02f);
        if(face.x<8.f){
            const float maille=1.5f;                                // trois membranes de front
            const float2 g=face*maille+float2(.5f,0.f),u=fract(g)-.5f,rang=floor(g);
            const float px=clamp(tt*pixel/220.f,.004f,.25f);
            const float r=length(u)/.40f;
            const float creux=1.f-smoothstep(.88f-px,.92f+px,r);
            const float anneau=smoothstep(.86f-px,.92f+px,r)*(1.f-smoothstep(1.f-px,1.04f+px,r));
            const float clair=saturate(.55f-.9f*u.y);               // la lune accroche le haut des anneaux
            mur*=1.f-.45f*creux*saturate(.8f-u.y);
            mur+=float3(.060f,.058f,.044f)*(anneau*(.25f+clair));
            mur+=float3(.190f,.115f,.050f)*(creux*exp(-r*r*4.2f)*(.25f+.75f*battement)*(.15f+.85f*tripHash(rang+3.f)));
            mur*=1.f-.55f*smoothstep(.485f-px,.5f,max(abs(u.x),abs(u.y)));
            const float2 rive=float2(1.f-abs(face.x),face.y);      // arête tournée vers la lune
            mur+=float3(.110f,.120f,.100f)*(1.f-smoothstep(.0f,.035f+px,min(rive.x+(face.x>0.f?0.f:1.f),rive.y)));
        }else mur+=float3(.10f,.12f,.11f);                          // dessus, face à la lune
        const float3 q=oeil+d*tt;
        const float pied=exp(-max(-q.y-dubMer(q.xz,temps,oeil.xz,mesure),0.f)/170.f);
        mur=mix(mur,float3(.045f,.075f,.078f),pied*.85f);
        const float u=tt/12500.f;
        c=mix(mur,mix(horizon,float3(.024f,.060f,.068f),smoothstep(.0f,.22f,haut)),1.f-exp(-u*(.35f+u)));
        return c;
    }
    if(t<15001.f&&haut<.012f){
        const float finesse=1.f-smoothstep(700.f,5600.f,t);
        float3 q=oeil+d*t;
        float3 fin=dubMerFine(q.xz,temps,oeil.xz,mesure,finesse);
        t+=clamp((-q.y-fin.x)/(max(d.y,0.f)+.40f),-60.f,60.f);       // un pas de plus, sur les moutons
        q=oeil+d*t;
        fin=dubMerFine(q.xz,temps,oeil.xz,mesure,finesse);
        const float h=fin.x;
        const float3 n=normalize(float3(-fin.y,-1.45f,-fin.z));
        // Un pas vers la lune : les creux derrière une crête restent dans l'ombre.
        const float hl=dubMer(q.xz+normalize(kDubLune.xz)*230.f,temps,oeil.xz,mesure);
        const float ombre=smoothstep(95.f,-70.f,hl-h-230.f*.10f);
        const float relief=saturate((h-70.f)/250.f);
        const float direct=saturate(dot(n,kDubLune)*1.1f+.10f);
        // La lune est devant nous : elle traverse les crêtes minces.
        const float travers=pow(saturate(1.f+dot(d,n)),2.f)*relief;
        const float axe=pow(saturate(dot(normalize(float3(d.x,0.f,d.z)),normalize(float3(kDubLune.x,0.f,kDubLune.z)))),14.f);
        const float creux=saturate(.35f+.65f*-n.y);
        c=mix(float3(.0110f,.0280f,.0370f),float3(.040f,.070f,.076f),relief)*creux;
        c+=float3(.33f,.36f,.32f)*(direct*ombre*(.05f+.42f*relief*relief)*(.40f+.60f*axe));
        c+=float3(.58f,.50f,.34f)*(travers*ombre*(.05f+.60f*axe));
        // Lueur chaude sous la houle de basse, comme une lampe sous un drap.
        c+=float3(.150f,.092f,.040f)*(dubHoule(distance(q.xz,oeil.xz),mesure)*(.35f+.65f*relief));
        // Bord de ouate : là où le regard frôle une crête, elle se défait dans l'air.
        const float ouate=1.f-smoothstep(.02f,.26f,-dot(d,n));
        c=mix(c,mix(horizon,float3(.078f,.108f,.112f),.72f),ouate*.72f*smoothstep(500.f,1500.f,t));
        const float v=t/7200.f;
        return mix(c,horizon,1.f-exp(-v*(.20f+v)));
    }
    c=dubCiel(d,temps,pixel);
    return mix(horizon,c,smoothstep(.012f,.075f,haut));
}

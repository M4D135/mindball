// Prisme.metal : le grand voyage. Image du trip « Prisme ».
//
// Ce fichier est ajouté à la source du nuanceur du jeu au chargement. Pour le
// reprendre sans recompiler : copier Prisme.metal et Dub.metal dans un dossier,
// les modifier, puis lancer le jeu avec RICOCHEY_TRIP_NUANCEURS=<ce dossier>.
// Une erreur de compilation est écrite dans le terminal et le jeu reprend les
// fichiers d'origine.
//
// Repère : x à droite, y VERS LE BAS, z profondeur, en centimètres.
// TripPoint (voir Trip.metal) : repos, normale, regard, demi, distance, bord,
// temps, battement, mesure, niveau, crete, sorte (0 mur, 1 plafond, 2 sol,
// 3 porte, 4 obstacle, 5 rail ou petit décor).
// Outils permis : tout Trip.metal (tripLum, tripHash, tripBruit, tripNuage,
// tripPlan, tripRepere) et tout moteur/Jeu.metal (neons, gonflementCapsule…).
//
// Les cinq fonctions, et ce que chacune doit rendre :
//   prismeCouleur(p, jeu)          niveau 1. jeu : couleur du jeu, éclairée.
//                                  Rend la couleur du trip. Garder le clair-obscur
//                                  de « jeu » : on change la teinte, pas la lumière.
//   prismeMatiere(p, couleur, hdr) niveau 2. couleur : ce que rend prismeCouleur.
//                                  Rend la matière éclairée ; hdr sert aux reflets
//                                  (neons(hdr, direction, flou)).
//   prismeRelief(repos, demi, temps, battement)
//                                  niveau 3, par sommet. Rend le recul de la paroi :
//                                  x en part de la demi-largeur, y de la demi-hauteur.
//                                  Jamais négatif : la paroi ne s'approche pas de la boule.
//   prismeLieu(p, k)               niveau 4. k : 0..1 du niveau 3 au 4, jusqu'à 2 quand
//                                  l'onde de l'envol arrive. Rend un TripLieu :
//                                  couleur et part (ce que devient la surface), puis
//                                  verre et ciel (teinte du verre, part où l'on voit
//                                  l'autre monde, celui que dessine prismeEnvol).
//   prismeEnvol(regard, envol, retour, temps, battement, mesure, pixel)
//                                  l'autre monde dans une direction. envol et retour
//                                  vont de 0 à 1. Ne dépend que du regard. pixel :
//                                  taille d'un pixel (tangente de l'angle de vue).
// Pour adoucir un bord : p.grain (cm par pixel sur la surface) ou pixel. Pas de
// fwidth ni de dfdx : ces dérivées sautent aux arêtes du maillage fin.
// Limites à tenir : pas de flash plein écran, rouge R/(R+V+B) sous 0,75 sur les
// grandes surfaces, moyenne de l'image stable d'un niveau à l'autre.

// --- Direction de cette version : le plan de cristal. ---
// Rien n'est peint. Le couloir est sombre et nacré ; la couleur vient de nappes
// de lumière décomposée qui le traversent (prismeFaisceaux, fonction du point
// dans l'espace : une nappe se suit du mur au sol). Au niveau 2 chaque panneau
// devient une grande pierre taillée : biseaux, table, culasse vue au travers. Au
// niveau 3 la coque se plie en caissons de losanges, en miroir des deux axes,
// nervures de cristal sur les plis. Au niveau 4 la table de chaque pierre
// s'ouvre sur la fleur, et une rosace ferme le couloir. À l'envol on traverse la
// rosace et l'on tombe dans la fleur.

// Petit spectre continu, pour les teintes lentes. Rouge 0, vert 1/3, bleu 2/3.
static float3 prismeSpectre(float h){
    return .5f+.5f*cos(6.2831853f*(h+float3(0.f,.67f,.33f)));
}
static float3 prismeBosse(float3 u){const float3 v=max(1.f-u*u,0.f);return v*v;}
// Lumière sortie d'un prisme : x de 0 (rouge) à 1 (violet), nulle en dehors.
static float3 prismeArc(float x){
    float3 c=prismeBosse((x-float3(.27f,.49f,.71f))/float3(.25f,.25f,.27f));
    c.r+=.20f*prismeBosse(float3((x-.86f)/.14f)).x;
    return c;
}
// Teintes des pierres : saphir, turquoise, améthyste, parfois ambre. Jamais vives.
static float3 prismePierre(float h){
    const float3 a=mix(float3(.20f,.36f,.78f),float3(.16f,.62f,.66f),smoothstep(.12f,.42f,h));
    const float3 b=mix(a,float3(.36f,.34f,.80f),smoothstep(.52f,.74f,h));
    return mix(b,float3(.80f,.58f,.34f),smoothstep(.86f,.95f,h));
}

// Teintes de la fleur, en boucle : saphir, turquoise, émeraude sombre, ambre,
// cuivre pâle, améthyste. Aucun passage par le magenta ni le rouge vif.
static float3 prismeFleur(float h){
    const float3 t[6]={float3(.09f,.24f,.86f),float3(.05f,.56f,.70f),float3(.10f,.52f,.38f),
                       float3(.72f,.43f,.12f),float3(.62f,.37f,.34f),float3(.30f,.22f,.80f)};
    const float x=fract(h)*6.f;
    const int i=min(int(x),5);
    return mix(t[i],t[i==5?0:i+1],smoothstep(0.f,1.f,x-float(i)));
}

// Nappes de lumière décomposée. q : point du couloir, cm. Miroir gauche-droite.
static float3 prismeFaisceaux(float3 q,float temps){
    const float x=sqrt(q.x*q.x+9000.f);                     // miroir, sans arête au milieu
    const float onde=.055f*sin(q.z*.0023f+q.y*.0052f+temps*.13f)+.035f*sin(x*.0061f-q.z*.0013f-temps*.09f);
    // Deux nappes qui se croisent, une large et une fine.
    const float a=fract(x*.00074f+q.y*.00105f+q.z*.00078f-temps*.021f+onde);
    const float b=fract(x*.00052f-q.y*.00125f+q.z*.00112f+temps*.016f-onde*1.3f+.37f);
    // Le verre traversé strie un peu la lumière, le long de la nappe.
    const float strie=.80f+.20f*sin(a*96.f+5.f*sin(q.z*.0037f-x*.004f))*sin(x*.013f-q.y*.017f+q.z*.006f+temps*.15f);
    // La large garde un cœur presque blanc et ne se décompose qu'à ses bords.
    const float3 large=prismeBosse(clamp((a*1.9f-float3(.44f,.50f,.56f))/.40f,-1.f,1.f));
    return (large*.62f+prismeArc(a*1.9f)*.55f)*strie+prismeArc(b*3.4f)*.66f;
}

// Ce que voit un rayon qui repart d'une paroi : l'autre côté du couloir, ses
// nappes de lumière et ses quatre rails. C'est ce qui met le couloir dans le verre.
static float3 prismeCouloir(float3 q,float3 r,float2 demi,float temps){
    const float2 s=select(float2(-1.f),float2(1.f),r.xy>=0.f);
    const float2 t2=(s*demi*1.001f-q.xy)/(s*max(abs(r.xy),float2(.004f)));
    const float t=clamp(min(t2.x,t2.y),0.f,5200.f);
    const float3 p=q+r*t;
    const float loin=exp(-t*.00042f);
    const float2 coin=demi-abs(p.xy);
    const float rail=exp(-max(coin.x+coin.y,0.f)*.032f);
    const float bout=smoothstep(.90f,1.f,abs(r.z));
    return prismeFaisceaux(p,temps)*(.42f*loin)+float3(.72f,.86f,1.f)*(.62f*rail*loin+.12f*bout)+float3(.012f,.016f,.034f);
}

// Une pierre taillée : table, deux rangs de biseaux, coins coupés.
struct PrismeTaille{
    float2 local;  // position dans la pierre, cm, centre à zéro
    float2 moitie; // demi-taille, cm
    float2 dehors; // vers le bord le plus proche
    float  bord;   // distance au bord, cm
    float3 T,B;    // les deux axes de la pierre, dans l'espace
    float  numero; // 0..1, le même pour les pierres en miroir
    float  numero2;
};
static PrismeTaille prismeTaille(TripPoint p){
    PrismeTaille s;
    float2 q,pas,cellule;
    if(p.sorte==3&&abs(p.normale.z)>.6f){
        // La porte : des pierres rangées en rose autour de l'axe du couloir.
        const float r=max(length(p.repos.xy),1.f);
        const float a=atan2(p.repos.y,p.repos.x)*2.5464791f; // seize pierres par tour
        const float rang=floor(r/150.f);
        const float tour=a+.5f*fract(rang*.5f)*2.f;
        cellule=float2(floor(tour),rang);
        s.local=float2((fract(tour)-.5f)*r*.39269908f,r-(rang+.5f)*150.f);
        s.moitie=float2(r*.19634954f,75.f);
        s.B=float3(p.repos.xy/r,0.f);
        s.T=float3(-s.B.y,s.B.x,0.f);
        cellule.x=abs(abs(cellule.x+.5f)-4.f);
    }else{
        if(p.sorte==0){q=p.repos.yz;pas=float2(p.demi.y,330.f);s.T=float3(0,1,0);s.B=float3(0,0,1);}
        else if(p.sorte<=2){q=p.repos.xz;pas=float2(p.demi.x*.5f,330.f);s.T=float3(1,0,0);s.B=float3(0,0,1);}
        else if(abs(p.normale.z)>.6f){q=p.repos.xy;pas=float2(77.f,86.7f);s.T=float3(1,0,0);s.B=float3(0,1,0);}
        else if(abs(p.normale.x)>.6f){q=p.repos.yz;pas=float2(86.7f,110.f);s.T=float3(0,1,0);s.B=float3(0,0,1);}
        else{q=p.repos.xz;pas=float2(77.f,110.f);s.T=float3(1,0,0);s.B=float3(0,0,1);}
        cellule=floor(q/pas);
        s.local=q-(cellule+.5f)*pas;
        s.moitie=.5f*pas;
        cellule.x=abs(cellule.x+.5f);                         // miroir
    }
    const int2 indice=int2(cellule*2.f); // les panneaux en miroir sont à la demi-case
    s.numero=tripMotif(indice,11u+uint(p.sorte==2?1:p.sorte));
    s.numero2=tripMotif(indice,31u+uint(min(p.sorte,1)));
    const float2 h=s.moitie-abs(s.local);
    const float coupe=.42f*min(s.moitie.x,s.moitie.y);
    const float3 d=float3(h,(h.x+h.y-coupe)*.7071f);
    s.bord=min(d.x,min(d.y,d.z));
    // Passage d'une facette à l'autre sur un pixel environ : pas d'escalier.
    const float3 w=exp((s.bord-d)/max(p.grain*.45f,.35f));
    const float2 sens=select(float2(-1.f),float2(1.f),s.local>=0.f);
    s.dehors=(sens*float2(w.x,w.y)+sens*(w.z*.7071f))/(w.x+w.y+w.z);
    return s;
}

// Plis du niveau 3 : a suit le tour du couloir, b la profondeur ; sur a = b court
// une nervure qui reste en place, entre deux la coque recule en pyramide.
// Les deux sont des miroirs exacts : c'est la forme qui fait le kaléidoscope.
static float2 prismePlis(float3 repos,float2 demi){
    const float2 u=abs(repos.xy)/demi;
    const float a=u.x>u.y?u.y:abs(2.f*u.x-1.f);
    const float b=abs(2.f*fract(repos.z/1320.f)-1.f);
    return float2(a,b);
}

// 1. Le spectre : des nappes de lumière décomposée dans un couloir qui se nacre.
float3 prismeCouleur(TripPoint p,float3 jeu){
    const float l=tripLum(jeu);
    const float face=saturate(abs(dot(p.regard,p.normale)));
    // La peinture du jeu se retire : il reste sa lumière, sur une nacre froide.
    float3 c=mix(float3(l),jeu,.12f)*float3(.46f,.60f,.88f);
    // Nacre : la teinte tourne avec l'angle du regard, sur des valeurs basses.
    const float3 nacre=prismeSpectre(1.35f*face+p.repos.z*.00021f+.22f*sin(p.repos.y*.006f)-p.temps*.012f);
    c+=nacre*(.018f+.12f*l)*(1.f-.55f*face);
    // La lumière décomposée se pose sur la matière qui est là.
    // Confort : deux fois plus douces. Le couloir y reste à l'image tout le trip, et elles défilent avec lui (outils/eclairs.sh).
    c+=prismeFaisceaux(p.repos,p.temps)*(.085f+.62f*l)*(.76f+.03f*cos(6.2831853f*(p.mesure-.18f)))*(1.f-.5f*p.calme);
    c+=float3(.010f,.013f,.028f);                            // l'ombre reste bleue, jamais bouchée
    return mix(jeu,c,p.sorte==5?.70f:1.f);
}

// 2. Verre taillé : chaque panneau du couloir est une grande pierre.
float3 prismeMatiere(TripPoint p,float3 couleur,texture2d<float> hdr){
    const PrismeTaille s=prismeTaille(p);
    const float g=max(p.grain,.4f);
    const float petit=min(s.moitie.x,s.moitie.y);
    const float lisible=1.f-smoothstep(.03f,.17f,g/petit);  // au loin, la taille se fond
    const float3 N0=dot(p.regard,p.normale)>0.f?-p.normale:p.normale;
    const float3 T=normalize(s.T-N0*dot(s.T,N0)),B=normalize(s.B-N0*dot(s.B,N0));
    // Profil : joint, biseau raide, second biseau, table un peu penchée.
    const float e1=.17f*petit,e2=.46f*petit;
    const float k1=smoothstep(e1-g*.5f,e1+g*.5f,s.bord),k2=smoothstep(e2-g*.5f,e2+g*.5f,s.bord);
    const float pente=mix(mix(.92f,.36f,k1),0.f,k2);
    const float2 penche=(float2(s.numero,s.numero2)-.5f)*(.10f*k2);
    const float2 n2=(s.dehors*pente+penche)*lisible;
    const float3 N=normalize(N0+T*n2.x+B*n2.y);
    const float face=max(-dot(p.regard,N),.02f);
    const float fresnel=.045f+.955f*pow(1.f-face,5.f);
    // Reflet : le couloir d'en face, et l'environnement du jeu, très doux.
    const float3 r=reflect(p.regard,N);
    const float3 reflet=prismeCouloir(p.repos,dot(r,N0)<0.f?r-N0*(1.9f*dot(r,N0)):r,p.demi,p.temps)
                        +min(neons(hdr,r,2.f),float3(1.2f))*.20f;
    // L'intérieur : on voit la culasse de la pierre au travers, un peu décalée
    // d'une couleur à l'autre. C'est là que la lumière se décompose.
    const float3 teinte=prismePierre(fract(s.numero*.55f+p.repos.z*.00012f+.10f*s.numero2));
    float3 dedans=float3(.17f);
    if(lisible>.01f){
        const float fond=.62f*petit+18.f;
        const float adouci=clamp(g/petit*2.2f,.03f,.5f);
        for(int i=0;i<3;++i){
            const float3 d=refract(p.regard,N,1.f/(1.46f+.055f*float(i)));
            const float creux=max(-dot(d,N0),.25f);
            const float2 b=(s.local+float2(dot(d,T),dot(d,B))*(fond/creux))/s.moitie;
            const float rayon=length(b);
            const float tour=atan2(b.y,b.x)*1.2732395f+.5f*step(.62f,rayon); // huit facettes par rang
            const float id=floor(tour),f=abs(fract(tour)-.5f);
            // Chaque facette de la culasse renvoie la lumière d'une autre direction.
            const float h=tripMotif(int2(int(id),rayon>=.62f?1:0),uint(s.numero*16777216.f));
            const float miroir=sin(6.2831853f*(h+1.7f*d.z+1.1f*d.x+.9f*d.y)+p.temps*.22f+rayon*1.9f);
            const float feu=smoothstep(.15f,.98f,miroir);
            const float arete=smoothstep(.5f-adouci,.5f,f)*.35f+(1.f-smoothstep(0.f,adouci,abs(rayon-.62f)))*.25f;
            dedans[i]=mix(.17f,.045f+.80f*feu*feu+arete*(.25f+feu)*.5f,lisible);
        }
    }
    const float clair=tripLum(couleur);
    const float jour=.45f+1.1f*sqrt(saturate(clair));          // la lumière du lieu, tassée
    float3 c=dedans*mix(float3(1.f),teinte*1.9f,.72f)*(.26f*jour);
    c+=float3(.012f,.016f,.032f);
    c*=mix(.62f,1.f,k2);                                       // les biseaux gardent l'ombre
    c+=reflet*(fresnel*.62f+.07f)*(.75f+.25f*jour);
    // La lumière décomposée du niveau 1 reste posée sur la pierre.
    c+=couleur*mix(.34f,.20f,k2);
    // Arêtes : un fil qui s'allume selon son orientation ; joint sombre.
    const float fil=(1.f-smoothstep(.6f+g*.3f,1.4f+g*1.1f,abs(s.bord-e1)))*.8f
                   +(1.f-smoothstep(.5f+g*.3f,1.2f+g*1.1f,abs(s.bord-e2)))*.55f;
    const float vers=.5f+.5f*sin(s.dehors.x*2.1f+s.dehors.y*3.3f+p.repos.z*.004f+p.temps*.25f);
    c+=mix(teinte,float3(1.f),.6f)*(fil*lisible*(.05f+.30f*vers*vers)*jour);
    c*=1.f-.80f*(1.f-smoothstep(2.f,5.f+g,s.bord))*lisible;
    c*=mix(float3(.70f,.78f,.90f),float3(1.f),lisible);      // au loin, l'ombre bleue : la boule y ressort
    c*=1.f-.20f*saturate(p.niveau-1.6f);                      // plus le trip monte, plus la boule ressort
    // Nervures du niveau 3, sur les plis ; le fond des caissons garde l'ombre.
    const float forme=saturate(p.niveau-2.f);
    if(forme>.001f&&p.sorte<=2){
        const float2 pl=prismePlis(p.repos,p.demi);
        const float pas=p.sorte==0?p.demi.y:p.demi.x*.5f;
        const float d=abs(pl.x-pl.y)/length(float2(1.f/pas,1.f/660.f));
        const float creux=abs(pl.x-pl.y);
        c*=1.f-forme*(.62f*creux*creux);
        const float large=15.f;
        const float m=(1.f-smoothstep(large-g,large+g*.6f,d))*forme;
        const float cote=saturate(d/large);
        const float3 baguette=(teinte*.10f+couleur*.35f)*(1.f-.6f*cote)
            +reflet*.30f+float3(.70f,.84f,1.f)*(.34f*exp(-cote*cote*26.f)*(1.f-.75f*smoothstep(4.f,16.f,g))+.12f*smoothstep(.80f,.95f,cote))*jour;
        c=mix(c,baguette,m);
        c*=1.f-.35f*forme*(1.f-smoothstep(large,large+26.f,d))*step(large,d);
    }
    // Au fond, séparer la porte et les obstacles des facettes qui les entourent.
    if(p.sorte<=2){
        const float profondeur=smoothstep(480.f,1680.f,p.distance);
        const float ombre=(.18f+.53f*profondeur)*smoothstep(1.f,2.6f,p.niveau);
        c=mix(c,float3(.012f,.026f,.061f),ombre);
    }
    return c;
}

// 3. Les parois se plient en kaléidoscope de caissons.
float2 prismeRelief(float3 repos,float2 demi,float temps,float battement){
    const float2 p=prismePlis(repos,demi);
    const float e=max(abs(p.x-p.y)-.09f,0.f),h=e*e/(e+.16f)*1.28f;      // plat sous la nervure : le maillage n'y fait pas de dents
    return float2(.25f,.44f)*(h*(1.f+.09f*sin(temps*.55f+repos.z*.0016f)+.02f*battement));
}

// 4. La table de chaque pierre s'ouvre ; les biseaux restent, comme les meneaux
// d'une verrière. Au bout, la coque s'arrête en pétales devant la rosace.
TripLieu prismeLieu(TripPoint p,float k){
    TripLieu l=tripLieuFerme();
    const float k1=saturate(k),k2=saturate(k-1.f);
    // Un mur percé ne s'ouvre jamais : la boule rebondit dessus, il doit rester plein à l'œil. Ouvert comme les
    // parois, sa face montrait la rosace du fond, et l'on voyait la boule faire demi-tour dans un tunnel.
    if(p.sorte>2)return l;
    const PrismeTaille s=prismeTaille(p);
    const float g=max(p.grain,.4f);
    const float petit=min(s.moitie.x,s.moitie.y);
    const float avance=saturate(k1*1.5f-.5f*s.numero2);
    const float seuil=mix(1.05f,.46f-.22f*k2,smoothstep(0.f,1.f,avance))*petit;
    float ouvre=smoothstep(seuil-g*.5f,seuil+g*.5f+.6f,s.bord)*step(.001f,avance);
    const float2 pl=prismePlis(p.repos,p.demi);
    const float pas=p.sorte==0?p.demi.y:p.demi.x*.5f;
    const float pli=abs(pl.x-pl.y)/length(float2(1.f/pas,1.f/660.f));
    ouvre*=smoothstep(15.f,17.f+g,pli);
    // Le sol porte le regard et les ombres : son verre reste plus fumé.
    const float part=(p.sorte==2?.62f:1.f);                   // verre plein ouvert : la matière dessous n'est pas calculée
    const float3 teinte=prismePierre(fract(s.numero*.55f+p.repos.z*.00012f+.10f*s.numero2));
    l.verre=mix(float3(1.f),teinte*1.7f,.55f*(1.f-k2))*.54f;
    l.ciel=ouvre*part;
    const float angle=atan2(p.repos.y/p.demi.y,p.repos.x/p.demi.x);
    const float petale=pow(abs(cos(4.f*angle)),.8f);
    const float d=p.distance-(mix(8200.f,1720.f,k1)+520.f*petale*(1.f-.4f*k2));
    const float fond=smoothstep(0.f,30.f+g*2.f,d);
    l.verre=mix(l.verre,float3(1.f),fond);
    l.ciel=max(l.ciel,fond);
    l.couleur=float3(.55f,.70f,.95f)*.5f;
    l.part=(1.f-smoothstep(6.f,22.f+g,abs(d+16.f)))*.75f*smoothstep(0.f,.3f,k1);
    l.ciel*=1.f-l.part;
    return l;
}

// --- L'autre monde ---

// Lumière qui baigne la fleur : le cœur au loin, trois grandes fenêtres douces.
static float3 prismeStudio(float3 r,float temps){
    const float coeur=pow(saturate(r.z),5.f);
    const float a=saturate(dot(r,float3(.48f,-.80f,-.36f))),b=saturate(dot(r,float3(-.78f,.10f,-.62f))),
                c=saturate(dot(r,float3(.30f,.86f,.41f)));
    const float bande=.5f+.5f*sin(7.f*r.x+5.f*r.y+3.f*r.z+temps*.12f);
    return float3(1.f,.93f,.84f)*(.70f*coeur)+float3(.80f,.92f,1.f)*(1.10f*smoothstep(.72f,.90f,a))
          +float3(.42f,.62f,1.f)*(.70f*smoothstep(.60f,.92f,b))+float3(1.f,.70f,.52f)*(.38f*smoothstep(.70f,.95f,c))
          +float3(.05f,.07f,.13f)*(.4f+.9f*bande);
}

// La rosace : meneaux de cristal sombre, verres clairs traversés par la lumière.
// q : position, 1 au bord. rend la couleur ; w : ce qu'elle couvre.
static float4 prismeRosace(float2 q,float flou,float temps,float ouverture){
    const float r=length(q);
    if(r>1.f+flou)return float4(0.f);
    const float a=atan2(q.y,q.x);
    // Rangs : œil, huit grands pétales, seize lancettes, trente-deux perles.
    float rang,n,r0,r1;
    if(r<.17f){rang=0.f;n=1.f;r0=-.17f;r1=.17f;}
    else if(r<.54f){rang=1.f;n=8.f;r0=.17f;r1=.54f;}
    else if(r<.86f){rang=2.f;n=16.f;r0=.54f;r1=.86f;}
    else{rang=3.f;n=32.f;r0=.86f;r1=1.f;}
    const float tour=a*(n*.15915494f)+(rang==2.f?.5f:0.f);
    const float x=(fract(tour)-.5f)*6.2831853f*r/n;          // écart à l'axe du pétale
    const float demiL=3.1415927f*r/n;
    const float y=(r-r0)/(r1-r0);
    // Chaque verre est une ogive : large au dehors, en pointe vers le cœur.
    const float couronne=min(r-r0,r1-r);
    float bord=rang==0.f?.17f-r:min((demiL-abs(x))*.96f,couronne);
    if(rang==1.f)bord=min(bord,.178f-length(float2(x,(r-.350f)*(r>.350f?1.f:.62f))));
    if(rang==2.f)bord=min(bord,.138f-length(float2(x,max(0.f,r-.716f))));
    if(rang==3.f)bord=.064f-length(float2(x,r-.93f));
    const float plomb=rang==1.f?.015f:rang==2.f?.012f:.010f;
    // Les écoinçons, entre les ogives, sont aussi du verre : le plomb reste fin.
    const float coin=min(-bord-.4f*plomb,couronne*1.02f);
    const bool ecoincon=rang>0.f&&coin>bord;
    const float b=ecoincon?coin:bord;
    const float verre=smoothstep(plomb-flou*.6f,plomb+flou*.6f,b);
    const float pair=fract(floor(tour)*.5f)<.25f?1.f:0.f;
    float3 t=rang==1.f?mix(float3(.05f,.20f,.80f),float3(.22f,.74f,.86f),(1.f-y)*(1.f-y)):
             rang==2.f?mix(float3(.90f,.42f,.07f),float3(.03f,.44f,.42f),pair):
             rang==3.f?mix(float3(.30f,.46f,.92f),float3(.84f,.56f,.20f),pair):float3(1.f,.93f,.80f);
    if(ecoincon)t=rang==1.f?float3(.34f,.10f,.62f):rang==2.f?float3(.06f,.12f,.62f):float3(.10f,.09f,.36f);
    // Verre soufflé et taillé : une nervure, deux pans, des ondes lentes.
    const float cote=x>=0.f?1.f:-1.f;
    const float pan=.80f+.20f*sin(cote*1.3f+y*5.f+abs(x)*38.f);
    // Le jour vient du cœur : chaque verre s'allume de ce côté-là et s'éteint
    // vers son plomb ; le verre épais y prend sa couleur la plus profonde.
    const float jour=.80f*exp(-r*.95f)+.24f;
    const float corps=smoothstep(plomb,plomb+.075f,b);
    const float eclat=tripBruit(float2(x*42.f*cote+rang*9.f,r*23.f))*.5f+.5f*tripBruit(float2(x*13.f+tour*3.f,r*61.f));
    const float allume=mix(1.55f,.42f,saturate(y))*mix(.38f,1.f,corps)*(.66f+.68f*eclat);
    float3 c=mix(t*t*1.1f,t,corps)*(jour*pan*(rang==0.f?1.25f:1.30f*allume))+float3(1.f,.95f,.88f)*(.60f*exp(-r*r*15.f));
    // Biseau : la lumière s'y décompose, un fil par couleur.
    const float3 fil=prismeBosse(clamp((b-plomb-float3(.006f,.010f,.014f))/(.008f+flou),-1.f,1.f));
    c+=fil*(.34f*jour*(.55f+.45f*sin(a*2.f+r*7.f+temps*.2f)));
    // Le meneau a un corps : dos sombre, une arête claire du côté de la lumière.
    const float dos=saturate(max(b,0.f)/plomb);
    const float3 meneau=float3(.012f,.016f,.034f)+float3(.55f,.62f,.80f)*(.26f*exp(-dos*dos*9.f)*exp(-r*1.1f));
    c=mix(meneau,c,verre);
    const float cercle=smoothstep(1.f+flou,1.f-flou,r);
    return float4(c,cercle*mix(1.f,1.f-ouverture,verre));
}

// 5. L'envol : on traverse la rosace, puis on tombe dans la fleur de cristal.
float3 prismeEnvol(float3 regard,float envol,float retour,float temps,float battement,float mesure,float pixel){
    const float3 d=normalize(regard);
    const float2 ecran=d.xy/max(d.z,.08f);
    const float pose=retour-.5f*retour*retour;
    // Une demi-seconde suspendue, le temps que l'onde ouvre le couloir et que la vitre s'efface, puis la chute : tout à la fois,
    // l'image clignotait (plus de trois éclairs par seconde, outils/eclairs.sh). Pour la même raison la chute est à 4,6 rangs
    // et non 6,6, et la rosace grandit deux fois moins vite.
    const float lance=max(0.f,envol-.06f)*(1.f/.94f);
    const float chute=.042f*temps+4.6f*lance*(.35f+.65f*smoothstep(0.f,.30f,lance))+1.5f*pose;
    const float anneaux=1.55f;                               // rangs par doublement de l'écart
    const float vol=smoothstep(.04f,.30f,lance);
    // Le chemin serpente : chaque rang a son centre, ce qui donne la profondeur.
    const float r0=max(length(ecran),.0006f);
    const float rho=log2(r0)*anneaux+chute;
    const float base=floor(rho);
    float3 c=float3(0.f);
    float reste=1.f;
    (void)battement;
    for(int i=2;i>=-2&&reste>.02f;--i){
        const float n=base+float(i);
        const float taille=exp2((n-chute)/anneaux);          // rayon de la pointe de ce rang
        const float2 derive=(.05f+.13f*vol)*float2(sin(n*.47f+temps*.11f),cos(n*.39f-temps*.09f));
        const float2 q=ecran/taille-derive;
        const float r=max(length(q),.001f);
        const float t=log2(r)*anneaux/2.35f;                 // 0 à la pointe, 1 à l'attache
        if(t<=0.f||t>1.25f)continue;
        const float angle=atan2(q.y,q.x);
        const float tour=angle*1.2732395f+.5f*n+.10f*sin(n*.7f+temps*.07f);
        const float x=fract(tour)-.5f;
        const float cote=x>=0.f?1.f:-1.f;
        // Galbe d'un pétale de lotus : pointe fine, ventre, attache.
        const float demi=.575f*pow(t,.66f)*(1.f-.30f*t*t);
        const float px=clamp(pixel*1.2f/(taille*r)*1.2732395f,.0015f,.3f); // un pixel, en tours de pétale
        const float bord=demi-abs(x);
        const float m=smoothstep(0.f,px*1.6f+.002f,bord);
        if(m<=.001f)continue;
        const float u=abs(x)/max(demi,.01f);                 // 0 sur l'arête, 1 au bord
        // Taille : deux grands pans de part et d'autre de l'arête, un biseau
        // le long du bord, la pointe rabattue. Un léger bombé évite l'aplat.
        const float ax=px/max(demi,.01f);
        const float bis=smoothstep(.74f-ax,.74f+ax,u+.16f*(1.f-t));
        const float pente=cote*(mix(.30f,1.05f,bis)+.26f*u)*smoothstep(0.f,ax*1.5f+.01f,u);
        const float leve=mix(-.55f,.42f,smoothstep(0.f,.95f,t))+.30f*bis;
        const float2 er=q/r,et=float2(-er.y,er.x);
        const float3 N=normalize(float3(er*leve+et*pente,-1.f));
        const float face=saturate(-dot(d,N));
        const float fresnel=.05f+.95f*pow(1.f-face,5.f);
        const float3 miroir=prismeStudio(reflect(d,N),temps);
        // Au travers : la lumière du cœur, décalée d'une couleur à l'autre par
        // la taille, et la culasse du pétale qui la hache en éclats.
        const float2 pli=float2(x*3.1f,t*2.6f)+float2(pente,leve)*.22f;
        float3 feu;
        for(int j=0;j<3;++j){
            const float2 v=pli+float2(pente,leve)*(.075f*float(j));
            const float2 w=float2(abs(v.x)+v.y*.8f,v.y-abs(v.x)*.55f)*1.7f;
            const float2 id=floor(w),f=fract(w)-.5f;
            const float tri=step(0.f,f.x+f.y);
            const float h=tripHash(id+float2(tri*.37f+n*3.1f,tri*.61f));
            feu[j]=.30f+.70f*smoothstep(.10f,.95f,.5f+.5f*sin(6.2831853f*h+chute*2.1f+(f.x*cos(h*40.f)+f.y*sin(h*40.f))*3.4f));
        }
        const float3 teinte=prismeFleur(.088f*n+.07f*u+.02f*sin(temps*.06f)+.04f)*1.15f;
        const float mince=.34f+.66f*exp(-3.2f*t)+.35f*bis;   // la pointe et le bord laissent passer
        const float lueur=.16f+.70f*exp(-r0*1.8f);
        float3 v=teinte*feu*(mince*(.24f+.62f*lueur));
        v+=miroir*mix(teinte*1.5f,float3(1.f),.25f+.75f*fresnel)*(fresnel*.8f+.085f);
        // Sous le rang voisin, l'ombre.
        v*=mix(.30f,1.f,smoothstep(1.05f,.30f,t));
        // Arêtes : un fil clair, irisé, parce que chaque couleur sort à côté.
        const float3 fil=1.f-smoothstep(float3(0.f),float3(.010f+px*1.3f),abs(bord-float3(.010f,.016f,.022f)));
        const float dos=(1.f-smoothstep(0.f,.012f+px*1.2f,abs(x)))*smoothstep(.02f,.2f,t);
        // Le fil ne brille que là où il regarde la lumière.
        const float vers=saturate(.5f+.5f*dot(normalize(et*cote*.8f-er*.6f),float2(-.45f,-.89f)));
        v+=fil*(.05f+.46f*vers*vers)*(.35f+.65f*exp(-1.6f*t))*(.4f+.6f*lueur)+mix(teinte,float3(1.f),.6f)*(dos*.16f*(1.f-.7f*t));
        // Verre épais : opaque à l'attache, on devine la suite près de la pointe.
        const float opaque=m*mix(.70f,.985f,smoothstep(0.f,.42f,t));
        c+=v*(opaque*reste);
        reste*=1.f-opaque;
    }
    // Le ciel derrière la fleur, et la clarté du cœur.
    const float3 ciel=float3(.020f,.030f,.075f)+prismeSpectre(.60f+.05f*sin(temps*.05f)+.12f*r0)*.045f;
    c+=ciel*reste;
    const float coeur=exp(-r0*mix(11.f,6.f,vol));
    c=mix(c,float3(.84f,.72f,.52f),.86f*coeur*coeur)+float3(.24f,.17f,.10f)*(coeur*(1.f-coeur));
    c*=1.f-.22f*smoothstep(.5f,1.4f,r0);
    // Respire sur la basse, sans à-coup : une houle, pas une secousse.
    c*=.975f+.025f*cos(6.2831853f*(mesure-.18f));
    // La rosace ferme le couloir au niveau 4 ; l'envol la traverse.
    if(retour<=0.f&&lance<.26f){
        const float rayon=.150f*exp2(7.f*lance+36.f*lance*lance);
        const float ouvre=smoothstep(.02f,.15f,lance);
        const float4 ros=prismeRosace(ecran/rayon,clamp(pixel*1.3f/rayon,.0008f,.2f),temps,ouvre);
        // La verrière éclaire les cristaux qui l'entourent.
        const float autour=length(ecran)/rayon;
        c*=1.f+1.3f*exp(-2.6f*max(autour-1.f,0.f))*(1.f-ouvre);
        c=mix(c,ros.rgb,ros.w*(1.f-smoothstep(.18f,.26f,lance)));
    }
    const float exces=max(0.f,c.r-.62f*(c.r+c.g+c.b));
    c.gb+=exces*1.2f;
    return c;
}

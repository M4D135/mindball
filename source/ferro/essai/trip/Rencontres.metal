// Le dessin des rencontres (gardiens et salles d'arcade) : ce qui leur est commun. Chaque rencontre est compilée à part, avec ce
// fichier autour du sien (RencontresImage.hpp) : rencontres/<Nom>.metal est placé là où se trouve la ligne « LA RENCONTRE ».
// Il donne deux fonctions, en cm, dans le repère de la cible (son centre à zéro, x à droite, y VERS LE BAS, z au loin) :
//     static float carte(float3 p, thread const RcCtx& c, thread int& id)                      distance signée ; id : de quelle partie
//     static void matiere(float3 p, float3 n, int id, thread const RcCtx& c, thread RcMat& m)  la matière en ce point
// La carte tient dans la boîte c.l + marge. Peut être redéfini avant : RC_PAS (pas de marche), RC_FREIN (part du pas, si la carte exagère).
#include <metal_stdlib>
using namespace metal;
struct RcCible { float4 centre, taille, etat, suite, plus; };
// centre : xyz, genre ; taille : demi-tailles, marge ; etat : a b c d ; suite : âge, s depuis le dernier coup, fin 0..1 (négatif : vivante), tour (rad) ;
// plus : vie qui reste 0..1, graine 0..1
struct RcScene { float4 projection, oeil, boule, vitre, jeu, cle, ciel, reglages, ondeA, ondeB; };
// projection : focale/format, focale, un pixel (tangente), temps ; oeil ; boule : xyz, rayon ; vitre : xyz, demi ; jeu : phase, vie 0..1, venue 0..1, rang ;
// cle : teinte de la lumière, force ; ciel : teinte du fond, force ; reglages : confort, demi-largeur et demi-hauteur du couloir
struct RcCtx {
    int genre; float a, b, c, d;      // ce qu'elle est et ce que sa fiche lui donne
    float age, choc, vie, graine;     // s ; s depuis le dernier coup ; 0..1 ; 0..1
    float temps, grain;               // s ; un pixel, en cm, à cette distance
    float3 l, boule;                  // demi-tailles ; la boule, dans son repère
    float2 monde;                     // demi-largeur et demi-hauteur du couloir
    float rang; bool calme;           // difficulté ; Confort : rien ne s'agite
};
struct RcMat { float3 couleur; float lueur, brillant, metal, peau; }; // lueur : lumière propre ; brillant 0..1 ; metal 0..1 ; peau 0..1 : la lumière la traverse

// --- Outils ---
static float rc_hash(float n) { return fract(sin(n * 12.9898f) * 43758.5453f); }
// Numéros de fenêtres, de planches et de cases. Le sinus amplifié donnait
// des couleurs et des silhouettes différentes selon la carte graphique.
// Garder les 24 bits de poids fort, représentables exactement en float.
static float rc_motif(float numero) {
    uint n = uint(int(numero)) * 40503u + 7919u;
    n ^= n >> 16;
    n *= 0x7feb352du;
    n ^= n >> 15;
    n *= 0x846ca68bu;
    n ^= n >> 16;
    return float(n >> 8) * (1.f / 16777216.f);
}
static float rc_hash2(float2 p) { float3 v = fract(float3(p.xyx) * .1031f); v += dot(v, v.yzx + 33.33f); return fract((v.x + v.y) * v.z); }
static float rc_hash3(float3 p) { p = fract(p * .1031f); p += dot(p, p.zyx + 31.32f); return fract((p.x + p.y) * p.z); }
static float rc_bruit(float3 p) {
    const float3 i = floor(p); float3 f = fract(p); f = f * f * (3.f - 2.f * f);
    return mix(mix(mix(rc_hash3(i), rc_hash3(i + float3(1, 0, 0)), f.x), mix(rc_hash3(i + float3(0, 1, 0)), rc_hash3(i + float3(1, 1, 0)), f.x), f.y),
               mix(mix(rc_hash3(i + float3(0, 0, 1)), rc_hash3(i + float3(1, 0, 1)), f.x), mix(rc_hash3(i + float3(0, 1, 1)), rc_hash3(i + float3(1, 1, 1)), f.x), f.y), f.z);
}
static float rc_nuage(float3 p) { return .57f * rc_bruit(p) + .29f * rc_bruit(p * 2.03f + 17.f) + .14f * rc_bruit(p * 4.01f + 29.f); }
static float2 rc_tour(float2 p, float a) { const float c = cos(a), s = sin(a); return float2(c * p.x - s * p.y, s * p.x + c * p.y); }
static float rc_sphere(float3 p, float r) { return length(p) - r; }
static float rc_ellipse(float3 p, float3 r) { const float a = length(p / r), b = length(p / (r * r)); return b < 1e-6f ? -min(r.x, min(r.y, r.z)) : a * (a - 1.f) / b; }
static float rc_boite(float3 p, float3 b, float r) { const float3 q = abs(p) - b + r; return length(max(q, 0.f)) + min(max(q.x, max(q.y, q.z)), 0.f) - r; }
static float rc_capsule(float3 p, float3 a, float3 b, float r) { const float3 x = p - a, y = b - a; return length(x - y * saturate(dot(x, y) / max(dot(y, y), 1e-6f))) - r; }
static float rc_cone(float3 p, float3 a, float3 b, float ra, float rb) { const float3 x = p - a, y = b - a; const float h = saturate(dot(x, y) / max(dot(y, y), 1e-6f)); return length(x - y * h) - mix(ra, rb, h); }
static float rc_cylindreY(float3 p, float r, float h, float b) { const float2 q = float2(length(p.xz) - r + b, abs(p.y) - h + b); return length(max(q, 0.f)) + min(max(q.x, q.y), 0.f) - b; }
static float rc_cylindreZ(float3 p, float r, float h, float b) { return rc_cylindreY(p.xzy, r, h, b); }
static float rc_toreY(float3 p, float R, float r) { return length(float2(length(p.xz) - R, p.y)) - r; }
static float rc_toreZ(float3 p, float R, float r) { return length(float2(length(p.xy) - R, p.z)) - r; }
static float rc_unir(float a, float b, float k) { const float h = max(k - abs(a - b), 0.f) / k; return min(a, b) - h * h * k * .25f; }
static float rc_creuser(float a, float b, float k) { return -rc_unir(-a, b, k); } // a, creusé par b
// Des chiffres de borne d'arcade : p en largeurs de chiffre, y vers le bas ; rend une distance (négatif : dans le trait).
static float rc_chiffre(float2 p, int d) {
    constexpr int s[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f}; const int k = s[clamp(d, 0, 9)]; float r = 9.f; const float2 q = abs(p);
    const auto h = [&](float y) { return length(float2(max(q.x - .36f, 0.f), p.y - y)); }; const auto v = [&](float x, float y) { return length(float2(p.x - x, max(abs(p.y - y) - .36f, 0.f))); };
    if (k & 1) r = min(r, h(-1.f)); if (k & 2) r = min(r, v(.5f, -.5f)); if (k & 4) r = min(r, v(.5f, .5f)); if (k & 8) r = min(r, h(1.f)); if (k & 16) r = min(r, v(-.5f, .5f)); if (k & 32) r = min(r, v(-.5f, -.5f)); if (k & 64) r = min(r, h(0.f));
    return r - .12f;
}
static float rc_nombre(float2 p, int v, int n) { const int i = clamp(int(round(p.x / 1.55f + .5f * float(n - 1))), 0, n - 1); int q = max(v, 0); for (int k = n - 1; k > i; --k) q /= 10; p.x -= (float(i) - .5f * float(n - 1)) * 1.55f; return rc_chiffre(p, q % 10); }
static float3 rc_arc(float t) { return .5f + .5f * cos(6.2831853f * (t + float3(0.f, .33f, .67f))); }

// LA RENCONTRE

// --- La suite du fichier commun ---
// Le décor d'une salle d'arcade : p en cm (x à droite, y vers le bas, z devant la vitre, de -600 à 940), n vers l'intérieur, r : le regard. c.a : chemin parcouru, en cm,
// modulo 8192 (motifs de 32, 64, 128, 256… cm) ; c.b : points ; c.c : but ; c.d : r.p[0]. La salle qui a le sien écrit #define RC_DECOR.
#ifndef RC_DECOR
static float3 decor(float3 p, float3 n, float3 r, thread const RcCtx& c) {
    const float z = p.z + c.a; const float2 u = abs(n.x) > .5f ? float2(z, p.y) : abs(n.y) > .5f ? float2(z, p.x) : p.xy;
    const float2 g = abs(fract(u / 64.f + .5f) - .5f) * 64.f; const float l = min(g.x, g.y), loin = saturate((p.z + 300.f) / 1240.f);
    float3 col = mix(float3(.012f, .010f, .045f), float3(.05f, .02f, .11f), loin) + mix(float3(.10f, .75f, 1.f), float3(.85f, .30f, 1.f), loin) * (.9f * smoothstep(1.6f + c.grain, .5f, l) + .10f * smoothstep(16.f, 0.f, l)) * mix(.25f, 1.f, loin);
    if (abs(n.z) > .5f) { const float d = rc_nombre((p.xy - float2(0, -205)) / 22.f, int(c.b), 6) * 22.f; col = mix(col * .4f, float3(1.f, .86f, .40f) * 1.3f, smoothstep(c.grain, -c.grain, d)); }
    return col;
}
#endif
#ifndef RC_PAS
#define RC_PAS 72
#endif
#ifndef RC_FREIN
#define RC_FREIN .9f
#endif
struct RcSortie { float4 clip [[position]]; float3 monde; uint quelle [[flat]]; };
struct RcPixel { half4 couleur [[color(0)]]; float profondeur [[depth(any)]]; };
static float3 rc_boiteDe(constant RcCible& t) {
    const float3 l = t.taille.xyz + t.taille.w; const float c = abs(cos(t.suite.w)), s = abs(sin(t.suite.w));
    return float3(c * l.x + s * l.y, s * l.x + c * l.y, l.z);
}
vertex RcSortie rcSommet(uint n [[vertex_id]], uint i [[instance_id]], constant RcScene& s [[buffer(0)]], constant RcCible* cibles [[buffer(1)]]) {
    const uint b = 1u << n; // un cube en une bande de quatorze points
    const float3 q = float3((0x287au & b) != 0u, (0x02afu & b) != 0u, (0x31e3u & b) != 0u) * 2.f - 1.f;
    RcSortie r; r.monde = cibles[i].centre.xyz + q * rc_boiteDe(cibles[i]); r.quelle = i;
    const float3 v = r.monde - s.oeil.xyz;
    r.clip = float4(v.x * s.projection.x, -v.y * s.projection.y, (v.z - 2.f) * (12000.f / 11998.f), v.z); return r;
}
static float rc_carte(float3 p, thread const RcCtx& c, float mort, thread int& id) {
    float d = carte(p, c, id);
    if (mort >= 0.f) d = max(d, (mort * 1.35f - .1f - rc_nuage(p * .035f)) * 46.f); // vaincue, elle se consume
    return d;
}
fragment RcPixel rcPixel(RcSortie v [[stage_in]], constant RcScene& s [[buffer(0)]], constant RcCible* cibles [[buffer(1)]]) {
    constant RcCible& t = cibles[v.quelle];
    const float3 vers = v.monde - s.oeil.xyz; const float loin = max(length(vers), 1.f); const float3 regard = vers / loin, depart = s.oeil.xyz - t.centre.xyz, demi = rc_boiteDe(t);
    const float3 inv = 1.f / select(regard, float3(1e-6f), abs(regard) < 1e-6f), a = (-demi - depart) * inv, b = (demi - depart) * inv;
    const float3 bas = min(a, b), haut = max(a, b); const float entre = max(max(max(bas.x, bas.y), bas.z), 3.f), sort = min(min(haut.x, haut.y), haut.z);
    if (sort <= entre || loin < .5f * (entre + sort)) discard_fragment(); // la face du fond seule : chaque pixel ne marche qu'une fois
    // Une garde de verre mobile devant la sculpture, un plastron qui
    // épouse le couloir. Le cercle du choc naît au vrai point d'impact.
    if(t.centre.w>95.5f&&t.centre.w<97.5f){
        const bool garde=t.centre.w>96.5f;
        const float k=(-depart.z-t.taille.z)*inv.z;
        if(k<entre-.1f||k>sort+.1f)discard_fragment();
        const float2 uv=depart.xy+k*regard.xy;
        const float2 q=abs(uv)-t.taille.xy;
        const float rayon=garde?13.f:28.f;
        const float bord=length(max(q+rayon,0.f))+min(0.f,max(q.x,q.y)+rayon)-rayon;
        const float grain=max(.55f,s.projection.z*k);
        if(bord>grain)discard_fragment();
        const float vie=s.jeu.y;
        const float age=t.suite.y;
        const float2 choc=garde?t.plus.zw:t.etat.yz;
        const float bruit=length(uv-choc);
        const float uChoc=bruit-age*535.f;
        const float onde=s.reglages.x>.5f?0.f:exp(-age*2.7f)*exp(-abs(uChoc+13.f)*.046f)*(.58f+.42f*cos(.21f*uChoc));
        const float flash=s.reglages.x>.5f?0.f:exp(-age*6.f);
        const float contour=1.f-smoothstep(2.f,5.f+grain,abs(bord+4.f));
        const float2 u=uv/max(t.taille.xy,1.f);
        const float liseret=1.f-smoothstep(1.f,2.f+grain,abs(bord+(garde?11.f:18.f)));
        const float croix=1.f-smoothstep(0.f,1.f+grain,min(abs(uv.x),abs(uv.y)));
        const float verre=.5f+.5f*cos(4.5f*u.x-6.f*u.y);
        const float2 trame=abs(fract((uv+float2(24.f))/48.f)-.5f);
        const float filet=smoothstep(.467f,.499f,max(trame.x,trame.y));
        const float coins=smoothstep(.5f,.92f,min(abs(u.x),abs(u.y)));
        // La teinte appartient à l'adversaire et suit celle de sa piste.
        const float3 spectre=.53f+.47f*cos(float3(0.f,2.1f,4.2f)+t.etat.x*2.39f+.32f);
        const float3 ton=garde?mix(spectre,float3(1.f,.42f,.09f),.31f):mix(float3(1.f,.16f,.12f),float3(.19f,.81f,1.f),vie);
        const float base=garde?.22f+.12f*verre+.06f*croix:.048f+.055f*filet+.12f*flash;
        const float patin=garde?smoothstep(.72f,.81f,abs(u.x)):0.f;
        const float alpha=saturate(base+contour+.6f*liseret+onde+coins*.36f+flash*.24f+patin)*s.jeu.z*(1.f-smoothstep(-grain,grain,bord));
        if(alpha<.016f)discard_fragment();
        float3 col=ton*(.28f+.24f*verre+contour*.8f+.38f*liseret+coins*.5f)+float3(1.f,.97f,.88f)*(.38f*contour+onde+flash*.23f);
        if(garde){
            const float gorge=exp(-19.f*abs(abs(u.x)-.73f));
            const float joint=1.f-smoothstep(.09f,.17f,abs(u.y+.19f*abs(u.x)));
            const float aile=pow(saturate(1.f-abs(u.y+.51f)),6.f)+.44f*pow(saturate(abs(u.y)),4.f);
            const float3 chrome=float3(.035f,.055f,.09f)+float3(.76f,.85f,.97f)*aile+ton*(.2f+.8f*joint);
            col=mix(col,chrome,patin*(1.f-.61f*contour));
            col*=.67f;
            col+=ton*(gorge+.27f*joint+.41f*flash)+float3(1.f,.93f,.78f)*(.34f*contour+.42f*onde);
        }
        const float zf=regard.z*k;
        RcPixel r; r.couleur=half4(half3(col*alpha),half(alpha));
        r.profondeur=clamp((zf-2.f)*(12000.f/11998.f)/max(zf,2.f),0.f,1.f);return r;
    }

    if (t.centre.w > 97.5f && t.centre.w < 98.5f) { // le décor d'une salle d'arcade : on est dedans. Il se construit en petits carrés, du fond vers nous
        RcCtx c; c.genre = 98; c.a = t.etat.x; c.b = t.etat.y; c.c = t.etat.z; c.d = t.etat.w; c.age = t.suite.x; c.choc = 9.f; c.vie = 1.f; c.graine = 0.f; c.calme = s.reglages.x > .5f; c.temps = c.calme ? 0.f : s.projection.w; c.grain = s.projection.z * sort;
        c.l = t.taille.xyz; c.monde = s.reglages.yz; c.rang = s.jeu.w; c.boule = float3(s.boule.xyz - t.centre.xyz) + float3(0, 0, 170);
        const float3 q = depart + regard * sort, k = abs(q) / t.taille.xyz; const float3 n = k.x > k.y && k.x > k.z ? float3(-sign(q.x), 0, 0) : k.y > k.z ? float3(0, -sign(q.y), 0) : float3(0, 0, -sign(q.z)), p = q + float3(0, 0, 170);
        const float2 uv = floor((abs(n.x) > .5f ? p.zy : abs(n.y) > .5f ? p.xz : p.xy) / 38.f); const float seuil = .60f * (1.f - saturate((p.z + 420.f) / 1360.f)) + .36f * rc_hash2(uv + 7.f), la = t.plus.x * 1.04f - seuil;
        if (la < 0.f) discard_fragment();
        float3 fond=p;
#ifdef RC_VERRE
        // Projeter le fond à la profondeur du mur. La vague reste continue
        // dans les ouvertures, y compris après la disparition des fragments.
        float3 eau=float3(0.f);
        if(n.z<-.5f && !c.calme && s.ondeA.w<.55f){
            const float2 pente=regard.xy*inv.z;
            eau=br_ride(s.oeil.xyz,pente,s.ondeA)+br_ride(s.oeil.xyz,pente,s.ondeB);
            fond.xy+=eau.xy*9.f;
        }
#endif
        float3 col=decor(fond,n,regard,c);
#ifdef RC_VERRE
        col=mix(col,br_reflet(col,eau.z),0.45f);
#endif
        if (t.plus.x < .999f) col = mix(col, float3(.55f, .95f, 1.f), .85f * smoothstep(.10f, 0.f, la));
        col += max(0.f, col.r - .55f * (col.r + col.g + col.b)) * 0.55f * float3(0.f, 1.f, 1.f); const float z = regard.z * sort;
        RcPixel r; r.couleur = half4(half3(max(col, 0.f)), 1.h); r.profondeur = clamp((z - 2.f) * (12000.f / 11998.f) / max(z, 2.f), 0.f, 1.f); return r;
    }
    if(t.centre.w>99.5f){
        // Piste de duel. Les nervures suivent les vraies dimensions de
        // l'arène. Le mobile éclaire le sol et les bandes à sa verticale.
        const float3 p=depart+regard*sort;
        const float3 ratio=abs(p/t.taille.xyz);
        const bool cote=ratio.x>ratio.y;
        const bool loinDerriere=ratio.z>max(ratio.x,ratio.y);
        const float z=p.z+480.f;
        const float u=cote?p.y:p.x;
        const float v=cote?t.taille.y:t.taille.x;
        const float temps=s.reglages.x>.5f?0.f:t.etat.y;
        const float3 teinte=.53f+.47f*cos(float3(0.f,2.1f,4.2f)+t.etat.x*2.39f+.32f);
        const float3 neon=mix(float3(.08f,.8f,1.f),teinte,.52f);
        const float3 adverse=mix(float3(1.f,.21f,.048f),teinte,.14f);
        const float3 camp=mix(neon,adverse,smoothstep(360.f,515.f,z));
        const float rayon=length(p.xy);
        const float grain=rc_hash2(floor(p.xy*.83f));
        const float bord=abs(v-abs(u));
        const float2 cellule=abs(fract(float2(u,z)/float2(78.f,130.f))-.5f);
        const float grille=smoothstep(.467f,.499f,max(cellule.x,cellule.y));
        const float rail=abs(bord-16.f);
        const float traverse=min(abs(z-820.f),abs(z-440.f));
        const float ligne=min(rail,traverse);
        float3 col=float3(.006f,.009f,.023f)+camp*(.006f+.010f*grille+.06f*exp(-bord*.016f));
        const float fente=abs(fract(z/172.f)-.5f);
        col+=camp*(exp(-ligne*.087f)*.12f+.38f*(1.f-smoothstep(1.1f,3.8f,ligne)));
        col+=camp*exp(-.009f*abs(z-440.f))*.071f;
        col+=(cote?1.f:.35f)*camp*exp(-abs(bord-58.f)*.21f)*smoothstep(.06f,.15f,fente)*.28f;
        const float2 surPiste=cote?p.yz:p.xz;
        const float3 balle=s.boule.xyz-t.centre.xyz;
        const float2 d=surPiste-(cote?balle.yz:balle.xz);
        const float reflet=length(d*float2(1.f,.48f));
        col+=float3(.27f,.67f,1.f)*exp(-reflet*.011f)*.09f;
        if(loinDerriere){
            const float bande=abs(fract((rayon-temps*12.f)/54.f)-.5f);
            col=float3(.007f,.009f,.025f)+neon*(.05f+.07f*exp(-rayon*.006f)+.06f*exp(-bande*34.f));
        }
        col*=.94f+.06f*grain;
        const float profondeur=regard.z*sort;
        const float visible=s.jeu.z;
        RcPixel r;r.couleur=half4(half3(col*visible),half(visible));
        r.profondeur=clamp((profondeur-2.f)*(12000.f/11998.f)/max(profondeur,2.f),0.f,1.f);return r;
    }
    if (t.centre.w > 98.5f) { // le fond sombre
        const float2 q = (s.oeil.xy + regard.xy * entre - t.centre.xy) / max(t.taille.xy, 1.f); const float a = s.reglages.w * s.jeu.z * smoothstep(1.02f, .92f, max(abs(q.x), abs(q.y))) * mix(1.f, .62f, smoothstep(.2f, 1.1f, length(q))), zf = regard.z * entre;
        RcPixel r; r.couleur = half4(half3(s.ciel.rgb * .012f * a), half(a)); r.profondeur = clamp((zf - 2.f) * (12000.f / 11998.f) / max(zf, 2.f), 0.f, 1.f); return r;
    }
    RcCtx c; c.genre = int(t.centre.w + .5f); c.a = t.etat.x; c.b = t.etat.y; c.c = t.etat.z; c.d = t.etat.w; c.age = t.suite.x; c.choc = t.suite.y; c.vie = t.plus.x; c.graine = t.plus.y;
    c.temps = s.reglages.x > .5f ? 0.f : s.projection.w; c.grain = s.projection.z * max(length(depart), 1.f); c.l = t.taille.xyz; c.monde = s.reglages.yz; c.rang = s.jeu.w; c.calme = s.reglages.x > .5f;
    const float mort = t.suite.z, secoue = c.calme ? 0.f : .085f * exp(-6.5f * c.choc) * sin(27.f * c.choc); // un coup la fait trembler comme de la gelée
    const float3 echelle = 1.f / float3(1.f + secoue, 1.f - secoue, 1.f + secoue);
    float3 o = depart, r = regard; o.xy = rc_tour(o.xy, -t.suite.w); r.xy = rc_tour(r.xy, -t.suite.w); o *= echelle; r *= echelle;
    c.boule = s.boule.xyz - t.centre.xyz; c.boule.xy = rc_tour(c.boule.xy, -t.suite.w);
    // La marche. On garde le point le plus proche : au bord, il donne un contour doux au lieu d'escaliers.
    float k = entre, pres = 1e9f, kPres = entre; int id = 0, idPres = 0; bool touche = false; const float fin = max(.18f, .5f * c.grain);
    for (int i = 0; i < RC_PAS && k < sort; ++i) {
        const float d = rc_carte(o + r * k, c, mort, id);
        if (d < pres) { pres = d; kPres = k; idPres = id; }
        if (d < fin) { touche = true; break; }
        k += max(d * RC_FREIN, fin);
    }
    const float couvre = touche ? 1.f : 1.f - smoothstep(.0f, 1.5f * c.grain, pres);
    if (couvre < .02f) discard_fragment();
    if (!touche) { k = kPres; id = idPres; }
    const float3 p = o + r * k; const float e = max(.35f, .7f * c.grain); int rien; const float2 h = float2(1.f, -1.f);
    float3 n = normalize(h.xyy * rc_carte(p + h.xyy * e, c, mort, rien) + h.yyx * rc_carte(p + h.yyx * e, c, mort, rien) + h.yxy * rc_carte(p + h.yxy * e, c, mort, rien) + h.xxx * rc_carte(p + h.xxx * e, c, mort, rien) + 1e-6f);
#ifdef RC_VERRE
    float3 eau=float3(0.f);
    if(c.genre==1 && !c.calme && s.ondeA.w<.55f){
        const float2 pente=regard.xy*inv.z;
        eau=br_ride(s.oeil.xyz,pente,s.ondeA)+br_ride(s.oeil.xyz,pente,s.ondeB);
        n=normalize(n+float3(eau.xy*.53f,0.f));
    }
#endif
    RcMat m; m.couleur = float3(.5f); m.lueur = 0.f; m.brillant = .25f; m.metal = 0.f; m.peau = 0.f; matiere(p, n, id, c, m);
    // La lumière : une clé en haut à gauche, le ciel du lieu, et la boule, qui éclaire ce dont elle approche.
    const float3 jour = normalize(float3(-.46f, -.72f, -.52f)), oeil = -normalize(r);
    float ombre = 1.f; { float q = 6.f; for (int i = 0; i < 12; ++i) { const float d = rc_carte(p + n * 1.2f + jour * q, c, mort, rien); ombre = min(ombre, .5f + .5f * d / (.16f * q)); if (ombre < .02f || q > 190.f) break; q += clamp(d, 5.f, 30.f); } ombre = saturate(ombre); ombre = ombre * ombre * (3.f - 2.f * ombre); }
    float creux = 0.f; { float w = 1.f; for (int i = 1; i <= 4; ++i) { const float q = 5.f * float(i); creux += (q - rc_carte(p + n * q, c, mort, rien)) * w; w *= .62f; } creux = saturate(1.f - .055f * creux); }
    const float fresnel = pow(1.f - saturate(dot(n, oeil)), 4.f), rugueux = mix(12.f, 160.f, m.brillant * m.brillant);
    const auto eclairer = [&](float3 l) { const float d = dot(n, l); return mix(saturate(d), saturate(.55f + .45f * d) * .85f, m.peau); };
    const auto eclat = [&](float3 l) { return pow(saturate(dot(n, normalize(l + oeil))), rugueux) * (.10f + 1.5f * m.brillant * m.brillant) * saturate(3.f * dot(n, l)); };
    float3 col = m.couleur * (1.f - .6f * m.metal) * (s.cle.rgb * s.cle.w * eclairer(jour) * mix(ombre, 1.f, .25f * m.peau) + s.ciel.rgb * s.ciel.w * (.62f - .38f * n.y) * creux);
    col += mix(float3(1.f), m.couleur, m.metal) * (s.cle.rgb * s.cle.w * eclat(jour) * ombre + (.5f * s.ciel.rgb * s.ciel.w + .08f) * fresnel * (.35f + m.brillant) * creux);
    if (m.metal > 0.f) { const float3 q = reflect(-oeil, n); col += m.metal * m.couleur * (s.ciel.rgb * s.ciel.w * (.75f - .6f * q.y) + s.cle.rgb * pow(saturate(dot(q, jour)), 6.f) * ombre); }
    if (s.boule.w > 0.f) { const float3 l = c.boule - p; const float d = max(length(l), 1.f); col += float3(1.f, .93f, .82f) * (m.couleur * eclairer(l / d) + eclat(l / d)) * 1.5f * min(1.f, s.cle.w) / (1.f + pow(d / 105.f, 2.f)) * creux; }
    col += m.couleur * m.lueur * min(1.f, s.cle.w);
#ifdef RC_VERRE
    col=br_reflet(col,eau.z);
#else
    if(!c.calme&&c.choc<.55f){
        const float front=length(p.xy-t.plus.zw)-c.choc*340.f;
        const float ride=sin(front*.24f)*exp(-abs(front+13.f)*.058f-3.1f*c.choc);
        col=col*(1.f+.25f*ride)+float3(.17f,.38f,.46f)*max(ride,0.f);
    }
#endif
    if (mort >= 0.f) { const float bord = (mort * 1.35f - .1f - rc_nuage(p * .035f)) * 46.f; col = mix(col, float3(1.25f, .66f, .17f), smoothstep(-5.f, -.5f, bord)); }
    col += max(0.f, col.r - .55f * (col.r + col.g + col.b)) * 1.1f * float3(0.f, 1.f, 1.f);
    const float z = (s.oeil.xyz + regard * k).z - s.oeil.z;
    col = mix(col, s.ciel.rgb * min(s.ciel.w, 1.f) * .7f, 1.f - exp(-max(0.f, z - 1100.f) / 1500.f)); // il vient du fond, sorti de la brume
    const float o2 = couvre * smoothstep(0.f, .25f, s.jeu.z + (t.taille.x < 60.f ? 1.f : 0.f));
    RcPixel sortie; sortie.couleur = half4(half3(col * o2), half(o2)); sortie.profondeur = clamp((z - 2.f) * (12000.f / 11998.f) / max(z, 2.f), 0.f, 1.f); return sortie;
}

// Coupe arrondie du tore dans le plan du rayon, puis éclairage de la moitié visible.
static float mb_sat_ring(float3 d, float3 v, float zf, float3 n, float R, float th) {
    float den = dot(v, n);
    if (abs(den) < .045f) return 0.f;
    float zp = -dot(d, n) / den;
    float3 p = d + zp * v;
    float axial = dot(p, n);
    float3 pr = p - axial * n;
    float rr2 = dot(pr, pr);
    if (rr2 < 1.0e-6f) return 0.f;
    float rr = sqrt(rr2);
    float dr = rr - R;
    // Profil de section : rayon effectif légèrement gonflé de profil
    // pour garder un relief lisible sans changer les 16 formes.
    float halfw = max(th, .008f) * (1.0f + .28f * (1.0f - abs(den)));
    float qr = dr / halfw;
    float q2 = qr * qr;
    if (q2 >= 1.0f) return 0.f;
    float q = sqrt(q2);
    // Antialiasing proportionnel à l'épaisseur : stable du petit
    // rayon (quelques pixels) au grand rayon, sans fwidth.
    float aa = clamp(.14f + .18f * halfw, .10f, .30f);
    float mask = 1.0f - smoothstep(1.0f - aa, 1.0f, q);
    if (mask <= 0.f) return 0.f;
    float3 radial = pr / rr;
    float3 nt = radial * qr + n * (sign(den) * sqrt(max(0.f,1.f-q2)));
    if (zf > 0.f && zp + halfw*dot(nt,v) < zf) return 0.f;
    float view = saturate(dot(nt, v));
    // Trois lumières studio fixes : diffuse + reflet métallique net.
    float l1 = saturate(dot(nt, float3(-.39f, -.53f, -.75f)));
    float l2 = saturate(dot(nt, float3(.62f, .38f, -.68f)));
    float l3 = saturate(dot(nt, float3(.15f, .85f, .50f)));
    float diff = .38f * l1 + .30f * l2 + .22f * l3;
    float h1 = saturate(dot(nt, normalize(v + float3(-.39f, -.53f, -.75f))));
    float spec = pow(h1, 42.0f) * .85f + pow(saturate(dot(nt, normalize(v + float3(.62f, .38f, -.68f)))), 28.0f) * .35f;
    // Bord éclairé (fresnel doux) + cœur métallique, jamais de voile.
    float fres = pow(1.0f - view, 2.2f);
    float shade = clamp(.42f + diff + spec + .38f * fres * (1.0f - q), 0.0f, 1.1f);
    return smoothstep(.045f,.18f,abs(den)) * clamp(mask * shade * (.82f + .18f * saturate(zp + .4f)), 0.0f, 1.1f);
}
// Arc : même anneau, mais masque angulaire lisse aux deux extrémités.
// La base est construite sans normalisation d'un vecteur nul.
static float mb_sat_arc(float3 d, float3 v, float zf, float3 n, float R, float th, float cen, float wid) {
    float anneau = mb_sat_ring(d, v, zf, n, R, th);
    if (anneau <= 0.f) return 0.f;
    float den = dot(v, n);
    if (abs(den) < .045f) return 0.f;
    float3 p = d - (dot(d, n) / den) * v;
    float axial = dot(p, n);
    float3 pr = p - axial * n;
    float pr2 = dot(pr, pr);
    if (pr2 < 1.0e-6f) return 0.f;
    float3 up = (abs(n.y) < .9f) ? float3(0.0f, 1.0f, 0.0f) : float3(1.0f, 0.0f, 0.0f);
    float3 ax = cross(n, up);
    float axl = sqrt(dot(ax, ax));
    if (axl < 1.0e-5f) return anneau;
    ax = ax / axl;
    float3 ay = cross(n, ax);
    float3 ref = ax * cos(cen) + ay * sin(cen);
    float dir = dot(pr / sqrt(pr2), ref);
    // Extrémités douces et périodiques, sans dérivée.
    float w = clamp(wid, .05f, 3.0f);
    float cut = cos(w);
    float soft = cos(w * .62f);
    float ang = smoothstep(cut, soft, dir);
    // Légère atténuation du reflet au bout des arcs pour un relief propre.
    return clamp(anneau * ang, 0.0f, 1.1f);
}
// Perle de verre : sphère exacte, normale analytique, reflets nets,
// fresnel et ombre de contact douce sur la bille quand elle passe devant.
static float mb_sat_bead(float3 p, float3 d, float3 v, float zf, float rad) {
    float zp = dot(p, v);
    float3 q = (d - p + zp * v) / rad;
    float rho = dot(q, q);
    if (rho >= 1.f) return 0.f;
    float z = sqrt(max(0.f, 1.f - rho));
    float front = zp + z * rad;
    if (zf > 0.f && front < zf) return 0.f;
    // Normale de la sphère, déjà unitaire par construction.
    float3 nrm = q + v * z;
    // Antialiasing radial proportionnel au rayon : aucun fwidth.
    float aa = clamp(.10f + .22f * rad, .08f, .30f);
    float mask = 1.0f - smoothstep(1.0f - aa, 1.0f, sqrt(rho));
    if (mask <= 0.f) return 0.f;
    float view = saturate(dot(nrm, v));
    // Deux lumières studio : un reflet principal net, un reflet secondaire.
    float h1 = saturate(dot(nrm, normalize(v + float3(-.39f, -.53f, -.75f))));
    float h2 = saturate(dot(nrm, normalize(v + float3(.62f, .38f, -.68f))));
    float spec = pow(h1, 90.0f) * 1.05f + pow(h2, 36.0f) * .38f;
    float diff = .22f * saturate(dot(nrm, float3(-.39f, -.53f, -.75f)))
               + .16f * saturate(dot(nrm, float3(.62f, .38f, -.68f)));
    float fres = pow(1.0f - view, 3.0f);
    // Ombre de contact : plus la perle frôle la bille, plus son
    // bord inférieur est assombri ; elle reste opaque devant le chrome.
    float gap = (zf > 0.f) ? (front - zf) : 1.0f;
    float contact = 1.0f - .38f * (1.0f - smoothstep(0.0f, .22f, gap)) * (1.0f - z * .55f);
    float shade = clamp((.34f + .46f * z + diff + spec * 1.15f + .42f * fres) * contact, 0.0f, 1.1f);
    return clamp(mask * shade, 0.0f, 1.1f);
}
static float4 mb_satellites(float3 d, float3 v, float t, float4 a, float4 b, float4 h, float4 j) {
    float r2 = dot(d, d);
    float rd = sqrt(r2);
    float zf = (r2 < 1.0) ? sqrt(max(0.0, 1.0 - r2)) : 0.0;
    float3 acc = float3(0.0);
    float al = 0.0;
    float cadre = smoothstep(.43f, .73f, rd) * (1.f - smoothstep(1.49f, 1.55f, rd));
    if (cadre <= 0.f) return float4(0.f);
    float3 N1 = normalize(float3(0.35, 0.85, 0.40));
    float3 N2 = normalize(float3(-0.55, 0.45, 0.70));
    float3 N3 = normalize(float3(0.15, -0.30, 0.95));
    float3 N4 = normalize(float3(0.80, 0.35, -0.50));
    // Vitre géante : arceaux cyan
    if (a.x > 0.001) {
        float s1 = mb_sat_ring(d, v, zf, N1, 1.32+.035*sin(.9*t), 0.055);
        float s2 = mb_sat_ring(d, v, zf, N2, 1.42, 0.048);
        float3 c = float3(0.35, 1.15, 1.35);
        acc += c * s1 * a.x; acc += c * s2 * a.x * 0.85;
        al = max(al, max(s1, s2 * 0.85) * a.x);
    }
    // Minuscule : quatre griffes émeraude
    if (a.y > 0.001) {
        float s = 0.0;
        float an = t * 0.5;
        for(int i=0;i<4;++i) {
            float az = an + float(i)*1.5707963f;
            float3 axe = float3(cos(az),sin(az),0.f);
            float u = dot(axe,d);
            float ecart = abs(dot(d,float3(-axe.y,axe.x,0.f)));
            float griffe = abs(ecart - (u-1.05f)*.54f);
            s = max(s, (1.f-smoothstep(.027f,.08f,griffe))*smoothstep(1.f,1.11f,u)*(1.f-smoothstep(1.26f,1.4f,u)));
        }
        acc += float3(0.25, 1.15, 0.55) * s * a.y; al = max(al, s * a.y);
    }
    // a.z triple : trois lunes opalines
    if (a.z > 0.001) {
        float s = 0.0;
        float an = t * 0.7;
        float3 u = normalize(float3(1.0, 0.2, 0.0));
        float3 w = normalize(cross(N3, u));
        for (int i = 0; i < 3; i++) {
            float a2 = an + float(i) * 2.094;
            float3 p = (cos(a2) * u + sin(a2) * w) * 1.38 + N3 * 0.18 * sin(a2 * 0.5);
            float hit = mb_sat_bead(p, d, v, zf, 0.155);
            float3 c = float3(0.9, 0.8, 1.15) + float3(0.35 * sin(a2), 0.3 * sin(a2 + 2.0), 0.25 * sin(a2 + 4.0));
            acc += c * hit * a.z; s = max(s, hit);
        }
        al = max(al, s * a.z);
    }
    // Feu : escarbilles dorées
    if (a.w > 0.001) {
        float s = 0.0;
        for(int i=0;i<8;++i) {
            float age=fract(.72f*t+.38197f*float(i));
            float cote=(i%2==0?1.f:-1.f)*(.71f+.33f*cos(float(i)*2.1f)+.05f*sin(t*3.f+age*6.f));
            float3 p=float3(cote,-.62f-.82f*age,-.43f);
            float3 ecart=d-(p-v*dot(p,v));
            ecart.x+=.22f*ecart.y*cos(t*3.f+float(i));
            float e=length(ecart.xy*float2(58.f,21.f));
            s=max(s,(1.f-smoothstep(.25f,1.15f,e))*sin(3.14159f*age)*smoothstep(.99f,1.08f,rd));
        }
        acc += float3(1.35f, .52f, .05f)*s*a.w; al=max(al,s*a.w);
    }
    // Filet : treillis ambré
    if (b.x > 0.001) {
        float s = max(mb_sat_ring(d, v, zf, N1, 1.28, 0.032), mb_sat_ring(d, v, zf, N2, 1.28, 0.032));
        s = max(s, mb_sat_ring(d, v, zf, N3, 1.33+.06*sin(t), 0.043));
        acc += float3(1.25, 0.80, 0.30) * s * b.x; al = max(al, s * b.x);
    }
    // Ralenti : arcs givrés décalés
    if (b.y > 0.001) {
        float s = mb_sat_arc(d, v, zf, N1, 1.34, 0.055, t * 0.35, 1.1);
        s = max(s, mb_sat_arc(d, v, zf, N1, 1.34, 0.055, t * 0.35 + 3.14, 1.1));
        s = max(s, mb_sat_arc(d, v, zf, N2, 1.44, 0.045, -t * 0.25 + 1.57, 0.9));
        acc += float3(0.75, 1.15, 1.30) * s * b.y * 0.9; al = max(al, s * b.y * 0.9);
    }
    // b.z turbo : ailettes orange
    if (b.z > 0.001) {
        float s = 0.0;
        float an = t * 2.4;
        float3 u = normalize(float3(1.0, 0.0, 0.2));
        float3 w = normalize(cross(N4, u));
        for (int i = 0; i < 4; i++) {
            float a2 = an + float(i) * 1.57;
            float3 p = (cos(a2) * u + sin(a2) * w) * 1.34;
            s = max(s, mb_sat_bead(p, d, v, zf, 0.108));
        }
        acc += float3(1.35, 0.55, 0.18) * s * b.z; al = max(al, s * b.z);
    }
    // Envers : hélices violettes inversées
    if (b.w > 0.001) {
        float s = 0.0;
        float an = -t * 1.4;
        float3 u = normalize(float3(1.0, 0.1, 0.0));
        float3 w = normalize(cross(N2, u));
        for (int i = 0; i < 2; i++) {
            float a2 = an + float(i) * 3.14;
            float3 p = (cos(a2) * u + sin(a2) * w) * (1.28 + 0.12 * sin(a2 * 2.0)) + N2 * 0.28 * sin(a2);
            s = max(s, mb_sat_bead(p, d, v, zf, 0.13));
            s = max(s, mb_sat_arc(d,v,zf,N3,1.29,.088,-a2,.89));
        }
        acc += float3(0.75, 0.45, 1.25) * s * b.w; al = max(al, s * b.w);
    }
    // h.x colle : bulles de miel
    if (h.x > 0.001) {
        float s = mb_sat_bead(float3(.91+.08*sin(t*.8), -.61+.06*cos(t*.7), -.35), d, v, zf, .199);
        float s2 = mb_sat_bead(float3(-.9+.06*sin(t*.6+2.), .64+.08*cos(t*.8+1.), -.3), d, v, zf, .158);
        float s3 = mb_sat_bead(float3(.1, 1.11+.08*sin(t*.9), -.34), d, v, zf, .174);
        acc += float3(1.30, 0.85, 0.25) * max(max(s, s2), s3) * h.x * 0.85;
        al = max(al, max(max(s, s2), s3) * h.x * 0.85);
    }
    // Attraction : champ magnétique bicolore
    if (h.y > 0.001) {
        float s1 = mb_sat_ring(d, v, zf, normalize(float3(.8, .0, .55)), 1.30, 0.051);
        float s2 = mb_sat_bead(float3(0.0, -1.30+.07*sin(t), 0.0), d, v, zf, 0.122);
        float s3 = mb_sat_bead(float3(0.0, 1.30-.07*sin(t), 0.0), d, v, zf, 0.122);
        acc += float3(0.35, 0.85, 1.30) * s1 * h.y;
        acc += float3(1.25, 0.45, 0.35) * s2 * h.y;
        acc += float3(0.35, 0.85, 1.30) * s3 * h.y;
        al = max(al, max(max(s1, s2), s3) * h.y);
    }
    // Grosse boule : segments d’armure cuivrée
    if (h.z > 0.001) {
        float s = mb_sat_arc(d, v, zf, N1, 1.30, 0.07, t * 0.4, 0.55);
        s = max(s, mb_sat_arc(d, v, zf, N1, 1.30, 0.07, t * 0.4 + 2.09, 0.55));
        s = max(s, mb_sat_arc(d, v, zf, N1, 1.30, 0.07, t * 0.4 + 4.19, 0.55));
        s = max(s, mb_sat_arc(d, v, zf, N2, 1.40, 0.06, -t * 0.3 + 0.8, 0.6));
        acc += float3(1.25, 0.60, 0.30) * s * h.z; al = max(al, s * h.z);
    }
    // Gravité : anneau et satellite en dessous
    if (h.w > 0.001) {
        float s = mb_sat_ring(d, v, zf, normalize(float3(0.2, 0.95, 0.25)), 1.35, 0.045);
        float s2 = mb_sat_bead(float3(.36*sin(t*.9), 1.29, .31*cos(t*.9)), d, v, zf, .17);
        acc += float3(0.85, 0.75, 1.20) * s * h.w;
        acc += float3(1.15, 0.90, 0.55) * s2 * h.w;
        al = max(al, max(s, s2) * h.w);
    }
    // j.x coton : volutes douces
    if (j.x > 0.001) {
        float s = mb_sat_ring(d, v, zf, N1, 1.26+.08*sin(1.7*t+2.*d.x), .16) * 0.55;
        float s2 = mb_sat_ring(d, v, zf, N3, 1.37+.06*cos(1.25*t+3.*d.y), .13) * 0.45;
        acc += float3(1.05, 0.95, 0.85) * max(s, s2) * j.x; al = max(al, max(s, s2) * j.x);
    }
    // Disco : éclats en losange
    if (j.y > 0.001) {
        float s = 0.0;
        float an = t * 1.2;
        float3 u = normalize(float3(1.0, 0.0, 0.0));
        float3 w = normalize(cross(N3, u));
        for (int i = 0; i < 5; i++) {
            float a2 = an + float(i) * 1.256637f;
            float3 p = (cos(a2) * u + sin(a2) * w) * 1.31;
            float3 dif = d - (p-dot(p,v)*v);
            float2 k=abs(dif.xy)*float2(1.f,.86f);
            float hit=(zf>0.f&&dot(p,v)<zf)?0.f:(1.f-smoothstep(.005f,.065f,min(k.x,k.y)+.4f*max(k.x,k.y)));
            float tw = 0.78 + 0.22 * sin(t * 2.0 + float(i) * 2.0);
            s = max(s, hit * tw);
        }
        acc += float3(1.10, 1.10, 1.20) * s * j.y; al = max(al, s * j.y);
    }
    // Arc-en-ciel : prisme multicolore
    if (j.z > 0.001) {
        float s = 0.0;
        float an = t * 0.8;
        float3 u = normalize(float3(1.0, 0.0, 0.0));
        float3 w = normalize(cross(N3, u));
        for (int i = 0; i < 3; i++) {
            float a2 = an + float(i) * 2.094;
            float rr = 1.22 + 0.16 * sin(a2);
            float3 p = (cos(a2) * u + sin(a2) * w) * rr + N3 * 0.22 * cos(a2);
            float hit = mb_sat_bead(p, d, v, zf, 0.115);
            float hue = fract(a2 * 0.159 + 0.13);
            float3 c = float3(0.6 + 0.6 * sin(6.283 * hue), 0.6 + 0.6 * sin(6.283 * hue + 2.09), 0.6 + 0.6 * sin(6.283 * hue + 4.19)) + 0.35;
            acc += c * hit * j.z; s = max(s, hit);
        }
        al = max(al, s * j.z);
    }
    // j.w pluie : cascade descendante
    if (j.w > 0.001) {
        float s = 0.0;
        for (int i=0; i<6; ++i) {
            float descente = 2.f*fract(t*.63f+float(i)/6.f)-1.f;
            float3 p = float3((i%2==0?-1.f:1.f)*(1.13f+.06f*cos(9.f*float(i))), descente, -.24f);
            float goutte = mb_sat_bead(p,d,v,zf,.108f);
            s = max(s,goutte*(1.f-smoothstep(.71f,.97f,abs(descente))));
        }
        acc += float3(0.55, 0.85, 1.35) * s * j.w; al = max(al, s * j.w);
    }
    al = clamp(al * cadre, 0.0, 0.85);
    if (al <= 0.0001) return float4(0.0);
    acc *= cadre;
    float lum = max(0.0001, max(max(acc.x, acc.y), acc.z));
    return float4(acc * min(1.0, 1.45*al / lum), al);
}

// Les cinq lieux sont dessinés par Plateau.metal, y compris le personnage.
// Ici on raccorde le plan en relief au couloir et à la corde d'Astral.metal.
// Alpha est la couverture réelle des triangles de l'acteur après anticrénelage.

// Les atlas ont déjà l'étalonnage de Cycles. Remonter en HDR avant de passer
// dans la courbe commune de Composition.metal, pour garder les noirs et la peau.
static float3 planVersHDR(float3 rgb) {
    const float3 y = (clamp(rgb, 0.f, 1.f) - .18f) / 1.20f + .18f;
    const float3 a = 2.51f - 2.43f * y, b = .03f - .59f * y;
    const float3 x = (sqrt(b * b + .56f * a * y) - b) / (2.f * a);
    return mix(float3(tripLum(x)), x, .87f) * .94f + max(rgb - 1.f, 0.f) * .32f;
}

fragment half4 raccordImage(VoileSortie s [[stage_in]], constant Camera& c [[buffer(0)]],
                            constant TripU& t [[buffer(1)]], texture2d<float> vue [[texture(0)]],
                            texture2d<float> plan [[texture(2)]]) {
    constexpr sampler lisse(filter::linear, address::clamp_to_edge);
    const float2 taille = float2(vue.get_width(), vue.get_height());
    const TripVue v = voileVue(s.uv, taille, c, t);
    const float q = saturate(t.sortie), temps = t.horloge;
    const float2 uv = float2(v.ecran.x, -v.ecran.y);
    const float4 sujet = plan.sample(lisse, s.uv);
    float3 col = planVersHDR(sujet.rgb);
    const float3 image = vue.sample(lisse, s.uv).rgb;
    // La mise au point suit le visage. Les motifs fins du tapis, de la
    // couverture et des tentures balayent sinon le regard pendant le travelling.
    const bool matin = t.phase > 4.5f;
    const float avance = astPas(.094f,.142f,q) * (1.f - astPas(.295f,.334f,q));
    const float recul = astPas(.346f,.405f,q) * (1.f - astPas(.565f,.646f,q));
    const float mouvement = matin ? .54f * astPas(.025f,.15f,t.fin) * (1.f - astPas(.55f,.69f,t.fin))
                                  : max(avance, recul);
    if (t.confort < .5f && mouvement > 0.f && sujet.a < .999f) {
        // Diaphragme à huit points allongé dans le sens du défilement.
        // Écarter les échantillons de la silhouette pour ne pas la dédoubler.
        const float2 axe = float2(uv.x, -uv.y) - float2(.08f, -.1f);
        const float2 direction = axe / max(length(axe), .1f);
        const float2 travers = float2(-direction.y, direction.x);
        const float2 pas = float2(1.f / v.format, 1.f) * (.002f + .006f * mouvement);
        float3 somme = sujet.rgb * 1.5f;
        float poids = 1.5f;
        for (int i = 0; i < 8; ++i) {
            const float ang = float(i) * 2.39996323f;
            const float2 decal = direction * (cos(ang) * (1.f + min(length(axe), 1.4f)))
                               + travers * sin(ang);
            const float2 coord = saturate(s.uv + decal * pas * sqrt((float(i) + .5f) * .125f));
            const float4 voisin = plan.sample(lisse, coord, level(0.f));
            const float part = 1.f - smoothstep(.01f, .16f, voisin.a);
            somme += voisin.rgb * part;
            poids += part;
        }
        float3 fond = somme / poids;
        const float rouge = max(fond.r - max(fond.g, fond.b), 0.f);
        fond += rouge * float3(-.09f,.14f,.09f);
        // Resserrement progressif des hautes lumières du fond. La texture
        // de l'acteur et la lumière des plans fixes restent à pleine définition.
        fond = fond * (.86f / (1.f + .48f * tripLum(fond))) + float3(.012f,.011f,.017f);
        col = mix(col, planVersHDR(fond), mouvement * (1.f - sujet.a));
    }
    if (matin) {
        // Seule la fin gagnée utilise cette passe. Le jour se lève lentement.
        const float p = saturate(t.fin);
        const float3 ambre = float3(.84f,.64f,.43f);
        col = mix(mix(image, ambre, astPas(0.f,.06f,p)), col, astPas(.045f,.15f,p));
        return half4(half3(max(col, 0.f)), 1.h);
    }
    col *= astPas(0.f,.081f,q);
    if (t.confort > .5f)
        return half4(half3(col * (1.f - astPas(.235f,.298f,q))), 1.h);

    const astS_SortieVue w = astS_sortieOuvertureVue(max(.30f,q),temps,v.focale,0.f);
    const float3 d = astS_sortieDirection(w,uv);
    const float pix = v.pixel * v.focale;
    const float arrive = astPas(.965f,1.f,q);
    float fait = 0.f, profondeur = 1e5f;
    if (q > .215f) {
        // Écho de part et d'autre du vrai contour, limité à la montée du cri.
        const float onde = astPas(.215f,.43f,q) * (1.f - astPas(.56f,.81f,q));
        const float2 pas = float2((.002f + .012f * onde) / v.format, .001f);
        const float gauche = plan.sample(lisse, s.uv - pas).a;
        const float droite = plan.sample(lisse, s.uv + pas).a;
        const float3 spectre = float3(.34f,.12f,.73f) * gauche + float3(.06f,.58f,.75f) * droite;
        col += spectre * (onde * .46f * (1.f - sujet.a));
        const float vague = astPas(.30f,.54f,q);
        const float rayon = length(uv - float2(0.f,-.19f));
        const float passage = vague * 2.15f - .23f - rayon;
        const float vaguelette = exp(-54.f * passage * passage);
        const float3 froid = tripLum(col) * float3(.48f,.79f,1.22f) + float3(.012f,.015f,.05f);
        col = mix(col, froid, smoothstep(-.19f,.23f,passage));
        col += AST_ARGENT * vaguelette * (.055f + .15f * sujet.a);
        col *= mix(1.f, mix(.085f,.75f,sujet.a), astPas(.405f,.635f,q));
        col *= 1.f - astPas(.615f,.86f,q);
        col += astS_sortiePoussiere(w.oeil,d,1400.f,temps,pix) * vague * (1.f - arrive);
    }
    if (q > .50f) {
        // La pose du couloir se reforme depuis la profondeur réelle de ses parois.
        const float2 e = float2(d.x,-d.y) / max(d.z,.05f) * v.focale;
        const float hors = length(w.avant.xy) / max(w.avant.z,.05f) * v.focale;
        const float2 a = .5f + .5f * e / float2(v.format,1.f) / (1.f + min(hors,.30f));
        const float3 g = astHaut(d);
        const float paroi = min(tripParoi(v.oeil,g,v.demi),9000.f);
        const float3 point = float3(v.oeil.xy,-512.f) + g * paroi;
        profondeur = paroi * max(dot(d,w.avant),.1f);
        const float avance = .53f + .47f * saturate((q - .52f) / .41f);
        const float marge = min(min(a.x,1.f-a.x),min(a.y,1.f-a.y));
        const float dedans = d.z > .05f ? smoothstep(0.f,.10f,marge+.11f*(1.f-smoothstep(.26f,.36f,hors))) : 0.f;
        const float monte = saturate((q-.56f)/.44f);
        fait = mix(astS_sortieCondense(astHaut(point),avance) * dedans, 1.f, astPas(.91f,.995f,q));
        float3 couloir = mix(vue.sample(lisse,clamp(a,0.f,1.f)).rgb,image,arrive);
        couloir = mix(tripLum(couloir) * float3(.80f,.92f,1.14f),couloir,astPas(.10f,.85f,monte));
        col = mix(col,couloir * exp(-2.6f*(1.f-monte)*(1.f-monte)),fait);
        col += AST_ARGENT * (.12f * fait * (1.f - fait) * (1.f - monte));
    }
    if (q > .20f) {
        const astS_Corde corde = astS_cordeOuverture(w,q,temps);
        const float4 l = astS_cordeRayon(w,uv,corde,profondeur,pix);
        const float visible = 1.f - sujet.a * (1.f - astPas(.575f,.745f,q));
        col = col * (1.f - l.a * visible) + l.rgb * visible;
    }
    // Garder le regard et les matières nettes. Les étincelles apparaissent
    // à la montée de la musique, dans le décor autour du personnage.
    col += astS_sortieVibration(uv,q,temps,0.f) * astPas(.105f,.245f,q) * mix(.32f,.012f,sujet.a);
    return half4(half3(max(col,0.f)),1.h);
}

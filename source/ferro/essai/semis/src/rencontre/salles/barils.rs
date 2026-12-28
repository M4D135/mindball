use super::*;

const OURS: i32 = 1;
const BARIL: i32 = 2;
const VOL: i32 = 3;
const POUTRE: i32 = 4;
const K_RAYON: f32 = 37.0;
const K_PLAN: f32 = 745.0;
const K_BORD: f32 = 348.0;

// Les étages se rapprochent du joueur. Le fût passe devant la poutre qu'il quitte.
fn plan(i: i32) -> f32 {
    K_PLAN - 104.0 * i as f32
}

fn sol(i: i32, x: f32) -> f32 {
    12.0 + 96.0 * i as f32 + (if (i & 1) != 0 { -0.04 } else { 0.04 }) * x
}

// Même passage des mains au fût libre que dans Barils.metal. Y croît vers le sol.
fn porte(a: f32) -> (f32, f32) {
    ((58.0 - 170.0 * a) * 0.78 - 21.0, -92.0)
}

fn placer(cibles: &mut Cibles, t: f32) {
    // L'ours se promène sur le premier plan.
    if let Some(indice) = premiere(cibles, OURS) {
        let c = &mut cibles[indice];
        c.x = -120.0 + 170.0 * (0.42 * t).sin();
        let y = sol(0, c.x) - 13.0 - c.ly - 6.0 * (3.0 * t).sin().abs() * (1.0 - c.b);
        c.y = y;
        c.tour = 4.0 * (1.5 * t).sin() * (1.0 - c.a.abs());
    }
}

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], s: &mut Salle<'_>) {
    for i in 0..3 {
        if let Some(indice) = creer(
            cibles,
            POUTRE,
            [0.0, sol(i, 0.0), plan(i)],
            [372.0, 13.0, 56.0],
            1,
        ) {
            let c = &mut cibles[indice];
            c.decor = true;
            c.b = i as f32;
            c.tour = if (i & 1) != 0 { -2.29 } else { 2.29 };
            c.marge = 34.0;
        }
    }
    if let Some(indice) = creer(
        cibles,
        OURS,
        [-120.0, -120.0, K_PLAN + 46.0],
        [72.0, 70.0, 45.0],
        10 + (s.rang / 2).min(4),
    ) {
        let c = &mut cibles[indice];
        c.compte = true;
        c.ronde = true;
        c.marge = 105.0;
        c.finit = 1.9;
        c.points = 60;
    }
    p[1] = 1.4;
    placer(cibles, 0.0);
}

pub(super) fn pas(
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    s: &mut Salle<'_>,
    b: &Boule,
    v: &Vitre,
    dt: f32,
) {
    let Some(indice_ours) = premiere(cibles, OURS) else {
        return;
    };
    placer(cibles, s.depuis);
    let cache = (s.depuis % 5.0) > 3.5 && cibles[indice_ours].a.abs() < 0.3;
    let cache_valeur = if cache { 1.0 } else { 0.0 };
    {
        let c = &mut cibles[indice_ours];
        c.b += (cache_valeur - c.b) * f32::min(1.0, 7.0 * dt);
        c.dure = c.b > 0.6;
        regard(c, b, 300.0, 200.0, 4.0, dt);
    }
    let mut en_route = compter(cibles, BARIL);
    for k in cibles.iter() {
        if vive(k) && k.genre == VOL && k.danger {
            en_route += 1;
        }
    }
    p[1] -= dt;
    {
        let c = &mut cibles[indice_ours];
        c.a += ((if p[1] < 0.8 { 1.0 } else { 0.0 }) - c.a) * f32::min(1.0, 7.0 * dt);
    }
    if p[1] <= 0.0 && en_route < 2 {
        let ours = cibles[indice_ours];
        let (dy, dz) = porte(ours.a);
        if let Some(indice_baril) = creer(
            cibles,
            BARIL,
            [ours.x, ours.y + dy, ours.z + dz],
            [K_RAYON, K_RAYON, 40.0],
            1,
        ) {
            let k = &mut cibles[indice_baril];
            k.marge = 8.0;
            k.points = 40;
            k.b = if hasard(s.tirage) < 0.2 { 1.0 } else { 0.0 };
            if k.b > 0.0 {
                k.points = 160;
            }
            k.reste = 0;
            k.compteur = entre(s.tirage, -210.0, 210.0);
            k.finit = 0.5;
            // Les mains vides redescendent sans dupliquer le fût qui vient de partir.
            cibles[indice_ours].a = -ours.a;
        }
        p[1] = f32::max(1.5, 2.7 - 0.12 * s.rang as f32) + entre(s.tirage, 0.0, 0.5);
    }
    let vite = 330.0 + 16.0 * (s.rang.min(8) as f32);
    for indice in 0..cibles.len() {
        let est_baril = {
            let k = &cibles[indice];
            vive(k) && k.genre == BARIL
        };
        if est_baril {
            let (x, y, z, a, dore, faut_sauter) = {
                let k = &mut cibles[indice];
                let sens = if (k.reste & 1) != 0 { -1.0 } else { 1.0 };
                let haut = sol(k.reste, k.x) - 13.0 - K_RAYON;
                let au_bord = sens * k.x >= K_BORD;
                let tombe = au_bord || k.y < haut - 2.0;
                k.vx = sens * vite * (if tombe { 0.35 } else { 1.0 });
                // Le moteur a déjà appliqué la vitesse en x avant le pas de salle.
                let vers_bord = ((sens * k.x - K_BORD + 154.0) / 154.0).clamp(0.0, 1.0);
                let depart = if k.reste == 0 {
                    K_PLAN - 46.0
                } else {
                    plan(k.reste)
                };
                k.z = depart + (plan(k.reste + 1) - depart) * vers_bord * vers_bord;
                if au_bord {
                    k.x = sens * K_BORD;
                    k.vx = 0.0;
                }
                k.d = if tombe { k.d + 1500.0 * dt } else { 0.0 };
                k.a += sens * vite / K_RAYON * dt * (if tombe { 0.5 } else { 1.0 });
                if au_bord && k.reste < 2 {
                    if k.y + k.d * dt >= sol(k.reste + 1, k.x) - 13.0 - K_RAYON {
                        k.reste += 1;
                        k.y = sol(k.reste, k.x) - 13.0 - K_RAYON;
                        k.d = 0.0;
                    } else {
                        k.y += k.d * dt;
                    }
                } else {
                    k.y = if tombe {
                        f32::min(haut, k.y + k.d * dt)
                    } else {
                        haut
                    };
                }
                // Après la chute, le sens change. Attendre la cible sur la deuxième poutre.
                let faut = k.reste == 1 && k.x <= k.compteur;
                if faut {
                    k.genre = 0;
                }
                (k.x, k.y, k.z, k.a, k.b, faut)
            };
            if faut_sauter {
                // Il prend son élan et saute vers la vitre.
                let destination = s.viser(v, 190.0, 90.0);
                if let Some(indice_vol) =
                    s.lancer(cibles, VOL, [x, y, z], destination, 1.7, K_RAYON + 4.0)
                {
                    let w = &mut cibles[indice_vol];
                    w.a = a;
                    w.b = dore;
                    w.marge = 10.0;
                }
            }
        } else if vive(&cibles[indice]) && cibles[indice].genre == VOL {
            cibles[indice].a += 8.0 * dt;
        }
    }
}

pub(super) fn coup(
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    _s: &mut Salle<'_>,
    indice: usize,
    _b: &mut Boule,
    _morte: bool,
) {
    if cibles[indice].genre == OURS && p[1] < 0.8 {
        p[1] = 0.8;
    }
}

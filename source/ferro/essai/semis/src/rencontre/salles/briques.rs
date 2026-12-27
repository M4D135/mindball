use super::*;

pub(super) const BRIQUE: i32 = 1;
const CAPSULE: i32 = 2;
const K_LARGE: usize = 7;
const K_HAUT: usize = 5;

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], s: &mut Salle<'_>) {
    // Image du mur, puis huit briques spéciales sans doublon.
    p[0] = (2.99 * hasard(s.tirage)).floor();
    let mut sorte = [0i32; K_LARGE * K_HAUT];
    let mut k = 0;
    while k < 8 {
        let i = (34.99 * hasard(s.tirage)) as i32;
        if sorte[i as usize] == 0 {
            sorte[i as usize] = if k < 4 { 2 } else { 3 };
            k += 1;
        }
    }
    for (i, mut sorte_case) in sorte.into_iter().enumerate() {
        let rang = i / K_LARGE;
        let col = i % K_LARGE;
        if sorte_case == 0 && rang == 0 && (col & 1) != 0 {
            sorte_case = 1;
        }
        // Gradin en V, créneaux et vague. L'écart entre colonnes est
        // constant, les cinq briques d'une colonne se déplacent ensemble.
        let decalage = match p[0] as i32 {
            0 => 27.0 * col.abs_diff(3) as f32,
            1 => 78.0 * (col % 2) as f32,
            _ => 40.0 + 39.0 * (col as f32 * 0.96).sin(),
        };
        if let Some(indice) = creer(
            cibles,
            BRIQUE,
            [
                114.0 * (col as f32 - 3.0),
                -186.0 + decalage + 66.0 * rang as f32,
                700.0,
            ],
            [53.0, 29.0, 30.0],
            if sorte_case == 1 { 2 } else { 1 },
        ) {
            let c = &mut cibles[indice];
            c.compte = true;
            c.a = rang as f32;
            c.b = sorte_case as f32;
            c.c = col as f32;
            c.points = if sorte_case == 1 { 90 } else { 50 };
            c.marge = 10.0;
            c.finit = 0.55;
        }
    }
}

pub(super) fn pas(
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    s: &mut Salle<'_>,
    _b: &Boule,
    _v: &Vitre,
    dt: f32,
) {
    // Le temps de boule perçante expire, les briques respirent en profondeur.
    p[1] = f32::max(0.0, p[1] - dt);
    for c in cibles.iter_mut() {
        if vive(c) && c.genre == BRIQUE {
            c.z = 655.0 + 22.0 * c.a + 9.0 * (1.1 * s.depuis + 0.7 * c.c + 0.5 * c.a).sin();
            c.d = if p[1] > 0.0 { 1.0 } else { 0.0 };
        }
    }
    if compter(cibles, BRIQUE) == 0 {
        for c in cibles.iter_mut() {
            if c.genre == BRIQUE {
                c.genre = 0;
            }
        }
        let image = p[0];
        monter(cibles, p, s);
        p[0] = image;
    }
}

fn sauter(cibles: &mut Cibles, s: &mut Salle<'_>, indice_source: usize, source: Cible) {
    // Une brique de poudre emporte ses voisines, de proche en proche.
    for indice in 0..cibles.len() {
        let doit = {
            let k = &cibles[indice];
            indice != indice_source
                && vive(k)
                && k.genre == BRIQUE
                && (k.a - source.a).abs() < 1.5
                && (k.c - source.c).abs() < 1.5
        };
        if !doit {
            continue;
        }
        // Mort marquée avant de poursuivre, pour ne détruire chaque case qu'une fois.
        let (points, sorte, copie) = {
            let k = &mut cibles[indice];
            k.mort = 0.0;
            k.vies = 0;
            (k.points, k.b, *k)
        };
        s.etat.points += points;
        s.dire(CASSE, &copie);
        if sorte > 1.5 && sorte < 2.5 {
            sauter(cibles, s, indice, copie);
        }
    }
}

pub(super) fn coup(
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    s: &mut Salle<'_>,
    indice: usize,
    b: &mut Boule,
    morte: bool,
) {
    let cible = cibles[indice];
    if cible.genre == CAPSULE {
        if cible.b < 0.5 {
            p[1] = 4.0;
        }
        return;
    }
    if !morte {
        return;
    }
    // Boule perçante déjà passée : elle ne revient pas.
    if p[1] > 0.0 && !b.feu && (b.z - cible.z).abs() > cible.lz + s.rayon {
        b.vz = -b.vz;
    }
    if cible.b > 1.5 && cible.b < 2.5 {
        sauter(cibles, s, indice, cible);
    }
    if cible.b > 2.5
        && let Some(indice_capsule) = creer(
            cibles,
            CAPSULE,
            [cible.x, cible.y, cible.z - 40.0],
            [40.0, 26.0, 26.0],
            1,
        )
    {
        let k = &mut cibles[indice_capsule];
        k.cadeau = true;
        k.solide = false;
        k.b = if hasard(s.tirage) < 0.55 { 0.0 } else { 1.0 };
        k.points = if k.b < 0.5 { 50 } else { 250 };
        let u = k.z / 430.0;
        k.vz = -430.0;
        k.vx = (entre(s.tirage, -180.0, 180.0) - k.x) / u;
        k.vy = (entre(s.tirage, -80.0, 80.0) - k.y) / u;
        k.marge = 12.0;
        k.finit = 0.35;
    }
}

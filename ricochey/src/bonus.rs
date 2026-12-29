//! C1, bonus et aimants. L'édition des niveaux emploie Y vers le bas.
//! Les conversions f32 intermédiaires font partie de la simulation.
use crate::{
    Ball,
    impacts::{Score, ricochey_points},
    ricochey_time,
};

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Plan {
    pub x: f64,
    pub y: f64,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Terrain {
    pub demi: Plan,
    pub rayon: f32,
}

impl Terrain {
    pub(crate) fn echelle(self) -> Plan {
        Plan {
            x: (self.demi.x - self.rayon as f64).max(40.),
            y: (self.demi.y - self.rayon as f64).max(40.),
        }
    }
    fn echelle_simple(self) -> (f32, f32) {
        (
            (self.demi.x as f32 - self.rayon).max(40.),
            (self.demi.y as f32 - self.rayon).max(40.),
        )
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_demi(
    d: Plan,
    base: f32,
    difficulte: i32,
    stage: i32,
    bonus: f32,
) -> f32 {
    let taille = match difficulte {
        0 => 2.,
        2 => 0.5,
        _ => 1.,
    };
    let progression = (1. - 0.01 * (stage as f32 / 2.).floor()).max(0.45);
    (base * taille * progression * bonus).clamp(45., d.x.min(d.y).max(45.) as f32)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_balle_monde(t: Terrain, p: Plan) -> Plan {
    let e = t.echelle();
    Plan {
        x: p.x * e.x,
        y: p.y * e.y,
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_pad_monde(d: Plan, p: Plan, demi: f32) -> Plan {
    Plan {
        x: p.x * (d.x - demi as f64).max(0.),
        y: p.y * (d.y - demi as f64).max(0.),
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_couvre(p: Plan, b: Plan, marge: f32) -> bool {
    (b.x - p.x).abs() <= marge as f64 && (b.y - p.y).abs() <= marge as f64
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Aimant {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub cote: i32,
    pub portee: f32,
    pub force: f32,
}
#[repr(C)]
#[derive(Clone, Copy)]
pub struct Attraction {
    pub vitesse: Plan,
    pub touche: bool,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_aimant(
    mut a: Attraction,
    t: Terrain,
    b: Plan,
    z: f64,
    m: Aimant,
    dt: f32,
) -> Attraction {
    let dz = ((z - m.z as f64) as f32).abs();
    if dz > m.portee || m.portee <= 1. {
        return a;
    }
    a.touche = true;
    let e = t.echelle();
    let (ex, ey) = (e.x as f32, e.y as f32);
    let force = (1. - dz / m.portee) * m.force * dt;
    match m.cote {
        ..=-1 => {
            let x = (m.x as f64 * (t.demi.x / 360.)) as f32 - (b.x * ex as f64) as f32;
            let y = m.y - (-b.y * ey as f64) as f32;
            let l = (x * x + y * y).sqrt();
            if l > 1. {
                a.vitesse.x += (force * (x / l) / ex) as f64;
                a.vitesse.y += (force * (-y / l) / ey) as f64;
            }
        }
        0 => a.vitesse.x -= (force / ex) as f64,
        1 => a.vitesse.x += (force / ex) as f64,
        2 => a.vitesse.y += (force / ey) as f64,
        _ => a.vitesse.y -= (force / ey) as f64,
    }
    a
}
/// Une seule saturation après le cumul des aimants, y compris au bord de portée.
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_attraction(a: Attraction) -> Plan {
    if !a.touche {
        return a.vitesse;
    }
    Plan {
        x: a.vitesse.x.clamp(-0.72_f32 as f64, 0.72_f32 as f64),
        y: a.vitesse.y.clamp(-0.62_f32 as f64, 0.62_f32 as f64),
    }
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Objet {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub genre: u8,
    pub masque: bool,
}
#[repr(C)]
pub struct Contact {
    pub raquette: Plan,
    pub trajet: f64,
    pub demi: f32,
    pub index: i32,
    pub par_bille: bool,
    pub differe: bool,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_prise(c: Contact, i: i32, o: Objet, pris: bool) -> bool {
    if c.par_bille != (c.index >= 0) || pris || o.masque || (c.differe && o.genre == 10) {
        return false;
    }
    if c.index >= 0 {
        return c.index == i;
    }
    // L'original écarte le bonus sur des comparaisons fausses pour un NaN : une
    // raquette sans position le prend.
    let marge = f64::from(c.demi + 30.);
    let trop_tot = c.trajet < f64::from(o.z);
    let a_cote = (c.raquette.x - f64::from(o.x)).abs() > marge
        || (c.raquette.y + f64::from(o.y)).abs() > marge;
    !(trop_tot || a_cote)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_paire(o: Objet, p: Objet) -> bool {
    matches!(o.genre, 14 | 15) && matches!(p.genre, 14 | 15) && o.z == p.z
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Effets {
    pub brouillard: f32,
    pub colle: f32,
    pub perce: f32,
    pub rapide: f32,
}
#[repr(C)]
pub struct Bonus {
    pub vitesse: Plan,
    pub jumelle: Plan,
    pub score: Score,
    pub effets: Effets,
    pub vies: i32,
    pub largeur: f32,
    pub vz: f32,
    pub duree: f32,
    pub bouclier: bool,
    pub double: bool,
    pub multiple: bool,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_bonus(
    mut s: Bonus,
    genre: u8,
    ferro: bool,
    collee: bool,
    plafond: f32,
    pad: Plan,
) -> Bonus {
    // Le x2 obtenu sur cette prise ne vaut qu'à partir de la prise suivante.
    s.score = ricochey_points(s.score, ferro, 3);
    s.multiple = false;
    match genre {
        0 => s.vies = (s.vies + 1).min(9),
        1 => s.largeur = (s.largeur * 1.3).min(2.4),
        2 => s.largeur = (s.largeur * 0.75).max(0.42),
        3 => s.score.multiplicateur = 12.,
        4 => s.bouclier = true,
        5 => s.effets.brouillard = 5.,
        6 => s.effets.colle = 5.,
        7 | 13 if !collee => {
            s.vitesse.x *= 0.6_f32 as f64;
            s.vitesse.y *= 0.6_f32 as f64;
            s.vz *= 0.6;
        }
        8 => {
            if !collee {
                let signe = ((s.vz > 0.) as i32 - (s.vz < 0.) as i32) as f32;
                s.vz = signe * plafond.min(s.vz.abs() * 1.2);
            }
            s.effets.rapide = 4.;
        }
        9 => s.effets.perce = 7.,
        10 => s.multiple = !collee,
        11 => {
            s.double = true;
            s.duree = 14.;
            s.jumelle = pad;
        }
        _ => {}
    }
    s
}
#[repr(C)]
#[derive(Default)]
pub struct Multi {
    pub balles: [Ball; 2],
    pub nombre: i32,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_multi(
    t: Terrain,
    b: Ball,
    extras: i32,
    service: f32,
    plafond: f32,
) -> Multi {
    let (ex, ey) = t.echelle_simple();
    let mut m = Multi {
        nombre: (5 - extras).clamp(0, 2),
        ..Multi::default()
    };
    for k in 0..m.nombre {
        let angle = (k + 1) as f32 * 0.6;
        let signe = if k == 0 { 1. } else { -1. };
        let vx = (b.vx as f32 + angle.cos() * 200. * signe / ex).clamp(-1300. / ex, 1300. / ex);
        let vy = (b.vy as f32 + angle.sin() * 200. / ey).clamp(-1300. / ey, 1300. / ey);
        m.balles[k as usize] = Ball {
            vx: vx as f64,
            vy: vy as f64,
            vz: plafond.min((service * 0.6).max(b.vz.abs())),
            sx: 0.,
            sy: 0.,
            ..b
        };
    }
    m
}
#[repr(C)]
#[derive(Clone, Copy)]
pub struct Cible {
    pub p: Plan,
    pub profondeur: f32,
    pub trouvee: bool,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_cible(c: Cible, p: Plan, z: f32, collee: bool) -> Cible {
    if !collee && z >= 0. && (!c.trouvee || z < c.profondeur) {
        Cible {
            p,
            profondeur: z,
            trouvee: true,
        }
    } else {
        c
    }
}
#[repr(C)]
pub struct Jumelle {
    pub p: Plan,
    pub duree: f32,
    pub active: bool,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_jumelle(
    mut j: Jumelle,
    c: Cible,
    t: Terrain,
    demi: f32,
    dt: f32,
) -> Jumelle {
    if !j.active {
        return j;
    }
    j.duree -= dt;
    if j.duree <= 0. {
        j.active = false;
        j.duree = 0.;
        return j;
    }
    let mut cible = Plan::default();
    if c.trouvee {
        let b = ricochey_balle_monde(t, c.p);
        cible.x = (b.x / (t.demi.x as f32 - demi).max(1.) as f64).clamp(-1., 1.);
        cible.y = (b.y / (t.demi.y as f32 - demi).max(1.) as f64).clamp(-1., 1.);
    }
    let k = (dt * 5.).min(1.) as f64;
    j.p.x += (cible.x - j.p.x) * k;
    j.p.y += (cible.y - j.p.y) * k;
    j
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_renvoi(
    t: Terrain,
    b: Ball,
    p: Plan,
    service: f32,
    plafond: f32,
) -> Ball {
    let w = ricochey_balle_monde(t, Plan { x: b.x, y: b.y });
    let (ex, ey) = t.echelle_simple();
    let axe = |d: f64, e: f32| ((d as f32 * 10.).clamp(-1300., 1300.) / e) as f64;
    Ball {
        vx: axe(w.x - p.x, ex),
        vy: axe(w.y - p.y, ey),
        sx: 0.,
        sy: 0.,
        depth: 1.,
        vz: plafond.min(service.max(b.vz.abs())),
        ..b
    }
}
#[repr(C)]
pub struct Horloge {
    pub effets: Effets,
    pub temps: f32,
    pub depassements: i32,
    pub expire: bool,
    pub perte: bool,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_horloge(
    mut h: Horloge,
    stage: i32,
    difficulte: i32,
    invincible: bool,
    dt: f32,
) -> Horloge {
    let e = &mut h.effets;
    for v in [&mut e.brouillard, &mut e.colle, &mut e.perce, &mut e.rapide] {
        *v = (*v - dt).max(0.);
    }
    h.temps -= dt;
    h.expire = h.temps <= 0.;
    h.perte = false;
    if h.expire {
        h.temps = ricochey_time(stage)
            * match difficulte {
                0 => 1.18,
                2 => 0.88,
                _ => 1.,
            };
        h.depassements += 1;
        h.perte = (stage >= 2 || h.depassements > 2) && !invincible;
    }
    h
}

#[cfg(test)]
mod tests {
    use super::*;
    fn terrain() -> Terrain {
        Terrain {
            demi: Plan { x: 360., y: 250. },
            rayon: 40.,
        }
    }
    #[test]
    fn jumelle_ignore_la_balle_collee_et_departage_sans_remplacer() {
        let p = Plan { x: 1., y: 0. };
        let libre = Cible {
            p,
            profondeur: 0.,
            trouvee: false,
        };
        let c = ricochey_cible(libre, p, 0., true);
        assert!(!c.trouvee);
        let c = ricochey_cible(c, p, 9., false);
        let c = ricochey_cible(c, Plan::default(), 9., false);
        let c = ricochey_cible(c, Plan::default(), -1., false);
        let j = Jumelle {
            p: Plan::default(),
            duree: 1.,
            active: true,
        };
        let j = ricochey_jumelle(j, c, terrain(), 105., 0.1);
        assert_eq!(j.p.x, 0.5);
        let j = ricochey_jumelle(j, c, terrain(), 105., 1.);
        assert!(!j.active);
        assert_eq!(j.p.x, 0.5);
    }
    #[test]
    fn multiballe_limitee_a_six() {
        let b = Ball {
            vz: -1750.,
            sx: 9.,
            ..Default::default()
        };
        for n in 0..=5 {
            let m = ricochey_multi(terrain(), b, n, 1120., 1300.);
            assert_eq!(m.nombre, (5 - n).min(2));
            for b in &m.balles[..m.nombre as usize] {
                assert_eq!(b.vz, 1300.);
                assert_eq!(b.sx, 0.);
            }
        }
    }
    #[test]
    fn pas_de_saturation_hors_portee() {
        let a = Attraction {
            vitesse: Plan { x: 4., y: -9. },
            touche: false,
        };
        let m = Aimant {
            x: 0.,
            y: 0.,
            z: 10.,
            cote: 3,
            portee: 5.,
            force: 800.,
        };
        let pas =
            |z| ricochey_attraction(ricochey_aimant(a, terrain(), Plan::default(), z, m, 0.01));
        assert_eq!(pas(16.).y, -9.);
        assert_eq!(pas(15.).y, -0.62_f32 as f64);
    }
    #[test]
    fn grace_des_deux_premiers_stages() {
        let h = |n| Horloge {
            effets: Effets {
                brouillard: 0.,
                colle: 0.,
                perce: 0.,
                rapide: 0.,
            },
            temps: 0.,
            depassements: n,
            expire: false,
            perte: false,
        };
        assert!(!ricochey_horloge(h(1), 1, 0, false, 0.01).perte);
        assert!(ricochey_horloge(h(2), 1, 0, false, 0.01).perte);
        assert!(ricochey_horloge(h(0), 2, 0, false, 0.01).perte);
        assert!(!ricochey_horloge(h(3), 2, 0, true, 0.01).perte);
    }
}

mod conversions {
    use crate::pilote::V;
    impl From<V> for crate::bonus::Plan {
        fn from(V { x, y }: V) -> Self {
            Self { x, y }
        }
    }
    impl From<crate::bonus::Plan> for V {
        fn from(p: crate::bonus::Plan) -> Self {
            Self { x: p.x, y: p.y }
        }
    }
}

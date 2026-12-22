//! Pas de simulation C1. Le déplacement dans le couloir est en double
//! précision. Le lissage de la raquette et les impulsions conservent
//! les conversions intermédiaires de la version de référence.
use crate::{
    Ball,
    bonus::{Plan, Terrain},
    impacts::{Score, ricochey_points},
};

#[repr(C)]
pub struct Mouvement {
    pub pad: Plan,
    pub delta: Plan,
    pub distance: f64,
    pub vitesse: f32,
}
#[repr(C)]
pub struct Entree {
    pub limite: f64,
    pub x: f32,
    pub y: f32,
    pub difficulte: i32,
    pub absolue: bool,
    pub avance: bool,
    pub turbo: bool,
    pub rapide: bool,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_deplacement(
    mut m: Mouvement,
    e: Entree,
    profondeur: f32,
    vz: f32,
    pas: f64,
) -> Mouvement {
    let dt = pas as f32;
    let axe = |p: f64, lissage: f64, v: f32| {
        let n = if e.absolue {
            v.clamp(-1., 1.) as f64
        } else {
            p + v.clamp(-2., 2.) as f64 * (1.65 * dt) as f64
        };
        let position = n.clamp(-1., 1.);
        (position, lissage * 0.5 + (position - p))
    };
    (m.pad.x, m.delta.x) = axe(m.pad.x, m.delta.x, e.x);
    (m.pad.y, m.delta.y) = axe(m.pad.y, m.delta.y, e.y);
    let coefficient = match e.difficulte {
        0 => 0.9f32,
        2 => 1.12,
        _ => 1.,
    };
    let croisiere = if e.rapide { 525. } else { 500. };
    let cible = if e.turbo {
        1400.
    } else if e.avance {
        croisiere
    } else {
        0.
    } * coefficient;
    let variation = if e.turbo { 2100. } else { 1300. } * coefficient * dt;
    let d = cible - m.vitesse;
    m.vitesse = if d * d < 1e-8 {
        cible
    } else {
        m.vitesse + d.clamp(-variation, variation)
    };
    if profondeur > 0. && profondeur < 320. && vz > 0. {
        m.vitesse = m.vitesse.min(vz * 0.85);
    }
    if e.limite >= 0. {
        m.vitesse = m
            .vitesse
            .min(((e.limite - m.distance).max(0.) / pas) as f32);
    }
    m.distance += m.vitesse as f64 * pas;
    m
}
#[repr(C)]
pub struct Vie {
    pub score: Score,
    pub vies: i32,
    pub sauve: bool,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_perte(mut score: Score, vies: i32, bouclier: bool) -> Vie {
    if !bouclier {
        score.combo = 0;
        score.duree = 0.;
    }
    Vie {
        score,
        vies: if bouclier { vies } else { (vies - 1).max(0) },
        sauve: bouclier,
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_service_position(t: Terrain, p: Plan) -> Plan {
    let e = t.echelle();
    Plan {
        x: (p.x / e.x).clamp(-0.92f32 as f64, 0.92f32 as f64),
        y: (p.y / e.y).clamp(-0.78f32 as f64, 0.78f32 as f64),
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_service(p: Plan, vies: i32, vitesse: f32, libre: bool) -> Ball {
    let mut b = Ball {
        x: p.x,
        y: p.y,
        depth: 1.,
        ..Ball::default()
    };
    if libre {
        b.vx = if vies % 2 == 0 { -0.48f32 } else { 0.48f32 } as f64;
        b.vy = 0.36f32 as f64;
        b.vz = vitesse;
    }
    b
}
#[repr(C)]
pub struct Maintien {
    pub duree: f32,
    pub relance: bool,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_maintien(
    duree: f32,
    dt: f32,
    lancer: bool,
    avance: bool,
    tenu: bool,
) -> Maintien {
    let duree = duree + dt;
    Maintien {
        duree,
        relance: lancer || (avance && !tenu) || duree >= 2.,
    }
}

#[repr(C)]
pub struct Renvoi {
    pub vitesse: Plan,
    pub rotation: Plan,
    pub score: Score,
    pub vollee: i32,
    pub rebonds: i32,
    pub qualite: i32,
    pub vz: f32,
    pub intensite: f32,
}
#[repr(C)]
pub struct Frappe {
    pub decalage: Plan,
    pub delta: Plan,
    pub score: Score,
    pub vollees: i32,
    pub rebonds: i32,
    pub demi: f32,
    pub vz: f32,
    pub service: f32,
    pub plafond: f32,
    pub ferro: bool,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_frappe(t: Terrain, f: Frappe) -> Renvoi {
    let portee = (f.demi + t.rayon).max(1.);
    let vitesse = f.vz.abs();
    let e = t.echelle();
    let axe = |ecart: f64, delta: f64, limite: f64| {
        let glisse = delta as f32 * (limite as f32 - f.demi).max(0.);
        let mut v = (ecart as f32 * 10. + glisse * 1.6).clamp(-1300., 1300.);
        let bord = ecart as f32 / portee;
        if bord.abs() > 0.72 {
            let u = ((bord.abs() - 0.72) / (1. - 0.72)).min(1.);
            let s = u * u * (3. - 2. * u);
            let max = 1300f32.max(vitesse);
            v = (v + bord.signum() * vitesse * s).clamp(-max, max);
        }
        (v, glisse * 4.2)
    };
    let (mut vx, sx) = axe(f.decalage.x, f.delta.x, t.demi.x);
    let (vy, sy) = axe(f.decalage.y, f.delta.y, t.demi.y);
    let vz = f.plafond.min(f.service.max(vitesse));
    if vz >= f.plafond * 0.985 && vx.abs() < 140. && vy.abs() < 140. {
        vx += if f.vollees % 2 == 0 { 320. } else { -320. };
    }
    let distance = f.decalage.x.abs().max(f.decalage.y.abs());
    let qualite = if distance > (portee * 0.78) as f64 {
        2
    } else if distance <= (portee * 0.20) as f64 {
        1
    } else {
        0
    };
    let mut score = f.score;
    score.combo += 1;
    score.duree = 3.;
    score = ricochey_points(score, f.ferro, 4);
    if qualite == 2 {
        score = ricochey_points(score, f.ferro, 5);
    }
    Renvoi {
        vitesse: Plan {
            x: (vx / e.x as f32) as f64,
            y: (vy / e.y as f32) as f64,
        },
        rotation: Plan {
            x: (sx / e.x as f32) as f64,
            y: (sy / e.y as f32) as f64,
        },
        score,
        vollee: f.vollees + 1,
        rebonds: f.rebonds + 1,
        qualite,
        vz,
        intensite: (0.55 + vz.abs() / 5200.).clamp(0.55, 1.),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn service_bloque() {
        let p = Plan { x: 0.11, y: -0.65 };
        let b = ricochey_service(p, 4, 1250., false);
        assert_eq!((b.x, b.y, b.depth, b.vz, b.vx), (p.x, p.y, 1., 0., 0.));
        assert!(ricochey_service(p, 4, 1250., true).vx < 0.);
        assert!(ricochey_service(p, 3, 1250., true).vx > 0.);
    }
    #[test]
    fn relance_sur_front_ou_delai() {
        assert!(!ricochey_maintien(0., 0.01, false, true, true).relance);
        assert!(ricochey_maintien(0., 0.01, false, true, false).relance);
        assert!(ricochey_maintien(1.99, 0.01, false, false, false).relance);
    }
}

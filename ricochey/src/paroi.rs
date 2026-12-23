//! ReliefParoi.hpp et découpage des deux fronts dans Mac.mm.
//! Les positions de fragment restent celles de la paroi avant découpage.
use ferro_rendu::V4;
#[repr(C)]
#[derive(Default, Debug, Clone, Copy, PartialEq)]
pub struct Pose {
    pub centre: V4,
    pub taille: V4,
    pub angles: V4,
    pub teinte: V4,
    pub matiere: V4,
    pub ouvertures: [[V4; 2]; 2],
}
const _: () = assert!(size_of::<Pose>() == 144);
#[derive(Debug, PartialEq, Eq, Clone, Copy)]
pub enum Peau {
    Objet,
    Relief,
    Capsule,
}
fn face(p: &Pose, demi: V4, large: bool) -> i32 {
    let c = p.centre.0;
    for i in [0, 1] {
        let dist = (c[i].abs() - demi.0[i]).abs();
        if p.taille.0[i] <= 5. && if large { dist < 8. } else { dist <= 4. } {
            return (i as i32 + 1) * if c[i] < 0. { -1 } else { 1 };
        }
    }
    0
}
fn zone(p: &Pose, f: i32, onde: V4) -> Option<[f32; 2]> {
    if onde.0[3] <= 0. {
        return None;
    }
    let k = f.unsigned_abs() as usize - 1;
    let [c, t, o] = [p.centre.0, p.taille.0, onde.0];
    let normal = c[k] - f.signum() as f32 * 0.5 * t[k] - o[k];
    let travers = ((o[1 - k] - c[1 - k]).abs() - t[1 - k] * 0.5).max(0.);
    let r = 2030. * (o[3] - 0.001).clamp(0., 1.) + 52.;
    let z2 = r * r - normal * normal - travers * travers;
    if z2 <= 0. {
        return None;
    }
    let dz = z2.sqrt();
    let a = (c[2] - t[2] * 0.5).max(o[2] - dz);
    let b = (c[2] + t[2] * 0.5).min(o[2] + dz);
    (b > a).then_some([a, b])
}
pub fn tranches(
    p: &Pose,
    demi: V4,
    ondes: [V4; 2],
    volume: f32,
    relief: bool,
    mut dessiner: impl FnMut(&Pose, Peau),
) {
    if p.taille.0[2] <= 180. || p.centre.0[3] as i32 > 1 {
        return dessiner(p, Peau::Objet);
    }
    if volume > 0.001 {
        let f = face(p, demi, true);
        if f != 0 {
            let mut q = *p;
            q.ouvertures[1][1].0[3] = f as f32;
            return dessiner(&q, Peau::Capsule);
        }
    }
    let f = if relief { face(p, demi, false) } else { 0 };
    if f == 0 {
        return dessiner(p, Peau::Objet);
    }
    let mut debut = f32::INFINITY;
    let mut fin = f32::NEG_INFINITY;
    for o in ondes {
        if let Some([a, b]) = zone(p, f, o) {
            debut = debut.min(a);
            fin = fin.max(b);
        }
    }
    if fin - debut <= 0.01 {
        return dessiner(p, Peau::Objet);
    }
    let z = p.centre.0[2];
    let dz = p.taille.0[2] * 0.5;
    for (a, b, peau) in [
        (z - dz, debut, Peau::Objet),
        (debut, fin, Peau::Relief),
        (fin, z + dz, Peau::Objet),
    ] {
        if b - a <= 0.01 {
            continue;
        }
        let mut q = *p;
        q.centre.0[2] = (a + b) * 0.5;
        q.taille.0[2] = b - a;
        q.ouvertures[1][1].0[3] = if peau == Peau::Relief { f as f32 } else { 0. };
        dessiner(&q, peau)
    }
}
/// Projection des masques d'écran de la raquette et de son éventuel double.
pub fn cadre(
    oeil: V4,
    monde: V4,
    projection: V4,
    profondeur: f32,
    a: f32,
    position: [f64; 2],
) -> V4 {
    if profondeur <= 2. {
        return V4::default();
    }
    let sv = 0.5 * projection.0[2] / (monde.0[1] * profondeur);
    let su = sv * projection.0[1] / projection.0[0];
    let x = position[0] as f32 * (monde.0[0] - a).max(40.);
    let y = -(position[1] as f32) * (monde.0[1] - a).max(40.);
    V4([
        0.5 + (x - oeil.0[0]) * su,
        0.5 + (y - oeil.0[1]) * sv,
        a * su,
        a * sv,
    ])
}
#[unsafe(no_mangle)]
unsafe extern "C" fn ricochey_cadre(v: &[V4; 5], d: f32, a: f32, x: f64, y: f64, out: &mut V4) {
    *out = cadre(v[4], v[1], v[0], d, a, [x, y]);
}
#[unsafe(no_mangle)]
extern "C" fn ricochey_exposition(arcade: bool, stage: i32, clair: bool, sombre: bool) -> f32 {
    if arcade {
        -0.2
    } else if stage == 0 || clair {
        0.34
    } else if sombre {
        -0.05
    } else {
        0.1
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn faces_et_volume() {
        let p = Pose {
            centre: V4([-100., 0., 500., 0.]),
            taille: V4([2., 120., 1000., 0.]),
            ..Default::default()
        };
        let monde = V4([100., 60., 0., 0.]);
        let ondes = [V4([-99., 0., 400., 0.05]), V4([-99., 0., 600., 0.05])];
        let mut v = vec![];
        tranches(&p, monde, ondes, 0., true, |q, s| v.push((*q, s)));
        assert_eq!(v.len(), 3);
        assert_eq!(v[1].1, Peau::Relief);
        assert_eq!(v[1].0.ouvertures[1][1].0[3], -1.);
        assert!((v.iter().map(|q| q.0.taille.0[2]).sum::<f32>() - 1000.).abs() < 0.0001);
        tranches(&p, monde, ondes, 0.1, true, |_, s| {
            assert_eq!(s, Peau::Capsule)
        });
        tranches(&p, monde, ondes, 0., false, |_, s| {
            assert_eq!(s, Peau::Objet)
        });
    }
}

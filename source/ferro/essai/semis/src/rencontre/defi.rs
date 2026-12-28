//! Duel de fond de couloir. La seule munition est la balle en jeu.
//! Un retour sur la garde est neutre. Derrière elle, le plastron encaisse.
mod pas;
mod style;
use super::{
    Boule, Cible, Dit, NB_CIBLES,
    actes::{self, Etat, Vitre},
};

const FOND: usize = NB_CIBLES - 2;
const GARDE: usize = NB_CIBLES - 1;
const PLAQUE: i32 = 96;
const RAQUETTE: i32 = 97;
const FACE: f32 = 820.;
const BUT: f32 = 940.;

/// Le chrono a expiré en plein échange. Le plastron reste solide ;
/// aucune frappe ne rapporte de point après l'annonce du résultat.
#[unsafe(no_mangle)]
pub extern "C" fn trip_arene_dernier_tir(b: &mut Boule, rayon: f32) -> bool {
    if !b.la || b.vz <= 0. || b.z < BUT - rayon {
        return false;
    }
    b.z = BUT - rayon;
    b.vz = -b.vz;
    true
}

#[repr(C)]
pub struct Cadre {
    id: i32,
    rang: i32,
    mx: f32,
    my: f32,
    rayon: f32,
    dt: f32,
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_defi_monter(c: &mut [Cible; NB_CIBLES], m: &Cadre) {
    if m.id == 11 {
        // Le corps du rival n'est pas une cible. Sa garde et le plastron
        // occupent les mêmes plans de contact que pour les onze autres.
        c[0] = Cible {
            genre: 1,
            z: 600.,
            lx: 189.,
            ly: 156.,
            lz: 108.,
            ..Cible::default()
        };
    }
    for a in &mut c[..FOND] {
        if a.genre == 0 {
            continue;
        }
        if a.danger || a.renvoyee || (m.id == 8 && a.genre == 2) {
            *a = Cible::default();
            continue;
        }
        a.decor = true;
        a.compte = false;
        a.solide = false;
        a.dure = false;
        a.vx = 0.;
        a.vy = 0.;
        a.vz = 0.;
        a.z = (1190. + (a.z - 600.) * 0.68).max(BUT + 12. + a.lz + a.marge);
    }
    let vie = 6 + m.rang.clamp(0, 8) / 3;
    c[FOND] = Cible {
        genre: PLAQUE,
        z: BUT + 6.,
        lx: m.mx,
        ly: m.my,
        lz: 6.,
        marge: 1.,
        compte: true,
        vies: vie,
        toutes: vie,
        points: 75,
        a: m.id as f32,
        ..Cible::default()
    };
    c[GARDE] = Cible {
        genre: RAQUETTE,
        z: FACE + 7.,
        lx: 96.,
        ly: 64.,
        lz: 7.,
        marge: 2.,
        dure: true,
        points: 0,
        a: m.id as f32,
        ..Cible::default()
    };
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_defi_garde(
    c: &mut [Cible; NB_CIBLES],
    p: &mut [f32; 8],
    m: &Cadre,
    temps: f32,
    balles: &[Boule; 6],
    nb: i32,
) {
    let v = &balles[..nb.clamp(0, 6) as usize];
    let b = v
        .iter()
        .filter(|b| b.la && b.vz > 0. && b.z <= FACE)
        .min_by(|a, b| ((FACE - a.z) * b.vz).total_cmp(&((FACE - b.z) * a.vz)))
        .or_else(|| v.iter().find(|b| b.la))
        .copied()
        .unwrap_or_default();
    let cadre = [(m.mx - 40.).max(40.), (m.my - 40.).max(40.)];
    p[7] = c[GARDE].compteur;
    let [x, y, l, h] = style::garde(m.id, m.rang, temps, m.dt, &b, cadre, p);
    let g = &mut c[GARDE];
    g.lx = l.min(m.mx * 0.40);
    g.ly = h.min(m.my * 0.40);
    g.b = g.x;
    g.c = g.y;
    g.x = x.clamp(g.lx - m.mx, m.mx - g.lx);
    g.y = y.clamp(g.ly - m.my, m.my - g.ly);
    let (dx, dy) = (g.x - g.b, g.y - g.c);
    let vies = c[FOND].vies;
    let total = c[FOND].toutes;
    for a in &mut c[..FOND] {
        if a.genre == 0 {
            continue;
        }
        a.x += dx * 0.32;
        a.y += dy * 0.24;
        a.vies = vies;
        a.toutes = total;
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_defi_contact(
    e: &mut Etat,
    c: &mut [Cible; NB_CIBLES],
    m: &Cadre,
    v: &Vitre,
    a: &Boule,
    b: &mut Boule,
) -> i32 {
    if !b.la || b.vz <= 0. || e.phase != actes::JOUE {
        return -1;
    }
    let face = FACE - m.rayon;
    if b.z < face {
        return -1;
    }
    let g = c[GARDE];
    let franc = a.la && a.z <= face && b.z > a.z;
    let f = if franc {
        ((face - a.z) / (b.z - a.z)).clamp(0., 1.)
    } else {
        1.
    };
    let dx = (a.x - g.b) * (1. - f) + (b.x - g.x) * f;
    let dy = (a.y - g.c) * (1. - f) + (b.y - g.y) * f;
    let ecart = (dx.abs() - g.lx).max(0.).hypot((dy.abs() - g.ly).max(0.));
    let pare = franc && ecart <= m.rayon;
    let but = BUT - m.rayon;
    if !pare && b.z < but {
        return -1;
    }
    let indice = if pare { GARDE } else { FOND };
    let frappe = if pare { face } else { but };
    let z = b.z;
    let u = if a.la && z > a.z {
        ((frappe - a.z) / (z - a.z)).clamp(0., 1.)
    } else {
        1.
    };
    b.x = a.x + (b.x - a.x) * u;
    b.y = a.y + (b.y - a.y) * u;
    b.z = frappe;
    let cadre = [(m.mx - 40.).max(40.), (m.my - 40.).max(40.)];
    let numero = c[GARDE].reste;
    let [vx, vy] = style::retour(
        m.id,
        m.rang,
        numero,
        b,
        v,
        cadre,
        [(dx / g.lx).clamp(-1., 1.), (dy / g.ly).clamp(-1., 1.)],
    );
    c[GARDE].reste = numero.saturating_add(1);
    let dt = ((z - frappe) / b.vz).clamp(0., m.dt);
    b.vz = -b.vz;
    b.z += dt * b.vz;
    b.vx = vx.clamp(-super::K_COTE_X, super::K_COTE_X);
    b.vy = vy.clamp(-super::K_COTE_Y, super::K_COTE_Y);
    b.x = (b.x + dt * b.vx).clamp(-cadre[0], cadre[0]);
    b.y = (b.y + dt * b.vy).clamp(-cadre[1], cadre[1]);
    if c[FOND].vies <= 0 {
        return -1;
    }
    c[GARDE].compteur = if pare && !b.feu {
        c[GARDE].compteur + 1.
    } else {
        0.
    };
    if pare && b.feu {
        // Feu rebondit comme une garde, mais marque pour le joueur.
        c[GARDE].choc = 0.;
        return actes::trip_rencontre_frapper(e, &mut c[FOND], 1);
    }
    let cible = &mut c[indice];
    if !pare {
        cible.b = b.x;
        cible.c = b.y;
    }
    let puissance = e.force.max(1);
    let signal = actes::trip_rencontre_frapper(e, cible, puissance);
    if !pare {
        for p in &mut c[..FOND] {
            if p.genre != 0 {
                p.choc = 0.;
            }
        }
    }
    signal
}

#[cfg(test)]
mod tests {
    use super::*;

    fn cadre() -> Cadre {
        Cadre {
            id: 11,
            rang: 0,
            mx: 390.,
            my: 260.,
            rayon: 40.,
            dt: 0.01,
        }
    }

    #[test]
    fn dernier_tir_ne_revient_que_du_plastron_et_une_seule_fois() {
        for rayon in [20., 40., 64.] {
            let mut b = Boule {
                z: BUT - rayon,
                vz: 1150.,
                ..Boule::default()
            };
            assert!(!trip_arene_dernier_tir(&mut b, rayon));
            b.la = true;
            b.z -= 0.01;
            assert!(!trip_arene_dernier_tir(&mut b, rayon));
            b.z += 2.;
            assert!(trip_arene_dernier_tir(&mut b, rayon));
            assert_eq!((b.z, b.vz), (BUT - rayon, -1150.));
            assert!(!trip_arene_dernier_tir(&mut b, rayon));
        }
    }

    #[test]
    fn automate_derriere_le_but_sans_cible_parasite() {
        let mut c = [Cible::default(); NB_CIBLES];
        trip_defi_monter(&mut c, &cadre());
        assert_eq!(c.iter().filter(|a| a.genre != 0).count(), 3);
        let tete = c[0];
        assert!(tete.decor && !tete.compte && !tete.solide);
        assert!(tete.z - tete.lz > c[FOND].z + c[FOND].lz);
        assert!(c[GARDE].dure && c[GARDE].solide && c[FOND].compte);
        assert!(c.iter().all(|a| !a.danger && !a.renvoyee));
    }

    #[test]
    fn monter_plastron_et_garde_large() {
        let mut c = [Cible::default(); NB_CIBLES];
        trip_defi_monter(&mut c, &cadre());
        assert_eq!(c[FOND].vies, 6);
        assert_eq!(c[FOND].points, 75);
        assert_eq!(c[GARDE].genre, RAQUETTE);
        assert!(c[GARDE].lx >= 82. && c[GARDE].ly >= 54.);
    }

    #[test]
    fn feu_rebondit_et_prend_un_point() {
        let mut c = [Cible::default(); NB_CIBLES];
        trip_defi_monter(&mut c, &cadre());
        c[GARDE].x = 0.;
        c[GARDE].y = 0.;
        c[GARDE].b = 0.;
        c[GARDE].c = 0.;
        c[GARDE].lx = 96.;
        c[GARDE].ly = 64.;
        let mut e = Etat {
            phase: actes::JOUE,
            force: 1,
            ..Etat::default()
        };
        let v = Vitre {
            demi: 38.,
            ..Vitre::default()
        };
        let avant = Boule {
            x: 0.,
            y: 0.,
            z: 775.,
            vz: 1000.,
            la: true,
            ..Boule::default()
        };
        let mut b = Boule {
            x: 0.,
            y: 0.,
            z: 785.,
            vz: 1000.,
            la: true,
            feu: true,
            ..Boule::default()
        };
        assert_eq!(
            trip_defi_contact(&mut e, &mut c, &cadre(), &v, &avant, &mut b),
            1
        );
        assert!(b.vz < 0.);
        assert_eq!(c[FOND].vies, 5);
    }

    #[test]
    fn garde_dur_et_fond_renvoient() {
        let mut c = [Cible::default(); NB_CIBLES];
        trip_defi_monter(&mut c, &cadre());
        c[GARDE].lx = 96.;
        c[GARDE].ly = 64.;
        let mut e = Etat {
            phase: actes::JOUE,
            force: 1,
            ..Etat::default()
        };
        let v = Vitre::default();
        let avant = Boule {
            z: 775.,
            vz: 1000.,
            la: true,
            ..Boule::default()
        };
        let mut b = Boule {
            z: 785.,
            vz: 1000.,
            la: true,
            ..Boule::default()
        };
        assert_eq!(
            trip_defi_contact(&mut e, &mut c, &cadre(), &v, &avant, &mut b),
            actes::SORTE_DUR
        );
        let avant2 = Boule {
            x: 300.,
            z: 890.,
            vz: 1000.,
            la: true,
            ..Boule::default()
        };
        let mut b2 = Boule {
            x: 300.,
            z: 900.,
            vz: 1000.,
            la: true,
            ..Boule::default()
        };
        assert_eq!(
            trip_defi_contact(&mut e, &mut c, &cadre(), &v, &avant2, &mut b2),
            1
        );
        assert_eq!(c[FOND].vies, 5);
        assert!(b2.vz < 0.);
    }

    #[test]
    fn balle_recule_ne_renvoie_pas() {
        let mut c = [Cible::default(); NB_CIBLES];
        trip_defi_monter(&mut c, &cadre());
        let mut e = Etat {
            phase: actes::JOUE,
            ..Etat::default()
        };
        let avant = Boule {
            z: 785.,
            vz: -1000.,
            la: true,
            ..Boule::default()
        };
        let mut b = avant;
        assert_eq!(
            trip_defi_contact(&mut e, &mut c, &cadre(), &Vitre::default(), &avant, &mut b),
            -1
        );
    }
}

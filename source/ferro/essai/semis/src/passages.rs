//! Les portes et les obstacles vus par le pilote, les objets, le son et la boule.
//! Les coordonnées de la simulation sont en double précision. Le décor est en
//! centimètres f32. Réduire la précision avant la soustraction change les contacts.
pub mod anneaux;
pub mod cordes;

use std::f32::consts::TAU;

#[derive(Default, Clone, Copy)]
#[repr(C)]
pub struct Ouverture {
    pub(crate) x: f32,
    pub(crate) y: f32,
    largeur: f32,
    hauteur: f32,
    amplitude: f32,
    rotation: f32,
    periode: f32,
    phase: f32,
    ouverte: f32,
    fermee: f32,
    transition: f32,
    axe: i32,
    mode: i32,
    entiere: bool,
}

#[derive(Default, Clone, Copy)]
#[repr(C)]
pub struct Obstacle {
    pub(crate) x: f32,
    pub(crate) y: f32,
    pub(crate) x2: f32,
    pub(crate) y2: f32,
    pub(crate) largeur: f32,
    pub(crate) hauteur: f32,
    pub(crate) amplitude: f32,
    pub(crate) vitesse: f32,
    pub(crate) phase: f32,
    pub(crate) trajet: f32,
    pub(crate) pause: f32,
    pub(crate) mode: i32,
    pub(crate) brique: bool,
}

#[repr(C)]
#[derive(Clone, Copy, Default, PartialEq, Debug)]
pub struct Point {
    pub(crate) x: f64,
    pub(crate) y: f64,
}

const _: () = {
    use std::mem::{offset_of, size_of};
    assert!(size_of::<Ouverture>() == 56 && offset_of!(Ouverture, entiere) == 52);
    assert!(size_of::<Obstacle>() == 52 && offset_of!(Obstacle, brique) == 48);
    assert!(size_of::<Point>() == 16);
};

const HORIZONTAL: i32 = 1;
const VERTICAL: i32 = 2;
const IRIS: i32 = 1;
const GLISSIERE: i32 = 2;
const GUILLOTINE: i32 = 3;
const DILATATION: i32 = 4;
const PORTE: i32 = 5;

fn fraction(temps: f32, cycle: f32) -> f32 {
    let t = temps % cycle;
    if t < 0.0 { t + cycle } else { t }
}

fn lisse(t: f32) -> f32 {
    let t = t.clamp(0.0, 1.0);
    t * t * (3.0 - 2.0 * t)
}

impl Ouverture {
    fn adapter(&mut self, w: f32, h: f32) {
        let facteur = w / PORTRAIT_X;
        let (mut limite_x, mut limite_y) = (w, h);
        let (mut dx, mut dy) = (self.largeur * 0.5, self.hauteur * 0.5);
        // Certains packs demandent le contour entier, même pour une découpe oblique.
        if self.entiere && dx > 0.0 && dy > 0.0 && w > 100.0 && h > 100.0 {
            let (s, c) = self.rotation.to_radians().sin_cos();
            let (x, y) = (dx * c.abs() + dy * s.abs(), dy * c.abs() + dx * s.abs());
            limite_x -= 38.0;
            limite_y -= 38.0;
            let reduction = 1.0_f32.min((limite_x / x).min(limite_y / y));
            self.largeur *= reduction;
            self.hauteur *= reduction;
            dx = x * reduction;
            dy = y * reduction;
        }
        let max_x = (limite_x - dx).max(0.0);
        let max_y = (limite_y - dy).max(0.0);
        self.x = (self.x * facteur).clamp(-max_x, max_x);
        self.y = self.y.clamp(-max_y, max_y);
        self.amplitude = match self.axe {
            HORIZONTAL => (self.amplitude * facteur).min((max_x - self.x.abs()).max(0.0)),
            VERTICAL => self.amplitude.min((max_y - self.y.abs()).max(0.0)),
            _ => self.amplitude,
        };
    }

    fn porte(&self, temps: f32) -> f32 {
        let ouverte = self.ouverte.max(0.1);
        let fermee = self.fermee.max(0.1);
        let duree = self.transition.max(0.05);
        let t = fraction(temps + self.phase, ouverte + fermee + duree * 2.0);
        lisse(if t < ouverte {
            1.0
        } else if t < ouverte + duree {
            1.0 - (t - ouverte) / duree
        } else if t < ouverte + duree + fermee {
            0.0
        } else {
            (t - ouverte - duree - fermee) / duree
        })
    }

    fn animer(&mut self, temps: f32) {
        // Les portes fixes ne nécessitent aucune évaluation trigonométrique.
        let onde = || {
            let periode = if self.periode == 0.0 {
                3.0
            } else {
                self.periode
            };
            (TAU / periode * temps + self.phase).sin()
        };
        match self.mode {
            IRIS | PORTE => {
                let k = if self.mode == IRIS {
                    0.08 + 0.92 * (0.5 + 0.5 * onde())
                } else {
                    self.porte(temps)
                };
                if self.axe == VERTICAL {
                    self.hauteur *= k;
                } else {
                    self.largeur *= k;
                }
            }
            GLISSIERE => {
                let d = self.amplitude * onde();
                if self.axe == VERTICAL {
                    self.y += d;
                } else {
                    self.x += d;
                }
            }
            GUILLOTINE => self.hauteur *= 0.78 + 0.22 * onde(),
            DILATATION => {
                let k = 1.0 - 0.62 * (0.5 + 0.5 * onde());
                self.largeur *= k;
                self.hauteur *= k;
            }
            _ => {}
        }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_ouverture(o: &mut Ouverture, w: f32, h: f32, temps: f32) {
    o.adapter(w, h);
    o.animer(temps);
}

fn repere(x: f32, y: f32, angle: f32) -> (f32, f32) {
    if f64::from(angle.abs()) <= 1e-8 {
        return (x, y);
    }
    let (s, c) = (-angle).to_radians().sin_cos();
    (x * c - y * s, x * s + y * c)
}

fn ellipse(x: f32, y: f32, a: f32, b: f32) -> bool {
    a > 0.0 && b > 0.0 && x * x / (a * a) + y * y / (b * b) <= 1.0
}

// Le chanfrein a quatre facettes par coin comme le maillage du mur.
#[unsafe(no_mangle)]
pub extern "C" fn trip_distance_rectangle(w: f32, h: f32, r: f32, x: f32, y: f32) -> f32 {
    let x = x.abs() - w * 0.5;
    let y = y.abs() - h * 0.5;
    let rect = x.max(y);
    if r <= 0.0 {
        return rect;
    }
    let (u, v) = (x + r, y + r);
    const C: f32 = 0.980_785_25;
    const S: f32 = 0.195_090_32;
    const D: f32 = 0.831_469_6;
    const E: f32 = 0.555_570_24;
    let a = (C * u + S * v).max(S * u + C * v);
    let b = (D * u + E * v).max(E * u + D * v);
    rect.max(a.max(b) - C * r)
}

const ROND: i32 = 1;
const TRIANGLE: i32 = 2;
const LOSANGE: i32 = 3;

#[unsafe(no_mangle)]
pub extern "C" fn trip_admet(
    forme: i32,
    w: f32,
    h: f32,
    coin: f32,
    rotation: f32,
    x: f32,
    y: f32,
    r: f32,
) -> bool {
    let (x, y) = repere(x, y, rotation);
    let (a, b) = (w * 0.5, h * 0.5);
    match forme {
        ROND => ellipse(x, y, a - r, b - r),
        TRIANGLE => {
            if y > b - r {
                return false;
            }
            let longueur = (a * a + 4.0 * b * b).sqrt();
            (-2.0 * b * x + a * (y + b)) / longueur >= r
                && (2.0 * b * x + a * (y + b)) / longueur >= r
        }
        LOSANGE => x.abs() * b + y.abs() * a <= a * b - r * (a * a + b * b).sqrt(),
        _ => trip_distance_rectangle(w, h, coin, x, y) <= -r,
    }
}

const TRAJET: i32 = 1;
const OSCILLE_X: i32 = 2;
const OSCILLE_Y: i32 = 3;

impl Obstacle {
    fn avance(&self, temps: f32) -> f64 {
        let trajet = self.trajet.max(0.1);
        let pause = self.pause.max(0.0);
        let t = fraction(temps + self.phase, 2.0 * (trajet + pause));
        f64::from(lisse(if t < trajet {
            t / trajet
        } else if t < trajet + pause {
            1.0
        } else if t < trajet + pause + trajet {
            1.0 - (t - trajet - pause) / trajet
        } else {
            0.0
        }))
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_centre_obstacle(o: &Obstacle, w: f32, h: f32, temps: f32) -> Point {
    // Les briques contiguës du Déphaseur gardent un espacement physique constant.
    let facteur = if o.brique { 1.0 } else { w / PORTRAIT_X };
    let mx = (w - o.largeur * 0.5).max(0.0);
    let my = (h - o.hauteur * 0.5).max(0.0);
    let adapte = |x: f32, y: f32| Point {
        x: f64::from((x * facteur).clamp(-mx, mx)),
        y: f64::from(y.clamp(-my, my)),
    };
    let mut p = adapte(o.x, o.y);
    match o.mode {
        TRAJET => {
            let q = adapte(o.x2, o.y2);
            let u = o.avance(temps);
            p.x += (q.x - p.x) * u;
            p.y += (q.y - p.y) * u;
        }
        OSCILLE_X => p.x += f64::from(o.amplitude * facteur * (o.vitesse * temps + o.phase).sin()),
        OSCILLE_Y => p.y += f64::from(o.amplitude * (o.vitesse * temps + o.phase).sin()),
        _ => return p,
    }
    Point {
        x: f64::from((p.x as f32).clamp(-mx, mx)),
        y: f64::from((p.y as f32).clamp(-my, my)),
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_touche_obstacle(
    arrondi: bool,
    w: f32,
    h: f32,
    angle: f32,
    x: f32,
    y: f32,
    r: f32,
) -> bool {
    let (x, y) = repere(x, y, angle);
    let (a, b) = ((w * 0.5 + r).max(1.0), (h * 0.5 + r).max(1.0));
    if arrondi {
        ellipse(x, y, a, b)
    } else {
        x.abs() <= a && y.abs() <= b
    }
}

// Les sections restent dans le moteur natif. Pour chaque mur à portée,
// rejoindre le premier point qui laisse passer un objet, puis revenir à la
// trajectoire de base. Le même test d'ouverture sert à la boule.
#[repr(C)]
#[derive(Default)]
pub struct Detour {
    x: f32,
    y: f32,
    dx: f32,
    dy: f32,
}
const _: () = assert!(size_of::<Detour>() == 16);

const MARGE: f32 = 62.0;
#[unsafe(no_mangle)]
pub extern "C" fn trip_detour_mur(
    d: &mut Detour,
    k: f32,
    forme: i32,
    x: f32,
    y: f32,
    cible_y: f32,
    w: f32,
    h: f32,
    coin: f32,
    rotation: f32,
) {
    let (bx, by) = (f64::from(d.x), f64::from(d.y));
    let (dx, dy) = (f64::from(x) - bx, f64::from(cible_y) - by);
    let passe = |t: f64| {
        let u = (bx + dx * t - f64::from(x)) as f32;
        let v = (by + dy * t - f64::from(y)) as f32;
        trip_admet(forme, w, h, coin, rotation, u, v, MARGE)
    };
    if passe(0.0) {
        return;
    }
    let (mut dehors, mut dedans) = (0.0, 1.0);
    for _ in 0..9 {
        let milieu = (dehors + dedans) * 0.5;
        if passe(milieu) {
            dedans = milieu;
        } else {
            dehors = milieu;
        }
    }
    let influence = lisse(k);
    d.dx += (dx * dedans) as f32 * influence;
    d.dy += (dy * dedans) as f32 * influence;
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_detour_obstacle(d: &mut Detour, k: f32, x: f32, y: f32, w: f32, h: f32) {
    if (y - d.y).abs() > h * 0.5 + 66.0 || ((x > 0.0) != (d.x > 0.0) && d.x.abs() > 1.0) {
        return;
    }
    let limite = (x.abs() - w * 0.5 - MARGE).max(0.0);
    if d.x.abs() <= limite {
        return;
    }
    let pousse = (limite.copysign(d.x) - d.x) * lisse(k);
    if pousse.abs() > d.dx.abs() {
        d.dx = pousse;
    }
}

/// Le profil portrait d'origine laisse 90 cm de jeu autour de la raquette.
/// Le rayon de 40 cm de la boule est augmenté des 64 cm de marge de visée.
const PORTRAIT_X: f32 = 360.0;
const PORTRAIT_Y: f32 = 480.0;
const LIMITE_X: f32 = PORTRAIT_X - 210.0 * 0.5 - 90.0;
const LIMITE_Y: f32 = PORTRAIT_Y - 210.0 * 0.5 - 90.0;
const VISEE: f32 = 40.0 + 64.0;

#[unsafe(no_mangle)]
pub extern "C" fn trip_coin(w: f32, h: f32) -> f32 {
    (w.min(h) * 0.065).clamp(0.0, 26.0)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_centre_passage(triangle: bool, x: f32, y: f32, h: f32, angle: f32) -> Point {
    let dy = if triangle { f64::from(h / 6.0) } else { 0.0 };
    let (u, v) = if f64::from(angle.abs()) > 1e-8 {
        let (s, c) = f64::from(angle).to_radians().sin_cos();
        (c * 0.0 - s * dy, s * 0.0 + c * dy)
    } else {
        (0.0, dy)
    };
    Point {
        x: f64::from(x) + u,
        y: f64::from(y) + v,
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_confort_passage(
    o: &mut Ouverture,
    forme: i32,
    rectangle: bool,
    triangle_minimum: bool,
) {
    if triangle_minimum {
        o.largeur = o.largeur.max(400.0);
        o.hauteur = o.hauteur.max(360.0);
    }
    let centre =
        |o: &Ouverture| trip_centre_passage(forme == TRIANGLE, o.x, o.y, o.hauteur, o.rotation);
    for _ in 0..14 {
        let p = centre(o);
        let x = (p.x - f64::from(o.x)) as f32;
        let y = (p.y - f64::from(o.y)) as f32;
        let r = if rectangle {
            trip_coin(o.largeur, o.hauteur)
        } else {
            0.0
        };
        if trip_admet(forme, o.largeur, o.hauteur, r, o.rotation, x, y, VISEE) {
            break;
        }
        o.largeur = (o.largeur * 1.08 + 4.0).min(PORTRAIT_X * 2.0);
        o.hauteur = (o.hauteur * 1.08 + 4.0).min(PORTRAIT_Y * 2.0);
    }
    let p = centre(o);
    o.x += (f64::from((p.x as f32).clamp(-LIMITE_X, LIMITE_X)) - p.x) as f32;
    o.y += (f64::from((p.y as f32).clamp(-LIMITE_Y, LIMITE_Y)) - p.y) as f32;
    if o.mode == GLISSIERE {
        let p = centre(o);
        let libre = if o.axe == VERTICAL {
            LIMITE_Y - (p.y as f32).abs()
        } else {
            LIMITE_X - (p.x as f32).abs()
        };
        o.amplitude = o.amplitude.min((libre - 4.0).max(0.0));
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn iris_et_glissiere_gardent_leur_axe() {
        let o = Ouverture {
            largeur: 200.,
            hauteur: 100.,
            amplitude: 50.,
            periode: 4.,
            axe: VERTICAL,
            mode: IRIS,
            ..Default::default()
        };
        let mut a = o;
        trip_ouverture(&mut a, 360., 480., 3.);
        assert_eq!((a.largeur, a.hauteur), (200., 8.));
        let mut a = Ouverture {
            mode: GLISSIERE,
            axe: HORIZONTAL,
            x: 235.,
            ..o
        };
        trip_ouverture(&mut a, 360., 480., 1.);
        assert_eq!((a.x, a.y, a.amplitude), (260., 0., 25.));
        let mut a = Ouverture {
            mode: GLISSIERE,
            axe: VERTICAL,
            periode: 0.,
            ..o
        };
        trip_ouverture(&mut a, 360., 480., 0.75);
        assert_eq!((a.x, a.y), (0., 50.));
    }
    #[test]
    fn le_contour_entier_pivote_sans_rogner_les_bords() {
        let mut o = Ouverture {
            largeur: 600.,
            hauteur: 200.,
            x: 500.,
            rotation: 90.,
            entiere: true,
            ..Default::default()
        };
        trip_ouverture(&mut o, 338., 188., 0.);
        assert!((o.largeur - 300.).abs() < 0.001 && (o.hauteur - 100.).abs() < 0.001);
        assert!((o.x - 250.).abs() < 0.001);
    }
    #[test]
    fn les_deux_vantaux_reduisent_la_hauteur_seule() {
        let mut o = Ouverture {
            largeur: 300.,
            hauteur: 100.,
            periode: 4.,
            mode: GUILLOTINE,
            ..Default::default()
        };
        trip_ouverture(&mut o, 360., 480., 3.);
        assert_eq!(o.largeur, 300.);
        assert!((o.hauteur - 56.).abs() < 0.001);
        let mut o = Ouverture {
            largeur: 200.,
            hauteur: 100.,
            mode: DILATATION,
            ..o
        };
        trip_ouverture(&mut o, 360., 480., 1.);
        assert_eq!((o.largeur, o.hauteur), (76., 38.));
    }
    #[test]
    fn porte_avec_decalage_negatif_et_deux_transitions() {
        let o = Ouverture {
            ouverte: 2.,
            fermee: 1.,
            transition: 0.5,
            phase: -1.,
            ..Default::default()
        };
        for (t, k) in [
            (0., 0.),
            (0.75, 0.5),
            (1., 1.),
            (3.25, 0.5),
            (3.5, 0.),
            (5., 1.),
        ] {
            assert_eq!(o.porte(t), k);
        }
    }
    #[test]
    fn il_faut_que_la_boule_entiere_passe() {
        let passe = |forme, x, y, r| trip_admet(forme, 400., 200., 0., 0., x, y, r);
        assert!(passe(ROND, 160., 0., 40.));
        assert!(!passe(ROND, 160., 1., 40.));
        assert!(!passe(ROND, 0., 0., 100.));
        assert!(passe(TRIANGLE, 0., 60., 40.));
        assert!(!passe(TRIANGLE, 0., 60.1, 40.));
        assert!(!passe(TRIANGLE, 90., 0., 40.));
        assert!(passe(LOSANGE, 100., 0., 40.));
        assert!(!passe(LOSANGE, 120., 0., 40.));
        assert!(passe(0, 160., 60., 40.));
        assert!(!trip_admet(0, 400., 200., 0., 90., 160., 0., 40.));
    }
    #[test]
    fn le_coin_facette_ne_se_confond_pas_avec_le_rectangle() {
        assert_eq!(trip_distance_rectangle(400., 200., 0., 200., 100.), 0.);
        assert!(trip_distance_rectangle(400., 200., 13., 200., 100.) > 0.);
        assert!(trip_distance_rectangle(400., 200., 13., 0., 0.) < 0.);
    }
    #[test]
    fn trajet_aller_pause_retour_et_echelle_des_briques() {
        let b = Obstacle {
            x: 10.,
            x2: 110.,
            mode: TRAJET,
            trajet: 1.,
            pause: 1.,
            ..Default::default()
        };
        for (t, x) in [
            (0., 20.),
            (0.5, 120.),
            (1., 220.),
            (1.75, 220.),
            (2.5, 120.),
            (-0.5, 20.),
        ] {
            assert_eq!(trip_centre_obstacle(&b, 720., 480., t).x, x);
        }
        let b = Obstacle { brique: true, ..b };
        assert_eq!(trip_centre_obstacle(&b, 720., 480., 1.).x, 110.);
    }
    #[test]
    fn obstacle_mouvant_borne_et_contact_sur_le_bord() {
        let b = Obstacle {
            mode: OSCILLE_X,
            x: 300.,
            largeur: 100.,
            amplitude: 120.,
            phase: std::f32::consts::FRAC_PI_2,
            ..Default::default()
        };
        assert_eq!(trip_centre_obstacle(&b, 360., 480., 0.).x, 310.);
        let b = Obstacle {
            mode: OSCILLE_Y,
            ..b
        };
        assert_eq!(trip_centre_obstacle(&b, 360., 480., 0.).y, 120.);
        assert!(trip_touche_obstacle(true, 200., 100., 0., 140., 0., 40.));
        assert!(!trip_touche_obstacle(true, 200., 100., 0., 140., 1., 40.));
        assert!(trip_touche_obstacle(false, 200., 100., 0., 140., 1., 40.));
        assert!(!trip_touche_obstacle(false, 200., 100., 90., 140., 0., 40.));
    }
    #[test]
    fn le_detour_s_arrete_au_bord_du_passage() {
        let mut d = Detour {
            x: 256.,
            ..Default::default()
        };
        trip_detour_mur(&mut d, 1., 0, 0., 0., 0., 380., 300., 0., 0.);
        assert_eq!((d.dx, d.dy), (-128., 0.));
        let mut libre = Detour {
            x: 128.,
            ..Default::default()
        };
        trip_detour_mur(&mut libre, 1., 0, 0., 0., 0., 380., 300., 0., 0.);
        assert_eq!((libre.dx, libre.dy), (0., 0.));
    }
    #[test]
    fn detour_progressif_du_meme_cote_sans_ajouter_les_poussees() {
        let mut d = Detour {
            x: -200.,
            ..Default::default()
        };
        trip_detour_obstacle(&mut d, 1., 200., 0., 100., 100.);
        trip_detour_obstacle(&mut d, 1., -200., 117., 100., 100.);
        assert_eq!(d.dx, 0.);
        trip_detour_obstacle(&mut d, 0.5, -200., 116., 100., 100.);
        assert_eq!(d.dx, 56.);
        trip_detour_obstacle(&mut d, 1., -200., 0., 100., 100.);
        assert_eq!(d.dx, 112.);
        trip_detour_obstacle(&mut d, 0.25, -200., 0., 100., 100.);
        assert_eq!(d.dx, 112.);
    }
    #[test]
    fn le_centre_du_triangle_pivote_avec_la_decoupe() {
        let p = trip_centre_passage(true, 10., 35., 360., 90.);
        assert!((p.x + 50.).abs() < 1e-10 && (p.y - 35.).abs() < 1e-10);
        assert_eq!(trip_coin(600., 450.), 26.);
    }
    #[test]
    fn un_slider_garde_une_marge_pour_que_le_centre_reste_atteignable() {
        let mut o = Ouverture {
            largeur: 110.,
            hauteur: 140.,
            y: 250.,
            x: -430.,
            amplitude: 160.,
            mode: GLISSIERE,
            axe: VERTICAL,
            ..Default::default()
        };
        trip_confort_passage(&mut o, ROND, false, false);
        assert_eq!((o.x, o.y, o.amplitude), (-165., 250., 31.));
        assert!(o.largeur > 208. && o.hauteur > 208.);
        let mut t = Ouverture {
            rotation: -25.,
            x: 300.,
            y: 400.,
            ..Default::default()
        };
        trip_confort_passage(&mut t, TRIANGLE, false, true);
        assert!(t.largeur >= 400. && t.hauteur >= 360.);
        let p = trip_centre_passage(true, t.x, t.y, t.hauteur, t.rotation);
        assert!(p.x.abs() <= 165.001 && p.y.abs() <= 285.001);
    }
}

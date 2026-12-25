//! Moteur Direct3D 11 de C1, côté Rust de `controles/rendu-dx-c1.cpp` : même
//! tirage, mêmes appels et même flux binaire.
//!
//! Sur Mac, devant le faux Direct3D : lancer `controles/comparer-rendu-dx.sh`.
//! Sous Windows, devant le vrai : `rendu_dx_c1 warp …` rend hors écran et le
//! flux porte les images relues (`controles/essai-warp-rendu-dx.sh`).
use ferro_rendu::V4;
use ricochey::effets::{Effets, Motif};
use ricochey::infini::Plateforme;
use ricochey::modes::Mode;
use ricochey::nombres::lerp_std;
use ricochey::partie::{Partie, VueSasMobile, essais, repos};
use ricochey::realisation::{self, Genre, Realisateur};
use ricochey::scene::{self, Dessin, Forme, Options, PorteActive, Pose, Scene, Surface, sas};
use ricochey::simulation::Commandes;
use ricochey::types::{GenreBonus, Trou, V};
use ricochey_natif::rendu_dx::camera_demo as windemo;
use ricochey_natif::rendu_dx::d3d::*;
use ricochey_natif::rendu_dx::faux::{self, Faux};
use ricochey_natif::rendu_dx::identite::identifier_dxgi;
use ricochey_natif::rendu_dx::refraction::{Refraction, refraction};
use ricochey_natif::rendu_dx::surfaces::Surfaces;
use ricochey_natif::rendu_dx::{Image, Moteur, Reglages, TranseVolume, tri, volume_capsule};
use std::fs::File;
use std::io::{BufWriter, Write};
use std::path::{Path, PathBuf};

const W: Plateforme = Plateforme::Windows;
#[rustfmt::skip]
const MATIERES: [&str; 12] = ["brushed_steel", "", "carbon_fiber", "led_tiles", "gold_foil", "glazed_brick",
    "copper_patina", "chrome_panels", "ceramic_pearl", "bamboo_slats", "gold_plaster", "riveted_steel"];
const FORMES_TROU: [&str; 8] = [
    "rect", "rect", "round", "round", "triangle", "losange", "circle", "",
];
const ANGLES_TROU: [f32; 6] = [0., 0., 0., 30., -45., 90.];
const LARGEURS: [f32; 4] = [1280., 1100., 640., 720.];
const HAUTEURS: [f32; 4] = [720., 690., 400., 1280.];
const BORDS_X: [f32; 3] = [-420., 420., 0.];
const BORDS_Y: [f32; 3] = [-260., 260., 0.];
const EPAISSEURS: [f32; 3] = [40., 100., 220.];
/// Les vingt formes du client Windows, dans son ordre.
#[rustfmt::skip]
const FORMES: [Forme; 20] = [Forme::Bille, Forme::Bloc, Forme::Cylindre, Forme::Cone, Forme::Pyramide, Forme::Brique,
    Forme::Aimant, Forme::Embouts, Forme::Rebond, Forme::Vie, Forme::Bouclier, Forme::Double, Forme::BonusGenerique,
    Forme::Capsule, Forme::Comprime, Forme::ArbreSerre, Forme::FougereSerre, Forme::LootPastille, Forme::LootFiole,
    Forme::LootCristal];
#[rustfmt::skip]
const SURFACES_OBJET: [Surface; 12] = [Surface::Obstacle, Surface::Obstacle, Surface::Chrome, Surface::Bonus,
    Surface::Fer, Surface::Ligne, Surface::Etincelle, Surface::Verre, Surface::Fissure, Surface::Ruban, Surface::Tube,
    Surface::Vegetal];
const MOTIFS: [f32; 12] = [0., 3., 8., 9., 15.5, 16., 24., 32., 33., 39.5, 40., 56.];
const FENETRES: [(u32, u32); 8] = [
    (1280, 720),
    (1100, 690),
    (440, 680),
    (800, 600),
    (640, 400),
    (720, 1280),
    (1600, 900),
    (640, 414),
];
#[rustfmt::skip]
const CAPSULES: [GenreBonus; 12] = [GenreBonus::Vie, GenreBonus::Multi, GenreBonus::Grande, GenreBonus::Bouclier,
    GenreBonus::Double, GenreBonus::Colle, GenreBonus::Brouillard, GenreBonus::Ganja, GenreBonus::RealiteRouge,
    GenreBonus::RealiteBleue, GenreBonus::Petite, GenreBonus::Perce];
#[rustfmt::skip]
const BORDS: [f32; 14] = [0., -0., 1., -1., 0.5, 40., 260., 420., 1e-30, 1e30, -1e30, f32::INFINITY,
    f32::NEG_INFINITY, f32::NAN];
const CODES: [Hresult; 4] = [
    E_FAIL,
    0x887a_0005_u32 as i32,
    0x8007_000e_u32 as i32,
    0x8007_0057_u32 as i32,
];

const fn v4(x: f32, y: f32, z: f32, w: f32) -> V4 {
    V4([x, y, z, w])
}

/// Où va le flux : au faux Direct3D, qui y mêle ses appels, ou à un fichier.
enum Sortie {
    Faux(Faux),
    #[cfg_attr(not(windows), allow(dead_code))]
    Fichier(BufWriter<File>),
}
struct Banc<D: Direct3d + Clone> {
    d3d: D,
    sortie: Sortie,
    graine: u64,
    ressources: PathBuf,
    travail: PathBuf,
    captures: u32,
    file_courte: bool,
    hors_ecran: bool,
}
/// Ce que l'hôte garde d'une image à l'autre.
struct Vol {
    jeu: Partie,
    effets: Effets,
    realisateur: Realisateur,
    suivi: VueSasMobile,
    cadre: Scene,
    w: u32,
    h: u32,
    cockpit_w: u32,
    cockpit_h: u32,
    confort: bool,
    presentation: bool,
    dimensionne: bool,
    tempo: f32,
}
struct Options3d<'a> {
    relief: bool,
    miroir: bool,
    cockpit: bool,
    presenter: bool,
    ferrures: bool,
    eclairage: bool,
    volume: TranseVolume,
    oeil: &'a [Pose],
    vision: Refraction,
}
impl Options3d<'_> {
    fn image(&self) -> Image<'_> {
        Image {
            relief: self.relief,
            miroir: self.miroir,
            cockpit: self.cockpit,
            presenter: self.presenter,
            ferrures: self.ferrures,
            eclairage_cockpit: self.eclairage,
            volume: self.volume,
            oeil: self.oeil,
            vision: self.vision,
        }
    }
}
fn poser(
    c: &mut Scene,
    forme: Forme,
    surface: Surface,
    mut p: V4,
    t: V4,
    teinte: V4,
    slot: i32,
) -> &mut Pose {
    p.0[3] = surface as i32 as f32;
    let pose = Pose {
        centre: p,
        taille: t,
        teinte,
        ..Default::default()
    };
    c.objets.push(Dessin {
        pose,
        forme,
        secteur: slot,
        porte: -1,
    });
    let dernier = c.objets.len() - 1;
    &mut c.objets[dernier].pose
}
/// Fenêtre de Windows jamais montrée, pour une chaîne d'échange.
#[cfg(windows)]
fn fenetre_cachee() -> isize {
    use windows::Win32::UI::WindowsAndMessaging::{CreateWindowExW, WINDOW_EX_STYLE, WS_POPUP};
    use windows::core::w;
    // SAFETY: classe du système, textes constants, aucune procédure à nous.
    let f = unsafe {
        CreateWindowExW(
            WINDOW_EX_STYLE(0),
            w!("STATIC"),
            w!("Essai RICOCHEY"),
            WS_POPUP,
            0,
            0,
            640,
            400,
            None,
            None,
            None,
            None,
        )
    };
    assert!(f.0 != 0, "Fenêtre d'essai impossible");
    f.0
}
#[cfg(not(windows))]
fn fenetre_cachee() -> isize {
    0
}
fn tableau(w: u32, h: u32, germe: u32) -> Vec<u8> {
    (0..w as usize * h as usize * 4)
        .map(|i| (i as u32).wrapping_mul(31).wrapping_add(germe) as u8)
        .collect()
}

impl<D: Direct3d + Clone> Banc<D> {
    // --- Flux ---------------------------------------------------------------
    fn ecrire(&mut self, p: &[u8]) {
        match &mut self.sortie {
            Sortie::Faux(f) => f.ecrire(p),
            Sortie::Fichier(f) => f.write_all(p).expect("écriture du flux"),
        }
    }
    fn octet(&mut self, x: u8) {
        self.ecrire(&[x]);
    }
    fn e(&mut self, x: i32) {
        self.ecrire(&x.to_le_bytes());
    }
    fn u(&mut self, x: u32) {
        self.ecrire(&x.to_le_bytes());
    }
    fn b(&mut self, x: bool) {
        self.octet(x.into());
    }
    /// Un NaN calculé n'a ni signe ni charge fixés : les deux côtés écrivent
    /// le même.
    fn r(&mut self, x: f32) {
        self.u(if x.is_nan() { 0x7fc0_0000 } else { x.to_bits() });
    }
    fn texte(&mut self, t: &str) {
        self.e(t.len() as i32);
        self.ecrire(t.as_bytes());
    }
    fn v(&mut self, v: V4) {
        for x in v.0 {
            self.r(x);
        }
    }
    /// Contenu d'un fichier ou d'un tampon : longueur et empreinte FNV-1a.
    fn bloc(&mut self, p: &[u8]) {
        let h = p.iter().fold(0xcbf2_9ce4_8422_2325_u64, |h, &o| {
            (h ^ u64::from(o)).wrapping_mul(0x0100_0000_01b3)
        });
        self.e(p.len() as i32);
        self.ecrire(&h.to_le_bytes());
    }

    // --- Tirage : SplitMix64, identique dans le témoin ---------------------
    fn tirer(&mut self) -> u64 {
        self.graine = self.graine.wrapping_add(0x9e37_79b9_7f4a_7c15);
        let mut z = self.graine;
        z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb);
        z ^ (z >> 31)
    }
    fn entier(&mut self, n: i32) -> i32 {
        (self.tirer() % n as u64) as i32
    }
    fn sur(&mut self, n: i32) -> bool {
        self.entier(n) == 0
    }
    fn reel(&mut self, a: f32, b: f32) -> f32 {
        a + (b - a) * ((self.tirer() >> 40) as f32 / 16777216.)
    }
    fn parmi<T: Copy>(&mut self, valeurs: &[T]) -> T {
        valeurs[self.entier(valeurs.len() as i32) as usize]
    }
    fn couleur(&mut self) -> V4 {
        v4(self.reel(0., 1.), self.reel(0., 1.), self.reel(0., 1.), 1.)
    }
    fn nombre(&mut self, a: f32, b: f32) -> f32 {
        let bord = self.sur(6);
        let x = self.reel(a, b);
        let y = self.parmi(&BORDS);
        if bord { y } else { x }
    }

    // --- Erreurs et bilans --------------------------------------------------
    /// 0 : réussite ; 1 : erreur de Windows, code et opération ; 2 : autre.
    fn erreur(&mut self, e: &Erreur) {
        match e {
            Erreur::Systeme(code, operation) => {
                self.octet(1);
                self.e(*code);
                self.texte(operation);
            }
            Erreur::Execution(t) => {
                self.octet(2);
                // Le texte du vrai compilateur n'est pas comparé.
                let t = if cfg!(windows) && t.contains("error X") {
                    "compilation"
                } else {
                    t
                };
                self.texte(t);
            }
        }
    }
    fn tenter<T>(&mut self, r: Resultat<T>) -> Option<T> {
        match r {
            Ok(v) => {
                self.octet(0);
                Some(v)
            }
            Err(e) => {
                self.erreur(&e);
                None
            }
        }
    }
    /// Comme `tenter`, pour un nombre que le témoin écrit avant la réussite.
    fn tenter_u32(&mut self, r: Resultat<u32>) -> bool {
        if let Ok(n) = &r {
            self.u(*n);
        }
        self.tenter(r).is_some()
    }
    /// Objets COM encore vivants, après les disparitions en attente.
    fn bilan(&mut self) {
        if let Sortie::Faux(f) = &self.sortie {
            let vivants = f.vivants();
            self.e(vivants);
        }
    }
    /// Compte les points éclairés et, avec `image`, relit la copie BMP.
    fn relire(&mut self, m: &Moteur<D>, image: bool) -> bool {
        let chemin = self.travail.join(format!("{}.bmp", self.captures));
        let reussi = self.tenter_u32(m.couleurs(image.then_some(&chemin)));
        if reussi && image {
            let contenu = std::fs::read(&chemin).unwrap_or_default();
            self.bloc(&contenu);
            self.captures += 1;
        }
        reussi
    }

    // --- Scènes fabriquées --------------------------------------------------
    fn trou_fabrique(&mut self) -> Trou {
        let forme = self.parmi(&FORMES_TROU).into();
        let rotation = self.parmi(&ANGLES_TROU);
        let (x, y) = (self.reel(-180., 180.), self.reel(-90., 90.));
        let (largeur, hauteur) = (self.reel(90., 330.), self.reel(80., 260.));
        Trou {
            forme,
            rotation,
            x,
            y,
            largeur,
            hauteur,
            ..Trou::default()
        }
    }
    /// Un couloir de 420 × 260 vu de z = oeil, avec ce que le moteur sait
    /// dessiner. `riche` ajoute des objets transparents à égalité de profondeur.
    fn fabriquer(&mut self, riche: bool) -> Scene {
        let mut c = Scene::default();
        let oeil = self.reel(0., 9000.);
        c.vue.projection = v4(
            self.parmi(&LARGEURS),
            self.parmi(&HAUTEURS),
            self.reel(300., 700.),
            0.,
        );
        c.vue.monde = v4(420., 260., oeil + self.reel(300., 700.), 0.);
        c.vue.ambiance = v4(
            self.reel(0., 1.),
            self.reel(0., 1.),
            0.,
            if self.sur(6) { 1. } else { 0. },
        );
        c.vue.neon = self.couleur();
        c.vue.oeil = v4(
            self.reel(-60., 60.),
            self.reel(-40., 40.),
            oeil,
            if self.sur(3) { 12000. } else { 0. },
        );
        c.reflet.sections = v4(self.reel(0., 1.), if self.sur(2) { 1. } else { 0. }, 0., 0.);
        c.reflet.raquette = self.couleur();
        if !self.sur(3) {
            c.reflet.onde = v4(
                self.parmi(&BORDS_X),
                self.parmi(&BORDS_Y),
                oeil + self.reel(200., 2500.),
                self.reel(-0.1, 1.1),
            );
        }
        if self.sur(3) {
            c.reflet.onde_bis = v4(
                self.parmi(&BORDS_X),
                self.reel(-260., 260.),
                oeil + self.reel(200., 2500.),
                self.reel(0., 1.),
            );
        }
        c.contacts_sol.compteur = v4(self.entier(12) as f32, 0., 0., 0.);
        c.textures = [self.parmi(&MATIERES), self.parmi(&MATIERES)];
        // Parois, sol et plafond, en un ou deux tronçons.
        for k in 0..2 {
            let z = oeil + 2000. + 4000. * k as f32;
            let longueur = if self.sur(5) { 150. } else { 4000. };
            if k != 0 && self.sur(2) {
                break;
            }
            for cote in [-1f32, 1.] {
                if !self.sur(8) {
                    let t = v4(if self.sur(9) { 9. } else { 4. }, 520., longueur, 0.);
                    let teinte = self.couleur();
                    poser(
                        &mut c,
                        Forme::Bloc,
                        Surface::Paroi,
                        v4(cote * 420., 0., z, 0.),
                        t,
                        teinte,
                        k,
                    );
                }
                if !self.sur(8) {
                    let surface = if cote < 0. {
                        Surface::Paroi
                    } else {
                        Surface::Sol
                    };
                    let (centre, t) = (v4(0., cote * 260., z, 0.), v4(840., 4., longueur, 0.));
                    let teinte = self.couleur();
                    poser(&mut c, Forme::Bloc, surface, centre, t, teinte, k);
                }
            }
            if self.sur(4) {
                let teinte = self.couleur();
                let (centre, t) = (v4(0., 250., z, 0.), v4(840., 6., 30., 0.));
                poser(&mut c, Forme::Bloc, Surface::Cadre, centre, t, teinte, k);
            }
            // Cloisons minces hors des parois : ni peau de capsule, ni relief.
            if self.sur(6) {
                let centre = v4(self.parmi(&BORDS_X) * 0.5, 0., z, 0.);
                let teinte = self.couleur();
                poser(
                    &mut c,
                    Forme::Bloc,
                    Surface::Paroi,
                    centre,
                    v4(4., 520., longueur, 0.),
                    teinte,
                    k,
                );
            }
            if self.sur(6) {
                let teinte = self.couleur();
                let (centre, t) = (v4(0., 100., z, 0.), v4(840., 4., longueur, 0.));
                poser(&mut c, Forme::Bloc, Surface::Sol, centre, t, teinte, k);
            }
        }
        // Onde qui n'effleure que le bout de la première paroi de droite : moins
        // d'un centième de relief, que le moteur ne découpe pas.
        if self.sur(12) {
            let droite = c
                .objets
                .iter()
                .find(|o| o.pose.centre.0[0] == 420. && o.pose.taille.0[0] == 4.);
            if let Some(p) = droite.map(|o| o.pose) {
                let age = 0.5f32;
                let rayon = 2030. * (age - 0.001) + 52.;
                c.reflet.onde = v4(
                    418.,
                    0.,
                    p.centre.0[2] + p.taille.0[2] * 0.5 + rayon - 0.005,
                    age,
                );
                c.reflet.onde_bis = V4::default();
            }
        }
        // Portes : la clé retrouve leur maillage d'une image à l'autre.
        let n_portes = self.entier(4);
        for _ in 0..n_portes {
            let (secteur, rang) = (self.entier(3), self.entier(3));
            let mut g = PorteActive {
                cle: secteur * 1000 + rang,
                largeur: 420.,
                hauteur: 260.,
                epaisseur: self.parmi(&EPAISSEURS),
                trous: Vec::new(),
            };
            for _ in 0..self.entier(3) {
                let h = self.trou_fabrique();
                g.trous.push(h);
            }
            if self.sur(9) {
                g.largeur = 0.;
            }
            let centre = v4(0., 0., oeil + self.reel(200., 5200.), 0.);
            let teinte = self.couleur();
            let (t, slot) = (v4(840., 520., g.epaisseur, 0.), self.entier(2));
            let p = poser(&mut c, Forme::Bloc, Surface::Porte, centre, t, teinte, slot);
            p.teinte.0[3] = if self.sur(4) {
                self.reel(0.3, 0.99)
            } else {
                1.
            };
            let dernier = c.objets.len() - 1;
            c.objets[dernier].porte = c.portes.len() as i32;
            c.portes.push(g);
        }
        // Objets : toutes les formes, pleines ou transparentes, verre et fissures.
        let n_objets = if riche {
            30 + self.entier(120)
        } else {
            self.entier(14)
        };
        for _ in 0..n_objets {
            let forme = FORMES[self.entier(FORMES.len() as i32) as usize];
            let surface = self.parmi(&SURFACES_OBJET);
            let z = if riche && !self.sur(3) {
                oeil + 100. * self.entier(7) as f32
            } else {
                oeil + self.reel(-200., 6000.)
            };
            let centre = v4(self.reel(-400., 400.), self.reel(-250., 250.), z, 0.);
            let t = v4(
                self.reel(4., 90.),
                self.reel(4., 90.),
                self.reel(4., 300.),
                0.,
            );
            let teinte = self.couleur();
            let slot = self.entier(2);
            let angles = v4(
                self.reel(-180., 180.),
                self.reel(-180., 180.),
                self.reel(-180., 180.),
                0.,
            );
            let opacite = if self.sur(if riche { 2 } else { 4 }) {
                self.reel(0., 0.99)
            } else {
                1.
            };
            let matiere = v4(
                self.reel(0., 1.),
                self.reel(0., 1.),
                self.reel(0., 2.),
                self.reel(0., 8.),
            );
            let p = poser(&mut c, forme, surface, centre, t, teinte, slot);
            p.angles = angles;
            p.teinte.0[3] = opacite;
            p.matiere = matiere;
        }
        c
    }
    fn volume_fabrique(&mut self, c: &Scene) -> TranseVolume {
        let mut v = TranseVolume::default();
        if self.sur(3) {
            return v;
        }
        let mut n = 0;
        for o in &c.objets {
            if o.porte >= 0 && n < 16 && !self.sur(3) {
                v.sas[n] = o.pose.centre.0[2];
                n += 1;
            }
        }
        let dose = if self.sur(8) {
            0.0005
        } else if self.sur(8) {
            0.0015
        } else {
            self.reel(0.01, 1.)
        };
        v.dose = v4(dose, self.reel(0., 20.), self.parmi(&MOTIFS), n as f32);
        v.reglages.0[0] = if self.sur(2) { 1. } else { 0. };
        v.glyphes = v4(
            self.reel(0., 1.),
            self.reel(0., 1.),
            self.reel(0., 1.),
            self.reel(0., 1.),
        );
        v
    }
    fn oeil_fabrique(&mut self, c: &Scene) -> Vec<Pose> {
        if !self.sur(4) {
            return Vec::new();
        }
        let nombre = 1 + self.entier(sas::MAXIMUM as i32);
        (0..nombre)
            .map(|_| {
                let (x, y) = (self.reel(-100., 100.), self.reel(-60., 60.));
                let z = c.vue.oeil.0[2] + self.reel(450., 2100.);
                let taille = v4(self.reel(5., 60.), self.reel(2., 3.), 2.4, 0.);
                let angle = self.reel(-180., 180.);
                Pose {
                    centre: v4(x, y, z, Surface::Ligne as i32 as f32),
                    taille,
                    angles: v4(0., 0., angle, 0.),
                    teinte: v4(0.19, 0.43, 0.48, self.reel(0.01, 0.2)),
                    ..Default::default()
                }
            })
            .collect()
    }
    fn vision_fabriquee(&mut self) -> Refraction {
        let mut r = Refraction::default();
        if self.sur(2) {
            return r;
        }
        r.profil = v4(
            self.reel(0., 1.),
            self.reel(0., 600.),
            self.entier(24) as f32,
            self.entier(7) as f32,
        );
        r.signature = self.couleur();
        for b in &mut r.billes {
            *b = v4(
                self.reel(0., 1.),
                self.reel(0., 1.),
                self.reel(0.075, 0.3),
                0.,
            );
        }
        for q in &mut r.cadres {
            *q = v4(
                self.reel(0., 1.),
                self.reel(0., 1.),
                self.reel(0., 0.2),
                self.reel(0., 0.2),
            );
        }
        for q in &mut r.sas {
            *q = v4(
                self.reel(0., 1.),
                self.reel(0., 1.),
                self.reel(0., 0.5),
                self.reel(0., 0.5),
            );
        }
        r
    }
    fn vider_volume(&mut self, v: &TranseVolume) {
        self.v(v.dose);
        for z in v.sas {
            self.r(z);
        }
        self.v(v.reglages);
        self.v(v.glyphes);
    }
    fn vider_vision(&mut self, r: &Refraction) {
        self.v(r.profil);
        self.v(r.signature);
        for q in r.billes.into_iter().chain(r.cadres).chain(r.sas) {
            self.v(q);
        }
    }
    fn compteurs(&mut self, m: &Moteur<D>) {
        self.u(m.arches_dessinees());
        self.u(m.veines_dessinees());
        self.u(m.traits_oeil_dessines());
    }
    /// Une image fabriquée, toutes options tirées. Une image que le banc va
    /// relire n'est pas présentée : après `Present`, le tampon de la fenêtre
    /// n'est plus défini.
    fn rendre_fabrique(&mut self, m: &mut Moteur<D>, c: &Scene, relue: bool) -> bool {
        let (relief, miroir, cockpit) = (!self.sur(4), !self.sur(3), self.sur(2));
        let (presenter, ferrures, eclairage) = (!self.sur(5) && !relue, self.sur(3), !self.sur(3));
        let volume = self.volume_fabrique(c);
        let oeil = self.oeil_fabrique(c);
        let vision = self.vision_fabriquee();
        if self.sur(3) {
            let position = v4(
                self.reel(-400., 400.),
                self.reel(-250., 250.),
                self.reel(0., 9000.),
                self.reel(0., 1.),
            );
            let teinte = self.couleur();
            m.lumiere(position, teinte);
        }
        let o = Options3d {
            relief,
            miroir,
            cockpit,
            presenter,
            ferrures,
            eclairage,
            volume,
            oeil: &oeil,
            vision,
        };
        let reussi = self.tenter(m.rendre(c, &o.image())).is_some();
        self.compteurs(m);
        reussi
    }

    // --- Parties réelles ----------------------------------------------------
    fn vol(&mut self) -> Vol {
        let mut v = Vol {
            jeu: Partie::new(false, W),
            effets: Effets::default(),
            realisateur: Realisateur::default(),
            suivi: VueSasMobile::default(),
            cadre: Scene::default(),
            w: 1280,
            h: 720,
            cockpit_w: 0,
            cockpit_h: 0,
            confort: false,
            presentation: false,
            dimensionne: false,
            tempo: 0.,
        };
        self.fenetre(&mut v);
        v
    }
    fn fenetre(&mut self, v: &mut Vol) {
        (v.w, v.h) = self.parmi(&FENETRES);
        v.jeu.fenetre(v.w.into(), v.h.into());
    }
    /// Un pas du jeu, dans l'ordre de Fenetre.cpp.
    fn tour(&mut self, v: &mut Vol, c: &Commandes) {
        let p = &mut v.jeu;
        let (cibles, salle) = (p.cibles_arcade(), p.etat().stage);
        p.pas(c);
        if p.arcade() {
            if p.cibles_arcade() != cibles {
                v.effets.accent_arcade(GenreBonus::Double);
            } else if p.chapitre(p.etat().stage) != p.chapitre(salle) {
                v.effets.accent_arcade(GenreBonus::Bouclier);
            }
        }
        let n = scene::palette_neon(&p.section().theme, false);
        v.effets.pas(p, n, v.confort, false);
        if v.presentation {
            let vision = v.effets.dose_capsule(v.confort) > 0.001;
            v.realisateur
                .pas(p, true, v.confort, v.w.into(), v.h.into(), vision);
        }
    }
    /// Une image, comme Application::dessiner. Les réglages d'atelier sont
    /// tirés.
    fn dessiner(&mut self, m: &mut Moteur<D>, v: &mut Vol, relue: bool) {
        let (avec_cockpit, presenter, ferrures) =
            (!self.sur(3), !self.sur(6) && !relue, !self.sur(4));
        let (eclairage, teinte_capsule) = (!self.sur(4), !self.sur(5));
        let (dessiner_oeil, refracter, transe_forte) = (!self.sur(6), !self.sur(6), !self.sur(4));
        let (vert_dub, gravure) = (!self.sur(4), !self.sur(5));
        v.dimensionne = self.tenter(m.dimensionner(v.w, v.h)).is_some() || v.dimensionne;
        let jeu_normal = !v.presentation;
        if !jeu_normal {
            v.suivi = VueSasMobile::default();
        }
        let o = Options {
            confort: v.confort,
            ajuster_portrait: jeu_normal,
            ..Options::default()
        };
        let suivi = jeu_normal.then_some(&mut v.suivi);
        v.cadre
            .construire(&v.jeu, v.w as f32, v.h as f32, &o, Some(&v.effets), suivi);
        // Le son n'est pas de ce banc : sa phase est tirée.
        let vibre = !v.confort && self.sur(2);
        v.tempo = if v.confort {
            0.
        } else {
            lerp_std(v.tempo, if vibre { 1. } else { 0. }, 0.25)
        };
        v.cadre.reflet.rythme = v4(self.reel(0., 1.), self.reel(0., 1.), v.tempo, 0.);
        let lampe = v.effets.lumiere(v.confort);
        m.lumiere(lampe.position, lampe.teinte);
        if avec_cockpit && !self.sur(3) {
            // Le tableau de bord suit la fenêtre, sauf quand il se dessine à part.
            if self.sur(3) || v.cockpit_w == 0 {
                v.cockpit_w = 4 + self.entier(60) as u32;
                v.cockpit_h = 4 + self.entier(40) as u32;
            }
            let image = tableau(v.cockpit_w, v.cockpit_h, self.entier(256) as u32);
            self.tenter(m.charger_cockpit(v.cockpit_w, v.cockpit_h, Some(&image)));
        }
        // Atelier : mêmes fonctions avec les réglages contraires.
        if self.sur(8) {
            let volume = volume_capsule(
                &v.cadre,
                &v.effets,
                !v.confort,
                !teinte_capsule,
                !transe_forte,
                !vert_dub,
            );
            self.vider_volume(&volume);
            let vision = refraction(&v.cadre, &v.jeu, &v.effets, !v.confort, !transe_forte);
            self.vider_vision(&vision);
        }
        let mut volume = volume_capsule(
            &v.cadre,
            &v.effets,
            v.confort,
            teinte_capsule,
            transe_forte,
            vert_dub,
        );
        let bleue = v.effets.capsule_son == GenreBonus::RealiteBleue;
        if v.effets.capsule_active() && bleue && teinte_capsule && gravure {
            let phase = self.reel(0., 1.);
            let basses = if self.sur(2) { self.reel(0., 1.) } else { 0. };
            volume.glyphes = v4(volume.dose.0[0], volume.dose.0[1], phase, basses);
        }
        if v.effets.capsule_active() {
            v.cadre.reflet.arcade.0[0] = 0.;
            v.cadre.reflet.optique = V4::default();
        }
        let motif = if dessiner_oeil {
            sas::oeil(&v.cadre, &v.effets, v.confort, W)
        } else {
            Vec::new()
        };
        let optique = if refracter {
            refraction(&v.cadre, &v.jeu, &v.effets, v.confort, transe_forte)
        } else {
            Refraction::default()
        };
        self.vider_volume(&volume);
        self.vider_vision(&optique);
        self.u(motif.len() as u32);
        let format = realisation::format(v.w.into(), v.h.into());
        if v.presentation && !v.confort && format && v.effets.dose_capsule(false) <= 0.001 {
            self.b(m.preparer_exterieur_demo());
            let z = realisation::position_navette(&v.jeu);
            let fait =
                m.rendre_exterieur_demo(&v.cadre, &v.realisateur.plan, z, avec_cockpit, presenter);
            let exterieur = self.tenter(fait).unwrap_or(false);
            self.b(exterieur);
            if exterieur {
                return;
            }
        }
        let o = Options3d {
            relief: true,
            miroir: true,
            cockpit: avec_cockpit,
            presenter,
            ferrures,
            eclairage,
            volume,
            oeil: &motif,
            vision: optique,
        };
        self.tenter(m.rendre(&v.cadre, &o.image()));
        self.compteurs(m);
    }
    fn commander(&mut self, p: &Partie, style: i32, cible: &mut V, turbo: &mut bool) -> Commandes {
        let e = p.etat();
        match style {
            0 => Commandes {
                lancer: e.ball_stuck,
                ..p.pilote()
            },
            1 => {
                let mut c = p.pilote();
                c.lancer = e.ball_stuck && self.sur(30);
                if self.sur(50) {
                    let x = self.reel(-0.5, 0.5);
                    *cible = V::new(x.into(), self.reel(-0.5, 0.5).into());
                }
                if self.sur(90) {
                    *turbo = !*turbo;
                }
                c.x += cible.x as f32;
                c.y += cible.y as f32;
                c.turbo = *turbo;
                c.avance |= *turbo;
                c
            }
            2 => Commandes {
                avance: true,
                ..repos()
            },
            _ => p.pilote_presentation(),
        }
    }
    /// Un trajet joué et dessiné. Les vies rendues laissent des fissures.
    fn jouer(
        &mut self,
        m: &mut Moteur<D>,
        v: &mut Vol,
        style: i32,
        n: i32,
        cadence: i32,
        capture: i32,
    ) {
        let (mut cible, mut turbo) = (V::NUL, false);
        for t in 0..n {
            let c = self.commander(&v.jeu, style, &mut cible, &mut turbo);
            self.tour(v, &c);
            if v.jeu.etat().lives < 2 {
                v.jeu.etat_mut().lives = 3;
            }
            if self.sur(900) {
                self.fenetre(v);
            }
            if self.sur(if v.confort { 80 } else { 500 }) {
                v.confort = !v.confort;
            }
            // Une capsule de plus que celles du parcours.
            if self.sur(260) {
                let genre = self.parmi(&CAPSULES);
                v.effets.bonus(genre);
            }
            if t % cadence == 0 {
                self.dessiner(m, v, t % capture == 0);
                if v.dimensionne && t % capture == 0 {
                    self.relire(m, t % (2 * capture) == 0);
                }
                self.bilan();
            }
            if v.jeu.perdu() || v.jeu.victoire() {
                self.dessiner(m, v, false);
                v.jeu.rejouer();
                v.realisateur.nouveau();
            }
        }
    }
    fn lancer(&mut self, v: &mut Vol, sorte: i32) {
        let p = &mut v.jeu;
        let lance = match sorte {
            0..3 => {
                let mode = [Mode::EPISODE_1, Mode::EPISODE_2, Mode::EPISODE_3][sorte as usize];
                let (section, difficulte) = (self.entier(40), self.entier(3));
                p.demarrer(mode, section, difficulte)
            }
            3 => p.demarrer_arcade(),
            4 => {
                let (debut, polarite) = (self.entier(9) - 1, self.entier(5) - 2);
                p.demarrer_voyage(debut, polarite)
            }
            5 => {
                let g = self.tirer();
                let (premiere, difficulte) = (self.entier(200), self.entier(4));
                p.demarrer_infini(g, premiere, difficulte)
            }
            _ => {
                let (d, rapide) = (self.entier(3), self.sur(2));
                v.presentation = true;
                p.demarrer_presentation(d, rapide)
            }
        };
        self.b(lance);
    }
    fn creer(&mut self, fenetre: isize, warp: bool) -> Option<Moteur<D>> {
        let reglages = Reglages {
            file_courte: self.file_courte,
        };
        let m = Moteur::nouveau(self.d3d.clone(), fenetre, warp, &self.ressources, reglages);
        let m = self.tenter(m);
        self.bilan();
        m
    }
    /// Fenêtre du banc : fausse sur Mac ; sous Windows, une vraie fenêtre
    /// jamais montrée, neuve à chaque moteur. Après « hors-ecran », plus
    /// aucune fenêtre.
    fn fenetre_banc(&self, visible: bool) -> isize {
        if !visible || self.hors_ecran {
            return 0;
        }
        match self.sortie {
            Sortie::Faux(_) => 1,
            Sortie::Fichier(_) => fenetre_cachee(),
        }
    }
    fn parties(&mut self, n: i32, warp: bool) {
        for k in 0..n {
            let Some(mut m) = self.creer(self.fenetre_banc(k % 3 != 0), warp) else {
                continue;
            };
            let mut v = self.vol();
            let sorte = k % 7;
            self.lancer(&mut v, sorte);
            let style = if sorte == 6 { 3 } else { self.entier(3) };
            let (pas, cadence) = if sorte == 6 { (3600, 40) } else { (1200, 24) };
            self.jouer(&mut m, &mut v, style, pas, cadence, 240);
            drop(m);
            self.bilan();
        }
    }
    fn syntheses(&mut self, n: i32, warp: bool) {
        let Some(mut m) = self.creer(self.fenetre_banc(true), warp) else {
            return;
        };
        let mut dimensionne = false;
        for k in 0..n {
            if k % 40 == 0 {
                let (w, h) = self.parmi(&FENETRES);
                dimensionne = self.tenter(m.dimensionner(w, h)).is_some() || dimensionne;
            }
            if self.sur(5) {
                let (w, h) = (1 + self.entier(40) as u32, 1 + self.entier(30) as u32);
                let image = tableau(w, h, k as u32);
                self.tenter(m.charger_cockpit(w, h, Some(&image)));
            }
            let c = self.fabriquer(k % 4 == 0);
            // Une même scène dessinée deux fois : les portes ne sont pas refaites.
            for _ in 0..if self.sur(4) { 2 } else { 1 } {
                self.rendre_fabrique(&mut m, &c, false);
            }
            // La même porte, un seul champ changé : son maillage est refait.
            if !c.portes.is_empty() && self.sur(2) {
                let mut d = c.clone();
                let rang = self.entier(d.portes.len() as i32) as usize;
                let champ = self.entier(10);
                let g = &mut d.portes[rang];
                match champ {
                    0 => g.largeur += 1.,
                    1 => g.hauteur += 1.,
                    2 => g.epaisseur += 30.,
                    _ if champ == 3 || g.trous.is_empty() => {
                        let h = self.trou_fabrique();
                        d.portes[rang].trous.push(h);
                    }
                    _ => {
                        let trou = self.entier(g.trous.len() as i32) as usize;
                        let h = &mut g.trous[trou];
                        match champ {
                            4 => h.x += 1.,
                            5 => h.y += 1.,
                            6 => h.largeur += 1.,
                            7 => h.hauteur += 1.,
                            8 => h.forme = if h.forme == "round" { "rect" } else { "round" }.into(),
                            _ => h.rotation += 15.,
                        }
                    }
                }
                self.rendre_fabrique(&mut m, &d, false);
                self.rendre_fabrique(&mut m, &c, false);
            }
            if dimensionne && k % 25 == 0 {
                self.rendre_fabrique(&mut m, &c, true);
                self.relire(&m, k % 50 == 0);
            }
            self.bilan();
        }
        drop(m);
        self.bilan();
    }
    /// Vue extérieure et caméra d'atelier sur des scènes fabriquées.
    fn exterieurs(&mut self, n: i32, warp: bool) {
        let Some(mut m) = self.creer(self.fenetre_banc(true), warp) else {
            return;
        };
        self.tenter(m.dimensionner(1280, 720));
        self.u(m.triangles_vaisseau_demo());
        self.r(m.nez_vaisseau_demo());
        for k in 0..n {
            let mut c = self.fabriquer(false);
            if !self.sur(8) {
                (
                    c.vue.projection.0[0],
                    c.vue.projection.0[1],
                    c.vue.ambiance.0[3],
                ) = (1280., 720., 0.);
            }
            let oeil = c.vue.oeil.0;
            const GENRES: [Genre; 5] = [
                Genre::Cockpit,
                Genre::Poursuite,
                Genre::Laterale,
                Genre::Passage,
                Genre::Poursuite,
            ];
            let genre = self.parmi(&GENRES);
            let z = if self.sur(12) {
                f32::NAN
            } else {
                oeil[2] + self.reel(200., 900.)
            };
            let point = |x, y, z| realisation::Point { x, y, z };
            let q = if self.sur(3) {
                let depuis = point(
                    self.reel(-200., 200.),
                    self.reel(-120., 120.),
                    z - self.reel(300., 700.),
                );
                realisation::regarder(genre, depuis, point(0., 0., z + 60.), self.reel(300., 700.))
            } else {
                let oeil = point(
                    self.reel(-300., 300.),
                    self.reel(-200., 200.),
                    z - self.reel(200., 900.),
                );
                let (lacet, tangage) = (self.reel(-0.6, 0.6), self.reel(-0.4, 0.4));
                let focale = if self.sur(9) {
                    0.
                } else {
                    self.reel(300., 900.)
                };
                realisation::Plan {
                    genre,
                    oeil,
                    lacet,
                    tangage,
                    focale,
                }
            };
            // Cadrés mais refusés : visée dans l'axe, puis œil contre la paroi.
            let q = if self.sur(10) {
                let oeil = point(0., 0., z - 600.);
                realisation::Plan {
                    genre: Genre::Poursuite,
                    oeil,
                    lacet: 0.,
                    tangage: 0.,
                    focale: 560.,
                }
            } else if self.sur(10) {
                realisation::regarder(
                    Genre::Laterale,
                    point(395., 0., z - 500.),
                    point(0., 0., z + 60.),
                    560.,
                )
            } else {
                q
            };
            // Un plan sur trois est sûr d'être cadré : seuls le Confort et la
            // marge devant le nez de la navette décident alors.
            let q = if k % 3 == 0 {
                c.vue.projection = v4(1280., 720., 560., 0.);
                c.vue.ambiance.0[3] = if k % 12 == 0 { 1. } else { 0. };
                let marge = if k % 9 == 0 { 29.5 } else { 30.5 };
                c.vue.monde.0[2] = z + m.nez_vaisseau_demo() + marge;
                let (oeil, cible) = (point(120., -70., z - 500.), point(0., 0., z + 60.));
                realisation::regarder(Genre::Poursuite, oeil, cible, 560.)
            } else {
                q
            };
            let (cockpit, presenter) = (self.sur(3), self.sur(2) && k % 20 != 0);
            let fait = m.rendre_exterieur_demo(&c, &q, z, cockpit, presenter);
            let fait = self.tenter(fait).unwrap_or(false);
            self.b(fait);
            self.u(m.triangles_vaisseau_demo());
            self.r(m.nez_vaisseau_demo());
            let demi = windemo::Point {
                x: c.vue.monde.0[0],
                y: c.vue.monde.0[1],
                z: 0.,
            };
            let position = windemo::Point {
                x: oeil[0],
                y: oeil[1],
                z: oeil[2],
            };
            let visee = windemo::Point {
                x: oeil[0] + self.reel(-90., 90.),
                y: oeil[1] + self.reel(-50., 50.),
                z: oeil[2] + 780.,
            };
            let (fixe, silhouette, calme) = (self.sur(2), !self.sur(6), self.sur(7));
            let plan = if fixe {
                windemo::fixe(position, visee, demi, true, silhouette, calme)
            } else {
                windemo::poursuite(visee, demi, true, true, false)
            };
            // Le témoin garde le résultat précédent quand l'appel échoue.
            let fait = self.tenter(m.rendre_camera_demo(&c, &plan)).unwrap_or(fait);
            self.b(fait);
            if k % 20 == 0 {
                self.relire(&m, k % 40 == 0);
            }
            self.bilan();
        }
        drop(m);
        self.bilan();
    }

    /// Valeurs limites que les scènes fabriquées ne tirent pas : vue
    /// extérieure d'une scène vide ou presque (la verrière suit le nombre
    /// d'objets), secteurs hors de 0 et 1, matières entre deux entiers ou
    /// négatives, nombre de sas entre deux entiers.
    fn limites(&mut self, warp: bool) {
        let Some(mut m) = self.creer(self.fenetre_banc(true), warp) else {
            return;
        };
        self.tenter(m.dimensionner(640, 400));
        let point = |x, y, z| realisation::Point { x, y, z };
        let q = realisation::regarder(
            Genre::Poursuite,
            point(120., -70., 700.),
            point(0., 0., 1260.),
            560.,
        );
        let cadrer = |c: &mut Scene| {
            c.vue.projection = v4(1280., 720., 500., 0.);
            c.vue.oeil = v4(0., 0., 1000., 0.);
            c.vue.monde = v4(420., 260., 1600., 0.);
        };
        let blanc = v4(1., 1., 1., 1.);
        for n in 0..4 {
            let mut c = Scene::default();
            cadrer(&mut c);
            for i in 0..n {
                let surface = if i % 2 != 0 {
                    Surface::Obstacle
                } else {
                    Surface::Verre
                };
                let centre = v4(40. * i as f32, 0., 1500., 0.);
                poser(
                    &mut c,
                    Forme::Bille,
                    surface,
                    centre,
                    v4(30., 30., 30., 0.),
                    blanc,
                    0,
                );
            }
            let fait = m.rendre_exterieur_demo(&c, &q, 1200., false, false);
            let fait = self.tenter(fait).unwrap_or(false);
            self.b(fait);
            self.bilan();
        }
        let mut c = self.fabriquer(true);
        // Deux matières différentes : un secteur négatif prend la seconde.
        c.reflet.sections.0[1] = 1.;
        c.textures = ["gold_foil", "led_tiles"];
        const SECTEURS: [i32; 6] = [-1, 2, 0, 3, 1, -7];
        const ECARTS: [f32; 5] = [-0.4, 0.9, 0., -1.2, 0.5];
        for (i, o) in c.objets.iter_mut().enumerate() {
            o.secteur = SECTEURS[i % 6];
            o.pose.centre.0[3] += ECARTS[i % 5];
        }
        for _ in 0..2 {
            self.rendre_fabrique(&mut m, &c, false);
        }
        self.bilan();
        // Veines entre deux parois : des seize sas annoncés, seuls les premiers
        // comptent, en nombre entier pris vers zéro. Les veines sont en 1440,
        // 2160, 2880 et 3600, chacune à la place d'un sas.
        let mut d = Scene::default();
        cadrer(&mut d);
        for cote in [-1f32, 1.] {
            let centre = v4(cote * 420., 0., 3000., 0.);
            poser(
                &mut d,
                Forme::Bloc,
                Surface::Paroi,
                centre,
                v4(4., 520., 6000., 0.),
                blanc,
                0,
            );
        }
        // Deux matières qui ne valent « paroi » que prises vers zéro.
        d.objets[0].pose.centre.0[3] = -0.5;
        d.objets[1].pose.centre.0[3] = 0.5;
        for n in [-3f32, -0.5, 0., 0.9, 1., 2.999, 4., 16.] {
            let mut volume = TranseVolume::default();
            for (j, sas) in volume.sas.iter_mut().enumerate() {
                *sas = 1440. + 720. * j as f32;
            }
            volume.dose = v4(0.5, 1., 33., n);
            let image = Image {
                miroir: false,
                presenter: false,
                volume,
                ..Default::default()
            };
            self.tenter(m.rendre(&d, &image));
            self.compteurs(&m);
        }
        self.bilan();
        drop(m);
        self.bilan();
    }

    // --- Fonctions sans Direct3D -------------------------------------------
    fn vider_plan(&mut self, p: &windemo::Plan) {
        for x in [p.oeil.x, p.oeil.y, p.oeil.z, p.focale] {
            self.r(x);
        }
        self.b(windemo::active(&p.base));
        for a in [p.base.droite, p.base.verticale, p.base.avant] {
            self.v(a);
        }
    }
    fn cameras(&mut self, n: i32) {
        for k in 0..n {
            let demi = windemo::Point {
                x: self.nombre(100., 500.),
                y: self.nombre(60., 300.),
                z: 0.,
            };
            let oeil = windemo::Point {
                x: self.nombre(-450., 450.),
                y: self.nombre(-280., 280.),
                z: self.nombre(0., 9000.),
            };
            let tiree = windemo::Point {
                x: oeil.x + self.nombre(-300., 300.),
                y: oeil.y + self.nombre(-200., 200.),
                z: oeil.z + self.nombre(-200., 900.),
            };
            // Une fois sur cinquante, droit dans l'axe du couloir : route d'origine.
            let cible = if k % 50 != 0 {
                tiree
            } else {
                windemo::Point {
                    z: oeil.z + 500.,
                    ..oeil
                }
            };
            let (support, silhouette, confort) = (!self.sur(8), !self.sur(8), self.sur(8));
            let fixe = windemo::fixe(oeil, cible, demi, support, silhouette, confort);
            self.vider_plan(&fixe);
            self.vider_plan(&windemo::poursuite(
                cible, demi, support, silhouette, confort,
            ));
            let (lacet, tangage) = (self.nombre(-3.2, 3.2), self.nombre(-1.6, 1.6));
            let focale = self.nombre(-10., 900.);
            let controlee = self.sur(2);
            let oriente = windemo::orienter(
                oeil, lacet, tangage, focale, demi, support, silhouette, confort, controlee,
            );
            self.vider_plan(&oriente);
            let u = windemo::unitaire(cible);
            for x in [u.x, u.y, u.z] {
                self.r(x);
            }
            // Vecteurs autour du millième, en deçà duquel il n'y a plus de
            // direction.
            let petit = windemo::Point {
                x: self.reel(-0.006, 0.006),
                y: self.reel(-0.006, 0.006),
                z: self.reel(-0.006, 0.006),
            };
            let infime = windemo::unitaire(petit);
            for x in [infime.x, infime.y, infime.z] {
                self.r(x);
            }
            let q = windemo::Point {
                x: self.nombre(-450., 450.),
                y: self.nombre(-280., 280.),
                z: self.nombre(0., 9000.),
            };
            let (largeur, hauteur) = (self.nombre(1., 1920.), self.nombre(1., 1080.));
            let (demi_h, f) = (self.nombre(1., 300.), self.nombre(1., 900.));
            let (miroir, calme) = (self.sur(3), self.sur(5));
            let hauteur_miroir = self.nombre(0., 260.);
            let plan = if self.sur(3) {
                windemo::Plan::default()
            } else if self.sur(2) {
                fixe
            } else {
                oriente
            };
            let c = windemo::clip(
                q,
                oeil,
                largeur,
                hauteur,
                demi_h,
                f,
                miroir,
                hauteur_miroir,
                calme,
                &plan,
            );
            for x in c {
                self.r(x);
            }
        }
    }
    /// Constantes de vision sur des scènes et des parties fabriquées.
    fn visions(&mut self, n: i32) {
        let mut jeu = Partie::new(false, W);
        let lance = jeu.demarrer_voyage(0, 0);
        self.b(lance);
        const ECHELLES: [f32; 4] = [1., 1., 0.75, 1.3];
        const MOTIFS_VISION: [Motif; 4] =
            [Motif::Prisme, Motif::Rangee, Motif::Orbites, Motif::Courant];
        for _ in 0..n {
            let mut c = self.fabriquer(false);
            // Plus de sas que les seize places du volume.
            let en_plus = if self.sur(4) { self.entier(40) } else { 0 };
            for i in (1..=en_plus).rev() {
                let centre = v4(0., 0., c.vue.oeil.0[2] + self.reel(-500., 9000.), 0.);
                poser(
                    &mut c,
                    Forme::Bloc,
                    Surface::Porte,
                    centre,
                    v4(840., 520., 100., 0.),
                    v4(1., 1., 1., 1.),
                    0,
                );
                let dernier = c.objets.len() - 1;
                c.objets[dernier].porte = c.portes.len() as i32;
                let mut g = PorteActive {
                    cle: i,
                    largeur: 420.,
                    hauteur: 260.,
                    epaisseur: 100.,
                    trous: Vec::new(),
                };
                for _ in 0..self.entier(3) {
                    let h = self.trou_fabrique();
                    g.trous.push(h);
                }
                c.portes.push(g);
            }
            // Plus de billes que les six places de la vision.
            let billes = if self.sur(4) { 3 + self.entier(8) } else { 0 };
            for _ in 0..billes {
                let z = c.vue.oeil.0[2];
                let centre = v4(
                    self.reel(-200., 200.),
                    self.reel(-120., 120.),
                    z + self.reel(300., 2500.),
                    0.,
                );
                poser(
                    &mut c,
                    Forme::Bille,
                    Surface::Chrome,
                    centre,
                    v4(32., 32., 32., 0.),
                    v4(1., 1., 1., 1.),
                    0,
                );
            }
            if self.sur(10) {
                c.vue.monde.0[1] = if self.sur(2) { 0. } else { -1. };
            }
            if self.sur(10) {
                c.vue.projection.0[0] = if self.sur(2) { 0. } else { -3. };
            }
            if self.sur(10) {
                c.vue.projection.0[1] = if self.sur(2) { 0. } else { -5. };
            }
            // Virage : l'œil et la raquette près du sas 2.
            if self.sur(3) {
                c.vue.oeil = v4(
                    self.reel(-60., 60.),
                    self.reel(-40., 40.),
                    self.reel(11400., 13500.),
                    12000.,
                );
            }
            let mut e = Effets::default();
            if !self.sur(6) {
                e.bonus(self.parmi(&CAPSULES));
            } else if self.sur(2) {
                e.accent_arcade(self.parmi(&CAPSULES));
            }
            e.arcade = if self.sur(8) { 0. } else { self.reel(0., 1.) };
            if self.sur(5) {
                e.duree_vision = self.reel(0.5, 40.);
            }
            e.motif = MOTIFS_VISION[self.entier(4) as usize];
            let oeil = f64::from(c.vue.oeil.0[2]);
            let travel = if self.sur(6) {
                oeil - f64::from(self.reel(0., 3.))
            } else {
                oeil + f64::from(self.reel(0., 900.))
            };
            let (px, py) = (self.reel(-1., 1.), self.reel(-1., 1.));
            let (tx, ty) = (self.reel(-1., 1.), self.reel(-1., 1.));
            let jumelle = self.sur(3);
            let tick = self.entier(100000);
            let echelle = self.parmi(&ECHELLES);
            let etat = jeu.etat_mut();
            etat.travel = travel;
            etat.paddle = [px.into(), py.into()];
            etat.twin_paddle = [tx.into(), ty.into()];
            etat.twin_active = jumelle;
            etat.tick = tick.into();
            etat.paddle_bonus_scale = echelle;
            let (confort, teinte, forte, vert_dub) =
                (self.sur(5), !self.sur(3), !self.sur(3), !self.sur(3));
            let volume = volume_capsule(&c, &e, confort, teinte, forte, vert_dub);
            self.vider_volume(&volume);
            let vision = refraction(&c, &jeu, &e, confort, forte);
            self.vider_vision(&vision);
        }
    }
    /// Le tri des objets transparents : `std::sort` de la bibliothèque du
    /// client.
    fn tris(&mut self, n: i32) {
        const NOMBRES: [i32; 6] = [1, 2, 3, 7, 40, 100000];
        for _ in 0..n {
            let taille = if self.sur(4) {
                self.entier(400)
            } else {
                self.entier(60)
            };
            let cles = self.parmi(&NOMBRES);
            let motif = self.entier(5);
            let mut fondus: Vec<(f32, i32)> = (0..taille)
                .map(|i| {
                    let cle = match motif {
                        0 => self.entier(cles),
                        1 => i * cles / (taille + 1),
                        2 => (taille - i) * cles / (taille + 1),
                        3 => i.min(taille - i) % cles,
                        _ if i % 2 != 0 => self.entier(cles),
                        _ => cles / 2,
                    };
                    (cle as f32 * 100., i)
                })
                .collect();
            tri::trier(&mut fondus, |a, b| a.0 > b.0);
            for (_, rang) in fondus {
                self.e(rang);
            }
        }
    }
}

// --- Scénarios du faux Direct3D --------------------------------------------
impl Banc<Faux> {
    fn regler(&self, r: faux::Reglages) {
        self.d3d.regler(|ancien| *ancien = r);
        self.d3d.remettre_appels();
    }
    fn identite(&mut self, gpu: &faux::Objet, materiel: bool, refus: bool) {
        let d3d = self.d3d.clone();
        match identifier_dxgi(&d3d, gpu, materiel) {
            Ok(id) => {
                self.texte(&id.ligne);
                if refus {
                    self.b(id.refus);
                }
                drop(id);
                self.octet(0);
            }
            Err(e) => self.erreur(&e),
        }
    }
    /// Construction, tailles, tableau de bord et relectures, fenêtre ou non.
    fn moteurs(&mut self) {
        const TAILLES: [(u32, u32); 11] = [
            (0, 0),
            (640, 0),
            (0, 400),
            (640, 400),
            (640, 400),
            (1, 1),
            (3, 2),
            (5, 7),
            (1280, 720),
            (641, 400),
            (641, 401),
        ];
        for cas in 0..40i32 {
            self.regler(faux::Reglages {
                sans_materiel: cas % 5 == 1 || cas == 13,
                sans_warp: cas % 5 == 2 || cas == 13,
                statut_com: match cas % 7 {
                    3 => 1,
                    4 => RPC_E_CHANGED_MODE,
                    5 => 0x8004_0154_u32 as i32,
                    _ => S_OK,
                },
                latence: if cas % 4 == 0 { 1 } else { 3 },
                latence_sourde: cas % 12 == 6,
                ..Default::default()
            });
            let (fenetre, warp) = (cas % 2 == 0, cas % 3 == 0);
            self.e(cas);
            self.b(fenetre);
            self.b(warp);
            let Some(mut m) = self.creer(self.fenetre_banc(fenetre), warp) else {
                continue;
            };
            self.b(m.warp());
            if self.file_courte {
                self.tenter_u32(m.latence_warp());
            }
            if let Some(gpu) = m.peripherique().cloned() {
                self.identite(&gpu, !m.warp(), true);
            }
            let c = self.fabriquer(false);
            self.tenter(m.rendre(&c, &Image::default()));
            for (w, h) in TAILLES {
                self.tenter(m.dimensionner(w, h));
                self.bilan();
                if w == 0 || h == 0 {
                    continue;
                }
                self.tenter(m.rendre(
                    &c,
                    &Image {
                        cockpit: true,
                        ..Default::default()
                    },
                ));
                self.relire(&m, w < 700);
                let (cw, ch) = (w % 7 + 1, h % 5 + 1);
                let image = tableau(cw, ch, cas as u32);
                self.tenter(m.charger_cockpit(cw, ch, (cas % 4 != 1).then_some(&image)));
                let (w2, h2) = (
                    if cas % 3 != 0 { cw } else { 0 },
                    if cas % 5 != 0 { ch } else { 0 },
                );
                self.tenter(m.charger_cockpit(w2, h2, Some(&image)));
                let image = Image {
                    relief: false,
                    miroir: false,
                    cockpit: true,
                    presenter: cas % 4 == 0,
                    ferrures: true,
                    eclairage_cockpit: false,
                    ..Default::default()
                };
                self.tenter(m.rendre(&c, &image));
                self.bilan();
            }
            // Tableau de bord dont seule la hauteur, puis seule la largeur change.
            let bord = tableau(6, 4, 3);
            for (w, h) in [(5, 3), (5, 4), (5, 4), (6, 4)] {
                self.tenter(m.charger_cockpit(w, h, Some(&bord)));
            }
            // Dossier absent : la copie BMP ne s'écrit pas.
            let absent = self.travail.join("absent").join("image.bmp");
            self.tenter_u32(m.couleurs(Some(&absent)));
            drop(m);
            self.bilan();
        }
        self.regler(Default::default());
    }
    fn dossiers(parent: &Path) -> Vec<PathBuf> {
        let mut v: Vec<PathBuf> = std::fs::read_dir(parent)
            .expect("dossier du banc")
            .map(|d| d.expect("entrée").path())
            .collect();
        v.sort();
        v
    }
    /// Ressources abîmées, compilations refusées sans texte, puis cache de huit
    /// matières.
    fn ressources_abimees(&mut self) {
        self.regler(Default::default());
        let bonnes = self.ressources.clone();
        let parent = bonnes
            .parent()
            .expect("dossier des ressources")
            .to_path_buf();
        for d in Self::dossiers(&parent.join("abimees")) {
            self.texte(&d.file_name().expect("nom").to_string_lossy());
            self.ressources = d;
            self.creer(0, true);
        }
        self.ressources = bonnes;
        for k in 1..=20 {
            self.regler(faux::Reglages {
                message_compilation: false,
                panne: k,
                ..Default::default()
            });
            self.creer(0, false);
        }
        self.regler(Default::default());
        let Some(mut m) = self.creer(0, true) else {
            return;
        };
        self.tenter(m.dimensionner(64, 40));
        for k in 0..70 {
            let mut c = self.fabriquer(false);
            c.textures[0] = match k % 9 {
                7 => "absente",
                8 => "sans_normales",
                _ if k < 30 => MATIERES[k as usize % 12],
                _ => MATIERES[self.entier(12) as usize],
            };
            c.textures[1] = MATIERES[self.entier(12) as usize];
            self.tenter(m.rendre(&c, &Image::default()));
            self.bilan();
        }
        drop(m);
        self.bilan();
    }
    fn appareil(&mut self, pilote: u32) -> Option<Appareil<Faux>> {
        let a = self
            .d3d
            .creer_appareil(pilote, &[D3D_FEATURE_LEVEL_11_0], None);
        self.e(a.as_ref().err().copied().unwrap_or(S_OK));
        a.ok()
    }
    /// Décodage de PNG de toutes tailles, avec une panne à chaque appel.
    fn surfaces(&mut self) {
        self.regler(Default::default());
        let dossier = self
            .ressources
            .parent()
            .expect("dossier des ressources")
            .join("tailles");
        let fichiers = Self::dossiers(&dossier);
        let Some(a) = self.appareil(D3D_DRIVER_TYPE_WARP) else {
            return;
        };
        {
            let decodeur = Surfaces::nouveau(&self.d3d).expect("décodeur du banc");
            for f in &fichiers {
                match decodeur.lire(f) {
                    Ok(p) => {
                        self.u(p.w);
                        self.u(p.h);
                        self.bloc(&p.data);
                        self.octet(0);
                    }
                    Err(e) => self.erreur(&e),
                }
                for couleurs in [true, false] {
                    let vue = decodeur.png(&a.gpu, &a.commandes, f, couleurs);
                    self.tenter(vue);
                }
                self.bilan();
            }
            let grande = dossier.join("T_grande_BC.png");
            for panne in 1..=14 {
                self.regler(faux::Reglages {
                    panne,
                    code_panne: CODES[panne as usize % 4],
                    ..Default::default()
                });
                let vue = decodeur.png(&a.gpu, &a.commandes, &grande, true);
                self.tenter(vue);
                self.bilan();
            }
        }
        // COM ouvert de quatre façons, décodeur refusé.
        for statut_com in [S_OK, 1, RPC_E_CHANGED_MODE, 0x8004_0154_u32 as i32] {
            for panne in [0, 2] {
                self.regler(faux::Reglages {
                    statut_com,
                    panne,
                    ..Default::default()
                });
                // Le témoin referme son décodeur avant de noter la réussite.
                match Surfaces::nouveau(&self.d3d) {
                    Ok(decodeur) => {
                        drop(decodeur);
                        self.octet(0);
                    }
                    Err(e) => self.erreur(&e),
                }
                self.bilan();
            }
        }
        self.regler(Default::default());
        drop(a);
        self.bilan();
    }
    /// Identité DXGI de l'appareil qui dessine.
    fn identites(&mut self) {
        self.regler(Default::default());
        let Some(a) = self.appareil(D3D_DRIVER_TYPE_HARDWARE) else {
            return;
        };
        #[rustfmt::skip]
        const NOMS: [&str; 6] = ["NVIDIA GeForce GTX 1050 Ti", "Microsoft Basic Render Driver", "",
            "Carte « é » ☃ 日本", "Intel(R) UHD Graphics 630", "A"];
        for k in 0..96usize {
            let luid_bas = self.tirer() as u32;
            let luid_haut = (self.tirer() >> 40) as i32 - if k % 2 != 0 { 0x80000 } else { 0 };
            self.regler(faux::Reglages {
                adaptateur: faux::Adaptateur {
                    nom: NOMS[k % 6].into(),
                    vendeur: [0x10de, 0x1414, 0x8086, 0x1002][k % 4],
                    modele: [0x1c82, 0x008c, 0x3e92][k % 3],
                    flags: (k / 6 % 4) as u32,
                    luid_bas,
                    luid_haut,
                },
                niveau: if k % 5 != 0 { 0xb000 } else { 0xa100 },
                panne: if k >= 72 { (k as i64 - 72) % 5 } else { 0 },
                code_panne: CODES[k % 4],
                ..Default::default()
            });
            self.identite(&a.gpu, k % 8 < 6, true);
            self.bilan();
        }
        self.regler(Default::default());
        drop(a);
        self.bilan();
    }
    /// Une séance entière, où chaque appel faillible tombera en panne à son
    /// tour.
    fn seance(&mut self, fenetre: isize, warp: bool) {
        let Some(mut m) = self.creer(fenetre, warp) else {
            return;
        };
        let mut dimensionne = self.tenter(m.dimensionner(320, 200)).is_some();
        let image = tableau(9, 4, 7);
        self.tenter(m.charger_cockpit(8, 4, Some(&image)));
        if self.file_courte {
            self.tenter_u32(m.latence_warp());
        }
        let c = self.fabriquer(true);
        for _ in 0..2 {
            self.rendre_fabrique(&mut m, &c, false);
        }
        let tout = Image {
            cockpit: true,
            ferrures: true,
            ..Default::default()
        };
        self.tenter(m.rendre(&c, &tout));
        if dimensionne {
            self.relire(&m, true);
        }
        self.b(m.preparer_exterieur_demo());
        let mut d = c.clone();
        d.vue.projection = v4(1280., 720., 500., 0.);
        d.vue.ambiance.0[3] = 0.;
        d.vue.oeil = v4(0., 0., 1000., 0.);
        d.vue.monde = v4(420., 260., 1600., 0.);
        let point = |x, y, z| realisation::Point { x, y, z };
        let q = realisation::regarder(
            Genre::Poursuite,
            point(120., -70., 700.),
            point(0., 0., 1260.),
            560.,
        );
        let mut fait = false;
        if let Some(f) = self.tenter(m.rendre_exterieur_demo(&d, &q, 1200., true, true)) {
            fait = f;
        }
        self.b(fait);
        let suivi = windemo::Point {
            x: 0.,
            y: 0.,
            z: 1780.,
        };
        let demi = windemo::Point {
            x: 420.,
            y: 260.,
            z: 0.,
        };
        let plan = windemo::poursuite(suivi, demi, true, true, false);
        if let Some(f) = self.tenter(m.rendre_camera_demo(&d, &plan)) {
            fait = f;
        }
        self.b(fait);
        if let Some(f) = self.tenter(m.rendre_exterieur_demo(&d, &q, 1200., false, false)) {
            fait = f;
        }
        self.b(fait);
        self.u(m.triangles_vaisseau_demo());
        self.r(m.nez_vaisseau_demo());
        dimensionne = self.tenter(m.dimensionner(400, 240)).is_some();
        for _ in 0..2 {
            self.tenter(m.charger_cockpit(9, 4, Some(&image)));
        }
        self.rendre_fabrique(&mut m, &c, false);
        if dimensionne {
            self.relire(&m, false);
        }
        if let Some(gpu) = m.peripherique().cloned() {
            self.identite(&gpu, true, false);
        }
        drop(m);
        self.bilan();
    }
    /// Fenêtre et matériel, hors écran, fenêtre WARP demandée, fenêtre WARP de
    /// repli.
    fn pannes(&mut self) {
        for mode in 0..4 {
            let depart = self.graine;
            let fenetre = self.fenetre_banc(mode != 1);
            let warp = mode == 2;
            let base = faux::Reglages {
                sans_materiel: mode == 3,
                ..Default::default()
            };
            self.regler(base.clone());
            self.seance(fenetre, warp);
            let total = self.d3d.appels();
            self.e(total as i32);
            for k in 1..=total {
                self.graine = depart;
                self.regler(faux::Reglages {
                    panne: k,
                    code_panne: CODES[k as usize % 4],
                    ..base.clone()
                });
                self.e(k as i32);
                self.seance(fenetre, warp);
            }
        }
        self.regler(Default::default());
    }
}

fn usage() -> ! {
    eprintln!(
        "usage : rendu_dx_c1 faux|faux-file-courte|warp|materiel flux graine taille ressources travail scénario…"
    );
    std::process::exit(2);
}
fn commun<D: Direct3d + Clone>(b: &mut Banc<D>, nom: &str, k: i32, logiciel: bool) -> bool {
    match nom {
        "hors-ecran" => b.hors_ecran = true,
        "cameras" => b.cameras(6000 * k),
        "tris" => b.tris(2500 * k),
        "visions" => b.visions(4000 * k),
        "parties" => b.parties(7 * k, logiciel),
        "syntheses" => b.syntheses(260 * k, logiciel),
        "exterieurs" => b.exterieurs(120 * k, logiciel),
        "limites" => b.limites(logiciel),
        _ => return false,
    }
    true
}
fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let [
        mode,
        flux,
        graine,
        taille,
        ressources,
        travail,
        scenarios @ ..,
    ] = &args[..]
    else {
        usage()
    };
    let origine: u64 = graine.parse().expect("graine");
    let k: i32 = taille.parse().expect("taille");
    assert!(essais::fixer_graines(0x0123_4567_89ab_cdef));
    let sortie = BufWriter::with_capacity(1 << 20, File::create(flux).expect("ouverture du flux"));
    let (ressources, travail) = (PathBuf::from(ressources), PathBuf::from(travail));
    match mode.as_str() {
        "faux" | "faux-file-courte" => {
            let d3d = Faux::nouveau(Box::new(sortie));
            let mut b = Banc {
                d3d: d3d.clone(),
                sortie: Sortie::Faux(d3d.clone()),
                graine: origine,
                ressources,
                travail,
                captures: 0,
                file_courte: mode == "faux-file-courte",
                hors_ecran: false,
            };
            for nom in scenarios {
                b.graine = origine;
                match nom.as_str() {
                    "moteurs" => b.moteurs(),
                    "ressources" => b.ressources_abimees(),
                    "surfaces" => b.surfaces(),
                    "identites" => b.identites(),
                    "pannes" => b.pannes(),
                    autre if commun(&mut b, autre, k, false) => {}
                    autre => panic!("scénario inconnu : {autre}"),
                }
            }
            b.bilan();
            drop(b);
            d3d.bilan();
        }
        #[cfg(windows)]
        "warp" | "materiel" => {
            use ricochey_natif::rendu_dx::d3d_win::Direct3dWindows;
            let mut b = Banc {
                d3d: Direct3dWindows,
                sortie: Sortie::Fichier(sortie),
                graine: origine,
                ressources,
                travail,
                captures: 0,
                file_courte: false,
                hors_ecran: false,
            };
            for nom in scenarios {
                b.graine = origine;
                match nom.as_str() {
                    "materiel" => {
                        b.syntheses(60 * k, false);
                        b.parties(7, false);
                    }
                    autre if commun(&mut b, autre, k, true) => {}
                    autre => panic!("scénario inconnu : {autre}"),
                }
            }
            if let Sortie::Fichier(f) = &mut b.sortie {
                f.flush().expect("fin du flux");
            }
        }
        _ => usage(),
    }
}

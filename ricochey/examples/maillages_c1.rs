//! Maillages et décors de C1, côté Rust de `controles/maillages-c1.cpp` : même
//! tirage, mêmes appels et même flux binaire. Paramètres : `mac`, `win` ou
//! `winqa`, puis la graine. Lancer `controles/comparer-maillages.sh`.
use ferro_rendu::V4;
use ricochey::decors::galerie::{Cellule, Theme};
use ricochey::decors::vitrail::{Collecte, Famille, Instant};
use ricochey::decors::*;
use ricochey::types::{GenreBonus, Trou};
use std::io::{BufWriter, StdoutLock, Write};

trait Valeur {
    fn ecrire(&self, b: &mut Banc);
}
macro_rules! entiers {
    ($($t:ty),*) => {$(impl Valeur for $t {
        fn ecrire(&self, b: &mut Banc) {
            b.octets(&self.to_le_bytes());
        }
    })*};
}
entiers!(i32, u32, u64);
// Le signe et la charge d'un NaN calculé ne sont fixés ni par C++ ni par Rust :
// les deux côtés écrivent alors le même NaN. Rien d'autre n'est ramené.
impl Valeur for f32 {
    fn ecrire(&self, b: &mut Banc) {
        let bits = if self.is_nan() {
            0x7fc0_0000
        } else {
            self.to_bits()
        };
        b.octets(&bits.to_le_bytes());
    }
}
impl Valeur for bool {
    fn ecrire(&self, b: &mut Banc) {
        b.octets(&[u8::from(*self)]);
    }
}
impl Valeur for V4 {
    fn ecrire(&self, b: &mut Banc) {
        self.0.iter().for_each(|x| x.ecrire(b));
    }
}
impl Valeur for Pt {
    fn ecrire(&self, b: &mut Banc) {
        [self.x, self.y, self.z].iter().for_each(|x| x.ecrire(b));
    }
}
impl Valeur for Pose {
    fn ecrire(&self, b: &mut Banc) {
        for v in [
            self.centre,
            self.taille,
            self.angles,
            self.teinte,
            self.matiere,
        ] {
            v.ecrire(b);
        }
        self.ouvertures.iter().flatten().for_each(|v| v.ecrire(b));
    }
}
impl Valeur for Vec<Sommet> {
    fn ecrire(&self, b: &mut Banc) {
        (self.len() as i32).ecrire(b);
        for s in self {
            s.p.ecrire(b);
            s.n.ecrire(b);
        }
    }
}
impl Valeur for Vec<ricochey::maillage::Sommet> {
    fn ecrire(&self, b: &mut Banc) {
        (self.len() as i32).ecrire(b);
        for s in self {
            s.p.iter().for_each(|x| x.ecrire(b));
            s.n.iter().for_each(|x| x.ecrire(b));
            s.t.iter().for_each(|x| x.ecrire(b));
        }
    }
}

struct Banc {
    graine: u64,
    valeurs: usize,
    sortie: BufWriter<StdoutLock<'static>>,
}
macro_rules! sortir {
    ($b:expr, $($x:expr),+ $(,)?) => {$( Valeur::ecrire(&$x, $b); )+};
}
impl Banc {
    fn octets(&mut self, x: &[u8]) {
        self.valeurs += 1;
        self.sortie.write_all(x).expect("écriture du flux");
    }
    fn fin(&self, nom: &str) {
        eprintln!("{nom:<10} {} valeurs", self.valeurs);
    }
    /// SplitMix64.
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
    fn pile(&mut self) -> bool {
        self.entier(2) != 0
    }
    fn reel(&mut self, a: f32, b: f32) -> f32 {
        a + (b - a) * ((self.tirer() >> 40) as f32 / 16777216.)
    }
    fn large(&mut self, a: f32, b: f32) -> f32 {
        match self.entier(32) {
            0 => f32::from_bits(self.tirer() as u32),
            1 => [0., -0., 1., -1., f32::MAX, -f32::MAX, 1e-7, 180.][self.entier(8) as usize],
            _ => self.reel(a, b),
        }
    }
    fn quatre(&mut self, a: f32, b: f32) -> V4 {
        V4([(); 4].map(|()| self.large(a, b)))
    }
    fn genre(&mut self) -> GenreBonus {
        GenreBonus::du_rang(self.entier(16))
    }
    fn trou(&mut self) -> Trou {
        let forme = [
            "round", "rect", "triangle", "Round", "losange", "circle", "ellipse",
        ][self.entier(7) as usize];
        let rotation = if self.pile() {
            0.
        } else {
            self.large(-200., 200.)
        };
        let (x, y) = (self.large(-300., 300.), self.large(-300., 300.));
        let (largeur, hauteur) = (self.large(20., 600.), self.large(20., 600.));
        Trou {
            forme: forme.into(),
            rotation,
            x,
            y,
            largeur,
            hauteur,
            ..Default::default()
        }
    }

    fn navette(&mut self) {
        sortir!(self, navette::LARGEUR, navette::HAUTEUR, navette::LONGUEUR);
        sortir!(
            self,
            navette::BUDGET_TRIANGLES as u32,
            navette::NOMBRE as i32
        );
        for m in navette::MATERIAUX {
            sortir!(self, V4(m.couleur), m.rugosite, m.metal, m.emission);
        }
        for lot in navette::maillage() {
            sortir!(self, lot);
        }
        self.fin("navette");
    }
    fn serres(&mut self, p: Plateforme, n: i32) {
        sortir!(
            self,
            serre::RETRAIT,
            serre::maillage(p, false),
            serre::maillage(p, true)
        );
        for i in 0..n {
            let [w, h, base, span, visible, loin] = self.section(i);
            let mut nombre = 0;
            serre::galerie([w, h], base, span, visible, loin, |d| {
                sortir!(self, d.element as i32, d.centre, d.taille, d.teinte);
                nombre += 1;
            });
            sortir!(self, nombre);
        }
        self.fin("serre");
    }
    fn section(&mut self, i: i32) -> [f32; 6] {
        let (w, h, base) = (
            self.reel(300., 700.),
            self.reel(200., 520.),
            self.reel(-4000., 120000.),
        );
        let span = if i % 9 != 0 {
            self.reel(900., 26000.)
        } else {
            self.reel(100., 900.)
        };
        let visible = base + self.reel(-1500., span + 400.);
        let loin = visible
            + if i % 3 != 0 {
                11998.
            } else {
                self.reel(0., 9000.)
            };
        [w, h, base, span, visible, loin]
    }
    fn themes(&mut self, rang: u64, g: u64) {
        sortir!(
            self,
            galerie::est_bassin(rang, g),
            galerie::est_atelier(rang, g),
            galerie::est_fantome(rang, g)
        );
    }
    fn galeries(&mut self, n: i32) {
        sortir!(self, galerie::RETRAIT);
        for i in 0..40 {
            for g in 0..20 {
                self.themes(i, g);
            }
        }
        for _ in 0..n {
            let rang = self.tirer() >> self.entier(64);
            let g = self.tirer() >> self.entier(64);
            self.themes(rang, g);
            let x = self.tirer() as u32;
            sortir!(self, galerie::hachage(x));
        }
        for i in 0..n {
            let magnetique = self.pile();
            let theme = match (i % 3 == 0, magnetique) {
                (true, _) => Theme::Arcade,
                (_, true) => Theme::Atelier,
                _ => Theme::Bassin,
            };
            let [w, h, base, span, proche, loin] = self.section(i);
            let graine = self.tirer() as u32;
            let mut nombre = 0;
            Cellule {
                theme,
                w,
                h,
                base,
                span,
                proche,
                loin,
                graine,
            }
            .garnir(|o| {
                sortir!(self, o.element as i32, o.centre, o.taille, o.nuance);
                nombre += 1;
            });
            sortir!(self, nombre);
        }
        sortir!(self, galerie::meduse());
        self.fin("galerie");
        sortir!(self, atelier::bobine(false), atelier::bobine(true));
        sortir!(self, atelier::masselotte(false), atelier::masselotte(true));
        for _ in 0..n {
            let (z, focale) = (self.large(1000., 9000.), self.large(200., 900.));
            let (ecran, h) = (self.large(300., 2200.), self.large(200., 520.));
            sortir!(self, atelier::simplifie(z, focale, ecran, h));
        }
        sortir!(self, arcade::vitrine());
        self.fin("ateliers");
    }
    fn vitrail(&mut self, n: i32) {
        use Famille::*;
        const FAMILLES: [Famille; 5] = [Aucune, Oeil, Pyramide, Piliers, Frequence];
        sortir!(self, vitrail::SURFACE);
        for f in FAMILLES {
            sortir!(self, vitrail::maillage(f));
        }
        for (genre, _) in GenreBonus::TOUS {
            sortir!(self, vitrail::vision(genre) as i32);
        }
        // Sans section, Partie rend une section vide : 14400 de long.
        let spans = [0, 1, 2].map(|i| 1000. + 2345.67 * i as f32);
        let mut recu = Collecte::default();
        let (mut tick, mut section) = (0i64, 0);
        for _ in 0..n {
            tick = if self.entier(12) != 0 {
                tick + i64::from(self.entier(5))
            } else {
                i64::from(self.entier(400) - 20)
            };
            if self.entier(6) == 0 {
                section += 1;
            }
            if self.entier(20) == 0 {
                section = self.entier(6);
            }
            let trajet = f64::from(self.reel(0., 3e5)) + f64::from(self.entier(1000)) / 1024.;
            let span = *spans.get(self.entier(4) as usize).unwrap_or(&14400.);
            let mut prises = vec![];
            for _ in 0..self.entier(4) {
                let prise = self.entier(5) == 0;
                let genre = self.genre();
                if prise {
                    prises.push(genre);
                }
            }
            recu.avancer(
                Instant {
                    tick,
                    section,
                    trajet,
                    span,
                },
                prises,
            );
            sortir!(self, recu.active, recu.tick, recu.tick_collecte, recu.index);
            sortir!(self, recu.base, recu.span, recu.genre as i32);
            let dose = if self.pile() { 1. } else { 0. };
            let son = if self.entier(3) != 0 {
                recu.genre
            } else {
                self.genre()
            };
            let confort = self.entier(4) == 0;
            sortir!(self, dose, recu.dose(son, dose, confort));
        }
        for _ in 0..n {
            let oeil = self.reel(0., 2000.);
            let base = self.entier(3) as f32 * 500.;
            let mut portes: Vec<Vec<Trou>> = vec![];
            for _ in 0..self.entier(4) + 1 {
                let trous = if self.entier(8) != 0 {
                    1
                } else {
                    self.entier(3)
                };
                portes.push((0..trous).map(|_| self.trou()).collect());
            }
            let mut objets = vec![];
            for _ in 0..self.entier(9) {
                let porte = self.entier(portes.len() as i32 + 1) - 1;
                let mut p = Pose::default();
                p.ouvertures[0][1].0[3] = if self.entier(4) != 0 {
                    1.
                } else {
                    self.reel(0., 1.)
                };
                p.centre.0[2] = if self.entier(6) != 0 {
                    oeil + self.reel(200., 1900.)
                } else {
                    self.large(0., 4000.)
                };
                p.taille.0[3] = if self.entier(5) != 0 {
                    base
                } else {
                    self.entier(3) as f32 * 500.
                };
                objets.push((p, porte));
            }
            let vus = objets.iter().map(|(p, porte)| (p, *porte));
            let Some(a) = vitrail::appui(vus, |i| portes.get(i).map(Vec::as_slice), oeil, base)
            else {
                sortir!(self, -1);
                continue;
            };
            let rang = portes
                .iter()
                .position(|t| t.first().is_some_and(|t| std::ptr::eq(t, a.trou)));
            sortir!(self, rang.map_or(-2, |i| i as i32), a.z);
            let famille = FAMILLES[self.entier(5) as usize];
            let dose = self.large(0., 1.);
            sortir!(self, vitrail::montage(a, famille, dose));
        }
        self.fin("vitrail");
    }
    fn pose(&mut self, n: i32) {
        for _ in 0..n {
            let section = self.entier(200);
            let distance = f64::from(self.reel(0., 3e5)) + f64::from(self.entier(1000)) / 1024.;
            let oeil = [
                self.reel(-300., 300.),
                self.reel(-300., 300.),
                self.reel(-900., 300000.),
            ];
            let (mut arbres, mut fougeres) = (0, 0);
            let objets = self.entier(30);
            for _ in 0..objets {
                // Rangs de ArbreSerre et FougereSerre parmi les 20 formes de
                // ce client.
                match self.entier(20) {
                    15 => arbres += 1,
                    16 => fougeres += 1,
                    _ => {}
                }
            }
            let ligne = serre::rapport(section, distance, oeil, objets as usize, arbres, fougeres);
            self.sortie
                .write_all(ligne.as_bytes())
                .expect("écriture du flux");
        }
        self.fin("pose");
    }
    fn cockpit(&mut self, n: i32) {
        sortir!(self, cockpit::SURFACE, cockpit::maillage());
        for _ in 0..n {
            let (projection, monde) = (self.quatre(0., 2000.), self.quatre(0., 700.));
            let vue = Camera {
                projection,
                monde,
                oeil: self.quatre(-400., 400.),
                ..Default::default()
            };
            let confort = self.pile();
            sortir!(self, cockpit::montage(&vue, confort));
        }
        self.fin("cockpit");
    }
    fn bonus(&mut self, windows: bool, controle: bool) {
        sortir!(self, bonus::Silhouette::TOUTES.len() as i32);
        for forme in bonus::Silhouette::TOUTES {
            sortir!(self, bonus::maillage(forme));
        }
        for (genre, _) in GenreBonus::TOUS {
            for capsule in [false, true] {
                for ancien in [false, true] {
                    let mut dessins = vec![
                        bonus::dessin_v37(genre, capsule, ancien),
                        bonus::dessin(genre, capsule, ancien, bonus::FACTEUR),
                    ];
                    if controle {
                        dessins.push(bonus::dessin(genre, capsule, ancien, bonus::FACTEUR_V43));
                    }
                    for d in dessins {
                        sortir!(self, d.forme as i32, d.taille[0], d.taille[1], d.taille[2]);
                    }
                }
            }
        }
        sortir!(self, cube());
        if windows {
            sortir!(self, bonus::pilule(true), bonus::pilule(false));
        }
        self.fin("bonus");
    }
    fn relief(&mut self, p: Plateforme, n: i32) {
        let r = relief::Reglage::de(p);
        let (nt, nz) = r.grille;
        sortir!(
            self,
            i32::from(nt),
            i32::from(nz),
            r.profondeur_max,
            relief::VITESSE,
            r.train
        );
        let (pt, pz) = relief::PEAU;
        sortir!(
            self,
            relief::maillage(nt, nz),
            relief::maillage(pt, pz),
            relief::maillage(16, 144)
        );
        for _ in 0..40 {
            let (nt, nz) = (self.entier(12) as u16, self.entier(30) as u16);
            sortir!(self, relief::maillage(nt, nz));
        }
        for i in 0..n {
            let a = self.large(-0.2, 1.2);
            sortir!(
                self,
                relief::rayon(a),
                relief::portee(a),
                relief::doux(a),
                relief::pente(a)
            );
            let age = self.large(-0.05, 1.05);
            let distance = if i % 3 != 0 {
                relief::rayon(age) - self.reel(-20., 400.)
            } else {
                self.large(0., 2300.)
            };
            let (bord, joint) = (self.large(-5., 90.), self.large(-5., 120.));
            let q = relief::profil(p, distance, age, bord, joint);
            sortir!(
                self,
                q.profondeur,
                q.radiale,
                q.transversale,
                q.longitudinale
            );
        }
        for _ in 0..n {
            let demi = [self.reel(300., 700.), self.reel(200., 520.)];
            let cote = if self.pile() { -1. } else { 1. };
            let jeu = if self.entier(5) != 0 {
                self.reel(-5., 5.)
            } else {
                self.large(-400., 400.)
            };
            let axe = self.reel(-300., 300.);
            let long = if self.entier(6) != 0 {
                self.reel(200., 9000.)
            } else {
                self.large(0., 400.)
            };
            let mince = if self.entier(6) != 0 {
                4.
            } else {
                self.large(1., 8.)
            };
            let (travers, z) = (self.reel(20., 1400.), self.reel(-500., 9000.));
            let (c, t) = if self.pile() {
                (
                    [cote * demi[0] + jeu, axe, z, 0.],
                    [mince, travers, long, 0.],
                )
            } else {
                (
                    [axe, cote * demi[1] + jeu, z, 0.],
                    [travers, mince, long, 0.],
                )
            };
            let onde = V4([
                self.large(-700., 700.),
                self.large(-520., 520.),
                self.large(-500., 9000.),
                self.large(-0.05, 1.05),
            ]);
            let (c, t, demi) = (V4(c), V4(t), V4([demi[0], demi[1], 0., 0.]));
            sortir!(self, relief::face(c, t, demi, onde));
            for g in [-2, -1, 1, 2] {
                let q = relief::zone(c, t, g, onde);
                sortir!(self, q.debut, q.fin);
            }
        }
        self.fin("relief");
    }
    fn reliefporte(&mut self, n: i32) {
        for _ in 0..n {
            let (w, h, ep) = (
                self.reel(300., 700.),
                self.reel(200., 520.),
                self.reel(40., 700.),
            );
            let trous: Vec<Trou> = (0..self.entier(5)).map(|_| self.trou()).collect();
            let portes: Vec<ricochey::portes::Trou> = trous.iter().map(|h| h.percage()).collect();
            let source = ricochey::maillage::maillage(w, h, ep, &portes);
            sortir!(self, source);
            sortir!(self, relief_porte::densifier(&source));
        }
        for ep in [10., 40., 220., 700., 900.] {
            sortir!(
                self,
                relief_porte::densifier(&ricochey::maillage::maillage(462., 260., ep, &[]))
            );
            let grand = Trou {
                forme: "round".into(),
                x: 0.,
                y: 0.,
                largeur: 900.,
                hauteur: 520.,
                ..Default::default()
            };
            let portes = [ricochey::portes::Trou::from(&grand)];
            sortir!(
                self,
                relief_porte::densifier(&ricochey::maillage::maillage(462., 260., ep, &portes))
            );
        }
        self.fin("reliefporte");
    }
    fn reliefsolide(&mut self, n: i32) {
        let nrm = V4([0., 0., -1., 0.]);
        let face = [
            Sommet {
                p: V4([-0.5, -0.5, -0.5, 0.]),
                n: nrm,
            },
            Sommet {
                p: V4([-0.5, 0.5, -0.5, 0.]),
                n: nrm,
            },
            Sommet {
                p: V4([0.5, 0.5, -0.5, 0.]),
                n: nrm,
            },
        ];
        sortir!(self, relief_solide::densifier(&face));
        for _ in 0..n {
            let tri: Vec<Sommet> = (0..3)
                .map(|_| Sommet {
                    p: V4([
                        self.large(-2., 2.),
                        self.large(-2., 2.),
                        self.large(-2., 2.),
                        0.,
                    ]),
                    n: nrm,
                })
                .collect();
            sortir!(self, relief_solide::densifier(&tri));
            let centre = V4([
                self.large(-1000., 1000.),
                self.large(-1000., 1000.),
                self.large(-1000., 10000.),
                0.,
            ]);
            let taille = V4([
                self.large(1., 900.),
                self.large(1., 900.),
                self.large(1., 9000.),
                0.,
            ]);
            let onde = V4([
                self.large(-1000., 1000.),
                self.large(-1000., 1000.),
                self.large(-1000., 10000.),
                self.large(-0.1, 1.1),
            ]);
            sortir!(
                self,
                relief_solide::atteint(centre, taille, onde),
                relief_solide::dalle(self.large(-1000., 10000.), self.large(0., 900.), onde)
            );
        }
        for age in [0., 0.001, 1.001, 2.] {
            let onde = V4([0., 0., 0., age]);
            sortir!(
                self,
                relief_solide::atteint(V4([0., 0., 0., 0.]), V4([1., 1., 1., 0.]), onde),
                relief_solide::dalle(0., 1., onde)
            );
        }
        self.fin("reliefs");
    }
    fn transe(&mut self, n: i32) {
        sortir!(self, transe::maillage(false), transe::maillage(true));
        for _ in 0..n {
            let trous = if self.entier(12) != 0 {
                1
            } else {
                self.entier(3)
            };
            let trous: Vec<Trou> = (0..trous).map(|_| self.trou()).collect();
            let oeil = self.reel(-500., 5000.);
            let z = if self.entier(8) != 0 {
                oeil + self.reel(200., 4900.)
            } else {
                self.large(0., 9000.)
            };
            let objet = Pose {
                centre: V4([0., 0., z, 0.]),
                teinte: V4([0., 0., 0., self.large(0., 1.)]),
                ..Default::default()
            };
            let vue = Camera {
                oeil: V4([0., 0., oeil, 0.]),
                ..Default::default()
            };
            let dose = self.large(0., 1.);
            sortir!(self, transe::montage(&objet, &trous, &vue, dose));
        }
        self.fin("transe");
    }
    fn prisme(&mut self, n: i32) {
        sortir!(
            self,
            i32::from(prisme::PROFONDEUR),
            prisme::LIMITE,
            prisme::maillage()
        );
        for _ in 0..n {
            let monde = self.quatre(200., 700.);
            let oeil = self.reel(-500., 5000.);
            let vue = Camera {
                monde,
                oeil: V4([0., 0., oeil, 0.]),
                ..Default::default()
            };
            let z = if self.entier(8) != 0 {
                oeil + self.reel(200., 3900.)
            } else {
                self.large(0., 9000.)
            };
            let cote = match self.entier(12) {
                0 => self.large(-1., 1.),
                _ if self.pile() => 1.,
                _ => -1.,
            };
            let (h, dose) = (self.large(-1., 1.), self.large(0., 1.));
            sortir!(self, prisme::montage(z, cote, h, &vue, dose));
        }
        self.fin("prisme");
    }

    /// Un seuil, ou une de ses deux valeurs voisines.
    fn pres(&mut self, x: f32) -> f32 {
        match self.entier(4) {
            0 => x.next_up(),
            1 => x.next_down(),
            _ => x,
        }
    }
    fn parmi(&mut self, l: &[f32]) -> f32 {
        l[self.entier(l.len() as i32) as usize]
    }
    fn longueur_definie(&mut self) -> f32 {
        let x = self.large(-9000., 60000.);
        if x.abs() < 8e11 { x } else { 14400. }
    }
    fn section_large(&mut self) -> [f32; 6] {
        [
            self.large(300., 700.),
            self.large(200., 520.),
            self.large(-4000., 9000.),
            self.longueur_definie(),
            self.large(-5000., 9000.),
            self.large(0., 20000.),
        ]
    }
    fn debut(&mut self) -> [f32; 3] {
        [
            self.reel(300., 700.),
            self.reel(200., 520.),
            (self.entier(80) * 250 - 4000) as f32,
        ]
    }
    /// Seuils de chaque condition, à la valeur exacte et à ses voisines.
    fn limites_serre(&mut self, n: i32) {
        for _ in 0..n {
            let [w, h, base] = self.debut();
            let quotient = self.parmi(&[0., -3., 1., 5., 6., 11., 26., 27., 28., 60.]);
            let span = self.pres(380. * quotient);
            let mut tout = vec![];
            serre::galerie([w, h], base, span, base - 2000., 1e9, |d| tout.push(d));
            let d = tout[self.entier(tout.len() as i32) as usize];
            let (z, demi) = (d.centre.z, d.taille.z * 0.5);
            let (visible, loin) = match self.entier(4) {
                1 => {
                    let loin = self.pres(z - demi);
                    (loin - 5000., loin)
                }
                k => {
                    let v = self.pres([z + demi, 0., z - 5700., z - 2650.][k as usize]);
                    (v, v + 11998.)
                }
            };
            let mut nombre = 0;
            let mut ajouter = |b: &mut Self, d: serre::Decoration| {
                sortir!(b, d.element as i32, d.centre, d.taille, d.teinte);
                nombre += 1;
            };
            serre::galerie([w, h], base, span, visible, loin, |d| ajouter(self, d));
            let [w, h, base, span, visible, loin] = self.section_large();
            serre::galerie([w, h], base, span, visible, loin, |d| ajouter(self, d));
            sortir!(self, nombre);
        }
        self.fin("limites 1");
    }
    fn limites_mac(&mut self, n: i32) {
        for _ in 0..n / 8 {
            let (theme, pas, recul) = [
                (Theme::Bassin, 1050., 5850.),
                (Theme::Atelier, 1600., 4700.),
                (Theme::Arcade, 1760., 4470.),
            ][self.entier(3) as usize];
            let [w, h, base] = self.debut();
            let quotient = self.parmi(&[0., -2., 1., 3., 4., 5., 6., 8., 9., 12., 13.]);
            let span = self.pres(pas * quotient);
            let mut c = Cellule {
                theme,
                w,
                h,
                base,
                span,
                proche: base - 1000.,
                loin: 1e9,
                graine: self.tirer() as u32,
            };
            let mut tout = vec![];
            c.garnir(|o| tout.push(o));
            let d = tout[self.entier(tout.len() as i32) as usize];
            let (z, demi) = (d.centre.z, d.taille.z * 0.5);
            (c.proche, c.loin) = match self.entier(4) {
                1 => {
                    let loin = self.pres(z - demi);
                    (loin - 5000., loin)
                }
                k => {
                    let seuils = [z + demi, 0., z - 240. - recul, z - 240. - 3600.];
                    let v = self.pres(seuils[k as usize]);
                    (v, v + 11998.)
                }
            };
            let mut nombre = 0;
            let mut ajouter = |b: &mut Self, o: galerie::Objet| {
                sortir!(b, o.element as i32, o.centre, o.taille, o.nuance);
                nombre += 1;
            };
            c.garnir(|o| ajouter(self, o));
            [c.w, c.h, c.base, c.span, c.proche, c.loin] = self.section_large();
            c.garnir(|o| ajouter(self, o));
            sortir!(self, nombre);
        }
        for _ in 0..n {
            let (focale, ecran) = (self.reel(200., 900.), self.reel(300., 2200.));
            let h = self.reel(200., 520.);
            let z = if self.pile() {
                2200.
            } else {
                (3.4 * focale * ecran) / (2. * h * 0.72)
            };
            let z = self.pres(z);
            sortir!(self, atelier::simplifie(z, focale, ecran, h));
        }
        for _ in 0..n {
            let oeil = self.entier(2000) as f32;
            let base = oeil + self.parmi(&[0., 260., 300., 1750.]);
            let portes = [(); 3].map(|()| {
                let forme = if self.entier(5) != 0 { "round" } else { "rect" };
                [Trou {
                    forme: forme.into(),
                    ..Default::default()
                }]
            });
            let mut objets = vec![];
            for _ in 0..self.entier(5) {
                let porte = self.entier(4) - 1;
                let mut p = Pose::default();
                p.ouvertures[0][1].0[3] = self.pres(0.5);
                let ecart = self.parmi(&[260., 300., 1000., 1750.]);
                p.centre.0[2] = self.pres(oeil + ecart);
                p.taille.0[3] = if self.entier(9) != 0 {
                    base
                } else {
                    self.pres(base)
                };
                objets.push((p, porte));
            }
            let vus = objets.iter().map(|(p, porte)| (p, *porte));
            match vitrail::appui(vus, |i| portes.get(i).map(|t| &t[..]), oeil, base) {
                None => {
                    sortir!(self, -1);
                }
                Some(a) => {
                    let rang = portes.iter().position(|t| std::ptr::eq(&t[0], a.trou));
                    sortir!(self, rang.map_or(-2, |i| i as i32), a.z);
                }
            }
        }
        self.fin("limites 2");
    }
    fn limites(&mut self, plateforme: Plateforme, n: i32) {
        self.limites_serre(n / 8);
        if plateforme == Plateforme::Mac {
            self.limites_mac(n);
        }
        for _ in 0..n {
            let x = self.parmi(&[0., 1., 690., 1100.]);
            let large = self.pres(x);
            let haut = if self.pile() { x } else { self.pres(1.) };
            let vue = Camera {
                projection: V4([large, haut, self.pres(1.), 0.]),
                monde: self.quatre(0., 700.),
                oeil: self.quatre(-400., 400.),
                ..Default::default()
            };
            let confort = self.pile();
            sortir!(self, cockpit::montage(&vue, confort));
        }
        self.limites_relief(plateforme, n * 5);
        for _ in 0..n {
            let mut h = self.trou();
            if self.pile() {
                h.rotation = self.parmi(&[0., 90., 180., 45.]);
            }
            let cotes = [64., 80., 300.];
            let x = self.parmi(&cotes);
            h.largeur = self.pres(x);
            let x = self.parmi(&cotes);
            h.hauteur = self.pres(x);
            let oeil = self.entier(5000) as f32;
            let x = oeil + self.parmi(&[290., 435., 3650., 4700.]);
            let objet = Pose {
                centre: V4([0., 0., self.pres(x), 0.]),
                teinte: V4([0., 0., 0., 1.]),
                ..Default::default()
            };
            let mut vue = Camera {
                oeil: V4([0., 0., oeil, 0.]),
                ..Default::default()
            };
            let x = self.parmi(&[0.001, 1.]);
            let dose = self.pres(x);
            sortir!(self, transe::montage(&objet, &[h], &vue, dose));
            vue.monde = self.quatre(200., 700.);
            let x = oeil + self.parmi(&[300., 680., 2700., 3650.]);
            let z = self.pres(x);
            let x = self.parmi(&[0., 1., -1.]);
            let cote = self.pres(x);
            sortir!(self, prisme::montage(z, cote, 0.5, &vue, 1.));
        }
        self.fin("limites");
    }
    fn limites_relief(&mut self, p: Plateforme, n: i32) {
        sortir!(self, relief::maillage(300, 2), relief::maillage(1, 700));
        let train = relief::Reglage::de(p).train;
        let retards = [
            0., train, 6., 56., 58., 88., 106., 132., 184., 236., 258., 295., 312., 366.,
        ];
        for _ in 0..n {
            let x = self.parmi(&[0., 0.001, 0.035, 0.038, 0.3, 0.62, 0.67, 1.]);
            let age = self.pres(x);
            let x = self.parmi(&retards);
            let distance = relief::rayon(age) - self.pres(x);
            let x = self.parmi(&[0., 23., 46.]);
            let bord = self.pres(x);
            let x = self.parmi(&[0., 26., 52.]);
            let joint = self.pres(x);
            let q = relief::profil(p, distance, age, bord, joint);
            sortir!(self, relief::rayon(age), relief::portee(age));
            sortir!(self, relief::doux(age), relief::pente(age));
            sortir!(self, q.profondeur, q.radiale);
            sortir!(self, q.transversale, q.longitudinale);
        }
        for _ in 0..n {
            let demi = (300 + self.entier(400)) as f32;
            let haut = (200 + self.entier(300)) as f32;
            let cote = if self.pile() { -1. } else { 1. };
            let x = demi + self.parmi(&[-4., 0., 4.]);
            let pose = self.pres(x);
            let x = self.parmi(&[4., 5.]);
            let mince = self.pres(x);
            let x = self.parmi(&[180., 181., 2000.]);
            let long = self.pres(x);
            let vertical = self.pile();
            let plan = |a, b, z, w| V4(if vertical { [a, b, z, w] } else { [b, a, z, w] });
            let d = plan(demi, haut, 0., 0.);
            let c = plan(cote * pose, 0., 1000., 0.);
            let t = plan(mince, 400., long, 0.);
            // Âge au-delà de 1 : portée de 2082 tout rond, tangente à la paroi.
            let loin = cote * pose - cote * 0.5 * mince - self.parmi(&[0., 2082., -2082.]);
            let large = self.parmi(&[0., 200., 2282.]);
            let z = self.parmi(&[1000., 900., 910., 3172.]);
            let x = self.parmi(&[0., 1., 1.5]);
            let onde = plan(loin, large, z, self.pres(x));
            sortir!(self, relief::face(c, t, d, onde));
            for g in [-2, -1, 1, 2] {
                let q = relief::zone(c, t, g, onde);
                sortir!(self, q.debut, q.fin);
            }
        }
    }
}

fn main() {
    let mut args = std::env::args().skip(1);
    let hote = args.next().unwrap_or_default();
    let graine = args.next().map_or(54, |g| g.parse().expect("graine"));
    let (p, controle) = match hote.as_str() {
        "mac" => (Plateforme::Mac, true),
        "win" => (Plateforme::Windows, false),
        "winqa" => (Plateforme::Windows, true),
        _ => panic!("hôte attendu : mac, win ou winqa"),
    };
    let windows = p == Plateforme::Windows;
    let sortie = BufWriter::with_capacity(1 << 20, std::io::stdout().lock());
    let mut b = Banc {
        graine,
        valeurs: 0,
        sortie,
    };
    let n = 20000;
    b.navette();
    b.serres(p, n / 4);
    if windows {
        sortir!(&mut b, serre::FENETRE_POSE[0], serre::FENETRE_POSE[1]);
        if controle {
            b.pose(n / 4);
        }
    } else {
        b.galeries(n / 4);
        b.vitrail(n);
    }
    b.cockpit(n);
    b.bonus(windows, controle);
    b.relief(p, n * 10);
    b.reliefporte(n / 20);
    b.reliefsolide(n / 20);
    b.transe(n);
    b.prisme(n);
    b.limites(p, n);
    b.sortie.flush().expect("écriture du flux");
}

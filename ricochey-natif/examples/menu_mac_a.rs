//! Menus et tableau de bord Mac de l'état A, côté Rust de
//! `controles/menu-mac-a.mm` : même tirage, mêmes appels et même flux
//! binaire. Lancer `controles/comparer-fin-rico-client-mac.sh`.
#[cfg(not(target_os = "macos"))]
fn main() {}
#[cfg(target_os = "macos")]
fn main() {
    banc::main()
}

#[cfg(target_os = "macos")]
mod banc {
    use objc2::Message;
    use objc2::rc::Retained;
    use objc2::runtime::ProtocolObject;
    use objc2_metal::{MTLCreateSystemDefaultDevice, MTLDevice, MTLTexture};
    use ricochey::consigne::{self, Rappel};
    use ricochey::infini::Plateforme;
    use ricochey::modes::{Edition, Mode};
    use ricochey::partie::{Partie, repos};
    use ricochey::reprise::Reprise;
    use ricochey::route_voyage::EtatV3;
    use ricochey::simulation::{Commandes, Evenement};
    use ricochey::types::Couleur;
    use ricochey::{boss, cloison};
    use ricochey_natif::menu_mac::toile::{Texture, corps_police, melange, srgb};
    use ricochey_natif::menu_mac::{
        Action, Ecran, Etat, Horloge, Menu, Toile, Vol, focale_affichee, titre_voyage, verre,
    };
    use std::fs::File;
    use std::io::{BufWriter, Write};

    const ECRANS: [Ecran; 8] = [
        Ecran::Titre,
        Ecran::Carte,
        Ecran::Options,
        Ecran::Aide,
        Ecran::Jeu,
        Ecran::Pause,
        Ecran::Fin,
        Ecran::Victoire,
    ];
    const NATURES: [EtatV3; 4] = [
        EtatV3::Absent,
        EtatV3::Actif,
        EtatV3::Termine,
        EtatV3::Invalide,
    ];
    const TAILLES: [[f64; 2]; 12] = [
        [1280., 720.],
        [440., 956.],
        [800., 600.],
        [440., 680.],
        [956., 440.],
        [1512., 982.],
        [720., 440.],
        [400., 330.],
        [320., 410.],
        [1001.5, 667.25],
        [1920., 1080.],
        [672., 1210.],
    ];
    const TAILLES_VOL: [[f64; 2]; 8] = [
        [956., 440.],
        [440., 956.],
        [1001.5, 667.25],
        [440., 680.],
        [1280., 720.],
        [720., 440.],
        [800., 600.],
        [400., 330.],
    ];

    trait Valeur {
        fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()>;
    }
    macro_rules! entiers {
        ($($t:ty),*) => {$(impl Valeur for $t {
            fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
                f.write_all(&self.to_le_bytes())
            }
        })*};
    }
    entiers!(i32, u32, i64);
    // Le signe et la charge d'un NaN calculé ne sont fixés ni par C++ ni par Rust.
    macro_rules! reels {
        ($($t:ident),*) => {$(impl Valeur for $t {
            fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
                let bits = if self.is_nan() { $t::NAN.to_bits() } else { self.to_bits() };
                f.write_all(&bits.to_le_bytes())
            }
        })*};
    }
    reels!(f32, f64);
    impl Valeur for bool {
        fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
            f.write_all(&[u8::from(*self)])
        }
    }
    impl Valeur for &str {
        fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
            (self.len() as i32).ecrire(f)?;
            f.write_all(self.as_bytes())
        }
    }
    macro_rules! sortir {
        ($b:expr, $($x:expr),+ $(,)?) => {$( let valeur = $x; $b.s(&valeur); )+};
    }

    struct Banc {
        flux: BufWriter<File>,
        valeurs: usize,
        taille: usize,
        graine: u64,
        gpu: Retained<ProtocolObject<dyn MTLDevice>>,
        toile: Toile,
        numero: i32,
        images: Option<String>,
        /// Genre du prochain évènement posé.
        genre: i32,
    }
    impl Banc {
        fn octets(&mut self, o: &[u8]) {
            self.taille += o.len();
            self.flux.write_all(o).expect("flux");
        }
        fn s<T: Valeur>(&mut self, x: &T) {
            self.valeurs += 1;
            let mut tampon = Vec::new();
            x.ecrire(&mut tampon).expect("valeur");
            self.octets(&tampon);
        }
        // SplitMix64, identique dans le banc C++.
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
            a + (b - a) * ((self.tirer() >> 40) as f32 / 16_777_216.)
        }
        // Chaque vue s'annonce dans le journal avec sa place dans le flux.
        fn cas(&self, nom: &str) {
            println!("{} {} {}", self.numero, self.taille, nom);
        }

        fn releve(&mut self, m: &Menu) {
            sortir!(self, m.zones().len() as i32);
            for z in m.zones() {
                let r = z.rect;
                sortir!(
                    self,
                    r.origine.x,
                    r.origine.y,
                    r.taille.largeur,
                    r.taille.hauteur
                );
                sortir!(self, z.clic.action as i32, z.clic.valeur);
            }
            let r = m.releve();
            sortir!(
                self,
                r.ecran_zones as i32,
                r.focus,
                r.appui.origine.x,
                r.appui.origine.y,
                r.appui.taille.largeur,
                r.appui.taille.hauteur,
                r.rappel.section,
                r.rappel.code
            );
            sortir!(self, r.rappel.vu, r.rappel.debut);
            sortir!(self, r.dernier_stage, r.dernier_score, r.dernier_combo);
            sortir!(self, r.impact, r.danger, r.victoire);
            sortir!(self, r.horloge, r.debut_stage, r.debut_score, r.debut_combo);
            sortir!(self, r.debut_parfait, r.score);
        }
        fn clic(&mut self, m: &Menu, x: f64, y: f64) {
            let c = m.clic(x, y);
            sortir!(self, c.action as i32, c.valeur);
        }
        // Grille complète, puis les coins et l'intérieur de chaque zone.
        fn clics(&mut self, m: &Menu, largeur: f64, hauteur: f64) {
            let g = 24;
            for j in 0..=g {
                for i in 0..=g {
                    let (x, y) = (
                        largeur * f64::from(i) / f64::from(g),
                        hauteur * f64::from(j) / f64::from(g),
                    );
                    self.clic(m, x, y);
                }
            }
            for z in m.zones() {
                let (o, t) = (z.rect.origine, z.rect.taille);
                for d in [-0.25, 0., 0.25] {
                    self.clic(m, o.x + d, o.y + d);
                    self.clic(m, o.x + t.largeur + d, o.y + t.hauteur + d);
                    self.clic(m, o.x + t.largeur * 0.37 + d, o.y + t.hauteur * 0.5);
                }
            }
        }
        // Appuis sur chaque zone : le rectangle retenu reste celui de la
        // dernière zone, puis relâché, puis la première zone de nouveau.
        fn appuis(&mut self, m: &mut Menu) {
            for z in m.zones().to_vec() {
                let c = m.presser(
                    z.rect.origine.x + z.rect.taille.largeur * 0.5,
                    z.rect.origine.y + z.rect.taille.hauteur * 0.5,
                );
                let a = m.releve().appui;
                sortir!(
                    self,
                    c.action as i32,
                    c.valeur,
                    a.origine.x,
                    a.origine.y,
                    a.taille.largeur,
                    a.taille.hauteur
                );
            }
            m.relacher();
            let a = m.releve().appui;
            sortir!(
                self,
                Action::Aucune as i32,
                0,
                a.origine.x,
                a.origine.y,
                a.taille.largeur,
                a.taille.hauteur
            );
            if let Some(z) = m.zones().first().copied() {
                let c = m.presser(
                    z.rect.origine.x + z.rect.taille.largeur * 0.5,
                    z.rect.origine.y + z.rect.taille.hauteur * 0.5,
                );
                let a = m.releve().appui;
                sortir!(
                    self,
                    c.action as i32,
                    c.valeur,
                    a.origine.x,
                    a.origine.y,
                    a.taille.largeur,
                    a.taille.hauteur
                );
            }
        }
        // Une image de l'hôte : même toile, même arrondi de la taille que Mac.mm.
        fn vue(
            &mut self,
            m: &mut Menu,
            [largeur, hauteur]: [f64; 2],
            e: &Etat,
            p: &Partie,
            grille: bool,
        ) {
            let cote = |x: f64| if 1. < x.round() { x.round() as i32 } else { 1 };
            let (w, h) = (cote(largeur), cote(hauteur));
            self.toile
                .ouvrir(&self.gpu, w, h, 1., false)
                .expect("toile");
            m.dessiner(
                self.toile.contexte().expect("contexte"),
                largeur,
                hauteur,
                e,
                p,
            );
            sortir!(
                self,
                self.numero,
                self.toile.tour(),
                self.toile.allocations()
            );
            self.releve(m);
            let pixels = self.toile.octets()[..w as usize * h as usize * 4].to_vec();
            self.octets(&pixels);
            if grille {
                self.clics(m, largeur, hauteur);
                self.appuis(m);
            }
            if let Some(dossier) = &self.images {
                let chemin = format!("{dossier}/{}-{w}x{h}.bgra", self.numero);
                std::fs::write(chemin, &pixels).ok();
            }
            self.numero += 1;
        }

        fn etat_au_hasard(&mut self, ecran: Ecran) -> Etat {
            let mut e = Etat {
                ecran,
                ..Etat::default()
            };
            e.bareme_score = 1 + self.entier(2);
            e.mode = self.entier(7) - 1;
            e.vol = if self.sur(2) {
                Vol::Infini
            } else {
                Vol::Voyage
            };
            for i in 0..5 {
                e.records[i] = if self.sur(3) {
                    0
                } else {
                    self.entier(2_000_000)
                };
            }
            for i in 0..3 {
                e.termines[i] = self.entier(56) - 3;
            }
            e.difficulte = self.entier(5) - 1;
            e.effets = self.entier(141) - 20;
            e.musique = self.entier(141) - 20;
            e.langue = self.entier(5) - 1;
            e.sensibilite = self.entier(260) - 10;
            e.son_actif = self.sur(2);
            e.musique_active = self.sur(2);
            e.confort = self.sur(4);
            e.palette = self.sur(3);
            e.plein_ecran = self.sur(2);
            e.grand_hud = self.sur(3);
            e.nouveau_record = self.sur(3);
            e.infini = !self.sur(4);
            e.avance = self.sur(2);
            e.boost = self.sur(3);
            e.croisiere_rapide = self.sur(2);
            e.reduire_transparence = self.sur(5);
            e.aide_en_pause = self.sur(4);
            e.reprise_voyage = if self.sur(2) { -1 } else { self.entier(160) };
            e.voyage_non_sauve = self.sur(4);
            e.route_voyage_v3 = self.sur(2);
            e.nature_voyage_v3 = NATURES[self.entier(4) as usize];
            e.sas_voyage_v3 = if self.sur(3) { -1 } else { self.entier(160) };
            e.proposer_voyage_v3 = self.sur(4);
            e.reprise_voyage_v3 = if self.sur(2) { -1 } else { self.entier(160) };
            e
        }
        fn tabulations(&mut self, m: &mut Menu, ecran: Ecran, vol: Vol, n: i32) {
            for _ in 0..n {
                let d = if self.sur(4) {
                    -1
                } else if self.sur(12) {
                    0
                } else {
                    1
                };
                let courant = if self.sur(15) {
                    ECRANS[self.entier(8) as usize]
                } else {
                    ecran
                };
                let fait = m.tabuler(courant, d, vol);
                sortir!(self, fait, m.releve().focus);
                let c = m.confirmer_focus(courant);
                sortir!(self, c.action as i32, c.valeur);
                if self.sur(25) {
                    m.effacer_focus();
                }
            }
        }

        // --- Fonctions sans dessin ----------------------------------------
        fn outils(&mut self, n: i32) {
            for m in 0..128 {
                for c in [0, 1, 5, 6, 7] {
                    for v in [0, 1] {
                        for r in [0, 2, 6] {
                            let e = consigne::Etat {
                                bille_collee: m & 1 != 0,
                                premier_sas: m & 2 != 0,
                                sas_initial_ouvert: m & 4 != 0,
                                boss: m & 8 != 0,
                                sas_boss_passable: m & 16 != 0,
                                cibles: c,
                                volees: v,
                                requis: r,
                                cloison_briques: m & 32 != 0,
                                breche: m & 64 != 0,
                            };
                            sortir!(self, consigne::lire(e) as i32);
                        }
                    }
                }
            }
            let mut rappel = Rappel::default();
            let mut tick = 0i64;
            for _ in 0..4000 * n {
                if self.sur(40) {
                    tick -= i64::from(self.entier(300));
                } else {
                    tick += i64::from(self.entier(9));
                }
                let section = self.entier(3);
                let code = if self.sur(5) { 0 } else { self.entier(4) };
                let confort = self.sur(4);
                sortir!(self, rappel.lire(section, code, tick, confort));
                sortir!(self, rappel.section, rappel.code, rappel.vu, rappel.debut);
            }
            for t in [-1_000_000, 1_000_000, 0, 530, 531] {
                sortir!(self, rappel.lire(7, 1, t, false));
            }
            let bords = [
                0.,
                -0.,
                0.55,
                -0.55,
                0.550_000_000_000_000_1,
                1.,
                -1.,
                f64::NAN,
                f64::INFINITY,
                f64::NEG_INFINITY,
            ];
            for x in bords {
                for y in bords {
                    sortir!(self, Etat::direction_vol(x, y));
                }
            }
            for _ in 0..2000 * n {
                let x = f64::from(self.reel(-1.2, 1.2));
                let y = f64::from(self.reel(-1.2, 1.2));
                sortir!(self, Etat::direction_vol(x, y));
            }
            for vol in [Vol::Voyage, Vol::Infini] {
                for infini in [false, true] {
                    for v3 in [false, true] {
                        for nature in NATURES {
                            for reprise in [-1, 0, 7] {
                                for mode in -1..=5 {
                                    let e = Etat {
                                        vol,
                                        infini,
                                        route_voyage_v3: v3,
                                        nature_voyage_v3: nature,
                                        reprise_voyage: reprise,
                                        mode,
                                        ..Etat::default()
                                    };
                                    let porte = e.porte_voyage();
                                    sortir!(self, porte.principale as i32, porte.secondaire as i32);
                                    // Le client Mac de C1 est une version d'atelier.
                                    sortir!(
                                        self,
                                        porte.capsules as i32,
                                        e.disponible(Edition::Atelier)
                                    );
                                    let c = e.confirmer_vol();
                                    sortir!(self, c.action as i32, c.valeur);
                                    for d in [-1, 0, 1] {
                                        let mut f = e;
                                        f.orienter_vol(d);
                                        sortir!(self, f.vol as i32);
                                    }
                                }
                            }
                        }
                    }
                }
            }
            for p in [false, true] {
                let c = verre::dialogue(p);
                sortir!(self, c.x, c.y, c.w, c.h, c.rayon);
            }
            for m in 0..8 {
                sortir!(self, verre::diffusion(m & 1 != 0, m & 2 != 0, m & 4 != 0));
            }
            for _ in 0..3000 * n {
                let base = self.reel(200., 1400.);
                let aspect = f64::from(if self.sur(8) {
                    self.reel(1., 2.)
                } else {
                    self.reel(0.2, 1.)
                });
                let demi_largeur = if self.sur(20) {
                    0.
                } else {
                    f64::from(self.reel(100., 600.))
                };
                let demi_hauteur = if self.sur(20) {
                    -1.
                } else {
                    f64::from(self.reel(100., 400.))
                };
                let x = f64::from(self.reel(-300., 300.));
                let y = f64::from(self.reel(-200., 200.));
                let z = f64::from(if self.sur(10) {
                    self.reel(0., 3.)
                } else {
                    self.reel(3., 2000.)
                });
                let f = focale_affichee(base, aspect, [demi_largeur, demi_hauteur], [x, y], z);
                sortir!(self, f);
            }
            let f = focale_affichee(700., f64::NAN, [462., 260.], [0., 0.], 900.);
            sortir!(self, f);
            // Courbe sRGB et mélange des couleurs : un écart plus fin qu'un pixel s'y voit.
            let bords = [
                0.,
                -0.,
                0.003_130_8,
                0.003_130_81,
                0.003_130_7,
                1.,
                1.5,
                -0.2,
                f32::NAN,
                0.5,
            ];
            for c in bords {
                sortir!(self, srgb(c));
            }
            for _ in 0..3000 * n {
                let c = if self.sur(4) {
                    self.reel(0., 0.006)
                } else {
                    self.reel(-0.1, 1.1)
                };
                sortir!(self, srgb(c));
            }
            for _ in 0..1000 * n {
                let mut v = [0f32; 9];
                for x in &mut v {
                    *x = self.reel(0., 1.);
                }
                if self.sur(5) {
                    v[8] = self.entier(3) as f32 * 0.5;
                }
                if self.sur(6) {
                    v[4] = v[0];
                }
                let c = melange(
                    Couleur::new(v[0], v[1], v[2], v[3]),
                    Couleur::new(v[4], v[5], v[6], v[7]),
                    v[8],
                );
                sortir!(self, c.r, c.v, c.b, c.a);
            }
        }

        // --- Pages hors du vol --------------------------------------------
        fn titre(&mut self, n: i32) {
            let p = Partie::new(false, Plateforme::Mac);
            let mut m = Menu::default();
            for (k, cote) in (0..).zip(TAILLES) {
                if n < 2 && k >= 6 && k % 3 != 0 {
                    continue;
                }
                for langue in 0..3 {
                    for v in 0..22 {
                        let pas = if n >= 3 {
                            1
                        } else if n == 2 {
                            2
                        } else {
                            3
                        };
                        if (v + langue + k) % pas != 0 {
                            continue;
                        }
                        let mut e = Etat::default();
                        match v {
                            0 => {}
                            1 => e.vol = Vol::Infini,
                            2 => {
                                e.vol = Vol::Infini;
                                e.infini = false;
                            }
                            3 => e.reprise_voyage = 6,
                            4 => {
                                e.confort = true;
                                e.reprise_voyage = 159;
                            }
                            5 => {
                                e.reduire_transparence = true;
                                e.vol = Vol::Infini;
                            }
                            6 => e.voyage_non_sauve = true,
                            7 => e.proposer_voyage_v3 = true,
                            8 => {
                                e.proposer_voyage_v3 = true;
                                e.reprise_voyage_v3 = 30;
                                e.voyage_non_sauve = true;
                            }
                            9..=16 => {
                                e.route_voyage_v3 = true;
                                e.nature_voyage_v3 = NATURES[((v - 9) / 2) as usize];
                                e.reprise_voyage = if (v - 9) % 2 != 0 { 41 } else { -1 };
                                e.sas_voyage_v3 = 12;
                                if v >= 13 {
                                    e.vol = Vol::Infini;
                                }
                            }
                            _ => e = self.etat_au_hasard(Ecran::Titre),
                        }
                        if v < 17 {
                            e.langue = langue;
                        }
                        // Aussi une heure réelle : le souffle des diodes suit son sinus.
                        m.temps = Horloge::Fixe(if v % 4 == 3 {
                            788_918_400. + f64::from(v) * 0.37
                        } else {
                            f64::from(v) * 0.37 + f64::from(k)
                        });
                        self.cas("titre");
                        self.vue(&mut m, cote, &e, &p, true);
                        if v % 5 == 0 || v == 2 {
                            self.tabulations(&mut m, Ecran::Titre, e.vol, 9);
                            self.vue(&mut m, cote, &e, &p, false);
                        }
                    }
                }
            }
        }
        fn carte(&mut self, n: i32) {
            let p = Partie::new(false, Plateforme::Mac);
            let mut m = Menu::default();
            let faits = [-3, 0, 1, 3, 4, 5, 17, 20, 48, 49, 50, 99];
            for k in [0, 1, 2, 3, 9] {
                let cote = TAILLES[k];
                for (i, fait) in (0..).zip(faits) {
                    if n < 2 && (i + k as i32) % 2 != 0 {
                        continue;
                    }
                    let mut e = self.etat_au_hasard(Ecran::Carte);
                    e.termines[0] = fait;
                    self.cas("carte");
                    self.vue(&mut m, cote, &e, &p, true);
                    if i % 4 == 0 {
                        self.tabulations(&mut m, Ecran::Carte, e.vol, 5);
                        self.vue(&mut m, cote, &e, &p, false);
                    }
                }
            }
        }
        fn options(&mut self, n: i32) {
            let p = Partie::new(false, Plateforme::Mac);
            let mut m = Menu::default();
            {
                // Fenêtre minuscule : zones trop petites pour le cadre du clavier.
                let e = Etat {
                    ecran: Ecran::Options,
                    ..Etat::default()
                };
                self.cas("options minuscules");
                self.vue(&mut m, [96., 54.], &e, &p, true);
                self.tabulations(&mut m, e.ecran, e.vol, 12);
                self.vue(&mut m, [96., 54.], &e, &p, false);
                // Large et très basse : les zones gardent leur largeur.
                self.vue(&mut m, [1280., 60.], &e, &p, true);
                self.tabulations(&mut m, e.ecran, e.vol, 12);
                self.vue(&mut m, [1280., 60.], &e, &p, false);
            }
            for k in [0, 1, 2, 3, 11, 5, 9] {
                let cote = TAILLES[k];
                for i in 0..10 * n {
                    let ecran = if i % 4 == 3 {
                        Ecran::Aide
                    } else {
                        Ecran::Options
                    };
                    let mut e = self.etat_au_hasard(ecran);
                    if i < 3 {
                        e = Etat {
                            ecran: Ecran::Options,
                            langue: i,
                            ..Etat::default()
                        };
                    }
                    self.cas("options");
                    self.vue(&mut m, cote, &e, &p, true);
                    if i % 3 == 0 {
                        self.tabulations(&mut m, e.ecran, e.vol, 25);
                        self.vue(&mut m, cote, &e, &p, false);
                    }
                }
            }
        }

        // --- Tableau de bord ----------------------------------------------
        // États d'affichage rares, posés sur une copie : la partie jouée reste intacte.
        fn poser(&mut self, q: &mut Partie) {
            let score = q.etat().score;
            if self.sur(3) {
                q.etat_mut().score = if self.sur(2) {
                    self.entier(12_000_000)
                } else {
                    score + self.entier(5000)
                };
            }
            if self.sur(3) {
                q.etat_mut().combo = self.entier(40);
            }
            if self.sur(3) {
                q.etat_mut().lives = self.entier(13) - 1;
            }
            if self.sur(4) {
                let e = q.etat_mut();
                e.shield = !e.shield;
            }
            if self.sur(3) {
                q.etat_mut().score_multiplier_time = self.reel(0., 12.);
            }
            if self.sur(4) {
                q.etat_mut().glue_arm_time = self.reel(0., 3.);
            }
            if self.sur(4) {
                q.etat_mut().pierce_time = self.reel(0., 9.);
            }
            if self.sur(4) {
                q.etat_mut().fast_time = self.reel(0., 5.);
            }
            if self.sur(4) {
                let x = f64::from(self.reel(-1., 1.));
                let y = f64::from(self.reel(-1., 1.));
                let e = q.etat_mut();
                e.twin_active = true;
                e.twin_paddle = [x, y];
            }
            if self.sur(3) {
                q.etat_mut().stage_time = self.reel(-2., 1100.);
            }
            if self.sur(5) {
                q.etat_mut().stage_time = self.reel(0., 10.);
            }
            if self.sur(4) {
                q.etat_mut().speed = self.reel(0., 1500.);
            }
            if self.sur(6) {
                q.etat_mut().ball_stuck = true;
            }
            if self.sur(8) {
                q.etat_mut().service_differe = true;
            }
            if self.sur(6) {
                let x = f64::from(self.reel(-1., 1.));
                let y = f64::from(self.reel(-1., 1.));
                q.etat_mut().paddle = [x, y];
            }
            if self.sur(12) {
                q.etat_mut().stage += self.entier(3);
            }
        }
        // Évènements de simulation de tous les genres, rares en jeu réel.
        fn evenements(&mut self, m: &mut Menu, q: &Partie) {
            let k = self.entier(4);
            let mut file = vec![];
            for _ in 0..k {
                // Chaque genre à son tour.
                let genre = (self.genre % 12) as u8;
                self.genre += 1;
                let clutch = self.sur(3);
                let aux = self.entier(4);
                file.push(Evenement {
                    genre,
                    ball: [0.; 2],
                    depth: 0.,
                    strength: 0.,
                    combo: 0,
                    aux,
                    clutch,
                });
            }
            m.evenements(q.etat().tick, &file);
        }
        // Démo ouverte pendant un dialogue : le choix au clavier désigne alors une
        // zone que le clavier ne peut pas valider, ou plus aucune zone.
        fn pause_en_demo(&mut self, m: &mut Menu, cote: [f64; 2], mut e: Etat, q: &Partie) {
            e.ecran = Ecran::Pause;
            e.demo = false;
            e.plan_exterieur_demo = false;
            self.cas("pause puis demo");
            self.vue(m, cote, &e, q, false);
            m.effacer_focus();
            let fait = m.tabuler(Ecran::Pause, 1, e.vol);
            sortir!(self, fait, m.releve().focus);
            e.demo = true;
            self.vue(m, cote, &e, q, true);
            let c = m.confirmer_focus(Ecran::Pause);
            sortir!(self, c.action as i32, c.valeur, m.releve().focus);
            self.tabulations(m, Ecran::Pause, e.vol, 3);
            self.vue(m, cote, &e, q, false);
        }
        // Raquette devant le rappel : il s'efface en entier, puis en partie.
        fn masquer(&mut self, m: &mut Menu, cote: [f64; 2], mut e: Etat, q: &Partie) {
            let mut q = q.clone();
            e.ecran = Ecran::Jeu;
            e.demo = false;
            e.confort = true;
            let s = q.etat_mut();
            s.ball_stuck = true;
            s.service_differe = false;
            s.twin_active = false;
            self.cas("rappel masque");
            for pose in [[0., -0.95], [0.45, -0.8], [0., 0.5], [-0.3, -1.]] {
                q.etat_mut().paddle = pose;
                self.vue(m, cote, &e, &q, false);
            }
            // La seconde raquette masque aussi.
            q.etat_mut().twin_active = true;
            q.etat_mut().twin_paddle = [0., -0.95];
            self.vue(m, cote, &e, &q, false);
            // Sans Confort, le rappel monte en 28 pas avant d'être masqué.
            e.confort = false;
            let s = q.etat_mut();
            s.twin_active = false;
            s.paddle = [0., 0.5];
            s.ball_stuck = false;
            self.vue(m, cote, &e, &q, false);
            q.etat_mut().ball_stuck = true;
            self.vue(m, cote, &e, &q, false);
            q.etat_mut().tick += 14;
            self.vue(m, cote, &e, &q, false);
            q.etat_mut().paddle = [0., -0.95];
            q.etat_mut().tick += 6;
            self.vue(m, cote, &e, &q, false);
        }
        // Raquette approchée du rappel pas à pas, de face puis de côté : il s'estompe
        // sur huit points. Image réduite de moitié, même cadrage.
        fn balayer(&mut self, m: &mut Menu, [l, h]: [f64; 2], mut e: Etat, q: &Partie) {
            let mut q = q.clone();
            let moitie = [l * 0.5, h * 0.5];
            e.ecran = Ecran::Jeu;
            e.demo = false;
            e.confort = true;
            let s = q.etat_mut();
            s.ball_stuck = true;
            s.service_differe = false;
            s.twin_active = false;
            self.cas("rappel estompe");
            for i in 0..=40 {
                q.etat_mut().paddle = [0., -0.2 - f64::from(i) * 0.02];
                self.vue(m, moitie, &e, &q, false);
            }
            for i in 0..=160 {
                q.etat_mut().paddle = [-1. + f64::from(i) * 0.0125, -0.9];
                self.vue(m, moitie, &e, &q, false);
            }
        }
        fn vol(&mut self, n: i32) {
            let mut m = Menu::default();
            for partie in 0..4 * n {
                let cote = TAILLES_VOL[partie as usize % TAILLES_VOL.len()];
                let mut p = Partie::new(self.sur(2), Plateforme::Mac);
                p.fenetre(cote[0], cote[1]);
                let parti = if partie % 4 == 3 {
                    let section = self.entier(50);
                    p.demarrer(Mode::EPISODE_1, section, self.entier(3))
                } else {
                    let g = self.tirer();
                    let premiere = self.entier(30);
                    // Une partie sur quatre part de la première section, où le conseil d'Infini s'affiche.
                    let premiere = if partie % 4 == 0 { 0 } else { premiere };
                    p.demarrer_infini(g, premiere, self.entier(3))
                };
                sortir!(self, parti);
                if !parti {
                    continue;
                }
                let mut e = self.etat_au_hasard(Ecran::Jeu);
                let mut style = self.entier(3);
                if partie % 4 == 0 {
                    style = 0;
                }
                let mut cible = [0f64; 2];
                for t in 0..700 {
                    if partie % 4 == 0 && (t == 20 || t == 300 || t == 540) {
                        let mut debut = e;
                        debut.ecran = Ecran::Jeu;
                        debut.demo = false;
                        debut.vol = Vol::Infini;
                        debut.confort = t == 300;
                        self.cas("vol conseil du depart");
                        self.vue(&mut m, cote, &debut, &p, false);
                    }
                    let mut c = p.pilote();
                    c.lancer = p.etat().ball_stuck && (style == 0 || self.sur(40));
                    if style == 2 {
                        // Raquette posée au hasard : des billes manquées.
                        if self.sur(60) {
                            cible[0] = f64::from(self.reel(-1., 1.));
                            cible[1] = f64::from(self.reel(-1., 1.));
                        }
                        c.absolue = true;
                        c.x = cible[0] as f32;
                        c.y = cible[1] as f32;
                    }
                    p.pas(&c);
                    m.pas(&p);
                    if self.sur(6) {
                        m.temps_effets(self.reel(0., 0.05));
                    }
                    if self.sur(40) {
                        m.signal_max();
                    }
                    if self.sur(25) {
                        if self.sur(3) {
                            e = self.etat_au_hasard(Ecran::Jeu);
                        }
                        e.demo = self.sur(9);
                        e.plan_exterieur_demo = e.demo && self.sur(3);
                        e.ecran = if self.sur(6) {
                            ECRANS[5 + self.entier(3) as usize]
                        } else {
                            Ecran::Jeu
                        };
                        let mut q = p.clone();
                        if self.sur(2) {
                            self.poser(&mut q);
                        }
                        if self.sur(3) {
                            self.evenements(&mut m, &q);
                        }
                        self.cas("vol");
                        let grille = self.sur(3);
                        self.vue(&mut m, cote, &e, &q, grille);
                        if self.sur(2) {
                            self.tabulations(&mut m, e.ecran, e.vol, 6);
                            self.vue(&mut m, cote, &e, &q, false);
                        }
                    }
                    if p.perdu() || p.victoire() {
                        break;
                    }
                }
                {
                    // Prise au bord de la raquette : l'annonce « PERFECT », par ses deux causes.
                    let prise = Evenement {
                        genre: 2,
                        ball: [0.; 2],
                        depth: 0.,
                        strength: 0.,
                        combo: 0,
                        aux: if partie % 2 != 0 { 2 } else { 0 },
                        clutch: partie % 2 == 0,
                    };
                    m.evenements(p.etat().tick, &[prise]);
                    e.ecran = Ecran::Jeu;
                    e.demo = false;
                    self.cas("vol prise parfaite");
                    self.vue(&mut m, cote, &e, &p, false);
                }
                self.masquer(&mut m, cote, e, &p);
                if partie < 2 {
                    self.balayer(&mut m, cote, e, &p);
                }
                {
                    // L'aide ouverte depuis la pause garde le rappel en cours, sinon elle l'oublie.
                    let mut aide = e;
                    aide.ecran = Ecran::Aide;
                    aide.aide_en_pause = true;
                    self.cas("vol aide en pause");
                    self.vue(&mut m, cote, &aide, &p, false);
                    aide.aide_en_pause = false;
                    self.vue(&mut m, cote, &aide, &p, false);
                }
                self.pause_en_demo(&mut m, cote, e, &p);
                // Fenêtres plus basses que la bande du cockpit : pas de fond en cache.
                e.ecran = Ecran::Jeu;
                e.demo = false;
                self.cas("vol minuscule");
                self.vue(&mut m, [40., 10.], &e, &p, true);
                self.vue(&mut m, [10., 40.], &e, &p, true);
                // Plus large que le fond gardé en cache, plafonné à 4096 pixels.
                if partie == 0 {
                    self.vue(&mut m, [4200., 900.], &e, &p, false);
                }
                self.vue(&mut m, cote, &e, &p, false);
            }
        }

        fn avancer(
            &mut self,
            m: &mut Menu,
            cote: [f64; 2],
            e: &Etat,
            p: &mut Partie,
            pas: i32,
            cadence: i32,
        ) {
            for t in 0..pas {
                let mut c = p.pilote();
                c.lancer = p.etat().ball_stuck && self.sur(30);
                p.pas(&c);
                m.pas(p);
                if t % cadence == cadence - 1 {
                    self.cas("voyage en vol");
                    self.vue(m, cote, e, p, t % (cadence * 4) == cadence - 1);
                }
            }
        }
        fn dialogues(&mut self, m: &mut Menu, cote: [f64; 2], mut e: Etat, q: &Partie) {
            for ecran in [Ecran::Pause, Ecran::Fin, Ecran::Victoire] {
                e.ecran = ecran;
                self.cas("voyage dialogue");
                self.vue(m, cote, &e, q, true);
                self.tabulations(m, ecran, e.vol, 5);
                self.vue(m, cote, &e, q, false);
            }
            e.ecran = Ecran::Jeu;
            e.demo = true;
            self.cas("voyage demo");
            self.vue(m, cote, &e, q, true);
            e.plan_exterieur_demo = true;
            self.vue(m, cote, &e, q, false);
            self.pause_en_demo(m, cote, e, q);
        }
        fn voyage(&mut self, n: i32) {
            let mut m = Menu::default();
            // Toutes les sections du Voyage, par leur point de reprise.
            for section in 0..160 {
                let mut p = Partie::new(true, Plateforme::Mac);
                let debout = section % 2 != 0;
                let cote = match (debout, section % 8) {
                    (true, 1) => [440., 956.],
                    (true, _) => [440., 680.],
                    (false, 0) => [1280., 720.],
                    (false, _) => [956., 440.],
                };
                p.fenetre(cote[0], cote[1]);
                let score = self.entier(100_000);
                let vies = 1 + self.entier(9);
                let tick = i64::from(self.entier(9999));
                let bouclier = self.sur(2);
                let parti = p.reprendre_voyage(&Reprise {
                    section,
                    polarite: section % 3 - 1,
                    score,
                    vies,
                    tick,
                    bouclier,
                    bareme: 2,
                });
                sortir!(self, parti);
                if !parti {
                    continue;
                }
                let st = p.section().clone();
                let (est_boss, mur) = (boss::est_boss(&st), cloison::presente(&st));
                let chapitre = p.chapitre(section);
                let ancre = p.ancre_ici(chapitre);
                sortir!(
                    self,
                    est_boss,
                    mur,
                    cloison::est_prisme(&st),
                    chapitre,
                    ancre
                );
                sortir!(self, boss::requis(&st));
                for langue in 0..3 {
                    sortir!(self, titre_voyage(&p, langue));
                }
                if n < 2 && section % 4 != 0 && !est_boss && !mur && !ancre {
                    continue;
                }
                let mut e = self.etat_au_hasard(Ecran::Jeu);
                e.langue = section % 3;
                e.confort = section % 5 == 0;
                self.cas("voyage reprise");
                self.vue(&mut m, cote, &e, &p, true);
                // Fenêtre couchée dans la courbe : la raquette y atteint le rappel.
                if section == 0 {
                    self.balayer(&mut m, cote, e, &p);
                }
                self.avancer(&mut m, cote, &e, &mut p, 40, 20);
                if mur {
                    // Devant la cloison, avec une brèche, puis derrière elle.
                    let mut q = p.clone();
                    let z = if cloison::est_prisme(&st) {
                        cloison::Z_PRISME
                    } else {
                        cloison::Z
                    };
                    q.etat_mut().travel = f64::from(z - self.reel(100., 2500.));
                    self.cas("voyage cloison");
                    self.vue(&mut m, cote, &e, &q, false);
                    if let Some(i) = st.obstacles.iter().position(cloison::est_brique) {
                        q.casser(i, false);
                    }
                    self.vue(&mut m, cote, &e, &q, false);
                    // Les deux bords de la distance où la consigne de la cloison s'affiche.
                    for bord in [z - 2600., z + cloison::EPAISSEUR] {
                        for d in [-0.5, 0., 0.5] {
                            q.etat_mut().travel = f64::from(bord) + d;
                            self.vue(&mut m, cote, &e, &q, false);
                        }
                    }
                }
                if est_boss {
                    // Modules détruits un à un, puis le sas qui s'ouvre au fil des pas.
                    let mut q = p.clone();
                    for (i, o) in st.obstacles.iter().enumerate() {
                        if o.cassable {
                            q.casser(i, false);
                            if self.sur(2) {
                                self.cas("voyage boss");
                                self.vue(&mut m, cote, &e, &q, false);
                            }
                        }
                    }
                    let mut ouvertures = 0;
                    for t in 0..360 {
                        let c = q.pilote();
                        q.pas(&c);
                        m.pas(&q);
                        // Les premiers instants de l'ouverture : la bille ne passe pas encore.
                        let perce = q
                            .section()
                            .portes
                            .first()
                            .is_some_and(|g| !g.trous.is_empty());
                        let debut = perce && ouvertures < 24;
                        if perce && t % 45 != 44 {
                            ouvertures += 1;
                        }
                        if t % 45 == 44 || debut {
                            self.cas("voyage sas du boss");
                            self.vue(&mut m, cote, &e, &q, false);
                        }
                    }
                    self.dialogues(&mut m, cote, e, &q);
                }
            }
            // Les sept chapitres depuis leur salle d'entrée, pour chaque polarité.
            for chapitre in 0..7 {
                for polarite in -1..=1 {
                    if n < 2 && (chapitre + polarite + 1) % 3 != 0 && chapitre != 4 {
                        continue;
                    }
                    let mut p = Partie::new(true, Plateforme::Mac);
                    let debout = (chapitre + polarite) & 1 != 0;
                    let cote = if debout { [440., 956.] } else { [956., 440.] };
                    p.fenetre(cote[0], cote[1]);
                    let parti = p.demarrer_voyage(chapitre, polarite);
                    sortir!(self, parti);
                    if !parti {
                        continue;
                    }
                    let mut e = self.etat_au_hasard(Ecran::Jeu);
                    e.langue = (chapitre + polarite + 1) % 3;
                    e.confort = chapitre == 5;
                    self.cas("voyage chapitre");
                    self.vue(&mut m, cote, &e, &p, true);
                    // Les deux premières sections passent par la courbe.
                    if chapitre < 2 {
                        self.balayer(&mut m, cote, e, &p);
                    }
                    if chapitre == 2 {
                        // L'essaim : percée posée, puis la charge prise ou dépassée en vol.
                        let mut q = p.clone();
                        q.etat_mut().pierce_time = 3.5;
                        self.cas("voyage percee");
                        self.vue(&mut m, cote, &e, &q, false);
                        q.etat_mut().pierce_time = 9.;
                        self.vue(&mut m, cote, &e, &q, false);
                        // Capsule dépassée sans être prise : la charge expire au pas suivant.
                        if let Some(z) = q.section().bonus.first().map(|b| b.z) {
                            q.etat_mut().pierce_time = 0.;
                            q.etat_mut().travel = f64::from(z + 250.);
                            let c = q.pilote();
                            q.pas(&c);
                            m.pas(&q);
                            sortir!(self, q.charge_expiree(), q.charge_prise());
                            self.vue(&mut m, cote, &e, &q, false);
                        }
                        // Capsule prise par la raquette tenue devant elle, puis percée finie.
                        let mut r = p.clone();
                        if let Some(b) = r.section().bonus.first().cloned() {
                            let demi = f64::from(r.demi_raquette());
                            let course = |c: f64| if 40. < c - demi { c - demi } else { 40. };
                            let x = f64::from(b.x) / course(r.monde().x);
                            let y = -f64::from(b.y) / course(r.monde().y);
                            r.etat_mut().travel = f64::from(b.z) - 3.;
                            for _ in 0..12 {
                                r.etat_mut().paddle = [x, y];
                                let c = Commandes {
                                    absolue: true,
                                    x: x as f32,
                                    y: y as f32,
                                    avance: true,
                                    ..repos()
                                };
                                r.pas(&c);
                                m.pas(&r);
                            }
                            sortir!(
                                self,
                                r.charge_expiree(),
                                r.charge_prise(),
                                r.etat().pierce_time
                            );
                            self.vue(&mut m, cote, &e, &r, false);
                            r.etat_mut().pierce_time = 0.;
                            self.vue(&mut m, cote, &e, &r, false);
                        }
                    }
                    self.avancer(&mut m, cote, &e, &mut p, 600, 60);
                    self.masquer(&mut m, cote, e, &p);
                    for i in 0..3 {
                        let mut q = p.clone();
                        self.poser(&mut q);
                        if i == 2 {
                            q.etat_mut().service_differe = true;
                        }
                        self.cas("voyage etats rares");
                        self.vue(&mut m, cote, &e, &q, false);
                    }
                    if polarite == 0 {
                        self.dialogues(&mut m, cote, e, &p);
                    }
                }
            }
            // La salle des six cibles seule, panneau par panneau.
            let mut p = Partie::new(true, Plateforme::Mac);
            let cote = [956., 440.];
            p.fenetre(cote[0], cote[1]);
            let parti = p.demarrer_arcade();
            sortir!(self, parti);
            if !parti {
                return;
            }
            let mut e = self.etat_au_hasard(Ecran::Jeu);
            e.langue = 0;
            e.confort = false;
            self.cas("arcade");
            self.vue(&mut m, cote, &e, &p, true);
            for i in 0..6 {
                p.casser(i, false);
                self.avancer(&mut m, cote, &e, &mut p, 30, 30);
            }
            self.avancer(&mut m, cote, &e, &mut p, 240, 40);
            self.dialogues(&mut m, cote, e, &p);
        }

        // --- Toile de l'hôte ----------------------------------------------
        fn toiles(&mut self) {
            let mut t = Toile::default();
            let mut m = Menu::default();
            m.temps = Horloge::Fixe(0.);
            let p = Partie::new(false, Plateforme::Mac);
            let mut e = Etat::default();
            // Textures gardées en vie, comme dans le banc C++ : une adresse
            // libérée pourrait resservir.
            let mut vues: Vec<Retained<Texture>> = vec![];
            let mut ouvrir =
                |b: &mut Self, t: &mut Toile, w: i32, h: i32, echelle: f32, remplace: bool| {
                    match t.ouvrir(&b.gpu, w, h, echelle, remplace) {
                        Ok(x) => {
                            let rang = vues.iter().position(|v| std::ptr::eq(&**v, x));
                            let rang = rang.unwrap_or(vues.len());
                            if rang == vues.len() {
                                vues.push(x.retain());
                            }
                            sortir!(b, true, rang as i32, x.width() as i32, x.height() as i32);
                        }
                        Err(erreur) => {
                            sortir!(b, false, erreur);
                        }
                    }
                    let (lw, lh, le) = t.dimensions();
                    sortir!(
                        b,
                        lw,
                        lh,
                        le,
                        t.tour(),
                        t.allocations(),
                        t.contexte().is_some()
                    );
                };
            let mut dessiner = |b: &mut Self,
                                t: &mut Toile,
                                ecran: Ecran,
                                [l, h]: [f64; 2],
                                [w, ht]: [usize; 2]| {
                e.ecran = ecran;
                m.dessiner(t.contexte().expect("contexte"), l, h, &e, &p);
                let pixels = t.octets()[..w * ht * 4].to_vec();
                b.octets(&pixels);
            };
            // Même taille : image effacée, trois textures à tour de rôle.
            for i in 0..5 {
                ouvrir(self, &mut t, 320, 200, 1., false);
                let ecran = if i % 2 != 0 {
                    Ecran::Jeu
                } else {
                    Ecran::Options
                };
                dessiner(self, &mut t, ecran, [320., 200.], [320, 200]);
            }
            // L'appelant dit tout remplacer : le dessin précédent reste dessous.
            ouvrir(self, &mut t, 320, 200, 1., true);
            dessiner(self, &mut t, Ecran::Jeu, [320., 200.], [320, 200]);
            ouvrir(self, &mut t, 320, 200, 1., true);
            dessiner(self, &mut t, Ecran::Pause, [320., 200.], [320, 200]);
            // Écran Retina : deux pixels par point.
            ouvrir(self, &mut t, 640, 400, 2., false);
            dessiner(self, &mut t, Ecran::Titre, [320., 200.], [640, 400]);
            ouvrir(self, &mut t, 640, 400, 2., false);
            dessiner(self, &mut t, Ecran::Jeu, [320., 200.], [640, 400]);
            ouvrir(self, &mut t, 640, 400, 1., false);
            dessiner(self, &mut t, Ecran::Carte, [640., 400.], [640, 400]);
            ouvrir(self, &mut t, 200, 320, 1., false);
            dessiner(self, &mut t, Ecran::Aide, [200., 320.], [200, 320]);
            // Taille impossible, puis retour à la normale.
            ouvrir(self, &mut t, 0, 10, 1., false);
            ouvrir(self, &mut t, -3, 10, 1., true);
            ouvrir(self, &mut t, 64, 48, 1., false);
            dessiner(self, &mut t, Ecran::Options, [64., 48.], [64, 48]);
            ouvrir(self, &mut t, 64, 48, 1., false);
            dessiner(self, &mut t, Ecran::Titre, [64., 48.], [64, 48]);
            // Taille nulle ou négative : rien n'est dessiné, l'écran est quand même noté.
            m.tabuler(Ecran::Titre, 1, Vol::Voyage);
            for (i, [l, h]) in [[0., 48.], [64., 0.], [-64., 48.], [64., -1.]]
                .into_iter()
                .enumerate()
            {
                ouvrir(self, &mut t, 64, 48, 1., false);
                e.ecran = if i % 2 != 0 {
                    Ecran::Carte
                } else {
                    Ecran::Options
                };
                m.dessiner(t.contexte().expect("contexte"), l, h, &e, &p);
                self.releve(&m);
                let pixels = t.octets()[..64 * 48 * 4].to_vec();
                self.octets(&pixels);
            }
        }

        // --- Valeurs limites (relecture) -----------------------------------
        // Toile de taille donnée, page de taille quelconque : ce que l'arrondi
        // de l'hôte ne produit pas.
        fn vue_sur(
            &mut self,
            m: &mut Menu,
            [w, h]: [i32; 2],
            [largeur, hauteur]: [f64; 2],
            e: &Etat,
            p: &Partie,
            grille: bool,
        ) {
            self.toile
                .ouvrir(&self.gpu, w, h, 1., false)
                .expect("toile");
            m.dessiner(
                self.toile.contexte().expect("contexte"),
                largeur,
                hauteur,
                e,
                p,
            );
            sortir!(
                self,
                self.numero,
                self.toile.tour(),
                self.toile.allocations()
            );
            self.releve(m);
            let pixels = self.toile.octets()[..w as usize * h as usize * 4].to_vec();
            self.octets(&pixels);
            if grille {
                self.clics(m, largeur, hauteur);
                self.appuis(m);
            }
            if let Some(dossier) = &self.images {
                let chemin = format!("{dossier}/{}-{w}x{h}.bgra", self.numero);
                std::fs::write(chemin, &pixels).ok();
            }
            self.numero += 1;
        }
        // Trois parties en vol : Infini, l'essaim du Voyage et son premier boss.
        fn lancer_vols(&mut self, m: &mut Menu) -> [Partie; 4] {
            let repos = Partie::new(false, Plateforme::Mac);
            let mut infini = Partie::new(false, Plateforme::Mac);
            infini.fenetre(956., 440.);
            sortir!(self, infini.demarrer_infini(20_261_224, 0, 0));
            let mut essaim = Partie::new(true, Plateforme::Mac);
            essaim.fenetre(956., 440.);
            sortir!(self, essaim.demarrer_voyage(2, 0));
            let reprise = |section| Reprise {
                section,
                polarite: 0,
                score: 0,
                vies: 3,
                tick: 0,
                bouclier: false,
                bareme: 2,
            };
            let trouve = (0..160)
                .find(|section| {
                    let mut essai = Partie::new(true, Plateforme::Mac);
                    essai.fenetre(956., 440.);
                    essai.reprendre_voyage(&reprise(*section)) && boss::est_boss(essai.section())
                })
                .unwrap_or(-1);
            sortir!(self, trouve);
            let mut duel = Partie::new(true, Plateforme::Mac);
            if trouve >= 0 {
                duel.fenetre(956., 440.);
                sortir!(self, duel.reprendre_voyage(&reprise(trouve)));
            }
            for p in [&mut infini, &mut essaim, &mut duel] {
                for _ in 0..30 {
                    let mut c = p.pilote();
                    c.lancer = p.etat().ball_stuck;
                    p.pas(&c);
                    m.pas(p);
                }
            }
            [repos, infini, essaim, duel]
        }
        // États d'affichage que la simulation ne produit pas.
        fn poser_limite(q: &mut Partie, k: i32) {
            let (inf, nan) = (f64::INFINITY, f64::NAN);
            let (inff, nanf) = (f32::INFINITY, f32::NAN);
            let e = q.etat_mut();
            let mut colle = false;
            match k {
                0 => (e.score, e.combo, e.lives) = (i32::MAX, i32::MAX, i32::MAX),
                1 => (e.score, e.combo, e.lives) = (i32::MIN, i32::MIN, i32::MIN),
                2 => {
                    (e.stage_time, e.speed, e.score_multiplier_time) = (nanf, nanf, nanf);
                    (e.pierce_time, e.glue_arm_time, e.fast_time) = (nanf, nanf, nanf);
                }
                3 => {
                    (e.stage_time, e.speed, e.score_multiplier_time) = (inff, inff, inff);
                    (e.pierce_time, e.glue_arm_time, e.fast_time) = (inff, inff, inff);
                }
                4 => {
                    (e.stage_time, e.speed) = (-inff, -inff);
                    (e.score_multiplier_time, e.pierce_time) = (-inff, -inff);
                }
                5 => {
                    (e.stage_time, e.speed) = (1e20, 1e20);
                    (e.score_multiplier_time, e.pierce_time) = (1e20, 1e20);
                }
                6 => {
                    (e.stage_time, e.speed) = (9.999_999, 9998.5);
                    (e.score_multiplier_time, e.pierce_time) = (0.001, 7.);
                }
                7 => {
                    (e.stage_time, e.speed) = (10., 252.);
                    (e.score_multiplier_time, e.pierce_time) = (3., -1.);
                }
                8 => (e.paddle, colle) = ([nan, nan], true),
                9 => (e.paddle, colle) = ([inf, -inf], true),
                10 => {
                    (e.paddle, colle) = ([1e300, -1e300], true);
                    (e.twin_active, e.twin_paddle) = (true, [nan, 0.]);
                }
                11 => (e.travel, colle) = (nan, true),
                12 => (e.travel, colle) = (1e20, true),
                13 => e.tick = 1_000_000_000_000_000,
                14 => (e.tick, e.service_differe) = (-7, true),
                15 => (e.speed, e.stage_time, e.lives, e.shield) = (9999.5, 999.5, 9, true),
                16 => (e.speed, e.stage_time, e.lives, e.combo) = (-0.6, 1000., 10, 2),
                _ => {}
            }
            if colle {
                (e.ball_stuck, e.service_differe) = (true, false);
            }
        }
        fn limites(&mut self) {
            let mut m = Menu::default();
            m.temps = Horloge::Fixe(0.);
            let [repos, infini, essaim, duel] = self.lancer_vols(&mut m);
            // Entiers extrêmes de l'état donné par l'hôte, sur les huit écrans.
            {
                let (bas, haut) = (i32::MIN, i32::MAX);
                let tous = [
                    bas,
                    bas + 40,
                    -1_000_000_000,
                    -1,
                    0,
                    1,
                    1_000_000_000,
                    haut - 6,
                    haut,
                ];
                let surs = [bas + 40, -1_000_000_000, -1, 0, 1, 1_000_000_000, haut - 6];
                for i in 0..9usize {
                    let mut e = Etat::default();
                    for j in 0..5 {
                        e.records[j] = tous[(i + j) % 9];
                    }
                    for j in 0..3 {
                        e.termines[j] = tous[(i + j + 3) % 9];
                    }
                    e.mode = tous[(i + 5) % 9];
                    e.difficulte = tous[(i + 6) % 9];
                    e.langue = tous[(i + 7) % 9];
                    e.bareme_score = tous[(i + 8) % 9];
                    e.effets = surs[i % 7];
                    e.musique = surs[(i + 1) % 7];
                    e.sensibilite = surs[(i + 2) % 7];
                    e.reprise_voyage = surs[(i + 3) % 7];
                    e.sas_voyage_v3 = surs[(i + 4) % 7];
                    e.reprise_voyage_v3 = surs[(i + 5) % 7];
                    e.route_voyage_v3 = i & 1 != 0;
                    e.nature_voyage_v3 = NATURES[i % 4];
                    e.proposer_voyage_v3 = true;
                    e.voyage_non_sauve = i & 2 != 0;
                    e.infini = i % 3 != 0;
                    e.vol = if i & 1 != 0 { Vol::Infini } else { Vol::Voyage };
                    for (k, ecran) in ECRANS.into_iter().enumerate() {
                        e.ecran = ecran;
                        let p = if k < 4 {
                            &repos
                        } else if i & 1 != 0 {
                            &essaim
                        } else {
                            &infini
                        };
                        let cote = if (i + k) & 1 != 0 {
                            [270., 480.]
                        } else {
                            [480., 270.]
                        };
                        self.cas("limites entiers");
                        self.vue(&mut m, cote, &e, p, true);
                        self.tabulations(&mut m, e.ecran, e.vol, 4);
                        self.vue(&mut m, cote, &e, p, false);
                    }
                }
            }
            // Tailles : carré, même image avec une autre orientation (le fond du
            // cockpit est refait), bandes, moins d'un pixel, demi-pixels.
            {
                let cotes = [
                    [500., 500.],
                    [100.4, 100.2],
                    [100.2, 100.4],
                    [100.4, 100.2],
                    [2000., 3.],
                    [3., 2000.],
                    [0.4, 0.4],
                    [1e-300, 1e-300],
                    [33.5, 77.5],
                    [0.5, 1.5],
                    [100.2, 100.4],
                ];
                for (k, ecran) in ECRANS.into_iter().enumerate() {
                    let e = Etat {
                        ecran,
                        vol: Vol::Infini,
                        langue: k as i32 % 3,
                        ..Etat::default()
                    };
                    for (rang, p) in [&infini, &essaim, &duel].into_iter().enumerate() {
                        if k < 4 && rang != 0 {
                            continue;
                        }
                        for cote in cotes {
                            self.cas("limites tailles");
                            self.vue(&mut m, cote, &e, p, true);
                        }
                    }
                }
            }
            // Pages géantes sur une petite image : au-delà de 2^31 points, la
            // taille du fond du cockpit et celle des polices repassent par un int.
            {
                let geantes = [
                    [3e9, 2e9],
                    [2e9, 3e9],
                    [4_294_967_596., 200.],
                    [200., 4_294_967_596.],
                    [1e11, 1e11],
                    [1e15, 600.],
                    [1e300, 1e300],
                    [1e300, 1e-300],
                    [2_147_483_647.4, 2_147_483_648.6],
                ];
                for k in [0usize, 1, 2, 3, 4, 5, 7] {
                    let e = Etat {
                        ecran: ECRANS[k],
                        langue: k as i32 % 3,
                        ..Etat::default()
                    };
                    for (rang, p) in [&infini, &essaim].into_iter().enumerate() {
                        if k < 4 && rang != 0 {
                            continue;
                        }
                        for cote in geantes {
                            self.cas("limites pages geantes");
                            self.vue_sur(&mut m, [64, 48], cote, &e, p, true);
                        }
                    }
                }
            }
            // Tableau de bord devant des états impossibles en jeu.
            for (rang, p) in [&infini, &essaim, &duel].into_iter().enumerate() {
                for k in 0..17 {
                    let mut q = p.clone();
                    Self::poser_limite(&mut q, k);
                    if rang == 0 && k == 0 {
                        q.etat_mut().stage = i32::MAX - 1;
                    }
                    let mut e = Etat {
                        vol: Vol::Infini,
                        langue: (k + rang as i32) % 3,
                        // En Confort le rappel est tout de suite opaque : la
                        // raquette impossible le masque ou non.
                        confort: k % 4 == 1 || (8..=12).contains(&k),
                        grand_hud: k % 3 == 0,
                        palette: k & 1 != 0,
                        boost: k % 5 == 0,
                        ..Etat::default()
                    };
                    e.records[0] = k & 1;
                    for ecran in [Ecran::Jeu, Ecran::Fin, Ecran::Jeu] {
                        e.ecran = ecran;
                        let cote = if (k + rang as i32 + ecran as i32) & 1 != 0 {
                            [220., 478.]
                        } else {
                            [478., 220.]
                        };
                        self.cas("limites etats");
                        self.vue(&mut m, cote, &e, &q, false);
                    }
                }
            }
            // Signaux de la coque hors de leur plage, évènements inconnus.
            {
                let e = Etat {
                    ecran: Ecran::Jeu,
                    vol: Vol::Infini,
                    ..Etat::default()
                };
                for dt in [-0.3, f32::NAN, f32::INFINITY, -f32::INFINITY, 0.01, -1e30] {
                    m.signal_max();
                    m.temps_effets(dt);
                    self.cas("limites signaux");
                    self.vue(&mut m, [478., 220.], &e, &infini, false);
                }
                let genres = [12u8, 200, 255, 2, 2, 2];
                let aux = [0, 2, i32::MIN, i32::MIN, i32::MAX, -2];
                for (genre, aux) in genres.into_iter().zip(aux) {
                    let ev = Evenement {
                        genre,
                        ball: [0.; 2],
                        depth: 0.,
                        strength: 0.,
                        combo: 0,
                        aux,
                        clutch: false,
                    };
                    m.evenements(infini.etat().tick, &[ev]);
                    self.vue(&mut m, [478., 220.], &e, &infini, false);
                }
            }
            // Corps de police choisi : l'arrondi repasse par un int avant d'être borné.
            {
                let corps = [
                    0.,
                    4.4,
                    4.5,
                    5.5,
                    255.5,
                    256.4,
                    256.5,
                    1e6,
                    2_147_483_647.4,
                    2_147_483_647.5,
                    2_147_483_900.,
                    4_294_967_396.2,
                    12_884_902_188.,
                    6_253_125_000.,
                    3_171_875_000.,
                    -3.2,
                    -1e30,
                    1e30,
                    f64::NAN,
                    f64::INFINITY,
                    -f64::INFINITY,
                ];
                for c in corps {
                    for _gras in [false, true] {
                        sortir!(self, f64::from(corps_police(c)));
                    }
                }
            }
            // Clics et tabulations aux bornes.
            {
                let e = Etat {
                    ecran: Ecran::Options,
                    ..Etat::default()
                };
                self.cas("limites clics");
                self.vue(&mut m, [640., 360.], &e, &repos, true);
                let (inf, nan) = (f64::INFINITY, f64::NAN);
                let points = [
                    [nan, 10.],
                    [10., nan],
                    [nan, nan],
                    [inf, 10.],
                    [-inf, -inf],
                    [1e308, 1e308],
                    [-0., -0.],
                    [640., 360.],
                    [5e-324, 5e-324],
                ];
                for [x, y] in points {
                    self.clic(&m, x, y);
                }
                for d in [i32::MIN, i32::MAX, i32::MAX, i32::MIN, i32::MIN, 1, -1] {
                    let fait = m.tabuler(Ecran::Options, d, Vol::Infini);
                    sortir!(self, fait, m.releve().focus);
                    let c = m.confirmer_focus(Ecran::Options);
                    sortir!(self, c.action as i32, c.valeur);
                }
                self.vue(&mut m, [640., 360.], &e, &repos, false);
            }
            // Toile : échelle qui n'est égale à rien, échelle seule changée, nulle,
            // négative ; texture trop large pour le GPU, puis retour à la normale.
            {
                let mut t = Toile::default();
                let e = Etat {
                    ecran: Ecran::Options,
                    ..Etat::default()
                };
                let mut vues: Vec<Retained<Texture>> = vec![];
                let mut ouvrir = |b: &mut Self, w: i32, h: i32, echelle: f32, remplace: bool| {
                    match t.ouvrir(&b.gpu, w, h, echelle, remplace) {
                        Ok(x) => {
                            let rang = vues.iter().position(|v| std::ptr::eq(&**v, x));
                            let rang = rang.unwrap_or(vues.len());
                            if rang == vues.len() {
                                vues.push(x.retain());
                            }
                            sortir!(b, true, rang as i32, x.width() as i32, x.height() as i32);
                        }
                        Err(erreur) => {
                            sortir!(b, false, erreur);
                        }
                    }
                    let (lw, lh, le) = t.dimensions();
                    sortir!(b, lw, lh, le, t.tour(), t.allocations());
                    sortir!(b, t.contexte().is_some());
                    if w > 0
                        && h > 0
                        && w <= 4096
                        && let Some(ctx) = t.contexte()
                    {
                        m.dessiner(ctx, 64., 48., &e, &repos);
                        let pixels = t.octets()[..w as usize * h as usize * 4].to_vec();
                        b.octets(&pixels);
                    }
                };
                for echelle in [f32::NAN, f32::NAN, 0.5, 0.5, 1., -1., -1., 3., 0., 0., 1.] {
                    ouvrir(self, 64, 48, echelle, false);
                }
                ouvrir(self, 64, 48, 1., true);
                ouvrir(self, 20000, 1, 1., false);
                ouvrir(self, 20000, 1, 1., false);
                ouvrir(self, 64, 48, 1., false);
            }
        }
        // Tailles de page qui ne sont pas des nombres finis.
        fn infinis(&mut self) {
            let mut m = Menu::default();
            m.temps = Horloge::Fixe(0.);
            let [_, infini, essaim, _] = self.lancer_vols(&mut m);
            let (inf, nan) = (f64::INFINITY, f64::NAN);
            let folles = [
                [inf, 600.],
                [600., inf],
                [inf, inf],
                [nan, 600.],
                [600., nan],
                [nan, nan],
            ];
            for (k, ecran) in ECRANS.into_iter().enumerate().take(6) {
                let e = Etat {
                    ecran,
                    vol: Vol::Infini,
                    langue: k as i32 % 3,
                    ..Etat::default()
                };
                for (rang, p) in [&infini, &essaim].into_iter().enumerate() {
                    if k < 4 && rang != 0 {
                        continue;
                    }
                    for cote in folles {
                        self.cas("pages infinies");
                        self.vue_sur(&mut m, [64, 48], cote, &e, p, true);
                    }
                }
            }
        }
    }

    pub fn main() {
        let options: Vec<String> = std::env::args().skip(1).collect();
        let [chemin, origine, n, scenarios @ ..] = &options[..] else {
            panic!("paramètres : flux graine taille scénarios…");
        };
        let origine: u64 = origine.parse().expect("graine");
        let n: i32 = n.parse().expect("taille");
        let mut banc = Banc {
            flux: BufWriter::new(File::create(chemin).expect("flux")),
            valeurs: 0,
            taille: 0,
            graine: 0,
            gpu: MTLCreateSystemDefaultDevice().expect("périphérique Metal"),
            toile: Toile::default(),
            numero: 0,
            images: std::env::var("MENU_IMAGES").ok(),
            genre: 0,
        };
        for nom in scenarios {
            banc.graine = origine;
            for c in nom.bytes() {
                banc.graine = banc.graine.wrapping_mul(131).wrapping_add(u64::from(c));
            }
            match nom.as_str() {
                "outils" => banc.outils(n),
                "titre" => banc.titre(n),
                "carte" => banc.carte(n),
                "options" => banc.options(n),
                "vol" => banc.vol(n),
                "voyage" => banc.voyage(n),
                "toiles" => banc.toiles(),
                "limites" => banc.limites(),
                "infinis" => banc.infinis(),
                _ => panic!("scénario inconnu : {nom}"),
            }
        }
        banc.flux.flush().expect("flux");
        eprint!(
            "{} vues, {} valeurs, {} octets",
            banc.numero, banc.valeurs, banc.taille
        );
    }
}

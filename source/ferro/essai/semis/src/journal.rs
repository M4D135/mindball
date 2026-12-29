//! Journal de séance, mesures et compte rendu de fin de partie.
use crate::progression::Etat;
mod hote;
pub use ferro_arcade::seances::{ecrire, est_seance, ranger};
use std::collections::VecDeque;

pub const K_TAILLE_MAX: usize = 256 * 1024;
pub const K_EVENEMENTS_MAX: usize = 2000;
pub const K_PERIODES_MAX: usize = 3000;
pub const K_IMMOBILES: usize = 6;
pub const K_GARDER: i32 = 50;
pub const K_COUPURE: f64 = 0.25;
pub const K_BORNES: [f64; 5] = [0.017, 0.020, 0.025, 0.0335, 0.050];
pub const TRIP_NOM: &str = "Mindball";

// Valeurs de crate::progression, déjà i32 : genre.
pub const GENRE_AUCUN: i32 = 0;
pub const GENRE_PRISME: i32 = 1;
pub const GENRE_DUB: i32 = 2;
pub const GENRE_ENFER: i32 = 3;
// Valeurs de crate::progression, déjà i32 : phase.
pub const PHASE_SOBRE: i32 = 0;
pub const PHASE_MONTEE: i32 = 1;
pub const PHASE_ENVOL: i32 = 2;
pub const PHASE_RETOUR: i32 = 3;
pub const PHASE_PENOMBRE: i32 = 4;
pub const PHASE_FIN: i32 = 5;

#[repr(i32)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Ecran {
    #[default]
    Lancement = 0,
    Jeu = 1,
    Pause = 2,
    Panneau = 3,
}

#[repr(i32)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Cause {
    #[default]
    Aucune = 0,
    Touche = 1,
    Souris = 2,
    Manette = 3,
    PremierPlan = 4,
    SansPremierPlan = 5,
}

#[repr(i32)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Sorte {
    #[default]
    Partie = 0,
    Recommencer = 1,
    OuvertureRejouee = 2,
    Objet = 3,
    Rate = 4,
    Niveau = 5,
    Envol = 6,
    Retour = 7,
    Atterri = 8,
    Sobre = 9,
    Penombre = 10,
    Lumiere = 11,
    Fin = 12,
    Panneau = 13,
    Pause = 14,
    Reprise = 15,
    PlanPerdu = 16,
    Confort = 17,
    Definition = 18,
    Marche = 19,
    Erreur = 20,
    Coupure = 21,
    Taille = 22,
    PleinEcran = 23,
    Pose = 24,
    Anneau = 25,
}

#[derive(Clone, Debug, Default)]
pub struct Evenement {
    pub t: f64,
    pub jusqua: f64,
    pub sorte: Sorte,
    pub genre: i32,
    pub cause: Cause,
    pub avant: i32,
    pub n: u32,
    pub a: f32,
    pub b: f32,
}

impl Evenement {
    pub fn new() -> Self {
        Self {
            n: 1,
            ..Default::default()
        }
    }
}

#[derive(Clone, Debug, Default)]
pub struct Periode {
    pub t: f64,
    pub duree: f64,
    pub pire: f64,
    pub pause: f64,
    pub panneau: f64,
    pub ecran: Ecran,
    pub phase: i32,
    pub genre: i32,
    pub niveau: f32,
    pub sortie: f32,
    pub images: u32,
    pub en_jeu: u32,
    pub tard: u32,
    pub tard_mac: u32,
    pub coupures: u32,
    pub changements: u32,
    pub erreurs: u32,
    pub evenements: u32,
    pub allure_somme: f64,
    pub allure_moyenne: f64,
    pub allure_pas: u32,
    pub allure_pointe: f32,
    pub carte50: f64,
    pub carte95: f64,
    pub cpu50: f64,
    pub cpu95: f64,
    pub marche: i32,
    pub chaleur: i32,
    pub pleine: bool,
}

impl Periode {
    pub fn immobile(&self) -> bool {
        self.duree > 0.0
            && self.pause + self.panneau > 0.98 * self.duree
            && self.evenements == 0
            && self.erreurs == 0
    }
}

#[repr(C)]
#[derive(Clone, Debug)]
pub struct Chemin {
    pub mouvement: f64,
    pub section: u64,
    pub murs: u32,
    pub obstacles: u32,
    pub sorties_arene: u32,
    pub casses: u32,
    pub renvois_prise: u32,
    pub rates_prise: u32,
    pub attente_prise: f64,
    pub metres: f64,
    pub prise: f64,
}

impl Default for Chemin {
    fn default() -> Self {
        Self {
            mouvement: 0.,
            section: 0,
            murs: 0,
            obstacles: 0,
            sorties_arene: 0,
            casses: 0,
            renvois_prise: 0,
            rates_prise: 0,
            attente_prise: 0.,
            metres: 0.,
            prise: -1.,
        }
    }
}

impl Chemin {
    #[unsafe(export_name = "trip_chemin_objet_pris")]
    pub extern "C" fn objet_pris(&mut self, temps: f64) {
        self.prise = temps;
    }
    #[unsafe(export_name = "trip_chemin_boule")]
    pub extern "C" fn boule(&mut self, temps: f64, ratee: bool) {
        if self.prise < 0.0 || temps < self.prise {
            self.prise = -1.0;
            return;
        }
        if ratee {
            self.rates_prise += 1;
        } else {
            self.renvois_prise += 1;
        }
        self.attente_prise += temps - self.prise;
        self.prise = -1.0;
    }
}

#[derive(Clone, Debug)]
pub struct EnTete {
    pub version: String,
    pub commit: String,
    pub date: String,
    pub systeme: String,
    pub modele: String,
    pub ecran: String,
    pub vue: String,
    pub plein_ecran: String,
    pub image: String,
    pub horloge: String,
    pub souple: String,
    pub confort: String,
    pub periode: f64,
    pub avant: f64,
    pub nuanceurs: f64,
    pub pret: f64,
    pub premiere: f64,
    pub ligne_montree: bool,
}

impl Default for EnTete {
    fn default() -> Self {
        Self {
            periode: 1.0 / 60.0,
            nuanceurs: -1.0,
            pret: -1.0,
            premiere: -1.0,
            version: String::new(),
            commit: String::new(),
            date: String::new(),
            systeme: String::new(),
            modele: String::new(),
            ecran: String::new(),
            vue: String::new(),
            plein_ecran: String::new(),
            image: String::new(),
            horloge: String::new(),
            souple: String::new(),
            confort: String::new(),
            avant: 0.,
            ligne_montree: false,
        }
    }
}

pub fn fr(s: String) -> String {
    let mut out = s.into_bytes();
    for i in 1..out.len().saturating_sub(1) {
        if out[i] == b'.' && out[i - 1].is_ascii_digit() && out[i + 1].is_ascii_digit() {
            out[i] = b',';
        }
    }
    String::from_utf8(out).unwrap_or_default()
}

pub fn nom_genre(g: i32) -> &'static str {
    match g {
        1 => "Prisme",
        2 => "Dub",
        3 => "Enfer",
        _ => "sobre",
    }
}

pub fn nom_cause(c: Cause, pause: bool) -> &'static str {
    match c {
        Cause::Touche => "touche",
        Cause::Souris => {
            if pause {
                "bouton"
            } else {
                "clic"
            }
        }
        Cause::Manette => "manette",
        Cause::PremierPlan => "premier plan perdu",
        Cause::SansPremierPlan => "pas de premier plan au lancement",
        _ => "cause inconnue",
    }
}

pub fn nom_chaleur(c: i32) -> &'static str {
    match c {
        c if c <= 0 => "normale",
        1 => "tiède",
        2 => "forte",
        _ => "critique",
    }
}

pub fn dire(e: &Evenement) -> String {
    let niveaux = || fr(format!("niveau {:.1} -> {:.1}", e.a as f64, e.b as f64));
    let s: String = match e.sorte {
        Sorte::Partie => fr(format!("partie n° {}, ouverture", e.n)),
        Sorte::Recommencer => fr(format!(
            "recommencer ({}), partie n° {}",
            if e.cause == Cause::Touche {
                "touche R ou clavier".to_string()
            } else {
                nom_cause(e.cause, false).to_string()
            },
            e.n
        )),
        Sorte::OuvertureRejouee => fr(format!(
            "l'ouverture interrompue est rejouée, partie n° {}",
            e.n
        )),
        Sorte::Objet => format!("objet pris : {}, {}", nom_genre(e.genre), niveaux()),
        Sorte::Rate => {
            if e.genre != 0 {
                format!("raté en {}, {}", nom_genre(e.genre), niveaux())
            } else {
                "raté, sobre".to_string()
            }
        }
        Sorte::Niveau => format!(
            "changement de niveau : {}, {}",
            nom_genre(e.genre),
            niveaux()
        ),
        Sorte::Envol => format!("envol : {}", nom_genre(e.genre)),
        Sorte::Retour => format!("fin de l'envol, il redescend : {}", nom_genre(e.genre)),
        Sorte::Atterri => fr(format!("retour au sobre après l'envol, voyage n° {}", e.n)),
        Sorte::Sobre => format!("retour au sobre, trip défait : {}", nom_genre(e.genre)),
        Sorte::Penombre => "pénombre".to_string(),
        Sorte::Lumiere => "la lumière revient".to_string(),
        Sorte::Fin => "fin de la partie, il réintègre son corps".to_string(),
        Sorte::Panneau => "panneau de fin".to_string(),
        Sorte::Pause => format!("pause : {}", nom_cause(e.cause, true)),
        Sorte::Reprise => format!("reprise : {}", nom_cause(e.cause, true)),
        Sorte::PlanPerdu => {
            "premier plan perdu, le jeu était déjà arrêté ou passait en plein écran".to_string()
        }
        Sorte::Confort => {
            if e.a > 0.0 {
                "Confort allumé".to_string()
            } else {
                "Confort éteint".to_string()
            }
        }
        Sorte::Definition => {
            if e.a > 0.0 {
                "pleine définition (N)".to_string()
            } else {
                "définition normale (N)".to_string()
            }
        }
        Sorte::Marche => fr(format!(
            "changement de marche : {:.0} -> {:.0}",
            e.a as f64, e.b as f64
        )),
        Sorte::Erreur => {
            if e.n > 1 {
                fr(format!(
                    "erreurs de la carte : {} images perdues jusqu'à {:.1} s",
                    e.n, e.jusqua
                ))
            } else {
                "erreur de la carte : une image perdue".to_string()
            }
        }
        Sorte::Coupure => fr(format!(
            "coupure : {:.2} s sans image pendant le jeu",
            e.a as f64
        )),
        Sorte::Taille => fr(format!(
            "changement de taille de la fenêtre : {:.0} x {:.0} points",
            e.a as f64, e.b as f64
        )),
        Sorte::PleinEcran => {
            if e.a > 0.0 {
                "passage en plein écran".to_string()
            } else {
                "sortie du plein écran".to_string()
            }
        }
        Sorte::Pose => fr(format!(
            "pris en plein vol : il quitte {} et se pose dans {}, niveau {:.1}",
            nom_genre(e.avant),
            nom_genre(e.genre),
            e.b as f64
        )),
        Sorte::Anneau => fr(format!(
            "guirlande d'anneaux complète : {} pris en {}, niveau {:.1}",
            e.n,
            nom_genre(e.genre),
            e.b as f64
        )),
    };
    fr(format!("{:.1} s : {}", e.t, s))
}

pub fn ou(p: &Periode) -> String {
    if p.ecran == Ecran::Lancement {
        return "lancement".to_string();
    }
    if p.ecran == Ecran::Pause {
        return "pause".to_string();
    }
    if p.ecran == Ecran::Panneau {
        return "fin (panneau)".to_string();
    }
    if p.sortie < 1.0 {
        return "ouverture".to_string();
    }
    match p.phase {
        PHASE_MONTEE => format!(
            "{} {}",
            nom_genre(p.genre),
            fr(format!("niveau {:.1}", p.niveau as f64))
        ),
        PHASE_ENVOL => format!("envol {}", nom_genre(p.genre)),
        PHASE_RETOUR => format!("retour {}", nom_genre(p.genre)),
        PHASE_PENOMBRE => "pénombre".to_string(),
        PHASE_FIN => "fin".to_string(),
        _ => "sobre".to_string(),
    }
}

pub fn dire_periode(p: &Periode, plusieurs: bool) -> String {
    let mut s = fr(format!(
        "{:.1} s : {} ; images présentées {} (en jeu {}) ; en retard {}",
        p.t,
        ou(p),
        p.images,
        p.en_jeu,
        p.tard
    ));
    if p.tard_mac != 0 {
        s.push_str(&fr(format!(" (partie tard : {})", p.tard_mac)));
    }
    s.push_str(&fr(format!(
        " ; pire intervalle {:.1} ms ; carte {:.1} / {:.1} ms ; processeur {:.1} / {:.1} ms ; ",
        1000.0 * p.pire,
        p.carte50,
        p.carte95,
        p.cpu50,
        p.cpu95
    )));
    if p.pleine {
        s.push_str("pleine définition");
    } else {
        s.push_str(&fr(format!(
            "marche {}, changements {}",
            p.marche, p.changements
        )));
    }
    s.push_str(&fr(format!(
        " ; erreurs de la carte {} ; en pause {:.1} s",
        p.erreurs, p.pause
    )));
    if p.panneau > 0.05 {
        s.push_str(&fr(format!(" ; au panneau de fin {:.1} s", p.panneau)));
    }
    if p.coupures != 0 {
        s.push_str(&fr(format!(" ; coupures {}", p.coupures)));
    }
    if p.allure_pas != 0 {
        s.push_str(&fr(format!(
            " ; allure moyenne {:.1} m/s, pointe {:.1} m/s",
            p.allure_moyenne, p.allure_pointe as f64
        )));
    }
    s.push_str(" ; chaleur ");
    s.push_str(nom_chaleur(p.chaleur));
    if plusieurs {
        s.push_str(&fr(format!(
            " ; cette ligne couvre {:.0} s sans jouer",
            p.duree
        )));
    }
    s
}

#[derive(Clone, Debug, Default)]
pub struct Seance {
    pub tete: EnTete,
    pub chemin: Chemin,
    pub fermee: String,
    pub date_fin: String,
    pub t0: f64,
    pub montrees: u32,
    pub erreurs: u32,
    pub suite_erreurs: u32,
    pub erreurs_textures: u32,
    pub sans_heure: u32,
    pub sautees: u32,
    dernier: f64,
    debut_periode: f64,
    ecran: Ecran,
    jouee: f64,
    pause: f64,
    panneau: f64,
    lancement: f64,
    temps_pleine: f64,
    temps_marche: [f64; 10],
    connus: bool,
    confort: bool,
    pleine: bool,
    plein_ecran: bool,
    marche: i32,
    changements: u32,
    largeur: f64,
    hauteur: f64,
    p: Periode,
    total: Periode,
    repartition: [u32; 6],
    carte: Vec<f64>,
    cpu: Vec<f64>,
    erreurs_vues: u32,
    chaleur_max: i32,
    phase: i32,
    genre: i32,
    niveau: f32,
    palier: f32,
    dernier_pas: f64,
    sans_trip: f64,
    premier_trip: bool,
    vols: Vec<f64>,
    paliers: Vec<f64>,
    anneaux_pris: u32,
    anneaux_manques: u32,
    poussees: u32,
    parties: u32,
    objets: [u32; 4],
    envols: [u32; 4],
    renvois: [u32; 4],
    rates: [u32; 4],
    niveau_max: [f32; 4],
    periodes: Vec<Periode>,
    periodes_oubliees: usize,
    evenements: VecDeque<Evenement>,
    evenements_oublies: usize,
}

impl Seance {
    pub fn new(t: f64) -> Self {
        Self {
            t0: t,
            dernier: t,
            debut_periode: t,
            p: Periode {
                sortie: 1.0,
                ..Default::default()
            },
            phase: PHASE_SOBRE,
            dernier_pas: -1.0,
            ..Default::default()
        }
    }
    fn rang(g: i32) -> usize {
        (g.clamp(0, 3)) as usize
    }
    fn part(v: &mut [f64], q: f64) -> f64 {
        if v.is_empty() {
            return 0.0;
        }
        let k = std::cmp::min(v.len() - 1, (q * v.len() as f64) as usize);
        *v.select_nth_unstable_by(k, f64::total_cmp).1
    }
    fn noter(&mut self, t: f64, sorte: Sorte, genre: i32, cause: Cause, a: f32, b: f32) -> usize {
        if self.evenements.len() >= K_EVENEMENTS_MAX {
            for _ in 0..K_EVENEMENTS_MAX / 10 {
                self.evenements.pop_front();
            }
            self.evenements_oublies += K_EVENEMENTS_MAX / 10;
        }
        self.p.evenements += 1;
        let idx = self.evenements.len();
        self.evenements.push_back(Evenement {
            t: t - self.t0,
            jusqua: t - self.t0,
            sorte,
            genre,
            cause,
            avant: 0,
            n: 1,
            a,
            b,
        });
        idx
    }
    #[unsafe(export_name = "trip_journal_avancer")]
    pub extern "C" fn avancer(&mut self, t: f64) {
        let dt = (t - self.dernier).max(0.0);
        self.dernier = self.dernier.max(t);
        match self.ecran {
            Ecran::Jeu => {
                self.jouee += dt;
                if self.pleine {
                    self.temps_pleine += dt;
                } else {
                    self.temps_marche[self.marche.clamp(0, 9) as usize] += dt;
                }
            }
            Ecran::Pause => {
                self.pause += dt;
                self.p.pause += dt;
            }
            Ecran::Panneau => {
                self.panneau += dt;
                self.p.panneau += dt;
            }
            _ => self.lancement += dt,
        }
    }
    #[unsafe(export_name = "trip_journal_situation")]
    pub extern "C" fn situation(&mut self, t: f64, e: Ecran, cause: Cause) {
        self.avancer(t);
        if e == self.ecran {
            return;
        }
        if e == Ecran::Pause {
            self.noter(t, Sorte::Pause, 0, cause, 0.0, 0.0);
        } else if self.ecran == Ecran::Pause && e == Ecran::Jeu {
            self.noter(t, Sorte::Reprise, 0, cause, 0.0, 0.0);
        } else if e == Ecran::Panneau {
            self.noter(t, Sorte::Panneau, 0, Cause::Aucune, 0.0, 0.0);
        }
        self.ecran = e;
    }
    #[unsafe(export_name = "trip_journal_ecran")]
    pub extern "C" fn ecran(&self) -> Ecran {
        self.ecran
    }
    #[allow(clippy::too_many_arguments)]
    #[unsafe(export_name = "trip_journal_reglages")]
    pub extern "C" fn reglages(
        &mut self,
        t: f64,
        confort: bool,
        pleine: bool,
        marche: i32,
        changements: u32,
        largeur: f64,
        hauteur: f64,
        plein_ecran: bool,
    ) {
        if self.connus {
            if confort != self.confort {
                self.noter(
                    t,
                    Sorte::Confort,
                    0,
                    Cause::Aucune,
                    confort as i32 as f32,
                    0.0,
                );
            }
            if pleine != self.pleine {
                self.noter(
                    t,
                    Sorte::Definition,
                    0,
                    Cause::Aucune,
                    pleine as i32 as f32,
                    0.0,
                );
            }
            if changements != self.changements {
                let d = changements.wrapping_sub(self.changements);
                self.p.changements = self.p.changements.wrapping_add(d);
                self.total.changements = self.total.changements.wrapping_add(d);
                self.noter(
                    t,
                    Sorte::Marche,
                    0,
                    Cause::Aucune,
                    self.marche as f32,
                    marche as f32,
                );
            }
            if largeur != self.largeur || hauteur != self.hauteur {
                if let Some(last) = self.evenements.back() {
                    if last.sorte == Sorte::Taille && t - self.t0 - last.jusqua < 1.0 {
                        if let Some(e) = self.evenements.back_mut() {
                            e.a = largeur as f32;
                            e.b = hauteur as f32;
                            e.jusqua = t - self.t0;
                        }
                    } else {
                        self.noter(
                            t,
                            Sorte::Taille,
                            0,
                            Cause::Aucune,
                            largeur as f32,
                            hauteur as f32,
                        );
                    }
                } else {
                    self.noter(
                        t,
                        Sorte::Taille,
                        0,
                        Cause::Aucune,
                        largeur as f32,
                        hauteur as f32,
                    );
                }
            }
            if plein_ecran != self.plein_ecran {
                self.noter(
                    t,
                    Sorte::PleinEcran,
                    0,
                    Cause::Aucune,
                    plein_ecran as i32 as f32,
                    0.0,
                );
            }
        }
        if pleine != self.pleine || marche != self.marche {
            self.avancer(t);
        }
        self.connus = true;
        self.confort = confort;
        self.pleine = pleine;
        self.marche = marche;
        self.changements = changements;
        self.largeur = largeur;
        self.hauteur = hauteur;
        self.plein_ecran = plein_ecran;
    }
    #[unsafe(export_name = "trip_journal_image")]
    pub extern "C" fn image(
        &mut self,
        t: f64,
        ecart: f64,
        carte: f64,
        en_jeu: bool,
        tard: bool,
        tard_mac: bool,
    ) {
        self.p.images += 1;
        self.total.images += 1;
        self.carte.push(1000.0 * carte);
        if ecart <= 0.0 || !en_jeu {
            return;
        }
        self.p.pire = self.p.pire.max(ecart);
        self.total.pire = self.total.pire.max(ecart);
        if ecart > K_COUPURE {
            self.p.coupures += 1;
            self.total.coupures += 1;
            self.noter(t, Sorte::Coupure, 0, Cause::Aucune, ecart as f32, 0.0);
            return;
        }
        self.p.en_jeu += 1;
        self.total.en_jeu += 1;
        self.p.tard += tard as u32;
        self.total.tard += tard as u32;
        self.p.tard_mac += tard_mac as u32;
        self.total.tard_mac += tard_mac as u32;
        let mut k = 0usize;
        while k < K_BORNES.len() && ecart > K_BORNES[k] {
            k += 1;
        }
        self.repartition[k] += 1;
    }
    #[unsafe(export_name = "trip_journal_processeur")]
    pub extern "C" fn processeur(&mut self, s: f64) {
        self.cpu.push(1000.0 * s);
    }
    #[unsafe(export_name = "trip_journal_perdues")]
    pub extern "C" fn perdues(&mut self, t: f64, total: u32) {
        if total <= self.erreurs_vues {
            return;
        }
        let n = total - self.erreurs_vues;
        self.erreurs_vues = total;
        self.p.erreurs += n;
        // Recherche des 8 derniers événements, comme le C++ : itération inverse bornée.
        for i in (0..self.evenements.len()).rev().take(8) {
            if self.evenements[i].sorte == Sorte::Erreur {
                if t - self.t0 - self.evenements[i].jusqua > 2.0 {
                    break;
                }
                self.evenements[i].n += n;
                self.evenements[i].jusqua = t - self.t0;
                return;
            }
        }
        let idx = self.noter(t, Sorte::Erreur, 0, Cause::Aucune, 0.0, 0.0);
        self.evenements[idx].n = n;
    }
    #[unsafe(export_name = "trip_journal_partie")]
    pub extern "C" fn partie(&mut self, t: f64, numero: u32, cause: Cause, rejouee: bool) {
        let sorte = if rejouee {
            Sorte::OuvertureRejouee
        } else if numero > 1 {
            Sorte::Recommencer
        } else {
            Sorte::Partie
        };
        let idx = self.noter(t, sorte, 0, cause, 0.0, 0.0);
        self.evenements[idx].n = numero;
        self.parties = numero;
        self.phase = PHASE_SOBRE;
        self.genre = 0;
        self.niveau = 0.0;
        self.palier = 0.0;
        self.dernier_pas = -1.0;
    }
    #[unsafe(export_name = "trip_journal_objet")]
    pub extern "C" fn objet(&mut self, t: f64, genre: i32, niveau: f32) {
        self.premier_trip = true;
        self.objets[Self::rang(genre)] += 1;
        self.noter(t, Sorte::Objet, genre, Cause::Aucune, self.niveau, niveau);
        self.niveau = niveau;
    }
    #[unsafe(export_name = "trip_journal_rate")]
    pub extern "C" fn rate(&mut self, t: f64, genre: i32, niveau: f32) {
        self.rates[Self::rang(genre)] += 1;
        self.noter(t, Sorte::Rate, genre, Cause::Aucune, self.niveau, niveau);
        self.niveau = niveau;
    }
    #[unsafe(export_name = "trip_journal_renvoi")]
    pub extern "C" fn renvoi(&mut self, _t: f64, genre: i32, _niveau: f32) {
        self.renvois[Self::rang(genre)] += 1;
    }
    #[unsafe(export_name = "trip_journal_anneau")]
    pub extern "C" fn anneau(&mut self, t: f64, genre: i32, niveau: f32, fin_guirlande: bool) {
        self.anneaux_pris += 1;
        self.poussees += 1;
        if fin_guirlande {
            let idx = self.noter(t, Sorte::Anneau, genre, Cause::Aucune, 0.0, niveau);
            self.evenements[idx].n = 4;
        }
    }
    #[unsafe(export_name = "trip_journal_anneau_manque")]
    pub extern "C" fn anneau_manque(&mut self, _t: f64, _genre: i32, _niveau: f32) {
        self.anneaux_manques += 1;
    }
    #[unsafe(export_name = "trip_journal_allure")]
    pub extern "C" fn allure(&mut self, vitesse_cm_s: f64) {
        self.p.allure_somme += vitesse_cm_s;
        self.p.allure_pas += 1;
        self.p.allure_pointe = self.p.allure_pointe.max(vitesse_cm_s as f32);
    }
    #[unsafe(export_name = "trip_journal_pas")]
    pub extern "C" fn pas(&mut self, t: f64, e: &Etat) {
        let g = e.genre;
        if self.dernier_pas >= 0.0 && self.premier_trip && g == 0 {
            self.sans_trip += (t - self.dernier_pas).max(0.0);
        }
        self.dernier_pas = t;
        if g != 0 {
            self.premier_trip = true;
        }
        if g != 0 {
            let r = Self::rang(g);
            self.niveau_max[r] = self.niveau_max[r].max(e.niveau);
        }
        let pose = self.phase == PHASE_ENVOL && e.phase == PHASE_MONTEE && e.avant != GENRE_AUCUN;
        if pose {
            let idx = self.noter(t, Sorte::Pose, g, Cause::Aucune, 0.0, e.niveau);
            self.evenements[idx].avant = e.avant;
        }
        if e.palier != self.palier && !pose {
            self.paliers.push(t - self.t0);
            let gg = if g != 0 { g } else { self.genre };
            if gg != 0 {
                self.noter(t, Sorte::Niveau, gg, Cause::Aucune, self.palier, e.palier);
            }
        }
        self.palier = e.palier;
        if e.phase != self.phase {
            if e.phase == PHASE_ENVOL {
                self.envols[Self::rang(g)] += 1;
                self.vols.push(t - self.t0);
                self.noter(t, Sorte::Envol, g, Cause::Aucune, 0.0, 0.0);
            } else if e.phase == PHASE_RETOUR {
                self.noter(t, Sorte::Retour, g, Cause::Aucune, 0.0, 0.0);
            } else if self.phase == PHASE_RETOUR {
                let idx = self.noter(t, Sorte::Atterri, 0, Cause::Aucune, 0.0, 0.0);
                self.evenements[idx].n = e.voyages as u32;
            } else if self.phase == PHASE_MONTEE {
                self.noter(t, Sorte::Sobre, self.genre, Cause::Aucune, 0.0, 0.0);
            } else if e.phase == PHASE_PENOMBRE {
                self.noter(t, Sorte::Penombre, 0, Cause::Aucune, 0.0, 0.0);
            } else if self.phase == PHASE_PENOMBRE && e.phase == PHASE_SOBRE {
                self.noter(t, Sorte::Lumiere, 0, Cause::Aucune, 0.0, 0.0);
            }
            if e.phase == PHASE_FIN {
                self.noter(t, Sorte::Fin, 0, Cause::Aucune, 0.0, 0.0);
            }
        }
        self.phase = e.phase;
        self.niveau = e.niveau;
        if g != 0 {
            self.genre = g;
        }
        self.p.phase = e.phase;
        self.p.genre = g;
        self.p.niveau = e.niveau;
        self.p.sortie = e.sortie;
    }
    #[unsafe(export_name = "trip_journal_premier_plan_perdu")]
    pub extern "C" fn premier_plan_perdu(&mut self, t: f64) {
        self.noter(t, Sorte::PlanPerdu, 0, Cause::Aucune, 0.0, 0.0);
    }
    #[unsafe(export_name = "trip_journal_ligne")]
    pub extern "C" fn ligne(&mut self, t: f64, chaleur: i32) {
        self.avancer(t);
        let mut p = self.p.clone();
        p.t = t - self.t0;
        p.duree = t - self.debut_periode;
        p.ecran = self.ecran;
        p.marche = self.marche;
        p.pleine = self.pleine;
        p.chaleur = chaleur;
        self.chaleur_max = self.chaleur_max.max(chaleur);
        p.carte50 = Self::part(&mut self.carte, 0.5);
        p.carte95 = Self::part(&mut self.carte, 0.95);
        p.cpu50 = Self::part(&mut self.cpu, 0.5);
        p.cpu95 = Self::part(&mut self.cpu, 0.95);
        p.allure_moyenne = if p.allure_pas != 0 {
            p.allure_somme / p.allure_pas as f64 / 100.0
        } else {
            0.0
        };
        p.allure_pointe /= 100.0f32;
        let garde = self.p.clone();
        self.p = Periode::default();
        self.p.phase = garde.phase;
        self.p.genre = garde.genre;
        self.p.niveau = garde.niveau;
        self.p.sortie = garde.sortie;
        self.carte.clear();
        self.cpu.clear();
        self.debut_periode = t;
        let mut calmes = 0usize;
        while calmes < self.periodes.len()
            && calmes < K_IMMOBILES
            && self.periodes[self.periodes.len() - 1 - calmes].immobile()
        {
            calmes += 1;
        }
        if p.immobile() && calmes == K_IMMOBILES {
            let d = self.periodes.last_mut().unwrap();
            d.t = p.t;
            d.duree += p.duree;
            d.pause += p.pause;
            d.panneau += p.panneau;
            d.images += p.images;
            d.chaleur = d.chaleur.max(chaleur);
            d.allure_somme += p.allure_somme;
            d.allure_pas += p.allure_pas;
            d.allure_pointe = d.allure_pointe.max(p.allure_pointe);
            d.allure_moyenne = if d.allure_pas != 0 {
                d.allure_somme / d.allure_pas as f64 / 100.0
            } else {
                0.0
            };
            return;
        }
        self.periodes.push(p);
        if self.periodes.len() > K_PERIODES_MAX {
            self.periodes.drain(..K_PERIODES_MAX / 10);
            self.periodes_oubliees += K_PERIODES_MAX / 10;
        }
    }
    pub fn texte(&self) -> String {
        let total_duree = self.dernier - self.t0;
        let dit = |s: &str| {
            if s.is_empty() {
                "inconnu".to_string()
            } else {
                s.to_string()
            }
        };
        let mut h = format!("{} : journal de séance\n", TRIP_NOM);
        let l = |h: &mut String, s: String| {
            h.push_str(&s);
            h.push('\n');
        };
        l(&mut h, format!("version : {}", dit(&self.tete.version)));
        l(
            &mut h,
            format!("commit de la construction : {}", dit(&self.tete.commit)),
        );
        l(&mut h, format!("début : {}", dit(&self.tete.date)));
        l(&mut h, format!("macOS : {}", dit(&self.tete.systeme)));
        l(&mut h, format!("Mac : {}", dit(&self.tete.modele)));
        l(&mut h, format!("écran : {}", dit(&self.tete.ecran)));
        l(
            &mut h,
            format!("vue du jeu au départ : {}", dit(&self.tete.vue)),
        );
        l(
            &mut h,
            format!("plein écran au départ : {}", dit(&self.tete.plein_ecran)),
        );
        l(
            &mut h,
            format!("image du jeu au plafond : {}", dit(&self.tete.image)),
        );
        l(&mut h, format!("image souple : {}", dit(&self.tete.souple)));
        l(
            &mut h,
            format!("Confort au départ : {}", dit(&self.tete.confort)),
        );
        l(
            &mut h,
            "instants : en secondes depuis l'ouverture de la fenêtre".to_string(),
        );
        l(
            &mut h,
            fr(format!(
                "image en retard : pendant le jeu, montrée plus de {:.1} ms après la précédente (une fois et demie la période de l'écran), la mesure de l'image souple ; « partie tard » : le Mac était occupé, moins de pixels n'y changerait rien",
                1500.0 * self.tete.periode
            )),
        );
        l(
            &mut h,
            format!("heure d'affichage : {}", dit(&self.tete.horloge)),
        );
        l(
            &mut h,
            "carte et processeur : médiane / 95 % des images, en millisecondes".to_string(),
        );
        l(
            &mut h,
            "séance sans ligne « fin de la séance » : elle est en cours, ou le jeu a été coupé net"
                .to_string(),
        );
        h.push_str("\n[lancement]\n");
        if self.tete.premiere >= 0.0 {
            l(
                &mut h,
                fr(format!(
                    "du départ du processus à la première image du jeu : {:.2} s",
                    self.tete.avant + self.tete.premiere
                )),
            );
        } else {
            l(
                &mut h,
                "du départ du processus à la première image du jeu : pas encore d'image"
                    .to_string(),
            );
        }
        l(
            &mut h,
            fr(format!(
                "du départ du processus à la fenêtre : {:.2} s",
                self.tete.avant
            )),
        );
        if self.tete.nuanceurs >= 0.0 {
            l(
                &mut h,
                fr(format!(
                    "préparation des nuanceurs : {:.2} s",
                    self.tete.nuanceurs
                )),
            );
        } else {
            l(&mut h, "préparation des nuanceurs : pas finie".to_string());
        }
        l(
            &mut h,
            format!(
                "ligne d'attente montrée : {}",
                if self.tete.ligne_montree {
                    "oui"
                } else {
                    "non"
                }
            ),
        );
        h.push_str("\n[bilan]\n");
        l(
            &mut h,
            format!("dernier enregistrement : {}", dit(&self.date_fin)),
        );
        l(&mut h, fr(format!("durée totale : {:.1} s", total_duree)));
        l(&mut h, fr(format!("durée jouée : {:.1} s", self.jouee)));
        l(&mut h, fr(format!("durée en pause : {:.1} s", self.pause)));
        l(
            &mut h,
            fr(format!("durée au panneau de fin : {:.1} s", self.panneau)),
        );
        l(
            &mut h,
            fr(format!("durée du lancement : {:.1} s", self.lancement)),
        );
        l(&mut h, fr(format!("parties : {}", self.parties)));
        for g in 1..4 {
            let r = Self::rang(g);
            l(
                &mut h,
                format!(
                    "{} {}",
                    nom_genre(g),
                    fr(format!(
                        ": objets pris {}, plus haut niveau {:.1}, envols {}, renvois {}, ratés {}",
                        self.objets[r],
                        self.niveau_max[r] as f64,
                        self.envols[r],
                        self.renvois[r],
                        self.rates[r]
                    ))
                ),
            );
        }
        {
            let mut v = fr(format!("vols : {}", self.vols.len()));
            if self.vols.len() >= 2 {
                v.push_str(", écarts entre deux vols :");
                for i in 1..self.vols.len() {
                    v.push_str(&fr(format!(
                        "{} {:.1} s",
                        if i > 1 { ";" } else { "" },
                        self.vols[i] - self.vols[i - 1]
                    )));
                }
            } else if self.vols.len() == 1 {
                v.push_str(", aucun écart entre deux vols");
            }
            l(&mut h, v);
            if self.paliers.len() >= 2 {
                let mut ecarts: Vec<f64> = (1..self.paliers.len())
                    .map(|i| self.paliers[i] - self.paliers[i - 1])
                    .collect();
                ecarts.sort_by(|a, b| a.partial_cmp(b).unwrap_or(std::cmp::Ordering::Equal));
                let med = if ecarts.len() % 2 == 1 {
                    ecarts[ecarts.len() / 2]
                } else {
                    (ecarts[ecarts.len() / 2 - 1] + ecarts[ecarts.len() / 2]) / 2.0
                };
                l(
                    &mut h,
                    fr(format!(
                        "changements de niveau : {}, écart médian {:.1} s",
                        self.paliers.len(),
                        med
                    )),
                );
            } else {
                l(
                    &mut h,
                    fr(format!(
                        "changements de niveau : {}, pas d'écart",
                        self.paliers.len()
                    )),
                );
            }
            l(
                &mut h,
                fr(format!(
                    "anneaux : {} pris, {} manqués, {} poussées",
                    self.anneaux_pris, self.anneaux_manques, self.poussees
                )),
            );
            let venus = self.anneaux_pris + self.anneaux_manques;
            l(
                &mut h,
                fr(format!(
                    "anneaux pris sur anneaux venus : {} sur {} ({:.1} %)",
                    self.anneaux_pris,
                    venus,
                    if venus != 0 {
                        100.0 * self.anneaux_pris as f64 / venus as f64
                    } else {
                        0.0
                    }
                )),
            );
            l(
                &mut h,
                fr(format!("mètres parcourus : {:.1} m", self.chemin.metres)),
            );
            l(
                &mut h,
                fr(format!(
                    "secondes sans trip après le premier : {:.1} s",
                    self.sans_trip
                )),
            );
        }
        let rv: u32 = self.renvois.iter().sum();
        let rt: u32 = self.rates.iter().sum();
        l(
            &mut h,
            fr(format!(
                "sobre : renvois {}, ratés {}",
                self.renvois[0], self.rates[0]
            )),
        );
        l(&mut h, fr(format!("renvois : {}", rv)));
        l(&mut h, fr(format!("ratés : {}", rt)));
        l(
            &mut h,
            fr(format!(
                "boules renvoyées : {:.1} %",
                if rv + rt != 0 {
                    100.0 * rv as f64 / (rv + rt) as f64
                } else {
                    0.0
                }
            )),
        );
        let apres = self.chemin.renvois_prise + self.chemin.rates_prise;
        let mut apres_ligne = fr(format!(
            "première boule après une prise : renvoyée {}, ratée {}",
            self.chemin.renvois_prise, self.chemin.rates_prise
        ));
        if apres != 0 {
            apres_ligne.push_str(&fr(format!(
                ", arrivée {:.1} s après en moyenne",
                self.chemin.attente_prise / apres as f64
            )));
        }
        l(&mut h, apres_ligne);
        l(
            &mut h,
            fr(format!(
                "demi-tours de la boule : mur {}, obstacle {}, tirs sortis de l’arène {}",
                self.chemin.murs, self.chemin.obstacles, self.chemin.sorties_arene
            )),
        );
        l(
            &mut h,
            fr(format!("obstacles cassés : {}", self.chemin.casses)),
        );
        l(
            &mut h,
            fr(format!(
                "temps en mouvement : {:.0} s",
                self.chemin.mouvement
            )),
        );
        l(
            &mut h,
            fr(format!(
                "section la plus lointaine : {}",
                self.chemin.section
            )),
        );
        l(
            &mut h,
            fr(format!(
                "images présentées : {}, dont {} pendant le jeu",
                std::cmp::max(self.montrees, self.total.images),
                self.total.en_jeu
            )),
        );
        l(
            &mut h,
            fr(format!(
                "images en retard : {} ({:.2} % des images du jeu), dont parties tard {}",
                self.total.tard,
                100.0 * self.total.tard as f64 / std::cmp::max(1, self.total.en_jeu) as f64,
                self.total.tard_mac
            )),
        );
        l(
            &mut h,
            fr(format!(
                "pire intervalle pendant le jeu : {:.1} ms",
                1000.0 * self.total.pire
            )),
        );
        l(
            &mut h,
            fr(format!(
                "intervalles pendant le jeu : jusqu'à 17 ms {} ; 20 ms {} ; 25 ms {} ; 33,5 ms {} ; 50 ms {} ; au-delà {}",
                self.repartition[0],
                self.repartition[1],
                self.repartition[2],
                self.repartition[3],
                self.repartition[4],
                self.repartition[5]
            )),
        );
        l(
            &mut h,
            fr(format!(
                "coupures de plus d'un quart de seconde pendant le jeu, hors du compte des retards : {}",
                self.total.coupures
            )),
        );
        l(
            &mut h,
            fr(format!(
                "tours d'écran sans dessin, la carte n'avait pas fini les images d'avant : {}",
                self.sautees
            )),
        );
        l(
            &mut h,
            fr(format!(
                "images dont l'écran n'a pas dit l'heure : {}",
                self.sans_heure
            )),
        );
        {
            let mut m = "temps de jeu à chaque marche :".to_string();
            let mut vide = true;
            for (i, v) in self.temps_marche.iter().enumerate() {
                if *v > 0.0 {
                    m.push_str(&fr(format!(
                        "{} marche {} {:.1} s",
                        if vide { "" } else { " ;" },
                        i,
                        v
                    )));
                    vide = false;
                }
            }
            if self.temps_pleine > 0.0 {
                m.push_str(&fr(format!(
                    "{} pleine définition {:.1} s",
                    if vide { "" } else { " ;" },
                    self.temps_pleine
                )));
                vide = false;
            }
            l(&mut h, if vide { m + " rien" } else { m });
        }
        l(
            &mut h,
            fr(format!(
                "changements de marche : {}",
                self.total.changements
            )),
        );
        l(
            &mut h,
            fr(format!(
                "erreurs de la carte : {} images perdues, plus longue série {} ; textures à refaire {}",
                self.erreurs, self.suite_erreurs, self.erreurs_textures
            )),
        );
        l(
            &mut h,
            format!("chaleur du Mac au pire : {}", nom_chaleur(self.chaleur_max)),
        );
        let fin = if self.fermee.is_empty() {
            String::new()
        } else {
            format!(
                "\nfin de la séance : {}, {}\n",
                self.fermee,
                dit(&self.date_fin)
            )
        };
        let mut lp: Vec<String> = Vec::new();
        let mut np = 0usize;
        for p in &self.periodes {
            lp.push(format!("{}\n", dire_periode(p, p.duree > 15.0)));
            np += lp.last().unwrap().len();
        }
        let mut le: Vec<String> = Vec::new();
        let mut ne = 0usize;
        for e in &self.evenements {
            le.push(format!("{}\n", dire(e)));
            ne += le.last().unwrap().len();
        }
        let reste =
            K_TAILLE_MAX.saturating_sub(std::cmp::min(K_TAILLE_MAX, h.len() + fin.len() + 600));
        let pour_p = std::cmp::min(
            np,
            std::cmp::max(reste / 2, reste.saturating_sub(std::cmp::min(reste, ne))),
        );
        let derniers = |v: &Vec<String>, place: usize, oublies: &mut usize| -> String {
            let mut k = v.len();
            let mut n = 0usize;
            while k > 0 && n + v[k - 1].len() <= place {
                n += v[k - 1].len();
                k -= 1;
            }
            *oublies += k;
            let mut s = String::with_capacity(n);
            for item in &v[k..] {
                s.push_str(item);
            }
            s
        };
        let mut op = self.periodes_oubliees;
        let mut oe = self.evenements_oublies;
        let tp = derniers(&lp, pour_p, &mut op);
        let te = derniers(
            &le,
            reste.saturating_sub(std::cmp::min(reste, tp.len())),
            &mut oe,
        );
        h.push_str("\n[toutes les dix secondes]\n");
        if op != 0 {
            l(
                &mut h,
                fr(format!(
                    "lignes plus anciennes, comptées seulement dans le bilan : {}",
                    op
                )),
            );
        }
        h.push_str(&tp);
        h.push_str("\n[évènements]\n");
        if oe != 0 {
            l(
                &mut h,
                fr(format!("évènements plus anciens, non détaillés : {}", oe)),
            );
        }
        h.push_str(&te);
        h.push_str(&fin);
        h
    }
    pub fn evenements(&self) -> &VecDeque<Evenement> {
        &self.evenements
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn a(s: &str, m: &str) -> bool {
        s.contains(m)
    }
    fn compte(s: &str, m: &str) -> usize {
        s.matches(m).count()
    }
    fn etat(genre: i32, phase: i32, niveau: f32, palier: f32) -> Etat {
        Etat {
            genre,
            phase,
            niveau,
            palier,
            sortie: 1.0,
            ..Default::default()
        }
    }

    #[test]
    fn petite_seance_comptage() {
        let mut s = Seance::new(100.0);
        s.situation(101.0, Ecran::Jeu, Cause::Aucune);
        s.partie(101.0, 1, Cause::Aucune, false);
        s.reglages(101.0, false, false, 0, 0, 1710.0, 1107.0, true);
        let mut t = 101.0;
        let p = 1.0 / 60.0;
        for i in 0..600 {
            let e = if i == 100 {
                2.0 * p
            } else if i == 200 {
                3.0 * p
            } else if i == 300 {
                0.4
            } else {
                p
            };
            t += e;
            s.image(
                t,
                if i == 0 { 0.0 } else { e },
                0.006,
                true,
                e > 1.5 * p,
                i == 100,
            );
            s.processeur(0.0005);
        }
        s.objet(t, 1, 1.0);
        s.pas(t, &etat(1, PHASE_MONTEE, 1.0, 1.0));
        s.renvoi(t, 1, 1.5);
        s.pas(t, &etat(1, PHASE_MONTEE, 1.5, 1.0));
        s.rate(t, 1, 1.0);
        s.pas(t, &etat(1, PHASE_MONTEE, 1.0, 1.0));
        s.situation(111.0, Ecran::Pause, Cause::PremierPlan);
        s.situation(114.0, Ecran::Jeu, Cause::Touche);
        s.reglages(115.0, true, true, 0, 0, 1710.0, 1107.0, true);
        s.avancer(116.0);
        s.reglages(116.0, true, false, 2, 1, 1280.0, 720.0, false);
        s.perdues(116.0, 1);
        s.perdues(117.0, 3);
        s.perdues(125.0, 4);
        s.avancer(126.0);
        s.date_fin = "24/12/2026 04:00:00".to_string();
        let x = s.texte();
        assert!(a(&x, "images présentées : 600, dont 598 pendant le jeu"));
        assert!(a(&x, "images en retard : 2 (0,33 %"));
        assert!(a(&x, "dont parties tard 1"));
        assert!(a(
            &x,
            "coupures de plus d'un quart de seconde pendant le jeu, hors du compte des retards : 1"
        ));
        assert!(a(
            &x,
            "jusqu'à 17 ms 596 ; 20 ms 0 ; 25 ms 0 ; 33,5 ms 1 ; 50 ms 1 ; au-delà 0"
        ));
        assert!(
            a(&x, "durée totale : 26,0 s")
                && a(&x, "durée jouée : 22,0 s")
                && a(&x, "durée en pause : 3,0 s")
                && a(&x, "durée du lancement : 1,0 s")
        );
        assert!(a(
            &x,
            "marche 0 11,0 s ; marche 2 10,0 s ; pleine définition 1,0 s"
        ));
        assert!(a(
            &x,
            "Prisme : objets pris 1, plus haut niveau 1,5, envols 0, renvois 1, ratés 1"
        ));
        assert!(a(&x, "objet pris : Prisme, niveau 0,0 -> 1,0"));
        assert!(a(&x, "raté en Prisme, niveau 1,5 -> 1,0"));
        assert!(a(&x, "11,0 s : pause : premier plan perdu"));
        assert!(a(&x, "14,0 s : reprise : touche"));
        assert!(
            a(&x, "Confort allumé")
                && a(&x, "pleine définition (N)")
                && a(&x, "changement de marche : 0 -> 2")
        );
        assert!(a(&x, "fenêtre : 1280 x 720 points"));
        assert!(a(
            &x,
            "16,0 s : erreurs de la carte : 3 images perdues jusqu'à 17,0 s"
        ));
        assert!(a(&x, "25,0 s : erreur de la carte : une image perdue"));
        assert!(!a(&x, "\nfin de la séance :"));
        s.fermee = "fenêtre fermée".to_string();
        assert!(
            s.texte()
                .ends_with("\nfin de la séance : fenêtre fermée, 24/12/2026 04:00:00\n")
        );
    }

    #[test]
    fn premiere_boule_apres_prise() {
        let mut s = Seance::new(0.0);
        s.chemin.boule(1.0, false);
        s.chemin.objet_pris(2.0);
        s.chemin.boule(5.0, true);
        s.chemin.boule(6.0, false);
        s.chemin.objet_pris(10.0);
        s.chemin.objet_pris(11.0);
        s.chemin.boule(12.0, false);
        s.chemin.objet_pris(20.0);
        s.chemin.boule(3.0, false);
        s.chemin.boule(4.0, false);
        s.chemin.mouvement = 42.0;
        s.chemin.obstacles = 3;
        let x = s.texte();
        assert!(a(
            &x,
            "première boule après une prise : renvoyée 1, ratée 1, arrivée 2,0 s après en moyenne"
        ));
        assert!(a(&x, "temps en mouvement : 42 s") && a(&x, "obstacle 3"));
        assert!(a(
            &Seance::new(0.0).texte(),
            "première boule après une prise : renvoyée 0, ratée 0\n"
        ));
    }

    #[test]
    fn pose_anneaux_vols_paliers() {
        let mut s = Seance::new(0.0);
        s.situation(0.0, Ecran::Jeu, Cause::Aucune);
        s.partie(0.0, 1, Cause::Aucune, false);
        s.objet(0.0, 1, 1.0);
        s.pas(1.0, &etat(0, PHASE_SOBRE, 0.0, 0.0));
        s.pas(4.0, &etat(0, PHASE_SOBRE, 0.0, 0.0));
        s.pas(5.0, &etat(1, PHASE_MONTEE, 1.0, 1.0));
        s.pas(15.0, &etat(1, PHASE_MONTEE, 2.0, 2.0));
        s.pas(35.0, &etat(1, PHASE_MONTEE, 3.0, 3.0));
        s.pas(40.0, &etat(1, PHASE_ENVOL, 5.0, 3.0));
        let mut e = etat(2, PHASE_MONTEE, 2.0, 2.0);
        e.avant = 1;
        s.pas(45.0, &e);
        s.anneau(46.0, 2, 2.0, false);
        s.anneau(47.0, 2, 2.0, false);
        s.anneau(48.0, 2, 2.0, false);
        s.anneau(49.0, 2, 2.0, true);
        s.anneau_manque(50.0, 2, 2.0);
        s.anneau_manque(51.0, 2, 2.0);
        s.pas(70.0, &etat(2, PHASE_ENVOL, 5.0, 2.0));
        s.chemin.metres = 123.4;
        let x = s.texte();
        assert!(a(
            &x,
            "pris en plein vol : il quitte Prisme et se pose dans Dub, niveau 2,0"
        ));
        assert_eq!(compte(&x, "guirlande d'anneaux complète"), 1);
        assert!(a(
            &x,
            "guirlande d'anneaux complète : 4 pris en Dub, niveau 2,0"
        ));
        assert!(a(&x, "anneaux : 4 pris, 2 manqués, 4 poussées"));
        assert!(a(&x, "anneaux pris sur anneaux venus : 4 sur 6 (66,7 %)"));
        assert!(a(&x, "vols : 2, écarts entre deux vols : 30,0 s"));
        assert!(a(&x, "changement de niveau : Prisme, niveau 1,0 -> 2,0"));
        assert!(a(&x, "changements de niveau : 3, écart médian 15,0 s"));
        assert!(a(&x, "mètres parcourus : 123,4 m"));
        assert!(a(&x, "secondes sans trip après le premier : 3,0 s"));
    }

    #[test]
    fn allure_periode() {
        let mut s = Seance::new(0.0);
        s.situation(0.0, Ecran::Jeu, Cause::Aucune);
        s.partie(0.0, 1, Cause::Aucune, false);
        s.allure(400.0);
        s.allure(800.0);
        s.ligne(10.0, 0);
        assert!(a(&s.texte(), "allure moyenne 6,0 m/s, pointe 8,0 m/s"));
    }

    #[test]
    fn longue_seance_limite_taille() {
        let mut s = Seance::new(0.0);
        s.situation(0.0, Ecran::Jeu, Cause::Aucune);
        let mut t = 0.0;
        for _ in 0..2880 {
            for k in 0..10 {
                s.rate(t + k as f64, 2, 1.0);
            }
            t += 10.0;
            s.ligne(t, 0);
        }
        let x = s.texte();
        assert!(x.len() <= K_TAILLE_MAX && x.len() > 200 * 1024);
        assert!(
            a(&x, "évènements plus anciens, non détaillés : ")
                && a(&x, "ratés : 28800")
                && a(&x, "28799,0 s : raté en Dub")
        );
        s.situation(t, Ecran::Pause, Cause::Touche);
        for _ in 0..3000 {
            t += 10.0;
            s.ligne(t, 0);
        }
        assert!(compte(&s.texte(), " : pause ; ") < 10);
    }
}

//! Tableau de bord en vol du client Windows (`windows/Cockpit.hpp`) : ce que
//! la partie donne à lire, puis son tracé GDI dans une image de 956 × 440,
//! ou de 440 × 956 en portrait.
//!
//! Chaque appel GDI de l'original est repris à sa place, avec ses arguments.
use super::consigne::{self, Phase};
use super::gdi::{self, EnteteImage, Gdi, Poignee, Point, Police, Rect, rgb};
use ricochey::modes::Mode;
use ricochey::nombres::{borner, max_std};
use ricochey::partie::Partie;
use ricochey::types::gabarit::RAYON_BILLE;
use ricochey::types::{Section, V};
use ricochey::{boss, cloison, portes};
use std::ffi::c_void;
use std::fmt;

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum LangueAide {
    #[default]
    Francais,
    Anglais,
    Espagnol,
}
pub fn traduire<'a>(langue: LangueAide, fr: &'a str, en: &'a str, es: &'a str) -> &'a str {
    match langue {
        LangueAide::Anglais => en,
        LangueAide::Espagnol => es,
        LangueAide::Francais => fr,
    }
}
/// Conseil du Voyage, vide quand la phase n'en demande pas.
pub fn aide_voyage(
    phase: Phase,
    langue: LangueAide,
    boss: bool,
    alternateur: bool,
) -> &'static str {
    let tr = |fr, en, es| traduire(langue, fr, en, es);
    match phase {
        Phase::Viser => tr(
            "SUIS LA BILLE · SOURIS / STICK",
            "TRACK THE BALL · MOUSE / STICK",
            "SIGUE LA BOLA · RATÓN / STICK",
        ),
        Phase::Renvoyer => tr(
            "RENVOIE LA BILLE SUR LES CIBLES",
            "RETURN THE BALL AT THE TARGETS",
            "DEVUELVE LA BOLA A LOS BLANCOS",
        ),
        Phase::Relancer => tr(
            "RELANCE · ESPACE OU A",
            "SERVE · SPACE OR A",
            "LANZA · ESPACIO O A",
        ),
        Phase::Avancer if boss => tr(
            "AVANCE · ESPACE OU A",
            "DRIVE · SPACE OR A",
            "AVANZA · ESPACIO O A",
        ),
        Phase::Avancer => tr(
            "SAS OUVERT · ESPACE OU A",
            "AIRLOCK OPEN · SPACE OR A",
            "ESCLUSA ABIERTA · ESPACIO O A",
        ),
        Phase::Duel => tr(
            "RENVOIE LA BILLE SUR LES MODULES",
            "RETURN THE BALL AT THE MODULES",
            "DEVUELVE LA BOLA A LOS MÓDULOS",
        ),
        Phase::MurBriques | Phase::Breche if alternateur => tr(
            "PASSE EN HAUT · BONUS SOUS LES BRIQUES",
            "GO HIGH · BONUSES BELOW",
            "PASA ARRIBA · BONOS ABAJO",
        ),
        Phase::Breche => tr(
            "PASSE PAR LA BRÈCHE",
            "THROUGH THE BREACH",
            "CRUZA POR LA BRECHA",
        ),
        Phase::MurBriques => tr(
            "CASSE LES BRIQUES",
            "BREAK THE BRICKS",
            "ROMPE LOS LADRILLOS",
        ),
        Phase::Normale | Phase::SasInitial | Phase::SasBossOuvre => "",
    }
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum AvisSauvegarde {
    #[default]
    Aucun,
    EnCours,
    Echec,
}
/// Sans avis, le texte est celui de la sauvegarde en cours, comme l'original.
pub fn texte_sauvegarde(avis: AvisSauvegarde, langue: LangueAide) -> &'static str {
    if avis == AvisSauvegarde::Echec {
        traduire(
            langue,
            "Sauvegarde impossible",
            "Save failed",
            "No se pudo guardar",
        )
    } else {
        traduire(langue, "Sauvegarde en cours…", "Saving…", "Guardando…")
    }
}

/// Tout ce que montre le tableau de bord. Deux états égaux donnent la même
/// image : elle n'est alors pas retracée.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct EtatCockpit {
    pub section: i32,
    pub chapitre: i32,
    pub total: i32,
    pub cibles: i32,
    pub sceaux: i32,
    pub nb_sceaux: i32,
    pub cap: i32,
    pub percee: i32,
    pub vitesse: i32,
    pub vies: i32,
    pub score: i32,
    pub combo: i32,
    pub secondes_demo: i32,
    pub portrait: bool,
    pub voyage: bool,
    pub ancre: bool,
    pub sortie: bool,
    pub charge: bool,
    pub lancer: bool,
    pub turbo: bool,
    pub armure: bool,
    pub confort: bool,
    pub link: bool,
    pub alerte: bool,
    pub pause: bool,
    pub nom: String,
    pub langue: LangueAide,
    pub phase: Phase,
    pub passage_boss: bool,
    pub alternateur: bool,
    pub attente_service: bool,
    pub sauvegarde: AvisSauvegarde,
}
/// Ce que la fenêtre ajoute à la partie pour composer un état.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Affichage {
    /// Nom de la section jouée.
    pub nom: String,
    pub portrait: bool,
    pub confort: bool,
    pub turbo: bool,
    pub pause: bool,
    pub demo: bool,
    pub langue: LangueAide,
}

/// `son::detail::passageBoss` : le sas d'une rencontre laisse passer la bille
/// en son centre.
pub fn passage_boss(s: &Section, monde: V, temps: f32) -> bool {
    if !boss::est_boss(s) {
        return false;
    }
    let trous = s.portes.first().map_or(&[][..], |p| &p.trous);
    trous.iter().any(|h| {
        let h = portes::ouvrir(h.into(), temps, monde);
        portes::admet(h, V::NUL, RAYON_BILLE)
    })
}

pub fn cockpit_etat(j: &Partie, vue: Affichage) -> EtatCockpit {
    let e = j.etat();
    let s = j.section();
    let ch = j.chapitre(e.stage);
    let boss = boss::est_boss(s);
    let requis = if boss { boss::requis(s) } else { 0 };
    let (cibles, sceaux) = (j.cibles_arcade(), j.noyaux_detruits());
    let passage = boss && passage_boss(s, j.monde(), j.temps());
    let alternateur = cloison::est_prisme(s);
    let z = if alternateur {
        cloison::Z_PRISME
    } else {
        cloison::Z
    };
    let mur = cloison::presente(s)
        && e.travel > f64::from(z - 2600.)
        && e.travel < f64::from(z + cloison::EPAISSEUR);
    let mut briques = s.obstacles.iter().enumerate();
    let breche = mur && briques.any(|(i, o)| cloison::est_brique(o) && j.casse(i));
    let phase = consigne::lire(consigne::Etat {
        bille_collee: e.ball_stuck,
        premier_sas: ch == 0 && j.ancre_ici(ch),
        sas_initial_ouvert: j.sortie_arcade(),
        boss,
        sas_boss_passable: passage,
        cibles: if boss { sceaux } else { cibles },
        volees: e.volleys,
        requis,
        cloison_briques: mur,
        breche,
    });
    EtatCockpit {
        section: e.stage.wrapping_add(1),
        chapitre: ch,
        total: j.nombre_sections() as i32,
        cibles,
        sceaux,
        nb_sceaux: requis,
        cap: j.polarite(),
        percee: (borner(e.pierce_time / 7., 0., 1.) * 32.) as i32,
        vitesse: ((max_std(e.speed, 0.) / 10.) as i32).wrapping_mul(10),
        vies: e.lives,
        score: e.score,
        combo: e.combo,
        secondes_demo: if vue.demo {
            let secondes = ricochey::partie::SECONDES_PRESENTATION as i32;
            secondes.wrapping_sub((e.tick / 120) as i32).max(0)
        } else {
            -1
        },
        portrait: vue.portrait,
        voyage: j.arcade(),
        ancre: j.ancre_ici(ch),
        sortie: j.sortie_arcade(),
        charge: j.charge_prise() || j.charge_expiree(),
        lancer: e.ball_stuck,
        turbo: vue.turbo,
        armure: e.shield,
        confort: vue.confort,
        link: j.mode() == Mode::INFINI,
        alerte: j.choc_coque() > 0.08,
        pause: vue.pause,
        nom: vue.nom,
        langue: vue.langue,
        phase,
        passage_boss: passage,
        alternateur,
        attente_service: j.voyage_long() && e.service_differe,
        sauvegarde: AvisSauvegarde::Aucun,
    }
}

/// L'image du tableau de bord n'a pas pu être créée.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct TamponIndisponible;
impl fmt::Display for TamponIndisponible {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        f.write_str("Tampon cockpit Windows indisponible")
    }
}
impl std::error::Error for TamponIndisponible {}

const NOIR: u32 = rgb(7, 11, 18);
const ACIER: u32 = rgb(39, 53, 67);
const GRAPHITE: u32 = rgb(17, 25, 37);
const ENCRE: u32 = rgb(233, 245, 251);
const CALME: u32 = rgb(161, 183, 196);
const ROSE: u32 = rgb(248, 105, 182);
const VERT: u32 = rgb(99, 225, 164);
const SECTEURS: [&str; 7] = [
    "EFFACEMENT 6",
    "RÉSONANCE",
    "ESSAIM",
    "OBSERVATOIRE",
    "DÉPHASEUR",
    "VORTEX",
    "HORIZON",
];

/// Un texte du tableau de bord : boîte, mot, corps nominal et couleur.
struct Ecrit<'a> {
    x: i32,
    y: i32,
    a: i32,
    b: i32,
    mot: &'a str,
    corps: i32,
    couleur: u32,
    centre: bool,
    /// Réduit le corps tant que le mot déborde, de `reserve` points au plus.
    verifier: bool,
    reserve: i32,
}
impl<'a> Ecrit<'a> {
    fn new((x, y, a, b): (i32, i32, i32, i32), mot: &'a str, corps: i32, couleur: u32) -> Self {
        Self {
            x,
            y,
            a,
            b,
            mot,
            corps,
            couleur,
            centre: false,
            verifier: false,
            reserve: 0,
        }
    }
    fn centre(self) -> Self {
        Self {
            centre: true,
            ..self
        }
    }
    fn ajuste(self, reserve: i32) -> Self {
        Self {
            centre: true,
            verifier: true,
            reserve,
            ..self
        }
    }
}

/// Les gestes de dessin de l'original, sur un contexte.
struct Trace<'a, G: Gdi> {
    gdi: &'a mut G,
    dc: Poignee,
    portrait: bool,
}
impl<G: Gdi> Trace<'_, G> {
    fn boite(&mut self, x: i32, y: i32, a: i32, b: i32, c: u32) {
        let brosse = self.gdi.create_solid_brush(c);
        let r = Rect {
            gauche: x,
            haut: y,
            droite: x.wrapping_add(a),
            bas: y.wrapping_add(b),
        };
        self.gdi.fill_rect(self.dc, &r, brosse);
        self.gdi.delete_object(brosse);
    }
    fn cadre(&mut self, x: i32, y: i32, a: i32, b: i32, c: u32, trait_: u32) {
        self.boite(x, y, a, b, trait_);
        self.boite(x + 1, y + 1, a - 2, b - 2, c);
    }
    fn pol(&mut self, p: &[Point], c: u32) {
        let brosse = self.gdi.create_solid_brush(c);
        let avant = self.gdi.select_object(self.dc, brosse);
        let sans_stylo = self.gdi.get_stock_object(gdi::NULL_PEN);
        let stylo = self.gdi.select_object(self.dc, sans_stylo);
        self.gdi.polygon(self.dc, p);
        self.gdi.select_object(self.dc, stylo);
        self.gdi.select_object(self.dc, avant);
        self.gdi.delete_object(brosse);
    }
    fn ligne(&mut self, p: &[Point], c: u32, epaisseur: i32) {
        let stylo = self.gdi.create_pen(gdi::PS_SOLID, epaisseur, c);
        let avant = self.gdi.select_object(self.dc, stylo);
        self.gdi.polyline(self.dc, p);
        self.gdi.select_object(self.dc, avant);
        self.gdi.delete_object(stylo);
    }
    /// Vrai si le mot rentre dans sa boîte, ou s'il n'y a rien à vérifier.
    fn texte(&mut self, t: Ecrit) -> bool {
        let echelle = if self.portrait { 1.24f32 } else { 1. };
        let nominal = (t.corps as f32 * echelle).round() as i64 as i32;
        let mot = gdi::large(t.mot);
        let dernier = nominal.wrapping_sub(t.reserve);
        let mut corps = nominal;
        while corps >= dernier {
            let police = self.gdi.create_font(&Police {
                hauteur: corps.wrapping_neg(),
                largeur: 0,
                echappement: 0,
                orientation: 0,
                graisse: gdi::FW_BOLD,
                italique: 0,
                souligne: 0,
                barre: 0,
                jeu: gdi::DEFAULT_CHARSET,
                sortie: gdi::OUT_DEFAULT_PRECIS,
                decoupe: gdi::CLIP_DEFAULT_PRECIS,
                qualite: gdi::ANTIALIASED_QUALITY,
                famille: gdi::DEFAULT_PITCH | gdi::FF_SWISS,
                nom: "Segoe UI",
            });
            let avant = self.gdi.select_object(self.dc, police);
            let rentre = !t.verifier || {
                let emprise = self.gdi.get_text_extent_point32(self.dc, &mot);
                emprise.is_some_and(|e| e.cx <= t.a && e.cy <= t.b)
            };
            let fini = rentre || corps == dernier;
            if fini {
                self.gdi.set_text_color(self.dc, t.couleur);
                self.gdi.set_bk_mode(self.dc, gdi::TRANSPARENT);
                let r = Rect {
                    gauche: t.x,
                    haut: t.y,
                    droite: t.x.wrapping_add(t.a),
                    bas: t.y.wrapping_add(t.b),
                };
                let alignement = if t.centre {
                    gdi::DT_CENTER
                } else {
                    gdi::DT_LEFT
                };
                let format = gdi::DT_SINGLELINE
                    | gdi::DT_NOPREFIX
                    | gdi::DT_VCENTER
                    | gdi::DT_END_ELLIPSIS
                    | alignement;
                let lu = gdi::jusqu_au_zero(&mot);
                self.gdi.draw_text(self.dc, lu, &r, format);
            }
            self.gdi.select_object(self.dc, avant);
            self.gdi.delete_object(police);
            if fini {
                return rentre;
            }
            corps -= 1;
        }
        false
    }
}

/// Produit de deux entiers d'écran par un réel simple, tronqué comme `int(...)`.
fn part(n: i32, k: f32) -> i32 {
    (n as f32 * k) as i32
}

pub struct Cockpit<G: Gdi> {
    gdi: G,
    dc: Poignee,
    image: Poignee,
    ancienne: Poignee,
    pixels: *mut c_void,
    w: i32,
    h: i32,
    compteur_rentre: bool,
    aide_rentre: bool,
    aide: String,
    precedent: Option<EtatCockpit>,
}
impl<G: Gdi> Cockpit<G> {
    pub fn new(gdi: G) -> Self {
        Self {
            gdi,
            dc: Poignee::NULLE,
            image: Poignee::NULLE,
            ancienne: Poignee::NULLE,
            pixels: std::ptr::null_mut(),
            w: 0,
            h: 0,
            compteur_rentre: false,
            aide_rentre: false,
            aide: String::new(),
            precedent: None,
        }
    }
    fn fermer(&mut self) {
        if !self.image.nulle() {
            self.gdi.select_object(self.dc, self.ancienne);
            self.gdi.delete_object(self.image);
            self.image = Poignee::NULLE;
        }
        if !self.dc.nulle() {
            self.gdi.delete_dc(self.dc);
            self.dc = Poignee::NULLE;
        }
    }
    /// Le prochain tracé aura lieu même si l'état n'a pas changé.
    pub fn invalider(&mut self) {
        self.precedent = None;
    }
    pub fn largeur(&self) -> u32 {
        self.w as u32
    }
    pub fn hauteur(&self) -> u32 {
        self.h as u32
    }
    /// Contexte de l'image, nul avant le premier tracé.
    pub fn contexte(&self) -> Poignee {
        self.dc
    }
    /// Pixels BGRA de haut en bas, `largeur × hauteur × 4` octets, à ne lire
    /// qu'après un tracé réussi. Comme dans l'original, l'adresse survit à un
    /// tracé qui échoue avant de créer la nouvelle image : elle désigne alors
    /// une image déjà détruite.
    pub fn octets(&self) -> *const c_void {
        self.pixels
    }
    /// Les mêmes pixels, tant que l'image existe.
    pub fn image(&self) -> Option<&[u8]> {
        if self.image.nulle() || self.pixels.is_null() {
            return None;
        }
        let taille = self.w as usize * self.h as usize * 4;
        // SAFETY : la section DIB, de cette taille, vit jusqu'à `fermer`, qui
        // demande `&mut self` et annule `image`.
        Some(unsafe { std::slice::from_raw_parts(self.pixels.cast(), taille) })
    }
    pub fn compteur_complet(&self) -> bool {
        self.compteur_rentre
    }
    pub fn aide_complete(&self) -> bool {
        self.aide_rentre
    }
    pub fn aide_affichee(&self) -> &str {
        &self.aide
    }

    /// Retrace l'image si l'état a changé. Vrai quand elle a été retracée.
    pub fn tracer(&mut self, e: &EtatCockpit) -> Result<bool, TamponIndisponible> {
        if self.precedent.as_ref() == Some(e) {
            return Ok(false);
        }
        let (largeur, hauteur) = if e.portrait { (440, 956) } else { (956, 440) };
        if self.dc.nulle() || largeur != self.w || hauteur != self.h {
            self.fermer();
            self.w = largeur;
            self.h = hauteur;
            self.dc = self.gdi.create_compatible_dc(Poignee::NULLE);
            if !self.dc.nulle() {
                let entete = EnteteImage {
                    largeur,
                    hauteur: -hauteur,
                    plans: 1,
                    bits: 32,
                    compression: gdi::BI_RGB,
                };
                let cree = self
                    .gdi
                    .create_dib_section(self.dc, &entete, gdi::DIB_RGB_COLORS);
                (self.image, self.pixels) = cree;
            }
            if self.image.nulle() || self.pixels.is_null() {
                return Err(TamponIndisponible);
            }
            self.ancienne = self.gdi.select_object(self.dc, self.image);
        }
        self.dessiner(e);
        self.gdi.gdi_flush();
        self.precedent = Some(e.clone());
        Ok(true)
    }

    fn dessiner(&mut self, e: &EtatCockpit) {
        let (w, h) = (self.w, self.h);
        let cyan = if e.confort {
            rgb(76, 132, 142)
        } else {
            rgb(58, 207, 208)
        };
        let ambre = if e.confort {
            rgb(160, 105, 70)
        } else {
            rgb(255, 132, 52)
        };
        let tr = |fr, en, es| traduire(e.langue, fr, en, es);
        let petit = if e.portrait { 9 } else { 10 };
        let mut t = Trace {
            gdi: &mut self.gdi,
            dc: self.dc,
            portrait: e.portrait,
        };
        // Noir réservé au masque transparent HLSL.
        t.boite(0, 0, w, h, rgb(0, 0, 0));
        let y = part(h, if e.portrait { 0.93 } else { 0.94 });
        let aile = part(w, if e.portrait { 0.15 } else { 0.17 });
        t.boite(0, y, w, h - y, NOIR);
        let pt = |x, y| Point { x, y };
        let socle = [
            pt(0, y),
            pt(w, y),
            pt(part(w, 0.81), h - 2),
            pt(part(w, 0.19), h - 2),
        ];
        t.pol(&socle, GRAPHITE);
        t.ligne(
            &[pt(part(w, 0.15), y + 1), pt(part(w, 0.85), y + 1)],
            ACIER,
            2,
        );
        for droite in [false, true] {
            let p = |x: i32, yy: i32| pt(if droite { w - x } else { x }, yy);
            let flanc = [
                p(0, part(h, 0.45)),
                p(part(aile, 0.17), part(h, 0.65)),
                p(aile, y),
                p(0, y + 4),
            ];
            t.pol(&flanc, ACIER);
            let pied = [
                p(0, part(h, 0.65)),
                p(part(aile, 0.29), y - 9),
                p(part(aile, 0.80), y + 5),
                p(0, y + 7),
            ];
            t.pol(&pied, GRAPHITE);
            let coin = [
                p(0, 0),
                p(part(w, 0.19), 0),
                p(part(w, 0.12), part(h, 0.025)),
                p(0, part(h, 0.13)),
            ];
            t.pol(&coin, GRAPHITE);
            let arete = [
                p(1, part(h, 0.49)),
                p(part(aile, 0.19), part(h, 0.68)),
                p(part(aile, 0.93), y - 1),
            ];
            t.ligne(&arete, ACIER, 2);
            let filet = [
                p(5, part(h, 0.70)),
                p(part(aile, 0.43), y - 4),
                p(part(aile, 0.66), y - 4),
            ];
            t.ligne(&filet, if e.turbo { ambre } else { cyan }, 2);
            let visiere = [
                p(2, part(h, 0.103)),
                p(part(w, 0.12), part(h, 0.021)),
                p(part(w, 0.173), 1),
            ];
            t.ligne(&visiere, ACIER, 1);
            let iw = part(w, 0.119).max(62);
            let ix = if droite { w - iw - 9 } else { 9 };
            let iy = y - 50;
            t.cadre(ix, iy, iw, 39, NOIR, ACIER);
            let titre = match (droite, e.portrait) {
                (true, _) => "INTÉGRITÉ",
                (false, true) => "MOTEUR",
                (false, false) => "PROPULSION",
            };
            t.texte(Ecrit::new(
                (ix + 5, iy + 1, iw - 10, 15),
                titre,
                petit,
                CALME,
            ));
            let (valeur, couleur) = if droite {
                if e.armure {
                    ("BOUCLIER".to_owned(), VERT)
                } else {
                    (format!("{} VIES", e.vies.max(0)), ENCRE)
                }
            } else {
                let mot = match (e.alerte, e.lancer, e.turbo, e.portrait) {
                    (true, _, _, true) => "CHOC COQUE".to_owned(),
                    (true, _, _, false) => "TURBO COUPÉ".to_owned(),
                    (false, true, _, true) => "EN ATTENTE".to_owned(),
                    (false, true, _, false) => "BILLE AU REPOS".to_owned(),
                    (false, false, true, _) => "TURBO".to_owned(),
                    (false, false, false, _) => e.vitesse.to_string(),
                };
                (mot, if e.turbo || e.alerte { ambre } else { cyan })
            };
            let boite = (ix + 5, iy + 15, iw - 10, 22);
            t.texte(Ecrit::new(boite, &valeur, petit, couleur));
        }
        let mut compteur_rentre = false;
        let mut aide_rentre = false;
        let mut aide = String::new();
        if e.voyage {
            let x = w / 2 - 142;
            let top = if e.portrait { 28 } else { 18 };
            t.cadre(x, top, 284, 84, rgb(33, 14, 46), ROSE);
            // Le compteur a sa propre colonne, sans recouvrir le chapitre.
            // Garder les espaces de « 106 / 160 », y compris en portrait.
            let secteur = if !e.ancre && e.nb_sceaux == 0 {
                tr("TRAVERSÉE", "PASSAGE", "TRAVESÍA")
            } else if e.nb_sceaux != 0 {
                &e.nom
            } else {
                SECTEURS[e.chapitre.clamp(0, 6) as usize]
            };
            t.texte(Ecrit::new((x + 22, top + 3, 181, 24), secteur, 17, ENCRE).centre());
            let compteur = format!("{} / {}", e.section, e.total);
            let boite = (x + 211, top + 4, 68, 18);
            compteur_rentre = t.texte(Ecrit::new(boite, &compteur, 9, CALME).ajuste(0));
            if e.chapitre == 0 && e.ancre {
                for j in 0..6 {
                    let fond = if j < e.cibles { ROSE } else { rgb(63, 35, 85) };
                    t.cadre(x + 31 + j * 38, top + 31, 30, 13, fond, rgb(174, 130, 207));
                }
            }
            if e.chapitre == 2 && e.ancre {
                t.boite(x + 30, top + 33, 224, 6, ACIER);
                t.boite(
                    x + 30,
                    top + 33,
                    224i32.wrapping_mul(e.percee) / 32,
                    6,
                    VERT,
                );
            }
            let txt = if !e.ancre {
                tr(
                    "RAMÈNE LA BILLE · OUVRE LE PASSAGE",
                    "RETURN THE BALL · FIND THE OPENING",
                    "DEVUELVE LA BOLA · BUSCA EL PASO",
                )
            } else if e.chapitre >= 6 {
                tr("VERS LA LUMIÈRE", "INTO THE LIGHT", "HACIA LA LUZ")
            } else if e.chapitre == 5 {
                tr(
                    "SUIS LES ANNEAUX RONDS ET OVALES",
                    "THREAD THE ROUND AND OVAL RINGS",
                    "CRUZA LOS ANILLOS CIRCULARES Y OVALES",
                )
            } else if e.chapitre == 4 {
                if e.cap < 0 {
                    tr("VOIE AZUR", "AZURE ROUTE", "RUTA AZUL")
                } else if e.cap > 0 {
                    tr("VOIE AMBRE", "AMBER ROUTE", "RUTA ÁMBAR")
                } else {
                    tr("VOIE NEUTRE", "NEUTRAL ROUTE", "RUTA NEUTRA")
                }
            } else if e.chapitre == 3 {
                tr(
                    "AZUR À GAUCHE · AMBRE À DROITE",
                    "AZURE LEFT · AMBER RIGHT",
                    "AZUL IZQ. · ÁMBAR DER.",
                )
            } else if e.chapitre == 2 {
                if e.percee != 0 {
                    tr("PERCÉE ACTIVE", "PIERCE ACTIVE", "PERFORACIÓN ACTIVA")
                } else if e.charge {
                    tr(
                        "FRANCHIS LA FORMATION",
                        "THROUGH THE FORMATION",
                        "CRUZA LA FORMACIÓN",
                    )
                } else {
                    tr(
                        "CAPTE LA CHARGE AVEC LA RAQUETTE",
                        "CATCH THE CHARGE WITH THE PADDLE",
                        "CAPTURA LA CARGA CON LA PALA",
                    )
                }
            } else if e.chapitre == 1 {
                tr("SUIS LA BILLE", "FOLLOW THE BALL", "SIGUE LA BOLA")
            } else if e.sortie {
                tr(
                    "SAS OUVERT · AVANCE",
                    "AIRLOCK OPEN · GO",
                    "ESCLUSA ABIERTA · AVANZA",
                )
            } else if e.cibles == 6 {
                tr("OUVERTURE DU SAS", "AIRLOCK OPENING", "ABRIENDO LA ESCLUSA")
            } else {
                tr(
                    "BRISE LES SIX CIBLES",
                    "BREAK ALL SIX TARGETS",
                    "ROMPE LOS SEIS BLANCOS",
                )
            };
            aide = aide_voyage(e.phase, e.langue, e.nb_sceaux > 0, e.alternateur).to_owned();
            if e.attente_service {
                aide = tr(
                    "DÉPLACE LA RAQUETTE POUR SERVIR",
                    "MOVE THE PADDLE TO SERVE",
                    "MUEVE LA PALA PARA SACAR",
                )
                .to_owned();
            }
            if e.vies <= 0 {
                aide.clear();
            }
            if e.nb_sceaux != 0 {
                let titre = if e.passage_boss {
                    tr("SAS OUVERT", "AIRLOCK OPEN", "ESCLUSA ABIERTA").to_owned()
                } else if e.sceaux == e.nb_sceaux {
                    tr("OUVERTURE DU SAS", "AIRLOCK OPENING", "ABRIENDO LA ESCLUSA").to_owned()
                } else {
                    let modules = tr("MODULES", "MODULES", "MÓDULOS");
                    format!("{modules}   {} / {}", e.sceaux, e.nb_sceaux)
                };
                let couleur = if e.passage_boss { VERT } else { ENCRE };
                t.texte(Ecrit::new((x + 5, top + 28, 274, 21), &titre, 13, couleur).centre());
            }
            if !aide.is_empty() {
                // Entre les instruments latéraux, au-dessus du bord du cockpit.
                // L'ouverture et la trajectoire gardent le milieu de l'image.
                let marge = part(w, 0.119).max(62) + 15;
                let largeur = (w - 2 * marge).min(310);
                let bas = y - 29;
                if largeur > 20 {
                    let gauche = (w - largeur) / 2;
                    t.cadre(gauche, bas, largeur, 25, rgb(14, 24, 33), rgb(49, 79, 91));
                    let couleur = if e.phase == Phase::Avancer {
                        VERT
                    } else {
                        ENCRE
                    };
                    let boite = (gauche + 5, bas + 1, largeur - 10, 23);
                    aide_rentre = t.texte(Ecrit::new(boite, &aide, 11, couleur).ajuste(4));
                }
            } else if e.nb_sceaux == 0 {
                let couleur = if e.sortie { VERT } else { ENCRE };
                t.texte(Ecrit::new((x + 4, top + 49, 276, 26), txt, 11, couleur).centre());
            }
        } else {
            t.cadre(w / 2 - 105, 18, 210, 41, NOIR, cyan);
            let tuto = e.secondes_demo >= 0;
            let mode = if tuto { "DÉMO" } else { "INFINI" };
            let titre = format!("{mode}   ·   SECTEUR {}", e.section);
            t.texte(Ecrit::new((w / 2 - 101, 20, 202, 18), &titre, 13, ENCRE).centre());
            let detail = if tuto {
                format!("{} s   ·   ÉCHAP : QUITTER", e.secondes_demo)
            } else {
                format!("SCORE {}   ·   COMBO {}", e.score, e.combo)
            };
            t.texte(Ecrit::new((w / 2 - 101, 38, 202, 17), &detail, 11, CALME).centre());
        }
        let gauche = w / 2 - 169;
        if e.sauvegarde != AvisSauvegarde::Aucun {
            let erreur = e.sauvegarde == AvisSauvegarde::Echec;
            let hauteur = if erreur { 118 } else { 68 };
            let bord = if erreur { ROSE } else { cyan };
            t.cadre(w / 2 - 179, h / 2 - hauteur / 2, 358, hauteur, NOIR, bord);
            aide = texte_sauvegarde(e.sauvegarde, e.langue).to_owned();
            let haut = h / 2 - if erreur { 48 } else { 16 };
            aide_rentre = t.texte(Ecrit::new((gauche, haut, 338, 32), &aide, 19, ENCRE).ajuste(4));
            if erreur {
                let reessayer = tr("R / A   Réessayer", "R / A   Retry", "R / A   Reintentar");
                let boite = (gauche, h / 2 - 8, 338, 23);
                aide_rentre &= t.texte(Ecrit::new(boite, reessayer, 14, cyan).ajuste(3));
                let fermer = tr(
                    "Fermer pour quitter sans ce point",
                    "Close to quit without this save",
                    "Cierra para salir sin guardar",
                );
                let boite = (gauche, h / 2 + 21, 338, 22);
                aide_rentre &= t.texte(Ecrit::new(boite, fermer, 12, CALME).ajuste(3));
            }
        } else if e.vies <= 0 {
            // La boucle arrête les pas à zéro vie. Un titre Win32 modifié seul
            // laisse le dernier vol à l'écran, sans indiquer comment le quitter.
            t.cadre(w / 2 - 179, h / 2 - 59, 358, 118, NOIR, ROSE);
            let fin = tr("FIN DE PARTIE", "GAME OVER", "FIN DE PARTIDA");
            t.texte(Ecrit::new((gauche, h / 2 - 50, 338, 27), fin, 19, ENCRE).centre());
            let score = format!("SCORE   {}", e.score);
            t.texte(Ecrit::new((gauche, h / 2 - 19, 338, 21), &score, 13, CALME).centre());
            aide = if e.voyage {
                tr(
                    "R / A   REPRENDRE AU DERNIER SAS",
                    "R / A   RESUME AT LAST CHECKPOINT",
                    "R / A   VOLVER AL ÚLTIMO CONTROL",
                )
            } else {
                tr(
                    "R / A   NOUVEAU VOL",
                    "R / A   NEW RUN",
                    "R / A   NUEVO VUELO",
                )
            }
            .to_owned();
            let boite = (gauche, h / 2 + 7, 338, 22);
            aide_rentre = t.texte(Ecrit::new(boite, &aide, 14, cyan).ajuste(4));
            let titre = tr(
                "T / Y   RETOUR AU TITRE",
                "T / Y   BACK TO TITLE",
                "T / Y   VOLVER AL INICIO",
            );
            t.texte(Ecrit::new((gauche, h / 2 + 31, 338, 20), titre, 12, ENCRE).centre());
        } else if e.pause {
            let gauche = w / 2 - 142;
            t.cadre(w / 2 - 146, h / 2 - 42, 292, 84, NOIR, cyan);
            let pause = tr("PAUSE", "PAUSED", "PAUSA");
            t.texte(Ecrit::new((gauche, h / 2 - 38, 284, 24), pause, 15, ENCRE).centre());
            let reprendre = tr(
                "ÉCHAP / A : REPRENDRE · T / Y : TITRE",
                "ESC / A: RESUME · T / Y: TITLE",
                "ESC / A: CONTINUAR · T / Y: INICIO",
            );
            t.texte(Ecrit::new((gauche, h / 2 - 13, 284, 21), reprendre, 11, ENCRE).ajuste(3));
            let touches = tr(
                "D : DÉMO DEPUIS LE TITRE · C : CONFORT",
                "D: DEMO FROM TITLE · C: COMFORT",
                "D: DEMO DESDE INICIO · C: CONFORT",
            );
            t.texte(Ecrit::new((gauche, h / 2 + 9, 284, 23), touches, 10, CALME).ajuste(3));
        }
        self.compteur_rentre = compteur_rentre;
        self.aide_rentre = aide_rentre;
        self.aide = aide;
    }
}
impl<G: Gdi> Drop for Cockpit<G> {
    fn drop(&mut self) {
        self.fermer();
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn conseils_et_avis() {
        use LangueAide::*;
        assert_eq!(traduire(Anglais, "a", "b", "c"), "b");
        assert_eq!(
            aide_voyage(Phase::Avancer, Francais, true, false),
            "AVANCE · ESPACE OU A"
        );
        assert_eq!(
            aide_voyage(Phase::Avancer, Francais, false, true),
            "SAS OUVERT · ESPACE OU A"
        );
        assert_eq!(
            aide_voyage(Phase::Breche, Anglais, false, true),
            "GO HIGH · BONUSES BELOW"
        );
        assert_eq!(
            aide_voyage(Phase::Breche, Espagnol, false, false),
            "CRUZA POR LA BRECHA"
        );
        assert_eq!(aide_voyage(Phase::SasInitial, Francais, true, true), "");
        assert_eq!(texte_sauvegarde(AvisSauvegarde::Aucun, Anglais), "Saving…");
        assert_eq!(
            texte_sauvegarde(AvisSauvegarde::Echec, Anglais),
            "Save failed"
        );
    }

    #[test]
    fn partie_jamais_demarree() {
        let j = Partie::new(false, ricochey::infini::Plateforme::Windows);
        let e = cockpit_etat(&j, Affichage::default());
        assert_eq!(
            (e.section, e.chapitre, e.total, e.secondes_demo),
            (1, -1, 0, -1)
        );
        assert!(!e.voyage && !e.passage_boss && e.phase == Phase::Normale);
        assert!(!passage_boss(j.section(), j.monde(), 0.));
    }
}

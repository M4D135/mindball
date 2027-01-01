//! Interface C de l'essai, en centimètres et dans le repère de la scène :
//! x vers la droite, y vers le bas, z depuis le début de la salle.

use crate::grille::*;
use crate::image::Etape;
use crate::niveaux;
use crate::pilote::{Force, Pilote};
use crate::salle::*;

const CX: f64 = 844. / NX as f64;
const CY: f64 = 440. / NY as f64;
const CZ: f64 = 200.;

fn cm(p: P3) -> [f32; 3] {
    [
        ((p[0] - f64::from(NX) * 0.5) * CX) as f32,
        ((p[1] - f64::from(NY) * 0.5) * CY) as f32,
        (p[2] * CZ) as f32,
    ]
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct SemisCommandes {
    /// De -1 à 1, y vers le haut comme dans les entrées du jeu.
    pub x: f32,
    pub y: f32,
    pub avance: u8,
    pub lance: u8,
    pub echange: u8,
    pub libre: u8,
}

pub use ferro_arcade::cristaux::{SemisCristal, SemisEtape, SemisEtat, SemisEvenement};

pub mod genre {
    pub const PAROI: u8 = 1;
    pub const REBOND: u8 = 2;
    pub const CASSE: u8 = 3;
    pub const ECLAT: u8 = 4;
    pub const POUSSE: u8 = 5;
    pub const LANCER: u8 = 6;
    pub const RENVOI: u8 = 7;
    pub const MANQUE: u8 = 8;
    pub const AVANCE: u8 = 9;
    pub const RECUL: u8 = 10;
    pub const FENTE: u8 = 11;
    pub const PORTE: u8 = 12;
    pub const NOTE: u8 = 13;
    pub const ENTREE: u8 = 14;
    pub const ECHANGE: u8 = 15;
    pub const FIN: u8 = 16;
}

pub struct Semis {
    partie: Partie,
    cristaux: Vec<SemisCristal>,
    horizon: Vec<SemisCristal>,
    evenements: Vec<SemisEvenement>,
    etapes: Vec<SemisEtape>,
    pilote: Option<Pilote>,
}

fn case16(c: Case) -> [i16; 3] {
    c.map(|v| v as i16)
}

fn traduire(e: &Evenement, partie: &Partie) -> SemisEvenement {
    let vide = SemisEvenement::default();
    let centre = |c: Case| {
        cm([
            f64::from(c[0]) + 0.5,
            f64::from(c[1]) + 0.5,
            f64::from(c[2]) + 0.5,
        ])
    };
    let vitre = cm([partie.vitre[0], partie.vitre[1], partie.z]);
    match *e {
        Evenement::Fait(f) => match f {
            Fait::Paroi { p, axe, sens } => SemisEvenement {
                genre: genre::PAROI,
                p: cm(p),
                axe,
                sens,
                ..vide
            },
            Fait::Rebond {
                p,
                axe,
                sens,
                case,
                couleur,
            } => SemisEvenement {
                genre: genre::REBOND,
                p: cm(p),
                axe,
                sens,
                case_: case16(case),
                couleur,
                ..vide
            },
            Fait::Casse {
                p,
                case,
                couleur,
                n,
            } => SemisEvenement {
                genre: genre::CASSE,
                p: cm(p),
                case_: case16(case),
                couleur,
                n,
                ..vide
            },
            Fait::Eclat { case, couleur, d } => SemisEvenement {
                genre: genre::ECLAT,
                p: centre(case),
                case_: case16(case),
                couleur,
                n: u32::from(d),
                ..vide
            },
            Fait::Pousse {
                case,
                couleur,
                axe,
                sens,
                rang,
            } => SemisEvenement {
                genre: genre::POUSSE,
                p: centre(case),
                case_: case16(case),
                couleur,
                axe,
                sens,
                n: u32::from(rang),
                ..vide
            },
        },
        Evenement::Lancer { p, couleur } => SemisEvenement {
            genre: genre::LANCER,
            p: cm(p),
            couleur,
            ..vide
        },
        // `n` : écart au centre de la vitre, de 0 à 1000.
        Evenement::Renvoi { p, couleur, ecart } => SemisEvenement {
            genre: genre::RENVOI,
            p: cm(p),
            couleur,
            n: (ecart[0].abs().max(ecart[1].abs()) * 1000.) as u32,
            ..vide
        },
        Evenement::Manque { p } => SemisEvenement {
            genre: genre::MANQUE,
            p: cm(p),
            ..vide
        },
        Evenement::Avance { cran } => SemisEvenement {
            genre: genre::AVANCE,
            p: vitre,
            n: cran as u32,
            ..vide
        },
        Evenement::Recul { cran } => SemisEvenement {
            genre: genre::RECUL,
            p: vitre,
            n: cran as u32,
            ..vide
        },
        Evenement::Fente { vies } => SemisEvenement {
            genre: genre::FENTE,
            p: vitre,
            n: u32::from(vies),
            ..vide
        },
        Evenement::Porte { p, couleur, salle } => SemisEvenement {
            genre: genre::PORTE,
            p: cm(p),
            couleur,
            n: salle,
            ..vide
        },
        Evenement::Note {
            case,
            couleur,
            prise,
        } => SemisEvenement {
            genre: genre::NOTE,
            p: centre(case),
            case_: case16(case),
            couleur,
            n: u32::from(prise),
            ..vide
        },
        Evenement::Entree { salle } => SemisEvenement {
            genre: genre::ENTREE,
            p: vitre,
            n: salle,
            ..vide
        },
        Evenement::Echange => SemisEvenement {
            genre: genre::ECHANGE,
            p: vitre,
            ..vide
        },
        Evenement::Fin => SemisEvenement {
            genre: genre::FIN,
            p: vitre,
            ..vide
        },
    }
}

fn cristal(c: Cristal) -> SemisCristal {
    SemisCristal {
        min: cm(c.min),
        max: cm(c.max),
        origine: cm(c.origine),
        age: c.age as f32,
        eclat: c.eclat as f32,
        note: c.note as f32,
        case_: case16(c.case),
        couleur: c.couleur,
        voisins: c.voisins,
        axe: c.axe,
        sens: c.sens,
        libre: [0; 2],
    }
}

impl Semis {
    fn relever(&mut self) {
        let p = &self.partie;
        self.evenements.clear();
        self.evenements
            .extend(p.evenements.iter().map(|e| traduire(e, p)));
    }
}

/// Texte de réglages non nul de `n` octets, ou les salles livrées si `n` vaut 0.
/// Rend un pointeur nul si le texte est illisible.
///
/// # Safety
/// `texte` désigne `n` octets lisibles.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn semis_nouveau(
    texte: *const u8,
    n: usize,
    graine: u64,
    salle: u32,
) -> *mut Semis {
    let texte = if n == 0 || texte.is_null() {
        niveaux::SALLES
    } else {
        match std::str::from_utf8(unsafe { std::slice::from_raw_parts(texte, n) }) {
            Ok(t) => t,
            Err(_) => return std::ptr::null_mut(),
        }
    };
    let Ok(reglages) = niveaux::lire(texte) else {
        return std::ptr::null_mut();
    };
    let mut partie = Partie::nouvelle(reglages, graine);
    if salle > 0 {
        partie.aller(salle);
    }
    let mut s = Semis {
        partie,
        cristaux: Vec::with_capacity(CASES * 2),
        horizon: Vec::with_capacity(CASES),
        evenements: Vec::with_capacity(256),
        etapes: Vec::with_capacity(64),
        pilote: None,
    };
    s.relever();
    Box::into_raw(Box::new(s))
}

/// # Safety
/// `s` vient de `semis_nouveau` et n'a pas encore été libéré.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn semis_liberer(s: *mut Semis) {
    if !s.is_null() {
        drop(unsafe { Box::from_raw(s) });
    }
}

/// # Safety
/// `s` est valide et n'est utilisé par aucun autre fil.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn semis_pas(s: *mut Semis, c: SemisCommandes) {
    let Some(s) = (unsafe { s.as_mut() }) else {
        return;
    };
    let borner = |v: f32| if v.is_finite() { f64::from(v) } else { 0. };
    s.partie.pas(Commandes {
        x: borner(c.x),
        y: borner(c.y),
        avance: c.avance != 0,
        lance: c.lance != 0,
        echange: c.echange != 0,
    });
    s.relever();
}

/// Ce que jouerait le robot au prochain pas : captures et contrôles.
///
/// # Safety
/// `s` est valide et n'est utilisé par aucun autre fil.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn semis_piloter(s: *mut Semis, graine: u64, bruit: f32) -> SemisCommandes {
    let Some(s) = (unsafe { s.as_mut() }) else {
        return SemisCommandes::default();
    };
    let pilote = s.pilote.get_or_insert_with(|| {
        let mut p = Pilote::nouveau(graine, Force::Un, f64::from(bruit));
        p.douceur = 0.055;
        p
    });
    let c = pilote.commandes(&s.partie);
    SemisCommandes {
        x: c.x as f32,
        y: c.y as f32,
        avance: u8::from(c.avance),
        lance: u8::from(c.lance),
        echange: 0,
        libre: 0,
    }
}

/// # Safety
/// `s` est valide.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn semis_etat(s: *const Semis) -> SemisEtat {
    let Some(s) = (unsafe { s.as_ref() }) else {
        return SemisEtat::default();
    };
    let p = &s.partie;
    let tenue = [p.vitre[0], p.vitre[1], p.z];
    let (boule, vitesse, couleur) = match (&p.vol, p.phase) {
        (Some(v), _) => (v.p, v.v, v.couleur),
        _ => (tenue, [0.; 3], p.file[0]),
    };
    SemisEtat {
        tick: p.tick,
        score: p.score,
        salle: p.salle,
        serie: p.serie,
        cran: p.cran,
        phase: p.phase as u8,
        boule_couleur: couleur,
        file: p.file,
        couleurs: p.regle.couleurs,
        vies: p.vies,
        presence: u8::from(p.phase != Phase::Fin),
        distance: (p.z * CZ) as f32,
        porte: (f64::from(p.grille.longueur) * CZ) as f32,
        section: (f64::from(p.grille.longueur + LIAISON) * CZ) as f32,
        envol: p.envol().map_or(-1., |(t, fin)| (t / fin) as f32),
        vitre: cm([p.vitre[0], p.vitre[1], p.z]),
        boule: cm(boule),
        vitesse: [
            (vitesse[0] * CX) as f32,
            (vitesse[1] * CY) as f32,
            (vitesse[2] * CZ) as f32,
        ],
        renvois: p.bilan.renvois,
        casses: p.bilan.casses,
        pousses: p.bilan.pousses,
        plus_grosse: p.bilan.plus_grosse,
        reculs: p.bilan.reculs,
        fentes: p.bilan.fentes,
        manques: p.bilan.manques,
        libre: 0,
    }
}

unsafe fn rendre<T>(v: &[T], sortie: *mut *const T) -> usize {
    if !sortie.is_null() {
        unsafe { *sortie = v.as_ptr() };
    }
    v.len()
}

/// Événements du dernier pas, valides jusqu'au pas suivant.
///
/// # Safety
/// `s` est valide ; `sortie` est nul ou inscriptible.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn semis_evenements(
    s: *const Semis,
    sortie: *mut *const SemisEvenement,
) -> usize {
    match unsafe { s.as_ref() } {
        Some(s) => unsafe { rendre(&s.evenements, sortie) },
        None => 0,
    }
}

/// Matière de la salle, éclats compris, valide jusqu'au prochain appel.
///
/// # Safety
/// `s` est valide et n'est utilisé par aucun autre fil ; `sortie` est inscriptible.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn semis_cristaux(s: *mut Semis, sortie: *mut *const SemisCristal) -> usize {
    let Some(s) = (unsafe { s.as_mut() }) else {
        return 0;
    };
    s.cristaux.clear();
    let v = &mut s.cristaux;
    s.partie.cristaux(|c| v.push(cristal(c)));
    unsafe { rendre(&s.cristaux, sortie) }
}

/// Matière de la salle suivante, déjà placée au-delà de la liaison.
///
/// # Safety
/// Comme `semis_cristaux`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn semis_horizon(s: *mut Semis, sortie: *mut *const SemisCristal) -> usize {
    let Some(s) = (unsafe { s.as_mut() }) else {
        return 0;
    };
    s.horizon.clear();
    let v = &mut s.horizon;
    s.partie.horizon(|c| v.push(cristal(c)));
    unsafe { rendre(&s.horizon, sortie) }
}

/// Trajet que la boule prendra si la vitre reste où elle est. `delai` reçoit
/// les secondes avant l'arrivée à la vitre. Rend 0 si la vitre ne couvre pas
/// le point d'arrivée.
///
/// # Safety
/// `s` est valide et n'est utilisé par aucun autre fil ; les sorties sont inscriptibles.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn semis_prevision(
    s: *mut Semis,
    chocs: u32,
    delai: *mut f32,
    sortie: *mut *const SemisEtape,
) -> usize {
    let Some(s) = (unsafe { s.as_mut() }) else {
        return 0;
    };
    s.etapes.clear();
    let v = &mut s.etapes;
    let r = s.partie.prevoir(chocs.min(12) as usize, |e: Etape| {
        v.push(SemisEtape {
            p: cm(e.p),
            genre: e.genre,
            couleur: e.couleur,
            libre: [0; 2],
            n: e.n,
        });
    });
    if let (Some((t, _)), false) = (r, delai.is_null()) {
        unsafe { *delai = t as f32 };
    }
    unsafe { rendre(&s.etapes, sortie) }
}

/// Point où la boule arrivera au plan de la vitre, et dans combien de temps.
/// Rend 0 si elle n'y revient pas (porte franchie ou horizon dépassé).
///
/// # Safety
/// `s` est valide ; les sorties sont inscriptibles.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn semis_arrivee(s: *const Semis, delai: *mut f32, point: *mut f32) -> u8 {
    let Some(s) = (unsafe { s.as_ref() }) else {
        return 0;
    };
    let p = &s.partie;
    if p.phase != Phase::Vol {
        return 0;
    }
    let Some((t, false, v, _)) = p.avenir(p.cran) else {
        return 0;
    };
    let c = cm(v.p);
    unsafe {
        *delai = t as f32;
        std::ptr::copy_nonoverlapping(c.as_ptr(), point, 3);
    }
    1
}

/// Nom de la salle en UTF-8, valide pendant la vie de la partie.
///
/// # Safety
/// `s` est valide ; `sortie` est inscriptible.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn semis_nom(s: *const Semis, sortie: *mut *const u8) -> usize {
    let Some(s) = (unsafe { s.as_ref() }) else {
        return 0;
    };
    let p = &s.partie;
    let n = p.reglages.modeles.len();
    if n == 0 {
        return 0;
    }
    unsafe {
        rendre(
            p.reglages.modeles[p.salle as usize % n].nom.as_bytes(),
            sortie,
        )
    }
}

/// Une salle de la partie, tirée comme elle le sera : longueur avec la liaison,
/// début puis fin de sa porte, en centimètres. Rend la taille du nom.
///
/// # Safety
/// `s` est valide ; `mesures` reçoit trois nombres et `nom` est inscriptible.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn semis_salle(
    s: *const Semis,
    salle: u32,
    mesures: *mut f32,
    nom: *mut *const u8,
) -> usize {
    let Some(s) = (unsafe { s.as_ref() }) else {
        return 0;
    };
    let p = &s.partie;
    let (g, _) = p.modele(salle);
    let pleine = |z: i32| (0..NX * NY).all(|i| g.couleur([i % NX, i / NX, z]) != 0);
    let debut = (0..g.longueur)
        .rev()
        .take_while(|&z| pleine(z))
        .last()
        .unwrap_or(g.longueur);
    let m = [g.longueur + LIAISON, debut, g.longueur].map(|v| (f64::from(v) * CZ) as f32);
    unsafe { std::ptr::copy_nonoverlapping(m.as_ptr(), mesures, 3) };
    let n = p.reglages.modeles.len();
    if n == 0 {
        return 0;
    }
    unsafe { rendre(p.reglages.modeles[salle as usize % n].nom.as_bytes(), nom) }
}

/// Tailles des structures, pour que l'hôte vérifie son en-tête au démarrage.
#[unsafe(no_mangle)]
pub extern "C" fn semis_tailles() -> u64 {
    let t = |n: usize| n as u64 & 0xffff;
    t(size_of::<SemisEtat>())
        | t(size_of::<SemisCristal>()) << 16
        | t(size_of::<SemisEvenement>()) << 32
        | t(size_of::<SemisEtape>()) << 48
}

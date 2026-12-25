//! Interface de C1 avec `simulation`. L'hôte possède l'état affiché. Chaque
//! appel le charge, le modifie, puis le publie. Pendant un pas, l'état est
//! aussi publié avant chaque sonde, car l'hôte y relit le tick courant.
use crate::bonus::{Aimant, Objet, Plan};
use crate::simulation::{Commandes, Etat, Evenement, Simulation, Sondes};
use std::ffi::c_void;
use std::slice;

const _: () = {
    assert!(size_of::<Etat>() == 680);
    assert!(std::mem::offset_of!(Etat, extras) == 200);
    assert!(std::mem::offset_of!(Etat, twin_paddle) == 664);
    assert!(size_of::<Evenement>() == 48);
    assert!(size_of::<Objet>() == 16 && size_of::<Aimant>() == 24);
    assert!(size_of::<CommandesHote>() == 24 && size_of::<SondesHote>() == 40);
};

#[repr(C)]
pub struct CommandesHote {
    x: f32,
    y: f32,
    absolue: bool,
    avance: bool,
    turbo: bool,
    lancer: bool,
    invincible: bool,
    limite: f64,
}
type Segment = unsafe extern "C" fn(*const c_void, Plan, f64, Plan, f64) -> bool;
type Point = unsafe extern "C" fn(*const c_void, Plan, f64) -> bool;
#[repr(C)]
pub struct SondesHote {
    contexte: *const c_void,
    raquette: Option<Segment>,
    sortie: Option<Point>,
    service: Option<Point>,
    collee: Option<Segment>,
}
struct Relais {
    hote: SondesHote,
    etat: *mut Etat,
}
fn plan([x, y]: [f64; 2]) -> Plan {
    Plan { x, y }
}
impl Relais {
    // Les pointeurs viennent de l'appel `ricochey_sim_pas` en cours.
    fn segment(
        &self,
        f: Option<Segment>,
        e: &Etat,
        a: ([f64; 2], f64),
        b: ([f64; 2], f64),
    ) -> bool {
        f.is_none_or(|f| unsafe {
            self.etat.write(*e);
            f(self.hote.contexte, plan(a.0), a.1, plan(b.0), b.1)
        })
    }
    fn point(&self, f: Option<Point>, e: &Etat, p: [f64; 2], z: f64) -> bool {
        f.is_none_or(|f| unsafe {
            self.etat.write(*e);
            f(self.hote.contexte, plan(p), z)
        })
    }
}
impl Sondes for Relais {
    fn raquette(&self, e: &Etat, avant: [f64; 2], z0: f64, point: [f64; 2], z1: f64) -> bool {
        self.segment(self.hote.raquette, e, (avant, z0), (point, z1))
    }
    fn sortie(&self, e: &Etat, p: [f64; 2], z: f64) -> bool {
        self.point(self.hote.sortie, e, p, z)
    }
    fn service(&self, e: &Etat, p: [f64; 2], z: f64) -> bool {
        self.point(self.hote.service, e, p, z)
    }
    fn collee(&self, e: &Etat, avant: [f64; 2], z0: f64, point: &mut [f64; 2], z1: f64) -> bool {
        // L'entrée C reçoit le point par valeur : elle ne peut pas le corriger.
        self.segment(self.hote.collee, e, (avant, z0), (*point, z1))
    }
}

/// Charge l'état de l'hôte, applique `f`, puis publie le résultat.
unsafe fn agir(s: *mut Simulation, e: *mut Etat, f: impl FnOnce(&mut Simulation)) {
    unsafe {
        let s = &mut *s;
        s.etat = e.read();
        f(s);
        e.write(s.etat);
    }
}
/// Une liste vide peut arriver avec un pointeur nul.
unsafe fn liste<'a, T>(p: *const T, n: usize) -> &'a [T] {
    if n == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(p, n) }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_creer() -> *mut Simulation {
    Box::into_raw(Box::new(Simulation::new()))
}
/// # Safety
/// `s` provient de `ricochey_sim_creer` ou de cette fonction.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ricochey_sim_copier(s: *const Simulation) -> *mut Simulation {
    Box::into_raw(Box::new(unsafe { (*s).clone() }))
}
/// # Safety
/// `s` est nul ou n'a pas encore été libéré.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ricochey_sim_liberer(s: *mut Simulation) {
    if !s.is_null() {
        drop(unsafe { Box::from_raw(s) });
    }
}
/// # Safety
/// `graine` désigne `n` octets lisibles.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ricochey_sim_reset(
    s: *mut Simulation,
    e: *mut Etat,
    graine: *const u8,
    n: usize,
    mode: u8,
    ferro: bool,
) {
    unsafe { agir(s, e, |s| s.reinitialiser(liste(graine, n), mode, ferro)) }
}
/// # Safety
/// Les sondes et leur contexte restent valides pendant l'appel et ne
/// modifient ni ce moteur ni son état.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ricochey_sim_pas(
    s: *mut Simulation,
    etat: *mut Etat,
    c: CommandesHote,
    hote: SondesHote,
) {
    let commandes = Commandes {
        x: c.x,
        y: c.y,
        absolue: c.absolue,
        avance: c.avance,
        turbo: c.turbo,
        lancer: c.lancer,
        invincible: c.invincible,
        limite: c.limite,
    };
    unsafe { agir(s, etat, |s| s.pas(commandes, &Relais { hote, etat })) }
}

macro_rules! actions {
    ($($nom:ident => $methode:ident($($a:ident: $t:ty),*);)*) => {$(
        /// # Safety
        /// `s` et `e` désignent un moteur et un état vivants, sans autre accès.
        #[unsafe(no_mangle)]
        pub unsafe extern "C" fn $nom(s: *mut Simulation, e: *mut Etat $(, $a: $t)*) {
            unsafe { agir(s, e, |s| s.$methode($($a),*)) }
        }
    )*};
}
actions! {
    ricochey_sim_section => section(stage: i32, garder: bool);
    ricochey_sim_victoire => victoire();
    ricochey_sim_brique => brique(cassee: bool);
    ricochey_sim_ramasser => ramasser(i: i32);
    ricochey_sim_rebond_porte => rebond_porte(centre: f64, fond: bool);
    ricochey_sim_rebond_extra => rebond_extra(i: i32, centre: f64, fond: bool, bumper: bool);
    ricochey_sim_rebond_obstacle => rebond_obstacle(centre: f64, fond: bool, bumper: bool);
    ricochey_sim_essai => essai(travel: f64, depth: f32, score: i32, temps: f32);
}
/// # Safety
/// `s` et `e` désignent un moteur et un état vivants, sans autre accès.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ricochey_sim_suivante(s: *mut Simulation, e: *mut Etat, stage: i32) {
    unsafe { agir(s, e, |s| s.suivante(stage, 0.)) }
}
/// # Safety
/// Mêmes conditions que les actions ci-dessus.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ricochey_sim_porte(s: *mut Simulation, e: *mut Etat, passee: bool) {
    unsafe {
        agir(s, e, |s| {
            if passee {
                s.porte_passee()
            } else {
                s.porte_touchee()
            }
        })
    }
}
/// # Safety
/// Mêmes conditions que les actions ci-dessus.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ricochey_sim_essai_raquette(
    s: *mut Simulation,
    e: *mut Etat,
    balle: Plan,
    raquette: Plan,
    z: f32,
    vz: f32,
) {
    unsafe {
        agir(s, e, |s| {
            s.essai_raquette([balle.x, balle.y], [raquette.x, raquette.y], z, vz)
        })
    }
}
/// # Safety
/// Les deux listes sont lisibles sur la longueur annoncée.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ricochey_sim_charger(
    s: &mut Simulation,
    bonus: *const Objet,
    nb: usize,
    aimants: *const Aimant,
    na: usize,
) {
    unsafe { s.charger(liste(bonus, nb), liste(aimants, na)) }
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_devoiler(s: &mut Simulation, i: i32) {
    s.devoiler(i)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_pris(s: &Simulation, i: i32) -> bool {
    s.est_pris(i)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_dimensions(s: &mut Simulation, d: Plan) {
    s.dimensions(d)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_plafond(s: &Simulation, stage: i32) -> f32 {
    s.plafond(stage)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_lancement(s: &Simulation, stage: i32) -> f32 {
    s.lancement(stage)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_virage(s: &mut Simulation, debut: f64) {
    s.virage = debut;
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_ramassage(s: &mut Simulation, actif: bool) {
    s.ramassage = actif;
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_rapide(s: &mut Simulation, actif: bool) {
    s.rapide = actif;
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_difficulte(s: &mut Simulation, d: i32) {
    s.difficulte = d.clamp(0, 2);
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_lire_difficulte(s: &Simulation) -> i32 {
    s.difficulte
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_ferro(s: &Simulation) -> bool {
    s.ferro
}

// Les lectures reçoivent un moteur constant : l'état de l'hôte est placé dans
// une copie légère, sans les bonus ni le journal.
fn lire(s: &Simulation, e: &Etat) -> Simulation {
    s.pour_lecture(*e)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_demi_raquette(s: &Simulation, e: &Etat, d: Plan) -> f32 {
    lire(s, e).demi_raquette(d)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_retour(s: &Simulation, e: &Etat, v: f32, centre: f64) -> f32 {
    lire(s, e).retour(v, centre)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_empreinte(s: &Simulation, e: &Etat, trajet: bool) -> u64 {
    if trajet {
        lire(s, e).empreinte_trajet()
    } else {
        // Les bonus déjà pris font partie de l'empreinte complète.
        let mut copie = s.clone();
        copie.etat = *e;
        copie.empreinte()
    }
}

/// Copie au plus `n` événements à partir de `debut` et renvoie leur total.
/// # Safety
/// `sortie` peut recevoir `n` événements, ou `n` vaut zéro.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ricochey_sim_journal(
    s: &Simulation,
    debut: usize,
    sortie: *mut Evenement,
    n: usize,
) -> usize {
    let source = s.evenements.get(debut..).unwrap_or(&[]);
    for (i, ev) in source.iter().take(n).enumerate() {
        unsafe { sortie.add(i).write(*ev) }
    }
    s.evenements.len()
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_sim_vider(s: &mut Simulation) {
    s.evenements.clear()
}

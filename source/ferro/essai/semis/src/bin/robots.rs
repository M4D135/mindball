//! Robots : ils jouent des parties entières et mesurent la règle.
//! usage : robots <fichier de salles> <parties> <bruit> [aleatoire|un|deux]

use semis::niveaux;
use semis::pilote::*;
use semis::salle::*;
use std::sync::atomic::{AtomicUsize, Ordering};

#[derive(Default, Clone)]
struct Mesure {
    salle: u32,
    ouverte: bool,
    temps: f64,
    coups: u32,
    casses: u32,
    grosse: u32,
    reculs: u32,
    fentes: u32,
    manques: u32,
    cran: i32,
    intervalles: Vec<f64>,
    matiere: usize,
}

fn jouer(reglages: &Reglages, salle: u32, graine: u64, force: Force, bruit: f64) -> Mesure {
    let mut p = Partie::nouvelle(reglages.clone(), graine);
    p.aller(salle);
    let mut m = Mesure {
        salle,
        ..Default::default()
    };
    let mut pilote = Pilote::nouveau(graine, force, bruit);
    pilote.avance = std::env::var("AVANCE").map_or(true, |v| v != "0");
    let mut dernier = 0.;
    let max = 120.;
    loop {
        let c = pilote.commandes(&p);
        p.pas(c);
        m.temps += PAS;
        for e in &p.evenements {
            match e {
                Evenement::Renvoi { .. } => {
                    m.intervalles.push(m.temps - dernier);
                    dernier = m.temps;
                }
                Evenement::Lancer { .. } => dernier = m.temps,
                Evenement::Porte { .. } => m.ouverte = true,
                Evenement::Fente { .. } => m.fentes += 1,
                Evenement::Manque { .. } => m.manques += 1,
                _ => {}
            }
        }
        m.matiere = m.matiere.max(p.grille.nombre());
        if m.ouverte || p.phase == Phase::Fin || m.temps > max {
            break;
        }
    }
    m.coups = p.bilan.renvois;
    m.casses = p.bilan.casses;
    m.grosse = p.bilan.plus_grosse;
    m.reculs = p.bilan.reculs;
    m.cran = p.cran;
    m
}

fn mediane(v: &mut [f64], q: f64) -> f64 {
    if v.is_empty() {
        return f64::NAN;
    }
    v.sort_by(f64::total_cmp);
    v[((v.len() - 1) as f64 * q) as usize]
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let texte = std::fs::read_to_string(&a[1]).expect("fichier de salles");
    let reglages = niveaux::lire(&texte).expect("salles lisibles");
    let parties: usize = a[2].parse().unwrap();
    let bruit: f64 = a[3].parse().unwrap();
    let force = match a.get(4).map(String::as_str) {
        Some("aleatoire") => Force::Aleatoire,
        Some("deux") => Force::Deux,
        _ => Force::Un,
    };
    let salles = reglages.modeles.len();
    let total = salles * parties;
    let suivant = AtomicUsize::new(0);
    let fils = std::thread::available_parallelism()
        .map_or(4, |n| n.get())
        .min(4);
    let mut tout: Vec<Mesure> = std::thread::scope(|s| {
        let v: Vec<_> = (0..fils)
            .map(|_| {
                s.spawn(|| {
                    let mut r = Vec::new();
                    loop {
                        let i = suivant.fetch_add(1, Ordering::Relaxed);
                        if i >= total {
                            return r;
                        }
                        r.push(jouer(
                            &reglages,
                            (i % salles) as u32,
                            i as u64 + 1,
                            force,
                            bruit,
                        ));
                    }
                })
            })
            .collect();
        v.into_iter().flat_map(|f| f.join().unwrap()).collect()
    });
    tout.sort_by_key(|m| m.salle);
    println!(
        "salle               ouverte  temps med/90%  coups med/90%  cassées  grosse  reculs  fentes  manques  matière  cran  intervalle 10/50/90%"
    );
    for s in 0..salles {
        let l: Vec<&Mesure> = tout.iter().filter(|m| m.salle == s as u32).collect();
        let col = |f: &dyn Fn(&Mesure) -> f64, q: f64| {
            mediane(&mut l.iter().map(|m| f(m)).collect::<Vec<_>>(), q)
        };
        let moy = |f: &dyn Fn(&Mesure) -> f64| l.iter().map(|m| f(m)).sum::<f64>() / l.len() as f64;
        let ouvertes = l.iter().filter(|m| m.ouverte).count();
        let mut i: Vec<f64> = l
            .iter()
            .flat_map(|m| m.intervalles.iter().copied())
            .collect();
        println!(
            "{:<18} {:>5.0} %  {:>5.0} /{:>4.0}    {:>4.0} /{:>4.0}   {:>6.0}  {:>6.0}  {:>6.1}  {:>6.2}  {:>7.2}  {:>7.0}  {:>4.0}   {:.2} / {:.2} / {:.2}",
            reglages.modeles[s].nom,
            100. * ouvertes as f64 / l.len() as f64,
            col(&|m| m.temps, 0.5),
            col(&|m| m.temps, 0.9),
            col(&|m| f64::from(m.coups), 0.5),
            col(&|m| f64::from(m.coups), 0.9),
            col(&|m| f64::from(m.casses), 0.5),
            col(&|m| f64::from(m.grosse), 0.5),
            moy(&|m| f64::from(m.reculs)),
            moy(&|m| f64::from(m.fentes)),
            moy(&|m| f64::from(m.manques)),
            col(&|m| m.matiere as f64, 0.5),
            col(&|m| f64::from(m.cran), 0.5),
            mediane(&mut i, 0.1),
            mediane(&mut i, 0.5),
            mediane(&mut i, 0.9),
        );
    }
}

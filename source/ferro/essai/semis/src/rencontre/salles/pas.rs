//! Salles du jeu. Rendre la main à l'hôte pour livrer les événements,
//! jamais entre la détection d'un contact et la règle qui le traite.
use super::super::{actes, cycle::*, gardiens::trip_gardien_pas};
use super::*;

const BRIQUES: i32 = 10;
const ENVAHISSEURS: i32 = 13;

#[repr(C)]
pub struct Lot {
    nombre: i32,
    fini: i32,
}

fn effet(sorte: i32, c: &Cible, suite: i32) -> Dit {
    Dit {
        sorte,
        x: c.x,
        y: c.y,
        z: c.z,
        genre: c.genre,
        a: c.a,
        suite,
    }
}

// Le centre de la boule dépasse le bord d'une brique quand elle tape un coin.
// Pour une boule de feu qui traverse, retrouver la position sur le segment.
fn choc(c: &Cible, avant: &Boule, b: &Boule, t: &Cycle) -> [f32; 2] {
    let contact = &t.trajet.contact;
    let point = |p: f32, q: f32, n: f32| {
        if b.feu && t.sorte == CASSE {
            p + (q - p) * contact.t
        } else {
            q - n * 0.5
        }
    };
    [
        (point(avant.x, b.x, contact.n[0]) - c.x).clamp(-c.lx, c.lx),
        (point(avant.y, b.y, contact.n[1]) - c.y).clamp(-c.ly, c.ly),
    ]
}

fn fond(avant: &mut [Boule; 6], t: &mut Cycle, dits: &mut [Dit]) -> i32 {
    // Face arrière de la salle dessinée dans RencontresImage.hpp, au-delà
    // de toutes les cibles. Le rayon porte sur la surface et non le centre.
    let z = 940.0 - t.rayon;
    let mut n = 0;
    for (a, b) in avant.iter_mut().zip(&mut t.boules[..t.nb as usize]) {
        if b.la && b.vz > 0.0 && b.z >= z {
            b.z = z;
            b.vz = -b.vz;
            *a = *b;
            dits[n] = Dit {
                sorte: actes::SORTE_DUR,
                x: b.x,
                y: b.y,
                z: b.z,
                ..Dit::default()
            };
            n += 1;
        }
    }
    n as i32
}

// Une frappe et au plus NB_CIBLES annonces en chaîne. Une autre boule
// reprend le même cycle dans un nouveau lot, sans rouvrir le pas.
#[unsafe(no_mangle)]
pub extern "C" fn trip_arcade_pas(
    e: &mut Situation,
    c: &mut Cibles,
    p: &mut [f32; 8],
    tirage: &mut u32,
    m: &Cadre,
    avant: &mut [Boule; 6],
    t: &mut Cycle,
    impacts: &mut [[f32; 2]; NB_CIBLES],
    dits: &mut [Dit; NB_CIBLES + 1],
) -> Lot {
    loop {
        let action = trip_rencontre_cycle(e, c, avant, t);
        match action {
            RETOUR_FINI => {
                let nombre = if e.phase == actes::JOUE {
                    fond(avant, t, dits)
                } else {
                    0
                };
                return Lot { nombre, fini: 1 };
            }
            RETOUR_TERMINAL => {
                // Même le dernier pas du chronomètre peut porter un impact.
                let i = fond(avant, t, dits);
                dits[i as usize] = Dit {
                    sorte: t.sorte,
                    ..Dit::default()
                };
                return Lot {
                    nombre: i + 1,
                    fini: 1,
                };
            }
            RETOUR_DIRE => {
                dits[0] = effet(t.sorte, &c[t.cible as usize], e.suite);
                return Lot { nombre: 1, fini: 0 };
            }
            RETOUR_PAS => {
                // Comme dans la fiche d'origine, la salle ne reçoit ici
                // qu'une copie de la première boule vivante.
                let mut b = if t.i < 0 {
                    t.rien
                } else {
                    t.boules[t.i as usize]
                };
                let nombre = if m.numero == ENVAHISSEURS {
                    let mut lancers = [0; 2];
                    let n = trip_gardien_pas(
                        m.numero,
                        c,
                        p,
                        tirage,
                        m.rang,
                        e.depuis,
                        m.mx,
                        m.my,
                        &b,
                        &m.vitre,
                        m.dt,
                        &mut lancers,
                    );
                    for (i, &j) in lancers[..n as usize].iter().enumerate() {
                        dits[i] = effet(LANCE, &c[j as usize], e.suite);
                    }
                    n
                } else {
                    trip_salle(e, c, p, tirage, m, &mut b, dits.first_chunk_mut().unwrap())
                };
                if nombre > 0 {
                    return Lot { nombre, fini: 0 };
                }
            }
            RETOUR_SIGNALER => {
                let k = t.cible as usize;
                let cible = &c[k];
                dits[0] = effet(t.sorte, cible, e.suite);
                if m.numero == ENVAHISSEURS {
                    return Lot { nombre: 1, fini: 0 };
                }
                if m.numero == BRIQUES && t.i >= 0 && cible.genre == briques::BRIQUE {
                    let i = t.i as usize;
                    impacts[k] = choc(cible, &avant[i], &t.boules[i], t);
                }
                let b = if t.i < 0 {
                    &mut t.rien
                } else {
                    &mut t.boules[t.i as usize]
                };
                let coup = Cadre {
                    indice: t.cible,
                    morte: i32::from(matches!(t.sorte, CASSE | actes::SORTE_PRISE)),
                    dt: 0.,
                    vitre: Vitre::default(),
                    ..*m
                };
                let n = trip_salle(e, c, p, tirage, &coup, b, dits.last_chunk_mut().unwrap());
                return Lot {
                    nombre: 1 + n,
                    fini: 0,
                };
            }
            _ => unreachable!(),
        }
    }
}

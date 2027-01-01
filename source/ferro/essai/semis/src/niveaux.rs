//! Lecture des réglages et des salles depuis un texte simple.

use crate::salle::{Modele, Reglages};

pub const SALLES: &str = include_str!("../salles.txt");

fn nombre<T: std::str::FromStr>(v: Option<&str>, ligne: usize) -> Result<T, String> {
    v.and_then(|v| v.parse().ok())
        .ok_or_else(|| format!("ligne {ligne} : nombre attendu"))
}

pub fn lire(texte: &str) -> Result<Reglages, String> {
    let mut r = Reglages::default();
    let mut lignes = texte
        .lines()
        .enumerate()
        .map(|(i, l)| (i + 1, l.split('#').next().unwrap_or("").trim()))
        .filter(|(_, l)| !l.is_empty());
    while let Some((i, l)) = lignes.next() {
        let mut mots = l.split_whitespace();
        let cle = mots.next().unwrap_or("");
        match cle {
            "vitesse_profondeur" => r.regle.vz = nombre(mots.next(), i)?,
            "vitesse_largeur" => r.regle.vx = nombre(mots.next(), i)?,
            "vitesse_hauteur" => r.regle.vy = nombre(mots.next(), i)?,
            "pousse_paroi" => r.regle.pousse_mur = nombre(mots.next(), i)?,
            "pousse_autre" => r.regle.pousse_autre = nombre(mots.next(), i)?,
            "traverse" => r.regle.traverse = nombre::<u8>(mots.next(), i)? != 0,
            "couleurs" => r.regle.couleurs = nombre::<u8>(mots.next(), i)?.clamp(2, 4),
            "visee_lineaire" => r.lineaire = nombre(mots.next(), i)?,
            "duree_cran" => r.cran = nombre(mots.next(), i)?,
            "distance" => r.distance = nombre(mots.next(), i)?,
            "vies" => r.vies = nombre(mots.next(), i)?,
            "echange" => r.echange = nombre::<u8>(mots.next(), i)? != 0,
            "paquets" => r.paquets = nombre::<u8>(mots.next(), i)? != 0,
            "salle" => r.modeles.push(Modele {
                nom: l[cle.len()..].trim().to_string(),
                longueur: 14,
                couleurs: r.regle.couleurs,
                murs: Vec::new(),
            }),
            "longueur" | "teintes" | "couche" => {
                let n: i32 = nombre(mots.next(), i)?;
                let m = r
                    .modeles
                    .last_mut()
                    .ok_or(format!("ligne {i} : aucune salle"))?;
                match cle {
                    "longueur" => m.longueur = n,
                    "teintes" => m.couleurs = n.clamp(2, 4) as u8,
                    _ => {
                        let mut mur = [[0u8; 6]; 3];
                        for rang in &mut mur {
                            let (j, l) = lignes
                                .next()
                                .ok_or(format!("ligne {i} : couche tronquée"))?;
                            if l.chars().count() != 6 {
                                return Err(format!("ligne {j} : six cases attendues"));
                            }
                            for (c, x) in l.chars().zip(rang.iter_mut()) {
                                *x = match c {
                                    '.' => 0,
                                    '1'..='4' => c as u8 - b'0',
                                    _ => return Err(format!("ligne {j} : case « {c} » inconnue")),
                                };
                            }
                        }
                        m.murs.push((n, mur));
                    }
                }
            }
            _ => return Err(format!("ligne {i} : « {cle} » inconnu")),
        }
    }
    Ok(r)
}

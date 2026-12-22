//! Côté Rust de controles/comparer-ressources.sh. Même flux que l’original :
//! un état, une longueur et des octets pour chaque cas.
use ricochey::ressources::{demi::demi, environnement, maillages, masque};
use std::{
    env, fs,
    io::{self, BufWriter, Write},
};

struct Cas(Vec<u8>, usize);
impl Cas {
    fn mot(&mut self) -> Option<u32> {
        let o = self.0.get(self.1..self.1 + 4)?;
        self.1 += 4;
        Some(u32::from_le_bytes([o[0], o[1], o[2], o[3]]))
    }
    fn bloc(&mut self) -> Vec<u8> {
        let n = self.mot().expect("taille du cas") as usize;
        self.1 += n;
        self.0[self.1 - n..self.1].to_vec()
    }
}

fn main() -> io::Result<()> {
    let arguments: Vec<String> = env::args().skip(1).collect();
    let [genre, fichier] = arguments.as_slice() else {
        panic!("ressources_c1 GENRE CAS")
    };
    let mut cas = Cas(fs::read(fichier)?, 0);
    let mut sortie = BufWriter::new(io::stdout().lock());
    match genre.as_str() {
        "masques" => {
            while let Some(cible) = cas.mot() {
                let (etat, octets) = match masque(&cas.bloc(), cible) {
                    Ok(rgba) => (0, rgba),
                    Err(e) => (1, e.into_bytes()),
                };
                sortie.write_all(&[etat])?;
                sortie.write_all(&(octets.len() as u32).to_le_bytes())?;
                sortie.write_all(&octets)?;
            }
        }
        "maillages" => {
            while cas.1 < cas.0.len() {
                let resultat = maillages::exporter(&cas.bloc());
                let octets = resultat.as_deref().unwrap_or_default();
                sortie.write_all(&[resultat.is_none().into()])?;
                sortie.write_all(&(octets.len() as u32).to_le_bytes())?;
                sortie.write_all(octets)?;
            }
        }
        "demis" => {
            for o in cas.0.as_chunks::<8>().0 {
                let code = demi(f64::from_le_bytes(*o)).map_or(u32::MAX, u32::from);
                sortie.write_all(&code.to_le_bytes())?;
            }
        }
        // Radiances en double précision, avant leur conversion.
        "radiances" => {
            while let (Some(w), Some(h)) = (cas.mot(), cas.mot()) {
                sortie.write_all(&w.to_le_bytes())?;
                sortie.write_all(&h.to_le_bytes())?;
                let mut erreur = Ok(());
                environnement::calculer(w, h, |pixel| {
                    for canal in pixel {
                        if erreur.is_ok() {
                            erreur = sortie.write_all(&canal.to_le_bytes());
                        }
                    }
                });
                erreur?;
            }
        }
        _ => panic!("genre inconnu"),
    }
    sortie.flush()
}

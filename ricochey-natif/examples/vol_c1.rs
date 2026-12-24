//! Côté Rust de `controles/comparer-rendu-mac.sh`, pour ce que le rendu lit
//! de la partie : même flux que `controles/rendu-mac-vol.cpp`.
#[cfg(target_os = "macos")]
mod banc {
    use ricochey::decors::Plateforme;
    use ricochey::modes::Mode;
    use ricochey::partie::Partie;
    use ricochey::reprise::{Reprise, SECTIONS};
    use ricochey_natif::rendu_mac::Vol;
    use std::io::Write;

    fn lire(flux: &mut Vec<u8>, p: &Partie) {
        let v = Vol::lire(p);
        flux.extend(v.tick.to_le_bytes());
        flux.extend(v.trajet.to_le_bytes());
        flux.extend(v.secteur.to_le_bytes());
        flux.extend(v.raquette.x.to_le_bytes());
        flux.extend(v.raquette.y.to_le_bytes());
        flux.push(u8::from(v.jumelle.is_some()));
        if let Some(j) = v.jumelle {
            flux.extend(j.x.to_le_bytes());
            flux.extend(j.y.to_le_bytes());
        }
        flux.extend(v.demi_raquette.to_le_bytes());
        flux.extend(v.temps.to_le_bytes());
        flux.extend([v.arcade, v.clair, v.sombre, v.reacteur, v.reacteur_suivant].map(u8::from));
        flux.extend(v.portee.to_le_bytes());
    }
    /// Vol au pilote, avec la seconde raquette posée à mi-course une fois sur trois.
    fn voler(flux: &mut Vec<u8>, p: &mut Partie, rang: i32) {
        p.fenetre(1100., 690.);
        lire(flux, p);
        for t in 0..24 {
            let mut c = p.pilote();
            c.lancer = p.etat().ball_stuck;
            p.pas(&c);
            if t == 12 && rang % 3 == 0 {
                let e = p.etat_mut();
                e.twin_active = true;
                e.twin_paddle = [0.25, -0.5].into();
            }
            lire(flux, p);
        }
    }
    pub fn executer(sortie: &std::path::Path) -> std::io::Result<()> {
        let mut flux = Vec::new();
        for k in 0..=SECTIONS {
            let mut p = Partie::new(true, Plateforme::Mac);
            let ok = p.reprendre_voyage(&Reprise {
                section: k,
                vies: 5,
                bareme: 2,
                ..Reprise::default()
            });
            flux.push(u8::from(ok));
            if ok {
                voler(&mut flux, &mut p, k);
            }
        }
        for mode in 0..3u8 {
            for section in 0..50 {
                let mut p = Partie::new(true, Plateforme::Mac);
                let ok = p.demarrer(Mode(mode), section, 1);
                flux.push(u8::from(ok));
                if ok {
                    voler(&mut flux, &mut p, section + i32::from(mode));
                }
            }
        }
        std::fs::File::create(sortie)?.write_all(&flux)
    }
}

fn main() {
    #[cfg(target_os = "macos")]
    {
        let Some(sortie) = std::env::args_os().nth(1) else {
            eprintln!("usage : vol_c1 FLUX");
            std::process::exit(2);
        };
        if let Err(e) = banc::executer(sortie.as_ref()) {
            eprintln!("vol_c1 : {e}");
            std::process::exit(1);
        }
    }
}

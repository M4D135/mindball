//! Côté Rust de `controles/comparer-rendu-mac.sh` : rejoue image par image
//! l'état relevé dans le client Mac d'origine (`rendu-mac-etat.mm`) et le
//! rend hors écran avec le moteur. La bibliothèque de relevé, glissée dans ce
//! programme comme dans le client, note les commandes Metal et les pixels.
//!
//! `rendu_mac_c1 RESSOURCES RELEVE SORTIE` : ressources du jeu, dossier du
//! relevé d'origine (`entrees.bin`, `captures.txt`), dossier des captures PNG.
#[cfg(target_os = "macos")]
mod banc {
    use ferro_rendu::V4;
    use objc2::Message;
    use objc2::rc::{Retained, autoreleasepool};
    use objc2_metal::MTLCreateSystemDefaultDevice;
    use ricochey::decors::vitrail::Collecte;
    use ricochey::decors::{Camera, Pose};
    use ricochey::effets::{Effets, Etincelle, Fissure, Front, Lumiere, Motif};
    use ricochey::scene::{ContactsSol, Dessin, PorteActive, Reflet, Scene};
    use ricochey::types::{GenreBonus, Trou, V};
    use ricochey_natif::menu_mac::{Toile, verre};
    use ricochey_natif::rendu_mac::ressources::{Appareil, FORMES, Texture};
    use ricochey_natif::rendu_mac::{
        Cible, Image, Jeu, Moteur, Navette, Options, Phase, Rythme, Tableau, Vol, envoyer,
    };
    use std::collections::HashMap;
    use std::path::Path;
    use std::sync::atomic::{AtomicU32, Ordering::Relaxed};

    /// Bilan écrit à la sortie du programme : le relevé peut l'arrêter avant
    /// la fin du fichier (`RELEVE_FIN`).
    static IMAGES: AtomicU32 = AtomicU32::new(0);
    static CAPTURES: AtomicU32 = AtomicU32::new(0);
    static RYTHMES: AtomicU32 = AtomicU32::new(0);
    static RYTHMES_VIFS: AtomicU32 = AtomicU32::new(0);
    unsafe extern "C" {
        fn atexit(rappel: extern "C" fn()) -> i32;
    }
    extern "C" fn bilan() {
        println!(
            "{} images rejouées, {} captures écrites, {} rythmes recalculés dont {} en musique",
            IMAGES.load(Relaxed),
            CAPTURES.load(Relaxed),
            RYTHMES.load(Relaxed),
            RYTHMES_VIFS.load(Relaxed)
        );
    }

    /// Lecture du relevé, petit-boutiste ; `None` à la fin du fichier.
    struct Lecteur<'a>(&'a [u8]);
    impl<'a> Lecteur<'a> {
        fn octets(&mut self, n: usize) -> Option<&'a [u8]> {
            let (tete, reste) = self.0.split_at_checked(n)?;
            self.0 = reste;
            Some(tete)
        }
        fn tableau<const N: usize>(&mut self) -> Option<[u8; N]> {
            self.octets(N)?.try_into().ok()
        }
        fn u8(&mut self) -> Option<u8> {
            Some(self.tableau::<1>()?[0])
        }
        fn vrai(&mut self) -> Option<bool> {
            Some(self.u8()? != 0)
        }
        fn u32(&mut self) -> Option<u32> {
            self.tableau().map(u32::from_le_bytes)
        }
        fn i32(&mut self) -> Option<i32> {
            self.tableau().map(i32::from_le_bytes)
        }
        fn u64(&mut self) -> Option<u64> {
            self.tableau().map(u64::from_le_bytes)
        }
        fn i64(&mut self) -> Option<i64> {
            self.tableau().map(i64::from_le_bytes)
        }
        fn f32(&mut self) -> Option<f32> {
            self.tableau().map(f32::from_le_bytes)
        }
        fn f64(&mut self) -> Option<f64> {
            self.tableau().map(f64::from_le_bytes)
        }
        fn v4(&mut self) -> Option<V4> {
            Some(V4([self.f32()?, self.f32()?, self.f32()?, self.f32()?]))
        }
        fn v(&mut self) -> Option<V> {
            Some(V::new(self.f64()?, self.f64()?))
        }
        fn texte(&mut self) -> Option<String> {
            let n = self.u32()? as usize;
            String::from_utf8(self.octets(n)?.to_vec()).ok()
        }
        fn pose(&mut self) -> Option<Pose> {
            Some(Pose {
                centre: self.v4()?,
                taille: self.v4()?,
                angles: self.v4()?,
                teinte: self.v4()?,
                matiere: self.v4()?,
                ouvertures: [[self.v4()?, self.v4()?], [self.v4()?, self.v4()?]],
            })
        }
        fn genre(&mut self) -> Option<GenreBonus> {
            Some(GenreBonus::TOUS.get(usize::from(self.u8()?))?.0)
        }
    }

    /// Première partie d'une image : ce que le client avait en main à sa
    /// première passe.
    struct Entree {
        numero: u32,
        /// Rang de l'image dans le client, qui date aussi son horloge d'essai.
        image: u32,
        en_musique: bool,
        pose: bool,
        largeur: f64,
        hauteur: f64,
        confort: bool,
        navette_demandee: bool,
        plan_exterieur: bool,
        navette: Navette,
        jeu: Option<(Scene, Effets, Collecte, Vol)>,
    }
    struct Fin {
        ecran: u8,
        confort: bool,
        reduire_transparence: bool,
        /// Largeur, hauteur et pixels BGRA du tableau de bord.
        menu: Option<(i32, i32, Vec<u8>)>,
    }

    fn scene(l: &mut Lecteur, noms: &mut HashMap<String, &'static str>) -> Option<Scene> {
        let mut s = Scene {
            vue: Camera {
                projection: l.v4()?,
                monde: l.v4()?,
                ambiance: l.v4()?,
                neon: l.v4()?,
                oeil: l.v4()?,
            },
            vue_axiale: l.vrai()?,
            ..Scene::default()
        };
        s.reflet = Reflet {
            tint: [l.v4()?, l.v4()?],
            mat: [l.v4()?, l.v4()?],
            neon: [l.v4()?, l.v4()?],
            sections: l.v4()?,
            raquette: l.v4()?,
            glow: l.v4()?,
            atmosphere: l.v4()?,
            arcade: l.v4()?,
            chroma: l.v4()?,
            optique: l.v4()?,
            onde: l.v4()?,
            onde_bis: l.v4()?,
            rythme: l.v4()?,
            pulsation: V4::default(),
        };
        let mut c = ContactsSol::default();
        for v in c.empreintes.iter_mut().chain(&mut c.parametres) {
            *v = l.v4()?;
        }
        (c.compteur, c.appuis, c.poids_appuis) = (l.v4()?, l.v4()?, l.v4()?);
        s.contacts_sol = c;
        for t in &mut s.textures {
            // Les noms de matière du jeu sont des constantes : ceux du relevé
            // sont gardés pour la durée du banc.
            let nom = l.texte()?;
            *t = *noms
                .entry(nom.clone())
                .or_insert_with(|| Box::leak(nom.into_boxed_str()));
        }
        for _ in 0..l.u32()? {
            s.objets.push(Dessin {
                pose: l.pose()?,
                forme: *FORMES.get(usize::try_from(l.i32()?).ok()?)?,
                secteur: l.i32()?,
                porte: l.i32()?,
            });
        }
        for _ in 0..l.u32()? {
            let mut p = PorteActive {
                cle: l.i32()?,
                largeur: l.f32()?,
                hauteur: l.f32()?,
                epaisseur: l.f32()?,
                trous: Vec::new(),
            };
            for _ in 0..l.u32()? {
                p.trous.push(Trou {
                    forme: l.texte()?.into(),
                    mode: l.texte()?.into(),
                    axe: l.texte()?.into(),
                    rotation: l.f32()?,
                    x: l.f32()?,
                    y: l.f32()?,
                    largeur: l.f32()?,
                    hauteur: l.f32()?,
                    periode: l.f32()?,
                    amplitude: l.f32()?,
                    phase: l.f32()?,
                    ouverture: l.f32()?,
                    fermeture: l.f32()?,
                    transition: l.f32()?,
                    contour: l.vrai()?,
                });
            }
            s.portes.push(p);
        }
        Some(s)
    }
    fn effets(l: &mut Lecteur) -> Option<Effets> {
        let mut e = Effets::default();
        for x in &mut e.elements {
            *x = Etincelle {
                p: l.v4()?,
                v: l.v4()?,
                c: l.v4()?,
                reste: l.f32()?,
                duree: l.f32()?,
                taille: l.f32()?,
            };
        }
        e.impact = Lumiere {
            position: l.v4()?,
            teinte: l.v4()?,
        };
        for f in &mut e.fronts {
            *f = Front {
                origine: l.v4()?,
                age: l.f32()?,
            };
        }
        for _ in 0..l.u32()? {
            e.fissures.push(Fissure {
                bille: l.v()?,
                graine: l.u32()?,
                flash: l.f32()?,
            });
        }
        e.derniere_perte = l.v()?;
        e.vies = l.i32()?;
        e.age_impact = l.f32()?;
        e.danger = l.f32()?;
        e.passage = l.f32()?;
        e.victoire = l.f32()?;
        e.prise = l.f32()?;
        e.force = l.f32()?;
        e.qualite = l.i32()?;
        e.ancien = l.i32()?;
        e.span_ancien = l.f32()?;
        e.curseur = l.u32()?;
        e.generation = l.u32()?;
        e.arcade = l.f32()?;
        e.quantite_radio = l.f32()?;
        e.duree_vision = l.f32()?;
        e.vision_ramassee = l.vrai()?;
        e.capsule_son = l.genre()?;
        e.motif = match l.i32()? {
            0 => Motif::Prisme,
            1 => Motif::Rangee,
            2 => Motif::Orbites,
            3 => Motif::Courant,
            _ => return None,
        };
        e.couleur_arcade = l.v4()?;
        e.signature_vision = l.v4()?;
        e.bonus_visuels = l.u32()?;
        Some(e)
    }
    fn entree(l: &mut Lecteur, noms: &mut HashMap<String, &'static str>) -> Option<Entree> {
        if l.u32()? != 0x474d_4952 {
            return None;
        }
        let numero = l.u32()?;
        let image = l.u32()?;
        let (largeur, hauteur) = (l.f64()?, l.f64()?);
        let en_jeu = l.vrai()?;
        let confort = l.vrai()?;
        let (en_musique, pose) = (l.vrai()?, l.vrai()?);
        let (navette_demandee, plan_exterieur) = (l.vrai()?, l.vrai()?);
        let navette = Navette {
            lacet: l.f32()?,
            tangage: l.f32()?,
            position: l.f32()?,
        };
        let jeu = if en_jeu {
            let s = scene(l, noms)?;
            let e = effets(l)?;
            let c = Collecte {
                active: l.vrai()?,
                tick: l.u64()?,
                tick_collecte: l.u64()?,
                index: l.i32()?,
                base: l.f32()?,
                span: l.f32()?,
                genre: l.genre()?,
            };
            let (tick, trajet, secteur, raquette) = (l.i64()?, l.f64()?, l.i32()?, l.v()?);
            let (double, jumelle) = (l.vrai()?, l.v()?);
            let (demi_raquette, temps, arcade) = (l.f32()?, l.f32()?, l.vrai()?);
            let lumiere = l.texte()?;
            let vol = Vol {
                tick,
                trajet,
                secteur,
                raquette,
                jumelle: double.then_some(jumelle),
                demi_raquette,
                temps,
                arcade,
                clair: lumiere == "bright",
                sombre: lumiere == "dark",
                reacteur: l.vrai()?,
                reacteur_suivant: l.vrai()?,
                portee: l.f32()?,
            };
            Some((s, e, c, vol))
        } else {
            None
        };
        Some(Entree {
            numero,
            image,
            en_musique,
            pose,
            largeur,
            hauteur,
            confort,
            navette_demandee,
            plan_exterieur,
            navette,
            jeu,
        })
    }
    fn fin(l: &mut Lecteur, numero: u32) -> Option<Fin> {
        if l.u32()? != 0x4e49_4652 || l.u32()? != numero {
            return None;
        }
        let (ecran, confort, reduire_transparence) = (l.u8()?, l.vrai()?, l.vrai()?);
        let menu = if l.vrai()? {
            let (w, h) = (l.u32()?, l.u32()?);
            let total = (w as usize).checked_mul(h as usize)?.checked_mul(4)?;
            let mut pixels = Vec::with_capacity(total);
            for _ in 0..l.u32()? {
                let (suite, pixel) = (l.u32()? as usize, l.tableau::<4>()?);
                if pixels.len() + suite * 4 > total {
                    return None;
                }
                for _ in 0..suite {
                    pixels.extend_from_slice(&pixel);
                }
            }
            if pixels.len() != total {
                return None;
            }
            Some((i32::try_from(w).ok()?, i32::try_from(h).ok()?, pixels))
        } else {
            None
        };
        Some(Fin {
            ecran,
            confort,
            reduire_transparence,
            menu,
        })
    }

    /// Réel écrit par `%a` ou en décimal, comme le relit le client.
    fn reel(texte: &str) -> Option<f32> {
        let Some(hexa) = texte.strip_prefix("0x") else {
            return texte.parse().ok();
        };
        let (mantisse, exposant) = hexa.split_once('p')?;
        let (entier, fraction) = mantisse.split_once('.').unwrap_or((mantisse, ""));
        let mut valeur = u64::from_str_radix(entier, 16).ok()? as f64;
        for (i, c) in fraction.chars().enumerate() {
            valeur += f64::from(c.to_digit(16)?) * 16f64.powi(-(i as i32) - 1);
        }
        Some((valeur * 2f64.powi(exposant.parse().ok()?)) as f32)
    }
    /// Phases musicales d'un essai rejoué (`FERRO_PHASES`), par rang d'image.
    fn phases(chemin: &Path) -> Result<HashMap<u32, Phase>, String> {
        let texte = std::fs::read_to_string(chemin).map_err(|e| e.to_string())?;
        let mut phases = HashMap::new();
        for ligne in texte.lines() {
            let mots: Vec<_> = ligne.split_whitespace().collect();
            let lue = || {
                let [image, temps, mesure, basses, audible] = mots[..] else {
                    return None;
                };
                let phase = Phase {
                    temps: reel(temps)?,
                    mesure: reel(mesure)?,
                    basses: reel(basses)?,
                    audible: audible.parse::<u32>().ok()? != 0,
                };
                Some((image.parse().ok()?, phase))
            };
            let (image, phase) = lue().ok_or(format!("phase illisible : {ligne}"))?;
            phases.insert(image, phase);
        }
        Ok(phases)
    }
    /// Horloge du client à l'essai : soixante images par seconde depuis 10 s.
    fn pas_de_temps(image: u32) -> f64 {
        let t = |i: u32| 10. + f64::from(i) / 60.;
        if image == 0 {
            0.
        } else {
            (t(image) - t(image - 1)).min(0.1)
        }
    }

    /// Tableau de bord relevé dans le client, envoyé par la toile du menu.
    struct Rejeu<'a> {
        toile: &'a mut Toile,
        menu: &'a (i32, i32, Vec<u8>),
    }
    impl Tableau for Rejeu<'_> {
        fn peindre(
            &mut self,
            gpu: &Appareil,
            largeur: i32,
            hauteur: i32,
        ) -> Result<Retained<Texture>, String> {
            let (w, h, pixels) = self.menu;
            if (*w, *h) != (largeur, hauteur) {
                return Err(format!(
                    "tableau de {w}×{h} relevé, {largeur}×{hauteur} demandé"
                ));
            }
            let texture = self
                .toile
                .ouvrir(gpu, largeur, hauteur, 1., false)?
                .retain();
            let image = self.toile.octets();
            if image.len() != pixels.len() {
                return Err("toile et relevé de tailles différentes".into());
            }
            image.copy_from_slice(pixels);
            if !envoyer(&texture, image) {
                return Err("envoi du tableau".into());
            }
            Ok(texture)
        }
    }

    pub fn executer(ressources: &Path, releve: &Path, sortie: &Path) -> Result<(), String> {
        let lire = |nom: &str| std::fs::read(releve.join(nom)).map_err(|e| format!("{nom} : {e}"));
        let entrees = lire("entrees.bin")?;
        let mut captures = HashMap::new();
        for ligne in String::from_utf8_lossy(&lire("captures.txt")?).lines() {
            if let Some((numero, nom)) = ligne.split_once(' ')
                && let Ok(numero) = numero.parse::<u32>()
            {
                captures.insert(numero, nom.to_owned());
            }
        }
        std::fs::create_dir_all(sortie).map_err(|e| e.to_string())?;
        let gpu = MTLCreateSystemDefaultDevice().ok_or("aucun GPU Metal")?;
        let options = Options::essai(|nom| std::env::var(nom).ok());
        let mut moteur = Moteur::nouveau(&gpu, ressources, options)?;
        let mut toile = Toile::default();
        // Avec les phases musicales de l'essai, le rythme du décor se recalcule
        // et doit redonner celui que le client a posé dans chaque scène.
        let phases = match std::env::var_os("FERRO_PHASES") {
            Some(chemin) => Some(phases(Path::new(&chemin))?),
            None => None,
        };
        let mut rythme = Rythme::default();
        // SAFETY: fonction de la bibliothèque C, appelée une fois avec un rappel sans état.
        unsafe { atexit(bilan) };
        let mut noms = HashMap::new();
        let mut l = Lecteur(&entrees);
        let mut images = 0u32;
        while !l.0.is_empty() {
            IMAGES.store(images + 1, Relaxed);
            let e =
                entree(&mut l, &mut noms).ok_or(format!("image {images} : relevé illisible"))?;
            let f = fin(&mut l, e.numero).ok_or(format!("image {images} : fin illisible"))?;
            if let (Some(phases), Some((scene, ..)), false) = (&phases, &e.jeu, e.pose) {
                let phase = *phases
                    .get(&e.image)
                    .ok_or(format!("image {images} : phase musicale absente"))?;
                let attendu = rythme.avancer(phase, e.en_musique, e.confort, pas_de_temps(e.image));
                if attendu.0.map(f32::to_bits) != scene.reflet.rythme.0.map(f32::to_bits) {
                    return Err(format!(
                        "image {images} : rythme {attendu:?}, {:?} dans le client",
                        scene.reflet.rythme
                    ));
                }
                RYTHMES.fetch_add(1, Relaxed);
                RYTHMES_VIFS.fetch_add(u32::from(attendu.0[2] != 0.), Relaxed);
            }
            autoreleasepool(|_| -> Result<(), String> {
                if !moteur.file_libre()? {
                    return Err("file de rendu pleine".into());
                }
                moteur.hors_ecran(e.largeur, e.hauteur)?;
                let montrer = moteur.navette_prete(e.navette_demandee) && e.plan_exterieur;
                let image = Image {
                    largeur: e.largeur,
                    hauteur: e.hauteur,
                    jeu: e.jeu.as_ref().map(|(scene, effets, collecte, vol)| Jeu {
                        scene,
                        effets,
                        collecte,
                        vol: *vol,
                        navette: montrer.then_some(e.navette),
                    }),
                    confort: e.confort,
                    // Pause, fin ou victoire : le dialogue est visible.
                    panneau: verre::diffusion(f.ecran >= 5, f.confort, f.reduire_transparence),
                };
                let mut rejeu = f.menu.as_ref().map(|menu| Rejeu {
                    toile: &mut toile,
                    menu,
                });
                let tableau = rejeu.as_mut().map(|r| r as &mut dyn Tableau);
                let nom = captures.get(&e.numero);
                let capture = moteur.rendre(&image, tableau, &Cible::HorsEcran, nom.is_some())?;
                if let (Some(nom), Some(mut capture)) = (nom, capture) {
                    if !capture.ecrire_png(&sortie.join(nom)) {
                        return Err(format!("capture {nom} non écrite"));
                    }
                    CAPTURES.fetch_add(1, Relaxed);
                }
                Ok(())
            })
            .map_err(|err| format!("image {images} : {err}"))?;
            images += 1;
        }
        Ok(())
    }
}

fn main() {
    #[cfg(target_os = "macos")]
    {
        let a: Vec<_> = std::env::args_os().skip(1).collect();
        let [ressources, releve, sortie] = &a[..] else {
            eprintln!("usage : rendu_mac_c1 RESSOURCES RELEVE SORTIE");
            std::process::exit(2);
        };
        if let Err(e) = banc::executer(ressources.as_ref(), releve.as_ref(), sortie.as_ref()) {
            eprintln!("rendu_mac_c1 : {e}");
            std::process::exit(1);
        }
    }
}

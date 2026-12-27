//! Choix de l’objet et de l’anneau des deux pilotes de test.
use super::{AUCUN, DUB, ENFER, PRISME, anneaux::Anneau, objets::Objet};

const ABSENT: f32 = 1.0e9;

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Recherche {
    pub scenario: i32,
    pub voyages: i32,
    pub plan: f32,
    pub vitesse: f32,
    pub temps_boule: f32,
    pub vol: bool,
    pub humain: bool,
    pub rate: bool,
}

/// Les indices absents valent -1, leur délai vaut 1e9.
#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Visee {
    pub objet: i32,
    pub anneau: i32,
    pub temps_objet: f32,
    pub temps_anneau: f32,
}

// Les scénarios du pilote sont distincts des genres d’objets.
fn prefere(r: &Recherche, objets: &[Objet; 2]) -> i32 {
    let genre = match r.scenario {
        1 => PRISME,
        2 => DUB,
        5 => ENFER,
        _ if r.voyages % 2 != 0 => PRISME,
        _ => DUB,
    };
    if objets.iter().any(|o| o.genre == genre) {
        genre
    } else {
        objets[((r.voyages / 2) & 1) as usize].genre
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_cibles(r: &Recherche, objets: &[Objet; 2], anneaux: &[Anneau; 4]) -> Visee {
    let mut v = Visee {
        objet: -1,
        anneau: -1,
        temps_objet: ABSENT,
        temps_anneau: ABSENT,
    };
    // On garde la préférence de la paire même si l’un des objets est déjà passé.
    let paire = objets.iter().all(|o| o.genre != AUCUN);
    let genre = if paire { prefere(r, objets) } else { AUCUN };
    let mut voulu: Option<(usize, &Objet)> = None;
    for (i, o) in objets.iter().enumerate() {
        if o.genre == AUCUN || o.passe || (paire && o.genre != genre) {
            continue;
        }
        if voulu.is_none_or(|(_, precedent)| o.z < precedent.z) {
            voulu = Some((i, o));
        }
    }
    if let Some((i, o)) = voulu {
        let t = (o.z - r.plan) / o.vitesse.max(1.0);
        let (delai, marge) = if r.humain { (1.4, 0.2) } else { (0.9, 0.12) };
        if t < delai && t < r.temps_boule - marge {
            v.objet = i as i32;
            v.temps_objet = t;
        }
    }
    // Le pilote parfait peut encore arbitrer entre les deux, après la rencontre.
    if !r.vol || r.vitesse <= 50.0 || (r.humain && (v.objet >= 0 || r.rate)) {
        return v;
    }
    let mut proche: Option<(usize, &Anneau)> = None;
    for (i, a) in anneaux.iter().enumerate() {
        if !a.la || a.passe || a.z <= r.plan {
            continue;
        }
        if proche.is_none_or(|(_, precedent)| a.z < precedent.z) {
            proche = Some((i, a));
        }
    }
    if let Some((i, a)) = proche {
        let t = (a.z - r.plan) / r.vitesse;
        let (delai, marge) = if r.humain { (1.5, 0.35) } else { (0.9, 0.12) };
        if t < delai && t < r.temps_boule - marge {
            v.anneau = i as i32;
            v.temps_anneau = t;
        }
    }
    v
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::mem::{offset_of, size_of};

    // RobotLibre, voyages 0, vitesse 100, temps_boule 10, vol, parfait, sans raté.
    fn recherche() -> Recherche {
        Recherche {
            scenario: 3,
            voyages: 0,
            plan: 0.0,
            vitesse: 100.0,
            temps_boule: 10.0,
            vol: true,
            humain: false,
            rate: false,
        }
    }

    fn objet(genre: i32, z: f32) -> Objet {
        Objet {
            genre,
            vitesse: 560.0,
            z,
            ..Default::default()
        }
    }

    fn anneau(z: f32) -> Anneau {
        Anneau {
            z,
            la: true,
            ..Default::default()
        }
    }

    fn avec_objet(premier: Objet) -> [Objet; 2] {
        [premier, Objet::default()]
    }

    fn avec_anneau(premier: Anneau) -> [Anneau; 4] {
        [
            premier,
            Anneau::default(),
            Anneau::default(),
            Anneau::default(),
        ]
    }

    #[test]
    fn abi_recherche_et_visee() {
        assert_eq!(size_of::<Recherche>(), 24);
        assert_eq!(size_of::<Visee>(), 16);
        assert_eq!(offset_of!(Recherche, scenario), 0);
        assert_eq!(offset_of!(Recherche, voyages), 4);
        assert_eq!(offset_of!(Recherche, plan), 8);
        assert_eq!(offset_of!(Recherche, vitesse), 12);
        assert_eq!(offset_of!(Recherche, temps_boule), 16);
        assert_eq!(offset_of!(Recherche, vol), 20);
        assert_eq!(offset_of!(Recherche, humain), 21);
        assert_eq!(offset_of!(Recherche, rate), 22);
        assert_eq!(offset_of!(Visee, objet), 0);
        assert_eq!(offset_of!(Visee, anneau), 4);
        assert_eq!(offset_of!(Visee, temps_objet), 8);
        assert_eq!(offset_of!(Visee, temps_anneau), 12);
    }

    #[test]
    fn sans_cible_aucun_index() {
        let visee = trip_cibles(
            &recherche(),
            &[Objet::default(); 2],
            &[Anneau::default(); 4],
        );
        assert_eq!(visee.objet, -1);
        assert_eq!(visee.anneau, -1);
        assert_eq!(visee.temps_objet, 1.0e9);
        assert_eq!(visee.temps_anneau, 1.0e9);
    }

    #[test]
    fn parfait_objet_au_seuil_et_juste_en_dessous() {
        // 504 / 560 = 0,9 : égalité, non voulu.
        let au_seuil = trip_cibles(
            &recherche(),
            &avec_objet(objet(PRISME, 504.0)),
            &[Anneau::default(); 4],
        );
        assert_eq!(au_seuil.objet, -1);
        assert_eq!(au_seuil.temps_objet, 1.0e9);
        let en_dessous = trip_cibles(
            &recherche(),
            &avec_objet(objet(PRISME, 503.0)),
            &[Anneau::default(); 4],
        );
        assert_eq!(en_dessous.objet, 0);
        assert_eq!(en_dessous.temps_objet, 503.0 / 560.0);
    }

    #[test]
    fn humain_objet_au_seuil_et_sans_vol() {
        let mut r = recherche();
        r.humain = true;
        r.vol = false;
        // 784 / 560 = 1,4 : égalité, non voulu, même sans vol.
        let au_seuil = trip_cibles(&r, &avec_objet(objet(DUB, 784.0)), &[Anneau::default(); 4]);
        assert_eq!(au_seuil.objet, -1);
        let en_dessous = trip_cibles(&r, &avec_objet(objet(DUB, 783.0)), &[Anneau::default(); 4]);
        assert_eq!(en_dessous.objet, 0);
        assert_eq!(en_dessous.temps_objet, 783.0 / 560.0);
    }

    #[test]
    fn temps_boule_trop_court() {
        let mut r = recherche();
        r.temps_boule = 0.2;
        let visee = trip_cibles(
            &r,
            &avec_objet(objet(PRISME, 100.0)),
            &[Anneau::default(); 4],
        );
        assert_eq!(visee.objet, -1);
    }

    #[test]
    fn paire_garde_le_prefere() {
        let mut r = recherche();
        r.scenario = 1; // RobotPrisme
        // Dub plus proche, mais la paire impose Prisme.
        let visee = trip_cibles(
            &r,
            &[objet(DUB, 100.0), objet(PRISME, 200.0)],
            &[Anneau::default(); 4],
        );
        assert_eq!(visee.objet, 1);
    }

    #[test]
    fn paire_prefere_passe_ne_replie_pas() {
        let mut r = recherche();
        r.scenario = 1; // RobotPrisme
        let mut prefere = objet(PRISME, 100.0);
        prefere.passe = true;
        let visee = trip_cibles(&r, &[prefere, objet(DUB, 100.0)], &[Anneau::default(); 4]);
        assert_eq!(visee.objet, -1);
    }

    #[test]
    fn paire_sans_prefere_utilise_le_repli() {
        let r = recherche(); // RobotLibre, voyages pair : Dub absent
        // Repli sur objets[0], plus loin que le second.
        let visee = trip_cibles(
            &r,
            &[objet(PRISME, 200.0), objet(ENFER, 100.0)],
            &[Anneau::default(); 4],
        );
        assert_eq!(visee.objet, 0);
    }

    #[test]
    fn objet_le_plus_proche_aux_memes_genres() {
        let mut r = recherche();
        r.scenario = 1; // RobotPrisme
        let visee = trip_cibles(
            &r,
            &[objet(PRISME, 200.0), objet(PRISME, 100.0)],
            &[Anneau::default(); 4],
        );
        assert_eq!(visee.objet, 1);
    }

    #[test]
    fn voyages_negatif_ne_panique_pas() {
        let mut r = recherche();
        r.scenario = 3;
        r.voyages = -1;
        let visee = trip_cibles(
            &r,
            &[objet(PRISME, 100.0), objet(DUB, 100.0)],
            &[Anneau::default(); 4],
        );
        assert_eq!(visee.objet, 0);
    }

    #[test]
    fn parfait_anneau_au_seuil_et_sans_vol() {
        // Vitesse 100 : 90 -> 0,9, égalité non voulue.
        let au_seuil = trip_cibles(
            &recherche(),
            &[Objet::default(); 2],
            &avec_anneau(anneau(90.0)),
        );
        assert_eq!(au_seuil.anneau, -1);
        let mut r = recherche();
        r.vol = false;
        let sans_vol = trip_cibles(&r, &[Objet::default(); 2], &avec_anneau(anneau(89.0)));
        assert_eq!(sans_vol.anneau, -1);
        let en_dessous = trip_cibles(
            &recherche(),
            &[Objet::default(); 2],
            &avec_anneau(anneau(89.0)),
        );
        assert_eq!(en_dessous.anneau, 0);
        assert_eq!(en_dessous.temps_anneau, 89.0 / 100.0);
    }

    #[test]
    fn anneau_le_plus_proche() {
        let visee = trip_cibles(
            &recherche(),
            &[Objet::default(); 2],
            &[
                anneau(80.0),
                anneau(40.0),
                Anneau::default(),
                Anneau::default(),
            ],
        );
        assert_eq!(visee.anneau, 1);
        assert_eq!(visee.temps_anneau, 0.4);
    }

    #[test]
    fn anneau_derriere_la_vitre_ou_trop_lent() {
        // z == plan : exclu.
        let visee = trip_cibles(
            &recherche(),
            &[Objet::default(); 2],
            &avec_anneau(anneau(0.0)),
        );
        assert_eq!(visee.anneau, -1);
        let mut r = recherche();
        r.vitesse = 50.0; // seuil strict > 50
        let lent = trip_cibles(&r, &[Objet::default(); 2], &avec_anneau(anneau(10.0)));
        assert_eq!(lent.anneau, -1);
    }

    #[test]
    fn humain_anneau_au_seuil_et_rate() {
        let mut r = recherche();
        r.humain = true;
        // 150 / 100 = 1,5 : égalité non voulue.
        let au_seuil = trip_cibles(&r, &[Objet::default(); 2], &avec_anneau(anneau(150.0)));
        assert_eq!(au_seuil.anneau, -1);
        let voulu = trip_cibles(&r, &[Objet::default(); 2], &avec_anneau(anneau(149.0)));
        assert_eq!(voulu.anneau, 0);
        r.rate = true;
        let rate = trip_cibles(&r, &[Objet::default(); 2], &avec_anneau(anneau(149.0)));
        assert_eq!(rate.anneau, -1);
        assert_eq!(rate.temps_anneau, 1.0e9);
    }

    #[test]
    fn humain_objet_interdit_anneau_parfait_non() {
        let objets = avec_objet(objet(PRISME, 100.0));
        let anneaux = avec_anneau(anneau(80.0));
        let parfait = trip_cibles(&recherche(), &objets, &anneaux);
        assert_eq!(parfait.objet, 0);
        assert_eq!(parfait.anneau, 0);
        let mut r = recherche();
        r.humain = true;
        let humain = trip_cibles(&r, &objets, &anneaux);
        assert_eq!(humain.objet, 0);
        assert_eq!(humain.anneau, -1);
        assert_eq!(humain.temps_anneau, 1.0e9);
    }

    #[test]
    fn egalites_et_priorite() {
        let mut r = recherche();
        let objets = [objet(DUB, 280.0); 2];
        let anneaux = [anneau(50.0); 4];
        let lire = |r: &Recherche| {
            let v = trip_cibles(r, &objets, &anneaux);
            (v.objet, v.anneau)
        };
        r.temps_boule = 0.62;
        assert_eq!(lire(&r), (-1, -1));
        r.temps_boule = r.temps_boule.next_up();
        assert_eq!(lire(&r), (0, 0));
        r.humain = true;
        r.temps_boule = 0.7;
        assert_eq!(lire(&r), (-1, -1));
        r.temps_boule = r.temps_boule.next_up();
        assert_eq!(lire(&r), (0, -1));
        r.temps_boule = 0.85;
        let vide = [Objet::default(); 2];
        assert_eq!(trip_cibles(&r, &vide, &anneaux).anneau, -1);
        r.temps_boule = r.temps_boule.next_up();
        assert_eq!(trip_cibles(&r, &vide, &anneaux).anneau, 0);
    }
}

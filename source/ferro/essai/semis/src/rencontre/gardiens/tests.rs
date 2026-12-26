use super::*;

struct Essai {
    cibles: Cibles,
    p: [f32; 8],
    tirage: u32,
    lancers: [i32; 2],
}

impl Essai {
    fn nouveau() -> Self {
        Self {
            cibles: [Cible::default(); NB_CIBLES],
            p: [0.0; 8],
            tirage: 42,
            lancers: [-1; 2],
        }
    }
    fn monter(&mut self, id: i32, rang: i32) {
        trip_gardien_monter(id, &mut self.cibles, &mut self.p, rang, &mut self.tirage);
    }
    fn coup(&mut self, id: i32, rang: i32, indice: i32, morte: bool) -> i32 {
        trip_gardien_coup(
            id,
            &mut self.cibles,
            &mut self.p,
            &mut self.tirage,
            rang,
            0.0,
            462.0,
            260.0,
            &Boule::default(),
            indice,
            morte,
            &mut self.lancers,
        )
    }
    fn pas(&mut self, id: i32, rang: i32, dt: f32) -> i32 {
        trip_gardien_pas(
            id,
            &mut self.cibles,
            &mut self.p,
            &mut self.tirage,
            rang,
            0.0,
            462.0,
            260.0,
            &Boule::default(),
            &Vitre {
                demi: 82.0,
                ..Vitre::default()
            },
            dt,
            &mut self.lancers,
        )
    }
}

fn plein(cibles: &mut Cibles) {
    for c in cibles.iter_mut() {
        *c = Cible::default();
        c.genre = 99;
    }
}

fn remplir_restes(cibles: &mut Cibles, debut: usize) {
    for c in cibles.iter_mut().skip(debut) {
        *c = Cible::default();
        c.genre = 99;
    }
}

fn nombre_genre(cibles: &Cibles, genre: i32) -> usize {
    cibles
        .iter()
        .filter(|&c| vive(c) && c.genre == genre)
        .count()
}

fn petale_avec_reste(cibles: &Cibles, reste: i32) -> Option<usize> {
    cibles
        .iter()
        .position(|&c| c.genre == PETALE && c.reste == reste)
}

fn attendu(mut tirage: u32, fois: usize) -> u32 {
    for _ in 0..fois {
        hasard(&mut tirage);
    }
    tirage
}

#[test]
fn fringale_monter_rangs() {
    for (rang, vies) in [(0, 12), (5, 14), (9, 16)] {
        let mut e = Essai::nouveau();
        e.monter(FRINGALE, rang);
        assert_eq!(e.cibles[0].genre, BURGER);
        assert_eq!(e.cibles[0].vies, vies);
        assert_eq!(e.cibles[0].toutes, vies);
        assert!(e.cibles[0].compte);
        assert!(e.cibles[0].ronde);
        assert_eq!(e.cibles[0].marge, 34.0);
        assert_eq!(e.cibles[0].finit, 1.9);
        assert_eq!(e.cibles[0].a, 6.0);
        assert_eq!(e.cibles[0].points, 50);
        assert_eq!(e.p[1], 2.2);
    }
}

#[test]
fn fringale_pas_position_et_couches() {
    let mut e = Essai::nouveau();
    e.monter(FRINGALE, 0);
    e.cibles[0].vies = 3;

    let n = e.pas(FRINGALE, 0, 0.0);
    assert_eq!(n, 0);
    assert_eq!(e.cibles[0].x, 0.0);
    assert_eq!(e.cibles[0].y, 38.0);
    assert_eq!(e.cibles[0].z, 650.0);
    assert_eq!(e.cibles[0].tour, 9.0);
    assert_eq!(e.cibles[0].a, 2.0);
    assert_eq!(e.tirage, 42);
}

#[test]
fn fringale_regard_bouche() {
    let mut e = Essai::nouveau();
    e.monter(FRINGALE, 0);
    e.p[1] = 0.4;
    let b = Boule {
        x: 600.0,
        y: 440.0,
        ..Boule::default()
    };

    trip_gardien_pas(
        FRINGALE,
        &mut e.cibles,
        &mut e.p,
        &mut e.tirage,
        0,
        0.0,
        462.0,
        260.0,
        &b,
        &Vitre {
            demi: 82.0,
            ..Vitre::default()
        },
        0.1,
        &mut e.lancers,
    );
    assert!((e.cibles[0].c - 0.6).abs() < 0.001);
    assert!((e.cibles[0].d - 0.6).abs() < 0.001);
    assert!((e.cibles[0].b - 0.9).abs() < 0.001);
    assert!((e.p[1] - 0.3).abs() < 0.001);
}

#[test]
fn fringale_tirage_simple() {
    let mut e = Essai::nouveau();
    e.monter(FRINGALE, 0);
    e.p[1] = 0.05;
    e.tirage = 12345;
    let n = e.pas(FRINGALE, 0, 0.1);
    assert_eq!(n, 1);
    assert_eq!(e.lancers, [1, -1]);
    assert_eq!(e.cibles[1].genre, CORNICHON);
    assert!(e.cibles[1].danger);
    assert!(e.cibles[1].ronde);
    assert!(!e.cibles[1].solide);
    assert_eq!(e.cibles[1].points, 0);
    assert_eq!(e.tirage, attendu(12345, 3));
    assert!(e.p[1] >= 2.4 && e.p[1] <= 5.0);
}

#[test]
fn fringale_double_tirage_seuils() {
    let mut e = Essai::nouveau();
    e.monter(FRINGALE, 4);
    e.cibles[0].vies = 6;
    e.p[1] = 0.05;
    e.tirage = 7;
    let n = e.pas(FRINGALE, 4, 0.1);
    assert_eq!(n, 2);
    assert_eq!(e.lancers, [1, 2]);
    assert_eq!(e.tirage, attendu(7, 5));

    let mut e = Essai::nouveau();
    e.monter(FRINGALE, 3);
    e.cibles[0].vies = 6;
    e.p[1] = 0.05;
    e.tirage = 7;
    let n = e.pas(FRINGALE, 3, 0.1);
    assert_eq!(n, 1);
    assert_eq!(e.tirage, attendu(7, 3));

    let mut e = Essai::nouveau();
    e.monter(FRINGALE, 4);
    e.cibles[0].vies = 7;
    e.p[1] = 0.05;
    e.tirage = 7;
    let n = e.pas(FRINGALE, 4, 0.1);
    assert_eq!(n, 1);
    assert_eq!(e.tirage, attendu(7, 3));
}

#[test]
fn fringale_pas_sans_tirage() {
    let mut e = Essai::nouveau();
    e.monter(FRINGALE, 0);
    e.p[1] = 1.0;

    let n = e.pas(FRINGALE, 0, 0.1);
    assert_eq!(n, 0);
    assert_eq!(e.lancers, [-1, -1]);
    assert_eq!(e.tirage, 42);
    assert!((e.p[1] - 0.9).abs() < 0.001);
}

#[test]
fn prunelle_monter_rangs_et_petales() {
    for (rang, vies) in [(0, 9), (6, 11), (9, 12)] {
        let mut e = Essai::nouveau();
        e.monter(PRUNELLE, rang);
        assert_eq!(e.cibles[0].genre, OEIL);
        assert_eq!(e.cibles[0].vies, vies);
        assert!(e.cibles[0].compte);
        assert!(e.cibles[0].ronde);
        assert_eq!(e.cibles[0].marge, 88.0);
        assert_eq!(e.cibles[0].finit, 1.9);
        assert_eq!(e.cibles[0].points, 50);
        assert_eq!(e.p[1], 3.0);
        assert_eq!(e.p[3], 4.5);
        assert_eq!(nombre_genre(&e.cibles, PETALE), 6);
        for i in 0..6 {
            let indice = petale_avec_reste(&e.cibles, i).unwrap();
            assert!((e.cibles[indice].c - i as f32 / 6.0).abs() < 0.001);
            assert_eq!(e.cibles[indice].marge, 30.0);
            assert_eq!(e.cibles[indice].finit, 0.6);
        }
        let premier = petale_avec_reste(&e.cibles, 0).unwrap();
        assert_eq!(e.cibles[premier].x, 212.0);
        assert_eq!(e.cibles[premier].y, 0.0);
        assert_eq!(e.cibles[premier].tour, 90.0);
    }
}

#[test]
fn prunelle_paupiere_et_dure() {
    let mut e = Essai::nouveau();
    e.monter(PRUNELLE, 0);
    e.p[3] = -0.5;

    e.pas(PRUNELLE, 0, 0.3);
    assert!((e.cibles[0].a - 0.5).abs() < 0.001);
    assert!(!e.cibles[0].dure);

    let mut e = Essai::nouveau();
    e.monter(PRUNELLE, 0);
    e.p[3] = -0.9;

    e.pas(PRUNELLE, 0, 0.6);
    assert_eq!(e.cibles[0].a, 1.0);
    assert!(e.cibles[0].dure);

    let mut e = Essai::nouveau();
    e.monter(PRUNELLE, 0);
    e.cibles[0].a = 0.5;
    e.p[3] = 4.5;

    e.pas(PRUNELLE, 0, 0.3);
    assert_eq!(e.cibles[0].a, 0.0);
}

#[test]
fn prunelle_clignement_reinitialise() {
    let mut e = Essai::nouveau();
    e.monter(PRUNELLE, 8);
    e.p[3] = -1.7;

    e.pas(PRUNELLE, 8, 0.1);
    assert!(e.p[3] >= 3.4 && e.p[3] <= 5.4);

    let mut e = Essai::nouveau();
    e.monter(PRUNELLE, 0);
    e.p[3] = -1.7;

    e.pas(PRUNELLE, 0, 0.1);
    assert!(e.p[3] >= 5.0 && e.p[3] <= 7.0);
}

#[test]
fn prunelle_renouvellement_petales() {
    let mut e = Essai::nouveau();
    e.monter(PRUNELLE, 0);
    let mort = petale_avec_reste(&e.cibles, 2).unwrap();
    e.cibles[mort].mort = 0.0;
    e.cibles[0].vies = 4;
    e.p[1] = 10.0;
    e.p[3] = 4.5;

    e.pas(PRUNELLE, 0, 0.1);
    assert_eq!(e.p[2], 1.0);
    assert_eq!(nombre_genre(&e.cibles, PETALE), 6);
    assert!(petale_avec_reste(&e.cibles, 2).is_some());

    let mut e = Essai::nouveau();
    e.monter(PRUNELLE, 0);
    let mort = petale_avec_reste(&e.cibles, 2).unwrap();
    e.cibles[mort].mort = 0.0;
    e.cibles[0].vies = 5;
    e.p[1] = 10.0;
    e.p[3] = 4.5;

    e.pas(PRUNELLE, 0, 0.1);
    assert_eq!(e.p[2], 0.0);
    assert_eq!(nombre_genre(&e.cibles, PETALE), 5);

    let mut e = Essai::nouveau();
    e.monter(PRUNELLE, 0);
    for reste in 0..4 {
        let mort = petale_avec_reste(&e.cibles, reste).unwrap();
        e.cibles[mort].mort = 0.0;
    }
    e.cibles[0].vies = 4;
    e.p[1] = 10.0;
    e.p[3] = 4.5;

    e.pas(PRUNELLE, 0, 0.1);
    assert_eq!(e.p[2], 1.0);
    assert_eq!(nombre_genre(&e.cibles, PETALE), 5);
}

#[test]
fn prunelle_larme_timing_et_porte() {
    let mut e = Essai::nouveau();
    e.monter(PRUNELLE, 0);
    e.p[1] = 0.05;
    e.tirage = 12345;
    let n = e.pas(PRUNELLE, 0, 0.1);
    assert_eq!(n, 1);
    assert_eq!(e.lancers[0], 7);
    assert_eq!(e.cibles[7].genre, LARME);
    assert_eq!(e.tirage, attendu(12345, 3));

    let mut e = Essai::nouveau();
    e.monter(PRUNELLE, 0);
    e.cibles[0].a = 0.5;
    e.p[1] = 2.0;
    e.p[3] = 4.5;

    let n = e.pas(PRUNELLE, 0, 0.06);
    assert_eq!(n, 0);
    assert_eq!(e.p[1], 2.0);
    assert!((e.cibles[0].a - 0.4).abs() < 0.001);

    let mut e = Essai::nouveau();
    e.monter(PRUNELLE, 0);
    e.cibles[0].a = 0.1;
    e.p[1] = 1.0;
    e.p[3] = 4.5;

    let n = e.pas(PRUNELLE, 0, 0.1);
    assert_eq!(n, 0);
    assert!((e.p[1] - 0.9).abs() < 0.001);
}

#[test]
fn place_manquante_sans_panique() {
    let mut e = Essai::nouveau();
    plein(&mut e.cibles);
    e.monter(FRINGALE, 0);
    e.monter(PRUNELLE, 0);
    assert!(e.cibles.iter().all(|c| c.genre == 99));
    assert_eq!(e.p, [0.0; 8]);

    let mut e = Essai::nouveau();
    e.monter(FRINGALE, 0);
    remplir_restes(&mut e.cibles, 1);
    e.p[1] = 0.05;

    let n = e.pas(FRINGALE, 0, 0.1);
    assert_eq!(n, 0);
    assert_eq!(e.lancers, [-1, -1]);
    assert_eq!(e.tirage, attendu(42, 3));

    let mut e = Essai::nouveau();
    e.monter(FRINGALE, 4);
    remplir_restes(&mut e.cibles, 1);
    e.cibles[0].vies = 6;
    e.p[1] = 0.05;

    let n = e.pas(FRINGALE, 4, 0.1);
    assert_eq!(n, 0);
    assert_eq!(e.lancers, [-1, -1]);
    assert_eq!(e.tirage, attendu(42, 5));

    let mut e = Essai::nouveau();
    e.monter(PRUNELLE, 0);
    remplir_restes(&mut e.cibles, 7);
    e.p[1] = 0.05;

    let n = e.pas(PRUNELLE, 0, 0.1);
    assert_eq!(n, 0);
    assert_eq!(e.lancers, [-1, -1]);
    assert_eq!(e.tirage, attendu(42, 3));
}

#[test]
fn id_inconnu_et_sans_gardien() {
    let mut e = Essai::nouveau();
    e.p = [1.0; 8];
    e.monter(-1, 0);
    e.monter(99, 0);
    assert!(e.cibles.iter().all(|c| c.genre == 0));
    assert_eq!(e.p, [1.0; 8]);

    assert_eq!(e.pas(-1, 0, 0.1), 0);
    assert_eq!(e.tirage, 42);
    assert_eq!(e.pas(FRINGALE, 0, 0.1), 0);
    assert_eq!(e.pas(PRUNELLE, 0, 0.1), 0);
    assert_eq!(e.tirage, 42);
}

#[test]
fn mante_alterne_les_parades_et_annonce_le_tir() {
    let mut e = Essai::nouveau();
    e.monter(MANTE, 0);
    assert_eq!(e.pas(MANTE, 0, 0.2), 0);
    assert_eq!((e.cibles[3].a, e.cibles[4].a), (1.0, 0.0));
    e.p[2] = 2.5;
    e.p[1] = 0.4;
    assert_eq!(e.pas(MANTE, 0, 0.2), 0);
    assert_eq!((e.cibles[3].a, e.cibles[4].a), (0.0, 1.0));
    assert_eq!(e.cibles[2].a, 1.0);
    assert_eq!(e.pas(MANTE, 0, 0.2), 1);
    assert_eq!(e.lancers[0], 5);
    assert_eq!(e.cibles[5].lx, 36.0);
}

#[test]
fn la_porte_se_fend_puis_laisse_passer_la_boule() {
    let mut e = Essai::nouveau();
    e.monter(DUEL, 3);
    for (vies, fissures, decor) in [(5, 0.0, false), (4, 1.0, false), (2, 2.0, true)] {
        e.cibles[0].vies = vies;
        assert_eq!(e.pas(DUEL, 3, 0.1), 0);
        assert_eq!((e.cibles[1].a, e.cibles[1].decor), (fissures, decor));
    }
    e.p[1] = 0.0;
    assert_eq!(e.pas(DUEL, 3, 0.1), 1);
    assert_eq!(e.cibles[2].lx, 38.0);
}

#[test]
fn une_seule_visee_du_medecin_meme_sans_tir() {
    let mut e = Essai::nouveau();
    e.monter(MEDECIN, 0);
    assert_eq!(e.pas(MEDECIN, 0, 0.1), 0);
    assert_eq!(e.tirage, attendu(42, 2));
    e.p[1] = 0.0;
    e.p[2] = 0.0;
    e.cibles[2].renvoyee = true;
    assert_eq!(e.pas(MEDECIN, 0, 0.1), 2);
    assert_eq!(e.tirage, attendu(42, 5));
    assert_eq!(e.lancers, [3, 5]);
    let (a, b) = (&e.cibles[3], &e.cibles[5]);
    assert!(a.danger && !a.solide && b.danger && !b.solide);
    assert!(((a.x + a.vx * 1.8) - (b.x + b.vx * 1.6)).abs() < 0.0001);
    assert!(((a.y + a.vy * 1.8) - (b.y + b.vy * 1.6)).abs() < 0.0001);
    e.p[1] = 0.0;
    e.p[2] = 0.0;
    assert_eq!(e.pas(MEDECIN, 0, 0.1), 0);
    assert!(e.p[2] < 0.0 && e.p[1] > 0.0);
}

#[test]
fn le_corbeau_peut_piquer_meme_sur_un_plateau_plein() {
    let mut e = Essai::nouveau();
    e.monter(MEDECIN, 2);
    remplir_restes(&mut e.cibles, 5);
    e.p[1] = 0.0;
    e.p[2] = 0.0;
    assert_eq!(e.pas(MEDECIN, 2, 0.1), 1);
    assert_eq!(e.lancers, [2, -1]);
    assert_eq!(e.tirage, attendu(42, 3));
}

#[test]
fn les_rangs_tournent_au_bord_et_la_mere_traverse_une_fois() {
    let mut e = Essai::nouveau();
    e.monter(ENVAHISSEURS, 0);
    assert_eq!(e.cibles.iter().filter(|c| c.compte).count(), 18);
    e.p[0] = 90.0;
    e.p[2] = 0.0;
    e.p[5] = 0.0;
    assert_eq!(e.pas(ENVAHISSEURS, 0, 0.1), 0);
    assert_eq!((e.p[1], e.p[3], e.cibles[0].z), (-1.0, 52.0, 708.0));
    assert_eq!(e.cibles[18].points, 300);
    assert_eq!(e.cibles[18].x.abs(), 600.0);
    e.cibles[18].x = 621.0;
    e.pas(ENVAHISSEURS, 0, 0.1);
    assert_eq!(e.cibles[18].genre, 0);
    assert_eq!(e.p[5], 8.0);
}

#[test]
fn deux_gouttes_au_plus_et_tirages_suspendus_ensuite() {
    let mut e = Essai::nouveau();
    e.monter(ENVAHISSEURS, 5);
    for i in [18, 19] {
        e.p[6] = 0.0;
        assert_eq!(e.pas(ENVAHISSEURS, 5, 0.1), 1);
        assert_eq!(e.lancers[0], i);
        let c = &e.cibles[i as usize];
        assert_eq!((c.lx, c.marge), (28.0, 14.0));
        assert!(c.danger && (0.0..=2.0).contains(&c.b));
    }
    e.p[6] = 0.0;
    assert_eq!(e.pas(ENVAHISSEURS, 5, 0.1), 0);
    assert_eq!(e.tirage, attendu(42, 6));
}

#[test]
fn enceintes_les_deux_ondes_suivent_les_caisses_opposees() {
    let mut e = Essai::nouveau();
    e.monter(ENCEINTES, 5);
    e.p[1] = 0.0;
    e.cibles[0].a = 0.99;
    assert_eq!(e.pas(ENCEINTES, 5, 0.1), 2);
    assert_eq!(e.lancers, [10, 11]);
    assert_eq!(
        (e.cibles[10].x, e.cibles[11].x),
        (e.cibles[0].x, e.cibles[8].x)
    );
    assert_eq!(e.tirage, attendu(42, 4));
    e.cibles[8].mort = 0.0;
    assert_eq!(e.coup(ENCEINTES, 5, 8, true), 0);
    assert_eq!(e.tirage, attendu(42, 5));
    let cadre = &e.cibles[12];
    assert!(cadre.decor && cadre.reste == 8 && cadre.tour == e.cibles[8].tour);
}

#[test]
fn chat_disparition_et_leurres_a_mi_vie() {
    let mut e = Essai::nouveau();
    e.monter(CHAT, 0);
    e.cibles[0].vies = 4;
    e.p[0] = 5.6;
    assert_eq!(e.pas(CHAT, 0, 0.1), 0);
    assert!(e.p[2] > 0.0 && e.cibles[0].decor);
    assert_eq!(e.cibles[0].a, 0.0);
    assert!(e.cibles[2].dure && e.cibles[3].dure);
    e.coup(CHAT, 0, 2, false);
    assert!(!vive(&e.cibles[2]) && !e.cibles[2].dure);
    assert!(vive(&e.cibles[3]));
    let etat = e.tirage;
    e.pas(CHAT, 0, 0.1);
    assert_eq!(etat, e.tirage);
}

#[test]
fn chenille_les_anneaux_se_resserrent_puis_eclatent_dans_l_ordre() {
    let mut e = Essai::nouveau();
    e.monter(CHENILLE, 0);
    let suivant = e.cibles[3].reste;
    e.cibles[2].mort = 0.0;
    e.coup(CHENILLE, 0, 2, true);
    assert_eq!(e.cibles[3].reste, suivant - 1);
    assert!(e.cibles[10].decor && e.cibles[10].vy == -170.0);
    e.cibles[0].mort = 0.0;
    e.coup(CHENILLE, 0, 0, true);
    assert!(e.cibles[1..10].iter().all(|c| !vive(c)));
    assert!(e.cibles[3].finit > e.cibles[1].finit);
}

#[test]
fn roi_la_zone_de_contact_suit_la_taille_et_la_cour_ne_revient_qu_une_fois() {
    let mut e = Essai::nouveau();
    e.monter(ROI, 0);
    e.coup(ROI, 0, 0, false);
    assert_eq!(e.p[4], 0.62);
    e.cibles[1].mort = 0.0;
    e.cibles[0].vies = 4;
    e.pas(ROI, 0, 0.1);
    let roi = &e.cibles[0];
    assert!(roi.b < 1.0 && roi.b > 0.62);
    assert_eq!(roi.lx, 142.0 * roi.b);
    assert_eq!(compter(&e.cibles, 2), 4);
    e.cibles[2].mort = 0.0;
    e.coup(ROI, 0, 0, false);
    e.pas(ROI, 0, 0.1);
    assert_eq!(e.p[4], 1.0);
    assert_eq!(compter(&e.cibles, 2), 3);
}

#[test]
fn masques_une_fausse_piste_ne_riposte_qu_apres_les_echanges() {
    let mut e = Essai::nouveau();
    e.monter(MASQUES, 4);
    assert_eq!(e.tirage, attendu(42, 2));
    let faux = e
        .cibles
        .iter()
        .position(|c| c.genre == 1 && !c.compte)
        .unwrap() as i32;
    e.p[1] = 1.0;
    assert_eq!(e.coup(MASQUES, 4, faux, false), 0);
    assert_eq!(e.tirage, attendu(42, 2));
    e.p[1] = 2.0;
    assert_eq!(e.coup(MASQUES, 4, faux, false), 1);
    assert_eq!(e.lancers[0], 4);
    assert_eq!(e.tirage, attendu(42, 5));
    assert!(e.cibles[4].danger && e.p[1] == 0.0);
    let vrai = e.cibles.iter().position(|c| c.compte).unwrap();
    e.cibles[vrai].vies = 3;
    e.coup(MASQUES, 4, vrai as i32, false);
    assert_eq!(e.cibles.iter().filter(|c| c.compte).count(), 1);
    assert_eq!(e.cibles.iter().find(|c| c.compte).unwrap().vies, 3);
}

#[test]
fn bouc_trois_cierges_reviennent_a_mi_vie_et_tout_disparait_avec_la_tete() {
    let mut e = Essai::nouveau();
    e.monter(BOUC, 0);
    assert_eq!(compter(&e.cibles, 3), 5);
    for c in &mut e.cibles[3..7] {
        c.mort = 0.0;
    }
    e.pas(BOUC, 0, 0.1);
    assert!(!e.cibles[0].dure);
    e.cibles[0].vies = 4;
    e.pas(BOUC, 0, 0.1);
    assert_eq!(compter(&e.cibles, 3), 4);
    e.pas(BOUC, 0, 0.1);
    assert!(e.cibles[0].dure);
    e.cibles[0].mort = 0.0;
    e.coup(BOUC, 0, 0, true);
    assert!(!e.cibles.iter().any(vive));
}

#[test]
fn aucun_coup_hors_des_56_cibles_et_aucun_ecrasement() {
    for id in [ENCEINTES, CHAT, CHENILLE, ROI, MASQUES, BOUC] {
        let mut e = Essai::nouveau();
        plein(&mut e.cibles);
        e.monter(id, 0);
        assert!(e.cibles.iter().all(|c| c.genre == 99));
        assert_eq!(e.coup(id, 0, -1, false), 0);
        assert_eq!(e.coup(id, 0, 56, true), 0);
    }
}

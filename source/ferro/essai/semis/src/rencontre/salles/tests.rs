use super::*;

struct Jeu {
    cadre: Cadre,
    etat: Situation,
    cibles: Cibles,
    p: [f32; 8],
    b: Boule,
    tirage: u32,
    dits: [Dit; NB_CIBLES],
}
impl Jeu {
    fn nouveau(numero: i32) -> Self {
        let mut jeu = Self {
            cadre: Cadre {
                numero,
                mx: 462.0,
                my: 260.0,
                rayon: 40.0,
                vitre: Vitre {
                    demi: 82.0,
                    ..Vitre::default()
                },
                ..Cadre::default()
            },
            etat: Situation::default(),
            cibles: [Cible::default(); NB_CIBLES],
            p: [0.0; 8],
            b: Boule::default(),
            tirage: 42,
            dits: [Dit::default(); NB_CIBLES],
        };
        assert_eq!(jeu.appel(MONTER, false, 0.0), 0);
        jeu
    }

    fn appel(&mut self, indice: i32, morte: bool, dt: f32) -> i32 {
        self.cadre.indice = indice;
        self.cadre.morte = i32::from(morte);
        self.cadre.dt = dt;
        trip_salle(
            &mut self.etat,
            &mut self.cibles,
            &mut self.p,
            &mut self.tirage,
            &self.cadre,
            &mut self.b,
            &mut self.dits,
        )
    }
    fn pas(&mut self, dt: f32) -> i32 {
        self.appel(AVANCER, false, dt)
    }
    fn coup(&mut self, i: usize, morte: bool) -> i32 {
        if morte {
            self.cibles[i].mort = 0.0;
            self.cibles[i].vies = 0;
        }
        self.appel(i as i32, morte, 0.0)
    }
    fn cible(&self, genre: i32) -> usize {
        premiere(&self.cibles, genre).unwrap()
    }
}

#[test]
fn la_poudre_se_propage_dans_l_ordre_et_chaque_brique_ne_compte_qu_une_fois() {
    let mut j = Jeu::nouveau(10);
    assert_eq!(compter(&j.cibles, 1), 35);
    for valeur in [2.0, 3.0] {
        assert_eq!(j.cibles.iter().filter(|c| c.b == valeur).count(), 4);
    }
    for c in &mut j.cibles {
        if vive(c) {
            c.b = 2.0;
        }
    }
    let total = j.cibles[1..35].iter().map(|c| c.points).sum::<i32>();
    j.etat.suite = 9;
    assert_eq!(j.coup(0, true), 34);
    assert_eq!(j.etat.points, total);
    assert_eq!(compter(&j.cibles, 1), 0);
    assert!(
        j.dits[..34]
            .iter()
            .all(|d| d.sorte == CASSE && d.suite == 9)
    );
    assert_eq!(j.dits[0].x, j.cibles[1].x);
    let fond = j.p[0];
    j.pas(0.1);
    assert_eq!(compter(&j.cibles, 1), 35);
    assert_eq!(j.p[0], fond);
}

#[test]
fn capsule_percante_et_effet_de_feu_ne_doublent_pas_le_retournement() {
    let mut j = Jeu::nouveau(10);
    j.cibles[0].b = 3.0;
    j.coup(0, true);
    let i = j.cible(2);
    assert!(j.cibles[i].cadeau && !j.cibles[i].solide);
    j.cibles[i].b = 0.0;
    j.coup(i, true);
    assert_eq!(j.p[1], 4.0);
    j.b.vz = -450.0;
    for k in [1, 2] {
        j.cibles[k].b = 0.0;
    }
    j.coup(1, true);
    assert_eq!(j.b.vz, 450.0);
    j.b.feu = true;
    j.coup(2, true);
    assert_eq!(j.b.vz, 450.0);
}

#[test]
fn flipper_actif_impulsion_sur_le_revers() {
    let mut j = Jeu::nouveau(11);
    let i = j.cible(5);
    j.cadre.vitre.x = -60.0;
    j.pas(0.035);
    assert!(j.cibles[i].z > 200.0 && j.cibles[i].a > 0.6);
    j.b.x = j.cibles[i].x - 45.0;
    j.b.y = j.cibles[i].y;
    j.b.vz = 800.0; // après le rebond du moteur
    j.coup(i, false);
    assert_eq!(j.b.vz, 800.0);
    assert!(j.b.vx < 0.0);
}

#[test]
fn flipper_pare_impulsion_radiale_sans_double_rebond() {
    let mut j = Jeu::nouveau(11);
    let i = j.cible(1);
    j.b.x = j.cibles[i].x + 30.0;
    j.b.y = j.cibles[i].y;
    j.b.vz = -800.0;
    j.coup(i, false);
    assert_eq!(j.b.vz, -800.0);
    assert!(j.b.vx > 0.0);
}

#[test]
fn flipper_bande_impulsion_interieure_sans_double_rebond() {
    let mut j = Jeu::nouveau(11);
    let i = j.cible(2);
    j.b.x = j.cibles[i].x;
    j.b.y = j.cibles[i].y;
    j.b.vz = -800.0;
    j.coup(i, false);
    assert_eq!(j.b.vz, -800.0);
    assert!(j.b.vx > 0.0); // premiere bande : cote gauche, rebond vers l'interieur
}

#[test]
fn flipper_bonus_de_rangee_et_tilt() {
    let mut j = Jeu::nouveau(11);
    for c in &mut j.cibles {
        if c.genre == 3 {
            c.mort = 0.0;
        }
    }
    j.p[1] = 0.69;
    j.pas(0.02);
    assert_eq!(j.etat.points, 300);
    assert_eq!(j.p[0], 2.0);
    assert_eq!(compter(&j.cibles, 3), 5);
    j.p[2] = 0.1;
    j.pas(0.01);
    assert_eq!(j.p[0], 1.0);
    assert!(j.cibles[j.cible(4)].decor);
    assert_eq!(j.cibles[j.cible(1)].points, 0);
}

#[test]
fn le_choc_retarde_le_baril_sans_annuler_son_depart() {
    let mut j = Jeu::nouveau(12);
    j.p[1] = 0.1;
    j.coup(j.cible(1), false);
    assert_eq!(j.p[1], 0.8);
    j.pas(0.1);
    assert_eq!(compter(&j.cibles, 2), 0);
    j.p[1] = 0.0;
    j.pas(0.01);
    assert_eq!(compter(&j.cibles, 2), 1);
}

#[test]
fn labyrinthe_le_fruit_inverse_les_roles_et_double_la_prime() {
    let mut j = Jeu::nouveau(14);
    j.coup(j.cible(2), true);
    assert_eq!(j.p[0], 6.5);
    j.pas(0.1);
    let i = j.cible(3);
    assert!(!j.cibles[i].dure && j.cibles[i].compte);
    assert_eq!(j.cibles[i].points, 150);
    j.coup(i, true);
    j.pas(0.1);
    assert_eq!(j.cibles[j.cible(3)].points, 300);
}

#[test]
fn le_coffret_cache_devient_solide_et_libere_un_tresor() {
    let mut j = Jeu::nouveau(15);
    let i = j.cible(7);
    assert!(j.cibles[i].cachee && !j.cibles[i].solide);
    j.coup(i, false);
    assert_eq!(j.cibles[i].genre, 1);
    assert!(!j.cibles[i].cachee && j.cibles[i].solide);
    let cadeau = &j.cibles[j.cible(5)];
    assert!(cadeau.cadeau && !cadeau.solide && cadeau.vz < 0.0);
    assert_eq!(cadeau.points, 150);
}

#[test]
fn epines_au_contact_une_seule_blessure_et_six_anneaux_laches() {
    let mut j = Jeu::nouveau(16);
    j.etat.points = 100;
    j.etat.suite = 7;
    j.cadre.vitre.demi = 180.0;
    let proche = creer(&mut j.cibles, 2, [0.0; 3], [30.0; 3], 1).unwrap();
    let loin = creer(&mut j.cibles, 2, [120.0, 0.0, 0.0], [30.0; 3], 1).unwrap();
    assert_eq!(j.pas(0.01), 1);
    assert_eq!((j.etat.blessures, j.etat.suite, j.etat.points), (1, 0, 0));
    assert_eq!((j.dits[0].sorte, j.dits[0].suite), (BLESSE, 0));
    assert!(!vive(&j.cibles[proche]) && vive(&j.cibles[loin]));
    assert_eq!(compter(&j.cibles, 1), 6);
    assert_eq!(j.pas(0.01), 0);
}

#[test]
fn le_but_change_d_epoque_et_reparait_apres_un_delai() {
    let mut j = Jeu::nouveau(17);
    j.coup(j.cible(2), true);
    assert_eq!(j.p[2], 1.0);
    j.pas(0.5);
    assert_eq!(compter(&j.cibles, 2), 0);
    j.pas(0.1);
    assert_eq!(compter(&j.cibles, 2), 1);
    j.coup(j.cible(2), true);
    assert_eq!(j.p[2], 2.0);
}

#[test]
fn pas_de_boucle_au_montage_avec_une_graine_nulle() {
    // Même valeur de secours que commencer() dans l’hôte.
    let mut nul = Jeu::nouveau(10);
    let mut temoin = Jeu::nouveau(10);
    for j in [&mut nul, &mut temoin] {
        j.cibles.fill(Cible::default());
        j.p = [0.0; 8];
    }
    nul.tirage = 0;
    temoin.tirage = 2463534242;
    assert_eq!(nul.appel(MONTER, false, 0.0), 0);
    assert_eq!(temoin.appel(MONTER, false, 0.0), 0);
    assert_eq!(nul.tirage, temoin.tirage);
    assert_eq!(nul.p, temoin.p);
    assert_eq!(nul.cibles, temoin.cibles);
}

#[test]
fn grille_pleine_et_indice_absent_sans_effet_secondaire() {
    for id in [10, 11, 12, 14, 15, 16, 17] {
        let mut j = Jeu::nouveau(id);
        j.cibles.fill(Cible {
            genre: 76,
            decor: true,
            ..Cible::default()
        });
        let avant = j.cibles;
        assert_eq!(j.appel(MONTER, false, 0.0), 0);
        let hasard = j.tirage;
        let p = j.p;
        for i in [-3, NB_CIBLES as i32, i32::MAX] {
            assert_eq!(j.appel(i, true, 0.01), 0);
        }
        assert_eq!(j.cibles, avant);
        assert_eq!(j.tirage, hasard);
        assert_eq!(j.p, p);
        assert_eq!(j.etat.points, 0);
    }
}

#[test]
fn palet_regarde_la_boule_sur_les_deux_axes() {
    let mut j = Jeu::nouveau(17);
    j.b.x = 130.0;
    j.b.y = 90.0;
    j.pas(1.0 / 6.0);
    let palet = &j.cibles[j.cible(1)];
    assert_eq!((palet.b, palet.c), (0.5, 0.5));
}

#[test]
fn le_baril_reste_sous_le_plafond_et_au_dessus_de_la_tete() {
    let mut j = Jeu::nouveau(12);
    let dy = (58.0 - 170.0) * 0.78 - 21.0; // porte(1.0), rayon réel 39
    let choc = 1.0 + 0.085;
    for k in 0..=240 {
        j.etat.depuis = k as f32 * 0.25;
        let ours = j.cible(1);
        j.cibles[ours].a = 1.0;
        j.pas(0.0);
        let o = j.cibles[j.cible(1)];
        assert_eq!((o.lx, o.ly, o.lz), (72.0, 70.0, 45.0));
        assert_eq!(o.marge, 105.0);
        let sommet = o.y + (dy - 39.0) * choc;
        assert!(sommet >= -252.0, "plafond: sommet {sommet}, ours y {}", o.y);
        let fond = o.y + (dy + 39.0) * choc;
        let tete = o.y - 86.0 * 0.78 * choc;
        assert!(fond < tete - 1.0, "tete: fond {fond}, tete {tete}");
    }
}

#[test]
fn le_baril_quitte_les_mains_puis_tombe_sur_la_poutre() {
    let mut j = Jeu::nouveau(12);
    j.etat.depuis = 0.0;
    let ours = j.cible(1);
    j.cibles[ours].a = 1.0;
    j.p[1] = 0.0;
    j.pas(0.0);
    assert_eq!(compter(&j.cibles, 2), 1);
    let o = j.cibles[j.cible(1)];
    assert_eq!(o.a, -1.0);
    let b = j.cibles[j.cible(2)];
    let dy = (58.0 - 170.0) * 0.78 - 21.0;
    let dz = -92.0;
    assert!((b.x - o.x).abs() < 0.01, "x: {} vs {}", b.x, o.x);
    assert!(
        (b.y - (o.y + dy)).abs() < 0.01,
        "y: {} vs {}",
        b.y,
        o.y + dy
    );
    assert!(
        (b.z - (o.z + dz)).abs() < 0.01,
        "z: {} vs {}",
        b.z,
        o.z + dz
    );
    assert_eq!((b.lx, b.ly), (37.0, 37.0));
    for _ in 0..36 {
        super::super::trip_cibles_avancer(&mut j.cibles, true, 1.0 / 60.0);
        j.pas(1.0 / 60.0);
    }
    let k = j.cibles[j.cible(2)];
    let haut = 12.0 + 96.0 * k.reste as f32 + (if (k.reste & 1) != 0 { -0.04 } else { 0.04 }) * k.x
        - 13.0
        - 37.0;
    assert!(
        (k.y - haut).abs() < 1.5,
        "pose: y {} haut {haut} reste {}",
        k.y,
        k.reste
    );
}

#[test]
fn le_baril_passe_devant_la_poutre_et_ne_traverse_pas_les_murs() {
    for rang in [0, 8] {
        let mut j = Jeu::nouveau(12);
        j.cadre.rang = rang;
        j.cadre.mx = 390.0;
        let dt = 1.0 / 120.0;
        let mut bas = false;
        for _ in 0..(12 * 120) {
            j.etat.depuis += dt;
            super::super::trip_cibles_avancer(&mut j.cibles, true, dt);
            j.pas(dt);
            for k in j.cibles.iter().filter(|c| vive(c) && c.genre == 2) {
                assert!(k.x.abs() + 39.0 < j.cadre.mx && k.y.abs() + 39.0 < j.cadre.my);
                if k.reste == 1 {
                    bas = true;
                    let poutre = j.cibles[j.cible(4)];
                    assert!(k.z + 39.0 < poutre.z - poutre.lz);
                }
            }
        }
        assert!(bas);
    }
}

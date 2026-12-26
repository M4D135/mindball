// Les sept salles restantes, sur le même pas de 120 Hz que les gardiens.
// Chaque appel produit au plus un événement par cible. Les positions et la
// suite sont copiées au moment de l’événement, avant les effets suivants.
use super::actes::{Etat as Situation, SORTE_BLESSE as BLESSE, SORTE_CASSE as CASSE, Vitre};
use super::gardiens::{Cibles, compter, creer, entre, premiere, projectile, regard, viser};
use super::{Boule, Cible, NB_CIBLES, vive};
use crate::bonus::hasard;

mod barils;
mod boucles;
mod briques;
mod flipper;
mod labyrinthe;
mod pingpong;
mod plateformes;

const LANCE: i32 = 7;

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Dit {
    sorte: i32,
    x: f32,
    y: f32,
    z: f32,
    genre: i32,
    a: f32,
    suite: i32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct Cadre {
    numero: i32,
    rang: i32,
    mx: f32,
    my: f32,
    rayon: f32,
    vitre: Vitre,
    dt: f32,
    indice: i32,
    morte: i32,
}

const _: () = {
    assert!(std::mem::size_of::<Cadre>() == 44);
    assert!(std::mem::size_of::<Dit>() == 28);
};

struct Salle<'a> {
    etat: &'a mut Situation,
    tirage: &'a mut u32,
    rang: i32,
    depuis: f32,
    mx: f32,
    my: f32,
    rayon: f32,
    dits: &'a mut [Dit; NB_CIBLES],
    nombre: usize,
}

impl Salle<'_> {
    fn dire(&mut self, sorte: i32, c: &Cible) {
        self.dits[self.nombre] = Dit {
            sorte,
            x: c.x,
            y: c.y,
            z: c.z,
            genre: c.genre,
            a: c.a,
            suite: self.etat.suite,
        };
        self.nombre += 1;
    }
    fn viser(&mut self, v: &Vitre, largeur: f32, hauteur: f32) -> [f32; 2] {
        viser(self.tirage, v, self.mx, self.my, largeur, hauteur)
    }
    fn lancer(
        &mut self,
        cibles: &mut Cibles,
        genre: i32,
        origine: [f32; 3],
        dest: [f32; 2],
        duree: f32,
        taille: f32,
    ) -> Option<usize> {
        let i = projectile(cibles, genre, origine, dest, duree, taille)?;
        self.dire(LANCE, &cibles[i]);
        Some(i)
    }
}

const MONTER: i32 = -2;
const AVANCER: i32 = -1;

// Le cadre donne la fiche et le type d’appel. Pour un impact, l’indice
// désigne la cible du tableau, y compris si elle vient de mourir.
#[unsafe(no_mangle)]
pub extern "C" fn trip_salle(
    etat: &mut Situation,
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    tirage: &mut u32,
    cadre: &Cadre,
    b: &mut Boule,
    dits: &mut [Dit; NB_CIBLES],
) -> i32 {
    // Comme commencer() côté hôte, éviter le point fixe de xorshift.
    if cadre.indice == MONTER && *tirage == 0 {
        *tirage = 2_463_534_242;
    }
    let mut s = Salle {
        depuis: etat.depuis,
        etat,
        tirage,
        rang: cadre.rang,
        mx: cadre.mx,
        my: cadre.my,
        rayon: cadre.rayon,
        dits,
        nombre: 0,
    };
    macro_rules! jouer {
        ($jeu:ident) => {
            match cadre.indice {
                MONTER => $jeu::monter(cibles, p, &mut s),
                AVANCER => $jeu::pas(cibles, p, &mut s, b, &cadre.vitre, cadre.dt),
                i if (i as usize) < NB_CIBLES => {
                    $jeu::coup(cibles, p, &mut s, i as usize, b, cadre.morte != 0)
                }
                _ => {}
            }
        };
    }
    match cadre.numero {
        10 => jouer!(briques),
        11 => jouer!(flipper),
        12 => jouer!(barils),
        14 => jouer!(labyrinthe),
        15 => jouer!(plateformes),
        16 => jouer!(boucles),
        17 => jouer!(pingpong),
        _ => {}
    }
    s.nombre as i32
}

#[cfg(test)]
mod tests;

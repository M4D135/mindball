//! `std::sort` de libc++ (LLVM 22, `__algorithm/sort.h`), pour un comparateur
//! quelconque : le tri n'est pas stable et l'ordre des égaux dépend de
//! l'algorithme. Il décide de l'ordre des objets transparents de même
//! profondeur, donc des mélanges à l'écran.
//!
//! Le client Windows et le témoin du Mac ont le même `sort.h`. Les boucles que
//! l'original laisse sans garde s'arrêtent ici aux bornes de la tranche : un
//! comparateur incohérent (des NaN) y lirait hors du tableau.

/// Trie `v` selon `avant`, qui dit si son premier argument précède le second.
pub fn trier<T: Copy>(v: &mut [T], avant: impl Fn(&T, &T) -> bool) {
    if v.is_empty() {
        return;
    }
    let (n, profondeur) = (v.len(), 2 * v.len().ilog2() as usize);
    Tri { v, avant }.introsort(0, n, profondeur, true);
}

struct Tri<'a, T, F> {
    v: &'a mut [T],
    avant: F,
}
impl<T: Copy, F: Fn(&T, &T) -> bool> Tri<'_, T, F> {
    fn c(&self, a: usize, b: usize) -> bool {
        (self.avant)(&self.v[a], &self.v[b])
    }
    fn sort3(&mut self, x: usize, y: usize, z: usize) {
        if !self.c(y, x) {
            if !self.c(z, y) {
                return;
            }
            self.v.swap(y, z);
            if self.c(y, x) {
                self.v.swap(x, y);
            }
            return;
        }
        if self.c(z, y) {
            self.v.swap(x, z);
            return;
        }
        self.v.swap(x, y);
        if self.c(z, y) {
            self.v.swap(y, z);
        }
    }
    /// Insère `x` parmi les précédents, déjà triés.
    fn inserer(&mut self, precedents: &[usize], x: usize) {
        let mut x = x;
        for &p in precedents.iter().rev() {
            if !self.c(x, p) {
                return;
            }
            self.v.swap(p, x);
            x = p;
        }
    }
    fn sort4(&mut self, a: usize, b: usize, c: usize, d: usize) {
        self.sort3(a, b, c);
        self.inserer(&[a, b, c], d);
    }
    fn sort5(&mut self, a: usize, b: usize, c: usize, d: usize, e: usize) {
        self.sort4(a, b, c, d);
        self.inserer(&[a, b, c, d], e);
    }
    /// Moins de six éléments : réseaux de l'original.
    fn petit(&mut self, premier: usize, dernier: usize) -> bool {
        match dernier - premier {
            0 | 1 => {}
            2 => {
                if self.c(dernier - 1, premier) {
                    self.v.swap(premier, dernier - 1);
                }
            }
            3 => self.sort3(premier, premier + 1, dernier - 1),
            4 => self.sort4(premier, premier + 1, premier + 2, dernier - 1),
            5 => self.sort5(premier, premier + 1, premier + 2, premier + 3, dernier - 1),
            _ => return false,
        }
        true
    }
    /// `garde` : la recherche s'arrête au début de la plage. Sans garde, elle
    /// compte sur l'élément qui précède la plage.
    fn insertion(&mut self, premier: usize, dernier: usize, garde: bool) {
        for i in premier + 1..dernier {
            let mut j = i - 1;
            if !(self.avant)(&self.v[i], &self.v[j]) {
                continue;
            }
            let t = self.v[i];
            let mut k = j;
            j = i;
            loop {
                self.v[j] = self.v[k];
                j = k;
                if (garde && j == premier) || k == 0 {
                    break;
                }
                k -= 1;
                if !(self.avant)(&t, &self.v[k]) {
                    break;
                }
            }
            self.v[j] = t;
        }
    }
    /// Tri par insertion abandonné après huit déplacements : faux s'il reste
    /// du travail.
    fn insertion_incomplete(&mut self, premier: usize, dernier: usize) -> bool {
        if self.petit(premier, dernier) {
            return true;
        }
        let mut j = premier + 2;
        self.sort3(premier, premier + 1, j);
        let mut compte = 0;
        let mut i = j + 1;
        while i != dernier {
            if (self.avant)(&self.v[i], &self.v[j]) {
                let t = self.v[i];
                let mut k = j;
                j = i;
                loop {
                    self.v[j] = self.v[k];
                    j = k;
                    if j == premier {
                        break;
                    }
                    k -= 1;
                    if !(self.avant)(&t, &self.v[k]) {
                        break;
                    }
                }
                self.v[j] = t;
                compte += 1;
                if compte == 8 {
                    return i + 1 == dernier;
                }
            }
            j = i;
            i += 1;
        }
        true
    }
    /// Pivot en tête ; ses égaux restent à droite. Rend sa place et vrai si la
    /// plage était déjà partagée.
    fn partager_egaux_a_droite(&mut self, debut: usize, fin: usize) -> (usize, bool) {
        let pivot = self.v[debut];
        let (mut premier, mut dernier) = (debut, fin);
        let avant = &self.avant;
        loop {
            premier += 1;
            if premier >= fin || !avant(&self.v[premier], &pivot) {
                break;
            }
        }
        if debut == premier - 1 {
            while premier < dernier {
                dernier -= 1;
                if avant(&self.v[dernier], &pivot) {
                    break;
                }
            }
        } else {
            loop {
                dernier -= 1;
                if dernier <= debut || avant(&self.v[dernier], &pivot) {
                    break;
                }
            }
        }
        let deja = premier >= dernier;
        while premier < dernier {
            self.v.swap(premier, dernier);
            loop {
                premier += 1;
                if premier >= fin || !avant(&self.v[premier], &pivot) {
                    break;
                }
            }
            loop {
                dernier -= 1;
                if dernier <= debut || avant(&self.v[dernier], &pivot) {
                    break;
                }
            }
        }
        let place = premier - 1;
        if debut != place {
            self.v[debut] = self.v[place];
        }
        self.v[place] = pivot;
        (place, deja)
    }
    /// Pivot en tête ; ses égaux passent à gauche. Rend le début du reste.
    fn partager_egaux_a_gauche(&mut self, debut: usize, fin: usize) -> usize {
        let pivot = self.v[debut];
        let (mut premier, mut dernier) = (debut, fin);
        let avant = &self.avant;
        if avant(&pivot, &self.v[fin - 1]) {
            loop {
                premier += 1;
                if premier >= fin || avant(&pivot, &self.v[premier]) {
                    break;
                }
            }
        } else {
            loop {
                premier += 1;
                if premier >= dernier || avant(&pivot, &self.v[premier]) {
                    break;
                }
            }
        }
        if premier < dernier {
            loop {
                dernier -= 1;
                if dernier <= debut || !avant(&pivot, &self.v[dernier]) {
                    break;
                }
            }
        }
        while premier < dernier {
            self.v.swap(premier, dernier);
            loop {
                premier += 1;
                if premier >= fin || avant(&pivot, &self.v[premier]) {
                    break;
                }
            }
            loop {
                dernier -= 1;
                if dernier <= debut || !avant(&pivot, &self.v[dernier]) {
                    break;
                }
            }
        }
        let place = premier - 1;
        if debut != place {
            self.v[debut] = self.v[place];
        }
        self.v[place] = pivot;
        premier
    }

    // --- Tri par tas, quand le partage dégénère --------------------------
    fn descendre(&mut self, premier: usize, longueur: usize, depart: usize) {
        let v = |i: usize| premier + i;
        let (mut depart, mut enfant) = (depart, depart);
        if longueur < 2 || (longueur - 2) / 2 < enfant {
            return;
        }
        enfant = 2 * enfant + 1;
        if enfant + 1 < longueur && self.c(v(enfant), v(enfant + 1)) {
            enfant += 1;
        }
        if self.c(v(enfant), v(depart)) {
            return;
        }
        let sommet = self.v[v(depart)];
        loop {
            self.v[v(depart)] = self.v[v(enfant)];
            depart = enfant;
            if (longueur - 2) / 2 < enfant {
                break;
            }
            enfant = 2 * enfant + 1;
            if enfant + 1 < longueur && self.c(v(enfant), v(enfant + 1)) {
                enfant += 1;
            }
            if (self.avant)(&self.v[v(enfant)], &sommet) {
                break;
            }
        }
        self.v[v(depart)] = sommet;
    }
    /// Descend le trou de la racine jusqu'à une feuille et rend sa place.
    fn descendre_trou(&mut self, premier: usize, longueur: usize) -> usize {
        let (mut trou, mut enfant) = (0, 0);
        loop {
            enfant = 2 * enfant + 1;
            if enfant + 1 < longueur && self.c(premier + enfant, premier + enfant + 1) {
                enfant += 1;
            }
            self.v[premier + trou] = self.v[premier + enfant];
            trou = enfant;
            if enfant > (longueur - 2) / 2 {
                return premier + trou;
            }
        }
    }
    fn monter(&mut self, premier: usize, dernier: usize, longueur: usize) {
        if longueur <= 1 {
            return;
        }
        let mut longueur = (longueur - 2) / 2;
        let mut parent = premier + longueur;
        let mut dernier = dernier - 1;
        if !self.c(parent, dernier) {
            return;
        }
        let t = self.v[dernier];
        loop {
            self.v[dernier] = self.v[parent];
            dernier = parent;
            if longueur == 0 {
                break;
            }
            longueur = (longueur - 1) / 2;
            parent = premier + longueur;
            if !(self.avant)(&self.v[parent], &t) {
                break;
            }
        }
        self.v[dernier] = t;
    }
    fn tas(&mut self, premier: usize, dernier: usize) {
        let n = dernier - premier;
        if n > 1 {
            for depart in (0..=(n - 2) / 2).rev() {
                self.descendre(premier, n, depart);
            }
        }
        let mut dernier = dernier;
        for n in (2..=n).rev() {
            let sommet = self.v[premier];
            let trou = self.descendre_trou(premier, n);
            dernier -= 1;
            if trou == dernier {
                self.v[trou] = sommet;
            } else {
                self.v[trou] = self.v[dernier];
                self.v[dernier] = sommet;
                self.monter(premier, trou + 1, trou + 1 - premier);
            }
        }
    }

    fn introsort(&mut self, premier: usize, dernier: usize, profondeur: usize, gauche: bool) {
        let (mut premier, mut dernier, mut profondeur, mut gauche) =
            (premier, dernier, profondeur, gauche);
        loop {
            let longueur = dernier - premier;
            if self.petit(premier, dernier) {
                return;
            }
            if longueur < 24 {
                return self.insertion(premier, dernier, gauche);
            }
            if profondeur == 0 {
                return self.tas(premier, dernier);
            }
            profondeur -= 1;
            let moitie = longueur / 2;
            if longueur > 128 {
                self.sort3(premier, premier + moitie, dernier - 1);
                self.sort3(premier + 1, premier + moitie - 1, dernier - 2);
                self.sort3(premier + 2, premier + moitie + 1, dernier - 3);
                self.sort3(premier + moitie - 1, premier + moitie, premier + moitie + 1);
                self.v.swap(premier, premier + moitie);
            } else {
                self.sort3(premier + moitie, premier, dernier - 1);
            }
            // Le pivot égale le plus grand élément de la gauche, déjà triée :
            // tout ce qui l'égale va à gauche et n'a plus à être trié.
            if !gauche && premier > 0 && !self.c(premier - 1, premier) {
                premier = self.partager_egaux_a_gauche(premier, dernier);
                continue;
            }
            let (i, deja) = self.partager_egaux_a_droite(premier, dernier);
            if deja {
                let debut_trie = self.insertion_incomplete(premier, i);
                if self.insertion_incomplete(i + 1, dernier) {
                    if debut_trie {
                        return;
                    }
                    dernier = i;
                    continue;
                } else if debut_trie {
                    premier = i + 1;
                    continue;
                }
            }
            self.introsort(premier, i, profondeur, gauche);
            gauche = false;
            premier = i + 1;
        }
    }
}

#[cfg(test)]
mod tests {
    use super::trier;
    /// Suite fixe, sans dépendance.
    fn suite(graine: &mut u64) -> u64 {
        *graine = graine
            .wrapping_mul(6364136223846793005)
            .wrapping_add(1442695040888963407);
        *graine >> 33
    }
    #[test]
    fn trie_toutes_les_tailles() {
        let mut graine = 7;
        for n in 0..400 {
            for cles in [2, 5, 1000] {
                let mut v: Vec<(u64, usize)> =
                    (0..n).map(|i| (suite(&mut graine) % cles, i)).collect();
                let mut attendu = v.clone();
                trier(&mut v, |a, b| a.0 > b.0);
                assert!(v.windows(2).all(|p| p[0].0 >= p[1].0), "{n} {cles}");
                // Même contenu, à l'ordre des égaux près.
                attendu.sort();
                v.sort();
                assert_eq!(v, attendu);
            }
        }
    }
    #[test]
    fn garde_l_ordre_des_egaux_sous_vingt_quatre() {
        let mut v: Vec<(u32, usize)> = (0..23).map(|i| (i as u32 % 3, i)).collect();
        trier(&mut v, |a, b| a.0 > b.0);
        assert!(v.windows(2).all(|p| p[0].0 > p[1].0 || p[0].1 < p[1].1));
    }
    #[test]
    fn comparateur_incoherent_sans_panique() {
        for n in 0..200 {
            let mut v: Vec<f32> = (0..n)
                .map(|i| {
                    if i % 3 == 0 {
                        f32::NAN
                    } else {
                        (i * 7 % 13) as f32
                    }
                })
                .collect();
            trier(&mut v, |a, b| a > b);
            trier(&mut v, |_, _| true);
            assert_eq!(v.len(), n);
        }
    }
    /// Relecture : des NaN tirés au hasard, jusqu'aux tailles qui passent par
    /// la médiane de neuf et par le tri par tas, sous trois comparateurs dont
    /// deux ne sont pas des ordres.
    #[test]
    fn nan_tires_au_hasard_sans_panique() {
        let mut graine = 11;
        for tour in 0..600 {
            let n = (suite(&mut graine) % 1500) as usize;
            let mut v: Vec<f32> = (0..n)
                .map(|_| match suite(&mut graine) % 4 {
                    0 => f32::NAN,
                    _ => (suite(&mut graine) % 9) as f32,
                })
                .collect();
            match tour % 3 {
                0 => trier(&mut v, |a, b| a > b),
                1 => trier(&mut v, |a, b| a >= b),
                _ => trier(&mut v, |a, b| a.is_nan() || a > b),
            }
            assert_eq!(v.len(), n);
        }
    }
}

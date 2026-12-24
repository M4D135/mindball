//! Pièces communes aux pages et au tableau de bord : afficheurs à segments,
//! billes de vie, boutons et logo.
use super::toile::{Canevas, ENCRE, PANNEAU_NOIR, melange, pt, rvb, rvba};
use ricochey::nombres::max;
use ricochey::types::Couleur;

pub(super) fn bouton_encadre(
    c: &Canevas,
    [x, y, w, h]: [f32; 4],
    libelle: &str,
    accent: Couleur,
    taille: i32,
) {
    // L'original prévoit aussi un bouton choisi ou éteint, sans appelant.
    c.boite(x, y, w, h, PANNEAU_NOIR);
    c.bordure(x, y, w, h, accent, 1.5f32);
    c.boite(x + 9., y + 5., w - 18., 1f32, rvba(0.72, 0.84, 0.94, 0.55));
    c.centre(x, y, w, h, libelle, taille, ENCRE, true);
}

/// Interrupteur de verre du tableau de bord.
pub(super) fn interrupteur(
    c: &Canevas,
    [x, y, w, h]: [f32; 4],
    libelle: &str,
    accent: Couleur,
    taille: i32,
) {
    let rayon = h * 0.48;
    c.verre(
        x,
        y,
        w,
        h,
        if rayon < 16. { rayon } else { 16. },
        accent,
        false,
        0.74,
    );
    c.centre(x, y, w, h, libelle, taille, ENCRE, true);
}

/// Logo de la carte : une ombre, huit contours décalés et le cœur.
pub(super) fn logo(c: &Canevas, [x, y, w, h]: [f32; 4], taille: i32, couleurs: [Couleur; 3]) {
    const NOM: &str = "RICOCHEY";
    let [coeur, contour, ombre] = couleurs;
    c.centre(x + 6., y + 5., w, h, NOM, taille, ombre, true);
    let decalages: [[f32; 2]; 8] = [
        [-3., 0.],
        [3., 0.],
        [0., -3.],
        [0., 3.],
        [-2., -2.],
        [2., -2.],
        [-2., 2.],
        [2., 2.],
    ];
    for [dx, dy] in decalages {
        // Les décalages sont ajoutés en double précision.
        c.centre(
            f64::from(x) + f64::from(dx),
            f64::from(y) + f64::from(dy),
            w,
            h,
            NOM,
            taille,
            contour,
            true,
        );
    }
    c.centre(x, y, w, h, NOM, taille, coeur, true);
}

pub(super) fn largeur_led(chiffres: i32, hauteur: f32) -> f32 {
    max(1, chiffres) as f32 * (hauteur * 0.58 + hauteur * 0.30)
}

/// Afficheur à sept segments. Un caractère qui n'est pas un chiffre laisse
/// une place vide.
pub(super) fn chiffres_led(
    c: &Canevas,
    x: f32,
    y: f32,
    valeur: &str,
    hauteur: f32,
    couleur: Couleur,
) {
    const MASQUES: [u8; 10] = [63, 6, 91, 79, 102, 109, 125, 7, 127, 111];
    let largeur = hauteur * 0.58;
    let ecart = hauteur * 0.30;
    let epaisseur = max(1.25, hauteur * 0.10);
    let mut cx = x;
    for caractere in valeur.bytes() {
        if !caractere.is_ascii_digit() {
            cx += largeur + ecart;
            continue;
        }
        let masque = MASQUES[usize::from(caractere - b'0')];
        let milieu = y + hauteur * 0.5;
        let bas = y + hauteur;
        let debuts = [
            [cx, y],
            [cx + largeur, y],
            [cx + largeur, milieu],
            [cx, bas],
            [cx, milieu],
            [cx, y],
            [cx, milieu],
        ];
        let fins = [
            [cx + largeur, y],
            [cx + largeur, milieu],
            [cx + largeur, bas],
            [cx + largeur, bas],
            [cx, bas],
            [cx, milieu],
            [cx + largeur, milieu],
        ];
        for (segment, (a, b)) in debuts.into_iter().zip(fins).enumerate() {
            let trait_ = [pt(a[0], a[1]), pt(b[0], b[1])];
            let allume = masque & (1 << segment) != 0;
            let teinte = |a| rvba(couleur.r, couleur.v, couleur.b, a);
            if allume {
                c.ligne(&trait_, teinte(0.14), epaisseur * 2.);
            }
            c.ligne(
                &trait_,
                if allume { couleur } else { teinte(0.10) },
                epaisseur,
            );
        }
        cx += largeur + ecart;
    }
}

/// Bille chromée d'une vie, allumée ou éteinte.
pub(super) fn bille(c: &Canevas, cx: f32, cy: f32, rayon: f32, active: bool) {
    if active {
        c.cercle(
            cx,
            cy,
            rayon * 1.34,
            rvba(0.10, 0.62, 1.0, 0.20),
            rayon * 0.42,
        );
    }
    const ANNEAUX: i32 = 9;
    for anneau in (1..=ANNEAUX).rev() {
        let t = anneau as f32 / ANNEAUX as f32;
        let coque = if active {
            melange(rvb(0.58, 0.72, 0.88), rvb(0.03, 0.06, 0.13), t)
        } else {
            melange(rvb(0.16, 0.18, 0.22), rvb(0.02, 0.03, 0.05), t)
        };
        c.cercle(cx, cy, rayon * t, coque, max(1.0, rayon * 0.22));
    }
    if active {
        c.cercle(
            cx,
            cy + rayon * 0.34,
            rayon * 0.56,
            rvba(0.20, 0.52, 0.86, 0.55),
            rayon * 0.26,
        );
        c.cercle(
            cx - rayon * 0.34,
            cy - rayon * 0.36,
            rayon * 0.20,
            rvba(0.96, 0.99, 1.0, 0.95),
            rayon * 0.22,
        );
        c.cercle(
            cx,
            cy,
            rayon * 0.97,
            rvba(0.55, 0.80, 1.0, 0.60),
            max(0.8, rayon * 0.11),
        );
    } else {
        c.cercle(
            cx,
            cy,
            rayon * 0.95,
            rvba(0.22, 0.25, 0.30, 0.55),
            max(0.8, rayon * 0.10),
        );
    }
}

/// Pictogramme du changement d'orientation.
pub(super) fn icone_orientation(c: &Canevas, x: f32, y: f32, portrait: bool, couleur: Couleur) {
    if portrait {
        c.bordure(x + 4., y, 9f32, 18f32, couleur, 1.2f32);
        c.boite(x + 6., y + 3., 5f32, 1.2f32, couleur);
        return;
    }
    c.bordure(x, y + 4., 18f32, 9f32, couleur, 1.2f32);
    c.boite(x + 3., y + 6., 1.2f32, 5f32, couleur);
}

/// Remplit les repères `{0}`, `{1}`… l'un après l'autre, comme `ReplaceInline`.
pub(super) fn remplir(modele: &str, valeurs: &[&str]) -> String {
    let mut texte = modele.to_owned();
    for (i, v) in valeurs.iter().enumerate() {
        texte = texte.replace(&format!("{{{i}}}"), v);
    }
    texte
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn reperes() {
        assert_eq!(
            remplir("CH {0} · S{1} · {0}", &["03", "7"]),
            "CH 03 · S7 · 03"
        );
        // Une valeur qui contient un repère suivant est remplie à son tour.
        assert_eq!(remplir("{0}{1}", &["{1}", "x"]), "xx");
        assert_eq!(remplir("sans", &["a"]), "sans");
    }

    #[test]
    fn afficheur() {
        assert_eq!(largeur_led(0, 10.), 10. * 0.58 + 10. * 0.30);
        assert_eq!(largeur_led(3, 10.), 3. * (10f32 * 0.58 + 10. * 0.30));
    }
}

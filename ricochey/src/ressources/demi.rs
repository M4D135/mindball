//! Demi-flottants IEEE 754, arrondis au pair comme `struct.pack("<e", x)` de Python.

/// `None` quand la valeur dépasse le plus grand demi-flottant.
pub fn demi(x: f64) -> Option<u16> {
    let bits = x.to_bits();
    let signe = ((bits >> 48) & 0x8000) as u16;
    let a = x.abs();
    if x.is_nan() {
        // Une charge utile perdue à la troncature donne un NaN silencieux.
        let charge = (bits >> 42 & 0x3ff) as u16;
        return Some(signe | 0x7c00 | if charge == 0 { 0x200 } else { charge });
    }
    if a.is_infinite() {
        return Some(signe | 0x7c00);
    }
    if a >= 65520. {
        return None;
    }
    let exposant = ((a.to_bits() >> 52) as i32 - 1023).max(-14);
    let echelle = f64::from_bits(((10 - exposant + 1023) as u64) << 52);
    // La mantisse entière porte son bit implicite, qui complète l’exposant.
    let mantisse = (a * echelle).round_ties_even() as u16;
    Some(signe | ((((exposant + 14) as u16) << 10) + mantisse))
}

#[cfg(test)]
mod essais {
    use super::demi;
    #[test]
    fn arrondi_au_pair() {
        assert_eq!(demi(1.), Some(0x3c00));
        assert_eq!(demi(-0.), Some(0x8000));
        assert_eq!(demi(1. + 1. / 2048.), Some(0x3c00));
        assert_eq!(demi(1. + 3. / 2048.), Some(0x3c02));
        assert_eq!(demi(2f64.powi(-25)), Some(0));
        assert_eq!(demi(65519.9), Some(0x7bff));
        assert_eq!(demi(65520.), None);
    }
}

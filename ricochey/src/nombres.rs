//! Arithmétique de l'hôte d'origine : bornes, arrondis, interpolations et
//! vecteurs en double précision (`CoreMinimal.h` et libc++).
//!
//! Le compilateur C++ promeut les arguments de types différents. Ici les deux
//! arguments ont le même type : l'appelant écrit la promotion, par exemple
//! `max(f64::from(a), b)` pour `FMath::Max(float, double)`.
//!
//! Sans équivalent ici, car la bibliothèque standard de Rust rend les mêmes
//! bits : `FMath::Frac` est `fract`, `FMath::Fmod` et `std::fmod` sont `%`,
//! `std::round` est `round`, `std::lround` est `round() as i64`,
//! `DegreesToRadians` est `to_radians`, `std::hypot` à deux arguments est
//! `hypot`. `f32::max`, `min` et `clamp` traitent autrement les NaN, et
//! `clamp` panique si les bornes sont inversées : préférer ce module.
//! `FMath::Sign` n'est pas `signum`, qui donne ±1 pour zéro et non zéro.
//!
//! Le sinus et le cosinus d'un même angle passent par [`sinus_cosinus`] : sur
//! Mac, leur dernier bit n'est pas toujours celui de `sin` et de `cos`.
use crate::pilote::V;
use std::ops::{Add, AddAssign, Div, Mul, MulAssign, Sub, SubAssign};

/// `f32` ou `f64`, pour écrire une seule fois les formules des deux types.
pub trait Reel:
    Copy
    + PartialOrd
    + Add<Output = Self>
    + Sub<Output = Self>
    + Mul<Output = Self>
    + Div<Output = Self>
{
    const ZERO: Self;
    const UN: Self;
    const DEUX: Self;
    const TROIS: Self;
    /// Au-delà, ou sous son inverse, `hypot3` change d'échelle.
    const SEUIL: Self;
    const REDUCTION: Self;
    fn racine(self) -> Self;
    fn les_deux(self) -> (Self, Self);
    fn plus_grand_module(self, y: Self, z: Self) -> Self;
}
#[cfg(target_vendor = "apple")]
mod systeme {
    #[repr(C)]
    pub struct Paire<T> {
        pub sinus: T,
        pub cosinus: T,
    }
    unsafe extern "C" {
        pub safe fn __sincosf_stret(x: f32) -> Paire<f32>;
        pub safe fn __sincos_stret(x: f64) -> Paire<f64>;
    }
}
macro_rules! reel {
    ($t:ident, $appel:ident, $un:expr, $mantisse:expr, $demi:expr) => {
        impl Reel for $t {
            const ZERO: Self = 0.;
            const UN: Self = 1.;
            const DEUX: Self = 2.;
            const TROIS: Self = 3.;
            const SEUIL: Self = $t::from_bits(($un + $demi) << $mantisse);
            const REDUCTION: Self = $t::from_bits(($un - $demi - 20) << $mantisse);
            fn racine(self) -> Self {
                self.sqrt()
            }
            #[cfg(target_vendor = "apple")]
            fn les_deux(self) -> (Self, Self) {
                let r = systeme::$appel(self);
                (r.sinus, r.cosinus)
            }
            #[cfg(not(target_vendor = "apple"))]
            fn les_deux(self) -> (Self, Self) {
                (self.sin(), self.cos())
            }
            fn plus_grand_module(self, y: Self, z: Self) -> Self {
                self.abs().max(y.abs().max(z.abs()))
            }
        }
    };
}
reel!(f32, __sincosf_stret, 127, 23, 64);
reel!(f64, __sincos_stret, 1023, 52, 512);

/// `FMath::Max` : le premier argument s'ils sont égaux, le second si l'un est NaN.
#[inline]
pub fn max<T: PartialOrd>(x: T, y: T) -> T {
    if x >= y { x } else { y }
}
/// `FMath::Min` : le premier argument s'ils sont égaux, le second si l'un est NaN.
#[inline]
pub fn min<T: PartialOrd>(x: T, y: T) -> T {
    if x <= y { x } else { y }
}
/// `std::max` : le premier argument s'ils sont égaux ou si l'un est NaN.
#[inline]
pub fn max_std<T: PartialOrd>(x: T, y: T) -> T {
    if x < y { y } else { x }
}
/// `std::min` : le premier argument s'ils sont égaux ou si l'un est NaN.
#[inline]
pub fn min_std<T: PartialOrd>(x: T, y: T) -> T {
    if y < x { y } else { x }
}
/// `FMath::Clamp` et `std::clamp`. Un NaN traverse, des bornes inversées
/// donnent la première qui s'applique.
#[inline]
pub fn borner<T: PartialOrd>(x: T, a: T, b: T) -> T {
    if x < a {
        a
    } else if x > b {
        b
    } else {
        x
    }
}

/// `FMath::Lerp` : `a + (b - a) * t`, pour des nombres ou des vecteurs. Ne
/// rend pas toujours `b` en `t = 1`.
#[inline]
pub fn lerp_simple<T, A>(a: T, b: T, t: A) -> T
where
    T: Copy + Add<Output = T> + Sub<Output = T> + Mul<A, Output = T>,
{
    a + (b - a) * t
}
/// `std::lerp` de libc++, exacte aux deux extrémités et monotone. Même code
/// dans le SDK du Mac et dans llvm-mingw.
#[inline]
pub fn lerp_std<T: Reel>(a: T, b: T, t: T) -> T {
    if (a <= T::ZERO && b >= T::ZERO) || (a >= T::ZERO && b <= T::ZERO) {
        return t * b + (T::UN - t) * a;
    }
    if t == T::UN {
        return b;
    }
    let x = a + t * (b - a);
    if (t > T::UN) == (b > a) {
        max_std(b, x)
    } else {
        min_std(b, x)
    }
}
/// `std::hypot` à trois arguments de libc++ : la racine de la somme des
/// carrés, mise à l'échelle aux seuls extrêmes. `ferro::fmath::hypot3` suit
/// JavaScript et donne d'autres bits.
#[inline]
pub fn hypot3<T: Reel>(x: T, y: T, z: T) -> T {
    let m = x.plus_grand_module(y, z);
    let k = if m > T::SEUIL {
        T::REDUCTION
    } else if m < T::UN / T::SEUIL {
        T::UN / T::REDUCTION
    } else {
        T::UN
    };
    let (x, y, z) = (x * k, y * k, z * k);
    (x * x + y * y + z * z).racine() / k
}
/// Sinus et cosinus d'un même angle, employés ensemble par l'original.
///
/// Sur Mac, clang réunit alors les deux appels en `__sincosf_stret`, qui
/// n'arrondit pas toujours comme `sinf` et `cosf`. `f32::sin_cos` subit ou non
/// cette réunion, selon ce que l'optimiseur déplace. Sous Windows, clang garde
/// les deux appels ; rustc les réunit en `sincosf`, mais celle de llvm-mingw
/// appelle `sinf` puis `cosf` : mêmes bits, réunis ou non. Si un seul des deux sert dans une branche, l'original a pu
/// les séparer : le banc du lot tranche.
#[inline]
pub fn sinus_cosinus<T: Reel>(angle: T) -> (T, T) {
    angle.les_deux()
}
/// `FMath::SmoothStep`.
#[inline]
pub fn smoothstep<T: Reel>(a: T, b: T, x: T) -> T {
    if x <= a {
        return T::ZERO;
    }
    if x >= b {
        return T::UN;
    }
    let t = (x - a) / (b - a);
    t * t * (T::TROIS - T::DEUX * t)
}

// Hors de l'intervalle du type entier, la conversion C++ est indéfinie. Celle
// de Rust sature, comme l'instruction ARM du client Mac. Un PC x86 rendait
// i32::MIN ; aucune valeur du jeu n'atteint ces bornes.

/// `FMath::RoundToInt` : 0,5 s'ajoute en `f64`, même à un `f32`. Les demis
/// montent, donc -2,5 donne -2.
#[inline]
pub fn arrondi_i32(x: impl Into<f64>) -> i32 {
    (x.into() + 0.5).floor() as i32
}
/// `FMath::RoundToInt64`.
#[inline]
pub fn arrondi_i64(x: f64) -> i64 {
    (x + 0.5).floor() as i64
}
/// `FMath::RoundToFloat` : 0,5 s'ajoute en `f32`. Le prédécesseur de 0,5 donne 1.
#[inline]
pub fn arrondi_f32(x: f32) -> f32 {
    (x + 0.5).floor()
}
/// `FMath::FloorToInt`.
#[inline]
pub fn plancher_i32(x: impl Into<f64>) -> i32 {
    x.into().floor() as i32
}
/// `FMath::CeilToInt`.
#[inline]
pub fn plafond_i32(x: impl Into<f64>) -> i32 {
    x.into().ceil() as i32
}
/// `FMath::IsNearlyZero`, avec la tolérance de l'original. NaN n'est pas nul.
#[inline]
pub fn presque_nul(x: impl Into<f64>) -> bool {
    x.into().abs() <= 1e-8
}
/// `HashCombineFast`.
#[inline]
pub fn combiner(a: u32, b: u32) -> u32 {
    a ^ b
        .wrapping_add(0x9e37_79b9)
        .wrapping_add(a << 6)
        .wrapping_add(a >> 2)
}

// FVector2D est le `V` du pilote.
impl Add for V {
    type Output = Self;
    fn add(self, b: Self) -> Self {
        let (x, y) = (self.x + b.x, self.y + b.y);
        Self { x, y }
    }
}
impl Sub for V {
    type Output = Self;
    fn sub(self, b: Self) -> Self {
        let (x, y) = (self.x - b.x, self.y - b.y);
        Self { x, y }
    }
}
impl Mul<f64> for V {
    type Output = Self;
    fn mul(self, k: f64) -> Self {
        let (x, y) = (self.x * k, self.y * k);
        Self { x, y }
    }
}
impl Div<f64> for V {
    type Output = Self;
    fn div(self, k: f64) -> Self {
        let (x, y) = (self.x / k, self.y / k);
        Self { x, y }
    }
}
impl AddAssign for V {
    fn add_assign(&mut self, b: Self) {
        *self = *self + b;
    }
}
impl SubAssign for V {
    fn sub_assign(&mut self, b: Self) {
        *self = *self - b;
    }
}
impl MulAssign<f64> for V {
    fn mul_assign(&mut self, k: f64) {
        *self = *self * k;
    }
}
impl From<[f64; 2]> for V {
    fn from([x, y]: [f64; 2]) -> Self {
        Self { x, y }
    }
}
impl From<V> for [f64; 2] {
    fn from(v: V) -> Self {
        [v.x, v.y]
    }
}
impl From<V> for crate::bonus::Plan {
    fn from(V { x, y }: V) -> Self {
        Self { x, y }
    }
}
impl From<crate::bonus::Plan> for V {
    fn from(p: crate::bonus::Plan) -> Self {
        Self { x: p.x, y: p.y }
    }
}
impl V {
    pub const NUL: Self = Self { x: 0., y: 0. };
    pub const fn new(x: f64, y: f64) -> Self {
        Self { x, y }
    }
    pub fn norme2(self) -> f64 {
        self.x * self.x + self.y * self.y
    }
    pub fn norme(self) -> f64 {
        self.norme2().sqrt()
    }
    /// `GetClampedToMaxSize`.
    pub fn limite(self, norme: f64) -> Self {
        if norme < 1e-4 {
            return Self::NUL;
        }
        let q = self.norme2();
        if q > norme * norme {
            self * (norme / q.sqrt())
        } else {
            self
        }
    }
    /// `IsNearlyZero` : composante par composante, à 0,0001 près.
    pub fn presque_nul(self) -> bool {
        self.x.abs() <= 1e-4 && self.y.abs() <= 1e-4
    }
    /// `GetRotated`.
    pub fn tourne(self, degres: f64) -> Self {
        let (s, c) = sinus_cosinus(degres.to_radians());
        Self {
            x: c * self.x - s * self.y,
            y: s * self.x + c * self.y,
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn deux_interpolations() {
        // La forme simple manque l'arrivée, pas celle de libc++.
        assert_eq!(lerp_simple(1e8_f32, 0.3, 1.), 0.);
        assert_eq!(lerp_std(1e8_f32, 0.3, 1.), 0.3);
        assert_eq!(lerp_std(-1f64, 3., 0.25), 0.);
        assert_eq!(lerp_std(2f64, 3., 1.5), 3.5);
        let v = lerp_simple(V::new(1., 2.), V::new(3., 6.), 0.5);
        assert_eq!(v, V::new(2., 4.));
    }
    #[test]
    fn trois_arrondis() {
        let avant_demi = 0.5f32.next_down();
        assert_eq!(arrondi_i32(avant_demi), 0);
        assert_eq!(arrondi_f32(avant_demi), 1.);
        assert_eq!((arrondi_i32(-2.5f32), (-2.5f32).round()), (-2, -3.));
        assert_eq!((plancher_i32(-0.1), plafond_i32(-1.9f32)), (-1, -1));
        assert_eq!(arrondi_i64(-1e6 - 0.5), -1_000_000);
    }
    #[test]
    fn nan_selon_la_famille() {
        let n = f32::NAN;
        assert_eq!((max(n, 1.), min(n, 1.)), (1., 1.));
        assert!(max(1., n).is_nan() && min(1., n).is_nan());
        assert!(max_std(n, 1.).is_nan() && min_std(n, 1.).is_nan());
        assert_eq!((max_std(1., n), min_std(1., n)), (1., 1.));
        assert!(borner(n, 0., 1.).is_nan());
        assert_eq!(borner(0.5, 1., 0.), 1.);
    }
    #[test]
    fn hypot_aux_extremes() {
        assert_eq!(hypot3(2f32, 3., 6.), 7.);
        let (grand, petit) = (2f32.powi(100), 2f64.powi(-700));
        assert_eq!(hypot3(2. * grand, 3. * grand, 6. * grand), 7. * grand);
        assert_eq!(hypot3(2. * petit, 3. * petit, 6. * petit), 7. * petit);
        assert_eq!(hypot3(f64::INFINITY, 1., 1.), f64::INFINITY);
    }
}

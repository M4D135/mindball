use crate::model::{Phase, View};

const WHITE: u32 = 0xf7fbff;
const MINT: u32 = 0x70ffde;
const AMBER: u32 = 0xffcb74;
const DARK: u32 = 0x07121f;

// Glyphes par colonne. Chiffres de chasse constante pour éviter les sauts de score.
fn glyph(c: u8) -> [u8; 5] {
    match c {
        b'A' => [126, 9, 9, 9, 126],
        b'B' => [127, 73, 73, 73, 54],
        b'C' => [62, 65, 65, 65, 34],
        b'D' => [127, 65, 65, 34, 28],
        b'E' => [127, 73, 73, 73, 65],
        b'F' => [127, 9, 9, 9, 1],
        b'G' => [62, 65, 73, 73, 122],
        b'H' => [127, 8, 8, 8, 127],
        b'I' => [0, 65, 127, 65, 0],
        b'J' => [32, 64, 65, 63, 1],
        b'K' => [127, 8, 20, 34, 65],
        b'L' => [127, 64, 64, 64, 64],
        b'M' => [127, 2, 12, 2, 127],
        b'N' => [127, 4, 8, 16, 127],
        b'O' => [62, 65, 65, 65, 62],
        b'P' => [127, 9, 9, 9, 6],
        b'Q' => [62, 65, 81, 33, 94],
        b'R' => [127, 9, 25, 41, 70],
        b'S' => [70, 73, 73, 73, 49],
        b'T' => [1, 1, 127, 1, 1],
        b'U' => [63, 64, 64, 64, 63],
        b'V' => [31, 32, 64, 32, 31],
        b'W' => [63, 64, 56, 64, 63],
        b'X' => [99, 20, 8, 20, 99],
        b'Y' => [3, 4, 120, 4, 3],
        b'Z' => [97, 81, 73, 69, 67],
        b'0' => [62, 81, 73, 69, 62],
        b'1' => [0, 66, 127, 64, 0],
        b'2' => [98, 81, 73, 73, 70],
        b'3' => [34, 65, 73, 73, 54],
        b'4' => [24, 20, 18, 127, 16],
        b'5' => [39, 69, 69, 69, 57],
        b'6' => [62, 73, 73, 73, 50],
        b'7' => [1, 113, 9, 5, 3],
        b'8' => [54, 73, 73, 73, 54],
        b'9' => [38, 73, 73, 73, 62],
        b'/' => [32, 16, 8, 4, 2],
        b'-' => [8; 5],
        b'.' => [0, 96, 96, 0, 0],
        b'+' => [8, 8, 62, 8, 8],
        _ => [0; 5],
    }
}

fn rect(d: &mut [u32], w: usize, x: usize, y: usize, a: usize, b: usize, c: u32) {
    if x >= w {
        return;
    }
    for row in d.chunks_exact_mut(w).skip(y).take(b) {
        row[x..(x + a).min(w)].fill(c);
    }
}

pub fn text(d: &mut [u32], w: usize, x: usize, y: usize, s: &str, k: usize, c: u32) {
    for (shift, col) in [(k, DARK), (0, c)] {
        for (i, ch) in s.bytes().enumerate() {
            for (j, mask) in glyph(ch).into_iter().enumerate() {
                for m in 0..7 {
                    if mask & (1 << m) != 0 {
                        rect(
                            d,
                            w,
                            x + (6 * i + j) * k + shift,
                            y + m * k + shift,
                            k,
                            k,
                            col,
                        );
                    }
                }
            }
        }
    }
}
fn center(d: &mut [u32], w: usize, y: usize, s: &str, k: usize, c: u32) {
    text(
        d,
        w,
        w.saturating_sub((s.len() * 6 - 1) * k) / 2,
        y,
        s,
        k,
        c,
    );
}
#[derive(Default, Clone, Copy)]
pub struct Overlay {
    pub welcome: bool,
    pub paused: bool,
    pub muted: bool,
    pub best: u32,
    pub bonus: bool,
}
pub fn draw(d: &mut [u32], w: usize, h: usize, v: &View, ui: Overlay) {
    let k = (w / 400).min(h / 205).max(1);
    if ui.welcome || ui.paused || (!ui.bonus && matches!(v.phase, Phase::Lost | Phase::Won)) {
        for pixel in &mut *d {
            *pixel = ((*pixel & 0xfcfcfc) >> 2) + 0x030916
        }
        let title = if ui.welcome {
            "TRIP"
        } else if ui.paused {
            "PAUSE"
        } else if v.phase == Phase::Won {
            "VICTOIRE"
        } else {
            "FIN"
        };
        let y = h.saturating_sub(100 * k) / 2;
        center(d, w, y, title, 5 * k, WHITE);
        let rule = w / 2;
        for i in 0..8 {
            rect(
                d,
                w,
                rule.saturating_sub(47 * k) + i * 12 * k,
                y + 43 * k,
                10 * k,
                k,
                if i < v.stage as usize { MINT } else { 0x507491 },
            );
        }
        if ui.welcome {
            center(d, w, y + 53 * k, "FLASHES ET MOUVEMENTS RAPIDES", k, AMBER);
            center(d, w, y + 71 * k, "CLIC / ESPACE    JOUER", k, MINT);
            center(d, w, y + 86 * k, "B    CRISTAUX", k, WHITE);
        } else if ui.paused {
            center(d, w, y + 54 * k, "ECHAP   REPRENDRE", k, MINT);
            center(
                d,
                w,
                y + 70 * k,
                "R   RECOMMENCER     F11   PLEIN ECRAN",
                k,
                WHITE,
            );
            center(
                d,
                w,
                y + 86 * k,
                "B   CHANGER DE MODE     Q   QUITTER",
                k,
                WHITE,
            );
        } else {
            center(
                d,
                w,
                y + 54 * k,
                &format!("{:06}     RECORD {:06}", v.score, ui.best.max(v.score)),
                k,
                WHITE,
            );
            center(d, w, y + 77 * k, "CLIC / ESPACE    REJOUER", k, MINT);
        }
        center(
            d,
            w,
            h.saturating_sub(k * 20),
            &format!(
                "C  CONFORT {}      M  SON {}",
                if v.comfort { "ON" } else { "OFF" },
                if ui.muted { "OFF" } else { "ON" }
            ),
            k,
            WHITE,
        );
        return;
    }
    if ui.bonus {
        return;
    }
    let p = 8 * k;
    rect(d, w, p, p, 62 * k, 16 * k, DARK);
    text(
        d,
        w,
        p + 4 * k,
        p + 4 * k,
        &format!("{:06}", v.score.min(999999)),
        k,
        WHITE,
    );
    for n in 0..v.lives.min(4) as usize {
        let x = p + (42 + 5 * n) * k;
        rect(d, w, x, p + 6 * k, 4 * k, 3 * k, MINT);
        rect(d, w, x + k, p + 5 * k, 2 * k, 5 * k, MINT);
    }
    if v.chain >= 3 {
        text(
            d,
            w,
            p + 3 * k,
            p + 19 * k,
            &format!("X{}", v.chain),
            k,
            AMBER,
        );
    }
    let x = w.saturating_sub(59 * k);
    rect(d, w, x, p, 51 * k, 16 * k, DARK);
    for i in 0..8 {
        rect(
            d,
            w,
            x + (3 + 6 * i) * k,
            p + 5 * k,
            4 * k,
            6 * k,
            match (i + 1).cmp(&(v.stage as usize)) {
                std::cmp::Ordering::Less => MINT,
                std::cmp::Ordering::Equal => WHITE,
                _ => 0x345065,
            },
        );
    }
    if v.boss_hp > 0 && v.blocks.iter().any(|b| b.kind == 3 && b.z < 18.) {
        let n = v.boss_hp as usize;
        for i in 0..n {
            rect(
                d,
                w,
                (w / 2).saturating_sub(6 * k * n) + i * 12 * k,
                p + 6 * k,
                10 * k,
                3 * k,
                AMBER,
            );
        }
    }
    if v.phase == Phase::Serve && !v.balls.is_empty() {
        center(d, w, h.saturating_sub(26 * k), "CLIC / ESPACE", k, WHITE);
    }
}

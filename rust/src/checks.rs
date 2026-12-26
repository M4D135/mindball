use crate::{
    game::Game,
    hud::{self, Overlay},
    model::Phase,
    render,
};
use std::fs::File;
use std::io::{BufWriter, Write};
use std::path::{Path, PathBuf};
type Result<T> = std::result::Result<T, Box<dyn std::error::Error>>;

fn png(path: &Path, w: usize, h: usize, pixels: &[u32]) -> Result<()> {
    let mut enc = png::Encoder::new(BufWriter::new(File::create(path)?), w as u32, h as u32);
    enc.set_color(png::ColorType::Rgb);
    enc.set_depth(png::BitDepth::Eight);
    let mut rgb = Vec::with_capacity(w * h * 3);
    for p in pixels {
        rgb.extend_from_slice(&p.to_be_bytes()[1..]);
    }
    enc.write_header()?.write_image_data(&rgb)?;
    Ok(())
}
fn frame(game: &Game, w: usize, h: usize, ui: Overlay) -> Vec<u32> {
    let mut d = vec![0; w * h];
    render::draw(&mut d, w, h, &game.view);
    hud::draw(&mut d, w, h, &game.view, ui);
    assert!(d.iter().all(|p| *p <= 0xffffff));
    d
}
pub fn run(folder: Option<PathBuf>) -> Result<()> {
    if let Some(dir) = &folder {
        std::fs::create_dir_all(dir)?
    }
    let mut report = String::new();
    for world in 0..11 {
        let mut game = Game::new(0);
        game.select(world);
        for _ in 0..(43 + world as usize * 11) {
            game.step(game.auto());
        }
        game.view.bass = 0.65;
        let ui = Overlay::default();
        let (w, h) = (960, 540);
        let d = frame(&game, w, h, ui);
        assert_eq!(d, frame(&game, w, h, ui));
        let sum = d.iter().fold(0xcbf29ce484222325u64, |acc, &p| {
            (acc ^ p as u64).wrapping_mul(0x100000001b3)
        });
        report.push_str(&format!("{world:02} {sum:016x}\n"));
        if let Some(dir) = &folder {
            png(&dir.join(format!("trip-{world:02}.png")), w, h, &d)?;
            if world == 0 {
                png(
                    &dir.join("accueil.png"),
                    w,
                    h,
                    &frame(
                        &game,
                        w,
                        h,
                        Overlay {
                            welcome: true,
                            ..ui
                        },
                    ),
                )?;
            }
        }
    }
    let mut wins = 0;
    for seed in 0..100 {
        let mut game = Game::new(seed);
        for _ in 0..72000 {
            game.step(game.auto());
            let v = &game.view;
            assert!(
                v.balls
                    .iter()
                    .all(|b| b.x.is_finite() && b.y.is_finite() && b.z.is_finite())
            );
            if matches!(v.phase, Phase::Won | Phase::Lost) {
                break;
            }
        }
        if game.view.phase == Phase::Won {
            wins += 1;
        }
    }
    report.push_str(&format!("{wins}/100\n"));
    if let Some(dir) = folder {
        File::create(dir.join("controle.txt"))?.write_all(report.as_bytes())?;
    }
    println!("{report}");
    assert_eq!(wins, 100);
    Ok(())
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn static_and_dynamic_frames() {
        let mut game = Game::new(0);
        for &(w, h) in &[(1, 1), (3, 21), (480, 300), (340, 800), (800, 340)] {
            for ui in [
                Overlay::default(),
                Overlay {
                    paused: true,
                    ..Overlay::default()
                },
                Overlay {
                    welcome: true,
                    ..Overlay::default()
                },
            ] {
                let _ = frame(&game, w, h, ui);
            }
        }
        let a = frame(&game, 512, 288, Overlay::default());
        game.view.bass = 1.;
        assert_ne!(a, frame(&game, 512, 288, Overlay::default()));
        game.view.comfort = true;
        game.view.bass = 0.;
        let b = frame(&game, 512, 288, Overlay::default());
        game.view.bass = 1.;
        assert_eq!(b, frame(&game, 512, 288, Overlay::default()));
    }
}

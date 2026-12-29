//! Préparation hors jeu du décor vitré, sans instruments, partie, caméra ni texte.
//! Chaque plage de pixels BGRA prémultipliés est précédée de son indice et de sa longueur.
use std::io::{self, Write};
unsafe extern "C" {
    fn trip_calque_cockpit(bgra: *mut u8, w: i32, h: i32, solide: bool) -> bool;
}
fn main() -> io::Result<()> {
    let fichier = std::env::args_os()
        .nth(1)
        .expect("chemin de sortie du calque");
    let mut out = io::BufWriter::new(std::fs::File::create(fichier)?);
    for (w, h) in [
        (960, 540),
        (540, 960),
        (1280, 720),
        (720, 1280),
        (1920, 1080),
        (1080, 1920),
        (640, 360),
        (360, 640),
    ] {
        for solide in [false, true] {
            let mut image = vec![0u8; 4 * (w * h) as usize];
            // SAFETY : CoreGraphics reçoit l'intégralité du tampon pendant l'appel.
            assert!(unsafe { trip_calque_cockpit(image.as_mut_ptr(), w, h, solide) });
            let mut i = 0;
            let mut plages = Vec::new();
            while i < image.len() / 4 {
                if image[i * 4 + 3] == 0 {
                    i += 1;
                    continue;
                }
                let debut = i;
                while i < image.len() / 4 && image[i * 4 + 3] != 0 {
                    i += 1;
                }
                plages.extend_from_slice(&(debut as u32).to_le_bytes());
                plages.extend_from_slice(&((i - debut) as u32).to_le_bytes());
                plages.extend_from_slice(&image[4 * debut..4 * i]);
            }
            out.write_all(&(plages.len() as u32).to_le_bytes())?;
            out.write_all(&plages)?;
        }
    }
    out.flush()
}

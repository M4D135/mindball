//! Voyage C1. Profils du tunnel, de la caméra de démonstration et du cockpit.
use std::ffi::CStr;
const TUNNEL: [&CStr; 2] = [c"tunnel", c"surface"];
const DEMO: [&CStr; 2] = [c"tunnelDemo", c"surfaceDemo"];
const OPTION: &CStr = c"RICO_CAMERA_DEMO_QA";
const COMPOSITION: [&CStr; 4] = [c"plein", c"halo", c"etalonnage", c"surimpression"];

#[cfg(windows)]
fn etapes(demo: bool) -> ferro_rendu::fxc::Etapes<'static> {
    ferro_rendu::fxc::Etapes {
        source: ferro_nuanceurs::ricochey_dx::voyage(),
        fichier: c"Jeu.hlsl",
        geometrie: if demo { DEMO } else { TUNNEL },
        option: demo.then_some(OPTION),
        composition: (!demo).then_some(COMPOSITION),
    }
}

#[cfg(windows)]
pub fn verifier_warp() -> Result<(), String> {
    ferro_rendu::fxc::verifier_warp(&[etapes(false), etapes(true)])
}

#[cfg(windows)]
#[unsafe(no_mangle)]
unsafe extern "C" fn ricochey_programmes(
    gpu: *mut std::ffi::c_void,
    demo: bool,
) -> ferro_rendu::fxc::Programmes {
    // Le client conserve son ComPtr jusqu'au transfert des programmes compilés.
    unsafe { etapes(demo).construire(gpu) }
}

#[test]
fn entrees_du_programme_voyage() {
    let source = ferro_nuanceurs::ricochey_dx::voyage();
    for nom in TUNNEL
        .into_iter()
        .chain(DEMO)
        .chain(COMPOSITION)
        .chain([OPTION])
    {
        let nom = nom.to_str().unwrap();
        assert!(
            source
                .split(|c: char| !c.is_ascii_alphanumeric() && c != '_')
                .any(|s| s == nom),
            "{nom}"
        );
    }
}

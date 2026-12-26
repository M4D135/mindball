use std::{env, fs, path::PathBuf, process::Command};

fn main() {
    println!("cargo:rerun-if-changed=Trip.ico");
    println!("cargo:rerun-if-env-changed=TRIP_CROSS_LIBS");
    if env::var("CARGO_CFG_TARGET_OS").as_deref() != Ok("windows") {
        return;
    }
    if let Some(dir) = env::var_os("TRIP_CROSS_LIBS") {
        println!(
            "cargo:rustc-link-search=native={}",
            PathBuf::from(dir).display()
        );
    }
    let dir = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    let icon = PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap()).join("Trip.ico");
    let rc = dir.join("icon.rc");
    fs::write(
        &rc,
        format!(
            "1 ICON \"{}\"\n",
            icon.display().to_string().replace('\\', "/")
        ),
    )
    .unwrap();
    let msvc = env::var("CARGO_CFG_TARGET_ENV").unwrap() == "msvc";
    let out = dir.join(if msvc { "icon.res" } else { "icon.o" });
    let ok = if msvc {
        Command::new("rc.exe")
            .arg("/nologo")
            .arg("/fo")
            .arg(&out)
            .arg(rc)
            .status()
    } else {
        Command::new("x86_64-w64-mingw32-windres")
            .arg(rc)
            .args(["-O", "coff", "-o"])
            .arg(&out)
            .status()
    };
    if ok.is_ok_and(|s| s.success()) {
        println!("cargo:rustc-link-arg={}", out.display());
    } else {
        println!("cargo:warning=Compilateur de ressources indisponible, icône système");
    }
}

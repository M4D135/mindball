//! Version minimale de macOS des clients et des bancs : celle de l'original.
//! AppKit, CoreGraphics et CoreText en tiennent compte.
fn main() {
    println!("cargo::rerun-if-changed=build.rs");
    if std::env::var("CARGO_CFG_TARGET_OS").as_deref() == Ok("macos") {
        println!("cargo::rustc-link-arg-bin=ricochey-mac=-mmacosx-version-min=15.0");
    }
}

// Puts the PSP's files (the plugin and the calibration app, built by build-psp.sh into out/psp)
// where payload.rs takes them into the program. Without them the program is still built, for
// the tests and for working on the window, and it says it cannot install.
use std::path::{Path, PathBuf};

fn main() {
    let out = PathBuf::from(std::env::var_os("OUT_DIR").expect("cargo sets OUT_DIR"));
    let psp = Path::new("..").join("out").join("psp");
    for name in ["calibrate.prx", "EBOOT.PBP"] {
        let from = psp.join(name);
        println!("cargo:rerun-if-changed={}", from.display());
        let bytes = std::fs::read(&from).unwrap_or_default();
        if bytes.is_empty() {
            println!("cargo:warning=out/psp/{name} is not there, so this build cannot install it (build the PSP parts first: see README)");
        }
        std::fs::write(out.join(name), bytes).expect("OUT_DIR can be written");
    }
    tauri_build::build()
}

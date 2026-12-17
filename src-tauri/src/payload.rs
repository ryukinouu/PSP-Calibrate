//! The PSP's files this app installs: the plugin and the calibration app, built into the program
//! (build.rs takes them from out/psp, where build-psp.sh puts them).

/// The calibration app's folder in `PSP/GAME`.
pub const APP_FOLDER: &str = "PSP/GAME/Calibrate";
/// Its folder while this was called PSP-Recalibrate (versions before 0.3.0).
pub const EARLIER_APP_FOLDER: &str = "PSP/GAME/Recalibrate";

#[derive(Debug, Clone, Copy)]
pub struct Payload {
    pub plugin: &'static [u8],
    pub app: &'static [u8],
}

impl Payload {
    /// The files this program was built with. Empty if the PSP parts were not built first.
    pub fn built_in() -> Payload {
        Payload {
            plugin: include_bytes!(concat!(env!("OUT_DIR"), "/calibrate.prx")),
            app: include_bytes!(concat!(env!("OUT_DIR"), "/EBOOT.PBP")),
        }
    }

    /// Whether this program has both files (a build without them can only show and change what
    /// is on the stick).
    pub fn present(&self) -> bool {
        // A PRX as the PSPSDK makes it is an ELF file; a PBP starts with its own mark.
        self.plugin.starts_with(b"\x7fELF") && self.app.starts_with(b"\0PBP")
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn made_up_files_are_told_from_real_ones() {
        assert!(Payload { plugin: b"\x7fELF plugin", app: b"\0PBP app" }.present());
        assert!(!Payload { plugin: b"", app: b"" }.present());
        assert!(!Payload { plugin: b"\x7fELF plugin", app: b"" }.present());
    }
}

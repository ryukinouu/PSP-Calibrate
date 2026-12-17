//! Scratch folders and a stand-in memory stick for the tests. Nothing here touches a real PSP.

use std::path::{Path, PathBuf};

/// An empty scratch folder of its own for one test.
pub fn scratch(name: &str) -> PathBuf {
    let dir = std::env::temp_dir().join(format!("psp-calibrate-test-{}-{name}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(&dir).unwrap();
    dir
}

/// Keeps the tests away from the backups of the person running them: the app's data folder is
/// a scratch folder for this run.
pub fn isolate() -> PathBuf {
    static ONCE: std::sync::OnceLock<PathBuf> = std::sync::OnceLock::new();
    ONCE.get_or_init(|| {
        let dir = scratch("data");
        std::env::set_var(crate::changes::DATA_VARIABLE, &dir);
        dir
    })
    .clone()
}

/// A scratch folder laid out like a memory stick with ARK-4 on it.
pub fn stick(name: &str) -> PathBuf {
    let root = scratch(name);
    for dir in ["PSP/GAME", "PSP/SAVEDATA/ARK_01234", "ISO", "SEPLUGINS"] {
        std::fs::create_dir_all(root.join(dir)).unwrap();
    }
    root
}

/// Writes a file, making its folders.
pub fn put(root: &Path, rel: &str, bytes: &[u8]) -> PathBuf {
    let path = root.join(rel);
    std::fs::create_dir_all(path.parent().unwrap()).unwrap();
    std::fs::write(&path, bytes).unwrap();
    path
}

/// The settings file the tests of the PSP side check the calibration app's writing against.
pub const GOLDEN_SETTINGS: &str = include_str!("../../psp/tests/golden-settings.txt");
/// The same, as version 0.1.0 wrote it (format 1).
pub const GOLDEN_SETTINGS_V1: &str = include_str!("../../psp/tests/golden-settings-v1.txt");

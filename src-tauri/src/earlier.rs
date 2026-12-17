//! What this program left on the computer while it was called PSP-Recalibrate (versions before
//! 0.3.0), dealt with as this one starts: its data folder, with the copies of every file it
//! changed on a PSP, becomes this program's, and the files the web view kept for it are thrown
//! away. (What it left on a memory stick is core.rs's and plugins.rs's.)

use std::path::{Path, PathBuf};

use crate::changes;

/// The data folder's name then.
pub const DATA_FOLDER: &str = "PSP-Recalibrate";
/// The program's identifier then, which the folders the web view keeps its files in are named
/// after.
const IDENTIFIER: &str = "io.github.ryukinouu.psprecalibrate";

/// Run once as the program starts. Nothing here can keep it from starting.
pub fn settle() {
    // A data folder named for a test run is left as it is.
    if std::env::var_os(changes::DATA_VARIABLE).is_none() {
        take_over(&changes::named(DATA_FOLDER), &changes::named(changes::DATA_FOLDER));
    }
    std::thread::spawn(|| {
        for folder in web_view_folders(|name| std::env::var_os(name)) {
            let _ = std::fs::remove_dir_all(folder);
        }
    });
}

/// Makes the earlier data folder `old` this program's, `new`, if there is one and `new` is not
/// there yet: moved in one step, or copied where it cannot be moved (then `old` stays). Says
/// whether `new` came from it.
pub fn take_over(old: &Path, new: &Path) -> bool {
    if !old.is_dir() || new.exists() {
        return false;
    }
    if std::fs::rename(old, new).is_ok() {
        return true;
    }
    // Copied beside its place first, so half a copy is never taken for the folder.
    let mut beside = new.as_os_str().to_os_string();
    beside.push(".taking-over");
    let beside = PathBuf::from(beside);
    let _ = std::fs::remove_dir_all(&beside);
    let copied = copy_folder(old, &beside).and_then(|()| std::fs::rename(&beside, new));
    if copied.is_err() {
        let _ = std::fs::remove_dir_all(&beside);
    }
    copied.is_ok()
}

fn copy_folder(from: &Path, to: &Path) -> std::io::Result<()> {
    std::fs::create_dir_all(to)?;
    for entry in std::fs::read_dir(from)? {
        let entry = entry?;
        let target = to.join(entry.file_name());
        if entry.file_type()?.is_dir() {
            copy_folder(&entry.path(), &target)?;
        } else {
            std::fs::copy(entry.path(), &target)?;
        }
    }
    Ok(())
}

/// The folders the web view kept for the earlier program, from the environment (`var`).
fn web_view_folders(var: impl Fn(&str) -> Option<std::ffi::OsString>) -> Vec<PathBuf> {
    let set = |name: &str| var(name).filter(|value| !value.is_empty()).map(PathBuf::from).filter(|dir| dir.is_absolute());
    let home = set("HOME");
    let bases: Vec<Option<PathBuf>> = if cfg!(windows) {
        vec![set("LOCALAPPDATA")]
    } else if cfg!(target_os = "macos") {
        vec![home.as_ref().map(|home| home.join("Library").join("WebKit")), home.as_ref().map(|home| home.join("Library").join("Caches"))]
    } else {
        vec![
            set("XDG_DATA_HOME").or_else(|| home.as_ref().map(|home| home.join(".local").join("share"))),
            set("XDG_CACHE_HOME").or_else(|| home.as_ref().map(|home| home.join(".cache"))),
        ]
    };
    bases.into_iter().flatten().map(|base| base.join(IDENTIFIER)).collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::testkit::{put, scratch};

    #[test]
    fn the_earlier_data_folder_becomes_this_programs_once() {
        let home = scratch("earlier-data");
        let (old, new) = (home.join(DATA_FOLDER), home.join(changes::DATA_FOLDER));
        assert!(!take_over(&old, &new), "nothing to take over");
        assert!(!new.exists());

        put(&old, "backups/2026-12-09 21.14.03 install/SEPLUGINS/PLUGINS.TXT", b"the list as it was");
        assert!(take_over(&old, &new));
        assert!(!old.exists(), "moved, not copied");
        assert_eq!(std::fs::read(new.join("backups/2026-12-09 21.14.03 install/SEPLUGINS/PLUGINS.TXT")).unwrap(), b"the list as it was");

        // The earlier program run again makes its folder again: this one's is not touched.
        put(&old, "backups/later/file.txt", b"later");
        put(&new, "backups/mine/file.txt", b"mine");
        assert!(!take_over(&old, &new));
        assert!(old.join("backups/later/file.txt").is_file() && !new.join("backups/later").exists());
        std::fs::remove_dir_all(home).unwrap();
    }

    #[test]
    fn a_folder_that_cannot_be_moved_is_copied_whole() {
        let home = scratch("earlier-copy");
        let old = home.join(DATA_FOLDER);
        put(&old, "backups/a/SEPLUGINS/recalibrate/settings.txt", b"format = 2\n");
        put(&old, "backups/b/PSP/GAME/Recalibrate/EBOOT.PBP", b"\0PBP");
        let copy = home.join("copy");
        copy_folder(&old, &copy).unwrap();
        assert_eq!(std::fs::read(copy.join("backups/a/SEPLUGINS/recalibrate/settings.txt")).unwrap(), b"format = 2\n");
        assert_eq!(std::fs::read(copy.join("backups/b/PSP/GAME/Recalibrate/EBOOT.PBP")).unwrap(), b"\0PBP");
        std::fs::remove_dir_all(home).unwrap();
    }

    #[test]
    fn only_the_earlier_programs_own_web_view_folders_are_named() {
        let home = if cfg!(windows) { "C:\\Users\\someone" } else { "/home/someone" };
        let var = |name: &str| match name {
            "LOCALAPPDATA" => Some(std::ffi::OsString::from(format!("{home}\\AppData\\Local"))),
            "HOME" => Some(std::ffi::OsString::from(home)),
            _ => None,
        };
        let folders = web_view_folders(var);
        assert!(!folders.is_empty());
        for folder in &folders {
            assert!(folder.is_absolute() && folder.ends_with(IDENTIFIER), "{}", folder.display());
        }
        // Without a place to look, nothing is named (and so nothing deleted).
        assert!(web_view_folders(|_| None).is_empty());
        assert!(web_view_folders(|_| Some("relative".into())).is_empty());
    }
}

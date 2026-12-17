//! Every change the app makes to a memory stick goes through here: a file that is about to be
//! replaced or deleted is first copied to the computer, into a folder of its own for that change
//! (`backups/<date and time> <what>/<the file's path on the stick>` in the app's data folder), so
//! anything this app ever changed can be put back by copying it over.
//!
//! Files are written beside their place and moved over it once complete, and flushed to the
//! stick before the call returns: a PSP taken out of USB mode right after, or a full stick,
//! cannot leave half a file where the old one was.

use std::io::{self, Write};
use std::path::{Path, PathBuf};

use crate::{os, stick};

/// The data folder's name.
pub const DATA_FOLDER: &str = "PSP-Calibrate";
/// The environment variable that names another data folder, for tests.
pub const DATA_VARIABLE: &str = "PSP_CALIBRATE_DATA";

/// The app's data folder: `%APPDATA%\PSP-Calibrate` on Windows, `~/Library/Application
/// Support/PSP-Calibrate` on macOS, `$XDG_CONFIG_HOME/PSP-Calibrate`
/// (`~/.config/PSP-Calibrate`) on Linux. `PSP_CALIBRATE_DATA` names another one, for tests.
pub fn data_dir() -> PathBuf {
    if let Some(dir) = std::env::var_os(DATA_VARIABLE) {
        return PathBuf::from(dir);
    }
    named(DATA_FOLDER)
}

/// The folder called `name` where programs keep their settings on this system.
pub fn named(name: &str) -> PathBuf {
    base(|name| std::env::var_os(name)).unwrap_or_else(std::env::temp_dir).join(name)
}

/// The folder for programs' settings, from the environment (`var`).
fn base(var: impl Fn(&str) -> Option<std::ffi::OsString>) -> Option<PathBuf> {
    let set = |name: &str| var(name).filter(|value| !value.is_empty()).map(PathBuf::from);
    if cfg!(windows) {
        set("APPDATA")
    } else if cfg!(target_os = "macos") {
        set("HOME").map(|home| home.join("Library").join("Application Support"))
    } else {
        set("XDG_CONFIG_HOME").filter(|dir| dir.is_absolute()).or_else(|| set("HOME").map(|home| home.join(".config")))
    }
}

/// Where the copies are kept.
pub fn backups_dir() -> PathBuf {
    data_dir().join("backups")
}

/// The changes to one stick for one thing the user asked for.
pub struct Changes {
    root: PathBuf,
    what: String,
    /// The folder the copies go to, once there is one.
    backup: Option<PathBuf>,
    kept: Vec<String>,
}

impl Changes {
    /// `what` names the change in the backup folder's name (`install`, `remove`...).
    pub fn new(root: &Path, what: &str) -> Changes {
        Changes { root: root.to_path_buf(), what: what.to_string(), backup: None, kept: Vec::new() }
    }

    pub fn root(&self) -> &Path {
        &self.root
    }

    /// The file at `rel` (a path inside the stick), if it is there.
    pub fn read(&self, rel: &str) -> Option<Vec<u8>> {
        std::fs::read(stick::find(&self.root, rel)).ok()
    }

    /// Copies the file at `rel` to the backup folder, the first time this change touches it.
    fn keep(&mut self, rel: &str) -> io::Result<()> {
        let path = stick::find(&self.root, rel);
        if !path.is_file() || self.kept.iter().any(|done| done.eq_ignore_ascii_case(rel)) {
            return Ok(());
        }
        let folder = match &self.backup {
            Some(folder) => folder.clone(),
            None => {
                let folder = new_folder(&backups_dir(), &format!("{} {}", stamp(os::local_time()), self.what))?;
                self.backup = Some(folder.clone());
                folder
            }
        };
        let target = rel.split('/').filter(|part| !part.is_empty()).fold(folder, |path, part| path.join(part));
        if let Some(dir) = target.parent() {
            std::fs::create_dir_all(dir)?;
        }
        std::fs::copy(&path, &target).map_err(|e| io::Error::new(e.kind(), format!("{rel} could not be copied to the computer first: {e}")))?;
        self.kept.push(rel.to_string());
        Ok(())
    }

    /// Writes the file at `rel`, keeping a copy of the one it replaces. A file that already
    /// holds exactly these bytes is left alone.
    pub fn write(&mut self, rel: &str, bytes: &[u8]) -> io::Result<()> {
        let path = stick::find(&self.root, rel);
        if std::fs::read(&path).is_ok_and(|old| old == bytes) {
            return Ok(());
        }
        self.keep(rel)?;
        if let Some(dir) = path.parent() {
            std::fs::create_dir_all(dir)?;
        }
        let mut next = path.clone().into_os_string();
        next.push(".new");
        let next = PathBuf::from(next);
        let written = (|| {
            let mut file = std::fs::File::create(&next)?;
            file.write_all(bytes)?;
            file.sync_all()
        })();
        if let Err(e) = written {
            let _ = std::fs::remove_file(&next);
            return Err(e);
        }
        if path.exists() {
            let _ = os::unprotect(&path);
        }
        std::fs::rename(&next, &path).inspect_err(|_| {
            let _ = std::fs::remove_file(&next);
        })
    }

    /// Deletes the file at `rel`, keeping a copy of it. Nothing happens if it is not there.
    pub fn remove(&mut self, rel: &str) -> io::Result<()> {
        let path = stick::find(&self.root, rel);
        if !path.is_file() {
            return Ok(());
        }
        self.keep(rel)?;
        let _ = os::unprotect(&path);
        std::fs::remove_file(path)
    }

    /// Deletes the folder at `rel` if it is empty.
    pub fn remove_empty_folder(&mut self, rel: &str) {
        let _ = std::fs::remove_dir(stick::find(&self.root, rel));
    }

    /// The folder the copies of this change went to, if anything was copied.
    pub fn backup(&self) -> Option<&Path> {
        self.backup.as_deref()
    }
}

/// `2026-12-09 16-05-09` from (year, month, day, hour, minute, second).
pub fn stamp(t: (u16, u16, u16, u16, u16, u16)) -> String {
    format!("{:04}-{:02}-{:02} {:02}-{:02}-{:02}", t.0, t.1, t.2, t.3, t.4, t.5)
}

/// A new folder in `dir` called `name`, or `name (2)` and so on if that is taken.
fn new_folder(dir: &Path, name: &str) -> io::Result<PathBuf> {
    std::fs::create_dir_all(dir)?;
    for n in 1..1000 {
        let folder = if n == 1 { dir.join(name) } else { dir.join(format!("{name} ({n})")) };
        match std::fs::create_dir(&folder) {
            Ok(()) => return Ok(folder),
            Err(e) if e.kind() == io::ErrorKind::AlreadyExists => continue,
            Err(e) => return Err(e),
        }
    }
    Err(io::Error::other("no free name for a backup folder"))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::testkit::{isolate, put, stick};

    #[test]
    fn replaced_and_deleted_files_are_copied_to_the_computer_first() {
        let data = isolate();
        let root = stick("changes");
        put(&root, "SEPLUGINS/PLUGINS.TXT", b"old list");
        let mut changes = Changes::new(&root, "install");
        changes.write("SEPLUGINS/PLUGINS.TXT", b"new list").unwrap();
        changes.write("SEPLUGINS/PLUGINS.TXT", b"newer list").unwrap();
        changes.write("SEPLUGINS/calibrate/calibrate.prx", b"plugin").unwrap();
        assert_eq!(std::fs::read(root.join("SEPLUGINS/PLUGINS.TXT")).unwrap(), b"newer list");
        assert_eq!(std::fs::read(root.join("SEPLUGINS/calibrate/calibrate.prx")).unwrap(), b"plugin");
        assert!(!root.join("SEPLUGINS/PLUGINS.TXT.new").exists());
        let backup = changes.backup().unwrap().to_path_buf();
        assert!(backup.starts_with(data.join("backups")));
        assert!(backup.file_name().unwrap().to_string_lossy().ends_with(" install"));
        // The list as it was before this change, not in between; a new file has nothing to keep.
        assert_eq!(std::fs::read(backup.join("SEPLUGINS/PLUGINS.TXT")).unwrap(), b"old list");
        assert!(!backup.join("SEPLUGINS/calibrate").exists());

        let mut again = Changes::new(&root, "remove");
        again.write("SEPLUGINS/calibrate/calibrate.prx", b"plugin").unwrap();
        assert!(again.backup().is_none(), "the same bytes are not written again");
        again.remove("SEPLUGINS/calibrate/calibrate.prx").unwrap();
        again.remove("SEPLUGINS/calibrate/not-there.txt").unwrap();
        again.remove_empty_folder("SEPLUGINS/calibrate");
        assert!(!root.join("SEPLUGINS/calibrate").exists());
        let second = again.backup().unwrap();
        assert_ne!(second, backup);
        assert_eq!(std::fs::read(second.join("SEPLUGINS/calibrate/calibrate.prx")).unwrap(), b"plugin");
        std::fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn backup_folders_are_named_by_the_time() {
        assert_eq!(stamp((2026, 12, 9, 7, 5, 3)), "2026-12-09 07-05-03");
        let dir = crate::testkit::scratch("changes-names");
        assert_eq!(new_folder(&dir, "a").unwrap(), dir.join("a"));
        assert_eq!(new_folder(&dir, "a").unwrap(), dir.join("a (2)"));
        let (year, month, day, hour, minute, second) = os::local_time();
        assert!(year >= 2024 && (1..=12).contains(&month) && (1..=31).contains(&day) && hour < 24 && minute < 60 && second < 61);
        std::fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn the_data_folder_is_where_the_system_keeps_settings() {
        let env = |pairs: &'static [(&'static str, &'static str)]| move |name: &str| pairs.iter().find(|(key, _)| *key == name).map(|(_, value)| value.into());
        let all = env(&[("APPDATA", "C:\\Users\\me\\AppData\\Roaming"), ("HOME", "/home/me"), ("XDG_CONFIG_HOME", "/home/me/.cfg")]);
        if cfg!(windows) {
            assert_eq!(base(all), Some(PathBuf::from("C:\\Users\\me\\AppData\\Roaming")));
        } else if cfg!(target_os = "macos") {
            assert_eq!(base(all), Some(PathBuf::from("/home/me/Library/Application Support")));
        } else {
            assert_eq!(base(all), Some(PathBuf::from("/home/me/.cfg")));
            assert_eq!(base(env(&[("HOME", "/home/me"), ("XDG_CONFIG_HOME", "relative")])), Some(PathBuf::from("/home/me/.config")));
        }
        assert_eq!(base(env(&[])), None);
    }
}

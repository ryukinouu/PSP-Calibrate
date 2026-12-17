//! The lists that tell a custom firmware which plugins to load, as far as this plugin's own
//! lines in them go. Other lines are never changed.
//!
//! ARK-4 has one list, `SEPLUGINS/PLUGINS.TXT`, with lines such as
//! `game, ms0:/SEPLUGINS/calibrate/calibrate.prx, on`: where the plugin runs, the plugin,
//! and a switch. (It also reads one in its save folder, `PSP/SAVEDATA/ARK_01234/PLUGINS.TXT`.)
//! PRO, ME and LME have one list for each place a plugin can run, `seplugins/game.txt`,
//! `vsh.txt` and `pops.txt`, with lines such as `ms0:/seplugins/calibrate/calibrate.prx 1`.
//!
//! A list is changed one line at a time; every other byte of it stays as it was (the same rules
//! as PSP-Manager's, so the two apps leave a list alike).
//!
//! Before version 0.3.0 this was PSP-Recalibrate, and its plugin `recalibrate/recalibrate.prx`.
//! Lines naming that file are this plugin's too: they are shown and switched as they are, and
//! an install points them at the plugin's new place (`adopt_earlier`).

use std::path::Path;

use serde::{Deserialize, Serialize};

use crate::changes::Changes;
use crate::stick;

/// The plugin's file name; a line naming a file of this name anywhere is this plugin's.
pub const PLUGIN_FILE: &str = "calibrate.prx";
/// Its folder inside the plugins folder.
pub const PLUGIN_FOLDER: &str = "calibrate";
/// The two as they were called before version 0.3.0.
pub const EARLIER_PLUGIN_FILE: &str = "recalibrate.prx";
pub const EARLIER_PLUGIN_FOLDER: &str = "recalibrate";

/// Which kind of list a custom firmware reads.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Style {
    Ark,
    Classic,
}

/// Where the plugin runs, as the user chooses it.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Place {
    /// Games and homebrew (the calibration app among them).
    Games,
    /// The home screen (XMB).
    Home,
}

impl Place {
    fn runlevel(self) -> &'static str {
        match self {
            Place::Games => "game",
            Place::Home => "vsh",
        }
    }

    fn classic_list(self) -> &'static str {
        match self {
            Place::Games => "game.txt",
            Place::Home => "vsh.txt",
        }
    }

    /// Whether a line for this runlevel loads the plugin here.
    fn covered_by(self, runlevel: &str) -> bool {
        let runlevel = runlevel.to_ascii_lowercase();
        match self {
            Place::Games => matches!(runlevel.as_str(), "game" | "always" | "all"),
            Place::Home => matches!(runlevel.as_str(), "vsh" | "xmb" | "always" | "all"),
        }
    }
}

/// What a runlevel means, in words. One that is not a known word (a game's ID) is shown as it is.
pub fn place_label(runlevel: &str) -> String {
    match runlevel.to_ascii_lowercase().as_str() {
        "always" | "all" => "Everywhere".into(),
        "game" => "Games and homebrew".into(),
        "umd" | "psp" | "umdemu" => "PSP games only".into(),
        "homebrew" | "hbl" => "Homebrew only".into(),
        "vsh" | "xmb" => "Home screen".into(),
        "pops" | "psx" | "ps1" => "PS1 games".into(),
        "launcher" => "Launcher".into(),
        _ => runlevel.to_string(),
    }
}

const CLASSIC_LISTS: [&str; 3] = ["vsh.txt", "game.txt", "pops.txt"];

/// The plugins folder as it is spelled on this stick (`SEPLUGINS` if there is none yet).
pub fn folder_name(root: &Path) -> String {
    std::fs::read_dir(root)
        .ok()
        .and_then(|entries| {
            entries.flatten().map(|e| e.file_name().to_string_lossy().into_owned()).find(|name| name.eq_ignore_ascii_case("SEPLUGINS"))
        })
        .unwrap_or_else(|| "SEPLUGINS".into())
}

#[derive(Debug, Clone, Copy, PartialEq)]
enum ListKind {
    Ark,
    /// A classic list, with the runlevel its name stands for.
    Classic(&'static str),
}

fn kind_of(list: &str) -> Option<ListKind> {
    let name = list.rsplit('/').next()?.to_ascii_lowercase();
    match name.as_str() {
        "plugins.txt" => Some(ListKind::Ark),
        "vsh.txt" => Some(ListKind::Classic("vsh")),
        "game.txt" => Some(ListKind::Classic("game")),
        "pops.txt" => Some(ListKind::Classic("pops")),
        _ => None,
    }
}

/// The plugin lists that exist on the stick, as paths inside it.
fn lists(root: &Path) -> Vec<String> {
    let folder = folder_name(root);
    let mut all = vec![stick::join(&[&folder, "PLUGINS.TXT"]), "PSP/SAVEDATA/ARK_01234/PLUGINS.TXT".to_string()];
    all.extend(CLASSIC_LISTS.iter().map(|name| stick::join(&[&folder, name])));
    all.into_iter()
        .filter_map(|rel| {
            let path = stick::find(root, &rel);
            if path.is_file() {
                stick::rel(root, &path)
            } else {
                None
            }
        })
        .collect()
}

/// Which kind of list this stick's firmware reads, as far as the stick shows it.
pub fn detect(root: &Path) -> Option<Style> {
    let found: Vec<ListKind> = lists(root).iter().filter_map(|l| kind_of(l)).collect();
    let game = stick::find(root, "PSP/GAME");
    if found.contains(&ListKind::Ark) {
        Some(Style::Ark)
    } else if found.iter().any(|k| matches!(k, ListKind::Classic(_))) {
        Some(Style::Classic)
    } else if stick::find(root, "PSP/SAVEDATA/ARK_01234").is_dir() || stick::find(&game, "ARK_Loader").is_dir() {
        Some(Style::Ark)
    } else if ["PROUPDATE", "FastRecovery", "CIPL_Flasher"].iter().any(|dir| stick::find(&game, dir).is_dir()) {
        Some(Style::Classic)
    } else {
        None
    }
}

// ---- text ------------------------------------------------------------------------------------

/// A list's bytes as text, one character per byte, so that a list in any encoding is written
/// back exactly as it was read.
fn as_text(bytes: &[u8]) -> String {
    bytes.iter().map(|&byte| byte as char).collect()
}

fn as_bytes(text: &str) -> Vec<u8> {
    text.chars().map(|c| c as u32 as u8).collect()
}

/// Text made by this app (a path, which may have letters beyond ASCII), as `as_text` would have
/// read its UTF-8 bytes.
fn as_read(text: &str) -> String {
    as_text(text.as_bytes())
}

/// One plugin line of a list.
#[derive(Debug, Clone, PartialEq)]
struct Line {
    index: usize,
    runlevel: String,
    path: String,
    enabled: bool,
}

fn is_on(word: &str) -> bool {
    matches!(word.trim().to_ascii_lowercase().as_str(), "on" | "1" | "true" | "enabled")
}

/// The plugin lines of a list. Empty lines, comments and lines that are not plugins are skipped.
fn parse(text: &str, kind: ListKind) -> Vec<Line> {
    let mut lines = Vec::new();
    for (index, raw) in text.split('\n').enumerate() {
        let line = raw.trim_matches(|c: char| c.is_whitespace() || "\u{ef}\u{bb}\u{bf}".contains(c));
        if line.is_empty() || line.starts_with('#') || line.starts_with(';') || line.starts_with("//") {
            continue;
        }
        match kind {
            ListKind::Ark => {
                let parts: Vec<&str> = line.splitn(3, ',').collect();
                if let [runlevel, path, switch] = parts[..] {
                    lines.push(Line { index, runlevel: runlevel.trim().into(), path: path.trim().into(), enabled: is_on(switch) });
                }
            }
            ListKind::Classic(runlevel) => {
                let (path, enabled) = match line.rsplit_once(char::is_whitespace) {
                    Some((path, flag)) if matches!(flag, "0" | "1") => (path.trim_end(), flag == "1"),
                    _ => (line, false),
                };
                if path.to_ascii_lowercase().ends_with(".prx") {
                    lines.push(Line { index, runlevel: runlevel.into(), path: path.into(), enabled });
                }
            }
        }
    }
    lines
}

/// `text` with one line's switch set, and nothing else changed.
fn with_switch(text: &str, kind: ListKind, index: usize, enabled: bool) -> String {
    let mut out: Vec<String> = Vec::new();
    for (i, raw) in text.split('\n').enumerate() {
        let (body, end) = match raw.strip_suffix('\r') {
            Some(body) => (body, "\r"),
            None => (raw, ""),
        };
        let changed = (i == index).then(|| match kind {
            ListKind::Ark => {
                let parts: Vec<&str> = body.splitn(3, ',').collect();
                let [runlevel, path, switch] = parts[..] else { return None };
                let lead: String = switch.chars().take_while(|c| c.is_whitespace()).collect();
                Some(format!("{runlevel},{path},{lead}{}{end}", if enabled { "on" } else { "off" }))
            }
            ListKind::Classic(_) => {
                let trimmed = body.trim_end();
                let path = match trimmed.rsplit_once(char::is_whitespace) {
                    Some((path, "0" | "1")) => path.trim_end(),
                    _ => trimmed,
                };
                Some(format!("{path} {}{end}", if enabled { "1" } else { "0" }))
            }
        });
        out.push(changed.flatten().unwrap_or_else(|| raw.to_string()));
    }
    out.join("\n")
}

/// `text` without the lines at `indexes`.
fn without_lines(text: &str, indexes: &[usize]) -> String {
    text.split('\n').enumerate().filter(|(i, _)| !indexes.contains(i)).map(|(_, line)| line).collect::<Vec<_>>().join("\n")
}

/// The file a list's path names.
fn file_name(path: &str) -> &str {
    path.rsplit(['/', '\\']).next().unwrap_or(path).trim()
}

/// Whether a list's path names this plugin: a file called calibrate.prx, or recalibrate.prx as
/// it was called before, in any capitals.
pub fn is_ours(path: &str) -> bool {
    file_name(path).eq_ignore_ascii_case(PLUGIN_FILE) || is_earlier(path)
}

/// Whether a list's path names the plugin as it was called before version 0.3.0.
pub fn is_earlier(path: &str) -> bool {
    file_name(path).eq_ignore_ascii_case(EARLIER_PLUGIN_FILE)
}

/// `text` with the plugin named at line `index` replaced by `path` (as `as_text` reads it), and
/// nothing else changed.
fn with_path(text: &str, kind: ListKind, index: usize, path: &str) -> String {
    let space_or_mark = |c: &char| c.is_whitespace() || "\u{ef}\u{bb}\u{bf}".contains(*c);
    let mut out: Vec<String> = Vec::new();
    for (i, raw) in text.split('\n').enumerate() {
        let (body, end) = match raw.strip_suffix('\r') {
            Some(body) => (body, "\r"),
            None => (raw, ""),
        };
        let changed = (i == index).then(|| match kind {
            ListKind::Ark => {
                let parts: Vec<&str> = body.splitn(3, ',').collect();
                let [runlevel, old, switch] = parts[..] else { return None };
                let lead = &old[..old.len() - old.trim_start().len()];
                let trail = &old[old.trim_end().len()..];
                Some(format!("{runlevel},{lead}{path}{trail},{switch}{end}"))
            }
            ListKind::Classic(_) => {
                let lead: String = body.chars().take_while(space_or_mark).collect();
                let flag = match body.trim_end().rsplit_once(char::is_whitespace) {
                    Some((_, flag @ ("0" | "1"))) => format!(" {flag}"),
                    _ => String::new(),
                };
                Some(format!("{lead}{path}{flag}{end}"))
            }
        });
        out.push(changed.flatten().unwrap_or_else(|| raw.to_string()));
    }
    out.join("\n")
}

/// Where a line that named the plugin at `old` names it now: the same folder with the new
/// names, so the device and the plugins folder stay as the line spelled them. A line that named
/// it somewhere else gets `standard`, where an install puts it.
fn moved(old: &str, standard: &str) -> String {
    let tail = format!("/{EARLIER_PLUGIN_FOLDER}/{EARLIER_PLUGIN_FILE}");
    let ends_so = old.len() >= tail.len()
        && old.is_char_boundary(old.len() - tail.len())
        && old[old.len() - tail.len()..].replace('\\', "/").eq_ignore_ascii_case(&tail);
    if ends_so {
        format!("{}/{PLUGIN_FOLDER}/{PLUGIN_FILE}", &old[..old.len() - tail.len()])
    } else {
        standard.to_string()
    }
}

/// `text` with every line that names the plugin as it was called before pointing at it as it
/// is called now: the runlevel and the switch stay. Where the list already has such a line
/// for the same place, the earlier line goes, and its switch is kept if it was on.
fn with_earlier_adopted(text: &str, kind: ListKind, standard: &str) -> String {
    let lines = parse(text, kind);
    let mut out = text.to_string();
    let mut gone = Vec::new();
    for line in lines.iter().filter(|line| is_earlier(&line.path)) {
        let twin = lines
            .iter()
            .find(|other| !is_earlier(&other.path) && is_ours(&other.path) && (kind != ListKind::Ark || other.runlevel.eq_ignore_ascii_case(&line.runlevel)));
        match twin {
            Some(twin) => {
                if line.enabled {
                    out = with_switch(&out, kind, twin.index, true);
                }
                gone.push(line.index);
            }
            None => out = with_path(&out, kind, line.index, &moved(&line.path, standard)),
        }
    }
    if gone.is_empty() {
        out
    } else {
        without_lines(&out, &gone)
    }
}

/// `text` with the plugin on for `runlevel`: its line for that runlevel switched on if there is
/// one, or a new line at the end.
fn with_plugin(text: &str, kind: ListKind, runlevel: &str, device_path: &str) -> String {
    let device_path = as_read(device_path);
    let existing: Vec<Line> = parse(text, kind)
        .into_iter()
        .filter(|line| is_ours(&line.path) && (kind != ListKind::Ark || line.runlevel.eq_ignore_ascii_case(runlevel)))
        .collect();
    if !existing.is_empty() {
        return existing.iter().fold(text.to_string(), |text, line| with_switch(&text, kind, line.index, true));
    }
    let newline = if text.contains("\r\n") || text.is_empty() { "\r\n" } else { "\n" };
    let mut out = text.to_string();
    if !out.is_empty() && !out.ends_with('\n') {
        out.push_str(newline);
    }
    match kind {
        ListKind::Ark => out.push_str(&format!("{runlevel}, {device_path}, on{newline}")),
        ListKind::Classic(_) => out.push_str(&format!("{device_path} 1{newline}")),
    }
    out
}

/// `ms0:` or `ef0:` (a PSP Go's own storage), whichever the list's lines already use.
fn device_of(text: &str, kind: ListKind) -> &'static str {
    let lines = parse(text, kind);
    let internal = lines.iter().filter(|line| line.path.to_ascii_lowercase().starts_with("ef0:")).count();
    if internal * 2 > lines.len() {
        "ef0:"
    } else {
        "ms0:"
    }
}

// ---- the stick's lists ------------------------------------------------------------------------

/// One of this plugin's lines, as the window shows it.
#[derive(Debug, Clone, Serialize, PartialEq)]
#[serde(rename_all = "camelCase")]
pub struct OurLine {
    /// The list the line is in (a path inside the stick) and the line's number in it (from 0).
    pub list: String,
    pub line: usize,
    /// The plugin as the list names it, such as `ms0:/SEPLUGINS/calibrate/calibrate.prx`.
    pub path: String,
    pub runlevel: String,
    /// The runlevel in words.
    pub place: String,
    pub enabled: bool,
}

fn read_list(changes: &Changes, rel: &str) -> String {
    changes.read(rel).map(|bytes| as_text(&bytes)).unwrap_or_default()
}

/// This plugin's lines in every list on the stick.
pub fn ours(root: &Path) -> Vec<OurLine> {
    let mut found = Vec::new();
    for list in lists(root) {
        let Some(kind) = kind_of(&list) else { continue };
        let Ok(bytes) = std::fs::read(stick::find(root, &list)) else { continue };
        for line in parse(&as_text(&bytes), kind).into_iter().filter(|line| is_ours(&line.path)) {
            found.push(OurLine { list: list.clone(), line: line.index, place: place_label(&line.runlevel), runlevel: line.runlevel, path: line.path, enabled: line.enabled });
        }
    }
    found
}

/// Whether the plugin runs at `place`, by these lines.
pub fn runs(lines: &[OurLine], place: Place) -> bool {
    lines.iter().any(|line| line.enabled && place.covered_by(&line.runlevel))
}

/// The list that gets a new line for `place`, as a path inside the stick.
fn list_for(root: &Path, style: Style, place: Place) -> String {
    let folder = folder_name(root);
    let name = match style {
        Style::Ark => "PLUGINS.TXT",
        Style::Classic => place.classic_list(),
    };
    let rel = stick::join(&[&folder, name]);
    stick::rel(root, &stick::find(root, &rel)).unwrap_or(rel)
}

/// Changes one list, if the change changes anything.
fn edit(changes: &mut Changes, list: &str, edit: impl FnOnce(&str, ListKind) -> String) -> std::io::Result<()> {
    let Some(kind) = kind_of(list) else { return Ok(()) };
    let text = read_list(changes, list);
    let new = edit(&text, kind);
    if new != text {
        changes.write(list, &as_bytes(&new))?;
    }
    Ok(())
}

/// Turns the plugin on or off at `place`. On: its line for there is switched on, or added to
/// the list `style` uses. Off: every line of it that loads it there is switched off.
pub fn set(changes: &mut Changes, style: Style, place: Place, on: bool) -> std::io::Result<()> {
    let root = changes.root().to_path_buf();
    if on {
        let list = list_for(&root, style, place);
        let plugin = stick::join(&[&folder_name(&root), in_use(&root).0, in_use(&root).1]);
        return edit(changes, &list, |text, kind| with_plugin(text, kind, place.runlevel(), &format!("{}/{plugin}", device_of(text, kind))));
    }
    for list in lists(&root) {
        edit(changes, &list, |text, kind| {
            parse(text, kind)
                .into_iter()
                .filter(|line| is_ours(&line.path) && line.enabled && place.covered_by(&line.runlevel))
                .fold(text.to_string(), |text, line| with_switch(&text, kind, line.index, false))
        })?;
    }
    Ok(())
}

/// Switches every line of this plugin off.
pub fn all_off(changes: &mut Changes) -> std::io::Result<()> {
    for list in lists(changes.root()) {
        edit(changes, &list, |text, kind| {
            parse(text, kind).into_iter().filter(|line| is_ours(&line.path) && line.enabled).fold(text.to_string(), |text, line| with_switch(&text, kind, line.index, false))
        })?;
    }
    Ok(())
}

/// Takes every line of this plugin out of every list.
pub fn remove_all(changes: &mut Changes) -> std::io::Result<()> {
    for list in lists(changes.root()) {
        edit(changes, &list, |text, kind| {
            let indexes: Vec<usize> = parse(text, kind).into_iter().filter(|line| is_ours(&line.path)).map(|line| line.index).collect();
            if indexes.is_empty() {
                text.to_string()
            } else {
                without_lines(text, &indexes)
            }
        })?;
    }
    Ok(())
}

/// Points every line that names the plugin as it was called before version 0.3.0 at the
/// plugin as an install puts it on the stick.
pub fn adopt_earlier(changes: &mut Changes) -> std::io::Result<()> {
    let root = changes.root().to_path_buf();
    let plugin = stick::join(&[&folder_name(&root), PLUGIN_FOLDER, PLUGIN_FILE]);
    for list in lists(&root) {
        edit(changes, &list, |text, kind| with_earlier_adopted(text, kind, &as_read(&format!("{}/{plugin}", device_of(text, kind)))))?;
    }
    Ok(())
}

/// A folder of the plugin's inside the plugins folder (`PLUGIN_FOLDER`, or the earlier one), as
/// a path inside the stick.
pub fn own_folder(root: &Path, name: &str) -> String {
    let rel = stick::join(&[&folder_name(root), name]);
    stick::rel(root, &stick::find(root, &rel)).unwrap_or(rel)
}

/// Whether the stick has the plugin under its earlier name and not under this one. It is then
/// used where it is (shown, switched, tuned) until an install moves it over.
pub fn earlier_in_use(root: &Path) -> bool {
    let has = |folder: &str, file: &str| stick::find(root, &stick::join(&[&folder_name(root), folder, file])).is_file();
    !has(PLUGIN_FOLDER, PLUGIN_FILE) && has(EARLIER_PLUGIN_FOLDER, EARLIER_PLUGIN_FILE)
}

/// The plugin's folder and file name as this stick has them.
fn in_use(root: &Path) -> (&'static str, &'static str) {
    if earlier_in_use(root) {
        (EARLIER_PLUGIN_FOLDER, EARLIER_PLUGIN_FILE)
    } else {
        (PLUGIN_FOLDER, PLUGIN_FILE)
    }
}

/// The plugin's file name as this stick has it.
pub fn plugin_file(root: &Path) -> &'static str {
    in_use(root).1
}

/// Where the plugin's own files are: its folder inside the plugins folder, as a path inside
/// the stick.
pub fn plugin_folder(root: &Path) -> String {
    own_folder(root, in_use(root).0)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::testkit::{isolate, put, stick};

    const ARK: &str = "# my plugins\r\numd, ms0:/SEPLUGINS/atpro.prx, on\r\n\r\nalways,ms0:/seplugins/psp-projector.prx,off\r\nnot a plugin line\r\n";

    fn changes(root: &Path) -> Changes {
        isolate();
        Changes::new(root, "test")
    }

    #[test]
    fn a_new_line_goes_at_the_end_and_others_stay_as_they_were() {
        let added = with_plugin(ARK, ListKind::Ark, "game", "ms0:/SEPLUGINS/calibrate/calibrate.prx");
        assert_eq!(added, format!("{ARK}game, ms0:/SEPLUGINS/calibrate/calibrate.prx, on\r\n"));
        // The line for the home screen is another line; the one for games is switched on again.
        let both = with_plugin(&added, ListKind::Ark, "vsh", "ms0:/SEPLUGINS/calibrate/calibrate.prx");
        assert!(both.ends_with("game, ms0:/SEPLUGINS/calibrate/calibrate.prx, on\r\nvsh, ms0:/SEPLUGINS/calibrate/calibrate.prx, on\r\n"));
        let off = with_switch(&both, ListKind::Ark, 5, false);
        assert_eq!(with_plugin(&off, ListKind::Ark, "GAME", "ms0:/x/CALIBRATE.PRX"), both);
        // A list without a line break at its end, an empty one, a classic one.
        assert_eq!(with_plugin("a, ms0:/x.prx, on", ListKind::Ark, "game", "ms0:/y/calibrate.prx"), "a, ms0:/x.prx, on\ngame, ms0:/y/calibrate.prx, on\n");
        assert_eq!(with_plugin("", ListKind::Classic("game"), "game", "ms0:/seplugins/calibrate/calibrate.prx"), "ms0:/seplugins/calibrate/calibrate.prx 1\r\n");
        assert_eq!(with_plugin("ms0:/seplugins/calibrate/calibrate.prx 0\n", ListKind::Classic("game"), "game", "ms0:/z"), "ms0:/seplugins/calibrate/calibrate.prx 1\n");
        assert!(is_ours("ms0:\\SEPLUGINS\\Calibrate.PRX") && is_ours("calibrate.prx") && !is_ours("ms0:/SEPLUGINS/calibrate/other.prx"));
        assert_eq!(device_of("game, ef0:/seplugins/a.prx, on\n", ListKind::Ark), "ef0:");
    }

    #[test]
    fn the_plugin_is_turned_on_off_and_taken_out_and_nothing_else_changes() {
        let root = stick("plugins-set");
        let list = put(&root, "SEPLUGINS/PLUGINS.TXT", ARK.as_bytes());
        assert_eq!(detect(&root), Some(Style::Ark));
        assert!(ours(&root).is_empty());

        let mut c = changes(&root);
        set(&mut c, Style::Ark, Place::Games, true).unwrap();
        set(&mut c, Style::Ark, Place::Home, true).unwrap();
        let lines = ours(&root);
        assert_eq!(lines.len(), 2);
        assert_eq!((lines[0].runlevel.as_str(), lines[0].place.as_str(), lines[0].enabled), ("game", "Games and homebrew", true));
        assert_eq!(lines[1].path, "ms0:/SEPLUGINS/calibrate/calibrate.prx");
        assert!(runs(&lines, Place::Games) && runs(&lines, Place::Home));

        set(&mut c, Style::Ark, Place::Home, false).unwrap();
        let lines = ours(&root);
        assert!(runs(&lines, Place::Games) && !runs(&lines, Place::Home));
        assert_eq!(lines.len(), 2, "switched off, not taken out");

        all_off(&mut c).unwrap();
        assert!(!runs(&ours(&root), Place::Games));
        set(&mut c, Style::Ark, Place::Games, true).unwrap();
        assert_eq!(ours(&root).len(), 2, "switched on again, not added again");

        remove_all(&mut c).unwrap();
        assert!(ours(&root).is_empty());
        assert_eq!(std::fs::read_to_string(&list).unwrap(), ARK, "the list is as it was");
        std::fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn a_line_for_everywhere_is_switched_off_for_either_place() {
        let root = stick("plugins-always");
        put(&root, "SEPLUGINS/PLUGINS.TXT", b"always, ms0:/SEPLUGINS/calibrate.prx, on\n");
        let mut c = changes(&root);
        assert!(runs(&ours(&root), Place::Home));
        set(&mut c, Style::Ark, Place::Home, false).unwrap();
        assert!(!runs(&ours(&root), Place::Games));
        std::fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn a_list_in_another_encoding_is_written_back_as_it_was() {
        let root = stick("plugins-bytes");
        let bytes = b"\x83v\x83\x89\x83O\r\ngame, ms0:/SEPLUGINS/calibrate/calibrate.prx, off\r\n".to_vec();
        let list = put(&root, "SEPLUGINS/PLUGINS.TXT", &bytes);
        set(&mut changes(&root), Style::Ark, Place::Games, true).unwrap();
        assert_eq!(std::fs::read(&list).unwrap(), [&bytes[..bytes.len() - 5], b"on\r\n"].concat());
        std::fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn classic_firmware_gets_its_own_lists_and_the_ark_save_list_is_read() {
        let root = stick("plugins-classic");
        std::fs::remove_dir(root.join("SEPLUGINS")).unwrap();
        std::fs::remove_dir(root.join("PSP/SAVEDATA/ARK_01234")).unwrap();
        put(&root, "seplugins/game.txt", b"ms0:/seplugins/cwcheat.prx 1\n");
        assert_eq!(detect(&root), Some(Style::Classic));
        let mut c = changes(&root);
        set(&mut c, Style::Classic, Place::Games, true).unwrap();
        set(&mut c, Style::Classic, Place::Home, true).unwrap();
        assert_eq!(std::fs::read_to_string(root.join("seplugins/game.txt")).unwrap(), "ms0:/seplugins/cwcheat.prx 1\nms0:/seplugins/calibrate/calibrate.prx 1\n");
        assert_eq!(std::fs::read_to_string(root.join("seplugins/vsh.txt")).unwrap(), "ms0:/seplugins/calibrate/calibrate.prx 1\r\n");
        assert_eq!(plugin_folder(&root), "seplugins/calibrate");
        let lines = ours(&root);
        assert_eq!(lines.iter().map(|l| l.place.as_str()).collect::<Vec<_>>(), ["Home screen", "Games and homebrew"]);
        std::fs::remove_dir_all(root).unwrap();

        let root = stick("plugins-ark-save");
        put(&root, "PSP/SAVEDATA/ARK_01234/PLUGINS.TXT", b"game, ms0:/SEPLUGINS/calibrate/calibrate.prx, 1\n");
        assert_eq!(ours(&root)[0].list, "PSP/SAVEDATA/ARK_01234/PLUGINS.TXT");
        all_off(&mut changes(&root)).unwrap();
        assert_eq!(std::fs::read_to_string(root.join("PSP/SAVEDATA/ARK_01234/PLUGINS.TXT")).unwrap(), "game, ms0:/SEPLUGINS/calibrate/calibrate.prx, off\n");
        std::fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn lines_from_before_the_new_name_are_this_plugins_and_are_pointed_at_it() {
        let old = "ms0:/SEPLUGINS/recalibrate/recalibrate.prx";
        let new = "ms0:/SEPLUGINS/calibrate/calibrate.prx";
        assert!(is_ours(old) && is_earlier(old) && is_ours(new) && !is_earlier(new));
        assert!(is_earlier("ms0:\\seplugins\\RECALIBRATE.PRX") && !is_earlier("ms0:/SEPLUGINS/recalibrate/other.prx"));

        // Each line keeps its place, its runlevel, its switch and its spacing; the others
        // and the line endings stay as they were.
        let list = format!("{ARK}game, {old}, off\r\nvsh,ef0:/seplugins/Recalibrate/RECALIBRATE.PRX ,on\r\n# end\r\n");
        let want = format!("{ARK}game, {new}, off\r\nvsh,ef0:/seplugins/calibrate/calibrate.prx ,on\r\n# end\r\n");
        assert_eq!(with_earlier_adopted(&list, ListKind::Ark, new), want);
        assert_eq!(with_earlier_adopted(&want, ListKind::Ark, new), want, "nothing left to do the second time");

        // A line that named the plugin somewhere else names it where an install puts it.
        assert_eq!(with_earlier_adopted("always, ms0:/SEPLUGINS/recalibrate.prx, on\n", ListKind::Ark, new), format!("always, {new}, on\n"));

        // With a line of the new name there already for the same place, the earlier one goes,
        // and what it had switched on stays on; a line for another place is kept.
        let both = format!("game, {new}, off\ngame, {old}, on\nvsh, {old}, off\n");
        assert_eq!(with_earlier_adopted(&both, ListKind::Ark, new), format!("game, {new}, on\nvsh, {new}, off\n"));

        // PRO and ME lists: a path and a flag.
        let classic = "ms0:/seplugins/cwcheat.prx 1\r\nms0:/seplugins/recalibrate/recalibrate.prx 1\r\n";
        assert_eq!(
            with_earlier_adopted(classic, ListKind::Classic("game"), "ms0:/seplugins/calibrate/calibrate.prx"),
            "ms0:/seplugins/cwcheat.prx 1\r\nms0:/seplugins/calibrate/calibrate.prx 1\r\n"
        );
        assert_eq!(with_earlier_adopted("ms0:/seplugins/recalibrate/recalibrate.prx 0", ListKind::Classic("vsh"), new), "ms0:/seplugins/calibrate/calibrate.prx 0");
    }

    #[test]
    fn a_stick_with_only_the_earlier_plugin_is_used_where_it_is() {
        let root = stick("plugins-earlier");
        assert!(!earlier_in_use(&root));
        assert_eq!((plugin_folder(&root).as_str(), plugin_file(&root)), ("SEPLUGINS/calibrate", "calibrate.prx"));
        put(&root, "SEPLUGINS/recalibrate/recalibrate.prx", b"\x7fELF 0.2.4");
        assert!(earlier_in_use(&root));
        assert_eq!((plugin_folder(&root).as_str(), plugin_file(&root)), ("SEPLUGINS/recalibrate", "recalibrate.prx"));
        // Switched on before it is updated, it gets a line that names the file that is there.
        let mut c = changes(&root);
        set(&mut c, Style::Ark, Place::Games, true).unwrap();
        assert_eq!(std::fs::read_to_string(root.join("SEPLUGINS/PLUGINS.TXT")).unwrap(), "game, ms0:/SEPLUGINS/recalibrate/recalibrate.prx, on\r\n");
        // With the plugin under its own name there too, that one is used.
        put(&root, "SEPLUGINS/calibrate/calibrate.prx", b"\x7fELF 0.3.0");
        assert!(!earlier_in_use(&root));
        adopt_earlier(&mut c).unwrap();
        assert_eq!(std::fs::read_to_string(root.join("SEPLUGINS/PLUGINS.TXT")).unwrap(), "game, ms0:/SEPLUGINS/calibrate/calibrate.prx, on\r\n");
        std::fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn places_are_named() {
        assert_eq!(place_label("game"), "Games and homebrew");
        assert_eq!(place_label("VSH"), "Home screen");
        assert_eq!(place_label("ULUS10041"), "ULUS10041");
        assert!(Place::Games.covered_by("ALWAYS") && !Place::Games.covered_by("vsh") && !Place::Home.covered_by("umd"));
    }
}

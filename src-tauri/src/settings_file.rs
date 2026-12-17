//! The settings file the plugin reads, `SEPLUGINS/calibrate/settings.txt`: what the
//! calibration app on the PSP measured, and how much correction to use. Read and written here
//! exactly as the plugin and the app read and write it (psp/common/cal_core.c), so a file this
//! app saves is one the plugin takes, and one the plugin would refuse is shown as damaged.
//!
//! ```text
//! format = 2
//! date = 2026-12-10 09:30
//! center_x = 132            the stick at rest (0 to 255)
//! center_y = 116
//! min_x = 6                 as far as it reached each way
//! max_x = 251
//! min_y = 2
//! max_y = 249
//! jitter = 2                how far it wiggles at rest
//! zone_right = 3            how far from the rest point it came back to when let go from
//! ...                       each side, percent of its travel that way (0 to 50); eight of them
//! stuck_down = 126 134 192 228   where it stays instead after a let-go from that side, if it
//!                                does: left, right, top, bottom
//! deadzone = 3              percent of the stick's travel beyond the rest area (0 to 50)
//! strength = 100            percent of the correction used (0 to 100)
//! reach = 95                full tilt at this percent of the measured range (50 to 100)
//! smoothing = 1             0 off, 1 light, 2 medium, 3 strong
//! release = on              read the stick as let go when it lands in a band after a let-go
//! recenter = on             L + R + Triangle for 2 seconds in a game measures the rest point again
//! ```
//!
//! Version 0.1.0 wrote `format = 1`: no jitter, rest areas or bands, `rest_spread` instead, and
//! `deadzone` the whole dead zone round the rest point. Such a file is read as 0.1.0 read it.
//!
//! Lines may be in any order; `#` and `;` start a comment; a key the plugin does not know (from a
//! later version) is passed over. Everything else that is not as above makes the whole file
//! wrong, and the plugin then leaves the stick as it is.

use serde::{Deserialize, Serialize};

/// The format this version writes; it reads this one and 1.
pub const FORMAT: i32 = 2;
/// The plugin reads at most this much; a larger file is not a settings file.
pub const MAX_SIZE: usize = 2048;

pub const CENTER_MIN: i32 = 32;
pub const CENTER_MAX: i32 = 223;
pub const SPAN_MIN: i32 = 24;
pub const DEADZONE_MAX: i32 = 50;
pub const REACH_MIN: i32 = 50;
pub const SMOOTHING_MAX: i32 = 3;
pub const ZONE_MAX: i32 = 50;
pub const JITTER_MAX: i32 = 40;
/// The dead zone of a format 1 file without one.
pub const DEFAULT_DEADZONE_V1: i32 = 10;

pub const DIRS: usize = 8;
/// The directions, as the keys name them, clockwise from the right (y grows downwards).
pub const DIR_KEYS: [&str; DIRS] = ["right", "down_right", "down", "down_left", "left", "up_left", "up", "up_right"];

/// Where the stick stays after it is let go from one side (0..255).
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Band {
    pub lo_x: i32,
    pub hi_x: i32,
    pub lo_y: i32,
    pub hi_y: i32,
}

impl Band {
    fn valid(&self, cx: i32, cy: i32) -> bool {
        self.lo_x >= 0
            && self.lo_y >= 0
            && self.hi_x <= 255
            && self.hi_y <= 255
            && self.lo_x <= self.hi_x
            && self.lo_y <= self.hi_y
            // A band round the rest point would hold the stick at rest: not one.
            && !((self.lo_x..=self.hi_x).contains(&cx) && (self.lo_y..=self.hi_y).contains(&cy))
    }
}

/// What was measured on the PSP, and the tuning.
#[derive(Debug, Clone, PartialEq, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Calibration {
    pub format: i32,
    pub date: String,
    pub center_x: i32,
    pub center_y: i32,
    pub min_x: i32,
    pub max_x: i32,
    pub min_y: i32,
    pub max_y: i32,
    /// Format 1 only.
    pub rest_spread: i32,
    /// Format 2: how far the stick wiggles at rest.
    pub jitter: i32,
    /// Format 2: the rest area each way, in `DIR_KEYS` order.
    pub zone: [i32; DIRS],
    /// Format 2: where it stays after a let-go from each side, if it does.
    pub stuck: [Option<Band>; DIRS],
    #[serde(flatten)]
    pub tuning: Tuning,
}

/// The part of the settings that is a choice rather than a measurement.
#[derive(Debug, Clone, Copy, PartialEq, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Tuning {
    /// Format 2: beyond the rest area; format 1: the whole dead zone.
    pub deadzone: i32,
    pub strength: i32,
    pub reach: i32,
    pub smoothing: i32,
    pub recenter: bool,
    /// Format 2 only: the let-go detection.
    #[serde(default = "on")]
    pub release: bool,
}

fn on() -> bool {
    true
}

impl Default for Tuning {
    fn default() -> Self {
        Tuning { deadzone: 3, strength: 100, reach: 95, smoothing: 1, recenter: true, release: true }
    }
}

impl Tuning {
    pub fn valid(&self) -> bool {
        (0..=DEADZONE_MAX).contains(&self.deadzone)
            && (0..=100).contains(&self.strength)
            && (REACH_MIN..=100).contains(&self.reach)
            && (0..=SMOOTHING_MAX).contains(&self.smoothing)
    }
}

impl Calibration {
    fn empty() -> Calibration {
        Calibration {
            format: FORMAT,
            date: String::new(),
            center_x: 0,
            center_y: 0,
            min_x: 0,
            max_x: 0,
            min_y: 0,
            max_y: 0,
            rest_spread: 0,
            jitter: 0,
            zone: [0; DIRS],
            stuck: [None; DIRS],
            tuning: Tuning::default(),
        }
    }

    /// Whether the plugin would use these values.
    pub fn valid(&self) -> bool {
        let centred = |c: i32| (CENTER_MIN..=CENTER_MAX).contains(&c);
        (self.format == 1 || self.format == 2)
            && centred(self.center_x)
            && centred(self.center_y)
            && self.min_x >= 0
            && self.min_y >= 0
            && self.max_x <= 255
            && self.max_y <= 255
            && self.center_x - self.min_x >= SPAN_MIN
            && self.max_x - self.center_x >= SPAN_MIN
            && self.center_y - self.min_y >= SPAN_MIN
            && self.max_y - self.center_y >= SPAN_MIN
            && (0..=255).contains(&self.rest_spread)
            && (0..=JITTER_MAX).contains(&self.jitter)
            && self.zone.iter().all(|z| (0..=ZONE_MAX).contains(z))
            && self.stuck.iter().flatten().all(|b| b.valid(self.center_x, self.center_y))
            && self.tuning.valid()
            && self.date.len() <= 16
            && self.date.chars().all(|c| c.is_ascii_digit() || "-: ".contains(c))
    }
}

/// Why a file is not one the plugin would use.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Fault {
    /// This line is wrong (counted from 1).
    Line(usize),
    /// A value the file must have is missing, or the values do not fit together.
    Values,
    /// Larger than the plugin reads.
    TooLarge,
}

const BLANK: [u8; 3] = *b" \t\r";

fn number(text: &[u8]) -> Option<i32> {
    if text.is_empty() || text.len() > 4 || !text.iter().all(u8::is_ascii_digit) {
        return None;
    }
    Some(text.iter().fold(0, |v, d| v * 10 + i32::from(d - b'0')))
}

fn switch(text: &[u8]) -> Option<bool> {
    let word = text.to_ascii_lowercase();
    match &word[..] {
        b"on" | b"1" | b"yes" | b"true" => Some(true),
        b"off" | b"0" | b"no" | b"false" => Some(false),
        _ => None,
    }
}

/// Four numbers with blanks between them.
fn band(text: &[u8]) -> Option<Band> {
    let words: Vec<&[u8]> = text.split(|b| BLANK.contains(b)).filter(|w| !w.is_empty()).collect();
    let [lo_x, hi_x, lo_y, hi_y] = words[..] else { return None };
    Some(Band { lo_x: number(lo_x)?, hi_x: number(hi_x)?, lo_y: number(lo_y)?, hi_y: number(hi_y)? })
}

/// `prefix` and a direction: Some(Some(index)), Some(None) for a direction from a later
/// version, None when the key is not one of these.
fn dir_key(key: &str, prefix: &str) -> Option<Option<usize>> {
    let rest = key.strip_prefix(prefix)?;
    Some(DIR_KEYS.iter().position(|d| *d == rest))
}

/// Reads the file as the plugin does.
pub fn parse(bytes: &[u8]) -> Result<Calibration, Fault> {
    if bytes.len() >= MAX_SIZE {
        return Err(Fault::TooLarge);
    }
    let text = bytes.strip_prefix(b"\xEF\xBB\xBF").unwrap_or(bytes);
    let mut c = Calibration::empty();
    let mut seen: Vec<&str> = Vec::new();
    // The last line has no line break after it, or is empty when the file ends with one.
    let lines: Vec<&[u8]> = if text.is_empty() { Vec::new() } else { text.strip_suffix(b"\n").unwrap_or(text).split(|&b| b == b'\n').collect() };
    for (index, line) in lines.iter().enumerate() {
        let wrong = Err(Fault::Line(index + 1));
        if line.contains(&0) {
            return wrong;
        }
        let line = trim_start(line);
        if line.is_empty() || line[0] == b'#' || line[0] == b';' {
            continue;
        }
        let key_end = line.iter().position(|b| BLANK.contains(b) || *b == b'=').unwrap_or(line.len());
        let (key, rest) = line.split_at(key_end);
        let rest = trim_start(rest);
        if key.is_empty() || rest.first() != Some(&b'=') {
            return wrong;
        }
        let value = trim_start(&rest[1..]);
        let value = &value[..value.iter().position(|&b| b == b'#').unwrap_or(value.len())];
        let value = trim_end(value);
        let key = String::from_utf8_lossy(key).to_ascii_lowercase();
        match dir_key(&key, "zone_") {
            Some(Some(d)) => {
                let Some(v) = number(value) else { return wrong };
                c.zone[d] = v;
                continue;
            }
            Some(None) => continue, // a direction from a later version
            None => {}
        }
        match dir_key(&key, "stuck_") {
            Some(Some(d)) => {
                let Some(b) = band(value) else { return wrong };
                c.stuck[d] = Some(b);
                continue;
            }
            Some(None) => continue,
            None => {}
        }
        let field = match key.as_str() {
            "date" => {
                if value.len() > 16 || !value.iter().all(|&b| b.is_ascii_digit() || b"-: ".contains(&b)) {
                    return wrong;
                }
                c.date = String::from_utf8_lossy(value).into_owned();
                seen.push("date");
                continue;
            }
            "recenter" | "release" => {
                let Some(on) = switch(value) else { return wrong };
                if key == "recenter" {
                    c.tuning.recenter = on;
                } else {
                    c.tuning.release = on;
                }
                continue;
            }
            "format" => &mut c.format,
            "center_x" => &mut c.center_x,
            "center_y" => &mut c.center_y,
            "min_x" => &mut c.min_x,
            "max_x" => &mut c.max_x,
            "min_y" => &mut c.min_y,
            "max_y" => &mut c.max_y,
            "rest_spread" => &mut c.rest_spread,
            "jitter" => &mut c.jitter,
            "deadzone" => &mut c.tuning.deadzone,
            "strength" => &mut c.tuning.strength,
            "reach" => &mut c.tuning.reach,
            "smoothing" => &mut c.tuning.smoothing,
            _ => continue, // a key from a later version
        };
        let Some(v) = number(value) else { return wrong };
        if key == "format" && v != 1 && v != 2 {
            return wrong;
        }
        *field = v;
        seen.push(match key.as_str() {
            "format" => "format",
            "center_x" => "center_x",
            "center_y" => "center_y",
            "min_x" => "min_x",
            "max_x" => "max_x",
            "min_y" => "min_y",
            "max_y" => "max_y",
            "deadzone" => "deadzone",
            _ => "other",
        });
    }
    if c.format == 1 {
        // As version 0.1.0 read it: it knew none of the later keys.
        if !seen.contains(&"deadzone") {
            c.tuning.deadzone = DEFAULT_DEADZONE_V1;
        }
        c.jitter = 0;
        c.tuning.release = true;
        c.zone = [0; DIRS];
        c.stuck = [None; DIRS];
    }
    let required = ["format", "center_x", "center_y", "min_x", "max_x", "min_y", "max_y"];
    if !required.iter().all(|key| seen.contains(key)) || !c.valid() {
        return Err(Fault::Values);
    }
    Ok(c)
}

fn trim_start(text: &[u8]) -> &[u8] {
    let start = text.iter().position(|b| !BLANK.contains(b)).unwrap_or(text.len());
    &text[start..]
}

fn trim_end(text: &[u8]) -> &[u8] {
    let end = text.iter().rposition(|b| !BLANK.contains(b)).map_or(0, |i| i + 1);
    &text[..end]
}

/// The file as the calibration app writes it, in the calibration's format.
pub fn format(c: &Calibration) -> String {
    let t = &c.tuning;
    let v1 = c.format == 1;
    let mut out = String::new();
    out.push_str("# PSP-Calibrate settings. The plugin reads them when a game starts; if this file is\n");
    out.push_str("# missing or a value in it is wrong, the stick is left exactly as it is.\n");
    out.push_str(&format!("format = {}\n", c.format));
    if !c.date.is_empty() {
        out.push_str(&format!("date = {}\n", c.date));
    }
    if v1 {
        out.push_str("\n# The stick at rest and as far as it reached, as measured on this PSP (0 to 255).\n");
    } else {
        out.push_str("\n# The stick at rest and as far as it reached, as measured on this PSP (0 to 255), and how\n");
        out.push_str("# far it wiggles at rest.\n");
    }
    for (key, value) in [
        ("center_x", c.center_x),
        ("center_y", c.center_y),
        ("min_x", c.min_x),
        ("max_x", c.max_x),
        ("min_y", c.min_y),
        ("max_y", c.max_y),
    ] {
        out.push_str(&format!("{key} = {value}\n"));
    }
    if v1 {
        out.push_str(&format!("rest_spread = {}\n", c.rest_spread));
        out.push_str("\n# Dead zone around the rest point, in percent of the stick's travel (0 to 50).\n");
    } else {
        out.push_str(&format!("jitter = {}\n", c.jitter));
        out.push_str("\n# How far from the rest point the stick came back to when let go from each side, in\n");
        out.push_str("# percent of its travel that way (0 to 50).\n");
        for (key, zone) in DIR_KEYS.iter().zip(c.zone) {
            out.push_str(&format!("zone_{key} = {zone}\n"));
        }
        out.push_str("\n# Where it stays instead after being let go from a side, if it does: left, right, top and\n");
        out.push_str("# bottom (0 to 255).\n");
        for (key, b) in DIR_KEYS.iter().zip(c.stuck) {
            if let Some(b) = b {
                out.push_str(&format!("stuck_{key} = {} {} {} {}\n", b.lo_x, b.hi_x, b.lo_y, b.hi_y));
            }
        }
        out.push_str("\n# Dead zone beyond the rest area, in percent of the stick's travel (0 to 50).\n");
    }
    out.push_str(&format!("deadzone = {}\n", t.deadzone));
    out.push_str("# How much of the correction is used, in percent (0 leaves the stick as it is).\n");
    out.push_str(&format!("strength = {}\n", t.strength));
    out.push_str("# The stick is at full tilt at this percent of the measured range (50 to 100).\n");
    out.push_str(&format!("reach = {}\n", t.reach));
    out.push_str("# Smoothing against jitter: 0 off, 1 light, 2 medium, 3 strong.\n");
    out.push_str(&format!("smoothing = {}\n", t.smoothing));
    if !v1 {
        out.push_str("# Read the stick as let go when it lands in a band above after being let go: on or off.\n");
        out.push_str(if t.release { "release = on\n" } else { "release = off\n" });
    }
    out.push_str("# Re-centre in a game: hold L + R + Triangle for 2 seconds with the stick let go.\n");
    out.push_str(if t.recenter { "recenter = on\n" } else { "recenter = off\n" });
    out
}

/// The settings on a stick, as the window shows them.
#[derive(Debug, Clone, Serialize, PartialEq)]
#[serde(rename_all = "camelCase", tag = "state")]
pub enum View {
    Ok { calibration: Box<Calibration> },
    Missing,
    /// `line` is 0 when no one line is at fault.
    Bad { line: usize, reason: String },
}

impl View {
    pub fn of(bytes: Option<&[u8]>) -> View {
        match bytes.map(parse) {
            None => View::Missing,
            Some(Ok(calibration)) => View::Ok { calibration: Box::new(calibration) },
            Some(Err(Fault::Line(line))) => View::Bad { line, reason: format!("Line {line} is not as the plugin reads it.") },
            Some(Err(Fault::Values)) => View::Bad { line: 0, reason: "A measurement is missing, or the values do not fit together.".into() },
            Some(Err(Fault::TooLarge)) => View::Bad { line: 0, reason: "The file is larger than a settings file can be.".into() },
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::testkit::{GOLDEN_SETTINGS, GOLDEN_SETTINGS_V1};

    /// golden-settings.txt, as psp/tests/test_core.c builds it.
    fn golden() -> Calibration {
        let mut stuck = [None; DIRS];
        stuck[2] = Some(Band { lo_x: 126, hi_x: 134, lo_y: 192, hi_y: 228 });
        Calibration {
            format: 2,
            date: "2026-12-10 09:30".into(),
            center_x: 132,
            center_y: 116,
            min_x: 6,
            max_x: 251,
            min_y: 2,
            max_y: 249,
            rest_spread: 0,
            jitter: 2,
            zone: [3, 3, 4, 3, 3, 2, 3, 2],
            stuck,
            tuning: Tuning { deadzone: 3, strength: 100, reach: 95, smoothing: 1, recenter: true, release: true },
        }
    }

    /// golden-settings-v1.txt: as version 0.1.0 wrote it.
    fn golden_v1() -> Calibration {
        Calibration {
            format: 1,
            date: "2026-12-09 14:03".into(),
            center_x: 131,
            center_y: 120,
            min_x: 6,
            max_x: 251,
            min_y: 2,
            max_y: 249,
            rest_spread: 3,
            jitter: 0,
            zone: [0; DIRS],
            stuck: [None; DIRS],
            tuning: Tuning { deadzone: 9, strength: 100, reach: 95, smoothing: 1, recenter: true, release: true },
        }
    }

    #[test]
    fn writes_what_the_calibration_app_writes() {
        assert_eq!(format(&golden()), GOLDEN_SETTINGS);
        assert_eq!(parse(GOLDEN_SETTINGS.as_bytes()), Ok(golden()));
        let mut plain = golden();
        plain.date.clear();
        plain.tuning.recenter = false;
        plain.tuning.release = false;
        plain.stuck = [None; DIRS];
        let text = format(&plain);
        assert!(!text.contains("date") && !text.contains("stuck_") && text.ends_with("release = off\n# Re-centre in a game: hold L + R + Triangle for 2 seconds with the stick let go.\nrecenter = off\n"));
        assert_eq!(parse(text.as_bytes()), Ok(plain));
    }

    #[test]
    fn reads_and_writes_version_0_1_0s_file_as_it_did() {
        assert_eq!(parse(GOLDEN_SETTINGS_V1.as_bytes()), Ok(golden_v1()));
        assert_eq!(format(&golden_v1()), GOLDEN_SETTINGS_V1);
        // Keys of format 2 in a format 1 file mean nothing, as they did to 0.1.0.
        let text = GOLDEN_SETTINGS_V1.replace("deadzone = 9\n", "zone_down = 30\nstuck_down = 126 134 192 228\njitter = 5\nrelease = off\n");
        let c = parse(text.as_bytes()).unwrap();
        assert_eq!((c.zone, c.stuck, c.jitter, c.tuning.release), ([0; DIRS], [None; DIRS], 0, true));
        assert_eq!(c.tuning.deadzone, DEFAULT_DEADZONE_V1);
    }

    #[test]
    fn a_file_from_before_the_new_name_reads_the_same() {
        // Its first line, a comment, names the app as it was called then.
        for golden in [GOLDEN_SETTINGS, GOLDEN_SETTINGS_V1] {
            let then = golden.replace("# PSP-Calibrate settings.", "# PSP-Recalibrate settings.");
            assert_ne!(then, golden);
            assert_eq!(parse(then.as_bytes()), parse(golden.as_bytes()));
            assert_eq!(format(&parse(then.as_bytes()).unwrap()), golden, "written again, it has the name of now");
        }
    }

    #[test]
    fn reads_a_file_written_by_hand() {
        let text = "\u{feff}# mine\r\n  CENTER_X=140 # moved\r\ncenter_y = 120\r\nmin_x = 10\r\nmax_x = 250\r\nmin_y = 5\r\n\
                    max_y = 245\r\nformat = 2\r\nlater_key = whatever it is\r\nrecenter = No\r\nZone_Up = 7\r\n\
                    zone_somewhere_new = 4\r\nstuck_down = 126\t134  192 228 # it stays here\r\nstuck_sideways = x\r\n; done";
        let c = parse(text.as_bytes()).unwrap();
        assert_eq!((c.center_x, c.center_y, c.min_x, c.max_y), (140, 120, 10, 245));
        assert_eq!(c.tuning, Tuning { recenter: false, ..Tuning::default() });
        assert_eq!((c.rest_spread, c.jitter, c.zone[6], c.zone[2]), (0, 0, 7, 0));
        assert_eq!(c.stuck[2], Some(Band { lo_x: 126, hi_x: 134, lo_y: 192, hi_y: 228 }));
    }

    #[test]
    fn a_file_the_plugin_would_refuse_is_refused() {
        let good = GOLDEN_SETTINGS;
        let cases: [(String, Fault); 24] = [
            (good.replace("format = 2", "format = 3"), Fault::Line(3)),
            (good.replace("center_x = 132", "center_x = -132"), Fault::Line(8)),
            (good.replace("center_x = 132", "center_x = 13a"), Fault::Line(8)),
            (good.replace("center_x = 132", "center_x = 00132"), Fault::Line(8)),
            (good.replace("center_x = 132", "center_x ="), Fault::Line(8)),
            (good.replace("center_x = 132", "center_x 132"), Fault::Line(8)),
            (good.replace("zone_up = 3", "zone_up = some"), Fault::Line(24)),
            (good.replace("stuck_down = 126 134 192 228", "stuck_down = 126 134 192"), Fault::Line(29)),
            (good.replace("stuck_down = 126 134 192 228", "stuck_down = 126 134 192 228 240"), Fault::Line(29)),
            (good.replace("stuck_down = 126 134 192 228", "stuck_down = low high"), Fault::Line(29)),
            (good.replace("release = on", "release = sometimes"), Fault::Line(40)),
            (good.replace("recenter = on", "recenter = maybe"), Fault::Line(42)),
            (good.replace("date = 2026-12-10 09:30", "date = 10 December"), Fault::Line(4)),
            (good.replace("date = 2026-12-10 09:30", "date = 2026-12-10 09:30:59:99"), Fault::Line(4)),
            (good.replace("center_x = 132", "center_x = 30"), Fault::Values),
            (good.replace("max_x = 251", "max_x = 256"), Fault::Values),
            (good.replace("min_y = 2", "min_y = 100"), Fault::Values),
            (good.replace("deadzone = 3", "deadzone = 51"), Fault::Values),
            (good.replace("reach = 95", "reach = 49"), Fault::Values),
            (good.replace("smoothing = 1", "smoothing = 4"), Fault::Values),
            (good.replace("zone_left = 3", "zone_left = 51"), Fault::Values),
            (good.replace("jitter = 2", "jitter = 41"), Fault::Values),
            (good.replace("stuck_down = 126 134 192 228", "stuck_down = 100 140 100 200"), Fault::Values),
            (good.replace("min_x = 6\n", ""), Fault::Values),
        ];
        for (text, fault) in cases {
            assert_eq!(parse(text.as_bytes()), Err(fault), "{text}");
        }
        assert_eq!(parse(good.replace("stuck_down = 126 134 192 228", "stuck_down = 126 134 228 192").as_bytes()), Err(Fault::Values));
        assert_eq!(parse(b""), Err(Fault::Values));
        assert_eq!(parse(b"format = 1\0\n"), Err(Fault::Line(1)));
        assert_eq!(parse(&[b'#'; MAX_SIZE]), Err(Fault::TooLarge));
        assert_eq!(View::of(None), View::Missing);
        assert!(matches!(View::of(Some(b"x")), View::Bad { line: 1, .. }));
        assert!(matches!(View::of(Some(GOLDEN_SETTINGS.as_bytes())), View::Ok { .. }));
        assert!(matches!(View::of(Some(GOLDEN_SETTINGS_V1.as_bytes())), View::Ok { .. }));
    }

    #[test]
    fn the_largest_file_is_one_the_plugin_reads() {
        let mut c = golden();
        c.zone = [50; DIRS];
        c.stuck = [Some(Band { lo_x: 250, hi_x: 255, lo_y: 192, hi_y: 228 }); DIRS];
        let text = format(&c);
        assert!(text.len() < MAX_SIZE, "{} bytes", text.len());
        assert_eq!(parse(text.as_bytes()), Ok(c));
    }

    #[test]
    fn tuning_has_limits() {
        assert!(Tuning::default().valid());
        for bad in [
            Tuning { deadzone: 51, ..Tuning::default() },
            Tuning { deadzone: -1, ..Tuning::default() },
            Tuning { strength: 101, ..Tuning::default() },
            Tuning { reach: 49, ..Tuning::default() },
            Tuning { smoothing: 4, ..Tuning::default() },
        ] {
            assert!(!bad.valid(), "{bad:?}");
        }
    }
}

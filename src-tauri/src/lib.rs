//! PSP-Calibrate on the computer: puts the stick-drift plugin and its calibration app on a
//! PSP's memory stick, switches the plugin on, and shows and changes the calibration. See
//! README.md at the repository root for how the parts fit together.

pub mod changes;
pub mod cli;
mod commands;
pub mod core;
pub mod earlier;
pub mod mounts;
pub mod payload;
pub mod plugins;
pub mod settings_file;
pub mod stick;
#[cfg(unix)]
pub mod unix;
#[cfg(windows)]
pub mod win;

/// The calls that differ between Windows (win.rs) and Linux and macOS (unix.rs), under one
/// name: `os::reveal`, `os::unprotect`, `os::local_time`, `os::FILE_MANAGER` and the like.
pub mod os {
    #[cfg(unix)]
    pub use crate::unix::*;
    #[cfg(windows)]
    pub use crate::win::*;
}

#[cfg(test)]
mod testkit;

use std::time::Duration;

use tauri::{AppHandle, Emitter, Manager, PhysicalPosition};

use crate::core::Core;
use crate::payload::Payload;

// The theme's `--ink-0`, `--text-2` and `--ink-4` (src/theme.css), as `0xRRGGBB`: the window's
// title bar, its title and its border (on Windows; elsewhere the desktop draws the frame).
#[cfg_attr(not(windows), allow(dead_code))]
const CAPTION: u32 = 0x07080c;
#[cfg_attr(not(windows), allow(dead_code))]
const TEXT: u32 = 0xadb3c4;
#[cfg_attr(not(windows), allow(dead_code))]
const BORDER: u32 = 0x1e2330;

/// Tells the window when a memory stick appears or goes away.
fn watch_sticks(app: AppHandle, core: Core) {
    std::thread::spawn(move || {
        let roots = |core: &Core| core.sticks().into_iter().map(|stick| stick.root).collect::<Vec<_>>();
        let mut known = roots(&core);
        loop {
            std::thread::sleep(Duration::from_secs(2));
            let now = roots(&core);
            if now != known {
                known = now;
                let _ = app.emit("sticks", core.sticks());
            }
        }
    });
}

fn show_window(app: &AppHandle) {
    if let Some(window) = app.get_webview_window("main") {
        let _ = window.unminimize();
        let _ = window.show();
        let _ = window.set_focus();
    }
}

pub fn run() {
    os::prepare_web_view();
    earlier::settle();
    let args = cli::parse(std::env::args().skip(1));
    let offscreen = args.offscreen;
    let mut builder = tauri::Builder::default();
    if args.stick.is_none() {
        // One copy of the app: starting it again brings its window forward. A copy started on
        // a stand-in folder (a test) keeps to itself.
        builder = builder.plugin(tauri_plugin_single_instance::init(|app, _args, _cwd| show_window(app)));
    }
    builder
        .plugin(tauri_plugin_dialog::init())
        .setup(move |app| {
            let core = Core::new(args, Payload::built_in());
            app.manage(core.clone());
            if let Some(window) = app.get_webview_window("main") {
                #[cfg(windows)]
                if let Ok(hwnd) = window.hwnd() {
                    win::tint_frame(hwnd.0 as isize, CAPTION, TEXT, BORDER);
                }
                // Off the screen for automated runs where the system lets a window place itself
                // (Windows, macOS, X11); a Wayland desktop places windows itself.
                if offscreen {
                    let _ = window.set_position(PhysicalPosition::new(-30000, -30000));
                    let _ = window.show();
                } else {
                    show_window(app.handle());
                }
            }
            watch_sticks(app.handle().clone(), core);
            Ok(())
        })
        .invoke_handler(tauri::generate_handler![
            commands::get_state,
            commands::status,
            commands::install,
            commands::set_place,
            commands::turn_off,
            commands::remove,
            commands::save_tuning,
            commands::open_folder,
            commands::show_backups,
        ])
        .run(tauri::generate_context!())
        .expect("PSP-Calibrate could not start");
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A colour of the theme, `--name: #rrggbb;`, as a number.
    fn theme(name: &str) -> u32 {
        let css = include_str!("../../src/theme.css");
        let start = css.find(&format!("{name}: #")).unwrap_or_else(|| panic!("{name} is not in theme.css"));
        u32::from_str_radix(&css[start + name.len() + 3..][..6], 16).unwrap()
    }

    #[test]
    fn the_frame_has_the_themes_colours() {
        assert_eq!(theme("--ink-0"), CAPTION);
        assert_eq!(theme("--text-2"), TEXT);
        assert_eq!(theme("--ink-4"), BORDER);
        let conf: serde_json::Value = serde_json::from_str(include_str!("../tauri.conf.json")).unwrap();
        assert_eq!(conf["app"]["windows"][0]["backgroundColor"], format!("#{CAPTION:06x}"));
    }

    #[test]
    fn the_versions_agree() {
        let conf: serde_json::Value = serde_json::from_str(include_str!("../tauri.conf.json")).unwrap();
        let package: serde_json::Value = serde_json::from_str(include_str!("../../package.json")).unwrap();
        assert_eq!(conf["version"], env!("CARGO_PKG_VERSION"));
        assert_eq!(package["version"], env!("CARGO_PKG_VERSION"));
    }
}

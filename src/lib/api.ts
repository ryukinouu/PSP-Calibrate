// Typed wrappers for the Rust core's commands (src-tauri/src/commands.rs) and events.

import { invoke } from '@tauri-apps/api/core'
import { listen } from '@tauri-apps/api/event'
import type { AppState, Place, Status, Stick, Style, Tuning } from './types.ts'

export const getState = () => invoke<AppState>('get_state')
/** How PSP-Calibrate is set up on a stick. */
export const status = (root: string) => invoke<Status>('status', { root })

/** Puts the plugin and the calibration app on the stick and switches the plugin on for games
 *  (and the home screen if `home`). `style`: the kind of plugin list, if the stick does not show. */
export const install = (root: string, home: boolean, style: Style | null) => invoke<Status>('install', { root, home, style })
export const setPlace = (root: string, place: Place, on: boolean, style: Style | null) =>
  invoke<Status>('set_place', { root, place, on, style })
export const turnOff = (root: string) => invoke<Status>('turn_off', { root })
export const remove = (root: string) => invoke<Status>('remove', { root })
export const saveTuning = (root: string, tuning: Tuning) => invoke<Status>('save_tuning', { root, tuning })

/** Asks for a folder to use as a memory stick; null if the user closed the dialog. */
export const openFolder = () => invoke<Stick | null>('open_folder')
export const showBackups = () => invoke<void>('show_backups')

export const onSticks = (fn: (sticks: Stick[]) => void) => listen<Stick[]>('sticks', (e) => fn(e.payload))

// What the Rust core sends (src-tauri/src: core.rs, settings_file.rs, plugins.rs, stick.rs).

export interface Stick {
  root: string
  name: string
  place: string
  folder: boolean
}

export interface AppState {
  version: string
  system: string
  fileManager: string
  sticks: Stick[]
  canInstall: boolean
  backups: string
}

/** A file of PSP-Calibrate's on the stick, compared with the one this program has. */
export type FileState = 'missing' | 'current' | 'different'
/** The kind of plugin list: ARK-4's PLUGINS.TXT, or PRO and ME's game.txt and vsh.txt. */
export type Style = 'ark' | 'classic'
export type Place = 'games' | 'home'

export interface OurLine {
  list: string
  line: number
  path: string
  runlevel: string
  place: string
  enabled: boolean
}

export interface Tuning {
  /** Format 2: the dead zone beyond the rest area; format 1: the whole dead zone. */
  deadzone: number
  strength: number
  reach: number
  smoothing: number
  recenter: boolean
  /** Format 2: read the stick as let go where it stays after a let-go. */
  release: boolean
}

/** Where the stick stays after a let-go from one side (0 to 255). */
export interface Band {
  loX: number
  hiX: number
  loY: number
  hiY: number
}

/** The eight directions, in the order of `zone` and `stuck`, clockwise from the right. */
export const DIRECTIONS = ['right', 'down-right', 'down', 'down-left', 'left', 'up-left', 'up', 'up-right'] as const

export interface Calibration extends Tuning {
  /** 1: measured by version 0.1.0; 2: with the let-go step. */
  format: number
  date: string
  centerX: number
  centerY: number
  minX: number
  maxX: number
  minY: number
  maxY: number
  restSpread: number
  /** Format 2: how far the stick wiggles at rest, in steps. */
  jitter: number
  /** Format 2: the rest area each way, percent of the travel that way. */
  zone: number[]
  stuck: (Band | null)[]
}

export type SettingsView =
  | { state: 'ok'; calibration: Calibration }
  | { state: 'missing' }
  | { state: 'bad'; line: number; reason: string }

export interface Status {
  plugin: FileState
  app: FileState
  style: Style
  styleUnsure: boolean
  lines: OurLine[]
  games: boolean
  home: boolean
  settings: SettingsView
  paths: { plugin: string; settings: string; app: string; list: string }
  /** The stick has files or lines from before version 0.3.0, when this was PSP-Recalibrate. */
  earlier: boolean
}

export type Page = 'overview' | 'stick' | 'help'

// What the window knows and what it can do: the memory sticks, the one being shown and how
// PSP-Calibrate is set up on it. The pages read `app` and call these.

import * as api from './api.ts'
import type { Page, Place, Status, Stick, Style, Tuning } from './types.ts'
import { confirm, errorText, toast } from './ui.svelte.ts'

export const app = $state({
  version: '',
  /** What the system's file manager is called (see format.ts: showIn). */
  fileManager: '',
  /** Whether this program has the PSP's files to install. */
  canInstall: true,
  /** Where copies of changed files are kept. */
  backups: '',
  /** False until the core has answered for the first time. */
  ready: false,
  sticks: [] as Stick[],
  stick: null as Stick | null,
  /** How things are on the stick being shown (null while it is read for the first time). */
  status: null as Status | null,
  /** A change is being made. */
  busy: false,
  page: 'overview' as Page,
  /** The kind of plugin list chosen, for a stick that does not show which it uses. */
  style: 'ark' as Style,
})

const failed = (e: unknown) => toast(errorText(e), 'error')

export function go(page: Page) {
  app.page = page
}

// ---- sticks -----------------------------------------------------------------------------------

function setSticks(sticks: Stick[]) {
  app.sticks = sticks
  const current = app.stick && sticks.find((s) => s.root === app.stick!.root)
  if (current) return
  app.stick = null
  app.status = null
  if (sticks.length > 0) void select(sticks[0].root)
}

export async function select(root: string) {
  const stick = app.sticks.find((s) => s.root === root)
  if (!stick) return
  app.stick = stick
  app.status = null
  await refresh()
}

/** Reads the stick again: the PSP may have changed it (a calibration) since. */
export async function refresh() {
  const stick = app.stick
  if (!stick || app.busy) return
  try {
    const status = await api.status(stick.root)
    if (app.stick?.root === stick.root) app.status = status
  } catch (e) {
    // The PSP left USB mode while it was read: the stick list says so in a moment.
    if (app.stick?.root === stick.root) failed(e)
  }
}

export async function start() {
  try {
    const state = await api.getState()
    app.version = state.version
    app.fileManager = state.fileManager
    app.canInstall = state.canInstall
    app.backups = state.backups
    setSticks(state.sticks)
  } catch (e) {
    failed(e)
  }
  app.ready = true
  await api.onSticks(setSticks)
  // Back from the PSP (after calibrating on it), the window shows what is there now.
  window.addEventListener('focus', () => void refresh())
}

export async function useFolder() {
  try {
    const stick = await api.openFolder()
    if (!stick) return
    if (!app.sticks.some((s) => s.root === stick.root)) app.sticks = [...app.sticks, stick]
    await select(stick.root)
  } catch (e) {
    failed(e)
  }
}

// ---- changes ----------------------------------------------------------------------------------

/** Runs one change on the stick being shown, and shows the stick as it is after it. */
async function change(work: (root: string) => Promise<Status>, done: string): Promise<boolean> {
  const stick = app.stick
  if (!stick || app.busy) return false
  app.busy = true
  try {
    app.status = await work(stick.root)
    toast(done)
    return true
  } catch (e) {
    failed(e)
    await refresh()
    return false
  } finally {
    app.busy = false
  }
}

const chosenStyle = () => (app.status?.styleUnsure ? app.style : null)

export const install = (home: boolean) =>
  change(
    (root) => api.install(root, home, chosenStyle()),
    'Installed. Start PSP-Calibrate on the PSP to calibrate the stick.',
  )

export const setPlace = (place: Place, on: boolean) =>
  change(
    (root) => api.setPlace(root, place, on, chosenStyle()),
    place === 'games'
      ? on
        ? 'Switched on for games. It starts with the next game.'
        : 'Switched off for games.'
      : on
        ? 'Switched on for the home screen. It starts the next time the home screen does.'
        : 'Switched off for the home screen.',
  )

export async function turnOff() {
  const ok = await confirm({
    title: 'Switch the plugin off?',
    body: 'Games get the stick as it is again. The plugin, the calibration app and the calibration stay on the PSP, so switching it back on is one click.',
    confirm: 'Switch off',
  })
  if (ok) await change(api.turnOff, 'Switched off. Games get the stick as it is.')
}

export async function remove() {
  const ok = await confirm({
    title: 'Remove PSP-Calibrate from the PSP?',
    body: 'The plugin, its calibration and the calibration app are deleted, and its lines are taken out of the plugin list. Each file is copied to this computer first.',
    confirm: 'Remove',
    danger: true,
  })
  if (ok) await change(api.remove, 'Removed from the PSP. A copy of each file is in the backups folder.')
}

export const saveTuning = (tuning: Tuning) =>
  change((root) => api.saveTuning(root, tuning), 'Saved. Games started from now on use it.')

export async function showBackups() {
  try {
    await api.showBackups()
  } catch (e) {
    failed(e)
  }
}

// Words for what the core reports.

import { DIRECTIONS, type Calibration, type Status } from './types.ts'

export type Tone = 'ok' | 'warn' | 'off' | 'danger'

export interface Headline {
  tone: Tone
  title: string
  text: string
}

/** The one line that says how things stand on the PSP, most pressing first. */
export function headline(status: Status, canInstall: boolean): Headline {
  if (status.plugin === 'missing') {
    return {
      tone: 'off',
      title: 'Not installed',
      text: 'Put the plugin and the calibration app on the PSP. Nothing else on it is changed.',
    }
  }
  if (canInstall && status.earlier) {
    return {
      tone: 'warn',
      title: 'Ready to update',
      text: 'The PSP has PSP-Recalibrate, as PSP-Calibrate was called before. Update it; the calibration is kept, and so is where the plugin is switched on.',
    }
  }
  if (canInstall && (status.plugin === 'different' || status.app === 'different' || status.app === 'missing')) {
    return {
      tone: 'warn',
      title: 'Ready to update',
      text: 'The PSP has another version of PSP-Calibrate. Install this one; the calibration is kept.',
    }
  }
  if (!status.games) {
    return {
      tone: 'off',
      title: 'Switched off',
      text: 'The plugin is on the PSP but not switched on, so games get the stick as it is.',
    }
  }
  if (status.settings.state === 'missing') {
    return {
      tone: 'warn',
      title: 'Waiting for a calibration',
      text: 'Start PSP-Calibrate on the PSP (Game, Memory Stick) and choose Calibrate. Until then the stick is left as it is.',
    }
  }
  if (status.settings.state === 'bad') {
    return {
      tone: 'danger',
      title: 'Settings damaged',
      text: `${status.settings.reason} Until the stick is calibrated again on the PSP, the plugin leaves it as it is.`,
    }
  }
  const games = status.home ? 'Games and the home screen get the corrected stick.' : 'Games get the corrected stick.'
  return {
    tone: 'ok',
    title: 'Fixing the stick',
    text:
      status.settings.calibration.format === 1
        ? `${games} It was measured by version 0.1.0: calibrate again on the PSP for the let-go detection.`
        : games,
  }
}

/** "down", "down and left", "down-left, down and down-right". */
export function inWords(items: readonly string[]): string {
  if (items.length < 2) return items.join('')
  return `${items.slice(0, -1).join(', ')} and ${items[items.length - 1]}`
}

/** Where the stick stays off after being let go, in words. */
export function staysOff(c: Calibration): string {
  const ways = c.stuck.flatMap((band, d) => (band ? [DIRECTIONS[d]] : []))
  return ways.length ? `after a let-go from ${inWords(ways)}` : 'nowhere: it comes back from every side'
}

export const SMOOTHING = ['Off', 'Light', 'Medium', 'Strong'] as const

export const smoothingName = (n: number) => SMOOTHING[n] ?? String(n)

/** How far the rest point is from the middle, in percent of the stick's travel that way. */
export function drift(c: Calibration): { x: number; y: number; total: number } {
  const part = (d: number, low: number, high: number) => (d < 0 ? d / Math.max(1, low) : d / Math.max(1, high)) * 100
  const x = part(c.centerX - 128, 128 - c.minX, c.maxX - 128)
  const y = part(c.centerY - 128, 128 - c.minY, c.maxY - 128)
  return { x: Math.round(x), y: Math.round(y), total: Math.round(Math.hypot(x, y)) }
}

/** `2026-12-09 14:03` as it reads where the app runs. Text that is not a date is shown as it is. */
export function measuredOn(date: string, locale?: string): string {
  const m = /^(\d{4})-(\d{2})-(\d{2})(?: (\d{2}):(\d{2}))?$/.exec(date)
  if (!m) return date
  const when = new Date(Number(m[1]), Number(m[2]) - 1, Number(m[3]), Number(m[4] ?? 0), Number(m[5] ?? 0))
  const day = when.toLocaleDateString(locale, { year: 'numeric', month: 'short', day: 'numeric' })
  return m[4] ? `${day}, ${when.toLocaleTimeString(locale, { hour: 'numeric', minute: '2-digit' })}` : day
}

/** "Show in File Explorer", "Show in Finder", "Show in the file manager". */
export const showIn = (fileManager: string) => `Show in ${fileManager || 'the file manager'}`

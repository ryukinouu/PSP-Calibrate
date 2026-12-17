// The plugin's correction (psp/common/cal_core.c: cal_prepare and cal_correct), the same
// to the last step, for showing what games will get. correct.test.ts checks it against the
// readings the C code itself worked out (psp/tests/vectors.txt). The let-go detection and the
// smoothing are left out: they depend on the readings before.

/** The stick's edge in the correction's fixed-point numbers. */
export const ONE = 4096

export interface Measured {
  /** 1: one round dead zone (`deadzone`); 2: a rest area each way (`zone`) and a margin beyond. */
  format: number
  centerX: number
  centerY: number
  minX: number
  maxX: number
  minY: number
  maxY: number
  /** Format 2: percent of the travel each way, clockwise from the right. */
  zone: number[]
  deadzone: number
  strength: number
  reach: number
}

export interface Map {
  active: boolean
  cx: number
  cy: number
  /** How far the stick reaches each way, in 1/16 steps, as far as `reach` goes. */
  spanL: number
  spanR: number
  spanU: number
  spanD: number
  /** The dead zone each way (ONE = the edge), clockwise from the right. */
  zone: number[]
  strength: number
}

const RIGHT = 0
const DOWN_RIGHT = 1
const DOWN = 2
const DOWN_LEFT = 3
const LEFT = 4
const UP_LEFT = 5
const UP = 6
const UP_RIGHT = 7

const div = (a: number, b: number) => Math.trunc(a / b)

/** Whether the plugin would take these values (cal_valid, for the part used here). */
export function valid(m: Measured): boolean {
  const centred = (c: number) => c >= 32 && c <= 223
  return (
    (m.format === 1 || m.format === 2) &&
    centred(m.centerX) &&
    centred(m.centerY) &&
    m.minX >= 0 &&
    m.minY >= 0 &&
    m.maxX <= 255 &&
    m.maxY <= 255 &&
    m.centerX - m.minX >= 24 &&
    m.maxX - m.centerX >= 24 &&
    m.centerY - m.minY >= 24 &&
    m.maxY - m.centerY >= 24 &&
    (m.format === 1 || (m.zone.length === 8 && m.zone.every((z) => z >= 0 && z <= 50))) &&
    m.deadzone >= 0 &&
    m.deadzone <= 50 &&
    m.strength >= 0 &&
    m.strength <= 100 &&
    m.reach >= 50 &&
    m.reach <= 100
  )
}

export function prepare(m: Measured | null): Map {
  if (!m || !valid(m)) {
    return { active: false, cx: 128, cy: 128, spanL: 2048, spanR: 2048, spanU: 2048, spanD: 2048, zone: Array(8).fill(0), strength: 0 }
  }
  const base = div(m.deadzone * ONE, 100)
  const zone = Array.from({ length: 8 }, (_, d) => {
    // The rest area was measured in parts of the whole travel; the correction counts in parts
    // of `reach` of it.
    const z = base + (m.format >= 2 ? div(m.zone[d] * ONE + div(m.reach, 2), m.reach) : 0)
    return Math.min(z, div(ONE * 3, 4))
  })
  return {
    active: true,
    cx: m.centerX,
    cy: m.centerY,
    spanL: div((m.centerX - m.minX) * 16 * m.reach, 100),
    spanR: div((m.maxX - m.centerX) * 16 * m.reach, 100),
    spanU: div((m.centerY - m.minY) * 16 * m.reach, 100),
    spanD: div((m.maxY - m.centerY) * 16 * m.reach, 100),
    zone,
    strength: m.strength,
  }
}

function norm(d: number, span: number): number {
  const v = div(d * 16 * ONE, span)
  return Math.max(-2 * ONE, Math.min(2 * ONE, v))
}

function toRaw(n: number): number {
  if (n >= 0) return Math.min(255, 128 + div(n * 127 + ONE / 2, ONE))
  return Math.max(0, 128 - div(-n * 128 + ONE / 2, ONE))
}

function div100(a: number): number {
  return a >= 0 ? div(a + 50, 100) : -div(-a + 50, 100)
}

/** The integer square root, as the plugin works it out. */
export function isqrt(v: number): number {
  let res = 0
  let bit = 1 << 30
  while (bit > v) bit = Math.floor(bit / 4)
  while (bit) {
    if (v >= res + bit) {
      v -= res + bit
      res = Math.floor(res / 2) + bit
    } else {
      res = Math.floor(res / 2)
    }
    bit = Math.floor(bit / 4)
  }
  return res
}

/** The dead zone in the direction of (nx, ny): between the nearest straight direction and the
 *  nearest diagonal. */
export function zoneAt(map: Map, nx: number, ny: number): number {
  const ax = Math.abs(nx)
  const ay = Math.abs(ny)
  if (ax === 0 && ay === 0) return map.zone[RIGHT]
  const diag = nx >= 0 ? (ny >= 0 ? DOWN_RIGHT : UP_RIGHT) : ny >= 0 ? DOWN_LEFT : UP_LEFT
  let axis: number
  let t: number
  if (ax >= ay) {
    axis = nx >= 0 ? RIGHT : LEFT
    t = div(ay * ONE, ax)
  } else {
    axis = ny >= 0 ? DOWN : UP
    t = div(ax * ONE, ay)
  }
  return map.zone[axis] + div((map.zone[diag] - map.zone[axis]) * t, ONE)
}

/** A reading as a part of the way to the edge each way (ONE = the edge). */
export function normalised(map: Map, x: number, y: number): { nx: number; ny: number } {
  const dx = x - map.cx
  const dy = y - map.cy
  return { nx: norm(dx, dx < 0 ? map.spanL : map.spanR), ny: norm(dy, dy < 0 ? map.spanU : map.spanD) }
}

/** What a game gets for a reading of the stick (each 0 to 255), and whether it is in the dead
 *  zone. */
export function correct(map: Map, x: number, y: number): { x: number; y: number; dead: boolean } {
  if (!map.active) return { x, y, dead: false }
  const { nx, ny } = normalised(map, x, y)
  const r2 = nx * nx + ny * ny
  const zone = zoneAt(map, nx, ny)
  let cx = 128
  let cy = 128
  let dead = false
  if (r2 <= zone * zone) {
    dead = true
  } else {
    let r = isqrt(r2)
    if (r <= zone) r = zone + 1
    const rn = div((r - zone) * ONE, ONE - zone)
    cx = toRaw(div(nx * rn, r))
    cy = toRaw(div(ny * rn, r))
  }
  return { x: x + div100((cx - x) * map.strength), y: y + div100((cy - y) * map.strength), dead }
}

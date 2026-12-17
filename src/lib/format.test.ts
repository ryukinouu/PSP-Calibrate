import assert from 'node:assert/strict'
import { test } from 'node:test'
import { drift, headline, inWords, measuredOn, showIn, smoothingName, staysOff } from './format.ts'
import type { Calibration, Status } from './types.ts'

// As psp/tests/golden-settings.txt.
const calibration: Calibration = {
  format: 2,
  date: '2026-12-10 09:30',
  centerX: 132,
  centerY: 116,
  minX: 6,
  maxX: 251,
  minY: 2,
  maxY: 249,
  restSpread: 0,
  jitter: 2,
  zone: [3, 3, 4, 3, 3, 2, 3, 2],
  stuck: [null, null, { loX: 126, hiX: 134, loY: 192, hiY: 228 }, null, null, null, null, null],
  deadzone: 3,
  strength: 100,
  reach: 95,
  smoothing: 1,
  recenter: true,
  release: true,
}

function status(change: Partial<Status> = {}): Status {
  return {
    plugin: 'current',
    app: 'current',
    style: 'ark',
    styleUnsure: false,
    lines: [],
    games: true,
    home: false,
    settings: { state: 'ok', calibration },
    paths: { plugin: '', settings: '', app: '', list: '' },
    earlier: false,
    ...change,
  }
}

test('the headline names what matters most', () => {
  assert.equal(headline(status(), true).title, 'Fixing the stick')
  assert.equal(headline(status({ home: true }), true).text, 'Games and the home screen get the corrected stick.')
  assert.equal(headline(status({ plugin: 'missing', games: false }), true).title, 'Not installed')
  assert.equal(headline(status({ plugin: 'different' }), true).title, 'Ready to update')
  assert.equal(headline(status({ app: 'missing' }), true).title, 'Ready to update')
  // A build without the PSP's files cannot update, so it does not offer to.
  assert.equal(headline(status({ plugin: 'different' }), false).title, 'Fixing the stick')
  // A PSP set up before the new name is updated like any other version, and told why.
  const was = headline(status({ plugin: 'different', app: 'different', earlier: true }), true)
  assert.equal(was.title, 'Ready to update')
  assert.ok(was.text.includes('PSP-Recalibrate') && was.text.includes('the calibration is kept'))
  assert.equal(headline(status({ earlier: true }), true).title, 'Ready to update', 'a line or a file left from then')
  assert.equal(headline(status({ plugin: 'different', earlier: true }), false).title, 'Fixing the stick')
  assert.equal(headline(status({ games: false }), true).title, 'Switched off')
  assert.equal(headline(status({ settings: { state: 'missing' } }), true).tone, 'warn')
  const bad = headline(status({ settings: { state: 'bad', line: 7, reason: 'Line 7 is not as the plugin reads it.' } }), true)
  assert.equal(bad.tone, 'danger')
  assert.ok(bad.text.startsWith('Line 7 is not as the plugin reads it. '))
  // A calibration by version 0.1.0 still works, and the user is told to calibrate again.
  const old = headline(status({ settings: { state: 'ok', calibration: { ...calibration, format: 1 } } }), true)
  assert.equal(old.title, 'Fixing the stick')
  assert.ok(old.text.includes('calibrate again'))
  assert.ok(!headline(status(), true).text.includes('calibrate again'))
})

test('where the stick stays off', () => {
  assert.equal(staysOff(calibration), 'after a let-go from down')
  const more = [{ loX: 30, hiX: 60, loY: 110, hiY: 122 }, null, { loX: 126, hiX: 134, loY: 192, hiY: 228 }, { loX: 60, hiX: 80, loY: 170, hiY: 190 }, null, null, null, null]
  assert.equal(staysOff({ ...calibration, stuck: [null, ...more.slice(1, 4), more[0], null, null, null] }), 'after a let-go from down, down-left and left')
  assert.equal(staysOff({ ...calibration, stuck: Array(8).fill(null) }), 'nowhere: it comes back from every side')
  assert.equal(inWords(['down', 'left']), 'down and left')
  assert.equal(inWords(['up']), 'up')
})

test('drift is measured from the middle, in percent of the travel that way', () => {
  assert.deepEqual(drift({ ...calibration, centerX: 131, centerY: 120 }), { x: 2, y: -6, total: 7 })
  assert.deepEqual(drift({ ...calibration, centerX: 128, centerY: 128 }), { x: 0, y: 0, total: 0 })
})

test('words', () => {
  assert.equal(smoothingName(0), 'Off')
  assert.equal(smoothingName(3), 'Strong')
  assert.equal(measuredOn('2026-12-09 14:03', 'en-US'), 'Dec 9, 2026, 2:03 PM')
  assert.equal(measuredOn('2026-12-09', 'en-US'), 'Dec 9, 2026')
  assert.equal(measuredOn('sometime'), 'sometime')
  assert.equal(showIn('Finder'), 'Show in Finder')
  assert.equal(showIn(''), 'Show in the file manager')
})

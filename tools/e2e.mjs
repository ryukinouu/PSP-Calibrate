// Tries the built program from end to end, without a PSP: makes a stand-in memory stick with
// ARK-4 and two other plugins on it, starts out/PSP-Calibrate.exe on it with its window off the
// screen, and works it through WebView2's debugging port the way a person would: installs,
// calibrates (the calibration app's part is played by writing the file it writes), adjusts,
// switches, and removes, checking the stick's files after each step.
//   npm run exe && npm run e2e
// Pictures of what the window showed are left in out/e2e. What it cannot do: the folder dialog,
// and File Explorer (the backups folder is checked on disk instead).
import { spawn } from 'node:child_process'
import { existsSync, mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs'
import { dirname, join } from 'node:path'
import { fileURLToPath } from 'node:url'

const root = fileURLToPath(new URL('..', import.meta.url))
const exe = join(root, 'out', 'PSP-Calibrate.exe')
const shots = join(root, 'out', 'e2e')
const PORT = 9351

if (!existsSync(exe)) {
  console.error('out/PSP-Calibrate.exe is not there. Build it first: npm run exe')
  process.exit(1)
}

// In out/ (not the system's temporary folder) so that the pictures show no user's name.
const work = join(root, 'out', 'e2e-work')
rmSync(work, { recursive: true, force: true })
const stick = join(work, 'PSP stand-in')
const data = join(work, 'data')
rmSync(shots, { recursive: true, force: true })
mkdirSync(shots, { recursive: true })

// ---- the stand-in memory stick ----------------------------------------------------------------

const on = (rel) => join(stick, ...rel.split('/'))
function put(rel, bytes) {
  mkdirSync(dirname(on(rel)), { recursive: true })
  writeFileSync(on(rel), bytes)
}
const LIST = 'game, ms0:/SEPLUGINS/cwcheat/cwcheat.prx, on\r\nvsh, ms0:/SEPLUGINS/cxmb/cxmb.prx, on\r\n'
put('PSP/GAME/ARK_Loader/EBOOT.PBP', '\0PBP the ARK-4 loader')
put('PSP/SAVEDATA/ARK_01234/ARK.BIN', Buffer.alloc(2000, 1))
put('SEPLUGINS/PLUGINS.TXT', LIST)
put('SEPLUGINS/cwcheat/cwcheat.prx', Buffer.alloc(3000, 2))
put('SEPLUGINS/cxmb/cxmb.prx', Buffer.alloc(3000, 3))
put('ISO/Lumen Drift.iso', Buffer.alloc(9000, 4))

const GOLDEN = readFileSync(join(root, 'psp', 'tests', 'golden-settings.txt'), 'utf8')
const GOLDEN_V1 = readFileSync(join(root, 'psp', 'tests', 'golden-settings-v1.txt'), 'utf8')
const PLUGIN = readFileSync(join(root, 'out', 'psp', 'calibrate.prx'))
const APP = readFileSync(join(root, 'out', 'psp', 'EBOOT.PBP'))
const OUR_LINE = 'game, ms0:/SEPLUGINS/calibrate/calibrate.prx, on\r\n'

// ---- the checks -------------------------------------------------------------------------------

let failures = 0
function check(what, ok, detail = '') {
  if (!ok) failures += 1
  console.log(`${ok ? '  ok  ' : 'FAILED'} ${what}${!ok && detail !== '' ? `\n         ${detail}` : ''}`)
}
const same = (what, got, want) => check(what, JSON.stringify(got) === JSON.stringify(want), `got ${JSON.stringify(got)}, wanted ${JSON.stringify(want)}`)
const text = (rel) => (existsSync(on(rel)) ? readFileSync(on(rel), 'latin1') : null)
const sleep = (ms) => new Promise((done) => setTimeout(done, ms))

/** The backup folders the app made, by name, and the files in one. */
const backups = () => (existsSync(join(data, 'backups')) ? readdirSync(join(data, 'backups')).sort() : [])
function files(dir, prefix = '') {
  return readdirSync(dir, { withFileTypes: true }).flatMap((entry) =>
    entry.isDirectory() ? files(join(dir, entry.name), `${prefix}${entry.name}/`) : [`${prefix}${entry.name}`],
  )
}
const backup = (name) => join(data, 'backups', backups().find((b) => b.endsWith(name)) ?? 'none')

// ---- the window -------------------------------------------------------------------------------

let running = null

async function open() {
  const child = (running = spawn(exe, ['--stick', stick, '--offscreen'], {
    env: {
      ...process.env,
      PSP_CALIBRATE_DATA: data,
      WEBVIEW2_USER_DATA_FOLDER: join(work, 'webview'),
      WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS: `--remote-debugging-port=${PORT}`,
    },
    stdio: 'ignore',
  }))
  let target
  for (let i = 0; i < 100 && !target; i++) {
    await sleep(200)
    try {
      target = (await (await fetch(`http://127.0.0.1:${PORT}/json/list`)).json()).find((t) => t.type === 'page')
    } catch {
      // Not listening yet.
    }
  }
  if (!target) {
    child.kill()
    throw new Error('The program did not open a window.')
  }
  const socket = new WebSocket(target.webSocketDebuggerUrl)
  await new Promise((done, fail) => {
    socket.onopen = done
    socket.onerror = fail
  })
  const waiting = new Map()
  let last = 0
  socket.onmessage = (event) => {
    const message = JSON.parse(event.data)
    const pending = waiting.get(message.id)
    if (!pending) return
    waiting.delete(message.id)
    if (message.error) pending.fail(new Error(message.error.message))
    else pending.done(message.result)
  }
  const send = (method, params = {}) =>
    new Promise((done, fail) => {
      last += 1
      waiting.set(last, { done, fail })
      socket.send(JSON.stringify({ id: last, method, params }))
    })

  async function run(expression) {
    const result = await send('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true })
    if (result.exceptionDetails) throw new Error(result.exceptionDetails.exception?.description ?? result.exceptionDetails.text)
    return result.result.value
  }
  async function until(expression, what, ms = 15_000) {
    const end = Date.now() + ms
    while (Date.now() < end) {
      if (await run(`Boolean(${expression})`)) return true
      await sleep(100)
    }
    check(`waited for: ${what}`, false, expression)
    return false
  }
  async function shot(name) {
    // The messages that came up are closed first: they would hide the page.
    await run(`document.querySelectorAll('.toast button').forEach((b) => b.click())`)
    await sleep(350) // The page's opening animation, and the messages' closing one.
    await run(`document.querySelector('main')?.scrollTo(0, 0)`)
    const { data: png } = await send('Page.captureScreenshot', { format: 'png' })
    writeFileSync(join(shots, `${name}.png`), Buffer.from(png, 'base64'))
  }
  await send('Emulation.setDeviceMetricsOverride', { width: 1000, height: 700, deviceScaleFactor: 1, mobile: false })
  await until(`document.querySelector('.side')`, 'the window to draw')
  await run(`window.t = {
    texts: (selector) => [...document.querySelectorAll(selector)].map((e) => e.textContent.replace(/\\s+/g, ' ').trim()),
    find: (selector, has) => [...document.querySelectorAll(selector)].find((e) => !has || e.textContent.replace(/\\s+/g, ' ').includes(has)),
    click(selector, has) {
      const element = this.find(selector, has)
      if (!element) throw new Error('nothing to click: ' + selector + ' ' + (has ?? ''))
      element.click()
    },
    slide(label, value) {
      const input = document.querySelector('input[aria-label="' + label + '"]')
      input.value = String(value)
      input.dispatchEvent(new Event('input', { bubbles: true }))
    },
    hero: () => document.querySelector('.hero h2')?.textContent.trim(),
    toasts: () => [...document.querySelectorAll('.toast .text')].map((e) => e.textContent.trim()),
  }`)
  return {
    run,
    until,
    shot,
    go: async (name) => {
      await run(`t.click('.side .item', ${JSON.stringify(name)})`)
      await sleep(250)
    },
    /** Answers the confirmation dialog with its main button. */
    confirm: async () => {
      await until(`document.querySelector('.dialog')`, 'the question')
      await run(`document.querySelector('.dialog .btn-primary').click()`)
    },
    close: async () => {
      socket.close()
      child.kill()
      await sleep(500)
    },
  }
}

try {
  const page = await open()

  console.log('\nA PSP without PSP-Calibrate')
  await page.until(`t.hero() === 'Not installed'`, 'the overview')
  same('the sidebar shows the stick and the news', await page.run(`t.texts('.side .device .name, .side .news')`), ['PSP stand-in', 'Not installed'])
  same('nothing is there yet', await page.run(`t.texts('.rows .pill')`), ['Not on the PSP', 'Not on the PSP', 'Not yet'])
  check('the switches wait for the install', await page.run(`[...document.querySelectorAll('.switch')].every((s) => s.disabled)`))
  await page.shot('1-not-installed')

  console.log('\nInstalling')
  await page.run(`t.click('.hero .btn-primary', 'Install on the PSP')`)
  await page.until(`t.hero() === 'Waiting for a calibration'`, 'the install')
  check('the plugin is the one built', Buffer.compare(readFileSync(on('SEPLUGINS/calibrate/calibrate.prx')), PLUGIN) === 0)
  check('the calibration app is the one built', Buffer.compare(readFileSync(on('PSP/GAME/Calibrate/EBOOT.PBP')), APP) === 0)
  same('the plugin list gets one line, and keeps the others as they were', text('SEPLUGINS/PLUGINS.TXT'), LIST + OUR_LINE)
  same('the list as it was is copied to the computer first', readFileSync(join(backup(' install'), 'SEPLUGINS', 'PLUGINS.TXT'), 'latin1'), LIST)
  same('only the list was there to be copied', files(backup(' install')), ['SEPLUGINS/PLUGINS.TXT'])
  same('on the PSP now', await page.run(`t.texts('.rows .pill')`), ['Installed', 'Installed', 'Not yet'])
  same('switched on for games, not the home screen', await page.run(`[...document.querySelectorAll('.switch')].map((s) => s.getAttribute('aria-checked'))`), ['true', 'false'])
  check('it says what to do next', (await page.run(`t.toasts()`)).some((m) => m.startsWith('Installed. Start PSP-Calibrate on the PSP')))
  await page.shot('2-installed')

  await page.go('Stick')
  await page.until(`document.querySelector('.empty')`, 'the stick page')
  same('the stick page waits for a calibration', await page.run(`t.texts('.empty strong')[0]`), 'Not calibrated yet')

  console.log('\nCalibrated on the PSP (its settings file written as the calibration app writes it)')
  put('SEPLUGINS/calibrate/settings.txt', GOLDEN)
  await page.go('Overview')
  await page.run(`t.click('.page-head .btn', 'Read again')`)
  await page.until(`t.hero() === 'Fixing the stick'`, 'the calibration to be read')
  const row = await page.run(`t.texts('.rows .row .what')[2]`)
  check('the calibration is shown', row.includes('rest point 132, 116') && row.includes('stays off after a let-go from down'), row)
  await page.shot('3-calibrated')

  await page.go('Stick')
  await page.until(`document.querySelector('.gate')`, 'the drawing of the stick')
  same('the measurement', await page.run(`t.texts('.facts dd')`), ['132, 116 (10% off centre)', '6–251 across, 2–249 down', '2 steps each way', 'after a let-go from down'])
  same('where it stays after a let-go from below is drawn', await page.run(`document.querySelectorAll('.gate .band').length`), 1)
  check('the honest word about the stick', (await page.run(`t.texts('.facts p').join(' ')`)).includes('a new analog stick'))
  // A reading near the rest point is let go; one at the edge is full tilt.
  const tryAt = async (x, y) => {
    await page.run(`(() => {
      const svg = document.querySelector('.gate'), box = svg.getBoundingClientRect()
      const at = (raw) => (12 + (raw / 255) * 216) / 240
      svg.dispatchEvent(new PointerEvent('pointermove', { clientX: box.left + at(${x}) * box.width, clientY: box.top + at(${y}) * box.height, bubbles: true }))
    })()`)
    await sleep(100)
    return page.run(`t.texts('.legend span')`)
  }
  same('the rest point reads as let go', await tryAt(132, 117), ['Stick 132, 117', 'Games get 128, 128 (dead zone)'])
  same('the edge is full tilt', (await tryAt(250, 116))[1], 'Games get 255, 128')
  check('held where it stays after a let-go, it is a push down', /^Games get 12\d, 2\d\d$/.test((await tryAt(130, 210))[1]), await tryAt(130, 210))
  await tryAt(150, 140)
  await page.shot('4-stick-trying')
  await page.run(`document.querySelector('.gate').dispatchEvent(new PointerEvent('pointerleave'))`)

  console.log('\nAdjusting')
  check('nothing to save before a change', await page.run(`document.querySelector('.page-head .btn-primary').disabled`))
  await page.run(`t.slide('Dead zone', 14); t.slide('Strength', 80); t.slide('Reach', 90)`)
  await page.run(`t.click('.segments button', 'Medium'); t.click('.switch[aria-label="Re-centre in games"]'); t.click('.switch[aria-label="Let-go detection"]')`)
  same('the values change as they are moved', await page.run(`t.texts('.tuning .value')`), ['+14%', '80%', '90%'])
  check('without the let-go detection the band is only outlined', await page.run(`document.querySelector('.gate .band').classList.contains('off')`))
  await page.shot('5-stick-adjusted')
  await page.run(`t.click('.page-head .btn-primary', 'Save to the PSP')`)
  await page.until(`t.toasts().includes('Saved. Games started from now on use it.')`, 'the save')
  check('nothing left to save', await page.run(`document.querySelector('.page-head .btn-primary').disabled`))
  const want = GOLDEN.replace('deadzone = 3', 'deadzone = 14')
    .replace('strength = 100', 'strength = 80')
    .replace('reach = 95', 'reach = 90')
    .replace('smoothing = 1', 'smoothing = 2')
    .replace('release = on', 'release = off')
    .replace('recenter = on', 'recenter = off')
  same('the settings file has the new values and the same measurement', text('SEPLUGINS/calibrate/settings.txt'), want)
  same('the settings as they were are copied first', readFileSync(join(backup(' settings'), 'SEPLUGINS', 'calibrate', 'settings.txt'), 'utf8'), GOLDEN)

  console.log('\nA calibration made by version 0.1.0')
  put('SEPLUGINS/calibrate/settings.txt', GOLDEN_V1)
  await page.go('Overview')
  await page.run(`t.click('.page-head .btn', 'Read again')`)
  await page.until(`t.texts('.rows .row .what')[2].includes('131, 120')`, 'the older calibration to be read')
  const news = await page.run(`document.querySelector('.hero p').textContent`)
  check('it still works, and the user is told to calibrate again', news.includes('corrected stick') && news.includes('calibrate again'), news)
  await page.go('Stick')
  await page.until(`document.querySelector('.gate')`, 'the drawing of the stick')
  same('its measurement', await page.run(`t.texts('.facts dd')`), ['131, 120 (7% off centre)', '6–251 across, 2–249 down', '3 steps of itself'])
  check('no let-go switch for it', await page.run(`!document.querySelector('.switch[aria-label="Let-go detection"]')`))
  await page.run(`t.slide('Dead zone', 12)`)
  await page.run(`t.click('.page-head .btn-primary', 'Save to the PSP')`)
  for (let i = 0; i < 100 && !String(text('SEPLUGINS/calibrate/settings.txt')).includes('deadzone = 12'); i++) await sleep(100)
  await page.until(`document.querySelector('.page-head .btn-primary').disabled`, 'the save')
  same('it is saved in its own format, which 0.1.0 reads too', text('SEPLUGINS/calibrate/settings.txt'), GOLDEN_V1.replace('deadzone = 9', 'deadzone = 12'))
  put('SEPLUGINS/calibrate/settings.txt', GOLDEN)

  console.log('\nWhere it runs')
  await page.go('Overview')
  await page.run(`t.click('.switch[aria-label="The home screen"]')`)
  await page.until(`document.querySelector('.switch[aria-label="The home screen"]').getAttribute('aria-checked') === 'true'`, 'the home screen to be on')
  same('a line for the home screen', text('SEPLUGINS/PLUGINS.TXT'), LIST + OUR_LINE + OUR_LINE.replace('game,', 'vsh,'))
  await page.shot('6-home-screen')
  await page.run(`t.click('.switch[aria-label="The home screen"]')`)
  await page.until(`document.querySelector('.switch[aria-label="The home screen"]').getAttribute('aria-checked') === 'false'`, 'the home screen to be off')
  same('switched off, not taken out', text('SEPLUGINS/PLUGINS.TXT'), LIST + OUR_LINE + 'vsh, ms0:/SEPLUGINS/calibrate/calibrate.prx, off\r\n')

  await page.run(`t.click('.rows .btn', 'Switch off')`)
  await page.confirm()
  await page.until(`t.hero() === 'Switched off'`, 'the plugin to be off')
  same('every line of it is off, the others are not', text('SEPLUGINS/PLUGINS.TXT'), LIST + OUR_LINE.replace(', on', ', off') + 'vsh, ms0:/SEPLUGINS/calibrate/calibrate.prx, off\r\n')
  await page.run(`t.click('.hero .btn-primary', 'Switch on')`)
  await page.until(`t.hero() === 'Fixing the stick'`, 'the plugin to be on again')

  console.log('\nA damaged settings file')
  put('SEPLUGINS/calibrate/settings.txt', 'format = 1\ncenter_x = 300\n')
  await page.run(`t.click('.page-head .btn', 'Read again')`)
  await page.until(`t.hero() === 'Settings damaged'`, 'the damage to be seen')
  await page.shot('7-damaged')
  await page.go('Stick')
  same('the stick page says so', await page.run(`t.texts('.empty strong')[0]`), 'The settings cannot be read')

  console.log('\nRemoving')
  await page.go('Overview')
  await page.run(`t.click('.rows .btn', 'Remove')`)
  await page.confirm()
  await page.until(`t.hero() === 'Not installed'`, 'the removal')
  same('the plugin list is as it was', text('SEPLUGINS/PLUGINS.TXT'), LIST)
  check('the plugin folder and the app are gone', !existsSync(on('SEPLUGINS/calibrate')) && !existsSync(on('PSP/GAME/Calibrate')))
  check('the other plugins and the game are still there', ['SEPLUGINS/cwcheat/cwcheat.prx', 'SEPLUGINS/cxmb/cxmb.prx', 'ISO/Lumen Drift.iso', 'PSP/GAME/ARK_Loader/EBOOT.PBP'].every((rel) => existsSync(on(rel))))
  same('each removed file is copied to the computer first', files(backup(' remove')).sort(), [
    'PSP/GAME/Calibrate/EBOOT.PBP',
    'SEPLUGINS/PLUGINS.TXT',
    'SEPLUGINS/calibrate/calibrate.prx',
    'SEPLUGINS/calibrate/settings.txt',
  ])
  await page.shot('8-removed')

  await page.go('Help')
  await page.until(`document.querySelector('.help')`, 'the help page')
  check('the help page names where the copies are', (await page.run(`document.querySelector('.backups code').textContent`)) === join(data, 'backups'))
  await page.shot('9-help')
  await page.close()
} catch (e) {
  failures += 1
  console.log(`FAILED ${e.message}`)
} finally {
  running?.kill()
  await sleep(300)
  rmSync(work, { recursive: true, force: true, maxRetries: 5, retryDelay: 300 })
}

console.log(failures === 0 ? '\nAll checks passed. Pictures in out/e2e.' : `\n${failures} check(s) failed. Pictures in out/e2e.`)
process.exit(failures === 0 ? 0 : 1)

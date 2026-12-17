// After `tauri build --no-bundle`: copies the program to out/PSP-Calibrate.exe, the name it is
// released under. The build's folder is cargo's target directory (.cargo/config.toml can move
// it), so cargo is asked where that is.
//   node tools/exe.mjs --check   before the build: are the PSP's files there to be built in?
import { execFileSync } from 'node:child_process'
import { copyFileSync, existsSync, mkdirSync, statSync } from 'node:fs'
import { join } from 'node:path'
import { fileURLToPath } from 'node:url'

const root = fileURLToPath(new URL('..', import.meta.url))

if (process.argv.includes('--check')) {
  const missing = ['calibrate.prx', 'EBOOT.PBP'].filter((name) => !existsSync(join(root, 'out', 'psp', name)))
  if (missing.length > 0) {
    console.error(`out/psp/${missing.join(' and out/psp/')} not there: build the PSP parts first (build-psp.sh, see README).`)
    process.exit(1)
  }
  process.exit(0)
}

const metadata = JSON.parse(
  execFileSync('cargo', ['metadata', '--format-version', '1', '--no-deps'], { cwd: join(root, 'src-tauri'), maxBuffer: 64 * 1024 * 1024 }).toString(),
)
const built = join(metadata.target_directory, 'release', 'psp-calibrate.exe')
const out = join(root, 'out', 'PSP-Calibrate.exe')
mkdirSync(join(root, 'out'), { recursive: true })
copyFileSync(built, out)
console.log(`${out} (${(statSync(out).size / (1024 * 1024)).toFixed(1)} MB)`)

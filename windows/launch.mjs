import { spawnSync } from 'node:child_process'
import { randomBytes } from 'node:crypto'
import { existsSync, readFileSync, writeFileSync } from 'node:fs'
import { delimiter, join } from 'node:path'
import { fileURLToPath } from 'node:url'

const root = fileURLToPath(new URL('../', import.meta.url))
const gstreamer = [
  process.env.GSTREAMER_1_0_ROOT_MSVC_X86_64,
  join(root, 'gstreamer'),
  process.env.LOCALAPPDATA &&
    join(process.env.LOCALAPPDATA, 'Programs', 'gstreamer', '1.0', 'msvc_x86_64'),
  process.env.ProgramFiles &&
    join(process.env.ProgramFiles, 'gstreamer', '1.0', 'msvc_x86_64'),
].find((dir) => dir && existsSync(join(dir, 'bin', 'gstreamer-1.0-0.dll')))

if (!gstreamer) {
  console.error('Install the GStreamer 1.28.9 MSVC x86_64 runtime or set GSTREAMER_1_0_ROOT_MSVC_X86_64. See README.md.')
  process.exit(1)
}

const args = process.argv.slice(2)
if (args.length === 0) {
  const config = join(root, 'config.toml')
  if (!existsSync(config)) {
    const template = readFileSync(join(root, 'example.config.toml'), 'utf8')
    const apiKey = randomBytes(24).toString('hex')
    writeFileSync(config, template.replace('change-me', apiKey), { flag: 'wx' })
    console.log('Created config.toml. Edit it to set your output destination.')
  }
  args.push('--config', config)
}

const result = spawnSync(process.execPath, ['build/index.js', ...args], {
  cwd: root,
  env: { ...process.env, PATH: [join(gstreamer, 'bin'), process.env.PATH].join(delimiter) },
  stdio: 'inherit',
})

if (result.error) {
  console.error(result.error.message)
}
process.exitCode = result.status ?? 1

/**
 * Plays the game as you edit its UI. Save a file in src/ui/, and the game changes as it runs.
 * `deno run dev` builds the game and then runs this.
 *
 * It bundles src/ui/ into something that React can refresh, and sends each edit to the game through the JS
 * debugger that a dev build opens. It is the script in Bureau's docs/integrating.md, which has the details.
 */
import { dirname, fromFileUrl, join, relative } from '@std/path'
import { RefreshBundle } from '../.deps/bureau/tools/refresh_bundle.ts'
import { refreshProgram } from '../.deps/bureau/tools/refresh_program.ts'

const ROOT = fromFileUrl(new URL('../', import.meta.url))
const FOLDER = join(ROOT, 'build/dev/game')
const BUREAU = '.deps/bureau/'
const KIT = `${BUREAU}kit/`

/** Where Bureau's import names lead. Your own can go here too, and in deno.json for the editor. */
const NAMES: Record<string, string> = {
  platform: `${KIT}native_platform.ts`,
  'bureau/host': `${KIT}primitives/host.ts`,
  'bureau/primitives': `${KIT}primitives/primitives.ts`,
  'bureau/jsx-runtime': `${KIT}primitives/jsx-runtime.ts`,
  'bureau/pad_actions': `${KIT}input/pad_actions.ts`,
  'bureau/looks': 'src/ui/looks.ts'
}

/** Files that need the whole UI to start over, because they run once when it starts. The game goes on. */
const STARTS_OVER = ['src/ui/main.tsx', 'src/ui/looks.ts', 'src/ui/strings.ts', `${KIT}tokens.ts`, `${KIT}native_`, `${KIT}platform.ts`, `${KIT}render.ts`, `${KIT}refresh/`, `${KIT}primitives/host.ts`, `${KIT}primitives/ops.ts`, `${KIT}primitives/reconciler.ts`]

const bundle = new RefreshBundle({
  root: ROOT,
  entry: 'src/ui/main.tsx',
  resolve(specifier, importer) {
    let path = NAMES[specifier] ?? specifier.replace(/^bureau\/kit\//, KIT)
    if (specifier.startsWith('.')) path = relative(ROOT, join(dirname(importer), specifier))
    return path === specifier ? specifier : join(ROOT, path)
  },
  isFixed: (id) => STARTS_OVER.some((start) => id.startsWith(start)),
  holders: [],
  define: { 'process.env.NODE_ENV': '"development"', __DEVELOPER_BUILD__: 'true' },
  env: {}
})

/** Writes the bundle and the looks, for a UI that starts. */
async function write() {
  await bundle.write(join(FOLDER, 'ui'))
  await new Deno.Command(Deno.execPath(), {
    args: ['run', '-A', 'tools/tokens.ts', join(FOLDER, 'tokens.json'), '--looks', join(ROOT, 'src/ui/looks.ts')],
    cwd: join(ROOT, BUREAU)
  }).spawn().status
}

await bundle.read()
await write()

// port 0 is any free one, and the game says which, so the edits can't reach another game
const game = new Deno.Command(join(FOLDER, Deno.build.os === 'windows' ? 'game.exe' : 'game'), {
  cwd: ROOT,
  env: { BUREAU_INSPECT_PORT: '0' },
  stderr: 'piped'
}).spawn()
game.status.then(({ code }) => Deno.exit(code))
const [shown, read] = game.stderr.tee()
shown.pipeTo(Deno.stderr.writable)

async function debuggerAddress(): Promise<string> {
  let said = ''
  for await (const text of read.pipeThrough(new TextDecoderStream())) {
    said += text
    const at = said.match(/\[Hermes DevTools\] http:\/\/(\S+)\/json\/list\s/)
    if (at) return `ws://${at[1]}/devtools/page/bureau`
  }
  throw new Error('The game opened no debugger. Was it built with BUREAU_INSPECTOR?')
}
const socket = new WebSocket(await debuggerAddress())
await new Promise((open) => (socket.onopen = open))

type Answer = {
  result: { result: { value: unknown }; exceptionDetails?: { text: string } }
  error?: { message: string }
}
const waiting = new Map<number, (answer: Answer) => void>()
socket.onmessage = ({ data }) => {
  const answer = JSON.parse(data)
  waiting.get(answer.id)?.(answer)
  waiting.delete(answer.id)
}

let lastId = 0
/** Runs JS in the game, and returns its value. */
async function evaluate(source: string): Promise<unknown> {
  const id = ++lastId
  // Hermes reads characters like emoji wrongly, unless they are escaped
  const expression = source.replace(/[\u0080-\uffff]/g, (unit) => `\\u${unit.charCodeAt(0).toString(16).padStart(4, '0')}`)
  const { result, error } = await new Promise<Answer>((answered) => {
    waiting.set(id, answered)
    socket.send(JSON.stringify({ id, method: 'Runtime.evaluate', params: { expression, returnByValue: true } }))
  })
  const thrown = error?.message ?? result.exceptionDetails?.text
  if (thrown) throw new Error(thrown)
  return result.result.value
}

async function update() {
  const done = await refreshProgram(bundle, evaluate)
  if (done.kind === 'failed') console.error(done.message)
  if (done.kind === 'updated') console.log('updated', done.modules.join(', ') || 'the screen')
  if (done.kind === 'restart') {
    await write()
    await evaluate('(__native.reloadUi(), true)')
    // what is asked while the UI starts over gets no answer, so ask until it does
    const later = () => new Promise((soon) => setTimeout(soon, 200))
    while (!(await Promise.race([evaluate('true'), later()])));
    console.log('started the UI over for', done.because)
  }
}

console.log('\nThe game is open. Change something in src/ui/, and save it.\n')
let updated = Promise.resolve()
let saving: ReturnType<typeof setTimeout> | undefined
for await (const _ of Deno.watchFs([join(ROOT, 'src/ui'), join(ROOT, 'src/lib'), join(ROOT, KIT)])) {
  // an editor's save is several events
  clearTimeout(saving)
  saving = setTimeout(() => {
    updated = updated.then(update).catch(({ message }) => console.error(message))
  }, 20)
}

/**
 * Gets Hermes, the JS engine that runs the UI, where Bureau's CMake looks for it.
 * tools/cmake/Findbureau.cmake runs this. When everything is there already, it does nothing.
 *
 *   hermes.ts native                     for this computer
 *   hermes.ts web <toolchain file>       built with emscripten
 *   hermes.ts android <ndk> <min sdk>    built with the NDK, for arm64
 */
import { dirname, join } from '@std/path'
import { compilerPath, fetchAsset, fetchHermes, PIN_PATH, readPin } from '../.deps/bureau/tools/fetch_hermes.ts'
import { buildHermesFromSource } from '../.deps/bureau/tools/build_hermes.ts'

const [target, ...args] = Deno.args
const pin = await readPin()
const dir = join(dirname(PIN_PATH), pin.name, pin.version)
const isLinuxArm = Deno.build.os === 'linux' && Deno.build.arch === 'aarch64'
if (isLinuxArm && !pin.compiler.hosts['linux-aarch64']) {
  // for the rest of Bureau's tools too. linuxArmCompiler() puts one there
  pin.compiler.hosts['linux-aarch64'] = pin.compiler.hosts['linux-x86_64']!
  await Deno.writeTextFile(PIN_PATH, JSON.stringify(pin, null, 2))
}
const hermesc = compilerPath(pin)

async function run(command: string, ...args: string[]) {
  const { success } = await new Deno.Command(command, { args }).spawn().status
  if (!success) throw new Error(`failed: ${command} ${args.join(' ')}`)
}

const exists = (path: string) =>
  Deno.stat(path).then(
    () => true,
    () => false
  )

/** Runs `build` unless the same recipe has finished before. */
async function once(folder: string, recipe: string[], build: () => Promise<void>) {
  const stamp = join(folder, 'built.json')
  const wanted = JSON.stringify(recipe)
  if ((await Deno.readTextFile(stamp).catch(() => '')) === wanted) return
  await build()
  await Deno.writeTextFile(stamp, wanted)
}

/** The compiler for TSX, and the source of the same version. */
async function getSource() {
  await Deno.mkdir(dir, { recursive: true })
  await fetchAsset(pin.compiler.urlBase, pin.compiler, dir)
  await fetchAsset(pin.source.urlBase, pin.source, dir)
}

/** There is no download of the compiler for Linux on arm64, so this builds it over the one for x64. */
async function linuxArmCompiler() {
  await getSource()
  const build = join(dir, 'linux-aarch64-compiler')
  await once(build, [pin.commit], async () => {
    const source = join(dir, pin.source.unpack, `hermes-${pin.commit}`)
    // it compiles, and runs nothing, so it does without ICU
    await run('cmake', '-G', 'Ninja', '-S', source, '-B', build, '-DCMAKE_BUILD_TYPE=Release', '-DHERMES_UNICODE_LITE=ON', '-DHERMES_ENABLE_TEST_SUITE=OFF')
    await run('cmake', '--build', build, '--target', 'hermesc', '--parallel', '4')
    await Deno.copyFile(join(build, 'bin/hermesc'), hermesc)
  })
}

async function web(toolchain: string) {
  await getSource()
  const root = join(dir, 'web-wasm32')
  const build = join(root, 'release')
  // threads, for the UI's own, and the browser's exceptions, which JSI throws. tools/cmake/platform.cmake has the same ones
  const flags = '-pthread -fwasm-exceptions -sSUPPORT_LONGJMP=wasm'
  const configure = [
    `-DCMAKE_TOOLCHAIN_FILE=${toolchain}`,
    '-DCMAKE_BUILD_TYPE=Release',
    `-DCMAKE_C_FLAGS=${flags}`,
    // Hermes has stubs where emscripten needs Unicode. 99 is none of its own, so src/lib/web/unicode.cpp is linked
    `-DCMAKE_CXX_FLAGS=${flags} -DHERMES_PLATFORM_UNICODE=99`,
    '-DHAVE_SYS_IOCTL_H=0',
    '-DHERMES_ENABLE_INTL=OFF',
    '-DHERMES_ENABLE_DEBUGGER=OFF',
    '-DHERMES_ENABLE_TOOLS=OFF',
    '-DHERMES_ENABLE_TEST_SUITE=OFF',
    '-DHERMES_BUILD_SHARED_JSI=OFF',
    `-DIMPORT_HOST_COMPILERS=${join(root, 'import-host.cmake')}`
  ]
  const version = await new Deno.Command(Deno.build.os === 'windows' ? 'emcc.bat' : 'emcc', { args: ['-dumpversion'] }).output()
  await Deno.mkdir(root, { recursive: true })
  await once(root, [...configure, new TextDecoder().decode(version.stdout).trim()], async () => {
    // another emscripten's objects do not link with this one's
    if (await exists(build)) await Deno.remove(build, { recursive: true })
    await Deno.writeTextFile(
      join(root, 'import-host.cmake'),
      `if(NOT TARGET imported-hermesc)
  add_executable(imported-hermesc IMPORTED GLOBAL)
  set_target_properties(imported-hermesc PROPERTIES IMPORTED_LOCATION [==[${hermesc}]==])
endif()
`
    )
    const source = join(dir, pin.source.unpack, `hermes-${pin.commit}`)
    await run('cmake', '-G', 'Ninja', '-S', source, '-B', build, ...configure)
    await run('cmake', '--build', build, '--target', 'hermesvmlean_a')
  })
}

async function android(ndk: string, minSdk: string) {
  await getSource()
  await fetchAsset(pin.icu.urlBase, pin.icu, dir)
  const host = { darwin: 'darwin-x86_64', windows: 'windows-x86_64' }[Deno.build.os as string] ?? 'linux-x86_64'
  const llvm = join(ndk, 'toolchains/llvm/prebuilt', host, 'bin')
  const root = join(dir, 'android-arm64')
  await once(root, [ndk, minSdk], () => buildHermesFromSource(pin, dir, hermesc, { ndk, llvm, abi: 'arm64-v8a', minSdk: Number(minSdk) }))
}

if (isLinuxArm) await linuxArmCompiler()
if (target === 'web') await web(args[0]!)
else if (target === 'android') await android(args[0]!, args[1]!)
else await fetchHermes()

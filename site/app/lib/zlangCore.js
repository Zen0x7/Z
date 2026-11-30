/**
 * Toolchain runner intended to run inside a Web Worker.
 *
 * Toolchain assets are loaded only on the first run. Clang and lld are created
 * fresh for each compilation because their Emscripten modules are not
 * reentrant after `callMain`.
 */

const BASE = '/compiler/'
const OUTPUT_CAPACITY = 262144
const DIAGNOSTIC_CAPACITY = 8192
const MIN_COMPILE_MS = 3000

let loader = null

async function fetchBytes(path) {
  const response = await fetch(path)
  if (!response.ok) throw new Error(`cannot load ${path}`)
  return response.arrayBuffer()
}

async function fetchSysroot(path) {
  const compressed = await fetchBytes(path)
  const stream = new Blob([compressed]).stream().pipeThrough(new DecompressionStream('gzip'))
  return new Response(stream).arrayBuffer()
}

async function load() {
  if (loader) return loader
  loader = (async () => {
    const [zcModule, clangModule, lldModule, zclang] = await Promise.all([
      import(/* @vite-ignore */ `${BASE}zc.js`),
      import(/* @vite-ignore */ `${BASE}clang.js`),
      import(/* @vite-ignore */ `${BASE}lld.js`),
      import('./zclang'),
    ])

    const [zcWasm, clangWasm, lldWasm, sysroot] = await Promise.all([
      fetchBytes(`${BASE}zc.wasm`),
      fetchBytes(`${BASE}clang.wasm`),
      fetchBytes(`${BASE}lld.wasm`),
      fetchSysroot(`${BASE}sysroot.tar.gz`),
    ])

    const zlang = await zcModule.default({ wasmBinary: zcWasm })
    const toolchain = await zclang.createZlangToolchain({
      clangModule: clangModule.default,
      lldModule: lldModule.default,
      clangWasm,
      lldWasm,
      sysroot,
      base: BASE,
    })

    return { zlang, toolchain }
  })()
  return loader
}

function hasEntryPoint(cSource) {
  return /^int main\s*\(/m.test(cSource)
}

function emitC(zlang, source) {
  const output = zlang._malloc(OUTPUT_CAPACITY)
  const diagnostics = zlang._malloc(DIAGNOSTIC_CAPACITY)
  const input = zlang._malloc(source.length + 1)
  zlang.stringToUTF8(source, input, source.length + 1)

  const status = zlang.ccall(
    'zlang_wasm_compile',
    'number',
    ['number', 'number', 'number', 'number', 'number', 'number'],
    [input, 0, output, OUTPUT_CAPACITY, diagnostics, DIAGNOSTIC_CAPACITY],
  )
  const messages = zlang.UTF8ToString(diagnostics).trim()
  zlang._free(input)
  if (status !== 0) {
    zlang._free(output)
    zlang._free(diagnostics)
    throw new Error(messages || 'Zlang compilation failed')
  }
  const cSource = zlang.UTF8ToString(output)
  zlang._free(output)
  zlang._free(diagnostics)
  return { cSource, messages }
}

export async function runZlangCore(source, onStage = () => {}) {
  const startedAt = Date.now()
  onStage('compiling')

  const { zlang, toolchain } = await load()
  const { cSource, messages } = emitC(zlang, source)

  const wait = async () => {
    const remaining = MIN_COMPILE_MS - (Date.now() - startedAt)
    if (remaining > 0) {
      await new Promise(resolve => setTimeout(resolve, remaining))
    }
  }

  if (!hasEntryPoint(cSource)) {
    await wait()
    return {
      mode: 'c-only',
      output: '',
      cSource,
      wasm: null,
      log: [
        ...(messages ? messages.split('\n') : []),
        'no main function: emitted a library translation unit',
      ],
    }
  }

  let wasm
  try {
    wasm = await toolchain.compile(cSource)
  } catch (error) {
    const detail = toolchain.log.length ? `\n${toolchain.log.join('\n')}` : ''
    throw new Error(`${error instanceof Error ? error.message : String(error)}${detail}`)
  }

  let output = ''
  const code = await toolchain.run(wasm, {
    stdout: chunk => { output += chunk },
    stderr: chunk => { output += chunk },
  })

  await wait()

  const log = [
    ...(messages ? messages.split('\n') : []),
    ...toolchain.log,
    `app.wasm: ${wasm.length} bytes`,
    `exit: ${code}`,
  ]
  return { mode: 'run', output, cSource, log, wasm }
}

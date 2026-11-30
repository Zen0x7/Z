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

/**
 * The development server snapshots `site/public/` when it starts, so a rebuild of
 * `site/public/compiler/` while `yarn dev` runs leaves the old manifest in place and every asset
 * request falls through to the HTML fallback. That produced a bare `Failed to fetch`; the checks
 * below name the file and the fix instead.
 */
const TOOLCHAIN_HINT =
  'Restart the development server (yarn dev) after rebuilding site/public/compiler, ' +
  'or serve the built site with "yarn build && yarn preview".'

function describeFetchFailure(path, detail) {
  return new Error(`cannot load ${path}: ${detail}. ${TOOLCHAIN_HINT}`)
}

async function fetchChecked(path, kind) {
  let response
  try {
    response = await fetch(path)
  } catch (error) {
    throw describeFetchFailure(path, `network error (${error.message})`)
  }
  if (!response.ok) {
    throw describeFetchFailure(path, `HTTP ${response.status}`)
  }
  const type = (response.headers.get('content-type') || '').toLowerCase()
  const buffer = await response.arrayBuffer()
  if (type.includes('text/html')) {
    throw describeFetchFailure(path, `the server answered with HTML (${type})`)
  }
  if (kind === 'wasm') {
    const magic = new Uint8Array(buffer.slice(0, 4))
    if (buffer.byteLength < 8 || magic[0] !== 0x00 || magic[1] !== 0x61 || magic[2] !== 0x73 ||
        magic[3] !== 0x6d) {
      throw describeFetchFailure(path, 'the payload is not a WebAssembly module')
    }
  }
  if (kind === 'archive' && buffer.byteLength < 1024) {
    throw describeFetchFailure(path, 'the payload is too small to be the sysroot archive')
  }
  if (kind === 'module' && buffer.byteLength < 512) {
    throw describeFetchFailure(path, 'the module is too small to be the compiler loader')
  }
  return buffer
}

async function fetchBytes(path) {
  return fetchChecked(path, 'wasm')
}

/**
 * The sysroot ships as a gzip stream, but a server may announce `Content-Encoding: gzip` and let the
 * browser decompress it in transit. Accept both: gzip bytes are expanded here, and a plain tar
 * response is used as delivered.
 */
async function fetchSysroot(path) {
  const payload = await fetchChecked(path, 'archive')
  const probe = new Uint8Array(payload.slice(0, 2))
  if (payload.byteLength >= 2 && probe[0] === 0x1f && probe[1] === 0x8b) {
    const stream = new Blob([payload]).stream().pipeThrough(new DecompressionStream('gzip'))
    return new Response(stream).arrayBuffer()
  }
  return payload
}

async function importToolchainModule(path) {
  await fetchChecked(path, 'module')
  try {
    return await import(/* @vite-ignore */ path)
  } catch (error) {
    throw describeFetchFailure(path, `module import failed (${error.message})`)
  }
}

async function load() {
  if (loader) return loader
  loader = (async () => {
    const [zcModule, clangModule, lldModule, zclang] = await Promise.all([
      importToolchainModule(`${BASE}zc.js`),
      importToolchainModule(`${BASE}clang.js`),
      importToolchainModule(`${BASE}lld.js`),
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
  try {
    return await loader
  } catch (error) {
    /* Keep the failure recoverable: the next Run retries the whole toolchain instead of replaying
       the cached rejection forever. */
    loader = null
    throw error
  }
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
    const message = `${error instanceof Error ? error.message : String(error)}${detail}`
    if (/pthread|zlang_thread|zlang_sync_/.test(`${message}${cSource}`)) {
      throw new Error(`${message}\n\nThreads need a multi-threaded wasm target; the playground ` +
        'runs single-threaded, so spawn/join and synchronized blocks do not link here.')
    }
    throw new Error(message)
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

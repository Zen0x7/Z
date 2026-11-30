/**
 * Browser loader for the standalone WebAssembly build of the Zlang compiler core.
 *
 * The module is a WASI reactor that exports `zlang_wasm_compile`, `zlang_wasm_version`, `malloc`
 * and `free`. It performs no I/O, so the WASI imports are stubs. The surface mirrors the small
 * Emscripten subset the playground used before: `_malloc`, `_free`, `ccall`, `UTF8ToString`,
 * `stringToUTF8` and `HEAPU8`.
 */

const WASI_ERRNO_SUCCESS = 0
const WASI_ERRNO_NOSYS = 52

function wasiImports(state) {
  const ok = () => WASI_ERRNO_SUCCESS
  return {
    fd_close: ok,
    fd_prestat_get: () => WASI_ERRNO_NOSYS,
    fd_prestat_dir_name: () => WASI_ERRNO_NOSYS,
    fd_seek: ok,
    fd_write(fd, iovs, iovsLength, written) {
      const view = new DataView(state.memory.buffer)
      let total = 0
      for (let index = 0; index < iovsLength; index += 1) {
        const pointer = view.getUint32(iovs + index * 8, true)
        const length = view.getUint32(iovs + index * 8 + 4, true)
        const text = new TextDecoder().decode(
          new Uint8Array(state.memory.buffer, pointer, length),
        )
        if (fd === 2) console.error(text)
        total += length
      }
      view.setUint32(written, total, true)
      return WASI_ERRNO_SUCCESS
    },
    proc_exit(code) {
      throw new Error(`compiler exited with ${code}`)
    },
  }
}

export default async function createZlangCompiler(options = {}) {
  const wasmBinary = options.wasmBinary
  if (!wasmBinary) throw new Error('createZlangCompiler requires wasmBinary')

  const state = { memory: null }
  const { instance } = await WebAssembly.instantiate(wasmBinary, {
    wasi_snapshot_preview1: wasiImports(state),
  })
  const exports = instance.exports
  state.memory = exports.memory
  exports._initialize()

  const bytes = () => new Uint8Array(exports.memory.buffer)

  function UTF8ToString(pointer) {
    if (!pointer) return ''
    const memory = bytes()
    let end = pointer
    while (end < memory.length && memory[end] !== 0) end += 1
    return new TextDecoder().decode(memory.subarray(pointer, end))
  }

  function stringToUTF8(text, pointer, maxBytes) {
    const encoded = new TextEncoder().encode(text)
    const memory = bytes()
    const count = Math.min(encoded.length, Math.max(0, maxBytes - 1))
    memory.set(encoded.subarray(0, count), pointer)
    memory[pointer + count] = 0
    return count
  }

  function ccall(name, returnType, argumentTypes, args) {
    const fn = exports[name]
    if (typeof fn !== 'function') throw new Error(`missing export ${name}`)
    return fn(...args)
  }

  return {
    _malloc: size => exports.malloc(size),
    _free: pointer => exports.free(pointer),
    ccall,
    UTF8ToString,
    stringToUTF8,
    version: () => UTF8ToString(exports.zlang_wasm_version()),
    get HEAPU8() {
      return bytes()
    },
  }
}

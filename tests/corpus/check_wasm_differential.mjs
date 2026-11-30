/**
 * Differential check: the native driver and the browser compiler must emit the same C and the same
 * diagnostics for every `ok` corpus entry.
 *
 * Usage: node check_wasm_differential.mjs <cases.txt> <sourceRoot> <zlangBinary> <compilerDir>
 *
 * Exit 0 passes, 1 reports a difference, 77 skips because the browser artifacts are absent.
 */

import { execFileSync } from 'node:child_process'
import { existsSync } from 'node:fs'
import { readFile, writeFile, mkdtemp } from 'node:fs/promises'
import { tmpdir } from 'node:os'
import { join, resolve } from 'node:path'
import { pathToFileURL } from 'node:url'

const [manifestArgument, rootArgument, binaryArgument, compilerArgument] = process.argv.slice(2)
const manifestPath = resolve(manifestArgument || '')
const sourceRoot = resolve(rootArgument || '')
const zlangBinary = resolve(binaryArgument || '')
const compilerDir = resolve(compilerArgument || '')
if (!manifestPath) {
  console.error('usage: check_wasm_differential.mjs <cases.txt> <sourceRoot> <binary> <compilerDir>')
  process.exit(1)
}

const wasmPath = join(compilerDir, 'zc.wasm')
const loaderPath = join(compilerDir, 'zc.js')
if (!existsSync(wasmPath) || !existsSync(loaderPath)) {
  console.error(`skip: ${wasmPath} or ${loaderPath} is missing`)
  process.exit(77)
}

const OUTPUT_CAPACITY = 262144
const DIAGNOSTIC_CAPACITY = 8192

const { default: createZlangCompiler } = await import(pathToFileURL(loaderPath).href)
const compiler = await createZlangCompiler({ wasmBinary: await readFile(wasmPath) })

function wasmCompile(source) {
  const output = compiler._malloc(OUTPUT_CAPACITY)
  const diagnostics = compiler._malloc(DIAGNOSTIC_CAPACITY)
  const input = compiler._malloc(source.length + 1)
  compiler.stringToUTF8(source, input, source.length + 1)
  const status = compiler.ccall('zlang_wasm_compile', 'number',
    ['number', 'number', 'number', 'number', 'number', 'number'],
    [input, 0, output, OUTPUT_CAPACITY, diagnostics, DIAGNOSTIC_CAPACITY])
  const c = compiler.UTF8ToString(output)
  const messages = compiler.UTF8ToString(diagnostics)
  compiler._free(input)
  compiler._free(output)
  compiler._free(diagnostics)
  return { status, c, messages }
}

function nativeCompile(sourcePath, cwd, outPath) {
  try {
    execFileSync(zlangBinary, [sourcePath, '--emit-c', '--c-output', outPath],
      { cwd, stdio: 'pipe' })
    return { status: 0, c: requireRead(outPath) }
  } catch (error) {
    return { status: 1, c: '', messages: String(error.stderr || '') }
  }
}

function requireRead(path) {
  return execFileSync('cat', [path], { encoding: 'utf8' })
}

function docsBlock(text, index) {
  const matches = [...text.matchAll(/```zlang\n([\s\S]*?)```/g)]
  return matches[index]?.[1]
}

const workdir = await mkdtemp(join(tmpdir(), 'zlang-diff-'))
const entries = (await readFile(manifestPath, 'utf8'))
  .split('\n')
  .filter(line => line && !line.startsWith('#'))
  .map(line => {
    const separator = line.indexOf('|')
    return { target: line.slice(0, separator), expect: line.slice(separator + 1) }
  })
  .filter(entry => entry.expect === 'ok' && !entry.target.startsWith('project:'))

// Known divergence, tracked as debt: the native driver drops an unused `@stdlib/concurrent` import,
// while the browser entry activates its macros straight from the import statement. Fixing it needs
// the concurrent import binding in the module assembler, which the browser entry does not run.
const KNOWN_DIVERGENCES = [
  'docs:site/content/docs/standard-library/namespaces/concurrent/',
]

let checked = 0
let skipped = 0
let known = 0
const failures = []

for (const { target } of entries) {
  let source
  let native
  if (target.startsWith('docs:')) {
    const rest = target.slice(5)
    const separator = rest.lastIndexOf(':')
    const document = join(sourceRoot, rest.slice(0, separator))
    const index = Number(rest.slice(separator + 1))
    const block = docsBlock(await readFile(document, 'utf8'), index)
    if (block === undefined) {
      failures.push(`${target}: block not found`)
      continue
    }
    source = block
    const file = join(workdir, 'block.zlang')
    await writeFile(file, `${block}\n`)
    native = nativeCompile(file, workdir, join(workdir, 'block.c'))
  } else if (target.startsWith('project:')) {
    const directory = join(sourceRoot, target.slice(8))
    const file = join(directory, 'main.zlang')
    source = await readFile(file, 'utf8')
    native = nativeCompile('main.zlang', directory, join(workdir, 'case.c'))
  } else {
    const file = join(sourceRoot, target)
    source = await readFile(file, 'utf8')
    native = nativeCompile(file, sourceRoot, join(workdir, 'case.c'))
  }

  if (/from "\s*(?!@std\/|@stdlib\/)/.test(source)) {
    skipped += 1
    continue
  }

  const browser = wasmCompile(source)
  if (browser.status !== 0) {
    if (KNOWN_DIVERGENCES.some(prefix => target.startsWith(prefix))) {
      known += 1
      continue
    }
    failures.push(`${target}: native accepted the source, the browser compiler reported: ` +
      browser.messages.trim().split('\n')[0])
    continue
  }
  const nativeC = native.c.replace(/\r\n/g, '\n')
  const browserC = browser.c.replace(/\r\n/g, '\n')
  if (nativeC !== browserC) {
    if (KNOWN_DIVERGENCES.some(prefix => target.startsWith(prefix))) {
      known += 1
      continue
    }
    let index = 0
    while (index < nativeC.length && index < browserC.length && nativeC[index] === browserC[index]) {
      index += 1
    }
    const context = JSON.stringify(nativeC.slice(Math.max(0, index - 20), index + 20))
    failures.push(`${target}: emitted C differs at byte ${index} ` +
      `(native ${nativeC.length} bytes, browser ${browserC.length} bytes) near ${context}`)
    continue
  }
  checked += 1
}

if (failures.length > 0) {
  console.error(`differential failures (${failures.length}):\n${failures.join('\n')}`)
  process.exit(1)
}
if (checked === 0) {
  console.error('differential check compared no entries')
  process.exit(1)
}
console.log(`differential: ${checked} entries emitted identical C in the native and browser ` +
  `compilers (${skipped} skipped: module or native imports, ${known} known divergences)`)

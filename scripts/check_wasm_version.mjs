/**
 * Checks that the site, the CMake project and the shipped browser compiler agree on the language
 * version. Run with `node scripts/check_wasm_version.mjs`; it exits 77 (skip) when the artifact or
 * node is missing.
 */

import { existsSync } from 'node:fs'
import { readFile } from 'node:fs/promises'
import { pathToFileURL } from 'node:url'
import { resolve } from 'node:path'

const root = resolve(import.meta.dirname, '..')
const versionFile = resolve(root, 'cmake/ZlangVersion.cmake')
const wasmFile = resolve(root, 'site/public/compiler/zc.wasm')
const loaderFile = resolve(root, 'site/public/compiler/zc.js')

if (!existsSync(wasmFile) || !existsSync(loaderFile)) {
  console.error(`skip: ${wasmFile} is missing; run tools/wasm/build-zc-wasm.sh`)
  process.exit(77)
}

const cmakeVersion = (await readFile(versionFile, 'utf8'))
  .match(/set\(ZLANG_LANGUAGE_VERSION ([^)]+)\)/)?.[1]
if (!cmakeVersion) {
  console.error(`cannot read ZLANG_LANGUAGE_VERSION from ${versionFile}`)
  process.exit(1)
}

const { default: createZlangCompiler } = await import(pathToFileURL(loaderFile).href)
const compiler = await createZlangCompiler({ wasmBinary: await readFile(wasmFile) })
const artifactVersion = compiler.version()

/* The site reads its language version from cmake/ZlangVersion.cmake at build time, so only the
   shipped artifact can drift. */
const problems = []
if (artifactVersion !== cmakeVersion) {
  problems.push(`zc.wasm was built from ${artifactVersion}, cmake says ${cmakeVersion}; ` +
    'rebuild with tools/wasm/build-zc-wasm.sh')
}

if (problems.length > 0) {
  console.error(`version mismatch: ${problems.join('; ')}`)
  process.exit(1)
}
console.log(`version: zc.wasm reports ${artifactVersion}, matching cmake ${cmakeVersion}`)

/**
 * Headless browser smoke test for the built documentation site.
 *
 * Serves `.output/public` from a throwaway static server, drives the playground in headless Chrome
 * over the DevTools protocol, and checks three scenarios: a program that runs, a snippet without
 * `main` that shows the generated C, and a diagnostic that reaches the UI.
 *
 * Only `node` and a Chrome binary are required. No test framework and no npm dependency.
 *
 * Usage: node scripts/check_site.mjs [--site <dir>] [--chrome <path>] [--timeout <ms>]
 */

import { spawn } from 'node:child_process'
import { createServer } from 'node:http'
import { existsSync, mkdtempSync, readFileSync, rmSync, statSync } from 'node:fs'
import { readFile } from 'node:fs/promises'
import { tmpdir } from 'node:os'
import { extname, join, normalize, resolve } from 'node:path'

const arguments_ = process.argv.slice(2)
function argument(name, fallback) {
  const index = arguments_.indexOf(name)
  return index === -1 ? fallback : arguments_[index + 1]
}

const siteDirectory = resolve(argument('--site', 'site/.output/public'))
const timeoutMs = Number(argument('--timeout', '180000'))
const chromeCandidates = [
  argument('--chrome', ''),
  process.env.CHROME_PATH || '',
  'google-chrome',
  'chromium',
  'chromium-browser',
  '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
].filter(Boolean)

const MIME = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.mjs': 'text/javascript; charset=utf-8',
  '.json': 'application/json',
  '.wasm': 'application/wasm',
  '.css': 'text/css; charset=utf-8',
  '.svg': 'image/svg+xml',
  '.png': 'image/png',
  '.gz': 'application/gzip',
  '.tar': 'application/x-tar',
  '.txt': 'text/plain; charset=utf-8',
}

function fail(message) {
  console.error(`site smoke: ${message}`)
  process.exit(1)
}

if (!existsSync(siteDirectory)) {
  fail(`${siteDirectory} does not exist; run "cd site && yarn build" first`)
}

function serve(directory) {
  const server = createServer((request, response) => {
    const path = decodeURIComponent(new URL(request.url, 'http://localhost').pathname)
    const candidates = [join(directory, normalize(path)), join(directory, normalize(path), 'index.html')]
    for (const candidate of candidates) {
      if (existsSync(candidate) && statSync(candidate).isFile()) {
        response.writeHead(200, {
          'content-type': MIME[extname(candidate)] || 'application/octet-stream',
          'content-length': statSync(candidate).size,
        })
        response.end(readFileSync(candidate))
        return
      }
    }
    response.writeHead(404, { 'content-type': 'text/plain' })
    response.end('not found')
  })
  return new Promise(ready => server.listen(0, '127.0.0.1', () => ready(server)))
}

async function launchChrome(profile) {
  for (const candidate of chromeCandidates) {
    const child = spawn(candidate, [
      '--headless=new',
      '--no-sandbox',
      '--disable-gpu',
      '--disable-dev-shm-usage',
      '--remote-debugging-port=0',
      `--user-data-dir=${profile}`,
      'about:blank',
    ], { stdio: 'ignore' })
    const portFile = join(profile, 'DevToolsActivePort')
    for (let attempt = 0; attempt < 100; attempt += 1) {
      if (child.exitCode !== null) break
      if (existsSync(portFile)) {
        const [port] = readFileSync(portFile, 'utf8').split('\n')
        if (port) return { child, port: Number(port) }
      }
      await new Promise(done => setTimeout(done, 100))
    }
    child.kill('SIGKILL')
  }
  return null
}

function connect(port) {
  let id = 0
  const pending = new Map()
  const listeners = []
  let socket

  const send = (method, params = {}) => new Promise((done, reject) => {
    const current = ++id
    pending.set(current, { done, reject })
    socket.send(JSON.stringify({ id: current, method, params }))
  })

  const evaluate = async expression => {
    const reply = await send('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true })
    return reply.result?.result?.value
  }

  return {
    send,
    evaluate,
    async open(webSocketUrl) {
      socket = new WebSocket(webSocketUrl)
      await new Promise((done, reject) => {
        socket.addEventListener('open', done, { once: true })
        socket.addEventListener('error', reject, { once: true })
      })
      socket.addEventListener('message', event => {
        const message = JSON.parse(event.data)
        if (message.id && pending.has(message.id)) {
          const { done, reject } = pending.get(message.id)
          pending.delete(message.id)
          if (message.error) reject(new Error(message.error.message))
          else done(message)
          return
        }
        for (const listener of listeners) listener(message)
      })
      await send('Page.enable')
      await send('Runtime.enable')
    },
    onMessage(listener) {
      listeners.push(listener)
    },
    close() {
      socket?.close()
    },
  }
}

async function pickTarget(port, deadline) {
  while (Date.now() < deadline) {
    const targets = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json()
    const page = targets.find(target => target.type === 'page')
    if (page) return page
    await new Promise(done => setTimeout(done, 200))
  }
  fail('Chrome exposed no page target')
}

async function replaceEditorText(client, text) {
  await client.evaluate(`document.querySelector('.cm-content')?.focus()`)
  await client.send('Input.dispatchKeyEvent',
    { type: 'keyDown', modifiers: 2, key: 'a', code: 'KeyA', windowsVirtualKeyCode: 65 })
  await client.send('Input.dispatchKeyEvent',
    { type: 'keyUp', modifiers: 2, key: 'a', code: 'KeyA', windowsVirtualKeyCode: 65 })
  await client.send('Input.insertText', { text })
  await new Promise(done => setTimeout(done, 300))
}

async function clickRun(client) {
  await client.evaluate(
    `[...document.querySelectorAll('button')].find(b => b.textContent.trim() === 'Run')?.click()`)
}

async function waitForResult(client, deadline) {
  let state = { output: '', error: '', note: '', running: true }
  while (Date.now() < deadline) {
    state = await client.evaluate(`(() => {
      const error = document.querySelector('.text-red-700')?.textContent ?? ''
      const output = document.querySelector('.playground-output')?.textContent ?? ''
      const note = [...document.querySelectorAll('p')]
        .find(node => node.textContent.includes('no main function'))?.textContent ?? ''
      const running = document.body.textContent.includes('Building…') ||
        document.body.textContent.includes('Compiling...')
      return { output, error, note, running }
    })()`)
    if (!state.running && (state.output || state.error)) return state
    await new Promise(done => setTimeout(done, 1000))
  }
  return state
}

const server = await serve(siteDirectory)
const port = server.address().port
const base = `http://127.0.0.1:${port}`
const profile = mkdtempSync(join(tmpdir(), 'zlang-site-'))
const chrome = await launchChrome(profile)
if (!chrome) fail(`no Chrome binary found (tried ${chromeCandidates.join(', ')})`)

const client = connect(chrome.port)
let failures = 0

try {
  const page = await pickTarget(chrome.port, Date.now() + 30000)
  await client.open(page.webSocketDebuggerUrl)
  await client.send('Page.navigate', { url: `${base}/playground/` })
  await new Promise(done => setTimeout(done, 4000))

  const scenarios = [
    {
      name: 'runs a program',
      source: 'import { write } from "@std/io";\n\n' +
        'function main(): clone int32 {\n    write("site smoke ok");\n    return 0;\n}\n',
      check: state => state.output.includes('site smoke ok'),
      describe: state => `output=${JSON.stringify(state.output.slice(0, 120))} ` +
        `error=${JSON.stringify(state.error.slice(0, 160))}`,
    },
    {
      name: 'reports a diagnostic',
      source: 'function main(): clone int32 {\n    return "text";\n}\n',
      check: state => /error\[ZLANG\d{4}\]/.test(state.error),
      describe: state => `error=${JSON.stringify(state.error.slice(0, 160))}`,
    },
    {
      name: 'shows the C of a library snippet',
      source: 'function readable(clone int32 value): clone int32 {\n    return value + 1;\n}\n',
      check: state => state.note.includes('no main') && state.output.includes('#include'),
      describe: state => `note=${JSON.stringify(state.note.slice(0, 80))} ` +
        `output=${JSON.stringify(state.output.slice(0, 80))}`,
    },
  ]

  scenarios.push({
    name: 'opens a permalink',
    permalink: 'function main(): clone int32 {\n    return 7;\n}\n',
    check: state => state.output === '' && state.error === '' && state.note === '',
    describe: state => `error=${JSON.stringify(state.error.slice(0, 120))}`,
  })

  for (const scenario of scenarios) {
    const target = scenario.permalink
      ? `${base}/playground/?code=${Buffer.from(scenario.permalink, 'utf8')
          .toString('base64').replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '')}`
      : `${base}/playground/`
    await client.send('Page.navigate', { url: target })
    await new Promise(done => setTimeout(done, 2500))
    if (scenario.source) await replaceEditorText(client, scenario.source)
    if (scenario.permalink) {
      const loaded = await client.evaluate(
        `document.querySelector('.cm-content')?.textContent ?? ''`)
      if (!loaded.includes('return 7')) {
        failures += 1
        console.error(`site smoke: FAILED — ${scenario.name}: the editor did not load the snippet`)
        continue
      }
      const shared = await client.evaluate(`location.search.includes('code=')`)
      if (!shared) {
        failures += 1
        console.error(`site smoke: FAILED — ${scenario.name}: the URL lost its permalink`)
        continue
      }
      console.log(`site smoke: ok — ${scenario.name}`)
      continue
    }
    await clickRun(client)
    const state = await waitForResult(client, Date.now() + timeoutMs)
    if (scenario.check(state)) {
      console.log(`site smoke: ok — ${scenario.name}`)
    } else {
      failures += 1
      console.error(`site smoke: FAILED — ${scenario.name}: ${scenario.describe(state)}`)
    }
  }
  /* The docs code blocks link to the playground, so a reader can open any example there. The page
     hydrates after the first paint, so the anchor is looked for a few times before giving up. */
  const pages = ['/docs/specification/functions/', '/docs/language/ownership/']
  let link = ''
  for (const page of pages) {
    await client.send('Page.navigate', { url: `${base}${page}` })
    for (let attempt = 0; attempt < 8; attempt += 1) {
      await new Promise(done => setTimeout(done, 600))
      link = await client.evaluate(
        `(() => {
           const anchor = [...document.querySelectorAll('a')].find(node =>
             (node.getAttribute('aria-label') ?? '').includes('playground'))
           return anchor ? anchor.getAttribute('href') ?? '' : ''
         })()`)
      if (link.includes('/playground?code=')) break
    }
    if (link.includes('/playground?code=')) break
  }
  if (link.includes('/playground?code=')) {
    await client.send('Page.navigate', { url: `${base}${link.replace(/^\/playground/, '/playground/')}` })
    let loaded = ''
    let keptQuery = false
    for (let attempt = 0; attempt < 6; attempt += 1) {
      await new Promise(done => setTimeout(done, 700))
      loaded = await client.evaluate(`document.querySelector('.cm-content')?.textContent ?? ''`)
      keptQuery = await client.evaluate(`location.search.includes('code=')`)
      if (loaded.trim().length > 0 && keptQuery) break
    }
    if (loaded.trim().length > 0 && keptQuery) {
      console.log('site smoke: ok — a docs example opens in the playground')
    } else {
      failures += 1
      console.error(`site smoke: FAILED — the playground link did not load the example ` +
        `(${JSON.stringify(loaded.slice(0, 80))}, query=${keptQuery})`)
    }
  } else {
    failures += 1
    console.error(`site smoke: FAILED — no playground link on the docs page (${JSON.stringify(link)})`)
  }
} finally {
  client.close()
  chrome.child.kill('SIGKILL')
  server.close()
  rmSync(profile, { recursive: true, force: true })
}

if (failures > 0) {
  process.exit(1)
}
console.log('site smoke: playground runs, reports diagnostics and shows generated C')

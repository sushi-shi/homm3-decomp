// What the tests of the browser build share: a headless Chromium driven through
// the DevTools protocol, and the file system of the page in it.
import { spawn, spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, promises as fs } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const source = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');

// The test's arguments, "--name value" each, over these.
export function options(defaults) {
  const values = { python: 'python3', ...defaults };
  // An empty value may arrive as no argument at all.
  const args = process.argv.slice(2);
  for (let i = 0; i < args.length; i++) {
    const name = args[i].replace(/^--/, '');
    const next = args[i + 1];
    if (next === undefined || next.startsWith('--')) {
      values[name] = '';
    } else {
      values[name] = next;
      i++;
    }
  }
  return values;
}

export const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
export const log = (...parts) => console.log('[browser]', ...parts);

// --- The DevTools protocol -------------------------------------------------

export class Session {
  constructor(socket, id) {
    this.socket = socket;
    this.id = id;
  }

  static async connect(url) {
    const socket = new WebSocket(url);
    await new Promise((resolve, reject) => {
      socket.onopen = resolve;
      socket.onerror = () => reject(new Error(`cannot connect to ${url}`));
    });
    socket.next = 1;
    socket.waiting = new Map();
    socket.listeners = [];
    socket.onmessage = (event) => {
      const message = JSON.parse(event.data);
      if (message.id && socket.waiting.has(message.id)) {
        const { resolve, reject } = socket.waiting.get(message.id);
        socket.waiting.delete(message.id);
        if (message.error) reject(new Error(`${message.error.message} ${message.error.data || ''}`));
        else resolve(message.result);
      } else if (message.method) {
        for (const listener of socket.listeners) listener(message);
      }
    };
    return new Session(socket, undefined);
  }

  send(method, params = {}, timeoutMs = 120 * 1000) {
    const id = this.socket.next++;
    const message = { id, method, params };
    if (this.id) message.sessionId = this.id;
    this.socket.send(JSON.stringify(message));
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        this.socket.waiting.delete(id);
        reject(new Error(`no answer to ${method} ${JSON.stringify(params).slice(0, 200)}`));
      }, timeoutMs);
      this.socket.waiting.set(id, {
        resolve: (value) => { clearTimeout(timer); resolve(value); },
        reject: (error) => { clearTimeout(timer); reject(error); },
      });
    });
  }

  on(method, listener) {
    const hears = (message) => {
      if (message.method === method && message.sessionId === this.id) listener(message.params);
    };
    hears.listener = listener;
    this.socket.listeners.push(hears);
  }

  off(listener) {
    this.socket.listeners = this.socket.listeners.filter((hears) => hears.listener !== listener);
  }

  async evaluate(expression) {
    const reply = await this.send('Runtime.evaluate', { expression, returnByValue: true, awaitPromise: true });
    if (reply.exceptionDetails) {
      throw new Error(`page: ${reply.exceptionDetails.exception?.description || reply.exceptionDetails.text}`);
    }
    return reply.result.value;
  }
}

export async function launch(chromium, profile) {
  mkdirSync(profile, { recursive: true });
  const browser = spawn(chromium, [
    '--headless=new', '--no-sandbox', '--no-first-run', '--no-default-browser-check',
    `--user-data-dir=${profile}`, '--remote-debugging-port=0',
    '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--mute-audio',
    '--disable-background-timer-throttling', '--disable-renderer-backgrounding',
    '--disable-backgrounding-occluded-windows', '--window-size=1280,1024',
    'about:blank',
  ], { stdio: ['ignore', 'ignore', 'pipe'] });
  let errors = '';
  browser.stderr.on('data', (chunk) => { errors = (errors + chunk).slice(-4000); });
  const portFile = path.join(profile, 'DevToolsActivePort');
  for (let i = 0; !existsSync(portFile); i++) {
    if (browser.exitCode !== null || i > 300) throw new Error(`Chromium did not start:\n${errors}`);
    await sleep(100);
  }
  const [port, socketPath] = (await fs.readFile(portFile, 'utf8')).trim().split('\n');
  const root = await Session.connect(`ws://127.0.0.1:${port}${socketPath}`);
  const { targetInfos } = await root.send('Target.getTargets');
  const page = targetInfos.find((target) => target.type === 'page');
  return { browser, root, session: await attach(root, page.targetId), attach: (targetId) => attach(root, targetId) };
}

// A session with a tab of the browser.
async function attach(root, targetId) {
  const { sessionId } = await root.send('Target.attachToTarget', { targetId, flatten: true });
  const session = new Session(root.socket, sessionId);
  await session.send('Page.enable');
  await session.send('Runtime.enable');
  session.on('Runtime.consoleAPICalled', (event) => {
    const text = event.args.map((arg) => arg.value ?? arg.description ?? '').join(' ');
    if (event.type === 'error' || event.type === 'warning' || /\[homm3\]/.test(text)) log('page:', text);
  });
  session.on('Runtime.exceptionThrown', (event) => {
    log('page exception:', event.exceptionDetails.exception?.description || event.exceptionDetails.text);
  });
  return session;
}

// --- The page ------------------------------------------------------------

export async function waitFor(session, states, timeoutMs) {
  const until = Date.now() + timeoutMs;
  let last = '';
  for (;;) {
    const now = await session.evaluate(
      'window.homm3 ? JSON.stringify({ state: homm3.state, status: homm3.status, ' +
      'mb: Module.H3DATA ? Math.round(Module.H3DATA.fetched / 1048576) : 0 }) : null');
    const state = now ? JSON.parse(now) : { state: 'loading' };
    if (states.includes(state.state)) return state;
    if (state.state === 'failed') {
      throw new Error(`the page failed:\n${await session.evaluate(
        'document.getElementById("problem").textContent')}`);
    }
    if (Date.now() > until) throw new Error(`the page is still ${state.state} after ${timeoutMs / 1000} s`);
    const report = `${state.state}, ${state.mb} MB of data read`;
    if (report !== last && state.state === 'running') {
      log(report);
      last = report;
    }
    await sleep(1000);
  }
}

// Whether the page meets the condition within a minute.
export async function until(session, condition) {
  for (let i = 0; i < 600; i++) {
    if (await session.evaluate(condition)) return true;
    await sleep(100);
  }
  return false;
}

// Every file under folder of the page's file system, as { path: Buffer }.
export async function copyOut(session, folder) {
  const files = await session.evaluate(`(() => {
    const found = [];
    const walk = (dir) => {
      let names;
      try { names = Module.FS.readdir(dir); } catch (error) { return; }
      for (const name of names) {
        if (name === '.' || name === '..') continue;
        const at = dir + '/' + name;
        if (Module.FS.isDir(Module.FS.stat(at).mode)) walk(at); else found.push(at);
      }
    };
    walk(${JSON.stringify(folder)});
    return found;
  })()`);
  const result = {};
  for (const file of files) result[file.slice(folder.length + 1)] = await readFile(session, file);
  return result;
}

// A file of the page's file system, in pieces: the DevTools socket drops
// messages of more than a few megabytes.
export async function readFile(session, file) {
  const size = await session.evaluate(`Module.FS.stat(${JSON.stringify(file)}).size`);
  const parts = [];
  const step = 1024 * 1024;
  for (let at = 0; at < size || (at === 0 && size === 0); at += step) {
    const base64 = await session.evaluate(`(() => {
      const stream = Module.FS.open(${JSON.stringify(file)}, 'r');
      const bytes = new Uint8Array(Math.min(${step}, ${size} - ${at}));
      Module.FS.read(stream, bytes, 0, bytes.length, ${at});
      Module.FS.close(stream);
      let text = '';
      for (let i = 0; i < bytes.length; i += 0x8000) {
        text += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
      }
      return btoa(text);
    })()`);
    parts.push(Buffer.from(base64, 'base64'));
    if (size === 0) break;
  }
  return Buffer.concat(parts);
}

export async function save(files, folder) {
  for (const [name, bytes] of Object.entries(files)) {
    const file = path.join(folder, name);
    await fs.mkdir(path.dirname(file), { recursive: true });
    await fs.writeFile(file, bytes);
  }
}

// Puts the installed game beside the pages in the folder output, as links.
export function linkGame(python, output, game, ...more) {
  const packaged = spawnSync(python, [path.join(source, 'tools/package_web_data.py'),
    '--game-data', game, '--output', output, '--link', ...more], { stdio: 'inherit' });
  if (packaged.status !== 0) throw new Error('tools/package_web_data.py failed');
}

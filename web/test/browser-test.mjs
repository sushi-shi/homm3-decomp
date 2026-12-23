#!/usr/bin/env node
// The browser build's test (tests/posix/CMakeLists.txt): the page of the
// build in a headless Chromium, through the DevTools protocol.
//
//     node web/test/browser-test.mjs --page DIR --data HOMM3_DATA --chromium PATH
//         --replays tests/posix/replay --work DIR [--reference LINUX_GAMEPLAY_DIR]
//         [--languages HOMM3_LANGUAGES] [--python python3] [--only new-game,load-game,input]
//
// 1. new-game: new-game.replay on an empty player folder, with the data
//    packaged as links by tools/package_web_data.py and served by
//    web/serve.mjs. The page writes the screenshots and the sound to its
//    file system; the test copies them out with the player folder.
// 2. load-game: the page loaded again in the same browser, with
//    load-game.replay: the save of the first run must be back from
//    IndexedDB, and loading it must show the same as on Linux.
// 3. folder: load-game.replay again, on the same page without packaged
//    data, given the installation as the folder the player chose (the
//    files a webkitdirectory input yields), read through File objects.
// 4. languages: the replay of the Linux build's language test (languages.cmake)
//    with one Latin, one Russian and one Chinese pack, given in the three ways
//    a player has. After each, a map with its texts, a saved game whose name
//    has the language's letters, and that game loaded. Then all packs of a folder, through which the button of
//    System Options goes. In English neither the texts and pictures of a pack
//    (lang.lod) nor its maps may be read.
// 5. added-packs: packs added by a click on the page's button, offered again
//    at the next visit, and a browser that cannot remember their folder.
// 6. input: the page loaded again without a replay. A click on Start, then
//    real pointer clicks on the scaled canvas and a key press, as a player
//    would, with the game's screen read after each.
//
// With --reference (the Linux build's tests/gameplay folder, after its
// gameplay test, with tests/languages beside it), every screenshot and saved
// game must equal that run's, byte for byte.
// The sound is compared too and reported; it may differ (docs/porting.md says
// why). Without data or a browser the test
// says "skipped:" and passes.
import { spawn, spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, promises as fs, rmSync, symlinkSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { serve } from '../serve.mjs';

const here = path.dirname(fileURLToPath(import.meta.url));
const source = path.resolve(here, '../..');

function options() {
  const values = { python: 'python3', only: 'new-game,load-game,folder,languages,added-packs,input,timing' };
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

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
const log = (...parts) => console.log('[browser]', ...parts);

// --- The DevTools protocol -------------------------------------------------

class Session {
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
    this.socket.listeners.push((message) => {
      if (message.method === method && message.sessionId === this.id) listener(message.params);
    });
  }

  async evaluate(expression) {
    const reply = await this.send('Runtime.evaluate', { expression, returnByValue: true, awaitPromise: true });
    if (reply.exceptionDetails) {
      throw new Error(`page: ${reply.exceptionDetails.exception?.description || reply.exceptionDetails.text}`);
    }
    return reply.result.value;
  }
}

async function launch(chromium, profile) {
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
  const { sessionId } = await root.send('Target.attachToTarget', { targetId: page.targetId, flatten: true });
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
  return { browser, session };
}

// --- The page ------------------------------------------------------------

async function waitFor(session, states, timeoutMs) {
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
async function until(session, condition) {
  for (let i = 0; i < 600; i++) {
    if (await session.evaluate(condition)) return true;
    await sleep(100);
  }
  return false;
}

// Every file under folder of the page's file system, as { path: Buffer }.
async function copyOut(session, folder) {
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
async function readFile(session, file) {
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

async function save(files, folder) {
  for (const [name, bytes] of Object.entries(files)) {
    const file = path.join(folder, name);
    await fs.mkdir(path.dirname(file), { recursive: true });
    await fs.writeFile(file, bytes);
  }
}

// The game's screen through Page.homm3_save_screen, as a BMP.
async function screen(session) {
  const ok = await session.evaluate(
    "Module.ccall('homm3_save_screen', 'number', ['string'], ['/input-screen.bmp'])");
  if (!ok) throw new Error('the page could not write the screen');
  return readFile(session, '/input-screen.bmp');
}

// The program's heap and the pieces of the installed game kept beside it.
async function memory(session) {
  return session.evaluate(`'the heap ' + Math.round(HEAP8.length / 1048576) + ' MB, ' +
    Math.round(Module.H3DATA.kept / 1048576) + ' MB of the installed game kept'`);
}

// --- Comparisons ---------------------------------------------------------

// How two 24-bit 800x600 BMPs differ: the number of pixels and their box.
function pixelDifference(first, second) {
  if (first.length !== second.length || first.length < 54) return { pixels: -1 };
  const width = first.readInt32LE(18);
  const height = first.readInt32LE(22);
  let pixels = 0;
  const box = { left: width, top: height, right: -1, bottom: -1 };
  for (let row = 0; row < height; row++) {
    for (let x = 0; x < width; x++) {
      const at = 54 + (row * width + x) * 3;
      if (first[at] !== second[at] || first[at + 1] !== second[at + 1] || first[at + 2] !== second[at + 2]) {
        const y = height - 1 - row;
        pixels++;
        box.left = Math.min(box.left, x);
        box.right = Math.max(box.right, x);
        box.top = Math.min(box.top, y);
        box.bottom = Math.max(box.bottom, y);
      }
    }
  }
  return { pixels, box };
}

const kMustEqual = /\.(bmp|gm1)$/i;

// Compares the files of a browser run with the Linux run's. Returns the
// names of the screenshots and saved games that differ.
async function compare(name, files, referenceFolder, kind) {
  const differing = [];
  if (!existsSync(referenceFolder)) {
    log(`${name}: no reference ${referenceFolder}`);
    return differing;
  }
  const expected = (await fs.readdir(referenceFolder, { recursive: true, withFileTypes: true }))
    .filter((entry) => entry.isFile())
    .map((entry) => path.relative(referenceFolder, path.join(entry.parentPath, entry.name)));
  for (const file of expected.sort()) {
    const reference = await fs.readFile(path.join(referenceFolder, file));
    const ours = files[file];
    if (!ours) {
      log(`${name}: ${kind} ${file} is missing`);
      if (kMustEqual.test(file)) differing.push(file);
      continue;
    }
    if (Buffer.compare(reference, ours) === 0) {
      log(`${name}: ${kind} ${file} identical to Linux (${ours.length} bytes)`);
      continue;
    }
    if (file.endsWith('.bmp')) {
      const { pixels, box } = pixelDifference(reference, ours);
      log(`${name}: ${kind} ${file} DIFFERS from Linux: ${pixels} pixels` +
        (pixels > 0 ? ` in ${box.left},${box.top} to ${box.right},${box.bottom}` : ''));
      differing.push(file);
    } else {
      let first = 0;
      while (first < Math.min(reference.length, ours.length) && reference[first] === ours[first]) first++;
      log(`${name}: ${kind} ${file} differs from Linux (${ours.length} bytes against ` +
        `${reference.length}, first at byte ${first})`);
      if (kMustEqual.test(file)) differing.push(file);
    }
  }
  return differing;
}

// --- The runs --------------------------------------------------------------

// Plays a replay in the page at base. With folder, the page has no packaged
// data and gets that folder as the player's choice of installation.
// packs is a folder of language packs that the player adds before that.
async function replay(session, base, name, replayFile, work, folder, packs) {
  log(`${name}: ${path.basename(replayFile)}${folder ? ' on a chosen folder' : ''}`);
  const started = Date.now();
  await session.send('Page.navigate', { url: `${base}/heroes3.html?replay=replays/${path.basename(replayFile)}` });
  if (folder) {
    await waitFor(session, ['ready'], 120 * 1000);
    // What <input webkitdirectory> gives when the player picks the folder.
    const { root } = await session.send('DOM.getDocument');
    const choose = async (selector, chosen) => {
      const { nodeId } = await session.send('DOM.querySelector', { nodeId: root.nodeId, selector });
      await session.send('DOM.setFileInputFiles', { nodeId, files: [chosen] });
    };
    if (packs) {
      await choose('#pack-picker', packs);
      if (!await until(session, 'homm3.languages.length > 0')) {
        throw new Error(`the page found no language packs in ${packs}`);
      }
    }
    await choose('#picker', folder);
  }
  const end = await waitFor(session, ['exited'], 40 * 60 * 1000);
  const seconds = ((Date.now() - started) / 1000).toFixed(0);
  log(`${name}: the game ended with status ${end.status} after ${seconds} s, ${end.mb} MB of data read`);
  log(`${name}: ${await memory(session)}`);
  const shots = await copyOut(session, '/shots');
  const user = await copyOut(session, '/user');
  await save(shots, path.join(work, name, 'shots'));
  await save(user, path.join(work, name, 'user'));
  const output = await session.evaluate('homm3.output.join("\\n")');
  await fs.writeFile(path.join(work, name, 'output.txt'), output + '\n');
  // What was read of each language pack: its archive, its maps, and the rest,
  // which is its settings and its messages.
  const languages = JSON.parse(await session.evaluate(`JSON.stringify(homm3.languages.map((language) => {
    const folder = 'languages/' + language + '/';
    const read = { language, archive: 0, maps: 0, rest: 0 };
    for (const { source, fetched } of Module.H3DATA.files) {
      if (!source.path.startsWith(folder)) continue;
      const file = source.path.slice(folder.length).toLowerCase();
      read[file === 'lang.lod' ? 'archive' : file.startsWith('maps/') ? 'maps' : 'rest'] += fetched;
    }
    return read;
  }))`));
  for (const { language, archive, maps, rest } of languages) {
    log(`${name}: pack ${language}: read ${archive} bytes of lang.lod, ${maps} of its maps, ${rest} of the rest`);
  }
  return { status: end.status, shots, user, languages };
}

// The language packs of a folder: [{ language, codepage }].
async function packsOf(folder) {
  const packs = [];
  for (const language of (await fs.readdir(folder)).sort()) {
    const settings = await fs.readFile(path.join(folder, language, 'pack.ini'), 'latin1').catch(() => '');
    const codepage = /^codepage=(\d+)/m.exec(settings);
    if (codepage) packs.push({ language, codepage: Number(codepage[1]) });
  }
  return packs;
}

// Loads the only saved game, as tests/posix/maps.py does.
const kLoad = `2000 click 400 300
+1000 click 400 300
+1000 click 400 300
+1000 click 400 300
+3000 click 640 180
+2000 click 640 75
+3000 shot saves
+200 click 500 550
+8000 shot loaded
+1000 exit 0
`;

// Some pixels of the credits are whatever the memory held (languages.cmake).
const kCredits = '37-credits.bmp';

// packageSite(name, game, folder): the page with an installation and these
// packs as packaged data; returns its address.
async function languagesTest(session, base, option, work, packageSite) {
  const failures = [];
  const packs = await packsOf(option.languages);
  const linux = option.reference ? path.resolve(option.reference, '../languages') : '';
  const [start, end] = await Promise.all(['language-start.replay', 'language-end.replay']
    .map((name) => fs.readFile(path.join(option.replays, name), 'utf8')));
  const press = (number) => `+500 click 514 309\n+1500 shot 06-language-${number}\n`;
  const emptyPlayerFolder = async () => {
    await session.send('Page.navigate', { url: 'about:blank' });
    await session.send('Storage.clearDataForOrigin', { origin: base, storageTypes: 'indexeddb' });
  };
  const run = async (name, text, folder, added, address, again) => {
    const file = path.join(work, 'site', 'replays', `${name}.replay`);
    await fs.writeFile(file, text);
    if (!again) await emptyPlayerFolder();
    const result = await replay(session, address, name, file, work, folder, added);
    if (result.status !== 0) failures.push(`${name} ended with ${result.status}`);
    return result;
  };
  const check = async (name, result, reference) => {
    if (!linux) return;
    const differing = await compare(name, result.shots, path.join(linux, reference, 'shots'), 'screenshot');
    failures.push(...differing.filter((file) => file !== kCredits).map((file) => `${name}: ${file} differs from Linux`));
  };
  // Each pack alone in a folder, as in the Linux test.
  const alone = async (language) => {
    const folder = path.join(work, 'packs', language);
    await fs.cp(path.join(option.languages, language), path.join(folder, language), { recursive: true });
    return folder;
  };
  const text = start + press(1) + end;
  const find = (pages) => packs.find(({ codepage }) => pages.includes(codepage));
  const kinds = [
    ['Latin', [1252, 1250], async (pack) => [path.resolve(option.data), await alone(pack), `${base}/folder`]],
    ['Russian', [1251], async (pack) => [undefined, undefined, await packageSite('packed', option.data, await alone(pack))]],
    ['Chinese', [936, 950],
      async (pack) => [path.resolve(option.data), path.join(await alone(pack), pack), `${base}/folder`]],
  ];
  for (const [kind, pages, given] of kinds) {
    const pack = find(pages);
    if (!pack) {
      log(`languages: no ${kind} pack in ${option.languages}`);
      continue;
    }
    const result = await run(`language-${pack.language}`, text, ...await given(pack.language));
    const read = result.languages.find(({ language }) => language === pack.language);
    if (!read?.archive || !read.maps) {
      failures.push(`language-${pack.language}: the pack's archive or its maps were not read`);
    }
    await check(`language-${pack.language}`, result, pack.language);
    // The texts of a map in the game, and a saved game whose name has letters
    // of the language, with the map and the settings of the Linux test.
    const maps = linux && path.join(linux, '../language_maps', pack.language);
    if (!maps || !existsSync(path.join(maps, 'user', 'registry.reg'))) {
      log(`languages: no reference ${maps}`);
      continue;
    }
    const inGame = await fs.readFile(path.join(maps, 'input.replay'), 'utf8');
    const settings = await fs.readFile(path.join(maps, 'user', 'registry.reg'), 'base64');
    const name = `map-${pack.language}`;
    const address = await packageSite(name, path.join(maps, 'game'), option.languages);
    await emptyPlayerFolder();
    await session.send('Page.navigate', { url: `${address}/heroes3.html` });
    await waitFor(session, ['ready'], 120 * 1000);
    await session.evaluate(`new Promise((done) => {
      Module.FS.writeFile('/user/registry.reg',
        Uint8Array.from(atob('${settings}'), (letter) => letter.charCodeAt(0)));
      Module.FS.syncfs(false, (error) => done(String(error)));
    })`);
    const played = await run(name, inGame, undefined, undefined, address, true);
    failures.push(...(await compare(name, played.shots, path.join(maps, 'shots'), 'screenshot'))
      .map((file) => `${name}: ${file} differs from Linux`));
    // A byte of the game's name is the character of that number in the page.
    const saved = (await fs.readdir(path.join(maps, 'user', 'GAMES'), 'buffer'))
      .map((file) => `GAMES/${file.toString('latin1')}`);
    const missing = saved.filter((file) => !played.user[file]);
    if (missing.length) failures.push(`${name}: no saved game ${missing}, only ${Object.keys(played.user)}`);
    const loaded = await run(`${name}-load`, kLoad, undefined, undefined, address, true);
    const { pixels } = pixelDifference(loaded.shots['saves.bmp'], loaded.shots['loaded.bmp']);
    log(`${name}: the saved game ${pixels > 100000 ? 'was loaded' : 'WAS NOT LOADED'} at the next visit`);
    if (pixels <= 100000) failures.push(`${name}: the saved game was not loaded`);
  }
  // Every pack of a folder, one press each, and English again.
  let presses = '';
  for (let i = 1; i <= packs.length + 1; i++) presses += press(i);
  const all = await run('languages-all', start + presses + '+10 exit 0\n', path.resolve(option.data),
    path.resolve(option.languages), `${base}/folder`);
  if (all.languages.length !== packs.length) {
    failures.push(`languages-all: ${all.languages.length} of ${packs.length} packs were found`);
  }
  if (linux && existsSync(path.join(linux, 'round', 'shots'))) {
    for (const file of Object.keys(all.shots).filter((name) => name.endsWith('.bmp')).sort()) {
      const expected = await fs.readFile(path.join(linux, 'round', 'shots', file)).catch(() => Buffer.alloc(0));
      const same = Buffer.compare(expected, all.shots[file]) === 0;
      log(`languages-all: screenshot ${file} ${same ? 'identical to' : 'DIFFERS from'} Linux`);
      if (!same) failures.push(`languages-all: ${file} differs from Linux`);
    }
  }
  // In English nothing large is read.
  const unused = await run('languages-unused', start + '+10 exit 0\n', path.resolve(option.data),
    path.resolve(option.languages), `${base}/folder`);
  for (const { language, archive, maps } of unused.languages) {
    if (archive || maps) failures.push(`${language}: the pack was read before it was selected`);
  }
  return failures;
}

// The page's button for a folder of packs, on packaged data without packs. A
// folder of the page's own storage stands for the player's; it has the same
// kind of handle. The next visit offers the folder and reads it on Start.
async function addedPacksTest(session, base, from, language, work) {
  const visit = async () => {
    await session.send('Page.navigate', { url: `${base}/heroes3.html` });
    await waitFor(session, ['ready'], 120 * 1000);
    await until(session, '!document.getElementById("start").hidden');
  };
  const press = async (id) => {
    const box = JSON.parse(await session.evaluate(
      `JSON.stringify(document.getElementById('${id}').getBoundingClientRect())`));
    const at = { x: box.x + box.width / 2, y: box.y + box.height / 2, button: 'left', clickCount: 1 };
    await session.send('Input.dispatchMouseEvent', { type: 'mousePressed', ...at });
    await session.send('Input.dispatchMouseEvent', { type: 'mouseReleased', ...at });
  };
  await visit();
  await session.evaluate(`(async () => {
    const root = await navigator.storage.getDirectory();
    const packs = await root.getDirectoryHandle('packs', { create: true });
    const pack = await packs.getDirectoryHandle('${language}', { create: true });
    for (const name of ['pack.ini', 'lang.lod', 'messages.mo']) {
      const file = await (await pack.getFileHandle(name, { create: true })).createWritable();
      await file.write(await (await fetch('${from}/${language}/' + name)).blob());
      await file.close();
    }
    window.showDirectoryPicker = async () => packs;
  })()`);
  // The page says so when the browser cannot keep the folder, and takes it.
  await session.evaluate(`window.put = IDBObjectStore.prototype.put;
    IDBObjectStore.prototype.put = () => { throw new Error('the test keeps nothing'); }; 0`);
  await press('add');
  const told = await until(session, `homm3.languages.join() === '${language}'
    && document.getElementById('problem').textContent.includes('could not remember')`);
  // Then with storage that takes a second: the page must not show the folder
  // as taken before the browser has it, since the player may leave at once.
  await session.evaluate(`IDBObjectStore.prototype.put = window.put;
    homm3.languages = [];
    const open = IDBFactory.prototype.open;
    IDBFactory.prototype.open = function (...names) {
      const request = open.apply(this, names);
      Object.defineProperty(request, 'onsuccess', {
        set(done) { request.addEventListener('success', () => setTimeout(done, 1000)); } });
      return request;
    }; 0`);
  await press('add');
  const added = await until(session, `homm3.languages.join() === '${language}'`);
  await visit();
  const offered = await session.evaluate('document.getElementById("languages").textContent');
  const shot = await session.send('Page.captureScreenshot', { format: 'png' });
  await fs.writeFile(path.join(work, 'added-packs-page.png'), Buffer.from(shot.data, 'base64'));
  await press('start');
  const started = await until(session, `homm3.state === 'running' && homm3.languages.join() === '${language}'
    && Module.FS.analyzePath('/game/languages/${language}/lang.lod').exists`);
  log(`added-packs: a browser that keeps nothing ${told ? 'is reported' : 'IS NOT REPORTED'}`);
  log(`added-packs: the folder ${added ? 'was taken' : 'WAS NOT TAKEN'}; the next visit says ` +
    `"${offered}" and ${started ? 'started with it' : 'DID NOT START with it'}`);
  return told && added && offered.includes('the folder packs') && started;
}

async function inputTest(session, base, work) {
  log('input: the page without a replay, a click on Start, then real input');
  const folder = path.join(work, 'input');
  await fs.mkdir(folder, { recursive: true });
  await session.send('Page.navigate', { url: `${base}/heroes3.html` });
  await waitFor(session, ['ready'], 120 * 1000);
  const click = async (x, y) => {
    await session.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x, y });
    await session.send('Input.dispatchMouseEvent', { type: 'mousePressed', x, y, button: 'left', clickCount: 1 });
    await sleep(60);
    await session.send('Input.dispatchMouseEvent', { type: 'mouseReleased', x, y, button: 'left', clickCount: 1 });
  };
  for (let i = 0; i < 100; i++) {
    if (await session.evaluate('!document.getElementById("start").hidden')) break;
    await sleep(100);
  }
  const button = await session.evaluate(
    'JSON.stringify(document.getElementById("start").getBoundingClientRect())');
  const start = JSON.parse(button);
  await click(start.x + start.width / 2, start.y + start.height / 2);
  await waitFor(session, ['running'], 10 * 1000);
  const canvas = JSON.parse(await session.evaluate(
    'JSON.stringify(document.getElementById("canvas").getBoundingClientRect())'));
  log(`input: the canvas is ${canvas.width}x${canvas.height} at ${canvas.x},${canvas.y}`);
  // A point of the game's 800x600 screen on the page.
  const at = (x, y) => [canvas.x + (x + 0.5) * canvas.width / 800, canvas.y + (y + 0.5) * canvas.height / 600];
  const capture = async (name) => {
    const shot = await session.send('Page.captureScreenshot', { format: 'png' });
    await fs.writeFile(path.join(folder, `${name}-page.png`), Buffer.from(shot.data, 'base64'));
    const bmp = await screen(session);
    await fs.writeFile(path.join(folder, `${name}.bmp`), bmp);
    return bmp;
  };
  // The intro: a click skips each movie, as in load-game.replay.
  await sleep(4000);
  for (let i = 0; i < 4; i++) {
    await click(...at(400, 300));
    await sleep(1500);
  }
  await sleep(3000);
  const menu = await capture('01-menu');
  await click(...at(640, 75));
  await sleep(2500);
  const newGame = await capture('02-new-game');
  await session.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', key: 'Escape', code: 'Escape', windowsVirtualKeyCode: 27 });
  await sleep(80);
  await session.send('Input.dispatchKeyEvent', { type: 'keyUp', key: 'Escape', code: 'Escape', windowsVirtualKeyCode: 27 });
  await sleep(2500);
  const escaped = await capture('03-escape');
  const clicked = pixelDifference(menu, newGame).pixels;
  const back = pixelDifference(newGame, escaped).pixels;
  log(`input: the click on New Game changed ${clicked} pixels, Escape ${back}`);
  const audio = await session.evaluate('Module.SDL3?.audioContext?.state ?? "none"');
  log(`input: the sound's AudioContext is ${audio}; ${await memory(session)}`);
  return clicked > 20000 && back > 20000 && audio === 'running';
}

// The delays a player meets (docs/porting.md, "Like the original"): clicks
// at the main menu, before and after the game stood still for 50, 200, 1000
// and 5000 ms. The page notes when each press happened; the game's log has
// its answer. steady_clock is performance.now() in a page.
async function timingTest(session, base, work) {
  log('timing: clicks at the main menu, with forced stalls');
  const stalls = [[35000, 50], [41000, 200], [47000, 1000], [54000, 5000]];
  const feel = encodeURIComponent(stalls.map((stall) => stall.join(':')).join(' '));
  await session.send('Page.navigate', { url: `${base}/heroes3.html?feel=${feel}` });
  await waitFor(session, ['ready'], 120 * 1000);
  const mouse = (type, x, y) => session.send('Input.dispatchMouseEvent',
    { type, x, y, button: type === 'mouseMoved' ? 'none' : 'left', clickCount: type === 'mouseMoved' ? 0 : 1 });
  const click = async (x, y) => {
    await mouse('mouseMoved', x, y);
    await mouse('mousePressed', x, y);
    await sleep(100);
    await mouse('mouseReleased', x, y);
  };
  for (let i = 0; i < 100; i++) {
    if (await session.evaluate('!document.getElementById("start").hidden')) break;
    await sleep(100);
  }
  const start = JSON.parse(await session.evaluate(
    'JSON.stringify(document.getElementById("start").getBoundingClientRect())'));
  await click(start.x + start.width / 2, start.y + start.height / 2);
  await waitFor(session, ['running'], 10 * 1000);
  const canvas = JSON.parse(await session.evaluate(
    'JSON.stringify(document.getElementById("canvas").getBoundingClientRect())'));
  const at = (x, y) => [canvas.x + (x + 0.5) * canvas.width / 800, canvas.y + (y + 0.5) * canvas.height / 600];
  await session.evaluate(`window.presses = [];
    addEventListener('mousedown', (event) => presses.push(event.timeStamp), true); 0`);
  await sleep(4000);
  for (let i = 0; i < 4; i++) {
    await click(...at(400, 300));
    await sleep(1500);
  }
  await sleep(3000);
  await session.evaluate('presses.length = 0');
  // Until 75 s after the log began.
  while (await session.evaluate('performance.now()') < 75000) {
    await click(...at(640, 75));
    await sleep(900);
    await click(...at(640, 560));
    await sleep(900);
  }
  await sleep(1000);
  const presses = JSON.parse(await session.evaluate('JSON.stringify(presses)'));
  const text = Buffer.from(await readFile(session, '/feel.log')).toString();
  await fs.mkdir(path.join(work, 'timing'), { recursive: true });
  await fs.writeFile(path.join(work, 'timing', 'feel.log'), text);
  await fs.writeFile(path.join(work, 'timing', 'presses.json'), JSON.stringify(presses));
  const events = text.split('\n').map((line) => line.split(' ')).filter((words) => words.length > 2)
    .map((words) => ({ time: words[0] / 1000, name: words[2] === 'in' ? words[3] : words[2], argument: words[3] }));
  const after = (time, name) => events.find((event) => event.time >= time && event.name === name);
  const stood = events.filter((event) => event.name === 'stall')
    .map((event) => ({ begin: event.time, end: event.time + Number(event.argument) }));
  if (stood.length !== stalls.length) return `${stood.length} of ${stalls.length} stalls happened`;
  const groups = { 'before a stall': [], 'within 2 s after one': [], later: [] };
  for (const press of presses) {
    if (stood.some((stall) => press > stall.begin - 400 && press < stall.end)) continue;
    const read = after(press, 'left-down');
    const drawn = read && after(read.time, 'draw');
    const shown = drawn && after(drawn.time, 'shown');
    const sound = read && after(read.time, 'sound');
    const mixed = sound && after(sound.time, 'mixed');
    if (!shown || !mixed) continue;
    const past = stood.filter((stall) => stall.end <= press);
    const group = past.length === 0 ? 'before a stall'
      : press - past[past.length - 1].end < 2000 ? 'within 2 s after one' : 'later';
    groups[group].push([read.time - press, shown.time - press, mixed.time - press]);
  }
  const median = (values) => values.sort((a, b) => a - b)[Math.floor(values.length / 2)];
  const table = {};
  for (const [name, rows] of Object.entries(groups)) {
    if (!rows.length) return `no click ${name}`;
    table[name] = [0, 1, 2].map((column) => median(rows.map((row) => row[column])));
    log(`timing: ${name}: press to message ${table[name][0].toFixed(1)}, to picture ` +
      `${table[name][1].toFixed(1)}, to the sound's block ${table[name][2].toFixed(1)} ms ` +
      `(medians of ${rows.length})`);
  }
  // The delays return to what they were; 30 ms is the noise of a browser
  // that draws with the processor.
  for (const name of ['within 2 s after one', 'later']) {
    const worse = table[name].findIndex((value, i) => value > table['before a stall'][i] + 30);
    if (worse >= 0) return `${['the message', 'the picture', 'the sound'][worse]} stays late ${name}`;
  }
  return '';
}

async function main() {
  const option = options();
  if (!option.data || !existsSync(option.data)) {
    console.log('skipped: HOMM3_DATA does not name an installed game');
    return 0;
  }
  if (!option.chromium || !existsSync(option.chromium)) {
    console.log('skipped: no Chromium (HOMM3_CHROMIUM)');
    return 0;
  }
  const only = option.only.split(',');
  const work = path.resolve(option.work);
  rmSync(work, { recursive: true, force: true });
  const site = path.join(work, 'site');
  mkdirSync(path.join(site, 'replays'), { recursive: true });
  for (const name of ['heroes3.html', 'heroes3.js', 'heroes3.wasm']) {
    symlinkSync(path.resolve(option.page, name), path.join(site, name));
  }
  for (const name of await fs.readdir(option.replays)) {
    symlinkSync(path.resolve(option.replays, name), path.join(site, 'replays', name));
  }
  // The same page without packaged data, for the player's own folder.
  mkdirSync(path.join(site, 'folder'));
  for (const name of ['heroes3.html', 'heroes3.js', 'heroes3.wasm', 'replays']) {
    symlinkSync(path.join(site, name), path.join(site, 'folder', name));
  }
  const packageData = (output, game, ...more) => {
    const packaged = spawnSync(option.python, [path.join(source, 'tools/package_web_data.py'),
      '--game-data', game, '--output', output, '--link', ...more], { stdio: 'inherit' });
    if (packaged.status !== 0) throw new Error('tools/package_web_data.py failed');
  };
  packageData(site, option.data);

  const server = await serve(site);
  const base = `http://127.0.0.1:${server.address().port}`;
  const { browser, session } = await launch(option.chromium, path.join(work, 'profile'));
  let failures = [];
  try {
    const reference = option.reference || '';
    if (only.includes('new-game')) {
      const run = await replay(session, base, 'new-game', path.join(option.replays, 'new-game.replay'), work);
      if (run.status !== 0) failures.push(`new-game ended with ${run.status}`);
      for (const expected of ['Games/porttest.GM1', 'Games/AUTOSAVE.GM1', 'registry.reg']) {
        if (!run.user[expected]) failures.push(`the new game did not write ${expected}`);
      }
      if ((run.shots['mix.wav']?.length || 0) < 1000000) failures.push('new-game: no sound was rendered');
      if (reference) {
        const differing = await compare('new-game', run.shots, path.join(reference, 'new-1', 'shots'), 'screenshot');
        failures.push(...differing.map((file) => `new-game: ${file} differs from Linux`));
        const saves = await compare('new-game', run.user, path.join(reference, 'new-1', 'user'), 'player file');
        failures.push(...saves.map((file) => `new-game: ${file} differs from Linux`));
      }
    }
    if (only.includes('load-game')) {
      const run = await replay(session, base, 'load-game', path.join(option.replays, 'load-game.replay'), work);
      if (run.status !== 0) failures.push(`load-game ended with ${run.status}`);
      if (!run.user['Games/porttest.GM1']) failures.push('the save was not in the player folder after the reload');
      if (reference) {
        const differing = await compare('load-game', run.shots, path.join(reference, 'load-1', 'shots'), 'screenshot');
        failures.push(...differing.map((file) => `load-game: ${file} differs from Linux`));
      }
    }
    if (only.includes('folder')) {
      const run = await replay(session, `${base}/folder`, 'folder', path.join(option.replays, 'load-game.replay'),
        work, path.resolve(option.data));
      if (run.status !== 0) failures.push(`folder: load-game ended with ${run.status}`);
      if (reference) {
        const differing = await compare('folder', run.shots, path.join(reference, 'load-1', 'shots'), 'screenshot');
        failures.push(...differing.map((file) => `folder: ${file} differs from Linux`));
      }
    }
    const packageSite = async (name, game, packs) => {
      const packed = path.join(site, name);
      mkdirSync(packed);
      for (const name of ['heroes3.html', 'heroes3.js', 'heroes3.wasm', 'replays']) {
        symlinkSync(path.join(site, name), path.join(packed, name));
      }
      packageData(packed, game, '--languages', packs);
      return `${base}/${name}`;
    };
    for (const name of ['languages', 'added-packs']) {
      if (only.includes(name) && !option.languages) {
        log(`${name}: skipped, HOMM3_LANGUAGES does not name a folder of packs`);
      }
    }
    if (only.includes('languages') && option.languages) {
      failures.push(...await languagesTest(session, base, option, work, packageSite));
    }
    if (only.includes('added-packs') && option.languages) {
      const [pack] = await packsOf(option.languages);
      const address = await packageSite('packs', path.resolve(option.data), option.languages);
      if (!await addedPacksTest(session, base, `${address}/data/languages`, pack.language, work)) {
        failures.push('added-packs: the page did not take, remember or report an added folder');
      }
    }
    if (only.includes('input') && !await inputTest(session, base, work)) {
      failures.push('input: the game did not answer the pointer and the keyboard');
    }
    if (only.includes('timing')) {
      const problem = await timingTest(session, base, work);
      if (problem) failures.push(`timing: ${problem}`);
    }
  } finally {
    browser.kill();
    server.close();
  }
  if (failures.length) {
    console.log(`FAILED:\n  ${failures.join('\n  ')}`);
    return 1;
  }
  log('passed');
  return 0;
}

main().then((status) => process.exit(status), (error) => {
  console.error(error);
  process.exit(1);
});

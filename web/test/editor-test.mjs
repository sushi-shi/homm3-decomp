#!/usr/bin/env node
// The browser's test of an editor's page (tests/editor/pages/CMakeLists.txt), in
// a headless Chromium on the packaged installed game:
//
//     node web/test/editor-test.mjs --editor map --page DIR --data HOMM3_DATA
//         --chromium PATH --steps tests/editor/pages --work DIR
//         [--reference LINUX_GAMEPLAY_DIR] [--python python3] [--only steps,page,size,together]
//
// 1. steps: a player's steps of map.steps or campaign.steps, by the mouse and the
//    keys of the browser. The Linux build's test (editor_page_map) plays the same
//    file. What the page saves must be the same bytes, and its pictures the
//    same pixels when both draw with SDL's software renderer. The page draws with
//    WebGL otherwise; how far that is from it is reported.
// 2. page: what a page has of its own: the unsaved changes when it is left, a file
//    from the computer and one to it, the clipboard, the settings and the
//    autosave at the next visit, and a chosen folder instead of packaged data.
// 3. size: the picture has the size of the page, at the start and later.
// 4. together, with the map editor only: both editors and two map editors in two
//    tabs share the player's folder.
//
// --reference names the Linux build's tests/gameplay folder, beside which the
// editors' tests left theirs.
import { existsSync, mkdirSync, promises as fs, rmSync, symlinkSync } from 'node:fs';
import path from 'node:path';
import { gunzipSync, gzipSync } from 'node:zlib';

import { serve } from '../serve.mjs';
import { copyOut, launch, linkGame, log, options, readFile, save, Session, sleep, until, waitFor } from './chromium.mjs';

const kWidth = 1200;
const kHeight = 900;
// "From this computer..." in the dialog for a file, and "Save and download".
const kComputerButton = [459, 635];
// In the map editor's options.
const kAutosaveBox = [421, 489];
const kAutosaveMinutes = [628, 517];

// Runs in every page before it loads: counts the pictures that SDL shows, by
// either renderer, and lets the test move the program's clock on.
const kWatch = `(() => {
  window.pictures = 0;
  const count = (type, call) => {
    const original = type.prototype[call];
    type.prototype[call] = function (...values) { window.pictures++; return original.apply(this, values); };
  };
  count(WebGLRenderingContext, 'clear');
  count(WebGL2RenderingContext, 'clear');
  count(CanvasRenderingContext2D, 'putImageData');
  const now = performance.now.bind(performance);
  window.skipped = 0;
  performance.now = () => now() + window.skipped;
})()`;

// --- A player at the page ---------------------------------------------------------

const kKeys = {
  Return: ['Enter', 'Enter', 13], Escape: ['Escape', 'Escape', 27], Tab: ['Tab', 'Tab', 9],
  Delete: ['Delete', 'Delete', 46],
};

class Player {
  constructor(session, folder) {
    this.session = session;
    this.folder = folder;  // for the pictures
  }

  // Until the program has shown what it made of the last step.
  async settle(pictures = 6) {
    const seen = await this.session.evaluate('window.pictures');
    if (!await until(this.session, `window.pictures >= ${seen + pictures}`)) throw new Error('the page stands still');
  }

  async point(x, y) {
    this.at = { x, y };
    await this.session.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x, y });
  }

  async button(down, clickCount = 1) {
    await this.session.send('Input.dispatchMouseEvent',
      { type: down ? 'mousePressed' : 'mouseReleased', button: 'left', clickCount, ...this.at });
  }

  async click(x, y, clicks = 1) {
    await this.point(x, y);
    await this.settle();
    for (let click = 1; click <= clicks; click++) {
      await this.button(true, click);
      await this.button(false, click);
    }
    await this.settle();
  }

  async drag(x, y, toX, toY) {
    await this.point(x, y);
    await this.settle();
    await this.button(true);
    await this.settle();
    await this.point(toX, toY);
    await this.settle();
    await this.button(false);
    await this.settle();
  }

  // "Ctrl+O". commands are the browser's own, such as paste.
  async key(name, commands = []) {
    const last = name.slice(name.lastIndexOf('+') + 1);
    const [key, code, number] = kKeys[last] || [last.toLowerCase(), `Key${last}`, last.charCodeAt(0)];
    const isControl = name.startsWith('Ctrl+');
    const control = { key: 'Control', code: 'ControlLeft', windowsVirtualKeyCode: 17 };
    const press = { key, code, windowsVirtualKeyCode: number, modifiers: isControl ? 2 : 0 };
    if (isControl) await this.session.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', ...control, modifiers: 2 });
    await this.session.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', ...press, commands });
    await this.session.send('Input.dispatchKeyEvent', { type: 'keyUp', ...press });
    if (isControl) await this.session.send('Input.dispatchKeyEvent', { type: 'keyUp', ...control });
    await this.settle();
  }

  async type(text) {
    for (const letter of text) {
      await this.session.send('Input.dispatchKeyEvent', { type: 'keyDown', key: letter, text: letter });
      await this.session.send('Input.dispatchKeyEvent', { type: 'keyUp', key: letter });
    }
    await this.settle();
  }

  async shot(name) {
    const { data } = await this.session.send('Page.captureScreenshot', { format: 'png' });
    await fs.mkdir(this.folder, { recursive: true });
    await fs.writeFile(path.join(this.folder, `${name}.png`), Buffer.from(data, 'base64'));
  }

  // The button of the dialog for a file, and the browser's own question after it.
  async chooseFromComputer(file) {
    await this.session.send('Page.setInterceptFileChooserDialog', { enabled: true });
    const chosen = new Promise((resolve) => { this.session.on('Page.fileChooserOpened', resolve); });
    await this.click(...kComputerButton);
    const late = sleep(30 * 1000).then(() => { throw new Error('the button for a file of the computer does nothing'); });
    const { backendNodeId } = await Promise.race([chosen, late]);
    await this.session.send('DOM.setFileInputFiles', { backendNodeId, files: [file] });
    await this.session.send('Page.setInterceptFileChooserDialog', { enabled: false });
    await this.settle(20);
  }

  // One line of a *.steps file (tests/editor/pages/steps.h).
  async take(line, computer) {
    const [, what, rest] = /^(\S*)\s*(.*?)\s*$/.exec(line.replace(/#.*/, ''));
    const numbers = rest.split(' ').map(Number);
    if (what === 'point') {
      await this.point(...numbers);
      await this.settle();
    } else if (what === 'click') await this.click(...numbers);
    else if (what === 'double-click') await this.click(...numbers, 2);
    else if (what === 'drag') await this.drag(...numbers);
    else if (what === 'key') await this.key(rest);
    else if (what === 'type') await this.type(rest);
    else if (what === 'shot') await this.shot(rest);
    else if (what === 'open') {
      await this.key('Ctrl+O');
      await this.chooseFromComputer(path.join(computer, rest));
    } else if (what) throw new Error(`no step ${line}`);
  }
}

// --- The page -------------------------------------------------------------------------

async function visit(session, address) {
  await session.send('Page.navigate', { url: address });
  await waitFor(session, ['ready'], 120 * 1000);
  if (!await until(session, '!document.getElementById("start").hidden')) throw new Error('the page offers no start');
}

// Opens a page and starts the program with a click, as a player does.
async function open(session, address) {
  const begun = Date.now();
  await visit(session, address);
  const ready = Date.now();
  const box = JSON.parse(await session.evaluate(
    'JSON.stringify(document.getElementById("start").getBoundingClientRect())'));
  const at = { x: box.x + box.width / 2, y: box.y + box.height / 2, button: 'left', clickCount: 1 };
  const clicked = Date.now();
  await session.send('Input.dispatchMouseEvent', { type: 'mousePressed', ...at });
  await session.send('Input.dispatchMouseEvent', { type: 'mouseReleased', ...at });
  await waitFor(session, ['running'], 10 * 1000);
  // The window has its name once the document is there.
  if (!await until(session, 'document.title.includes(" - ")')) throw new Error('the editor did not start');
  return { ready: ready - begun, started: Date.now() - clicked };
}

async function forget(session, base) {
  await session.send('Page.navigate', { url: 'about:blank' });
  await session.send('Storage.clearDataForOrigin', { origin: base, storageTypes: 'indexeddb' });
}

const exists = (session, file) => session.evaluate(`Module.FS.analyzePath(${JSON.stringify(file)}).exists`);

// What the browser has of the player's folder, apart from the page's files.
function stored(session) {
  return session.evaluate(`new Promise((resolve, reject) => {
    const request = indexedDB.open('/user');
    request.onerror = () => reject(request.error);
    request.onsuccess = () => {
      const all = request.result.transaction('FILE_DATA').objectStore('FILE_DATA').getAllKeys();
      all.onsuccess = () => { request.result.close(); resolve(all.result); };
    };
  })`);
}

async function isStored(session, file) {
  for (let i = 0; i < 100; i++) {
    if ((await stored(session)).includes(file)) return true;
    await sleep(100);
  }
  return false;
}

// How two pictures of the site differ: { pixels, most, box }.
function pictureDifference(session, first, second) {
  return session.evaluate(`(async () => {
    const [ours, theirs] = await Promise.all([${JSON.stringify(first)}, ${JSON.stringify(second)}].map(async (url) => {
      const picture = await createImageBitmap(await (await fetch(url)).blob());
      const context = new OffscreenCanvas(picture.width, picture.height).getContext('2d');
      context.drawImage(picture, 0, 0);
      return context.getImageData(0, 0, picture.width, picture.height);
    }));
    if (ours.width !== theirs.width || ours.height !== theirs.height) return { pixels: -1, most: 255, far: -1 };
    const result = { pixels: 0, most: 0, far: 0 };
    for (let at = 0; at < ours.data.length; at += 4) {
      let most = 0;
      for (let part = 0; part < 3; part++) most = Math.max(most, Math.abs(ours.data[at + part] - theirs.data[at + part]));
      if (most) result.pixels++;
      if (most > 32) result.far++;
      result.most = Math.max(result.most, most);
    }
    return result;
  })()`);
}

// --- The tests ---------------------------------------------------------------------------

async function stepsTest(context, renderer) {
  const { session, base, address, option, work, reference, failures } = context;
  const name = `steps-${renderer || 'webgl'}`;
  await forget(session, base);
  const player = new Player(session, path.join(work, name, 'pictures'));
  if (option.editor === 'map') {
    await visit(session, address);
    const bytes = await fs.readFile(path.join(option.steps, 'map-editor.toml'), 'base64');
    await session.evaluate(`Module.FS.writeFile('/user/map-editor.toml',
      Uint8Array.from(atob('${bytes}'), (letter) => letter.charCodeAt(0)))`);
    if (!await isStored(session, '/user/map-editor.toml')) throw new Error('the browser did not keep the settings');
  }
  // Under a replay the page starts by itself.
  await session.send('Page.navigate', { url: `${address}?renderer=${renderer}&replay=clock.replay` });
  if (!await until(session, 'document.title.includes(" - ")')) throw new Error('the editor did not start');
  // The splash is gone, and the window as it will be.
  await player.settle(20);
  for (const line of (await fs.readFile(path.join(option.steps, `${option.editor}.steps`), 'utf8')).split('\n')) {
    await player.take(line, reference);
  }
  const files = await copyOut(session, '/user');
  await save(files, path.join(work, name, 'player'));
  if (!reference) {
    log(`${name}: no reference: nothing is compared with Linux`);
    return;
  }
  for (const file of await fs.readdir(path.join(reference, 'player', 'Maps'))) {
    const same = files[`Maps/${file}`]?.equals(await fs.readFile(path.join(reference, 'player', 'Maps', file)));
    log(`${name}: ${file} ${same ? 'identical to' : 'DIFFERS from'} Linux (${files[`Maps/${file}`]?.length} bytes)`);
    if (!same) failures.push(`${name}: ${file} is not what the Linux editor saves`);
  }
  for (const file of (await fs.readdir(path.join(reference, 'pictures'))).sort()) {
    const { pixels, most, far } = await pictureDifference(session, `${name}/${file}`, `reference/${file}`);
    const share = (100 * pixels / (kWidth * kHeight)).toFixed(2);
    log(`${name}: ${file}: ${pixels} pixels (${share}%) differ from Linux, by ${most} of 255 at most, ${far} by more than 32`);
    if (renderer && pixels !== 0) failures.push(`${name}: ${file} is not the picture of the Linux editor`);
    if (!renderer && (pixels < 0 || far > 0.05 * kWidth * kHeight)) failures.push(`${name}: ${file} is another picture`);
  }
}

// Leaves the page as a closed tab would, and answers the browser's question if it
// asks one. Returns whether it did.
async function leave(session, address, stays) {
  let asked = false;
  const listener = ({ type }) => {
    asked = type === 'beforeunload';
    session.send('Page.handleJavaScriptDialog', { accept: !stays });
  };
  session.on('Page.javascriptDialogOpening', listener);
  // A page that stays gives no answer to this in time, or an error.
  await session.send('Page.navigate', { url: address }, 5000).catch(() => {});
  await sleep(500);
  session.off(listener);
  return asked;
}

const file = {
  map: { own: 'Arrogance.h3m', name: 'Download.h3m', dropped: 'Dropped.h3m' },
  campaign: { own: 'Good1.h3c', name: 'Download.h3c', dropped: 'Dropped.h3c' },
};

async function pageTest(context) {
  const { session, base, address, option, work, reference, failures, root } = context;
  const check = (passed, what) => {
    log(`page: ${what}: ${passed ? 'yes' : 'NO'}`);
    if (!passed) failures.push(`page: not so: ${what}`);
  };
  const { own, name, dropped } = file[option.editor];
  // What the player has on the computer.
  const computer = path.join(work, 'computer');
  const downloads = path.join(work, 'downloads');
  await fs.mkdir(computer);
  const original = option.editor === 'map' ? path.join(option.data, 'Maps', own) : path.join(reference, own);
  if (!existsSync(original)) {
    log(`page: skipped, there is no ${original}: run the Linux build's tests first`);
    return;
  }
  for (const copy of [own, dropped]) await fs.copyFile(original, path.join(computer, copy));
  await root.send('Browser.setDownloadBehavior', { behavior: 'allow', downloadPath: downloads });

  await forget(session, base);
  const player = new Player(session, path.join(work, 'page'));
  const times = await open(session, address);
  log(`page: ready after ${times.ready} ms, and the editor ${times.started} ms after Start; ` +
    await session.evaluate('Math.round(Module.H3DATA.fetched / 1048576) + " MB of the game read"'));
  await player.settle(20);
  await player.point(1100, 45);

  // A file of the computer, and the changes that would be lost with the page.
  await player.key('Ctrl+O');
  await player.shot('open');
  await player.chooseFromComputer(path.join(computer, own));
  check(await isStored(session, `/user/Maps/${own}`), 'a file from the computer is among the player\'s');
  check(await session.evaluate(`document.title.startsWith(${JSON.stringify(own)})`), 'and is open');
  check(!await session.evaluate('Module._homm3_page_has_changes()'), 'nothing has changed yet');
  const change = async (letters) => {
    await player.key('Ctrl+Return');
    if (option.editor === 'map') await player.click(600, 518);
    else await player.click(528, 422);
    await player.key('Ctrl+A');
    await player.type(letters);
    if (option.editor === 'map') await player.click(707, 728);
    else await player.click(778, 288);
  };
  await change('Changed');
  check(await leave(session, 'about:blank', true), 'the browser asks before changes are lost');
  check(await session.evaluate('window.homm3?.state') === 'running', 'and the player can stay');

  // Another name, and a download. Ctrl+S of an own file does not ask.
  await player.click(21, 13);
  await player.shot('file-menu');
  await player.click(60, 106);
  await player.shot('save');
  await player.type(name);
  await player.click(...kComputerButton);
  await player.shot('saved');
  const saved = await readFile(session, `/user/Maps/${name}`);
  for (let i = 0; i < 100 && !existsSync(path.join(downloads, name)); i++) await sleep(100);
  check((await fs.readFile(path.join(downloads, name)).catch(() => Buffer.alloc(0))).equals(saved),
    'the downloaded file is the saved one');
  check(!await session.evaluate('Module._homm3_page_has_changes()'), 'nothing is unsaved');

  // The clipboard of the computer, both ways. The name of the map or campaign.
  await root.send('Browser.grantPermissions',
    { origin: base, permissions: ['clipboardReadWrite', 'clipboardSanitizedWrite'] });
  await session.evaluate('navigator.clipboard.writeText("From elsewhere")');
  await player.key('Ctrl+Return');
  await player.click(...(option.editor === 'map' ? [600, 518] : [528, 422]));
  await player.key('Ctrl+A');
  await player.key('Ctrl+V', ['paste']);
  await player.type(' and here');
  await player.shot('pasted');
  await player.key('Ctrl+A');
  await player.key('Ctrl+C');
  check(await session.evaluate('navigator.clipboard.readText()') === 'From elsewhere and here',
    'a text comes from the clipboard of the computer and goes there');
  await player.key('Escape');

  // A file let go over the page.
  const drop = async () => {
    const data = { items: [], files: [path.join(computer, dropped)], dragOperationsMask: 1 };
    for (const type of ['dragEnter', 'dragOver', 'drop']) {
      await session.send('Input.dispatchDragEvent', { type, x: 600, y: 400, data });
    }
  };
  await drop();
  check(await until(session, `document.title.startsWith(${JSON.stringify(dropped)})`), 'a dropped file is open');
  check(await isStored(session, `/user/Maps/${dropped}`), 'and among the player\'s');
  // Another file of the name in place of the open one.
  await fs.copyFile(path.join(downloads, name), path.join(computer, dropped));
  await drop();
  await player.settle();
  await player.shot('replace');
  await player.key('Return');
  await player.settle(20);
  await player.key('Ctrl+S');
  const replaced = (await copyOut(session, '/user'))[`Maps/${dropped}`];
  check(gunzipSync(replaced).includes('Changed'), 'a file that replaces the open one is open then');
  check(!await leave(session, 'about:blank'), 'without changes the browser does not ask');

  // The next visit.
  await open(session, address);
  await player.settle(20);
  for (const kept of [own, name, dropped]) {
    check(await exists(session, `/user/Maps/${kept}`), `${kept} is there at the next visit`);
  }
  await player.key('Ctrl+O');
  await player.shot('next-visit');
  await player.key('Escape');
  if (option.editor === 'map') await autosaveTest(context, player, check, change);

  // A folder in place of packaged data, with the original editors in it.
  await leave(session, 'about:blank');
  await session.send('Page.navigate', { url: address.replace(/([^/]*)$/, 'folder/$1') });
  await waitFor(session, ['ready'], 120 * 1000);
  const { root: page } = await session.send('DOM.getDocument');
  const { nodeId } = await session.send('DOM.querySelector', { nodeId: page.nodeId, selector: '#picker' });
  await session.send('DOM.setFileInputFiles', { nodeId, files: [path.resolve(option.data)] });
  check(await until(session, 'document.title.includes(" - ")'), 'the editor starts on a chosen folder');
  check(await exists(session, '/game/h3maped.exe') && await exists(session, '/game/h3ccmped.exe'),
    'with the original editors for their pictures');
  await player.settle(20);
  await player.shot('folder');
}

// The settings are kept though the editor never ends, and so is the autosaved map.
async function autosaveTest({ session, address, base }, player, check, change) {
  await player.click(146, 13);   // Tools|Options
  await player.click(156, 225);
  await player.shot('options');
  await player.click(...kAutosaveBox);
  await player.click(...kAutosaveMinutes);
  await player.key('Ctrl+A');
  await player.type('1');
  await player.key('Return');
  await change('Autosaved');
  await session.evaluate('window.skipped = 61000');
  check(await isStored(session, '/user/autosave.h3m'), 'a changed map is autosaved');
  check(await leave(session, 'about:blank'), 'the browser asks about its changes too');
  // Only one of two editors has the autosave file, and neither waits for it.
  await open(session, address).catch(() => {});
  await player.settle(20);
  await player.shot('recover');
  await player.key('Return');
  await player.settle();
  await player.key('Ctrl+Return');
  await player.shot('recovered');
  await player.key('Escape');
  await player.key('Ctrl+S');
  await player.type('Recovered.h3m');
  await player.key('Return');
  check(await isStored(session, '/user/Maps/Recovered.h3m'), 'the autosaved map is offered at the next visit');
  check(!await exists(session, '/user/autosave.h3m'), 'a saved map leaves no autosave');
  const kept = await copyOut(session, '/user');
  check(gunzipSync(kept['Maps/Recovered.h3m']).includes('Autosaved'), 'with its changes');
  check(/^autosave_minutes = 1$/m.test(kept['map-editor.toml'].toString('utf8')), 'the options are kept');
}

// The picture has a pixel for every pixel of the page, whatever its size.
async function sizeTest(context) {
  const { session, base, address, failures } = context;
  const pixels = `(() => { const { width, height, clientWidth, clientHeight } = document.getElementById('canvas');
    return [width, height, clientWidth, clientHeight].join(' '); })()`;
  const check = async (width, height, what) => {
    const right = [width, height, width, height].join(' ');
    const passed = await until(session, `${pixels} === '${right}'`);
    log(`size: ${width} by ${height}, ${what}: ${passed ? 'yes' : await session.evaluate(pixels)}`);
    if (!passed) failures.push(`size: the picture does not fit a page of ${width} by ${height}, ${what}`);
  };
  const resize = (width, height) => session.send('Emulation.setDeviceMetricsOverride',
    { width, height, deviceScaleFactor: 1, mobile: false });
  await leave(session, 'about:blank');
  await forget(session, base);
  await resize(1360, 980);
  await open(session, address);
  await sleep(1000);
  await check(1360, 980, 'at the start');
  await resize(1040, 780);
  await check(1040, 780, 'later');
  await leave(session, 'about:blank');
  await resize(kWidth, kHeight);
}

// Two tabs: each sees what the other saves, and neither takes it away.
async function togetherTest(context) {
  const { session, base, address, option, work, failures, root, attach } = context;
  const check = (passed, what) => {
    log(`together: ${what}: ${passed ? 'yes' : 'NO'}`);
    if (!passed) failures.push(`together: not so: ${what}`);
  };
  await leave(session, 'about:blank');
  await forget(session, base);
  const { targetId } = await root.send('Target.createTarget', { url: 'about:blank' });
  const other = await attach(targetId);
  const { targetInfo: { targetId: ours } } = await session.send('Target.getTargetInfo');
  const player = new Player(session, path.join(work, 'together'));
  await root.send('Target.activateTarget', { targetId });
  await open(other, address.replace(/heroes3-.*/, 'heroes3-campaign-editor.html'));
  await root.send('Target.activateTarget', { targetId: ours });
  await open(session, address);
  await player.settle(20);
  await player.key('Ctrl+O');
  await player.type('Arrogance.h3m');
  await player.key('Return');
  await player.click(21, 13);
  await player.click(60, 106);
  await player.type('A Page.h3m');
  await player.key('Return');
  check(await isStored(session, '/user/Maps/A Page.h3m'), 'the map is saved');

  await root.send('Target.activateTarget', { targetId });
  check(await until(other, `Module.FS.analyzePath('/user/Maps/A Page.h3m').exists`),
    'a page that was open before has the map once the player turns to it');
  await other.evaluate(`Module.FS.writeFile('/user/Maps/Theirs.h3c', 'theirs')`);
  check(await isStored(other, '/user/Maps/Theirs.h3c') && await isStored(other, '/user/Maps/A Page.h3m'),
    'what it saves then takes nothing away');
  await other.evaluate(`Module.FS.unlink('/user/Maps/Theirs.h3c')`);
  // A second map editor starts beside the first, which has the autosave file.
  await other.send('Page.navigate', { url: 'about:blank' });
  await open(other, address);
  const { held } = await other.evaluate('navigator.locks.query()');
  check(held.length === 1, 'two map editors run, and one of them has the autosave file');
  await root.send('Target.closeTarget', { targetId });
  await root.send('Target.activateTarget', { targetId: ours });
}

async function main() {
  const option = options({ only: 'steps,page,size,together' });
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
  mkdirSync(site, { recursive: true });
  const page = `heroes3-${option.editor}-editor`;
  for (const name of ['heroes3', 'heroes3-map-editor', 'heroes3-campaign-editor']) {
    for (const part of ['html', 'js', 'wasm']) {
      symlinkSync(path.resolve(option.page, `${name}.${part}`), path.join(site, `${name}.${part}`));
    }
  }
  const sizes = await Promise.all(['js', 'wasm'].map(async (part) => {
    const bytes = await fs.readFile(path.join(site, `${page}.${part}`));
    return `${part} ${(bytes.length / 1e6).toFixed(1)} MB, ${(gzipSync(bytes).length / 1e6).toFixed(1)} MB with gzip`;
  }));
  log(`${page}: ${sizes.join('; ')}`);
  linkGame(option.python, site, option.data);
  symlinkSync(path.resolve(option.clock), path.join(site, 'clock.replay'));
  // The same page without packaged data.
  mkdirSync(path.join(site, 'folder'));
  for (const part of ['html', 'js', 'wasm']) {
    symlinkSync(path.join(site, `${page}.${part}`), path.join(site, 'folder', `${page}.${part}`));
  }
  const left = option.reference && path.resolve(option.reference, `../editor_page_${option.editor}`);
  const reference = left && existsSync(left) ? left : '';
  if (reference) symlinkSync(path.join(reference, 'pictures'), path.join(site, 'reference'));
  for (const name of ['steps-webgl', 'steps-software']) {
    symlinkSync(path.join(work, name, 'pictures'), path.join(site, name));
  }

  const server = await serve(site);
  const base = `http://127.0.0.1:${server.address().port}`;
  const { browser, session, root, attach } = await launch(option.chromium, path.join(work, 'profile'));
  const failures = [];
  try {
    await session.send('Emulation.setDeviceMetricsOverride',
      { width: kWidth, height: kHeight, deviceScaleFactor: 1, mobile: false });
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: kWatch });
    const context = { session, root, attach: async (targetId) => {
      const other = await attach(targetId);
      await other.send('Emulation.setDeviceMetricsOverride',
        { width: kWidth, height: kHeight, deviceScaleFactor: 1, mobile: false });
      await other.send('Page.addScriptToEvaluateOnNewDocument', { source: kWatch });
      return other;
    }, base, address: `${base}/${page}.html`, option, work, reference, failures };
    if (only.includes('steps')) {
      await stepsTest(context, 'software');
      await stepsTest(context, '');
    }
    if (only.includes('page')) await pageTest(context);
    if (only.includes('size')) await sizeTest(context);
    if (only.includes('together') && option.editor === 'map') await togetherTest(context);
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

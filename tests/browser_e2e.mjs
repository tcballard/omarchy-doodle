#!/usr/bin/env node
/**
 * Real-Chromium end-to-end test exercising web/index.html, app.js, ink.js, ask.js
 * against the native C++ doodle-host backend via Chrome DevTools Protocol (CDP).
 * Requires only Node 22+ (built-in fetch & WebSocket) and Chromium.
 */

import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import readline from 'node:readline';

const ROOT = path.resolve(path.dirname(new URL(import.meta.url).pathname), '..');
const HOST_BIN = process.argv[2] || path.join(ROOT, 'build', 'doodle-host');
const CHROMIUM = process.env.BROWSER || 'chromium';

async function sleep(ms) {
  return new Promise(r => setTimeout(r, ms));
}

async function startHost(dataDir, port, extras = []) {
  const proc = spawn(HOST_BIN, ['--data', dataDir, '--port', String(port), ...extras], {
    stdio: ['ignore', 'pipe', 'pipe'],
  });
  const url = await new Promise((resolve, reject) => {
    const rl = readline.createInterface({ input: proc.stdout });
    const timer = setTimeout(() => reject(new Error('Host startup timeout')), 10000);
    rl.on('line', line => {
      if (line.startsWith('Private host ')) {
        clearTimeout(timer);
        resolve(line.split(/\s+/).at(-1).trim());
      }
    });
    proc.on('exit', code => {
      clearTimeout(timer);
      reject(new Error(`Host exited early with code ${code}`));
    });
  });
  return { proc, url };
}

async function launchChromium(userDataDir) {
  const proc = spawn(CHROMIUM, [
    '--headless=new',
    '--no-sandbox',
    '--disable-gpu',
    '--no-proxy-server',
    '--remote-debugging-port=0',
    `--user-data-dir=${userDataDir}`,
    'about:blank',
  ], { stdio: ['ignore', 'pipe', 'pipe'] });

  const wsUrl = await new Promise((resolve, reject) => {
    const rl = readline.createInterface({ input: proc.stderr });
    const timer = setTimeout(() => reject(new Error('Chromium startup timeout')), 15000);
    rl.on('line', line => {
      const m = /DevTools listening on (ws:\/\/\S+)/.exec(line);
      if (m) {
        clearTimeout(timer);
        resolve(m[1]);
      }
    });
    proc.on('exit', code => {
      clearTimeout(timer);
      reject(new Error(`Chromium exited early with code ${code}`));
    });
  });
  return { proc, wsUrl };
}

class CDPClient {
  constructor(wsUrl) {
    this.ws = new WebSocket(wsUrl);
    this.nextId = 1;
    this.pending = new Map();
    this.pageErrors = [];
    this.ready = new Promise((resolve, reject) => {
      this.ws.addEventListener('open', resolve);
      this.ws.addEventListener('error', reject);
    });
    this.ws.addEventListener('message', ev => {
      const msg = JSON.parse(ev.data);
      if (msg.id && this.pending.has(msg.id)) {
        const { resolve, reject } = this.pending.get(msg.id);
        this.pending.delete(msg.id);
        if (msg.error) reject(new Error(msg.error.message));
        else resolve(msg.result);
      } else if (msg.method === 'Runtime.exceptionThrown') {
        this.pageErrors.push(msg.params.exceptionDetails?.text || 'JS exception');
      }
    });
  }

  async send(method, params = {}) {
    await this.ready;
    const id = this.nextId++;
    return new Promise((resolve, reject) => {
      this.pending.set(id, { resolve, reject });
      this.ws.send(JSON.stringify({ id, method, params }));
    });
  }

  async eval(expression) {
    const res = await this.send('Runtime.evaluate', {
      expression,
      returnByValue: true,
      awaitPromise: true,
    });
    if (res.exceptionDetails) {
      throw new Error(`Eval error: ${res.exceptionDetails.text}`);
    }
    return res.result?.value;
  }

  async waitFor(expression, timeoutMs = 8000) {
    const deadline = Date.now() + timeoutMs;
    while (Date.now() < deadline) {
      if (await this.eval(expression)) return;
      await sleep(30);
    }
    throw new Error(`Timeout waiting for: ${expression}`);
  }

  close() {
    this.ws.close();
  }
}

async function openPage(browserWsUrl, targetUrl) {
  const port = new URL(browserWsUrl).port;
  const target = await (await fetch(`http://127.0.0.1:${port}/json/new?${encodeURIComponent(targetUrl)}`, {
    method: 'PUT',
  })).json();
  const cdp = new CDPClient(target.webSocketDebuggerUrl);
  await cdp.send('Page.enable');
  await cdp.send('Runtime.enable');
  await cdp.send('Emulation.setDeviceMetricsOverride', {
    width: 1280, height: 800, deviceScaleFactor: 1, mobile: false,
  });
  return cdp;
}

async function main() {
  const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'doodle-e2e-'));
  const dataDir = path.join(tmp, 'data');
  const chromeDir = path.join(tmp, 'chrome');
  fs.mkdirSync(dataDir);
  fs.mkdirSync(chromeDir);

  const port = 18910;
  let host = await startHost(dataDir, port);
  const chrome = await launchChromium(chromeDir);

  try {
    // Open two real Chromium tabs connected to the C++ host
    const p1 = await openPage(chrome.wsUrl, host.url);
    const p2 = await openPage(chrome.wsUrl, host.url);
    await p1.waitFor('typeof connected !== "undefined" && connected && role === "host"');
    await p2.waitFor('typeof connected !== "undefined" && connected && role === "host"');

    // 1. Real mouse stroke on tab 1 -> synced live to tab 2
    await p1.send('Input.dispatchMouseEvent', { type: 'mousePressed', x: 400, y: 350, button: 'left', clickCount: 1 });
    await p1.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: 600, y: 350, button: 'left', buttons: 1 });
    await p1.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: 800, y: 450, button: 'left', buttons: 1 });
    await p1.send('Input.dispatchMouseEvent', { type: 'mouseReleased', x: 800, y: 450, button: 'left', clickCount: 1 });

    await p1.waitFor('doc.index === 1 && !live.size && !local.size');
    await p2.waitFor('doc.index === 1 && !live.size && !local.size');
    const doc1 = await p1.eval('JSON.stringify(doc)');
    const doc2 = await p2.eval('JSON.stringify(doc)');
    assert.equal(doc1, doc2, 'Tab 1 and Tab 2 documents must match exactly');
    console.log('PASS real Chromium mouse drawing + 2-tab live WebSocket sync');

    // 2. Undo / Redo + Paper toggle + Rename
    await p1.eval('send({op:"undo"})');
    await p2.waitFor('doc.index === 0');
    await p1.eval('send({op:"redo"})');
    await p2.waitFor('doc.index === 1');
    await p1.eval('send({op:"paper", value:"day"})');
    await p2.waitFor('doc.paper === "day" && document.body.classList.contains("day")');
    await p1.eval('send({op:"name", value:"C++ E2E Board"})');
    await p2.waitFor('doc.name === "C++ E2E Board"');
    console.log('PASS real Chromium undo/redo, paper toggle, and board rename');

    // 3. Offline Quick Draw dialog ("Draw the Omarchy logo") -> animated strokes rendered
    await p1.eval('openAsk()');
    await p1.waitFor('$("askBox").open && backend === "offline"');
    await p1.eval('$("mode").value = "add"; $("description").value = "Draw the Omarchy logo"; $("speed").value = "1"; $("request").requestSubmit()');
    await p1.waitFor('!job && doc.index > 5', 10000);
    await p2.waitFor('doc.index > 5 && !live.size', 10000);
    const afterLogo = await p1.eval('doc.index');
    assert(afterLogo >= 10, `Expected Omarchy logo strokes, got index=${afterLogo}`);
    console.log(`PASS real Chromium offline Quick Draw (Omarchy logo, index=${afterLogo})`);

    // 4. SVG export check from real DOM
    const svg = await p1.eval('svgExport()');
    assert(svg.startsWith('<svg ') && svg.includes('<path '), 'SVG export should produce valid SVG');
    console.log('PASS real Chromium SVG export');

    assert.deepEqual(p1.pageErrors, [], `Tab 1 JS errors: ${p1.pageErrors}`);
    assert.deepEqual(p2.pageErrors, [], `Tab 2 JS errors: ${p2.pageErrors}`);

    // Wait for debounced save
    await sleep(250);
    const savedDoc = JSON.parse(fs.readFileSync(path.join(dataDir, 'board.json'), 'utf8'));
    assert.equal(savedDoc.index, afterLogo);
    assert.equal(savedDoc.name, 'C++ E2E Board');
    assert.equal(savedDoc.paper, 'day');

    p1.close();
    p2.close();
    host.proc.kill('SIGTERM');
    await new Promise(r => host.proc.on('exit', r));

    // 5. Restart C++ host and verify Chromium reloads exact saved document
    host = await startHost(dataDir, port + 1);
    const p3 = await openPage(chrome.wsUrl, host.url);
    await p3.waitFor('typeof connected !== "undefined" && connected && doc.index === ' + afterLogo);
    assert.equal(await p3.eval('doc.name'), 'C++ E2E Board');
    assert.equal(await p3.eval('doc.paper'), 'day');
    assert.deepEqual(p3.pageErrors, [], `Tab 3 JS errors: ${p3.pageErrors}`);
    p3.close();
    console.log('PASS real Chromium reload after C++ host restart');
  } finally {
    host.proc.kill('SIGTERM');
    chrome.proc.kill('SIGTERM');
    fs.rmSync(tmp, { recursive: true, force: true });
  }
  console.log('ALL REAL-BROWSER E2E TESTS PASSED');
}

main().catch(err => {
  console.error(err);
  process.exit(1);
});

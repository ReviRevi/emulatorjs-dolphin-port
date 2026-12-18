// Real Wii Remotes through WebHID, with a pretend remote: the website's
// emulator page (player.html's jlWiimote) and gc-core's IOWebHID.
//   node scripts/wiimote-test.mjs --dist <website dist> --dol mem2test.dol --chrome <path>
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { chromium } from 'playwright';

const arg = (k, d) => { const i = process.argv.indexOf(`--${k}`); return i > 0 ? process.argv[i + 1] : d; };
const dist = arg('dist'), dol = arg('dol', 'mem2test.dol'), chrome = arg('chrome');
const types = { '.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css', '.json': 'application/json', '.wasm': 'application/wasm' };
const srv = http.createServer((req, res) => {
  let f = path.join(dist, decodeURIComponent(req.url.split('?')[0]));
  fs.readFile(f, (e, d) => {
    if (e) { res.writeHead(404); res.end(); return; }
    res.writeHead(200, { 'Content-Type': types[path.extname(f)] || 'application/octet-stream',
      'Cross-Origin-Opener-Policy': 'same-origin', 'Cross-Origin-Embedder-Policy': 'require-corp' });
    res.end(d);
  });
}).listen(0);
const base = `http://127.0.0.1:${srv.address().port}`;

// The pretend remote: answers what Dolphin and the bridge send, like an
// RVL-CNT-01 with nothing plugged into it.
const FAKE = () => {
  const log = [];
  window.__fakeLog = log;
  window.__fakeButtons = [0, 0];
  class Dev extends EventTarget {
    constructor(n) { super(); this.productId = 0x0306; this.vendorId = 0x057e; this.productName = `Nintendo RVL-CNT-01 #${n}`; this.opened = false; this.mode = 0x30; this.timer = 0; this.oninputreport = null; this.leds = 0; }
    async open() { this.opened = true; }
    async close() { this.opened = false; clearInterval(this.timer); }
    emit(id, bytes) {
      if (!this.opened || !this.oninputreport) return;
      const data = new DataView(new Uint8Array(bytes).buffer);
      this.oninputreport({ device: this, reportId: id, data });
    }
    btn() { return window.__fakeButtons.slice(); }
    async sendReport(id, data) {
      if (!this.opened) throw new DOMException('closed', 'InvalidStateError');
      const d = [...new Uint8Array(data.buffer ?? data, data.byteOffset ?? 0, data.byteLength ?? data.length)];
      log.push({ dev: this.productName, id, d });
      const later = (f) => setTimeout(f, 3);
      if (id === 0x11) this.leds = d[0] >> 4;
      if (id === 0x15) later(() => this.emit(0x20, [...this.btn(), this.leds << 4, 0, 0, 0x83]));
      if (id === 0x12) {
        this.mode = d[1];
        clearInterval(this.timer);
        this.timer = setInterval(() => {
          const b = this.btn();
          if (this.mode === 0x30) this.emit(0x30, b);
          else if (this.mode === 0x31) this.emit(0x31, [...b, 0x80, 0x80, 0x9a]);
          else if (this.mode === 0x33) this.emit(0x33, [...b, 0x80, 0x80, 0x9a, ...new Array(12).fill(0xff)]);
          else this.emit(this.mode, [...b, ...new Array(19).fill(0)]);
        }, 10);
      }
      if (id === 0x17) {
        const addr = (d[1] << 16) | (d[2] << 8) | d[3];
        let size = (d[4] << 8) | d[5];
        let a = addr;
        later(() => {
          while (size > 0) {
            const n = Math.min(16, size);
            const out = new Array(16).fill(0);
            this.emit(0x21, [...this.btn(), ((n - 1) << 4) | 0, (a >> 8) & 0xff, a & 0xff, ...out]);
            a += n; size -= n;
          }
        });
      }
      if (id === 0x16) later(() => this.emit(0x22, [...this.btn(), 0x16, 0]));
    }
  }
  class Hid extends EventTarget {
    constructor() { super(); this.devs = [new Dev(1)]; }
    async getDevices() { return this.devs.slice(); }
    async requestDevice() { return this.devs.slice(); }
    unplug(i) { const d = this.devs.splice(i, 1)[0]; clearInterval(d.timer); d.opened = false; const e = new Event('disconnect'); e.device = d; this.dispatchEvent(e); }
    plug(n) { const d = new Dev(n); this.devs.push(d); const e = new Event('connect'); e.device = d; this.dispatchEvent(e); }
  }
  window.jlWiimoteFakeHid = new Hid();
  window.__wiimoteNews = [];
  addEventListener('message', (e) => { if (e.data?.emu === 'wiimote') window.__wiimoteNews.push(e.data); });
};

const browser = await chromium.launch({
  headless: true, ...(chrome ? { executablePath: chrome } : {}),
  args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--disable-dev-shm-usage', '--autoplay-policy=no-user-gesture-required'],
});
const page = await (await browser.newContext({ viewport: { width: 1000, height: 760 } })).newPage();
const logs = [];
page.on('console', (m) => logs.push(m.text()));
await page.addInitScript(FAKE);
await page.goto(`${base}/emu/player.html?core=gamecube&game=${encodeURIComponent(`${base}/${dol}`)}&name=${dol}`);

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
let ok = true;
const check = (what, cond, extra = '') => { console.log(`${cond ? 'PASS' : 'FAIL'} ${what}${extra ? `  (${extra})` : ''}`); if (!cond) ok = false; };
const until = async (f, ms = 20000) => { const t = Date.now(); while (Date.now() - t < ms) { const v = await page.evaluate(f).catch(() => null); if (v) return v; await sleep(200); } return null; };
const mailbox = () => page.evaluate(() => {
  const M = window.EJS_emulator.gameManager.Module;
  const b = M._dolphin_webhid_mailbox() / 4, u = new Uint32Array(M.HEAPU8.buffer);
  const sz = u[b + 5] / 4;
  return [0, 1].map((s) => Array.from(u.subarray(b + 8 + s * sz, b + 8 + s * sz + 8)));
});

try {
  const wii = await until(() => window.jlWiimote?.isWii?.(), 90000);
  check('Wii game running, jlWiimote there', !!wii);
  if (!wii) throw new Error('no game');
  await page.evaluate(() => window.jlWiimote.refresh());
  const one = await until(() => window.jlWiimote.state().remotes.length === 1);
  check('the remote is opened (one remote)', !!one, JSON.stringify(await page.evaluate(() => window.jlWiimote.state())));
  const idle = (await mailbox())[0];
  check('nothing sent to it while no player wants it', idle[4] === 0, `out ${idle[4]}`);
  await page.evaluate(() => window.jlWiimote.setReal(0, true));
  const got = await until(() => window.jlWiimote.state().players[0].remote === 0, 8000);
  const st = await page.evaluate(() => window.jlWiimote.state());
  check('player 1 plays with it', !!got, JSON.stringify(st.players));
  check('player 1 source is Real', st.players[0].real);
  await sleep(500);
  const leds = await page.evaluate(() => window.__fakeLog.filter((r) => r.id === 0x11).map((r) => r.d[0] >> 4));
  check("its LED says player 1", leds.at(-1) === 0b0001, `LEDs ${leds.join(',')}`);
  const before = (await mailbox())[0];
  await page.evaluate(() => { window.__fakeButtons = [0x00, 0x08]; });  // A held
  await sleep(1000);
  const after = (await mailbox())[0];
  check('input reports reach the core (in_tail moves)', after[3] > before[3], `in ${before[2]}/${before[3]} -> ${after[2]}/${after[3]}`);
  check('the core writes output (out_head moves, page sends it)', after[4] >= before[4] && after[5] === after[4], `out ${after[4]}/${after[5]}`);
  const ids = await page.evaluate(() => [...new Set(window.__fakeLog.map((r) => r.id.toString(16)))]);
  console.log('   reports Dolphin sent:', ids.join(' '));

  await page.evaluate(() => window.jlWiimoteFakeHid.unplug(0));
  const lost = await until(() => window.__wiimoteNews.some((n) => n.event === 'lost'), 3000);
  check("unplugged: page hears 'lost'", !!lost);
  const freed = await until(() => window.jlWiimote.state().players[0].remote === -1, 5000);
  check('Dolphin lets go of it', !!freed);

  await page.evaluate(() => window.jlWiimoteFakeHid.plug(2));
  const back = await until(() => window.jlWiimote.state().players[0].remote === 0, 8000);
  check('a remote coming back goes to player 1 again', !!back, JSON.stringify(await page.evaluate(() => window.jlWiimote.state())));

  await page.evaluate(() => window.jlWiimote.setReal(0, false));
  const ctl = await until(() => !window.jlWiimote.state().players[0].real, 3000);
  check('player 1 back on the controller', !!ctl);
} catch (e) {
  console.log('ERROR', e.message);
  ok = false;
}
const wl = logs.filter((l) => /wiimote|webhid|WIIMOTE/i.test(l));
if (wl.length) console.log('--- console (wiimote):\n' + wl.slice(-25).join('\n'));
if (!ok) console.log('--- console (last):\n' + logs.slice(-30).join('\n'));
await browser.close();
srv.close();
process.exit(ok ? 0 : 1);

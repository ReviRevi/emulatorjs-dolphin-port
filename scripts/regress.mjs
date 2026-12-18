#!/usr/bin/env node
// Regression run: every test DOL listed in test-content/expected.json, with
// AOT off and on, in headless Chromium (SwiftShader, no GPU needed). Each
// DOL draws its checksum as 16-bit rows of boxes on screen (rows 300/330,
// some more); this reads them off screenshots once they're drawn and stable,
// and compares them with the expected values. Exit code 1 if any differ.
//
//   node scripts/regress.mjs [--jobs 2] [--shard 1/4] [--only fpbench,sctest]
//       [--aot 0,1] [--env DOLPHIN_X=0 ...] [--junit results.xml]
//       [--shots dir] [--timeout 180] [--dist dist] [--dols dir] [--chrome path]
//       [--report 1|profile]  (after each case: the exit report, with --env DOLPHIN_WASM_JIT_EXIT_COUNT=1;
//       profile: the AOT profile report, with --env DOLPHIN_AOT_PROFILE=1)
//
// Serves dist/ (the page and the core) and the DOLs itself, with the
// cross-origin isolation headers threaded cores need. Needs the npm packages
// playwright and pngjs (the CI worker image has them; locally: npm i).
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { chromium } from 'playwright';
import { PNG } from 'pngjs';

const repo = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const opt = { jobs: 1, shard: '1/1', only: '', aot: '0,1', env: [], junit: '', shots: '',
              timeout: 180, report: '', dist: path.join(repo, 'dist'), dols: '', chrome: '' };
for (let i = 2; i < process.argv.length; i++) {
  const k = process.argv[i].replace(/^--/, ''), v = process.argv[++i];
  if (!(k in opt) || v === undefined) { console.error(`unknown or incomplete option: --${k}`); process.exit(2); }
  if (k === 'env') opt.env.push(v); else opt[k] = v;
}
const expected = JSON.parse(fs.readFileSync(path.join(repo, 'test-content', 'expected.json'), 'utf8'));
delete expected._comment;
const dolPath = (name) => {
  const p = opt.dols ? path.join(opt.dols, `${name}.dol`) : path.join(repo, 'test-content', name, `${name}.dol`);
  if (!fs.existsSync(p)) throw new Error(`no ${p}`);
  return p;
};
const env = Object.fromEntries(opt.env.map((e) => { const [k, v] = e.split('='); return [k, Number(v)]; }));
for (const k of Object.keys(env)) if (!k.startsWith('DOLPHIN_')) { console.error(`--env ${k}: only DOLPHIN_* switches`); process.exit(2); }

// Cases: (dol, aot) in a fixed order; a shard takes every n-th. Shards are
// counted from 1 (--shard 1/4 .. 4/4), as Jenkins names them.
const only = opt.only ? new Set(opt.only.split(',')) : null;
const [sk, sn] = opt.shard.split('/').map(Number);
if (!(Number.isInteger(sk) && Number.isInteger(sn) && sk >= 1 && sk <= sn)) {
  console.error(`--shard ${opt.shard}: want k/n with 1 <= k <= n`); process.exit(2);
}
const si = sk - 1;
let cases = [];
for (const name of Object.keys(expected).sort())
  if (!only || only.has(name))
    for (const aot of opt.aot.split(',').map(Number)) cases.push({ name, aot });
cases = cases.filter((_, i) => i % sn === si);
if (!cases.length) { console.log('no cases in this shard'); process.exit(0); }

// --- server ---
const types = { '.html': 'text/html', '.js': 'text/javascript', '.mjs': 'text/javascript', '.css': 'text/css',
                '.json': 'application/json', '.wasm': 'application/wasm', '.svg': 'image/svg+xml', '.png': 'image/png' };
const server = http.createServer((req, res) => {
  const url = decodeURIComponent(new URL(req.url, 'http://x').pathname);
  let file;
  const m = url.match(/^\/([A-Za-z0-9_-]+)\.dol$/);
  if (m && m[1] in expected) file = dolPath(m[1]);
  else {
    file = path.join(opt.dist, url === '/' ? 'index.html' : url);
    if (!file.startsWith(path.resolve(opt.dist))) { res.writeHead(403).end(); return; }
  }
  fs.readFile(file, (err, data) => {
    const h = { 'Cross-Origin-Opener-Policy': 'same-origin', 'Cross-Origin-Embedder-Policy': 'require-corp',
                'Cross-Origin-Resource-Policy': 'same-origin', 'Cache-Control': 'no-store' };
    if (err) { res.writeHead(404, h).end(); return; }
    res.writeHead(200, { ...h, 'Content-Type': types[path.extname(file)] || 'application/octet-stream' }).end(data);
  });
});
await new Promise((r) => server.listen(0, '127.0.0.1', r));
const base = `http://127.0.0.1:${server.address().port}`;

// --- reading rows: 16 boxes per row, bit b at x = (8 + 26b + 10) * 1.5 ---
// Row r's squares are 24 lines from r; read the middle one. GameCube DOLs fill
// the 4:3 canvas (1.5x); Wii DOLs ("wii": true in expected.json) boot with the
// Wii's default widescreen setting, so the 640x480 frame is shown at 16:9:
// 960x540, letterboxed from y = 90.
function readRows(png, rows, wii) {
  return rows.map((row) => {
    const y = Math.floor(wii ? 90 + (row + 12) * 1.125 : 190 + (row + 12 - 120) * 1.5);
    let v = 0;
    for (let b = 0; b < 16; b++) {
      const x = Math.floor((8 + b * 26 + 10) * 1.5), i = (y * png.width + x) * 4;
      if (png.data[i] + png.data[i + 1] + png.data[i + 2] > 600) v |= 1 << b;
    }
    return v.toString(16).padStart(4, '0');
  }).join(' ');
}

// One browser for the run; launched again if it dies (a crash in one case
// mustn't end the others).
let browser = null;
async function getBrowser() {
  if (browser && browser.isConnected()) return browser;
  browser = await chromium.launch({
    headless: true,
    ...(opt.chrome ? { executablePath: opt.chrome } : {}),
    args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--disable-dev-shm-usage',
           '--autoplay-policy=no-user-gesture-required'],
  });
  return browser;
}

// One case. Never throws: anything that goes wrong is that case's failure,
// with the page's last console lines (and its screenshot, with --shots).
async function run(c) {
  const exp = expected[c.name];
  const rows = [300, 330, ...Object.keys(exp.extra || {}).map(Number)];
  const want = [exp.rows, ...Object.values(exp.extra || {})].join(' ');
  const t0 = Date.now();
  const problems = [], tail = [];
  let got = '', prev = '', shot = null, why = '', ctx = null, report = '';
  try {
    ctx = await (await getBrowser()).newContext({ viewport: { width: 1000, height: 760 } });
    const page = await ctx.newPage();
    page.setDefaultTimeout(30000);
    page.on('console', (m) => {
      const t = m.text().slice(0, 300);
      if (m.text().includes('[jit exits]') || m.text().includes('[aot profile]')) report = m.text();
      if (t.trim()) { tail.push(t); if (tail.length > 40) tail.shift(); }
      if (/RuntimeError|Aborted|unreachable/i.test(t)) problems.push(t);
    });
    page.on('pageerror', (e) => problems.push(`pageerror: ${e.message.slice(0, 300)}`));
    page.on('crash', () => problems.push('page crashed'));
    await page.addInitScript(([e, aot]) => {
      for (const [k, v] of Object.entries(e)) globalThis[k] = v;
      globalThis.DOLPHIN_AOT = aot;
      globalThis.DOLPHIN_AOT_PIN = 1;
    }, [env, c.aot]);
    await page.goto(`${base}/?game=${c.name}.dol`);
    // Drawn and stable: not all zero (nothing drawn yet), the same twice in a row.
    const zero = rows.map(() => '0000').join(' ');
    while (Date.now() - t0 < opt.timeout * 1000) {
      await page.waitForTimeout(3000);
      shot = await page.screenshot({ timeout: 30000 });
      got = readRows(PNG.sync.read(shot), rows, !!exp.wii);
      if (got.slice(0, 9) !== '0000 0000' && got !== zero && got === prev) break;
      prev = got;
    }
    if (opt.report) {
      await page.evaluate((kind) => kind === 'profile'
        ? EJS_emulator.Module._dolphin_aot_profile_report(40)
        : EJS_emulator.Module._dolphin_wasm_jit_exit_report(), opt.report);
      for (let k = 0; k < 20 && !report; k++) await page.waitForTimeout(250);
    }
    why = /^[0 ]+$/.test(got) ? `nothing drawn in ${opt.timeout}s` :
          got !== prev ? `no stable result in ${opt.timeout}s (last read ${got})` : `got ${got}, want ${want}`;
  } catch (e) {
    why = `error: ${String(e.message || e).split('\n')[0].slice(0, 200)} (last read ${got || 'nothing'})`;
    got = `error`;
  }
  try { if (ctx) await ctx.close(); } catch { /* browser gone */ }
  const secs = (Date.now() - t0) / 1000;
  const ok = got === want && got === prev;
  if (!ok && opt.shots && shot) {
    fs.mkdirSync(opt.shots, { recursive: true });
    fs.writeFileSync(path.join(opt.shots, `${c.name}-aot${c.aot}.png`), shot);
  }
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${c.name} aot=${c.aot}: ${got}${ok ? '' : `  (${why})`}  ${secs.toFixed(0)}s`);
  for (const p of problems.slice(0, 5)) console.log(`       ${p}`);
  if (!ok) for (const t of tail) console.log(`       | ${t}`);
  if (opt.report) console.log(report || '(no report)');
  return { ...c, ok, secs, why, problems, tail: ok ? [] : tail };
}

const results = [];
let next = 0;
await Promise.all(Array.from({ length: Math.max(1, Number(opt.jobs)) }, async () => {
  while (next < cases.length) { const c = cases[next++]; results.push(await run(c)); }
}));
try { if (browser) await browser.close(); } catch { /* already gone */ }
server.close();

if (opt.junit) {
  const esc = (s) => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
  const fails = results.filter((r) => !r.ok).length;
  const xml = [`<?xml version="1.0" encoding="UTF-8"?>`,
    `<testsuite name="gc-core regression (shard ${opt.shard})" tests="${results.length}" failures="${fails}">`,
    ...results.map((r) => `  <testcase classname="aot${r.aot}" name="${esc(r.name)}" time="${r.secs.toFixed(1)}">` +
      (r.ok ? '' : `<failure message="${esc(r.why)}">${esc([r.why, ...r.problems, '', 'console (last lines):', ...r.tail].join('\n'))}</failure>`) + `</testcase>`),
    `</testsuite>`, ''].join('\n');
  fs.writeFileSync(opt.junit, xml);
}
const failed = results.filter((r) => !r.ok);
console.log(`${results.length - failed.length}/${results.length} passed`);
process.exit(failed.length ? 1 : 0);

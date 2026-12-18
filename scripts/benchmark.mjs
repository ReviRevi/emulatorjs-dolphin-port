#!/usr/bin/env node
// Benchmark: how fast the emulated CPU runs the benchmark DOLs listed in
// test-content/bench.json, for one core (--dist) and optionally against a
// baseline core (--base, e.g. main's dist/), in headless Chromium.
//
// Speed is the emulated frame rate with the frame limiter off (EmulatorJS
// fast forward, unlimited) and Dolphin's clock fixed at 100% (no dynamic
// clock, no overclock), so a frame is always the same amount of emulated CPU
// work: 60 emulated frames a second = 100% speed. The benchmark DOLs never
// idle (after their checksum they keep working), so this is CPU-bound. Each
// case boots, warms up (the JIT/AOT compiles), then counts frames for
// --seconds. Base and new runs alternate (base, new, base, new...) so a slow
// moment on the machine hits both; the median of --reps runs each is kept.
// Runs of the same core vary by several percent (more on a busy machine), so
// a case only counts as slower when every one of its runs was slower than
// every base run, as well as the medians differing by more than --threshold.
// Exit code 1 if a case got more than --threshold percent slower than base
// with no overlap between the two sides' runs, or failed to run.
//
//   node scripts/benchmark.mjs [--dist dist] [--base dir] [--only fsbench,cpubench]
//       [--reps 5] [--seconds 8] [--warmup 8] [--aot 1] [--threshold 5] [--ff 1 (0: limiter on)]
//       [--env DOLPHIN_X=0 ...]       (switches for the new core's runs only, e.g. to A/B one switch)
//       [--base-env DOLPHIN_X=0 ...]  (switches for the base runs only)
//       [--shard 1/4] [--json bench.json] [--junit bench.xml] [--summary bench.txt (a line per case)]
//       [--timeout 120] [--chrome path]
//
// Needs the npm package playwright (the CI worker image has it).
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { chromium } from 'playwright';

const repo = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const opt = { dist: path.join(repo, 'dist'), base: '', only: '', reps: 5, seconds: 8, warmup: 8, aot: 1,
              threshold: 5, ff: 1, env: [], 'base-env': [], shard: '1/1', json: '', junit: '', summary: '', timeout: 120, chrome: '' };
for (let i = 2; i < process.argv.length; i++) {
  const k = process.argv[i].replace(/^--/, ''), v = process.argv[++i];
  if (!(k in opt) || v === undefined) { console.error(`unknown or incomplete option: --${k}`); process.exit(2); }
  if (Array.isArray(opt[k])) opt[k].push(v); else opt[k] = v;
}
const parseEnv = (list) => Object.fromEntries(list.map((e) => {
  const m = e.match(/^(DOLPHIN_[A-Z0-9_]+)=(-?\d+)$/);
  if (!m) { console.error(`${e}: want DOLPHIN_NAME=number`); process.exit(2); }
  return [m[1], Number(m[2])];
}));
const envNew = parseEnv(opt.env), envBase = parseEnv(opt['base-env']);
const bench = JSON.parse(fs.readFileSync(path.join(repo, 'test-content', 'bench.json'), 'utf8'));
delete bench._comment;
const only = opt.only ? new Set(opt.only.split(',')) : null;
const [sk, sn] = opt.shard.split('/').map(Number);
if (!(Number.isInteger(sk) && Number.isInteger(sn) && sk >= 1 && sk <= sn)) { console.error(`--shard ${opt.shard}: want k/n`); process.exit(2); }
const names = Object.keys(bench).sort().filter((n) => !only || only.has(n)).filter((_, i) => i % sn === sk - 1);
if (!names.length) { console.log('no cases in this shard'); process.exit(0); }
const sides = opt.base ? ['base', 'new'] : ['new'];
const roots = { new: path.resolve(opt.dist), base: opt.base ? path.resolve(opt.base) : '' };

// --- server: /new/... and /base/... are the two dists; /<side>/<name>.dol the DOLs ---
const types = { '.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css', '.json': 'application/json',
                '.wasm': 'application/wasm', '.svg': 'image/svg+xml', '.png': 'image/png' };
const server = http.createServer((req, res) => {
  const url = decodeURIComponent(new URL(req.url, 'http://x').pathname);
  const h = { 'Cross-Origin-Opener-Policy': 'same-origin', 'Cross-Origin-Embedder-Policy': 'require-corp',
              'Cross-Origin-Resource-Policy': 'same-origin', 'Cache-Control': 'no-store' };
  const m = url.match(/^\/(new|base)(\/.*)$/);
  if (!m || !roots[m[1]]) { res.writeHead(404, h).end(); return; }
  let file;
  const dol = m[2].match(/^\/([A-Za-z0-9_-]+)\.dol$/);
  if (dol && dol[1] in bench) file = path.join(repo, 'test-content', dol[1], `${dol[1]}.dol`);
  else {
    file = path.join(roots[m[1]], m[2] === '/' ? 'index.html' : m[2]);
    if (!file.startsWith(roots[m[1]])) { res.writeHead(403, h).end(); return; }
  }
  fs.readFile(file, (err, data) => {
    if (err) { res.writeHead(404, h).end(); return; }
    res.writeHead(200, { ...h, 'Content-Type': types[path.extname(file)] || 'application/octet-stream' }).end(data);
  });
});
await new Promise((r) => server.listen(0, '127.0.0.1', r));
const origin = `http://127.0.0.1:${server.address().port}`;

let browser = null;
async function getBrowser() {
  if (browser && browser.isConnected()) return browser;
  browser = await chromium.launch({
    headless: true,
    ...(opt.chrome ? { executablePath: opt.chrome } : {}),
    args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--disable-dev-shm-usage',
           '--autoplay-policy=no-user-gesture-required', '--disable-renderer-backgrounding',
           '--disable-background-timer-throttling'],
  });
  return browser;
}

// One timed run: emulated frames per second, or null (with why).
async function run(name, side) {
  const env = side === 'new' ? envNew : envBase;
  const problems = [];
  let ctx = null;
  try {
    ctx = await (await getBrowser()).newContext({ viewport: { width: 1000, height: 760 } });
    const page = await ctx.newPage();
    page.on('console', (m) => { if (/RuntimeError|Aborted|unreachable/i.test(m.text())) problems.push(m.text().slice(0, 200)); });
    page.on('pageerror', (e) => { if (!/Failed to fetch/.test(e.message)) problems.push(`pageerror: ${e.message.slice(0, 200)}`); });
    page.on('crash', () => problems.push('page crashed'));
    await page.addInitScript(([e, aot]) => {
      globalThis.DOLPHIN_AOT = aot;
      globalThis.DOLPHIN_AOT_PIN = 1;
      globalThis.DOLPHIN_DYNAMIC_CLOCK = 0;  // fixed 100% clock: the same CPU work per frame
      globalThis.DOLPHIN_CPU_CLOCK = 100;
      for (const [k, v] of Object.entries(e)) globalThis[k] = v;
    }, [env, Number(opt.aot)]);
    const ff = Number(opt.ff);
    await page.goto(`${origin}/${side}/?game=${name}.dol`);
    const frame = () => page.evaluate(() => { try { return window.EJS_emulator.gameManager.getFrameNum(); } catch { return 0; } });
    const t0 = Date.now();
    while ((await frame()) < 2) {
      if (Date.now() - t0 > opt.timeout * 1000) throw new Error(`didn't start in ${opt.timeout}s`);
      if (problems.length) throw new Error(problems[0]);
      await page.waitForTimeout(200);
    }
    // Frame limiter off: fast forward with no ratio cap.
    if (ff) await page.evaluate(() => { const g = window.EJS_emulator.gameManager; g.setFastForwardRatio(0); g.toggleFastForward(1); });
    await page.waitForTimeout(opt.warmup * 1000);
    const f0 = await frame(), s0 = performance.now();
    await page.waitForTimeout(opt.seconds * 1000);
    const f1 = await frame(), s1 = performance.now();
    if (problems.length) throw new Error(problems[0]);
    if (f1 <= f0) throw new Error('no frames while timing');
    return { fps: (f1 - f0) / ((s1 - s0) / 1000) };
  } catch (e) {
    return { fps: null, why: String(e.message || e).split('\n')[0].slice(0, 200) };
  } finally {
    try { if (ctx) await ctx.close(); } catch { /* browser gone */ }
  }
}

const median = (a) => { const s = [...a].sort((x, y) => x - y); const n = s.length; return n ? (n % 2 ? s[n >> 1] : (s[n / 2 - 1] + s[n / 2]) / 2) : null; };
const pct = (fps) => fps === null ? 'n/a' : `${(fps / 60 * 100).toFixed(1)}%`;
const results = [];
for (const name of names) {
  const runs = { base: [], new: [] }, why = [];
  for (let r = 0; r < Number(opt.reps); r++)
    for (const side of sides) {
      const x = await run(name, side);
      if (x.fps === null) why.push(`${side}: ${x.why}`); else runs[side].push(x.fps);
      console.log(`  ${name} ${side} #${r + 1}: ${x.fps === null ? `FAILED (${x.why})` : `${x.fps.toFixed(2)} fps (${pct(x.fps)})`}`);
    }
  const b = median(runs.base), n = median(runs.new);
  const change = b && n ? (n / b - 1) * 100 : null;
  const failed = n === null || (opt.base && b === null);
  // Slower only if it's past the threshold and every new run was slower than
  // every base run (one noisy run either way doesn't count).
  const slower = change !== null && change < -Number(opt.threshold) && Math.max(...runs.new) < Math.min(...runs.base);
  results.push({ name, base: b, new: n, change, failed, slower, runs, why });
  const line = opt.base
    ? `${name}: ${pct(b)} -> ${pct(n)} (${change === null ? 'n/a' : `${change >= 0 ? '+' : ''}${change.toFixed(1)}%`})`
    : `${name}: ${pct(n)}`;
  console.log(`${failed ? 'FAIL' : slower ? 'SLOW' : 'ok  '} ${line}`);
}
try { if (browser) await browser.close(); } catch { /* gone */ }
server.close();

if (opt.json) fs.writeFileSync(opt.json, JSON.stringify({ aot: Number(opt.aot), reps: Number(opt.reps), seconds: Number(opt.seconds),
  env: envNew, baseEnv: envBase, results }, null, 1));
if (opt.summary) fs.writeFileSync(opt.summary, results.map((r) => r.failed ? `${r.name}: didn't run`
  : `${r.name} ${pct(r.new)}${opt.base ? ` (base ${pct(r.base)}, ${r.change >= 0 ? '+' : ''}${r.change.toFixed(1)}%${r.slower ? ', SLOWER' : ''})` : ''}`).join('\n') + '\n');
if (opt.junit) {
  const esc = (s) => String(s).replace(/[<>&"]/g, (c) => ({ '<': '&lt;', '>': '&gt;', '&': '&amp;', '"': '&quot;' }[c]));
  const bad = results.filter((r) => r.failed || r.slower);
  fs.writeFileSync(opt.junit, `<?xml version="1.0" encoding="UTF-8"?>\n<testsuite name="benchmark" tests="${results.length}" failures="${bad.length}">\n` +
    results.map((r) => `<testcase classname="benchmark" name="${esc(r.name)}">` +
      (r.failed ? `<failure message="didn't run">${esc(r.why.join('\n'))}</failure>` :
       r.slower ? `<failure message="${esc(`${r.change.toFixed(1)}% slower than base`)}">${esc(`base ${pct(r.base)}, new ${pct(r.new)}; runs ${JSON.stringify(r.runs)}`)}</failure>` : '') +
      `<system-out>${esc(`base ${pct(r.base)} new ${pct(r.new)} change ${r.change === null ? 'n/a' : r.change.toFixed(1) + '%'}`)}</system-out></testcase>`).join('\n') +
    '\n</testsuite>\n');
}
process.exit(results.some((r) => r.failed || r.slower) ? 1 : 0);

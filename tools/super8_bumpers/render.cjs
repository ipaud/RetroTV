#!/usr/bin/env node
// Renders bumpers.html's five scenes to 05_neon.mp4 ... 09_cinetica.mp4 (640x480, 24 fps, 5 s, with sound).
//   cd tools/super8_bumpers && npm install
//   node render.cjs ../../assets/super8_c.png ../../assets/transiciones [scene ...]
//   node render.cjs <logo.png> --serve      only serve the page, to preview it in a browser
// Uses the installed Google Chrome (CHROME=/path to change it) and ffmpeg.
const http = require('http'), fs = require('fs'), path = require('path'), { spawn } = require('child_process');
const { chromium } = require('playwright-core');

const FPS = 24, SECS = 5, PORT = 8765;
const CHROME = process.env.CHROME || '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome';
// name, second of the hit (the boom and the whoosh peak line up with it)
const SCENES = [[1, '05_neon', 1.7], [2, '06_particulas', 2.7], [3, '07_liquido', 1.4], [4, '08_mosaico', 2.4], [5, '09_cinetica', 1.95]];

function audioGraph(hit) {
  const whoosh = `anoisesrc=c=pink:a=0.6:d=${SECS},highpass=f=250,lowpass=f=6000,` +
    `volume='1.3*exp(-pow((t-${hit}+0.35)/0.32,2))+0.5*exp(-pow((t-4.4)/0.4,2))':eval=frame`;
  const boom = `aevalsrc='0.9*sin(2*PI*52*t)*exp(-5*(t-${hit}))*gte(t,${hit})+0.25*sin(2*PI*104*t)*exp(-9*(t-${hit}))*gte(t,${hit})':d=${SECS}`;
  return { whoosh, boom };
}

function serve(logo) {
  const html = path.join(__dirname, 'bumpers.html');
  const srv = http.createServer((req, res) => {
    const file = req.url.startsWith('/logo.png') ? logo : req.url.startsWith('/bumpers.html') ? html : null;
    if (!file) { res.writeHead(404).end(); return; }
    res.writeHead(200, { 'Content-Type': file.endsWith('.png') ? 'image/png' : 'text/html' }).end(fs.readFileSync(file));
  });
  return new Promise(ok => srv.listen(PORT, '127.0.0.1', () => ok(srv)));
}

async function renderScene(page, [b, name, hit], outDir) {
  const { whoosh, boom } = audioGraph(hit);
  const out = path.join(outDir, `${name}.mp4`);
  const ff = spawn('ffmpeg', ['-v', 'error', '-y', '-f', 'image2pipe', '-framerate', String(FPS), '-vcodec', 'mjpeg', '-i', '-',
    '-f', 'lavfi', '-i', whoosh, '-f', 'lavfi', '-i', boom,
    '-filter_complex', '[1:a][2:a]amix=inputs=2:duration=first:normalize=0,volume=1.6,afade=t=out:st=4.7:d=0.3,alimiter=limit=0.9[a]',
    '-map', '0:v', '-map', '[a]', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-crf', '17', '-c:a', 'aac', '-shortest', out],
    { stdio: ['pipe', 'inherit', 'inherit'] });
  const done = new Promise((ok, bad) => ff.on('close', c => (c ? bad(new Error(`ffmpeg failed on ${name}`)) : ok())));
  for (let i = 0; i < FPS * SECS; i++) {
    const url = await page.evaluate(([s, t]) => window.renderFrame(s, t), [b, i / FPS]);
    if (!ff.stdin.write(Buffer.from(url.split(',')[1], 'base64'))) await new Promise(r => ff.stdin.once('drain', r));
  }
  ff.stdin.end();
  await done;
  console.log('made', out);
}

(async () => {
  const [logo, outDir, ...rest] = process.argv.slice(2);
  if (!logo || !outDir) { console.error('usage: render.cjs <logo.png> <out_dir|--serve> [scene 1-5 ...]'); process.exit(2); }
  const srv = await serve(path.resolve(logo));
  if (outDir === '--serve') { console.log(`http://127.0.0.1:${PORT}/bumpers.html?b=1  (b = 1..5)`); return; }
  fs.mkdirSync(outDir, { recursive: true });
  const browser = await chromium.launch({ executablePath: CHROME, headless: true });
  try {
    const page = await browser.newPage({ viewport: { width: 640, height: 480 } });
    page.on('pageerror', e => { console.error('page error:', e.message); process.exit(1); });
    await page.goto(`http://127.0.0.1:${PORT}/bumpers.html`);
    await page.evaluate(() => window.ready);
    const pick = rest.length ? SCENES.filter(s => rest.includes(String(s[0]))) : SCENES;
    for (const s of pick) await renderScene(page, s, outDir);
  } finally { await browser.close(); srv.close(); }
})().catch(e => { console.error(e); process.exit(1); });

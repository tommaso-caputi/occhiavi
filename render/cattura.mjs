// Uso: node cattura.mjs [still|video|prova]   (serve un server http sulla cartella render, porta 8765)
import puppeteer from 'puppeteer-core';
import { mkdirSync, rmSync } from 'fs';
import { execFileSync } from 'child_process';
const mode = process.argv[2] ?? 'prova';
const browser = await puppeteer.launch({
  executablePath: '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
  headless: 'new', args: ['--use-angle=metal', '--enable-gpu-rasterization', '--ignore-gpu-blocklist'] });
const page = await browser.newPage();
page.on('console', m => console.log('[pagina]', m.text()));
page.on('pageerror', e => console.log('[errore]', e.message));
async function open(w, h, dpr) {
  await page.setViewport({ width: w, height: h, deviceScaleFactor: dpr });
  await page.goto('http://localhost:8765/scena.html?capture', { waitUntil: 'networkidle0' });
  await page.waitForFunction('window.pronto === true', { timeout: 60000 });
}
const shot = (path, q) => page.screenshot({ path, ...(path.endsWith('.jpg') ? { type: 'jpeg', quality: q ?? 92 } : {}) });

if (mode === 'prova') {
  await open(1280, 720, 1);
  for (const t of [4, 8, 15, 19, 23.5, 26, 34]) { await page.evaluate(t => setT(t), t); await shot(`/private/tmp/claude-501/s/748282652047/scratchpad/prova-${t}.jpg`, 80); }
}
if (mode === 'still') {
  await open(1600, 1000, 2);
  await page.evaluate(() => still({ cam: [-32, 16, 128, 0, -1, 0], eyes: { open: 1 }, screen: 1 }));
  await shot('render-montato.png');
  await page.evaluate(() => still({ cam: [-62, 14, 240, 0, -2, 0], explode: 1, eyes: { open: 1 }, screen: 1 }));
  await shot('render-esploso.png');
  await page.evaluate(() => still({ cam: [150, 18, 128, 0, -1, 0], screen: 1 }));
  await shot('render-retro.png');
}
if (mode === 'video') {
  const fps = 30, dir = '/private/tmp/claude-501/s/748282652047/scratchpad/frames';
  rmSync(dir, { recursive: true, force: true }); mkdirSync(dir, { recursive: true });
  await open(1920, 1080, 1);
  const T = await page.evaluate(() => window.T_END);
  const n = Math.round(T * fps);
  for (let i = 0; i <= n; i++) {
    await page.evaluate(t => setT(t), i / fps);
    await shot(`${dir}/${String(i).padStart(5, '0')}.jpg`, 93);
    if (i % 150 === 0) console.log('fotogramma', i, '/', n);
  }
  execFileSync('ffmpeg', ['-y', '-loglevel', 'error', '-framerate', String(fps), '-i', `${dir}/%05d.jpg`,
    '-c:v', 'libx264', '-preset', 'slow', '-crf', '18', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', 'assemblaggio.mp4']);
  console.log('assemblaggio.mp4 scritto');
}
await browser.close();

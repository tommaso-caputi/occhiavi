// Scena 3D di Occhiavi: basette prese da pcb.json (generato da esporta.py), moduli disegnati qui.
// Unita': millimetri. Mondo: X a destra, Y in alto, Z verso chi guarda il display.
// Ogni basetta ha un riferimento locale visto dal suo lato esterno (z locale verso l'esterno).
import * as THREE from 'three';
import { RoomEnvironment } from 'three/addons/environments/RoomEnvironment.js';
import { RoundedBoxGeometry } from 'three/addons/geometries/RoundedBoxGeometry.js';

const PCB = await (await fetch('./pcb.json')).json();
const params = new URLSearchParams(location.search);
const CAPTURE = params.has('capture');

// ------------------------------------------------------------ renderer e scena
const renderer = new THREE.WebGLRenderer({ antialias: true, preserveDrawingBuffer: CAPTURE });
renderer.setPixelRatio(CAPTURE ? 1 : Math.min(devicePixelRatio, 2));
renderer.setSize(innerWidth, innerHeight);
renderer.toneMapping = THREE.ACESFilmicToneMapping;
renderer.toneMappingExposure = 1.05;
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = THREE.PCFShadowMap;
document.body.appendChild(renderer.domElement);

const scene = new THREE.Scene();
scene.background = new THREE.Color(0xe9ebe8);
const pmrem = new THREE.PMREMGenerator(renderer);
scene.environment = pmrem.fromScene(new RoomEnvironment(), 0.04).texture;
scene.environmentIntensity = 0.85;

const camera = new THREE.PerspectiveCamera(30, innerWidth / innerHeight, 1, 2000);
const sun = new THREE.DirectionalLight(0xffffff, 1.6);
sun.position.set(60, 140, 90);
sun.castShadow = true;
sun.shadow.mapSize.set(2048, 2048);
Object.assign(sun.shadow.camera, { left: -90, right: 90, top: 90, bottom: -90, near: 10, far: 400 });
sun.shadow.bias = -0.0004;
scene.add(sun, new THREE.HemisphereLight(0xffffff, 0x8a8f8c, 0.5));
const floor = new THREE.Mesh(new THREE.PlaneGeometry(600, 600), new THREE.ShadowMaterial({ opacity: 0.13 }));
floor.rotation.x = -Math.PI / 2; floor.position.y = -40; floor.receiveShadow = true;
scene.add(floor);

addEventListener('resize', () => {
  camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix();
  renderer.setSize(innerWidth, innerHeight);
});

// ------------------------------------------------------------ materiali
const mat = {
  black: new THREE.MeshStandardMaterial({ color: 0x18191b, roughness: 0.55 }),
  plastic: new THREE.MeshStandardMaterial({ color: 0x111111, roughness: 0.4 }),
  chip: new THREE.MeshStandardMaterial({ color: 0x232426, roughness: 0.6 }),
  metal: new THREE.MeshStandardMaterial({ color: 0xd4d6d8, metalness: 1, roughness: 0.28 }),
  tin: new THREE.MeshStandardMaterial({ color: 0xc9ccce, metalness: 1, roughness: 0.22 }),
  gold: new THREE.MeshStandardMaterial({ color: 0xe0b45a, metalness: 1, roughness: 0.3 }),
  glass: new THREE.MeshStandardMaterial({ color: 0x07080a, roughness: 0.08, metalness: 0.3 }),
  white: new THREE.MeshStandardMaterial({ color: 0xf1f1ee, roughness: 0.5 }),
  ceramic: new THREE.MeshStandardMaterial({ color: 0x6b5a48, roughness: 0.7 }),
  red: new THREE.MeshStandardMaterial({ color: 0xc8352c, roughness: 0.45 }),
  wireRed: new THREE.MeshStandardMaterial({ color: 0xd2312a, roughness: 0.5 }),
  wireBlack: new THREE.MeshStandardMaterial({ color: 0x151515, roughness: 0.5 }),
  ledRed: new THREE.MeshStandardMaterial({ color: 0xff3b30, roughness: 0.3, emissive: 0x400000 }),
  ledBlue: new THREE.MeshStandardMaterial({ color: 0x3b7bff, roughness: 0.3, emissive: 0x000a30 }),
  pouch: new THREE.MeshStandardMaterial({ color: 0xbfc3c7, metalness: 0.75, roughness: 0.38 }),
  kapton: new THREE.MeshStandardMaterial({ color: 0xd99a2b, roughness: 0.35, transparent: true, opacity: 0.92 }),
  fpc: new THREE.MeshStandardMaterial({ color: 0xc98a2a, roughness: 0.4 }),
  copper: new THREE.MeshStandardMaterial({ color: 0xc98a5a, metalness: 1, roughness: 0.3 }),
};

function mesh(geo, m, x = 0, y = 0, z = 0) {
  const o = new THREE.Mesh(geo, m);
  o.position.set(x, y, z); o.castShadow = true; o.receiveShadow = true;
  return o;
}
const box = (w, h, d, m, x, y, z) => mesh(new THREE.BoxGeometry(w, h, d), m, x, y, z);
const rbox = (w, h, d, r, m, x, y, z) => mesh(new RoundedBoxGeometry(w, h, d, 3, r), m, x, y, z);

// coordinate della basetta (x a destra, y in basso, mm) -> locale
const L = (x, y) => [x - 16, 28 - y];

// ------------------------------------------------------------ texture con canvas
function canvasTex(wmm, hmm, ppm, draw) {
  const c = document.createElement('canvas');
  c.width = Math.round(wmm * ppm); c.height = Math.round(hmm * ppm);
  const g = c.getContext('2d');
  g.scale(ppm, ppm);
  draw(g);
  const t = new THREE.CanvasTexture(c);
  t.colorSpace = THREE.SRGBColorSpace;
  t.anisotropy = 8;
  return t;
}

function boardTexture(b, side) {
  // side 'F' = lato esterno, 'B' = lato batteria (specchiato: lo si guarda da dietro)
  return canvasTex(32, 56, 22, g => {
    const X = x => side === 'B' ? 32 - x : x;
    g.fillStyle = '#1f6b47'; g.fillRect(0, 0, 32, 56);
    g.lineCap = 'round'; g.lineJoin = 'round';
    g.strokeStyle = '#2f8c5a';
    for (const t of b.tracks) {
      if (t.layer !== side + '.Cu') continue;
      g.lineWidth = t.w; g.beginPath();
      t.pts.forEach(([x, y], i) => i ? g.lineTo(X(x), y) : g.moveTo(X(x), y));
      g.stroke();
    }
    // sagome dei moduli in serigrafia (solo lato esterno)
    if (side === 'F') {
      g.strokeStyle = '#f2f2ee'; g.lineWidth = 0.15;
      for (const p of b.parts) {
        if (!'USD'.includes(p.ref[0])) continue;
        const [x0, y0, x1, y1] = p.outline;
        const a = Math.max(x0, 0.25), c = Math.min(x1, 31.75), d = Math.max(y0, 0.25), e = Math.min(y1, 55.75);
        g.strokeRect(a, d, c - a, e - d);
      }
    }
    for (const p of b.parts) for (const pad of p.pads) {
      if (pad.kind === 'smd') {
        if (side !== 'F') continue;
        g.fillStyle = '#d8ad55'; g.fillRect(X(pad.x) - 0.7, pad.y - 0.5, 1.4, 1.0); continue;
      }
      const r = { tht: 0.85, small: 0.8, big: 0.9 }[pad.kind];
      g.fillStyle = '#d8ad55';
      if (pad.num === '1' && pad.kind !== 'small') g.fillRect(X(pad.x) - r, pad.y - r, 2 * r, 2 * r);
      else { g.beginPath(); g.arc(X(pad.x), pad.y, r, 0, 7); g.fill(); }
      g.fillStyle = '#0d0f0e'; g.beginPath(); g.arc(X(pad.x), pad.y, 0.5, 0, 7); g.fill();
    }
    for (const v of b.vias) {
      g.fillStyle = '#d8ad55'; g.beginPath(); g.arc(X(v.x), v.y, 0.4, 0, 7); g.fill();
      g.fillStyle = '#0d0f0e'; g.beginPath(); g.arc(X(v.x), v.y, 0.2, 0, 7); g.fill();
    }
    g.fillStyle = '#f2f2ee'; g.textAlign = 'center'; g.textBaseline = 'middle';
    for (const t of b.texts) {
      if (t.layer !== side + '.SilkS') continue;
      g.font = `600 ${t.size}px Helvetica, Arial`;
      g.fillText(t.s, X(t.x), t.y);
    }
  });
}

function makeBoard(b) {
  const edge = new THREE.MeshStandardMaterial({ color: 0x2a5a3e, roughness: 0.7 });
  const face = t => new THREE.MeshStandardMaterial({ map: t, roughness: 0.42, metalness: 0.05 });
  const m = [edge, edge, edge, edge, face(boardTexture(b, 'F')), face(boardTexture(b, 'B'))];
  const o = mesh(new THREE.BoxGeometry(32, 56, 1.6), m, 0, 0, -0.8);
  return o;
}

// stagnatura sul lato batteria, per ogni pin passante
function solderJoints(group, pads, long = 1.0) {
  for (const p of pads) {
    if (p.kind === 'smd') continue;
    const [x, y] = L(p.x, p.y);
    const cone = mesh(new THREE.ConeGeometry(0.85, 0.9, 20), mat.tin, x, y, -1.6 - 0.45);
    cone.rotation.x = -Math.PI / 2;
    const pin = mesh(new THREE.CylinderGeometry(0.28, 0.28, long, 8), mat.tin, x, y, -1.6 - long / 2);
    pin.rotation.x = Math.PI / 2;
    group.add(cone, pin);
  }
}

function labelPlane(w, h, draw, z, x = 0, y = 0, ppm = 30) {
  const t = canvasTex(w, h, ppm, draw);
  const o = new THREE.Mesh(new THREE.PlaneGeometry(w, h), new THREE.MeshStandardMaterial({ map: t, transparent: true, roughness: 0.5 }));
  o.position.set(x, y, z);
  return o;
}
const silk = (g, s, x, y, size, color = '#f2f2ee') => {
  g.fillStyle = color; g.font = `600 ${size}px Helvetica, Arial`; g.textAlign = 'center'; g.textBaseline = 'middle';
  g.fillText(s, x, y);
};

function usbC(x, y, z) {
  const g = new THREE.Group();
  g.add(rbox(8.94, 7.35, 3.16, 1.2, mat.metal, 0, 0, 0));
  g.add(rbox(8.0, 0.4, 2.3, 0.9, mat.plastic, 0, -3.55, 0));
  g.add(box(6.6, 0.2, 0.7, mat.white, 0, -3.62, 0));
  g.position.set(x, y, z);
  return g;
}

// ------------------------------------------------------------ moduli
function esp32(part) {
  const g = new THREE.Group();
  const [cx, cy] = L(9.65, 43.25);
  const pcbT = canvasTex(18, 22.5, 30, c => {
    c.fillStyle = '#141516'; c.fillRect(0, 0, 18, 22.5);
    c.fillStyle = '#d8ad55';
    for (let k = 0; k < 8; k++) {
      const yy = 22.5 - (2.4 + 2.54 * k) + 0.05;
      c.beginPath(); c.arc(1.38, yy, 0.7, 0, 7); c.fill();
      c.beginPath(); c.arc(16.62, yy, 0.7, 0, 7); c.fill();
    }
    silk(c, 'ESP32-C3', 9, 3.2, 1.5); silk(c, 'SuperMini', 9, 5.0, 1.1);
    const l = ['5V', 'G', '3.3', '4', '3', '2', '1', '0'], r = ['5', '6', '7', '8', '9', '10', '20', '21'];
    for (let k = 0; k < 8; k++) {
      const yy = 22.5 - (2.4 + 2.54 * k);
      silk(c, l[k], 3.6, yy, 0.8); silk(c, r[k], 14.4, yy, 0.8);
    }
  });
  const pcbM = [mat.black, mat.black, mat.black, mat.black, new THREE.MeshStandardMaterial({ map: pcbT, roughness: 0.45 }), mat.black];
  g.add(mesh(new THREE.BoxGeometry(18, 22.5, 1.0), pcbM, cx, cy, 0.6));
  const chipT = canvasTex(5, 5, 60, c => { c.fillStyle = '#2a2b2d'; c.fillRect(0, 0, 5, 5); silk(c, 'ESP32-C3', 2.5, 2.1, 0.75, '#9a9c9f'); silk(c, 'FH4', 2.5, 3.1, 0.6, '#9a9c9f'); });
  const chip = mesh(new THREE.BoxGeometry(5, 5, 0.85), [mat.chip, mat.chip, mat.chip, mat.chip, new THREE.MeshStandardMaterial({ map: chipT, roughness: 0.6 }), mat.chip]);
  chip.position.set(...L(9.65, 41.2), 1.1 + 0.43); g.add(chip);
  g.add(box(6.5, 1.8, 1.0, mat.ceramic, ...L(9.65, 34.6), 1.6));
  g.add(rbox(2.0, 1.6, 0.7, 0.2, mat.metal, ...L(13.4, 44.6), 1.45));
  g.add(box(2.9, 1.6, 1.0, mat.chip, ...L(5.3, 45.6), 1.6));
  for (const x of [4.3, 15.0]) {
    g.add(box(3.0, 4.0, 1.2, mat.white, ...L(x, 50.3), 1.7));
    g.add(box(1.3, 1.6, 0.6, mat.plastic, ...L(x, 50.3), 2.5));
  }
  g.add(box(1.0, 0.5, 0.4, mat.ledRed, ...L(9.65, 47.4), 1.3));
  g.add(usbC(...L(9.65, 51.8), 1.1 + 1.58));
  solderJoints(g, part.pads, 0.4);
  return g;
}

function oled(part, screen) {
  const g = new THREE.Group();
  g.add(box(10.16, 2.54, 2.5, mat.plastic, ...L(16, 3.87), 1.25));
  for (const p of part.pads) g.add(box(0.64, 0.64, 6.0, mat.gold, ...L(p.x, p.y), 0.9));
  const pcbT = canvasTex(27, 28, 26, c => {
    c.fillStyle = '#1f4fa3'; c.fillRect(0, 0, 27, 28);
    c.fillStyle = '#0d1d3d';
    for (const [x, y] of [[2, 2], [25, 2], [2, 26], [25, 26]]) { c.beginPath(); c.arc(x, y, 1.1, 0, 7); c.fill(); }
    ['GND', 'VCC', 'SCL', 'SDA'].forEach((s, k) => silk(c, s, 9.69 + 2.54 * k, 3.3, 0.85));
  });
  const blue = new THREE.MeshStandardMaterial({ color: 0x1f4fa3, roughness: 0.5 });
  g.add(mesh(new THREE.BoxGeometry(27, 28, 1.0), [blue, blue, blue, blue, new THREE.MeshStandardMaterial({ map: pcbT, roughness: 0.45 }), blue], ...L(16, 16.4), 3.0));
  g.add(box(26.7, 19.3, 1.25, mat.glass, ...L(16, 17.6), 3.5 + 0.63));
  g.add(box(12, 2.2, 0.2, mat.fpc, ...L(16, 28.2), 3.6));
  screen.position.set(...L(16, 16.4), 4.77);
  g.add(screen);
  return g;
}

function ttp223(part) {
  const g = new THREE.Group();
  g.add(box(7.62, 2.54, 2.0, mat.plastic, ...L(24.89, 49.6), 1.0));
  for (const p of part.pads) g.add(box(0.64, 0.64, 5.4, mat.gold, ...L(p.x, p.y), 0.6));
  const t = canvasTex(11, 15, 40, c => {
    c.fillStyle = '#c0302a'; c.fillRect(0, 0, 11, 15);
    c.strokeStyle = '#f2f2ee'; c.lineWidth = 0.18; c.beginPath(); c.arc(5.5, 5.6, 4.0, 0, 7); c.stroke();
    silk(c, 'TOUCH', 5.5, 5.6, 1.0);
    silk(c, 'TTP223', 5.5, 11.0, 0.9);
    ['GND', 'I/O', 'VCC'].forEach((s, k) => silk(c, s, 2.96 + 2.54 * k, 12.4, 0.65));
    c.fillStyle = '#d8ad55'; [2.96, 5.5, 8.04].forEach(x => { c.beginPath(); c.arc(x, 13.6, 0.75, 0, 7); c.fill(); });
  });
  const red = mat.red;
  g.add(mesh(new THREE.BoxGeometry(11, 15, 1.0), [red, red, red, red, new THREE.MeshStandardMaterial({ map: t, roughness: 0.45 }), red], ...L(24.9, 43.5), 2.5));
  g.add(box(1.6, 2.9, 1.0, mat.chip, ...L(27.7, 46.0), 3.5));
  g.add(box(1.0, 0.5, 0.4, mat.ledRed, ...L(21.3, 46.4), 3.2));
  solderJoints(g, part.pads, 1.0);
  return g;
}

function tp4056(part) {
  const g = new THREE.Group();
  const t = canvasTex(17, 28, 30, c => {
    c.fillStyle = '#2350a8'; c.fillRect(0, 0, 17, 28);
    const pads = [[1.4, 'OUT+'], [5.8, 'B+'], [11.2, 'B-'], [15.6, 'OUT-']];
    for (const [x, s] of pads) {
      c.fillStyle = '#d8ad55'; c.fillRect(x - 1.1, 0.8, 2.2, 2.4);
      c.fillStyle = '#0d0f0e'; c.beginPath(); c.arc(x, 2.0, 0.5, 0, 7); c.fill();
      silk(c, s, x, 4.2, 0.85);
    }
    silk(c, 'TP4056H', 8.5, 12.4, 1.2); silk(c, '1A USB-C', 8.5, 14.0, 0.9);
    silk(c, 'IN+', 2.2, 25, 0.8); silk(c, 'IN-', 14.8, 25, 0.8);
  });
  const blue = new THREE.MeshStandardMaterial({ color: 0x2350a8, roughness: 0.5 });
  g.add(mesh(new THREE.BoxGeometry(17, 28, 1.0), [blue, blue, blue, blue, new THREE.MeshStandardMaterial({ map: t, roughness: 0.45 }), blue], ...L(16, 41.5), 0.6));
  const sop = (w, h, x, y) => {
    const s = new THREE.Group();
    s.add(box(w, h, 1.4, mat.chip, 0, 0, 0.8));
    const n = 4;
    for (let k = 0; k < n; k++) for (const side of [-1, 1])
      s.add(box(0.4, 0.9, 0.25, mat.tin, -w / 2 + 0.6 + k * (w - 1.2) / (n - 1), side * (h / 2 + 0.35), 0.15));
    s.position.set(...L(x, y), 1.1); return s;
  };
  g.add(sop(4.9, 3.9, 16, 44.5));
  g.add(sop(2.9, 1.6, 12.2, 35.2));
  g.add(sop(3.0, 2.2, 19.8, 35.2));
  g.add(box(1.6, 0.8, 0.6, mat.ledRed, ...L(11.2, 48.5), 1.4));
  g.add(box(1.6, 0.8, 0.6, mat.ledBlue, ...L(20.8, 48.5), 1.4));
  for (const [x, y] of [[10.5, 40.5], [21.5, 40.5], [10.5, 45], [21.5, 45], [16, 39]])
    g.add(box(1.6, 0.8, 0.45, mat.chip, ...L(x, y), 1.33));
  g.add(usbC(...L(16, 53.6), 1.1 + 1.58));
  // pin che attraversano modulo e basetta
  for (const p of part.pads) g.add(box(0.64, 0.64, 3.6, mat.gold, ...L(p.x, p.y), 0.4));
  solderJoints(g, part.pads, 0.6);
  return g;
}

function ss12d00(part) {
  const g = new THREE.Group();
  const [cx, cy] = L(7.15, 8.95);
  g.add(box(8.6, 3.6, 3.5, mat.metal, cx, cy, 1.75));
  g.add(box(4.2, 1.2, 0.2, mat.plastic, cx, cy, 3.55));
  g.add(box(1.5, 1.5, 2.2, mat.plastic, cx - 0.9, cy, 4.6));
  for (const p of part.pads) g.add(box(0.5, 0.3, 1.4, mat.tin, ...L(p.x, p.y), -0.4));
  solderJoints(g, part.pads, 0.6);
  return g;
}

function diode(part) {
  const g = new THREE.Group();
  const [x, ya] = L(4.0, 13.5), [, yk] = L(4.0, 23.66);
  const ym = (ya + yk) / 2, z = 1.55;
  const body = mesh(new THREE.CylinderGeometry(1.35, 1.35, 5.2, 28), mat.plastic, x, ym, z);
  g.add(body);
  const band = mesh(new THREE.CylinderGeometry(1.37, 1.37, 0.8, 28), mat.metal, x, ym - 1.9, z);
  g.add(band);
  for (const [y0, dir] of [[ya, -1], [yk, 1]]) {
    const pts = [new THREE.Vector3(x, ym - dir * 2.6, z), new THREE.Vector3(x, y0 - dir * 0.9, z),
                 new THREE.Vector3(x, y0, z - 0.9), new THREE.Vector3(x, y0, -2.2)];
    g.add(mesh(new THREE.TubeGeometry(new THREE.CatmullRomCurve3(pts, false, 'catmullrom', 0.2), 24, 0.42, 8), mat.tin));
  }
  solderJoints(g, part.pads, 0.5);
  return g;
}

// ------------------------------------------------------------ schermo con gli occhi
const eyesCanvas = document.createElement('canvas');
eyesCanvas.width = 512; eyesCanvas.height = 256;
const eyesTex = new THREE.CanvasTexture(eyesCanvas);
eyesTex.colorSpace = THREE.SRGBColorSpace;
const screenMat = new THREE.MeshBasicMaterial({ map: eyesTex, transparent: true, opacity: 0, toneMapped: false });
const screen = new THREE.Mesh(new THREE.PlaneGeometry(21.74, 10.86), screenMat);
function drawEyes(open, lookX = 0, happy = 0) {
  const g = eyesCanvas.getContext('2d');
  g.setTransform(4, 0, 0, 4, 0, 0);
  g.fillStyle = '#000'; g.fillRect(0, 0, 128, 64);
  g.fillStyle = '#f4f8ff';
  for (const cx of [38, 90]) {
    const w = 34, h = Math.max(4, 40 * open);
    const x = cx - w / 2 + lookX, y = 32 - h / 2;
    g.beginPath(); g.roundRect(x, y, w, h, Math.min(9, h / 2)); g.fill();
    if (happy > 0) { // sorriso dal basso come nel firmware
      g.fillStyle = '#000';
      g.beginPath(); g.ellipse(cx + lookX, 32 + h / 2 + 6, w * 0.62, 24 * happy, 0, 0, 7); g.fill();
      g.fillStyle = '#f4f8ff';
    }
  }
  eyesTex.needsUpdate = true;
}
drawEyes(1);

// ------------------------------------------------------------ montaggio della scena
const findPart = (b, ref) => PCB[b].parts.find(p => p.ref === ref);
const anim = [];   // {obj, t0, t1, from}
const reg = (obj, t0, t1, from, ez = 0) => { obj.userData.base = obj.position.clone(); anim.push({ obj, t0, t1, from: new THREE.Vector3(...from), ez }); return obj; };

const front = new THREE.Group(); front.position.z = 7.1; scene.add(front);
const back = new THREE.Group(); back.rotation.y = Math.PI; back.position.z = -7.1; scene.add(back);

front.add(reg(makeBoard(PCB.fronte), 0, 2.2, [0, 0, -60]));
front.add(reg(oled(findPart('fronte', 'U2'), screen), 3, 5.2, [0, 0, 40], 16));
front.add(reg(esp32(findPart('fronte', 'U1')), 6, 8.2, [0, -30, 30], 12));
front.add(reg(ttp223(findPart('fronte', 'U3')), 9, 10.8, [25, 0, 30], 12));

back.add(reg(makeBoard(PCB.retro), 11.5, 13.3, [0, 0, 60]));
back.add(reg(tp4056(findPart('retro', 'U4')), 13.5, 15.5, [0, -30, 35], 14));
back.add(reg(ss12d00(findPart('retro', 'SW1')), 16, 17.6, [0, 30, 30], 14));
back.add(reg(diode(findPart('retro', 'D1')), 18, 19.8, [-25, 0, 30], 14));
const BACK_EXPLODE = -34, JOIN = [20.6, 22.8];

// fili rigidi tra le basette (posizioni sulla basetta fronte)
const rods = new THREE.Group(); scene.add(rods);
for (const [x, y] of [[2.03, 1.33], [29.97, 1.33], [29.97, 54.67], [1.35, 26.5], [1.35, 29.04]]) {
  const r = mesh(new THREE.CylinderGeometry(0.4, 0.4, 16.2, 10), mat.tin, x - 16, 28 - y, 0);
  r.rotation.x = Math.PI / 2; rods.add(r);
  for (const z of [7.25, -7.25]) {
    const s = mesh(new THREE.SphereGeometry(0.85, 16, 10), mat.tin, x - 16, 28 - y, z);
    s.scale.z = 0.5; rods.add(s);
  }
}
reg(rods, 22.9, 24.0, [0, 0, 30]);

// batteria LiPo 25 x 55 x 8 con i suoi fili verso J3 sul retro
const battery = new THREE.Group(); scene.add(battery);
battery.add(rbox(25, 55, 8, 1.6, mat.pouch, 0, 0, 0));
battery.add(rbox(20, 2.6, 4.2, 0.6, mat.kapton, 0, 26.6, 0));
battery.add(labelPlane(20, 34, c => {
  c.fillStyle = '#f3f1ea'; c.fillRect(0, 0, 20, 34);
  silk(c, 'LiPo', 10, 11, 3.2, '#1b1f1d'); silk(c, '3,7 V', 10, 16, 2.0, '#1b1f1d');
  silk(c, '25 × 55 × 8 mm', 10, 20, 1.3, '#5b625e');
}, 4.01, 0, -4));
for (const [x, m] of [[2.7, mat.wireRed], [-2.7, mat.wireBlack]]) {
  const pts = [[x * 0.6, 27.6, 0], [x, 29.0, -1.0], [x, 28.6, -4.4], [x, 26.2, -5.0], [x, 24.5, -5.3], [x, 24.5, -7.0]]
    .map(p => new THREE.Vector3(...p));
  battery.add(mesh(new THREE.TubeGeometry(new THREE.CatmullRomCurve3(pts, false, 'catmullrom', 0.3), 40, 0.55, 10), m));
  const s = mesh(new THREE.SphereGeometry(0.9, 16, 10), mat.tin, x, 24.5, -7.25); s.scale.z = 0.5; battery.add(s);
}
reg(battery, 24.2, 26.8, [55, 0, 0]);

// ------------------------------------------------------------ tempo
const T_END = 36;
const ease = u => u <= 0 ? 0 : u >= 1 ? 1 : u * u * (3 - 2 * u);
const steps = [
  [0, 3, 'Basetta fronte', 'lato esterno: qui vanno i tre moduli'],
  [3, 6, '1 · Display OLED 0,96"', '4 pin: GND, VCC, SCL, SDA'],
  [6, 9, '2 · ESP32-C3 SuperMini', 'steso sulla basetta, USB-C verso il basso'],
  [9, 11.5, '3 · Sensore touch TTP223', 'il segnale va su GPIO5'],
  [11.5, 13.5, 'Basetta retro', 'vista dal suo lato esterno'],
  [13.5, 16, '4 · Caricatore TP4056H', 'USB-C per ricaricare la LiPo'],
  [16, 18, '5 · Interruttore SS12D00', 'accende e spegne la batteria'],
  [18, 20.5, '6 · Diodo 1N5817', 'fascetta verso VSYS: la USB dell\'ESP32 non arriva alla batteria'],
  [20.5, 24.2, '7 · Unione delle basette', 'fili rigidi agli angoli, 11 mm; due portano GND e VSYS'],
  [24.2, 27, '8 · Batteria LiPo', 'per ultima: prima il −, poi il +'],
  [27, T_END, 'Occhiavi', '32 × 56 × 24 mm · tocca per cambiare espressione'],
];
// [t, azimut°, elevazione°, distanza, target x, y, z]
const cams = [
  [0, -38, 24, 185, 0, 0, 6], [3, -26, 30, 150, 0, 6, 8], [6, -16, 32, 145, 0, -6, 8],
  [9, -4, 30, 140, 4, -6, 8], [11.5, 40, 24, 170, 0, 0, -6], [13.5, 160, 22, 185, 0, 0, -28],
  [16, 172, 28, 160, 0, -6, -32], [18, 188, 30, 150, 4, 12, -32], [20.5, 200, 26, 170, 0, 4, -26],
  [22.8, 225, 20, 160, 0, 0, -4], [24.2, 245, 16, 160, 0, 0, 0], [27, 300, 18, 150, 0, 0, 0],
  [35, 690, 18, 135, 0, 0, 0], [36, 692, 18, 134, 0, 0, 0],
];
function camAt(t) {
  let i = 0; while (i < cams.length - 2 && t > cams[i + 1][0]) i++;
  const a = cams[i], b = cams[i + 1], u = ease((t - a[0]) / (b[0] - a[0]));
  return a.map((v, k) => v + (b[k] - v) * u).slice(1);
}
function placeCamera(az, el, r, tx, ty, tz) {
  const A = THREE.MathUtils.degToRad(az), E = THREE.MathUtils.degToRad(el);
  camera.position.set(tx + r * Math.sin(A) * Math.cos(E), ty + r * Math.sin(E), tz + r * Math.cos(A) * Math.cos(E));
  camera.lookAt(tx, ty, tz);
}

const $passo = document.getElementById('passo'), $bar = document.querySelector('#barra i');
function setT(t, opts = {}) {
  const explode = opts.explode ?? null;
  for (const a of anim) {
    if (explode !== null) {
      a.obj.visible = true;
      a.obj.position.copy(a.obj.userData.base);
      a.obj.position.z += a.ez * explode;
      continue;
    }
    a.obj.visible = t >= a.t0;
    const u = ease((t - a.t0) / (a.t1 - a.t0));
    a.obj.position.copy(a.obj.userData.base).addScaledVector(a.from, 1 - u);
  }
  const j = explode !== null ? 1 - explode * 0.9 : ease((t - JOIN[0]) / (JOIN[1] - JOIN[0]));
  back.position.z = -7.1 + BACK_EXPLODE * (1 - j);
  front.position.z = 7.1 + (explode !== null ? 26 * explode : 0);

  // schermo: si accende a 27 s, sbatte le palpebre, poi sorride
  const on = opts.screen ?? ease((t - 26.8) / 0.8);
  screenMat.opacity = on;
  let open = 1, look = 0, happy = 0;
  if (opts.eyes) ({ open, look, happy } = { open: 1, look: 0, happy: 0, ...opts.eyes });
  else {
    const blink = tt => Math.min(1, Math.abs(t - tt) / 0.12);
    open = Math.min(blink(28.6), blink(29.0), blink(32.4));
    look = t > 30 && t < 32 ? Math.sin((t - 30) * Math.PI) * 12 : 0;
    happy = ease((t - 33.4) / 0.4) * (1 - ease((t - 35.4) / 0.3));
  }
  drawEyes(open, look, happy);

  const c = opts.cam ?? camAt(t);
  placeCamera(...c);
  const s = steps.find(s => t >= s[0] && t < s[1]) ?? steps[steps.length - 1];
  const fade = Math.min(1, (t - s[0]) / 0.35, (s[1] - t) / 0.35 + (s === steps[steps.length - 1] ? 9 : 0));
  $passo.innerHTML = `${s[2]}<small>${s[3]}</small>`;
  $passo.style.opacity = Math.max(0, fade);
  $bar.style.width = `${(t / T_END) * 100}%`;
  renderer.render(scene, camera);
}

window.T_END = T_END;
window.setT = setT;
window.still = (opts) => { document.body.classList.add('still'); setT(opts.t ?? T_END, opts); };
window.pronto = true;

if (!CAPTURE) {
  const t0 = performance.now();
  renderer.setAnimationLoop(() => setT(((performance.now() - t0) / 1000) % (T_END + 2)));
}

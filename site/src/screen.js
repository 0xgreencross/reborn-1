// SPDX-License-Identifier: GPL-3.0-only
// The FM-1's 240 x 240 picture on a canvas of any size, one canvas pixel to one display pixel. Its letters are drawn with
// 1-pixel strokes, so no row or column may be skipped: whole multiples are copied, and anything else is averaged by area.
const N = 240;
const LIN = Float32Array.from({ length: 256 }, (_, i) => (i / 255) ** 2.2);
const BACK = Uint8Array.from({ length: 4097 }, (_, i) => Math.round((i / 4096) ** (1 / 2.2) * 255));

// for each of d pixels: the first source pixel it covers, and how much of it and of the next three
function cover(d) {
  const at = new Uint8Array(d), w = new Float32Array(d * 4), s = N / d;
  for (let i = 0; i < d; i++) {
    const a = i * s, b = a + s, f = Math.min(N - 1, Math.floor(a + 1e-6));
    at[i] = f;
    for (let k = 0; k < 4; k++) w[i * 4 + k] = Math.max(0, Math.min(b, f + k + 1) - Math.max(a, f + k)) / s;
  }
  return { at, w };
}
function shrink(src, d, { at, w }) {             // for 80 to 239 pixels
  const mid = new Float32Array(N * d * 3), out = new ImageData(d, d), o = out.data;
  for (let y = 0; y < N; y++) for (let x = 0; x < d; x++) for (let c = 0; c < 3; c++) {
    let v = 0;
    for (let k = 0; k < 4; k++) { const q = w[x * 4 + k]; if (q) v += q * LIN[src[(y * N + at[x] + k) * 4 + c]]; }
    mid[(y * d + x) * 3 + c] = v;
  }
  for (let y = 0; y < d; y++) for (let x = 0; x < d; x++) {
    const p = (y * d + x) * 4;
    for (let c = 0; c < 3; c++) {
      let v = 0;
      for (let k = 0; k < 4; k++) { const q = w[y * 4 + k]; if (q) v += q * mid[((at[y] + k) * d + x) * 3 + c]; }
      o[p + c] = BACK[Math.min(4096, Math.round(v * 4096))];
    }
    o[p + 3] = 255;
  }
  return out;
}

// box: an element that says how large the picture may be. The canvas is then sized to a whole multiple when one is close.
// Without it the canvas keeps the size its style gives it.
export function screenOn(canvas, box) {
  const src = document.createElement("canvas"), sc = src.getContext("2d", { willReadFrequently: true }), c = canvas.getContext("2d");
  src.width = src.height = N;
  let d = 0, map = null, drawn = false;
  function paint() {
    if (!d || !drawn) return;
    const k = Math.ceil(d / N);
    if (d < N && d >= N / 3) { c.putImageData(shrink(sc.getImageData(0, 0, N, N).data, d, map ??= cover(d)), 0, 0); return; }
    if (d % N === 0 || d < N) { c.imageSmoothingEnabled = d < N; c.imageSmoothingQuality = "high"; c.drawImage(src, 0, 0, d, d); return; }
    const big = paint.big ??= document.createElement("canvas"), b = big.getContext("2d");
    if (big.width !== k * N) big.width = big.height = k * N;
    b.imageSmoothingEnabled = false;
    b.drawImage(src, 0, 0, k * N, k * N);
    c.imageSmoothingEnabled = true;
    c.imageSmoothingQuality = "high";
    c.drawImage(big, 0, 0, d, d);
  }
  function size() {
    const r = devicePixelRatio || 1, room = (box ?? canvas).clientWidth && (box ?? canvas).getBoundingClientRect().width * r;
    let n = Math.round(room);
    if (box && n) {
      const m = Math.max(1, Math.round(room / N)) * N;
      if (m > room * .93 && m < room * 1.08) n = m;
      canvas.style.width = canvas.style.height = n / r + "px";
    }
    if (n === d) return;
    d = n;
    map = null;
    if (d) { canvas.width = canvas.height = d; paint(); }
  }
  new ResizeObserver(size).observe(box ?? canvas);
  addEventListener("resize", size);              // a change of zoom alone
  size();
  return (picture) => { sc.drawImage(picture, 0, 0, N, N); drawn = true; paint(); };
}

// SPDX-License-Identifier: GPL-3.0-only
// Keeps a reserve of sound with pour.js. make(n) renders n frames and gives [left, right]. The reserve begins small, so that a key is heard soon,
// and grows each time it ran dry: a phone that needs more has it after a moment.
const PIECE = 512, MOST = 16384;
export async function reserve(ac, make, first) {
  await ac.audioWorklet.addModule(new URL("pour.js", import.meta.url));
  const node = new AudioWorkletNode(ac, "pour", { numberOfInputs: 0, outputChannelCount: [2] });
  let want = first, made = 0, played = 0;
  const fill = () => {
    while (made - played < want + PIECE) {
      const [l, r] = make(PIECE).map((x) => x.slice());
      made += PIECE;
      node.port.postMessage({ l, r }, [l.buffer, r.buffer]);
    }
  };
  node.port.onmessage = ({ data }) => {
    played = data.played;
    if (data.dry) { node.holes++; want = Math.min(MOST, Math.ceil(want * 1.5 / PIECE) * PIECE); node.port.postMessage({ want }); }
    fill();
  };
  node.holes = 0;
  node.stop = () => { node.port.onmessage = null; node.disconnect(); };
  Object.defineProperty(node, "want", { get: () => want });
  node.port.postMessage({ want });
  fill();
  return node;
}

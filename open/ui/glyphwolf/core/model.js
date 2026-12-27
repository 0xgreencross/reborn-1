// The groovebox under every proposal: state S, actions, and a demo song that plays. No sound.
import { clamp } from './px.js';
export const PARTS = ['909', '808', '303A', '303B'];
export const D909 = ['BD', 'SD', 'LT', 'MT', 'HT', 'RS', 'CP', 'CH', 'OH', 'CR', 'RD'];
export const D808 = ['BD', 'SD', 'LT', 'MT', 'HT', 'RS', 'CP', 'CB', 'CY', 'OH', 'CH'];
export const DRUMS = [D909, D808];
export const DNAME = { BD: 'KICK', SD: 'SNARE', LT: 'LOW TOM', MT: 'MID TOM', HT: 'HI TOM', RS: 'RIM', CP: 'CLAP', CH: 'CL HAT', OH: 'OP HAT', CR: 'CRASH', RD: 'RIDE', CB: 'COWBELL', CY: 'CYMBAL' };
export const NOTES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
export const RATES = ['1/32', '1/16T', '1/16', '1/8T', '1/16.', '1/8', '1/4T', '1/8.', '1/4', '1/2T', '1/4.', '1/2', '1/2.'];
export const CONDS = ['100%', '90%', '75%', '50%', '25%', '10%', '1:2', '2:2', '1:3', '1:4', '2:4', '3:4', '4:4', '1:8', 'NOT 1:2', 'NOT 1:4', 'FILL', 'NOT FILL', 'PRE', 'NOT PRE', 'NEI', 'NOT NEI', '1ST', 'NOT 1ST', 'LAST', 'NOT LAST', 'MUTED', 'PLAYING', 'SCENE A', 'SCENE B', 'ONE-SHOT'];
export const RATCH = ['OFF', 'x2', 'x3', 'x4', 'x6', 'x8', 'FLAM', 'x2/2', 'x3/2', 'x4/2', 'x6/2', 'x8/2'];
export const INSERTS = ['OFF', 'CLIP', 'FAT', 'CH COMP', 'FET', 'OPTO', 'VARI-MU', 'VCA', 'TRANS', 'LISTEN', 'CH EQ', 'TUBE EQ', 'TAPE', 'CONSOLE', 'RAT', 'SCREAM', 'MUFF', 'CRUSH', 'OTT', 'DEVIL', 'DECAP', 'TRASH', 'PUMP', 'PUNCH', 'SATURN', 'ONEKNOB', 'CHORUS', 'FLANGE', 'PHASER', 'AUTOFILT', 'SP12', 'BITS', 'TREMOLO'];
export const SLOTS = ['OFF', 'PLATE', 'BBD', 'ECHO', 'TAPE', 'SPRING', 'HALL', 'GATED', 'EP3'];
export const DIST = ['DIODE', 'CLIP', 'SAT', 'BFZ', 'PDIST', 'FOLD', 'CRUSH'];
export const PUNCH_A = ['REPEAT', 'TAPE STOP', 'REVERSE', 'FREEZE', 'HALF', 'DOUBLE', 'SEQ REV', 'SHUFFLE', 'SCRATCH', 'GATE', 'SWING KILL', 'JUMP BACK', 'PAGE LOOP'];
export const PUNCH_B = ['LOW PASS', 'HIGH PASS', 'BAND', 'KILL LOW', 'KILL MID', 'KILL HIGH', 'DLY THROW', 'ECHO FRZ', 'REV WASH', 'CRUSH', 'DRIVE', 'PUMP', 'ACID', 'OCT UP', 'BUILD', 'DROP'];
export const REPLEN = ['1 BAR', '1/2', '1 BEAT', '1/8', '1/8T', '1/16', '1/16T', '1/32'];
export const SETTINGS = [['CLOCK OUT', ['ON', 'OFF']], ['NOTES OUT', ['OFF', 'ON']], ['909 MIDI CH', 10], ['808 MIDI CH', 11], ['303A MIDI CH', 2], ['303B MIDI CH', 3], ['CC OUT', ['OFF', 'KNOBS', 'ALL']], ['MIX MIDI CH', 1], ['OUTPUT', ['NORMAL', 'LOUD']], ['OUT PHASE', ['NORMAL', 'FLIP R']], ['USB AUDIO', ['FOLLOWS KNOB', 'FULL']], ['STOP ECHOES', ['FADE', 'RING']], ['LIGHTS', ['ON', 'KEYS', 'OFF']], ['KEY SOUND', ['STOPPED', 'ALWAYS']], ['THEME', ['1', '2', '3', '4', '5']], ['AUTOSAVE', ['ON', 'OFF']], ['BLUETOOTH', ['ON', 'OFF']], ['SAVE PROJECT', '!'], ['CLEAR PATTERN', '!'], ['FACTORY RESET', '!'], ['PERFORMANCE', '!'], ['2ND CORE', ['ON', 'OFF']], ['ABOUT', '!'], ['BATTERY', ['2/3']]];

// ---- parameters: P['id'] = {id, n: name, v: 0..127 (or index), k: kind}. fmt(id) gives the value as text, norm(id) 0..1.
const kinds = {
  pot: (v) => String(Math.round(v)), pct: (v) => Math.round(v / 1.27) + '%', pan: (v) => (Math.round(v) === 64 ? 'C' : v < 64 ? 'L' + Math.round(64 - v) : 'R' + Math.round(v - 64)),
  db: (v) => { const d = v <= 0 ? -99 : (v - 100) * 0.3; return v <= 0 ? '-INF' : (d > 0 ? '+' : '') + d.toFixed(1); }, eq: (v) => { const d = (v - 64) * 0.234; return (d > 0 ? '+' : '') + d.toFixed(1); },
  off: (v) => (v < 1 ? 'OFF' : String(Math.round(v))), dj: (v) => (Math.abs(v - 64) < 1.5 ? 'OPEN' : v < 64 ? 'LP ' + Math.round((64 - v) / 0.64) : 'HP ' + Math.round((v - 64) / 0.63)),
  hz: (v) => Math.round(30 * Math.pow(27, v / 127)) + '', ms: (v) => String(Math.round(200 + v * 14.2)), semi: (v) => { const s = Math.round((v - 64) / 5.3); return (s > 0 ? '+' : '') + s; },
};
const mk = (P, id, n, v, k = 'pot', opts) => { P[id] = { id, n, v, d: v, k, opts, max: opts ? opts.length - 1 : 127 }; };
export function params() {
  const P = {}, r = (a) => a;
  mk(P, 'bpm', 'TEMPO', 125, 'raw'); P.bpm.max = 240; P.bpm.min = 40; mk(P, 'swing', 'SWING', 54, 'raw'); P.swing.min = 50; P.swing.max = 75;
  DRUMS.forEach((ds, m) => ds.forEach((d, i) => {
    const p = `d${m}.${i}.`; mk(P, p + 'tune', 'TUNE', 58 + (i * 7) % 20); mk(P, p + 'attack', 'ATTACK', 64); mk(P, p + 'decay', 'DECAY', 50 + (i * 23) % 60);
    if (d === 'SD' || d === 'CY') { mk(P, p + 'tone', 'TONE', 68); if (d === 'SD') mk(P, p + 'snappy', 'SNAPPY', 72); } if (d === 'BD') { mk(P, p + 'pitch', 'PITCH', 60); mk(P, p + 'pdepth', 'SWEEP', 40); if (m) mk(P, p + 'tone', 'TONE', 70); }
    mk(P, p + 'drive', 'DRIVE', 0, 'off'); mk(P, p + 'dist', 'DIST', 2, 'opt', DIST); mk(P, p + 'level', 'LEVEL', 92 - (i * 5) % 22, 'db'); mk(P, p + 'pan', 'PAN', [64, 64, 64, 64, 64, 50, 70, 78, 78, 44, 84][i], 'pan'); mk(P, p + 'rev', 'REVERB', (i * 11) % 40, 'pct'); mk(P, p + 'dly', 'DELAY', i === 5 ? 50 : 0, 'pct');
  }));
  for (const b of [2, 3]) {
    const p = `b${b}.`, a = b === 2;
    mk(P, p + 'cutoff', 'CUTOFF', a ? 48 : 70); mk(P, p + 'reso', 'RESO', a ? 100 : 60); mk(P, p + 'env', 'ENV MOD', a ? 85 : 50); mk(P, p + 'decay', 'DECAY', a ? 64 : 30, 'ms'); mk(P, p + 'accent', 'ACCENT', 90);
    mk(P, p + 'wave', 'WAVE', a ? 0 : 1, 'opt', ['SAW', 'SQUARE']); mk(P, p + 'drive', 'DRIVE', a ? 40 : 0, 'off'); mk(P, p + 'dtype', 'DRIVE TYPE', 1, 'opt', ['OFF', 'SOFT', 'RAT']); mk(P, p + 'slide', 'SLIDE', 40); mk(P, p + 'tune', 'TUNE', 64, 'semi'); mk(P, p + 'vol', 'VOLUME', 100); mk(P, p + 'adec', 'ACC DECAY', 40); mk(P, p + 'model', 'MODEL', 0, 'opt', ['RB-1', 'CLASSIC']);
    mk(P, p + 'dens', 'DENSITY', 89, 'pct'); mk(P, p + 'gacc', 'ACCENTS', 50, 'pct'); mk(P, p + 'gsld', 'SLIDES', 32, 'pct'); mk(P, p + 'octs', 'OCTAVES', 1, 'opt', ['1', '2', '3']); mk(P, p + 'root', 'ROOT', 9, 'opt', NOTES); mk(P, p + 'scale', 'SCALE', 0, 'opt', ['MINOR', 'PHRYG', 'HARM', 'PENTA', 'DORIAN', 'MAJOR']); mk(P, p + 'oct', 'OCTAVE', 1, 'opt', ['1', '2', '3']); mk(P, p + 'mut', 'MUTATE', 0, 'opt', ['OFF', '1 BAR', '2 BARS', '4 BARS', '8 BARS', '16 BARS']);
  }
  PARTS.forEach((_, i) => {
    const p = `m${i}.`; mk(P, p + 'level', 'LEVEL', [104, 92, 88, 82][i], 'db'); mk(P, p + 'pan', 'PAN', [64, 64, 44, 84][i], 'pan'); mk(P, p + 'rev', 'REVERB', [10, 24, 18, 50][i], 'pct'); mk(P, p + 'dly', 'DELAY', [0, 0, 79, 40][i], 'pct'); mk(P, p + 'c', 'SEND C', 0, 'pct'); mk(P, p + 'd', 'SEND D', 0, 'pct'); mk(P, p + 'busb', 'TO BUS B', i ? 0 : 40, 'pct');
    mk(P, p + 'lf', 'LOW', [80, 64, 40, 50][i], 'eq'); mk(P, p + 'mf', 'MID', [56, 64, 74, 64][i], 'eq'); mk(P, p + 'hf', 'HIGH', [72, 70, 64, 80][i], 'eq'); mk(P, p + 'hpf', 'LOW CUT', [0, 0, 40, 50][i], 'hz'); mk(P, p + 'lfb', 'LOW BELL', 0, 'opt', ['SHELF', 'BELL']); mk(P, p + 'hfb', 'HIGH BELL', 0, 'opt', ['SHELF', 'BELL']); mk(P, p + 'comp', 'COMP', [50, 30, 0, 0][i], 'off'); mk(P, p + 'drive', 'DRIVE', [0, 20, 0, 0][i], 'off');
    for (const s of [1, 2]) { mk(P, p + `i${s}`, `INSERT ${s}`, s === 1 ? [2, 0, 14, 26][i] : 0, 'opt', INSERTS); mk(P, p + `i${s}mix`, 'MIX', 100, 'pct');['A', 'B', 'C', 'D'].forEach((q, j) => mk(P, p + `i${s}p${j}`, q, 40 + j * 20)); }
  });
  mk(P, 'fx.rdec', 'DECAY', 73); mk(P, 'fx.rtone', 'TONE', 57); mk(P, 'fx.rcut', 'LOW CUT', 54, 'hz'); mk(P, 'fx.rlev', 'LEVEL', 100, 'db');
  mk(P, 'fx.dtime', 'TIME', 7, 'opt', RATES); mk(P, 'fx.dfb', 'FEEDBACK', 56, 'pct'); mk(P, 'fx.dtone', 'TONE', 70); mk(P, 'fx.dtape', 'TAPE', 40, 'off'); mk(P, 'fx.dlo', 'LOW', 50, 'eq'); mk(P, 'fx.dmid', 'MID', 64, 'eq'); mk(P, 'fx.dhi', 'HIGH', 58, 'eq'); mk(P, 'fx.dcut', 'LOW CUT', 60, 'hz'); mk(P, 'fx.dwid', 'PING', 20); mk(P, 'fx.dlev', 'LEVEL', 100, 'db');
  for (const s of ['c', 'd']) { mk(P, `fx.${s}`, `SLOT ${s.toUpperCase()}`, s === 'c' ? 1 : 0, 'opt', SLOTS);['ONE', 'TWO', 'THREE', 'FOUR'].forEach((q, j) => mk(P, `fx.${s}${j}`, q, 30 + 25 * j)); }
  mk(P, 'ms.drive', 'DRIVE', 0, 'off'); mk(P, 'ms.comp', 'COMP', 60, 'off'); mk(P, 'ms.pump', 'PUMP', 30, 'off'); mk(P, 'ms.filter', 'FILTER', 64, 'dj'); mk(P, 'ms.reso', 'RESO', 30);
  mk(P, 'bc.in', 'BUS COMP', 1, 'opt', ['OUT', 'IN']); mk(P, 'bc.thr', 'THRESHOLD', 60, 'eq'); mk(P, 'bc.gain', 'MAKEUP', 70, 'eq'); mk(P, 'bc.rel', 'RELEASE', 4, 'opt', ['.1', '.3', '.6', '1.2', 'AUTO']); mk(P, 'bc.ratio', 'RATIO', 1, 'opt', ['2:1', '4:1', '10:1']); mk(P, 'bc.att', 'ATTACK', 3, 'opt', ['.1', '.3', '1', '3', '10', '30']); mk(P, 'bc.hpf', 'SC LOW CUT', 30, 'hz'); mk(P, 'bc.mix', 'MIX', 127, 'pct');
  mk(P, 'xf', 'SCENE A-B', 0); mk(P, 'fx.amt', 'AMOUNT', 80); mk(P, 'fx.amt2', 'FALL', 0, 'off'); mk(P, 'fx.rep', 'LENGTH', 3, 'opt', REPLEN);
  return P;
}
// ---- patterns
const st = () => ({ on: 0, vel: 88, cond: 0, rat: 0, ramp: 0, rpitch: 0, micro: 0, lock: null, trigless: 0 });
const nst = () => ({ ...st(), note: 33, len: 1, sld: 0 });
const emptyPat = () => ({
  m: PARTS.map((_, i) => ({ len: 16, rate: 2, dir: 0, trans: 0 })), acc: [Array(64).fill(0), Array(64).fill(0)],
  dl: [Array(11).fill(0), Array(11).fill(0)],                       // a drum's own length, 0: as its machine
  d: [0, 1].map(() => Array.from({ length: 11 }, () => Array.from({ length: 64 }, st))), b: [0, 1].map(() => Array.from({ length: 64 }, nst)),
});
const put = (p, m, d, s, v = 88) => { for (const i of s) { p.d[m][d][i].on = 1; p.d[m][d][i].vel = v; } };
const line = (p, b, str) => { str.trim().split(/\s+/).forEach((t, i) => { const m = /^([A-G]#?)(\d)([asl]*)(\d*)$/.exec(t); if (!m) return; const s = p.b[b][i]; s.on = 1; s.note = NOTES.indexOf(m[1]) + 12 * +m[2]; s.acc = m[3].includes('a') ? 1 : 0; s.sld = m[3].includes('s') ? 1 : 0; s.len = +m[4] || 1; }); };
function demo() {
  const pats = Array.from({ length: 32 }, emptyPat);
  for (let k = 0; k < 8; k++) {
    const p = pats[k]; put(p, 0, 0, [0, 4, 8, 12], 112); if (k % 4 === 3) put(p, 0, 0, [14, 15], 70); put(p, 0, 6, [4, 12]); put(p, 0, 8, [2, 6, 10, 14], 96); put(p, 0, 7, [0, 1, 3, 4, 5, 7, 8, 9, 11, 12, 13, 15], 60); if (k > 1) put(p, 0, 1, [12, 15], 80); if (k === 0 || k === 4) put(p, 0, 9, [0], 100); if (k > 3) put(p, 0, 10, [2, 6, 10, 14], 74);
    put(p, 1, 0, [0, 7, 10], 100); put(p, 1, 7, [3, 6, 11], 70); put(p, 1, 10, [0, 2, 4, 6, 8, 10, 12, 14], 54); put(p, 1, 2, k % 2 ? [13, 14] : [], 90); put(p, 1, 5, [5, 13], 84); put(p, 1, 6, k > 2 ? [4, 12] : [], 80);
    p.d[0][7][13].rat = 3; p.d[0][1][15].cond = 3; p.d[1][5][13].cond = 6; p.d[1][7][11].micro = -8; p.d[0][0][12].lock = { tune: 90 }; p.dl[1][5] = 13; p.acc[0][4] = p.acc[0][12] = 1;
    line(p, 0, ['A1a . A1 A2s C2 . A1a . E2 G1s A1 . D2a . C2s A1', 'A1a A1 . A2s E2 . A1a G1 . C2s A1 . D2a D2 C2s A1', 'A1a . C2 A2s . E2 A1a . G2 G1s A1 E1 . D2a C2s B1', 'A1a . A1 A2s C2 A1 A1a . E2 G2s A2 . D2a E2 C2s A1'][k % 4]);
    line(p, 1, ['A2l4 . . . . . E3l2 . D3l4 . . . C3a . . .', 'A2l3 . . C3 . . E3l2 . G3l4 . . . E3a . D3 .'][k % 2].replace(/([A-G]#?\d)([asl]*)l(\d)/g, '$1$2l$3')); p.b[1].forEach((s) => { if (s.on && s.len > 1) s.sld = 0; }); p.m[3].len = k % 2 ? 16 : 16;
  }
  return pats;
}
export const BUTTONS = ['OCT-', 'OCT+', 'FX', 'SEL', 'ENV', 'LFO', 'EDIT', 'GLO', 'HOME', 'SAVE', 'ARP', 'SEQ', 'PLAY', 'REC'];
export const ENCS = ['SELECT', 'PRESETS', 'ALGO', 'K1', 'K2', 'K3', 'K4'];
export class Model {
  constructor() {
    this.P = params(); this.pats = demo(); this.t = 0; this.playing = false; this.rec = false; this.count = 0; // count: steps since PLAY, a float
    this.pat = [0, 0, 0, 0]; this.next = [-1, -1, -1, -1]; this.chain = null; this.part = 0; this.drum = [0, 0]; this.page = 0; // page: which 16 steps
    this.mute = [0, 0, 0, 0]; this.solo = [0, 0, 0, 0]; this.dmute = [0, 1].map(() => Array(11).fill(0)); this.dsolo = [0, 1].map(() => Array(11).fill(0));
    this.fx = { held: new Set(), latched: new Set(), target: -1 }; this.fill = 0; this.quant = 0; this.scene = [1, 1]; this.perfRec = 0;
    this.song = [[0, 0, 0, 0], [0, 0, 0, 0], [1, 1, 1, 0], [1, 1, 0, 1], [2, 2, 2, 2], [3, 2, 2, 2], [4, 4, 0, 1], [4, 4, 1, 1], [5, 4, 2, 2], [7, 4, 3, 3]].map((p, i) => ({ p, mute: i < 2 ? [0, 1, 0, 1] : [0, 0, 0, 0], rep: i === 4 ? 2 : 1 })); this.songPos = 0; this.songMode = 0;
    this.set = SETTINGS.map(([n, o]) => (Array.isArray(o) ? 0 : o)); this.level = [0, 0, 0, 0]; this.dlev = [0, 1].map(() => Array(11).fill(0)); this.master = 0; this.gr = 0; this.dirty = 1; this.undoN = 6; this.redoN = 0; this.log = '';
    this.hit = []; // the events that sounded since the last frame: {part, drum, vel, acc, note, sld, len, step}
    this.last = [null, null, null, null]; this.spec = new Float32Array(120); this.specMax = new Float32Array(120); this.seed = 0xb5cd; this.battery = 2; this.taps = []; this.motion = {};
  }
  held = { btn: new Set(), w: new Set(), b: new Set() };       // what the player's fingers are on (the host keeps it)
  // ---- values
  fmt(id) { const p = this.P[id]; return p.opts ? p.opts[Math.round(p.v)] : id === 'swing' ? Math.round(p.v) + '%' : (kinds[p.k] || ((v) => String(Math.round(v))))(p.v); }
  norm(id) { const p = this.P[id], a = p.min || 0; return (p.v - a) / (p.max - a); }
  turn(id, d) { const p = this.P[id]; p.v = clamp(p.v + d, p.min || 0, p.max); this.dirty = 1; this.log = p.n + ' ' + this.fmt(id); }
  reset(id) { this.P[id].v = this.P[id].d; }
  setNorm(id, n) { const p = this.P[id], a = p.min || 0; p.v = a + clamp(n, 0, 1) * (p.max - a); }
  // ---- playing
  get step() { return Math.floor(this.count); }                 // whole steps since PLAY
  stepOf(part) { const m = this.cur(part).m[part]; return this.playing ? this.step % m.len : -1; }
  drumStep(m, d) { const p = this.cur(m), l = p.dl[m][d] || p.m[m].len; return this.playing ? this.step % l : -1; }
  cur(part) { return this.pats[this.pat[part]]; }
  heard(part) { const any = this.solo.some(Boolean) || this.dsolo.some((r) => r.some(Boolean)); return any ? !!(this.solo[part] || (part < 2 && this.dsolo[part].some(Boolean))) : !this.mute[part]; }
  heardD(m, d) { if (!this.heard(m)) return false; if (this.dsolo[m].some(Boolean)) return !!this.dsolo[m][d]; const any = this.solo.some(Boolean) || this.dsolo.some((r) => r.some(Boolean)); return any ? !!this.solo[m] && !this.dmute[m][d] : !this.dmute[m][d]; }
  play() { this.playing = !this.playing; this.count = 0; this._ls = -1; if (this.playing) this.specMax.fill(0); }
  tick(dt) {                                                     // ms since the last frame
    this.t += dt; this.hit = [];
    if (this.playing) {
      this.count += dt / (15000 / this.P.bpm.v); const s = this.step;
      for (let k = this._ls + 1; k <= s; k++) this._fire(k); this._ls = s;
    }
    const f = Math.exp(-dt / 140); this.level = this.level.map((v) => v * f); this.dlev = this.dlev.map((r) => r.map((v) => v * Math.exp(-dt / 170)));
    this.master = Math.max(this.master * f, Math.min(1, this.level.reduce((a, b) => a + b * 0.4, 0))); this.gr = this.gr * Math.exp(-dt / 200);
    this._spectrum();
  }
  _fire(k) {
    if (k % 16 === 0 && k) {
      if (this.songMode) { this.songPos = (this.songPos + 1) % this.song.length; this.pat = [...this.song[this.songPos].p]; }
      else if (this.chain && this.next.every((n) => n < 0)) { const c = this.chain; const n = this.pat[0] >= c[1] ? c[0] : this.pat[0] + 1; this.pat = this.pat.map(() => n); }
      this.pat = this.pat.map((p, i) => (this.next[i] >= 0 ? this.next[i] : p)); this.next = [-1, -1, -1, -1];
    }
    for (const m of [0, 1]) { const p = this.cur(m); for (let d = 0; d < 11; d++) { const l = p.dl[m][d] || p.m[m].len, s = k % l, e = p.d[m][d][s]; if (e.on && this.heardD(m, d)) { const v = Math.min(1, e.vel / 127 + (p.acc[m][s] ? 0.2 : 0)); this.dlev[m][d] = v; this.level[m] = Math.max(this.level[m], v * (d === 0 ? 1 : 0.6)); if (d === 0 && m === 0) this.gr = Math.max(this.gr, v * this.P['ms.comp'].v / 127); this.hit.push({ part: m, drum: d, vel: v, acc: p.acc[m][s], step: s }); } } }
    for (const b of [2, 3]) { const p = this.cur(b), s = k % p.m[b].len, e = p.b[b - 2][s]; if (e.on && this.heard(b)) { this.level[b] = 0.5 + 0.4 * (e.acc ? 1 : 0.4); const h = { part: b, note: e.note + p.m[b].trans, vel: e.vel / 127, acc: e.acc, sld: e.sld, len: e.len, step: s, at: k }; this.hit.push(h); this.last[b] = h; } }
  }
  _spectrum() {                                                  // a plausible spectrum of what sounds, 120 log bands 20 Hz..20 kHz, 0..1
    const s = this.spec, f = this.P['ms.filter'].v, cut = f < 62 ? 120 * (0.15 + 0.85 * f / 62) : 999, lo = f > 66 ? (f - 66) / 61 * 95 : -1;
    const bump = (c, w, a, i) => a * Math.exp(-((i - c) ** 2) / (2 * w * w));
    for (let i = 0; i < 120; i++) {
      let v = 0.06; if (this.playing || this.master > 0.02) { v += bump(18, 7, this.dlev[0][0] * 0.8, i) + bump(15, 5, this.dlev[1][0] * 0.7, i) + bump(62, 16, (this.dlev[0][6] + this.dlev[0][1]) * 0.45, i) + bump(100, 13, (this.dlev[0][7] + this.dlev[0][8] + this.dlev[1][10]) * 0.35, i); for (const b of [2, 3]) { const n = this.last[b]; if (n) { const c = 14 + (n.note - 12) * 1.0; for (let h = 1; h < 9; h++) v += bump(c + 12 * Math.log2(h) * 1.0, 1.3, this.level[b] * 0.5 / Math.sqrt(h) * (h * 9 < this.P[`b${b}.cutoff`].v + 20 ? 1 : 0.25), i); } } }
      if (i > cut) v *= Math.exp(-(i - cut) / 7); if (i < lo) v *= Math.exp(-(lo - i) / 7); v = Math.min(1, v) * (0.96 + 0.04 * Math.sin(i * 1.7 + this.t / 60)); s[i] = Math.max(v, s[i] * 0.86); this.specMax[i] = Math.max(this.specMax[i], s[i]);
    }
  }
  // ---- actions
  touch(msg) { this.dirty = 1; this.undoN = Math.min(32, this.undoN + 1); this.redoN = 0; if (msg) this.log = msg; }
  toggleStep(part, drum, s) { const e = part < 2 ? this.cur(part).d[part][drum][s] : this.cur(part).b[part - 2][s]; e.on ^= 1; this.touch(); return e; }
  stepAt(part, drum, s) { return part < 2 ? this.cur(part).d[part][drum][s] : this.cur(part).b[part - 2][s]; }
  accent(part, s) { const p = this.cur(part); if (part < 2) p.acc[part][s] ^= 1; else p.b[part - 2][s].acc ^= 1; this.touch(); }
  slide(part, s) { this.cur(part).b[part - 2][s].sld ^= 1; this.touch(); }
  lock(part, drum, s, id, d) { const e = this.stepAt(part, drum, s); const k = id.split('.').pop(); e.lock = e.lock || {}; e.lock[k] = clamp((e.lock[k] ?? this.P[id].v) + d, 0, 127); this.touch(); }
  empty(n) { const p = this.pats[n]; return !p.d.some((m) => m.some((d) => d.some((s) => s.on))) && !p.b.some((b) => b.some((s) => s.on)); }
  queue(n, part = -1) { if (!this.playing) { if (part < 0) this.pat = [n, n, n, n]; else this.pat[part] = n; } else if (part < 0) this.next = [n, n, n, n]; else this.next[part] = n; this.chain = null; this.songMode = 0; }
  copyPat(a, b) { this.pats[b] = structuredClone(this.pats[a]); this.touch(`COPIED TO ${b + 1}`); }
  clearPart(part) { const p = this.cur(part); if (part < 2) p.d[part].forEach((d) => d.forEach((s) => Object.assign(s, st()))); else p.b[part - 2].forEach((s) => Object.assign(s, nst())); this.touch('CLEARED'); }
  undo() { if (this.undoN) { this.undoN--; this.redoN++; this.log = 'UNDO'; } } redo() { if (this.redoN) { this.redoN--; this.undoN++; this.log = 'REDO'; } }   // (counts only, in this model)
  save() { this.dirty = 0; this.log = 'SAVED'; }
  tap() { const t = this.t; this.taps = this.taps.filter((x) => t - x < 2000).concat(t).slice(-4); if (this.taps.length > 2) { const d = (t - this.taps[0]) / (this.taps.length - 1); this.P.bpm.v = clamp(Math.round(60000 / d), 40, 240); } }
  rnd() { this.seed = (this.seed * 25173 + 13849) & 0xffff; return this.seed / 65536; }
  generate(part) { const q = (k) => this.P[`b${part}.${k}`].v, sc = [[0, 2, 3, 5, 7, 8, 10], [0, 1, 3, 5, 7, 8, 10], [0, 2, 3, 5, 7, 8, 11], [0, 3, 5, 7, 10], [0, 2, 3, 5, 7, 9, 10], [0, 2, 4, 5, 7, 9, 11]][q('scale')]; const b = this.cur(part).b[part - 2]; for (let i = 0; i < this.cur(part).m[part].len; i++) { Object.assign(b[i], nst()); if (this.rnd() * 127 < q('dens')) { b[i].on = 1; b[i].note = 12 + q('root') + 12 * Math.floor(this.rnd() * (q('octs') + 1)) + sc[Math.floor(this.rnd() * sc.length)]; b[i].acc = this.rnd() * 127 < q('gacc') ? 1 : 0; b[i].sld = this.rnd() * 127 < q('gsld') ? 1 : 0; } } this.touch('NEW LINE'); }
  mutate(part) { const b = this.cur(part).b[part - 2]; for (let i = 0; i < 16; i++) if (this.rnd() < 0.25 && b[i].on) b[i].note += [-5, 3, 7, 12, -12][Math.floor(this.rnd() * 5)]; b.forEach((s) => { s.note = clamp(s.note, 12, 60); }); this.touch('MUTATED'); }
}
export const noteName = (n) => NOTES[((n % 12) + 12) % 12] + (Math.floor(n / 12));
// where the black keys sit, in white-key units from the left (centres)
export const BLACK_X = [1, 2, 3, 5, 6, 8, 9, 10, 12, 13, 15];

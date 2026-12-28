// Plays random games with the page's own rules and writes every position for the C++ programs to check.
// node tests/positions.js <games> <seed>
// node tests/positions.js perft "<position>" <depth>
const fs = require('fs');
const { legal, make, inCheck } = require('../client/rules.js');
const parse = (t) => {
  const [b, turn, cr, ep, limit, w, k, many] = t.split(' ');
  return {
    b: [...b],
    turn,
    cr: [...cr].map(Number),
    ep: +ep,
    half: 0,
    limit: +limit,
    used: { w: +w, b: +k },
    many: many === '1',
  };
};
const text = (s) =>
  `${s.b.join('')} ${s.turn} ${s.cr.join('')} ${s.ep} ${s.limit} ${s.used.w} ${s.used.b} ${+s.many}`;
const fen = (f) => f.replace(/\//g, '').replace(/\d/g, (n) => '.'.repeat(n));
const [, , A, B, C] = process.argv;
if (A === 'perft') {
  const go = (s, d) => {
    const m = legal(s);
    return d < 2 ? m.length : m.reduce((a, x) => a + go(make(s, x), d - 1), 0);
  };
  console.log(go(parse(B), +C));
  return;
}
let seed = +B || 1;
const rnd = () => {
  seed = (seed + 0x6d2b79f5) | 0;
  let t = Math.imul(seed ^ (seed >>> 15), 1 | seed);
  t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
  return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
};
const fnv = (s, h) => {
  for (let i = 0; i < s.length; i++) h = Math.imul(h ^ s.charCodeAt(i), 16777619);
  return h >>> 0;
};
const STARTS = [
  'rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w 1111',
  'rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w 1111',
  'r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w 1111',
  'r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w 0011',
  '8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w 0000',
  'r3k2r/8/8/8/8/8/8/R3K2R b 1111',
  '4k3/PPPP4/8/8/8/8/4pppp/4K3 w 0000',
];
let out = [];
for (let g = 0; g < +A; g++) {
  const [f, t, c] = STARTS[g % STARTS.length].split(' ');
  let s = parse(`${fen(f)} ${t} ${c} -1 ${[99, 3, 1, 0][Math.floor(rnd() * 4)]} 0 0 ${(g >> 1) & 1}`);
  for (let i = 0; i < 160 && s.half < 100; i++) {
    const ms = legal(s);
    let a = 0,
      b = 0;
    for (const m of ms) {
      const n = make(s, m),
        x = `${m.f},${m.t},${m.tr.length ? m.tr.join('+') : -1},${m.p || '-'}:${text(n)} ${n.half}`;
      a = (a + fnv(x, 2166136261)) >>> 0;
      b = (b + fnv(x, 84696351)) >>> 0;
    }
    out.push(`${text(s)} ${s.half} ${ms.length} ${+inCheck(s, s.turn)} ${a} ${b}`);
    if (!ms.length) break;
    const pl = ms.filter((m) => !m.tr.length),
      pool = pl.length && rnd() < 0.6 ? pl : ms;
    s = make(s, pool[Math.floor(rnd() * pool.length)]);
  }
  if (out.length > 2000) {
    fs.writeSync(1, out.join('\n') + '\n');
    out = [];
  }
}
if (out.length) fs.writeSync(1, out.join('\n') + '\n');

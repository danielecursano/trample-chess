// The rules of Trample chess. Used by the page and by the tests.
// A position is a list of 64 squares from a8 to h1 plus turn, castling rights, en passant square and tramples used.
const START = 'rnbqkbnrpppppppp' + '.'.repeat(32) + 'PPPPPPPPRNBQKBNR';
const col = (p) => (p === '.' ? '' : p < 'a' ? 'w' : 'b'),
  opp = (c) => (c === 'w' ? 'b' : 'w');
const D = {
  b: [
    [1, 1],
    [1, -1],
    [-1, 1],
    [-1, -1],
  ],
  r: [
    [1, 0],
    [-1, 0],
    [0, 1],
    [0, -1],
  ],
  n: [
    [1, 2],
    [2, 1],
    [-1, 2],
    [-2, 1],
    [1, -2],
    [2, -1],
    [-1, -2],
    [-2, -1],
  ],
};
D.q = D.k = [...D.b, ...D.r];
const fresh = (limit, many) => ({
  b: [...START],
  turn: 'w',
  cr: [1, 1, 1, 1],
  ep: -1,
  half: 0,
  used: { w: 0, b: 0 },
  limit,
  many: !!many,
});
const at = (r, c) => (r < 0 || c < 0 || r > 7 || c > 7 ? -1 : r * 8 + c);
// Moves of a non-pawn piece, castling excluded. tr lists the friendly pieces the move removes, nearest first.
// s.limit caps them per player and game. s.many lets one slide remove several; otherwise one is the most.
function reach(s, f) {
  const b = s.b,
    me = col(b[f]),
    t = b[f].toLowerCase(),
    r = f >> 3,
    c = f & 7,
    out = [];
  const left = t === 'k' ? 0 : Math.min(s.limit - s.used[me], s.many ? 99 : 1);
  for (const [dr, dc] of D[t]) {
    let tr = [];
    for (let i = 1; i < 8; i++) {
      const q = at(r + dr * i, c + dc * i);
      if (q < 0) break;
      const o = col(b[q]);
      if (o === me) {
        if (tr.length >= left || b[q].toLowerCase() === 'k') break;
        tr = [...tr, q];
        out.push({ f, t: q, tr });
      } else {
        if (tr.length && b[q].toLowerCase() === 'k') break; // no check through your own piece
        out.push({ f, t: q, tr });
        if (o) break;
      }
      if (t === 'n' || t === 'k') break;
    }
  }
  return out;
}
function attacked(s, sq, by) {
  for (let f = 0; f < 64; f++) {
    if (col(s.b[f]) !== by) continue;
    if (s.b[f].toLowerCase() === 'p') {
      const r = (f >> 3) + (by === 'w' ? -1 : 1);
      if (at(r, (f & 7) - 1) === sq || at(r, (f & 7) + 1) === sq) return true;
    } else if (reach(s, f).some((m) => m.t === sq)) return true;
  }
  return false;
}
const inCheck = (s, c) => attacked(s, s.b.indexOf(c === 'w' ? 'K' : 'k'), opp(c));
function make(s, m) {
  const b = [...s.b],
    p = b[m.f],
    me = s.turn,
    cap = b[m.t] !== '.';
  for (const q of m.tr) b[q] = '.';
  b[m.f] = '.';
  b[m.t] = m.p ? (me === 'w' ? m.p.toUpperCase() : m.p) : p;
  if (m.ep) b[m.t + (me === 'w' ? 8 : -8)] = '.';
  if (m.cs) {
    b[m.cs[1]] = b[m.cs[0]];
    b[m.cs[0]] = '.';
  }
  const hit = (q) => m.f === q || m.t === q || m.tr.includes(q),
    pawn = p.toLowerCase() === 'p';
  return {
    b,
    turn: opp(me),
    limit: s.limit,
    many: s.many,
    cr: [
      s.cr[0] && !hit(60) && !hit(63) ? 1 : 0,
      s.cr[1] && !hit(60) && !hit(56) ? 1 : 0,
      s.cr[2] && !hit(4) && !hit(7) ? 1 : 0,
      s.cr[3] && !hit(4) && !hit(0) ? 1 : 0,
    ],
    ep: pawn && Math.abs(m.t - m.f) === 16 ? (m.t + m.f) / 2 : -1,
    half: pawn || cap || m.tr.length ? 0 : s.half + 1,
    used: { ...s.used, [me]: s.used[me] + m.tr.length },
  };
}
// Every move, including ones that leave the king in check.
function pseudo(s) {
  const me = s.turn,
    b = s.b,
    ms = [];
  for (let f = 0; f < 64; f++) {
    if (col(b[f]) !== me) continue;
    if (b[f].toLowerCase() !== 'p') {
      ms.push(...reach(s, f));
      continue;
    }
    const d = me === 'w' ? -1 : 1,
      r = f >> 3,
      c = f & 7,
      add = (t, x) => {
        if (t >> 3 === 0 || t >> 3 === 7) for (const p of 'qrbn') ms.push({ f, t, tr: [], p });
        else ms.push({ f, t, tr: [], ...x });
      };
    const a = at(r + d, c);
    if (b[a] === '.') {
      add(a);
      const a2 = at(r + 2 * d, c);
      if (r === (me === 'w' ? 6 : 1) && b[a2] === '.') add(a2);
    }
    for (const e of [-1, 1]) {
      const q = at(r + d, c + e);
      if (q < 0) continue;
      if (col(b[q]) === opp(me)) add(q);
      else if (q === s.ep) add(q, { ep: 1 });
    }
  }
  const k = me === 'w' ? 60 : 4,
    i = me === 'w' ? 0 : 2;
  if ((s.cr[i] || s.cr[i + 1]) && !attacked(s, k, opp(me))) {
    const safe = (q) => {
      const n = make(s, { f: k, t: q, tr: [] });
      return !attacked(n, q, opp(me));
    };
    if (s.cr[i] && b[k + 1] === '.' && b[k + 2] === '.' && safe(k + 1))
      ms.push({ f: k, t: k + 2, tr: [], cs: [k + 3, k + 1] });
    if (s.cr[i + 1] && b[k - 1] === '.' && b[k - 2] === '.' && b[k - 3] === '.' && safe(k - 1))
      ms.push({ f: k, t: k - 2, tr: [], cs: [k - 4, k - 1] });
  }
  return ms;
}
const legal = (s) => pseudo(s).filter((m) => !inCheck(make(s, m), s.turn));
const nm = (q) => 'abcdefgh'[q & 7] + (8 - (q >> 3));
function san(s, m, ms) {
  const p = s.b[m.f].toUpperCase(),
    n = make(s, m),
    x = m.ep || (s.b[m.t] !== '.' && !m.tr.includes(m.t)) ? 'x' : '';
  let r;
  if (m.cs) r = m.t > m.f ? 'O-O' : 'O-O-O';
  else if (p === 'P') r = (x ? nm(m.f)[0] + 'x' : '') + nm(m.t) + (m.p ? '=' + m.p.toUpperCase() : '');
  else {
    const o = ms.filter((y) => y.t === m.t && y.f !== m.f && s.b[y.f] === s.b[m.f]);
    let q = '';
    if (o.length)
      q = !o.some((y) => (y.f & 7) === (m.f & 7))
        ? nm(m.f)[0]
        : !o.some((y) => y.f >> 3 === m.f >> 3)
          ? nm(m.f)[1]
          : nm(m.f);
    r = p + q + x + nm(m.t) + (m.tr.length ? ` (−${m.tr.map(nm).join(' −')})` : '');
  }
  return r + (inCheck(n, n.turn) ? (legal(n).length ? '+' : '#') : '');
}
const uci = (m) => nm(m.f) + nm(m.t) + (m.p || '');
const key = (s) => s.b.join('') + s.turn + s.cr + s.used.w + s.used.b;
if (typeof module !== 'undefined') module.exports = { fresh, legal, make, inCheck, san, uci, key };

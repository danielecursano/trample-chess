// Recomputes the tables in analysis/README.md from the recorded games.
// node analysis/summary.js
'use strict';
const fs = require('fs');
const path = require('path');

const BATCHES = [
  ['Normal chess', 'normal-chess', 150],
  ['One piece per move', 'one-piece-rule', 150],
  ['No limit per move', 'no-limit', 0],
  ['One per move, 3 per game', 'limit-3-each', 0],
  ['One per move, 1 per game', 'limit-1-each', 0],
  ['Only White tramples', 'only-white-tramples', 0],
  ['Only Black tramples', 'only-black-tramples', 0],
];
const pct = (a, b) => ((100 * a) / b).toFixed(1) + '%';

function games(name) {
  const lines = fs
    .readFileSync(path.join(__dirname, 'games', name + '.txt'), 'utf8')
    .trim()
    .split('\n');
  return lines.slice(1).map((l) => {
    const [result, , plies, , , moves] = l.split(' | ');
    return { result: +result, plies: +plies, moves: moves.trim().split(' ') };
  });
}

function balance(title, list) {
  const n = list.length;
  const w = list.filter((g) => g.result > 0).length;
  const b = list.filter((g) => g.result < 0).length;
  const score = (w + (n - w - b) / 2) / n;
  const spread = list.reduce((a, g) => a + ((g.result + 1) / 2 - score) ** 2, 0) / n;
  const margin = 1.96 * Math.sqrt(spread / n);
  console.log(
    `| ${title} | ${n} | ${pct(w, n)} | ${pct(n - w - b, n)} | ${pct(b, n)} | ${pct(score, 1)} ± ${(margin * 100).toFixed(1)} |`,
  );
}

// Follows the pieces through each game to see what tramples cost and what they won.
function tramples(title, list) {
  const t = {
    all: 0,
    several: 0,
    captures: 0,
    pawnOnly: 0,
    games: 0,
    first: [],
    by: { B: 0, R: 0, Q: 0, N: 0 },
  };
  for (const g of list) {
    const at = {};
    'RNBQKBNR'.split('').forEach((p, i) => {
      const f = 'abcdefgh'[i];
      Object.assign(at, { [f + 1]: p, [f + 8]: p, [f + 2]: 'P', [f + 7]: 'P' });
    });
    let seen = false;
    g.moves.forEach((m, ply) => {
      const [, piece, from, x, to, promo, gone] = /^([NBRQK]?)(..)([-x])(..)(?:=(.))?(?:\(-(.*?)\))?/.exec(m);
      if (gone) {
        const list = gone.split(',');
        t.all++;
        t.by[piece]++;
        if (list.length > 1) t.several++;
        if (x === 'x') t.captures++;
        if (list.every((q) => at[q] === 'P')) t.pawnOnly++;
        if (!seen) t.first.push(Math.floor(ply / 2) + 1);
        seen = true;
        list.forEach((q) => delete at[q]);
      }
      if (piece === 'K' && from[0] === 'e' && 'gc'.includes(to[0])) {
        const [a, b] = to[0] === 'g' ? 'hf' : 'ad';
        delete at[a + to[1]];
        at[b + to[1]] = 'R';
      }
      if (!piece && x === 'x' && !at[to]) delete at[to[0] + from[1]];
      delete at[from];
      at[to] = promo || piece || 'P';
    });
    if (seen) t.games++;
  }
  t.first.sort((a, b) => a - b);
  console.log(
    `\n${title}: ${t.all} tramples in ${list.length} games (${(t.all / list.length).toFixed(1)} per game)`,
  );
  console.log(
    `  games with a trample ${pct(t.games, list.length)}, median move of the first one ${t.first[t.first.length >> 1]}`,
  );
  console.log(
    `  also captured an enemy ${pct(t.captures, t.all)}, cost only pawns ${pct(t.pawnOnly, t.all)}, removed several ${t.several}`,
  );
  console.log(
    `  by ${Object.entries(t.by)
      .map(([p, n]) => `${p} ${pct(n, t.all)}`)
      .join(', ')}`,
  );
}

console.log(
  '| Rules | Games | White wins | Draws | Black wins | White score |\n| --- | --- | --- | --- | --- | --- |',
);
const data = BATCHES.map(([title, file, slow]) => [title, games(file), slow]);
for (const [title, list, slow] of data) balance(title, list.slice(slow));
console.log('\nSlower games, 120,000 positions per move');
for (const [title, list, slow] of data) if (slow) balance(title, list.slice(0, slow));
for (const [title, list, slow] of data.slice(1, 3)) tramples(title, list.slice(slow));

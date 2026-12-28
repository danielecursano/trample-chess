// Starts the server and plays against it over HTTP. node --test tests/server.test.js
'use strict';
const test = require('node:test');
const assert = require('node:assert');
const http = require('http');
const path = require('path');
const { spawn } = require('child_process');
const { fresh, legal, make, uci } = require('../client/rules.js');

let child, port;
test.before(async () => {
  const script = path.join(__dirname, '../server/server.js');
  child = spawn(process.execPath, [script], { env: { ...process.env, PORT: '0' } });
  port = await new Promise((ok) => child.stdout.on('data', (d) => ok(+/localhost:(\d+)/.exec(d)[1])));
});
test.after(() => child.kill());

const base = { rule: 'one', limit: 99, moves: [] };
const post = (body, signal) =>
  fetch(`http://127.0.0.1:${port}/api/go`, {
    method: 'POST',
    signal,
    headers: { 'content-type': 'application/json' },
    body: JSON.stringify(body),
  });
const answer = async (body) => {
  const text = await (await post(body)).text();
  return text
    .trim()
    .split('\n')
    .map((l) => JSON.parse(l));
};

const RULES = [
  ['one', 99],
  ['one', 1],
  ['nolimit', 99],
  ['nolimit', 3],
];
for (const [rule, limit] of RULES) {
  test(`plays only legal moves: rule ${rule}, limit ${limit}`, async () => {
    let s = fresh(limit, rule === 'nolimit');
    const moves = [];
    for (let i = 0; i < 80; i++) {
      const all = legal(s);
      if (!all.length || s.half >= 100) break;
      const last = (await answer({ rule, limit, moves, depth: 3, margin: 60 })).at(-1);
      const m = all.find((x) => uci(x) === last.best);
      assert.ok(m, `illegal answer ${JSON.stringify(last)} after ${moves.join(' ')}`);
      moves.push(uci(m));
      s = make(s, m);
    }
    assert.ok(moves.length > 20);
  });
}

test('finds a mate in one and reports it', async () => {
  const moves = ['e2e4', 'e7e5', 'f1c4', 'b8c6', 'd1h5', 'g8f6'];
  const out = await answer({ ...base, moves, depth: 4 });
  assert.deepStrictEqual([out.at(-1).best, out.at(-2).mate], ['h5f7', 1]);
});

test('reports several lines, best first', async () => {
  const last = (await answer({ ...base, depth: 5, multipv: 3 })).filter((o) => o.depth === 5);
  assert.deepStrictEqual(
    last.map((o) => o.line),
    [1, 2, 3],
  );
  assert.ok(last[0].cp >= last[1].cp && last[1].cp >= last[2].cp);
});

test('stops thinking when the page goes away, and frees the engine', async () => {
  for (let i = 0; i < 12; i++) {
    const c = new AbortController();
    const r = await post({ ...base, movetime: 60000 }, c.signal);
    assert.strictEqual(r.status, 200);
    await r.body.getReader().read();
    c.abort();
    await new Promise((ok) => setTimeout(ok, 50));
  }
  assert.ok((await answer({ ...base, depth: 2 })).at(-1).best);
});

test('refuses bad requests', async () => {
  const bad = [
    { rule: 'x' },
    { limit: 100 },
    { moves: ['e2e4\nquit'] },
    { depth: 0 },
    { depth: undefined },
    { multipv: 99 },
  ];
  for (const b of bad) {
    assert.strictEqual((await post({ ...base, depth: 2, ...b })).status, 400, JSON.stringify(b));
  }
  assert.ok((await answer({ ...base, depth: 2, moves: ['e2e5'] })).at(-1).error);
});

const get = (url, headers) =>
  new Promise((ok) =>
    http.get({ host: '127.0.0.1', port, path: url, headers }, (r) => {
      r.resume();
      ok(r.statusCode);
    }),
  );

test('serves only the page, and only to this computer', async () => {
  assert.strictEqual(await get('/'), 200);
  assert.strictEqual(await get('/app.js'), 200);
  assert.strictEqual(await get('/../server/server.js'), 404);
  assert.strictEqual(await get('/%2e%2e/server/server.js'), 404);
  assert.strictEqual(await get('/', { host: 'evil.example' }), 403);
});

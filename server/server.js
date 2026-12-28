// Local server: serves the page and lets it talk to the C++ engine. Needs only Node.js, no packages.
//
//   GET  /            the page
//   POST /api/go      {rule, limit, moves, depth?, movetime?, multipv?, margin?}
//                     answers with one JSON object per line: {depth, line, cp|mate, nodes, time, pv}
//                     for each new line the engine finds, then {best}. Closing the request stops the engine.
'use strict';
const http = require('http');
const fs = require('fs');
const path = require('path');
const readline = require('readline');
const { spawn } = require('child_process');

const CLIENT = path.join(__dirname, '..', 'client');
const ENGINE = process.env.ENGINE || path.join(__dirname, '..', 'trample');
const MAX_ENGINES = 4;
const TYPES = { '.html': 'text/html', '.css': 'text/css', '.js': 'text/javascript' };

// One engine process. It works on one position at a time and is reused afterwards.
class Engine {
  constructor() {
    this.dead = false;
    this.onLine = null;
    this.child = spawn(ENGINE, [], { stdio: ['pipe', 'pipe', 'inherit'] });
    this.child.on('error', (e) => this.die(e.message));
    this.child.on('exit', () => this.die('the engine stopped'));
    this.child.stdin.on('error', () => {});
    readline.createInterface({ input: this.child.stdout }).on('line', (l) => this.onLine?.(l));
  }
  die(why) {
    if (this.dead) return;
    this.dead = true;
    this.onLine?.(`error ${why}`);
  }
  send(line) {
    if (!this.dead) this.child.stdin.write(line + '\n');
  }
}

const idle = [];
let running = 0;

function parseInfo(line) {
  const w = line.split(' ');
  const after = (k) => w[w.indexOf(k) + 1];
  const at = w.indexOf('score');
  return {
    depth: +after('depth'),
    line: +after('multipv'),
    [w[at + 1]]: +w[at + 2],
    nodes: +after('nodes'),
    time: +after('time'),
    pv: w.slice(w.indexOf('pv') + 1),
  };
}

// Returns the engine commands for a request, or throws if the request makes no sense.
function commands(q) {
  const whole = (name, lo, hi) => {
    if (q[name] === undefined) return '';
    if (!Number.isInteger(q[name]) || q[name] < lo || q[name] > hi) throw new Error(`bad ${name}`);
    return ` ${name} ${q[name]}`;
  };
  if (q.rule !== 'one' && q.rule !== 'nolimit') throw new Error('bad rule');
  if (!Number.isInteger(q.limit) || q.limit < 0 || q.limit > 99) throw new Error('bad limit');
  if (!Array.isArray(q.moves) || q.moves.length > 4000) throw new Error('bad moves');
  if (!q.moves.every((m) => typeof m === 'string' && /^[a-h][1-8][a-h][1-8][qrbn]?$/.test(m)))
    throw new Error('bad moves');
  const limits = whole('depth', 1, 60) + whole('movetime', 10, 60000);
  if (!limits) throw new Error('depth or movetime is needed');
  return [
    `setoption name Rule value ${q.rule}`,
    `setoption name Limit value ${q.limit}`,
    `position startpos moves ${q.moves.join(' ')}`,
    `go${limits}${whole('multipv', 1, 10)}${whole('margin', 0, 1000)}`,
  ];
}

function go(res, lines) {
  if (running >= MAX_ENGINES) return fail(res, 503, 'the engine is busy');
  running++;
  const engine = idle.pop() || new Engine();
  let failed = false;
  const say = (o) => res.writableEnded || res.destroyed || res.write(JSON.stringify(o) + '\n');
  res.writeHead(200, { 'content-type': 'application/x-ndjson', 'cache-control': 'no-store' });
  engine.onLine = (line) => {
    if (line.startsWith('info ')) say(parseInfo(line));
    else if (line.startsWith('error ')) {
      failed = true;
      say({ error: line.slice(6) });
      if (engine.dead) done();
    } else if (line.startsWith('bestmove ')) {
      if (!failed) say({ best: line.slice(9) });
      done();
    }
  };
  function done() {
    engine.onLine = null;
    running--;
    if (!engine.dead) idle.push(engine);
    res.end();
  }
  res.on('close', () => engine.onLine && engine.send('stop'));
  if (engine.dead) return engine.onLine('error the engine could not start');
  lines.forEach((l) => engine.send(l));
}

function fail(res, code, error) {
  res.writeHead(code, { 'content-type': 'application/json' });
  res.end(JSON.stringify({ error }) + '\n');
}

function page(req, res) {
  let name;
  try {
    name = decodeURIComponent(req.url.split('?')[0]);
  } catch {
    return fail(res, 400, 'bad address');
  }
  const file = path.join(CLIENT, name === '/' ? 'index.html' : name);
  const type = TYPES[path.extname(file)];
  if (!file.startsWith(CLIENT + path.sep) || !type) return fail(res, 404, 'not found');
  fs.readFile(file, (err, data) => {
    if (err) return fail(res, 404, 'not found');
    res.writeHead(200, { 'content-type': `${type}; charset=utf-8`, 'cache-control': 'no-cache' });
    res.end(data);
  });
}

const server = http.createServer((req, res) => {
  // Only this computer may use the server, and only from its own page.
  const host = (req.headers.host || '').replace(/:\d+$/, '');
  if (host !== 'localhost' && host !== '127.0.0.1') return fail(res, 403, 'local use only');
  if (req.method === 'GET') return page(req, res);
  if (req.method !== 'POST' || req.url !== '/api/go') return fail(res, 404, 'not found');
  if (!/^application\/json\b/.test(req.headers['content-type'] || '')) return fail(res, 415, 'send JSON');
  let body = '';
  req.setEncoding('utf8');
  req.on('data', (d) => {
    body += d;
    if (body.length > 1e5) req.destroy();
  });
  req.on('end', () => {
    let lines;
    try {
      lines = commands(JSON.parse(body));
    } catch (e) {
      return fail(res, 400, e.message);
    }
    go(res, lines);
  });
});

if (!fs.existsSync(ENGINE)) {
  console.error('The engine is not built yet. Run: make');
  process.exit(1);
}
const port = process.env.PORT === undefined ? 8080 : +process.env.PORT;
server.on('error', (e) => {
  console.error(
    e.code === 'EADDRINUSE' ? `Port ${port} is in use. Try: make run PORT=${port + 1}` : e.message,
  );
  process.exit(1);
});
server.listen(port, '127.0.0.1', () => {
  console.log(`Trample chess is running at http://localhost:${server.address().port} (Ctrl+C stops it)`);
});

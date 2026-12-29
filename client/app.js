// The page: board, move list, settings and the conversation with the engine. The rules are in rules.js.
'use strict';
const $ = (i) => document.getElementById(i),
  NAMES = { p: 'pawn', n: 'knight', b: 'bishop', r: 'rook', q: 'queen', k: 'king' },
  W = { w: 'White', b: 'Black' },
  VAL = { p: 100, n: 320, b: 330, r: 500, q: 900, k: 0 };
// How the engine thinks at each strength. margin: it may pick any move this close to the best, in centipawns.
const LEVELS = {
  easy: { depth: 2, margin: 150 },
  medium: { depth: 5, margin: 25 },
  hard: { movetime: 2000 },
};
const SH = {
  p: '<circle cx="22.5" cy="14" r="5.5"/><path d="M17 20h11l-2.5 3c0 5 2 8 5 11h-16c3-3 5-6 5-11z"/>',
  r: '<path d="M12 8h5v4h3V8h5v4h3V8h5v9l-4 3 1 14H15l1-14-4-3z"/><path class="i" d="M17 20h11"/>',
  n: '<path d="M14 34c0-9 8-10 8-15-3 2-5 4-9 4l-3-4 8-10 1-4 4 3c9 1 12 10 11 26z"/><circle class="i" cx="19.5" cy="13" r=".7"/>',
  b: '<circle cx="22.5" cy="7" r="2.5"/><path d="M22.5 9c6 5 9 10 6 15l-2 2 2 8h-12l2-8-2-2c-3-5 0-10 6-15z"/><path class="i" d="M22.5 14v7M19 17.5h7"/>',
  q: '<path d="M8 12l7 8 1-13 6.5 12L29 7l1 13 7-8-5 22H13z"/><circle cx="8" cy="11" r="2"/><circle cx="16" cy="6.5" r="2"/><circle cx="29" cy="6.5" r="2"/><circle cx="37" cy="11" r="2"/>',
  k: '<path d="M22.5 3v10M18.5 7h8"/><path d="M22.5 14c3-5 14-3 12 5-1 5-4 8-4 15h-16c0-7-3-10-4-15-2-8 9-10 12-5z"/><path class="i" d="M22.5 16v12"/>',
};
const pic = (p) => {
  const w = col(p) === 'w';
  return `<svg viewBox="0 0 45 45" aria-hidden="true" stroke-linejoin="round" stroke-linecap="round" stroke-width="1.6" fill="${w ? '#fff' : '#33302e'}" stroke="${w ? '#2a2826' : '#0d0c0b'}">${(SH[p.toLowerCase()] + '<path d="M10 34h25v5H10z"/>').replace('class="i"', w ? '' : 'stroke="#e8e4de"')}</svg>`;
};
let limit = 99,
  rule = 'one',
  log = [],
  states,
  sans,
  ms,
  sel = -1,
  flip = false,
  over = '',
  mode = 'bot',
  level = 'medium',
  me = 'w',
  job = null,
  paused = false,
  show = false,
  sounds = true,
  offline = false,
  look = null,
  note = null,
  pos = 0,
  men = [],
  drag = null;
const cur = () => states[states.length - 1],
  live = () => pos === states.length - 1;
const botTurn = () => !over && (mode === 'watch' || (mode === 'bot' && cur().turn !== me));
function push(m) {
  const s = cur();
  sans.push(san(s, m, ms));
  log.push(m);
  states.push(make(s, m));
  ms = legal(cur());
}
// Ask the engine about the position after the first n moves. onInfo gets each line it reports; resolves to its move.
async function ask(n, how, signal, onInfo) {
  const r = await fetch('/api/go', {
    method: 'POST',
    signal,
    headers: { 'content-type': 'application/json' },
    body: JSON.stringify({ rule, limit, moves: log.slice(0, n).map(uci), ...how }),
  });
  if (!r.ok) throw new Error((await r.json().catch(() => ({}))).error || 'the server answered ' + r.status);
  const rd = r.body.pipeThrough(new TextDecoderStream()).getReader();
  let buf = '',
    best = null;
  for (;;) {
    const { value, done } = await rd.read();
    if (done) break;
    buf += value;
    const l = buf.split('\n');
    buf = l.pop();
    for (const x of l) {
      const o = JSON.parse(x);
      if (o.error) throw new Error(o.error);
      if (o.best) best = o.best;
      else if (!signal.aborted) onInfo(o);
    }
  }
  if (!best) throw new Error('no answer from the engine');
  return best;
}
const wait = (ms, signal) =>
  new Promise((ok) => {
    const t = setTimeout(ok, ms);
    signal.addEventListener('abort', () => {
      clearTimeout(t);
      ok();
    });
  });
function halt() {
  job?.abort();
  job = null;
}
// Let the engine move if it is its turn.
async function go() {
  halt();
  study();
  if (!botTurn() || (mode === 'watch' && paused)) return;
  const j = (job = new AbortController()),
    n = log.length,
    t0 = Date.now();
  // Watched games open with some variety, so that they are not all the same.
  const how = mode === 'watch' && n < 8 ? { depth: 5, margin: 35 } : LEVELS[level];
  try {
    const best = await ask(n, how, j.signal, (o) => {
      if (show && live()) reveal(n, o);
    });
    await wait(Math.max(0, (mode === 'watch' ? 700 : 450) - (Date.now() - t0)), j.signal);
    if (job !== j) return;
    job = null;
    const back = offline;
    offline = false;
    const m = ms.find((x) => uci(x) === best);
    if (m) play(m);
    else if (back) draw();
  } catch (e) {
    if (job !== j) return;
    offline = true;
    draw();
    await wait(3000, j.signal);
    if (job === j) go();
  }
}
// Analysis of the position on the board, unless the engine is already thinking about it for its own move.
async function study() {
  look?.abort();
  look = null;
  $('look').textContent = show ? 'Hide' : 'Show';
  $('look').setAttribute('aria-pressed', show);
  $('info').hidden = !show;
  if (!show) return;
  const n = pos;
  if (note?.n !== n) {
    note = { n, lines: [] };
    paint();
  }
  if (live() && (over || (botTurn() && !(mode === 'watch' && paused)))) return;
  const j = (look = new AbortController());
  await wait(120, j.signal);
  if (j.signal.aborted) return;
  try {
    await ask(n, { movetime: 15000, multipv: 3 }, j.signal, (o) => reveal(n, o));
    offline = false;
  } catch (e) {
    if (look !== j) return;
    note = { n, lines: [], error: 'The engine is not answering' };
    paint();
    await wait(3000, j.signal);
    if (look === j) study();
  }
}
function reveal(n, o) {
  if (n !== pos) return;
  if (note?.n !== n || o.depth < note.lines[0]?.depth) note = { n, lines: [] };
  note.lines[o.line - 1] = o;
  paint();
}
// Scores are shown from White's side: + is good for White.
const white = (o, t) => {
  const g = t === 'w' ? 1 : -1;
  return o.mate !== undefined
    ? { v: o.mate * g > 0 ? 1e4 : -1e4, s: (o.mate * g > 0 ? '' : '-') + '#' + Math.abs(o.mate) }
    : { v: o.cp * g, s: (o.cp * g > 0 ? '+' : '') + ((o.cp * g) / 100).toFixed(1) };
};
function spell(s, pv) {
  const out = [];
  let n = Math.floor(pos / 2) + 1;
  for (const [i, u] of pv.entries()) {
    const l = legal(s),
      m = l.find((x) => uci(x) === u);
    if (!m) break;
    out.push((s.turn === 'w' ? n + '. ' : i ? '' : n + '… ') + san(s, m, l));
    if (s.turn === 'b') n++;
    s = make(s, m);
  }
  return out.join(' ');
}
function paint() {
  const s = states[pos],
    L = note.lines.filter(Boolean),
    o = L[0],
    end = live() && over;
  $('score').textContent = o && !end ? white(o, s.turn).s : '';
  $('depth').textContent = end
    ? 'The game is over'
    : note.error || (o ? `depth ${o.depth}, ${(o.nodes / 1e6).toFixed(1)}M positions` : 'Thinking…');
  $('lines').replaceChildren(
    ...(end ? [] : L).map((x) => {
      const li = document.createElement('li'),
        b = document.createElement('b'),
        t = document.createElement('span');
      b.textContent = white(x, s.turn).s;
      t.textContent = t.title = spell(s, x.pv);
      li.append(b, t);
      return li;
    }),
  );
  if (o && !end)
    $('gauge').firstElementChild.style.width = 100 / (1 + Math.exp(-white(o, s.turn).v / 250)) + '%';
}
function load(d) {
  halt();
  const one = (v, l) => (l.includes(v) ? v : l[0]);
  mode = one(d?.mode, ['bot', 'two', 'watch']);
  level = one(d?.level, ['medium', 'easy', 'hard']);
  me = one(d?.me, ['w', 'b']);
  rule = one(d?.rule, ['one', 'nolimit']);
  limit = one(d?.limit, [99, 3, 1]);
  show = !!d?.show;
  sounds = d?.sounds !== false;
  paused = !!d?.paused;
  note = null;
  log = [];
  sans = [];
  states = [fresh(limit, rule === 'nolimit')];
  ms = legal(cur());
  sel = -1;
  flip = !!d?.flip;
  for (const [f, t, p] of d?.moves || []) {
    const m = ms.find((x) => x.f === f && x.t === t && (x.p || '') === (p || ''));
    if (!m) break;
    push(m);
  }
  pos = log.length;
  for (const [k, v] of Object.entries({ mode, level, me, rule, limit })) $(k).value = v;
  $('sounds').value = sounds ? 'on' : 'off';
  $('promo').hidden = true;
  draw();
  go();
}
const setup = () => ({ limit, rule, flip, mode, level, me, show, sounds });
const pack = () => ({ ...setup(), paused: mode === 'watch', moves: log.map((m) => [m.f, m.t, m.p || '']) });
const save = () => {
  try {
    localStorage.setItem('trample-server', JSON.stringify(pack()));
  } catch {}
};
function result() {
  const s = cur(),
    c = inCheck(s, s.turn);
  if (!ms.length) return [c ? `Checkmate. ${W[opp(s.turn)]} wins` : 'Stalemate. Draw', 1];
  const k = (x) => key(x) + (x === s ? ms : legal(x)).some((m) => m.ep);
  if (s.half >= 8) {
    const n = k(s);
    if (states.slice(-s.half - 1).filter((x) => k(x) === n).length >= 3)
      return ['Threefold repetition. Draw', 1];
  }
  if (s.half >= 100) return ['50 moves without progress. Draw', 1];
  const l = s.b.filter((p) => p !== '.' && p.toLowerCase() !== 'k');
  if (!l.length || (l.length === 1 && /[bn]/i.test(l[0]))) return ['Not enough pieces to mate. Draw', 1];
  return [`${mode === 'bot' ? 'Your turn' : W[s.turn] + ' to move'}${c ? ', in check' : ''}`, 0];
}
$('board').innerHTML = '<button type="button"></button>'.repeat(64);
const cells = [...$('board').children],
  sq = (i) => (flip ? 63 - i : i);
const put = (x) => {
  const i = sq(x.q);
  x.el.style.transform = `translate(${(i & 7) * 100}%,${(i >> 3) * 100}%)`;
};
// Match the pieces on screen to a position: same piece slides, others fade or appear.
function sync(b) {
  const need = b
      .map((p, q) => (p === '.' ? -1 : q))
      .filter((q) => q >= 0 && !men.some((x) => x.q === q && x.p === b[q])),
    free = men.filter((x) => b[x.q] !== x.p);
  for (const q of need) {
    const far = (x) => Math.abs((x.q & 7) - (q & 7)) + Math.abs((x.q >> 3) - (q >> 3)),
      c = free.filter((x) => x.p === b[q]).sort((x, y) => far(x) - far(y))[0];
    if (c) {
      free.splice(free.indexOf(c), 1);
      c.q = q;
    } else {
      const el = document.createElement('div');
      el.innerHTML = pic(b[q]);
      $('men').append(el);
      men.push({ p: b[q], q, el });
    }
  }
  for (const x of free) {
    x.el.className = 'gone';
    setTimeout(() => x.el.remove(), 170);
    men.splice(men.indexOf(x), 1);
  }
  men.forEach(put);
}
const cand = (q) => (sel >= 0 && live() ? ms.filter((x) => x.f === sel && x.t === q) : []);
function mark() {
  const s = states[pos],
    last = log[pos - 1],
    chk = inCheck(s, s.turn) ? s.b.indexOf(s.turn === 'w' ? 'K' : 'k') : -1,
    mine = live() && !over && !botTurn();
  cells.forEach((e, i) => {
    const q = sq(i),
      p = s.b[q],
      m = cand(q)[0];
    e.className = [
      ((q >> 3) + q) % 2 ? 'd' : '',
      mine && col(p) === s.turn ? 'own' : '',
      last && (last.f === q || last.t === q) ? 'last' : '',
      sel === q ? 'sel' : '',
      chk === q ? 'chk' : '',
      m ? (p === '.' ? 'go' : 'hit') + (m.tr.length ? ' tr' : '') : '',
    ].join(' ');
    e.setAttribute(
      'aria-label',
      nm(q) +
        (p === '.' ? '' : `, ${W[col(p)].toLowerCase()} ${NAMES[p.toLowerCase()]}`) +
        (m
          ? m.tr.length
            ? `, legal move, removes your piece on ${m.tr.map(nm).join(' and ')}`
            : ', legal move'
          : ''),
    );
  });
  hover(-1);
}
function hover(q) {
  const m = cand(q)[0];
  cells.forEach((c, i) => c.classList.toggle('over', !!m && sq(i) === q));
  men.forEach((x) => x.el.classList.toggle('doom', !!m && m.tr.includes(x.q)));
}
function draw(still) {
  const s = states[pos];
  $('men').classList.toggle('still', !!still);
  const [txt, end] = result();
  over = end;
  sync(s.b);
  if (still) {
    $('men').offsetWidth;
    $('men').classList.remove('still');
  }
  const wt = mode === 'watch',
    idle = wt && paused;
  $('status').textContent =
    end || !botTurn()
      ? txt
      : offline
        ? 'The engine is not answering. Start it with: make run'
        : idle
          ? 'Paused'
          : wt
            ? W[cur().turn] + ' is thinking…'
            : 'The engine is thinking…';
  $('me').parentElement.hidden = mode !== 'bot';
  $('level').parentElement.hidden = mode === 'two';
  $('undo').hidden = wt;
  $('pause').hidden = !wt;
  $('pause').disabled = !!end;
  $('pause').textContent = paused ? 'Continue' : 'Pause';
  cells.forEach((e, i) => {
    const q = sq(i);
    e.innerHTML =
      (i % 8 === 7 ? `<i>${8 - (q >> 3)}</i>` : '') + (i > 55 ? `<i class="f">${nm(q)[0]}</i>` : '');
  });
  mark();
  const got = { w: [], b: [] };
  log.slice(0, pos).forEach((m, i) => {
    const b = states[i].b,
      c = states[i].turn;
    if (m.ep) got[c].push(c === 'w' ? 'p' : 'P');
    else if (!m.tr.includes(m.t) && b[m.t] !== '.') got[c].push(b[m.t]);
  });
  const bar = (id, c) => {
    const u = s.used[c];
    $(id).className = 'bar' + (!over && cur().turn === c ? ' turn' : '');
    $(id).innerHTML = `<b>${mode === 'bot' ? (c === me ? 'You' : 'Engine') : W[c]}</b><div class="got">${got[
      c
    ]
      .sort((a, b) => VAL[b.toLowerCase()] - VAL[a.toLowerCase()])
      .map(pic)
      .join(
        '',
      )}</div><span>${u || limit < 99 ? `${u}${limit < 99 ? ' of ' + limit : ''} trampled` : ''}</span>`;
  };
  bar('top', flip ? 'w' : 'b');
  bar('bot', flip ? 'b' : 'w');
  const mv = (i) =>
    sans[i]
      ? `<button data-i="${i + 1}" ${pos === i + 1 ? 'class="on" aria-current="true"' : ''}>${sans[i].replace(/ \((.*?)\)(.*)/, '$2<small>$1</small>')}</button>`
      : '';
  let h = '';
  for (let i = 0; i < sans.length; i += 2) h += `<li><span>${i / 2 + 1}</span>${mv(i)}${mv(i + 1)}</li>`;
  const L = $('moves');
  L.innerHTML = h || '<li style="display:block"><p>Drag a piece or click it to start.</p></li>';
  const on = L.querySelector('.on');
  L.scrollTop = on ? on.offsetTop - L.offsetTop - L.clientHeight / 2 : 0;
  $('n0').disabled = $('n1').disabled = !pos;
  $('n2').disabled = $('n3').disabled = live();
  $('undo').disabled = !log.length || (mode === 'bot' && me === 'b' && log.length < 2);
}
function play(m) {
  const was = live();
  push(m);
  if (was) pos = log.length;
  sel = -1;
  draw();
  save();
  if (sounds) sound(kindOf(sans[sans.length - 1]));
  go();
}
// Which sound a move makes, read from its notation. Trampling removes a piece, so it sounds like a capture.
const kindOf = (t) =>
  t.endsWith('#') ? 'checkmate' : t.endsWith('+') ? 'check' : /x|−/.test(t) ? 'capture' : 'move';
function to(i) {
  pos = Math.max(0, Math.min(log.length, i));
  sel = -1;
  $('promo').hidden = true;
  draw();
  study();
}
function attempt(q) {
  const c = cand(q);
  if (!c.length) return false;
  if (c.length === 1) {
    play(c[0]);
    return true;
  }
  const box = $('promo'),
    d = box.firstElementChild,
    i = cells.findIndex((_, n) => sq(n) === q),
    o = ['q', 'n', 'r', 'b'];
  if (i > 7) o.reverse();
  d.innerHTML = o
    .map(
      (p) =>
        `<button data-p="${p}" aria-label="${NAMES[p]}">${pic(cur().turn === 'w' ? p.toUpperCase() : p)}</button>`,
    )
    .join('');
  d.style.cssText = `left:${(i & 7) * 12.5}%;${i < 8 ? 'top' : 'bottom'}:0`;
  box.onclick = (e) => {
    const p = e.target.closest('button')?.dataset.p;
    box.hidden = true;
    if (p) play(c.find((m) => m.p === p));
    else {
      sel = -1;
      draw();
    }
  };
  box.hidden = false;
  d.querySelector('[data-p=q]').focus();
  return true;
}
const free = () => live() && !over && !botTurn();
// A click on your own piece selects it; landing on it needs a drag or Shift.
function tap(q, shift) {
  const own = col(cur().b[q]) === cur().turn;
  if ((!own || shift) && attempt(q)) return;
  sel = own && q !== sel ? q : -1;
  mark();
}
const spot = (e) => {
  const r = $('board').getBoundingClientRect(),
    c = Math.floor(((e.clientX - r.left) / r.width) * 8),
    y = Math.floor(((e.clientY - r.top) / r.height) * 8);
  return c < 0 || y < 0 || c > 7 || y > 7 ? -1 : sq(y * 8 + c);
};
const B = $('board');
B.addEventListener('click', (e) => {
  if (e.detail === 0 && free()) {
    const b = e.target.closest('button');
    if (b) tap(sq(cells.indexOf(b)), e.shiftKey);
  }
});
B.addEventListener('pointerdown', (e) => {
  if (e.button || !e.isPrimary || !free()) return;
  const q = spot(e);
  if (q < 0) return;
  const own = col(cur().b[q]) === cur().turn;
  if (!own || e.shiftKey) {
    tap(q, e.shiftKey);
    return;
  }
  drag = { q, was: sel === q, x: e.clientX, y: e.clientY, m: men.find((x) => x.q === q), on: false };
  sel = q;
  mark();
  try {
    B.setPointerCapture(e.pointerId);
  } catch {}
});
B.addEventListener('pointermove', (e) => {
  if (!drag) {
    hover(sel >= 0 ? spot(e) : -1);
    return;
  }
  if (!drag.on && Math.hypot(e.clientX - drag.x, e.clientY - drag.y) < 5) return;
  if (!drag.on) {
    drag.on = true;
    drag.m.el.classList.add('drag');
    B.style.cursor = 'grabbing';
  }
  const r = B.getBoundingClientRect(),
    s = r.width / 8;
  drag.m.el.style.transform = `translate(${e.clientX - r.left - s / 2}px,${e.clientY - r.top - s / 2}px)`;
  hover(spot(e));
});
function drop(e, ok) {
  if (!drag) return;
  const d = drag;
  drag = null;
  B.style.cursor = '';
  if (!d.on) {
    if (d.was && ok) {
      sel = -1;
      mark();
    }
    return;
  }
  const q = ok ? spot(e) : -1,
    hit = q >= 0 && q !== d.q && attempt(q);
  if (hit && $('promo').hidden) {
    d.m.el.offsetWidth;
    d.m.el.classList.remove('drag');
  } else {
    d.m.el.offsetWidth;
    d.m.el.classList.remove('drag');
    put(d.m);
    hover(-1);
  }
}
B.addEventListener('pointerup', (e) => drop(e, true));
B.addEventListener('pointercancel', (e) => drop(e, false));
B.addEventListener('pointerleave', () => drag || hover(-1));
B.addEventListener('focusin', (e) => {
  if (!drag && e.target.matches(':focus-visible')) hover(sq(cells.indexOf(e.target)));
});
$('moves').onclick = (e) => {
  const b = e.target.closest('button');
  if (b) to(+b.dataset.i);
};
$('n0').onclick = () => to(0);
$('n1').onclick = () => to(pos - 1);
$('n2').onclick = () => to(pos + 1);
$('n3').onclick = () => to(log.length);
addEventListener('keydown', (e) => {
  if (e.target.matches?.('select') || e.ctrlKey || e.metaKey || e.altKey || drag) return;
  if (e.key === 'Escape') {
    sel = -1;
    $('promo').hidden = true;
    mark();
    return;
  }
  const d = { ArrowLeft: pos - 1, ArrowRight: pos + 1, Home: 0, End: log.length }[e.key];
  if (d !== undefined) {
    e.preventDefault();
    to(d);
  }
});
$('undo').onclick = () => {
  halt();
  do {
    log.pop();
    sans.pop();
    states.pop();
  } while (mode === 'bot' && log.length && cur().turn !== me);
  ms = legal(cur());
  over = '';
  pos = log.length;
  sel = -1;
  $('promo').hidden = true;
  draw();
  save();
  go();
};
$('flip').onclick = () => {
  flip = !flip;
  draw(true);
  save();
  if (show) paint();
};
let arm = 0;
$('new').onclick = () => {
  const b = $('new');
  if (log.length && !over && !arm) {
    b.textContent = 'Sure?';
    arm = setTimeout(() => {
      arm = 0;
      b.textContent = 'New game';
    }, 3000);
    return;
  }
  clearTimeout(arm);
  arm = 0;
  b.textContent = 'New game';
  load(setup());
  save();
};
$('limit').onchange = $('rule').onchange = () => {
  load({ ...setup(), limit: +$('limit').value, rule: $('rule').value });
  save();
};
$('mode').onchange =
  $('me').onchange =
  $('level').onchange =
    () => {
      mode = $('mode').value;
      me = $('me').value;
      level = $('level').value;
      paused = false;
      sel = -1;
      pos = log.length;
      $('promo').hidden = true;
      if (mode === 'bot') flip = me === 'b';
      halt();
      draw(true);
      save();
      go();
    };
$('pause').onclick = () => {
  paused = !paused;
  halt();
  if (!paused) pos = log.length;
  draw();
  go();
};
$('sounds').onchange = () => {
  sounds = $('sounds').value === 'on';
  save();
  if (sounds) sound('move');
};
$('look').onclick = () => {
  show = !show;
  save();
  study();
};
let saved;
try {
  saved = JSON.parse(localStorage.getItem('trample-server'));
} catch {}
load(saved);

// app.js - the board UI. It holds no chess rules: the C++ engine sends the
// position (FEN) and the list of legal moves, and this file only draws them
// and sends back the move you drag.
'use strict';

const $ = (id) => document.getElementById(id);
const boardEl = $('board');
const promoEl = $('promotion');

const ui = {
  state: null,          // last state from the engine
  human: 'w',           // 'w', 'b' or 'none'
  flipped: false,
  selected: null,       // square name like "e2"
  busy: false,          // waiting for the engine
  drag: null,
  error: null,          // last error from the engine, shown until the next action
  paused: false,        // no automatic AI moves while paused
  view: null,           // ply being looked at in the move list (null = the live position)
};

// Number of moves played, and whether we're looking at an earlier position.
const plyCount = () => (ui.state ? ui.state.moves.length : 0);
const viewing = () => ui.view !== null && ui.view < plyCount();

// ---------------------------------------------------------------------------
// Engine API
// ---------------------------------------------------------------------------

async function api(path, params) {
  const opts = params
    ? { method: 'POST', body: new URLSearchParams(params), headers: { 'Content-Type': 'application/x-www-form-urlencoded' } }
    : {};
  let res;
  try {
    res = await fetch(path, opts);
  } catch (e) {
    throw new Error("Can't reach the engine. Is ./chess still running?");
  }
  const data = await res.json();
  if (!res.ok) throw new Error(data.error || res.statusText);
  return data;
}

async function run(task) {
  ui.busy = true;
  ui.error = null;
  updateControls();
  try {
    await task();
    return true;
  } catch (e) {
    ui.error = e.message;
    return false;
  } finally {
    ui.busy = false;
    updateControls();
  }
}

// ---------------------------------------------------------------------------
// Board helpers
// ---------------------------------------------------------------------------

function parseFen(fen) {
  // returns {"e2": "P", ...}
  const pieces = {};
  const rows = fen.split(' ')[0].split('/');
  rows.forEach((row, i) => {
    const rank = 8 - i;
    let file = 0;
    for (const ch of row) {
      if (/\d/.test(ch)) file += Number(ch);
      else { pieces['abcdefgh'[file] + rank] = ch; file++; }
    }
  });
  return pieces;
}

const colorOf = (piece) => (piece === piece.toUpperCase() ? 'w' : 'b');
const pieceImg = (piece) => `pieces/${colorOf(piece)}${piece.toUpperCase()}.svg`;

function legalFrom(square) {
  return (ui.state?.legal || []).filter((m) => m.startsWith(square));
}

function gameOver() {
  return ui.state && ui.state.status !== 'ongoing';
}

function humanToMove() {
  return ui.state && !gameOver() && ui.state.turn === ui.human;
}

function bottomColor() {
  const base = ui.human === 'b' ? 'b' : 'w';
  return ui.flipped ? (base === 'w' ? 'b' : 'w') : base;
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------

function render() {
  const s = ui.state;
  if (!s) return;
  const past = viewing();
  const pieces = parseFen(past ? s.fens[ui.view] : s.fen);
  const whiteBottom = bottomColor() === 'w';
  const targets = ui.selected && !past ? legalFrom(ui.selected).map((m) => m.slice(2, 4)) : [];
  const lastUci = past ? (ui.view > 0 ? s.uciMoves[ui.view - 1] : null) : s.lastMove;
  const last = lastUci ? [lastUci.slice(0, 2), lastUci.slice(2, 4)] : [];
  boardEl.classList.toggle('past', past);
  let checkSq = null;
  if (s.inCheck && !past) {
    const king = s.turn === 'w' ? 'K' : 'k';
    checkSq = Object.keys(pieces).find((sq) => pieces[sq] === king);
  }

  boardEl.innerHTML = '';
  for (let row = 0; row < 8; row++) {
    for (let col = 0; col < 8; col++) {
      const file = whiteBottom ? col : 7 - col;
      const rank = whiteBottom ? 8 - row : row + 1;
      const name = 'abcdefgh'[file] + rank;
      const sq = document.createElement('div');
      sq.className = 'square ' + ((file + rank) % 2 === 1 ? 'light' : 'dark');
      sq.dataset.square = name;
      if (last.includes(name)) sq.classList.add('last');
      if (name === ui.selected) sq.classList.add('selected');
      if (name === checkSq) sq.classList.add('check');
      if (targets.includes(name)) {
        sq.classList.add('target');
        if (pieces[name] || isEnPassantTarget(name)) sq.classList.add('capture');
      }
      if (row === 7) sq.insertAdjacentHTML('beforeend', `<span class="coord file">${'abcdefgh'[file]}</span>`);
      if (col === 0) sq.insertAdjacentHTML('beforeend', `<span class="coord rank">${rank}</span>`);

      const p = pieces[name];
      if (p) {
        const img = document.createElement('img');
        img.className = 'piece';
        img.src = pieceImg(p);
        img.alt = p;
        img.draggable = false;
        sq.appendChild(img);
      }
      boardEl.appendChild(sq);
    }
  }

  // Labels
  const top = bottomColor() === 'w' ? 'b' : 'w';
  const engineName = (c) => $(c === 'w' ? 'whiteEngine' : 'blackEngine').value || 'Engine';
  const showPlayer = (el, c) => {
    const toMove = !gameOver() && s.turn === c && !past;
    const thinking = toMove && ui.busy && c !== ui.human;
    el.innerHTML = `<i class="dot ${c === 'w' ? 'white' : 'black'}"></i>` +
      `<span>${escapeHtml(c === ui.human ? 'You' : engineName(c))}</span>` +
      `<span class="tag">${thinking ? 'thinking…' : toMove ? 'to move' : ''}</span>`;
    el.classList.toggle('to-move', toMove);
  };
  showPlayer($('topLabel'), top);
  showPlayer($('bottomLabel'), bottomColor());

  renderMoves();
  renderAiInfo();
  renderStatus();
  updateControls();
}

function isEnPassantTarget(square) {
  const ep = ui.state.fen.split(' ')[3];
  return ep === square;
}

function renderMoves() {
  const list = $('moves');
  list.innerHTML = '';
  // Each cell is [text, ply] where ply = number of moves played after it (null for padding).
  let cells = ui.state.moves.map((san, i) => [san, i + 1]);
  // If the game started with black to move (loaded FEN), pad white's first move.
  const n = cells.length;
  const startedWithBlack = n % 2 === 0 ? ui.state.turn === 'b' : ui.state.turn === 'w';
  if (startedWithBlack && n) cells = [['…', null], ...cells];
  const shown = viewing() ? ui.view : plyCount();
  let currentEl = null;
  for (let i = 0; i < cells.length; i += 2) {
    const li = document.createElement('li');
    for (const cell of [cells[i], cells[i + 1]]) {
      const span = document.createElement('span');
      if (cell) {
        span.textContent = cell[0];
        if (cell[1] !== null) {
          span.className = 'move';
          span.onclick = () => goTo(cell[1]);
          if (cell[1] === shown) { span.classList.add('current'); currentEl = span; }
        }
      }
      li.appendChild(span);
    }
    list.appendChild(li);
  }
  if (viewing() && currentEl) list.scrollTop = currentEl.offsetTop - list.clientHeight / 2;  // scroll the list only, not the page
  else list.scrollTop = list.scrollHeight;
}

function renderAiInfo() {
  const el = $('aiInfo');
  const ai = ui.state.ai;
  if (!ai) { el.innerHTML = '<div class="empty">No AI move yet</div>'; return; }
  const nps = ai.timeMs > 0 ? Math.round(ai.nodes / (ai.timeMs / 1000)) : 0;
  const stat = (k, v, cls = '') => `<div class="stat ${cls}"><span class="k">${k}</span><span class="v">${v}</span></div>`;
  const depth = ai.depth ? `${ai.depth}${ai.maxDepth && ai.depth !== ai.maxDepth ? ` <small>of ${ai.maxDepth}</small>` : ''}` : '–';
  el.innerHTML =
    stat('Move', `${escapeHtml(ai.move)} <small>${ai.color === 'w' ? 'white' : 'black'}</small>`) +
    stat('Version', escapeHtml(ai.algorithm)) +
    stat('Depth', depth) +
    stat('Score', `${ai.score > 0 ? '+' : ''}${ai.score}`) +
    stat('Nodes', ai.nodes.toLocaleString()) +
    stat('Time', `${ai.timeMs.toFixed(0)} ms${nps ? ` <small>${(nps / 1e6).toFixed(1)}M n/s</small>` : ''}`) +
    (ai.note ? `<div class="note">${escapeHtml(ai.note)}</div>` : '');
}

function escapeHtml(s) {
  return s.replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
}

const STATUS_TEXT = {
  checkmate: (s) => `Checkmate. ${s.turn === 'w' ? 'Black' : 'White'} wins.`,
  stalemate: () => 'Stalemate. Draw.',
  draw_fifty_move: () => 'Draw by the fifty-move rule.',
  draw_repetition: () => 'Draw by threefold repetition.',
  draw_insufficient_material: () => 'Draw: insufficient material.',
};

function renderStatus() {
  const s = ui.state;
  const banner = $('banner');
  // Nothing is legal at the very start of a game -> move generation isn't written yet.
  const noMovegen = s.legal.length === 0 && s.moves.length === 0;
  banner.classList.toggle('hidden', !noMovegen && !ui.error);
  banner.classList.toggle('error', !!ui.error);
  if (ui.error) {
    banner.textContent = ui.error;
    setStatus('Engine error');
    return;
  }
  if (noMovegen) {
    banner.innerHTML = 'The engine returned no legal moves for this position. ' +
      'Check the FEN, or run <code>make test</code> to check move generation.';
  }

  if (viewing()) {
    const san = ui.view > 0 ? ` (${s.moves[ui.view - 1]})` : '';
    setStatus(`Viewing move ${ui.view} of ${plyCount()}${san}`);
    return;
  }
  if (ui.busy && !humanToMove() && !gameOver()) { setStatus('AI is thinking', true); return; }
  if (ui.paused && !gameOver() && !humanToMove()) { setStatus('Paused'); return; }
  if (STATUS_TEXT[s.status] && !noMovegen) { setStatus(STATUS_TEXT[s.status](s)); return; }
  if (noMovegen) { setStatus('No legal moves'); return; }
  const side = s.turn === 'w' ? 'White' : 'Black';
  const who = ui.human === 'none' ? side : s.turn === ui.human ? `Your move (${side.toLowerCase()})` : `${side} (AI) to move`;
  setStatus(who + (s.inCheck ? ', check!' : ''));
}

function setStatus(text, thinking = false) {
  const el = $('status');
  el.textContent = text;
  el.classList.toggle('thinking', thinking);
}

function updateControls() {
  const s = ui.state;
  // Only show the AI settings for the side(s) the AI plays
  $('whiteAiRow').classList.toggle('hidden', ui.human === 'w');
  $('blackAiRow').classList.toggle('hidden', ui.human === 'b');
  $('undo').disabled = ui.busy || !s || s.moves.length === 0;
  $('aiMove').disabled = ui.busy || !s || gameOver() || s.legal.length === 0;
  $('newGame').disabled = ui.busy;
  $('loadFen').disabled = ui.busy;
  $('pause').textContent = ui.paused ? 'Resume' : 'Pause';
  $('pause').classList.toggle('primary', ui.paused);
  const shown = viewing() ? ui.view : plyCount();
  $('navFirst').disabled = $('navPrev').disabled = !s || shown === 0;
  $('navNext').disabled = $('navLast').disabled = !s || !viewing();
}

// ---------------------------------------------------------------------------
// Looking back through the game (doesn't change the game itself)
// ---------------------------------------------------------------------------

function goTo(ply) {
  if (!ui.state) return;
  ply = Math.max(0, Math.min(ply, plyCount()));
  ui.selected = null;
  if (ply === plyCount()) {
    ui.view = null;
  } else {
    ui.view = ply;
    if (ui.human === 'none') ui.paused = true;   // stop AI vs AI while looking back
  }
  render();
}

const currentPly = () => (viewing() ? ui.view : plyCount());

// ---------------------------------------------------------------------------
// Playing moves
// ---------------------------------------------------------------------------

async function tryMove(from, to) {
  const candidates = legalFrom(from).filter((m) => m.slice(2, 4) === to);
  if (candidates.length === 0) return false;
  let uci = candidates[0];
  if (candidates.length > 1) {          // promotion: 4 moves with the same squares
    const choice = await askPromotion(ui.state.turn);
    if (!choice) return false;
    uci = from + to + choice;
  }
  ui.selected = null;
  await run(async () => {
    ui.state = await api('/api/move', { move: uci });
    render();
  });
  maybeAiMove();
  return true;
}

function askPromotion(color) {
  return new Promise((resolve) => {
    promoEl.innerHTML = '';
    for (const p of ['q', 'r', 'b', 'n']) {
      const btn = document.createElement('button');
      const piece = color === 'w' ? p.toUpperCase() : p;
      btn.innerHTML = `<img src="${pieceImg(piece)}" alt="${p}">`;
      btn.onclick = () => { promoEl.classList.add('hidden'); resolve(p); };
      promoEl.appendChild(btn);
    }
    promoEl.onclick = (e) => { if (e.target === promoEl) { promoEl.classList.add('hidden'); resolve(null); render(); } };
    promoEl.classList.remove('hidden');
  });
}

async function maybeAiMove() {
  const s = ui.state;
  if (!s || gameOver() || ui.busy || ui.paused || s.legal.length === 0) return;
  if (ui.human !== 'none' && s.turn === ui.human) return;
  const ok = await aiMove();
  if (ok && ui.human === 'none') setTimeout(maybeAiMove, 150);   // AI vs AI
}

async function aiMove() {
  ui.selected = null;
  const ok = await run(async () => {
    renderStatus();
    const side = ui.state.turn === 'w' ? 'white' : 'black';
    ui.state = await api('/api/ai', { engine: $(side + 'Engine').value, depth: $(side + 'Depth').value });
  });
  render();
  return ok;
}

// ---------------------------------------------------------------------------
// Mouse / touch input: drag-and-drop, or click a piece then a square
// ---------------------------------------------------------------------------

function squareAt(x, y) {
  const el = document.elementFromPoint(x, y);
  const sq = el && el.closest('.square');
  return sq ? sq.dataset.square : null;
}

function canMovePiece(square) {
  if (ui.busy || !ui.state) return false;
  if (ui.human === 'none' || !humanToMove() || viewing()) return false;
  const p = parseFen(ui.state.fen)[square];
  return p && colorOf(p) === ui.state.turn;
}

boardEl.addEventListener('pointerdown', (e) => {
  if (e.button !== 0) return;
  const square = squareAt(e.clientX, e.clientY);
  if (!square) return;

  // Clicking a highlighted target square of the selected piece -> move there
  if (ui.selected && ui.selected !== square && legalFrom(ui.selected).some((m) => m.slice(2, 4) === square)) {
    tryMove(ui.selected, square);
    return;
  }
  if (!canMovePiece(square)) {
    if (ui.selected) { ui.selected = null; render(); }
    return;
  }

  const wasSelected = ui.selected === square;
  ui.selected = square;
  render();

  // Start dragging
  const sqEl = boardEl.querySelector(`[data-square="${square}"]`);
  const img = sqEl.querySelector('.piece');
  const size = sqEl.getBoundingClientRect().width;
  const ghost = img.cloneNode();
  ghost.className = 'drag-ghost';
  ghost.style.width = ghost.style.height = size + 'px';
  document.body.appendChild(ghost);
  img.classList.add('dragging-source');
  ui.drag = { from: square, ghost, img, size, wasSelected, moved: false, hover: null };
  moveGhost(e.clientX, e.clientY);
  boardEl.setPointerCapture(e.pointerId);
  e.preventDefault();
});

function moveGhost(x, y) {
  const d = ui.drag;
  d.ghost.style.left = x - d.size / 2 + 'px';
  d.ghost.style.top = y - d.size / 2 + 'px';
}

boardEl.addEventListener('pointermove', (e) => {
  const d = ui.drag;
  if (!d) return;
  d.moved = true;
  moveGhost(e.clientX, e.clientY);
  const over = squareAt(e.clientX, e.clientY);
  if (over !== d.hover) {
    boardEl.querySelector('.square.hover')?.classList.remove('hover');
    if (over) boardEl.querySelector(`[data-square="${over}"]`)?.classList.add('hover');
    d.hover = over;
  }
});

function endDrag(e, cancelled) {
  const d = ui.drag;
  if (!d) return;
  ui.drag = null;
  d.ghost.remove();
  d.img.classList.remove('dragging-source');
  boardEl.querySelector('.square.hover')?.classList.remove('hover');
  if (cancelled) { render(); return; }

  const to = squareAt(e.clientX, e.clientY);
  if (to && to !== d.from) {
    tryMove(d.from, to).then((ok) => { if (!ok) render(); });
  } else if (to === d.from && d.wasSelected && !d.moved) {
    ui.selected = null;            // second click on the same piece: deselect
    render();
  }
}

boardEl.addEventListener('pointerup', (e) => endDrag(e, false));
boardEl.addEventListener('pointercancel', (e) => endDrag(e, true));

// ---------------------------------------------------------------------------
// Controls
// ---------------------------------------------------------------------------

async function newGame(fen = '') {
  ui.human = $('humanColor').value;
  ui.selected = null;
  ui.view = null;
  ui.paused = false;
  await run(async () => {
    ui.state = await api('/api/new', { fen });
  });
  render();
  maybeAiMove();
}

$('newGame').onclick = () => newGame($('fen').value.trim());
$('loadFen').onclick = () => newGame($('fen').value.trim());
$('flip').onclick = () => { ui.flipped = !ui.flipped; render(); };
$('aiMove').onclick = async () => { if (await aiMove()) maybeAiMove(); };
$('humanColor').onchange = () => { ui.human = $('humanColor').value; ui.flipped = false; render(); maybeAiMove(); };

$('undo').onclick = async () => {
  // Take back your last move and the AI's reply, so it's your turn again.
  const s = ui.state;
  let plies = 1;
  if (ui.human !== 'none' && s.turn === ui.human && s.moves.length >= 2) plies = 2;
  ui.selected = null;
  ui.view = null;
  await run(async () => {
    ui.state = await api('/api/undo', { plies });
  });
  render();
};

$('pause').onclick = () => {
  ui.paused = !ui.paused;
  if (!ui.paused) ui.view = null;   // resume from the latest position
  render();
  maybeAiMove();
};
$('navFirst').onclick = () => goTo(0);
$('navPrev').onclick = () => goTo(currentPly() - 1);
$('navNext').onclick = () => goTo(currentPly() + 1);
$('navLast').onclick = () => goTo(plyCount());

document.addEventListener('keydown', (e) => {
  if (e.key === 'Escape' && ui.selected) { ui.selected = null; render(); return; }
  if (['INPUT', 'SELECT', 'TEXTAREA'].includes(document.activeElement?.tagName)) return;
  const keys = { ArrowLeft: () => goTo(currentPly() - 1), ArrowRight: () => goTo(currentPly() + 1),
                 Home: () => goTo(0), End: () => goTo(plyCount()) };
  if (keys[e.key]) { e.preventDefault(); keys[e.key](); }
});

// Fill the AI menus with the versions registered in engines.h
async function loadEngines() {
  const { engines } = await api('/api/engines');
  const usesDepth = Object.fromEntries(engines.map((e) => [e.name, e.usesDepth]));
  for (const side of ['white', 'black']) {
    const sel = $(side + 'Engine');
    sel.innerHTML = '';
    for (const e of engines) sel.add(new Option(e.name, e.name));
    const saved = localStorage.getItem(sel.id);
    if (saved && saved in usesDepth) sel.value = saved;
    // Only show the depth box for versions that use it (see engines.h)
    const showDepth = () => $(side + 'Depth').classList.toggle('hidden', !usesDepth[sel.value]);
    showDepth();
    sel.onchange = () => { localStorage.setItem(sel.id, sel.value); showDepth(); render(); };
  }
  for (const id of ['whiteDepth', 'blackDepth']) {
    const input = $(id);
    const saved = localStorage.getItem(id);
    if (saved) input.value = saved;
    input.onchange = () => localStorage.setItem(id, input.value);
  }
}

// Start: show whatever game the engine has (survives a page reload)
(async () => {
  await run(loadEngines);
  await run(async () => { ui.state = await api('/api/state'); });
  render();
  maybeAiMove();
})();

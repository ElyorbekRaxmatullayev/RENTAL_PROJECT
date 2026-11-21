// The page only displays things and sends requests. Every rule lives in the C++ server.
'use strict';

const $ = (selector, root = document) => root.querySelector(selector);
const esc = (v) => String(v ?? '').replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' })[c]);

// ---------- icons and drawings ----------

const line = (d) => `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">${d}</svg>`;
const ICONS = {
  desk: line('<path d="M3 5h18v14H3zM3 10h18M9 10v9"/>'),
  catalogue: line('<path d="M4 4h7v7H4zM13 4h7v7h-7zM4 13h7v7H4zM13 13h7v7h-7z"/>'),
  my: line('<path d="M3 8l9-4 9 4v9l-9 4-9-4z"/><path d="M3 8l9 4 9-4M12 12v9"/>'),
  balance: line('<path d="M3 7h18v13H3zM3 7l3-3h12l3 3"/><path d="M21 12h-5a2 2 0 0 0 0 4h5"/>'),
  demo: line('<path d="M7 4l13 8-13 8z"/>'),
  bell: line('<path d="M6 10a6 6 0 1 1 12 0c0 6 2 7 2 7H4s2-1 2-7"/><path d="M10 20a2 2 0 0 0 4 0"/>'),
  history: line('<circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/>'),
  reports: line('<path d="M5 20v-7M12 20V5M19 20v-10"/>'),
  logout: line('<path d="M10 4H5v16h5M15 8l4 4-4 4M19 12H9"/>'),
  menu: line('<path d="M4 7h16M4 12h16M4 17h16"/>'),
  close: line('<path d="M6 6l12 12M18 6L6 18"/>'),
  search: line('<circle cx="11" cy="11" r="7"/><path d="M20 20l-4-4"/>'),
  eye: line('<path d="M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/>'),
  eyeOff: line('<path d="M3 3l18 18M10.6 5.1A9.7 9.7 0 0 1 12 5c6.4 0 10 7 10 7a17 17 0 0 1-3.2 4M6.5 6.6C3.6 8.6 2 12 2 12s3.6 7 10 7a9.6 9.6 0 0 0 4.2-.9M9.9 9.9a3 3 0 0 0 4.2 4.2"/>'),
};
const MARK = '<img src="assets/brand/logo-mark.svg" alt="" width="34" height="34">';

// One drawing per kind of thing, all from one set of lines.
const DRAWINGS = {
  laptop: '<rect x="7" y="7" width="18" height="13" rx="1.5"/><path d="M3 25h26l-2.5-5h-21z"/>',
  jacket: '<path d="M11 5L5 9 3 24l4 1v3h18v-3l4-1-2-15-6-4-5 3z"/><path d="M16 8v20M12.5 17v3M19.5 17v3"/>',
  suit: '<path d="M11 4L5 7 3 25l5 1v2h16v-2l5-1-2-18-6-3-5 8z"/><path d="M16 12v16M11 4l2 11 3-3M21 4l-2 11-3-3"/>',
  jeans: '<path d="M9 4h14l3 24h-7l-3-14-3 14H6z"/><path d="M8.5 9h15M16 9v5"/>',
  camera: '<path d="M4 10h6l2-4h8l2 4h6v16H4z"/><circle cx="16" cy="17" r="5.5"/><circle cx="16" cy="17" r="2"/>',
  projector: '<rect x="3" y="10" width="26" height="13" rx="2"/><circle cx="22" cy="16.5" r="4"/><path d="M7 14.5h7M7 18.5h7M8 23v3M24 23v3"/>',
  scope: '<rect x="3" y="6" width="26" height="20" rx="2"/><rect x="6" y="9" width="14" height="14"/><path d="M6 16h3l2-4 3 8 2-4h4"/><circle cx="24.5" cy="12" r="1.5"/><circle cx="24.5" cy="19" r="1.5"/>',
  tripod: '<rect x="11" y="4" width="10" height="6" rx="1"/><path d="M16 10v7M16 17L8 28M16 17l8 11M16 17v11"/>',
  coat: '<path d="M11 4L6 7 5 28h8l3-6 3 6h8l-1-21-5-3-5 5z"/><path d="M16 9v13M10 17h3M19 17h3"/>',
  microscope: '<path d="M13 4h6v4l-1 10h-4L13 8z"/><path d="M7 28h20M12 22h8M19 11c5 1 7 5 7 9 0 4-2 6-5 8"/>',
  speaker: '<rect x="8" y="3" width="16" height="26" rx="2"/><circle cx="16" cy="19" r="6"/><circle cx="16" cy="19" r="2"/><circle cx="16" cy="8.5" r="2"/>',
  box: '<path d="M4 11l12-6 12 6v13l-12 6-12-6z"/><path d="M4 11l12 6 12-6M16 17v13"/>',
};
const KINDS = [
  [/laptop|macbook|notebook|thinkpad/, 'laptop'], [/jacket|parka/, 'jacket'], [/suit|blazer/, 'suit'], [/jeans|trousers|pants/, 'jeans'],
  [/tripod/, 'tripod'], [/camera|dslr|gopro/, 'camera'], [/projector/, 'projector'], [/oscilloscope|multimeter/, 'scope'], [/coat|gown/, 'coat'],
  [/microscope/, 'microscope'], [/speaker/, 'speaker'],
];
function drawingFor(name, category) {
  const lower = String(name).toLowerCase();
  const hit = KINDS.find(([re]) => re.test(lower));
  if (hit) return hit[1];
  return { Laptop: 'laptop', Clothes: 'jacket', Electronics: 'speaker', 'Lab equipment': 'scope' }[category] || 'box';
}
// Each kind has a picture in assets/icons. If a file is missing, the line drawing above takes its place.
function glyph(name, category, size) {
  const kind = drawingFor(name, category);
  const cls = size === true ? ' big' : size ? ` ${size}` : '';
  return `<span class="glyph${cls}" data-kind="${kind}" aria-hidden="true"><img src="assets/icons/${kind}.webp" alt="" decoding="async"></span>`;
}
document.addEventListener('error', (event) => {
  const img = event.target;
  if (img.tagName !== 'IMG') return;
  const box = img.closest('.glyph[data-kind]');
  if (box) box.innerHTML = `<svg viewBox="0 0 32 32">${DRAWINGS[box.dataset.kind]}</svg>`;
  else img.hidden = true;
}, true);

// ---------- formats ----------

const nf = new Intl.NumberFormat('en');
const som = (v) => (v == null ? '<span class="dash">—</span>' : `${nf.format(v)} <small class="u">so'm</small>`);
const somText = (v) => `${nf.format(v)} so'm`;
const days = (n) => `${n} day${n === 1 ? '' : 's'}`;
const parseDate = (s) => { const [y, m, d] = s.split('-').map(Number); return new Date(y, m - 1, d); };
const MONTHS = ['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec'];
const WEEKDAYS = ['Sun', 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat'];
const shortDate = (s) => { const d = typeof s === 'string' ? parseDate(s) : s; return `${d.getDate()} ${MONTHS[d.getMonth()]}`; };
const dayDate = (s) => { const d = typeof s === 'string' ? parseDate(s) : s; return `${WEEKDAYS[d.getDay()]} ${d.getDate()} ${MONTHS[d.getMonth()]}`; };
const addDays = (date, n) => new Date(date.getFullYear(), date.getMonth(), date.getDate() + n);
const dayDiff = (a, b) => Math.round((parseDate(b) - parseDate(a)) / 86400000);

function dueStatus(daysLeft, due) {
  if (daysLeft < 0) return { text: `${days(-daysLeft)} late`, cls: 'neg' };
  if (daysLeft === 0) return { text: 'Due today', cls: 'warn' };
  if (daysLeft === 1) return { text: 'Due tomorrow', cls: '' };
  return { text: `Due ${shortDate(due)}`, cls: '' };
}
const pill = (s) => `<span class="pill ${s.cls}">${esc(s.text)}</span>`;
const ratingBadge = (rating, count) => (count
  ? `<span class="rate"><span class="rate-star" aria-hidden="true">★</span> ${Number(rating).toFixed(1)}<span class="sr"> out of 5</span> <small class="u">(${count})</small></span>`
  : '<span class="dash">—</span>');

// ---------- talking to the server ----------

class ApiError extends Error {
  constructor(status, message) { super(message); this.status = status; }
}

async function api(path, form) {
  let response;
  try {
    response = await fetch(`/api/${path}`, form ? { method: 'POST', body: new URLSearchParams(form) } : undefined);
  } catch {
    throw new ApiError(0, 'The server is not answering. Is rental.exe still running?');
  }
  const data = await response.json().catch(() => ({}));
  if (response.status === 401 && !path.startsWith('auth/')) {
    state.user = null;
    showAuth();
  }
  if (response.status === 429) throw new ApiError(429, 'Too many attempts. Wait a minute and try again.');
  if (!response.ok) throw new ApiError(response.status, data.error || 'Something went wrong.');
  return data;
}

// ---------- state ----------

const state = {
  user: null,
  hasAccounts: true,
  today: null,
  catalogue: { status: 'all', category: '', sort: '', q: '' },
  historyQuery: '',
  reportWeeks: 8,
};
const isManager = () => !!state.user && state.user.is_admin === 1;
const view = $('#view');
let navToken = 0;

// ---------- small interface pieces ----------

let toastTimer;
function toast(message, bad) {
  const el = $('#toast');
  el.textContent = message;
  el.classList.toggle('bad', !!bad);
  el.hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => { el.hidden = true; }, 3600);
}

function confirmBox(title, text, actionLabel, danger) {
  const box = $('#confirmDialog');
  box.innerHTML = `<form method="dialog" class="dialog-body">
    <h2 id="confirmTitle" style="font-size:18px;line-height:24px;font-weight:600">${esc(title)}</h2>
    <p>${esc(text)}</p>
    <div class="dialog-foot">
      <button class="btn" value="no">Cancel</button>
      <button class="btn ${danger ? 'danger' : 'primary'}" value="yes">${esc(actionLabel)}</button>
    </div></form>`;
  box.returnValue = '';
  box.showModal();
  return new Promise((resolve) => box.addEventListener('close', () => resolve(box.returnValue === 'yes'), { once: true }));
}

function setHtmlAndCharts(html) { view.innerHTML = html; }

function showViewError(error) {
  view.innerHTML = `<div class="error-state"><span>${esc(error.message)}</span><button class="btn" data-act="retry">Retry</button></div>`;
}

// ---------- screens ----------

async function viewDesk(token) {
  const d = await api('desk');
  if (token !== navToken) return;
  state.today = d.today;
  const late = d.out.filter((r) => r.days_left < 0);

  let finding;
  if (late.length) {
    const r = late[0];
    const more = late.length > 1 ? ` and ${late.length - 1} more` : '';
    finding = `<b>${esc(r.item)} is ${days(-r.days_left)} late</b> with ${esc(r.person)}${more}.`;
    if (d.dueThisWeek) finding += ` ${d.dueThisWeek} more ${d.dueThisWeek === 1 ? 'comes' : 'come'} back in the next 7 days.`;
  } else if (d.out.length) {
    finding = `Next back: ${esc(d.out[0].item)}, ${esc(dayDate(d.out[0].due_date))}.`;
  } else {
    finding = 'Everything is at the desk.';
  }

  let lastKpi;
  if (isManager()) {
    const change = d.earnedLast30 - d.earnedPrev30;
    const sign = change > 0 ? '+' : change < 0 ? '−' : '';
    lastKpi = `<div class="kpi"><div class="kpi-label">Earned, last 30 days</div><div class="kpi-value">${nf.format(d.earnedLast30)}<small>so'm</small></div>
      <div class="delta"><span class="${change > 0 ? 'good' : change < 0 ? 'bad' : ''}">${sign}${nf.format(Math.abs(change))}</span> vs prior 30 days</div></div>`;
  } else {
    lastKpi = `<div class="kpi"><div class="kpi-label">My things</div><div class="kpi-value">${d.mine}</div><div class="delta">out in your name</div></div>`;
  }

  setHtmlAndCharts(`
    <div class="title-row">
      <div><h1>Desk</h1><p class="sub">${finding}</p></div>
      <div class="title-actions"><button class="btn primary" data-act="rent-any">Rent an item</button></div>
    </div>
    <div class="desk-grid">
      <div class="stack-col">
        <div class="kpis">
          <div class="kpi"><div class="kpi-label">Free now</div><div class="kpi-value">${d.counts.free}<small>of ${d.counts.total}</small></div><div class="delta">ready at the desk</div></div>
          <div class="kpi"><div class="kpi-label">Out now</div><div class="kpi-value">${d.counts.out}</div><div class="delta">${d.dueThisWeek} due within 7 days</div></div>
          <div class="kpi"><div class="kpi-label">Late</div><div class="kpi-value ${d.overdue ? 'bad' : ''}">${d.overdue}</div><div class="delta">past the return date</div></div>
          ${lastKpi}
        </div>
        <section class="panel" aria-labelledby="boardTitle">
          <header><h2 id="boardTitle">Return board</h2><div id="boardLegend"></div></header>
          ${d.out.length ? '<div class="chart" id="board"></div>' : '<div class="empty">Nothing is out right now.</div>'}
        </section>
      </div>
      <div class="stack-col">
        <section class="rail-block">
          <h2>Free now</h2>
          <div class="panel tight"><div class="rows">
            ${d.free.slice(0, 4).map((i) => `<div class="row">
              ${glyph(i.name, i.category)}
              <button class="item-link grow" data-act="item" data-id="${i.id}"><span class="t"><span class="name">${esc(i.name)}</span><small>${nf.format(i.price_per_day)} so'm a day</small></span></button>
              <button class="btn" data-act="rent" data-id="${i.id}" aria-label="Rent ${esc(i.name)}">Rent</button>
            </div>`).join('') || '<div class="empty" style="margin:12px 0">Every item is out.</div>'}
          </div></div>
          <p style="margin-top:8px"><a class="card-link" href="#/catalogue">Whole catalogue</a></p>
        </section>
        <section class="rail-block">
          <h2>Just returned</h2>
          <div class="panel tight"><div class="rows">
            ${d.recent.slice(0, 3).map((r) => `<div class="row"><div class="grow"><span class="name">${esc(r.item)}</span><small>${esc(r.person)}, ${esc(shortDate(r.returned_date))}</small></div><div class="amount">${som(r.total)}</div></div>`).join('')
              || `<div class="empty" style="margin:12px 0">${isManager() ? 'Nothing has come back yet.' : 'You have not returned anything yet.'}</div>`}
          </div></div>
        </section>
      </div>
    </div>`);

  if (d.out.length) drawBoard(d);
}

function drawBoard(d) {
  const today = parseDate(d.today);
  const PAST = 6, FUTURE = 14;
  const dates = [];
  for (let i = -PAST; i <= FUTURE; i++) dates.push(addDays(today, i));
  const dayLabels = dates.map((x) => ({ label: `${WEEKDAYS[x.getDay()].slice(0, 2)} ${x.getDate()}`, short: String(x.getDate()) }));
  const weekends = dates.flatMap((x, i) => (x.getDay() === 0 || x.getDay() === 6 ? [i] : []));
  const index = (s) => dayDiff(d.today, s) + PAST;

  const rows = d.out.map((r) => {
    const bars = [{ from: index(r.start_date), to: index(r.due_date), kind: 'out', label: `Back ${shortDate(r.due_date)}`, itemId: r.item_id }];
    if (r.days_left < 0) bars.push({ from: index(r.due_date) + 1, to: PAST, kind: 'late', label: `${days(-r.days_left)} late`, itemId: r.item_id });
    return { label: r.item, sub: r.person, bars };
  });
  const kinds = {
    out: { label: 'Out', mark: 'hue', code: 'Out' },
    late: { label: 'Late', mark: 'hatch', tone: 'negative', code: '!' },
  };
  Charts.timeline($('#board'), rows, kinds, {
    days: dayLabels, weekends, today: PAST, labelWidth: 190,
    legend: $('#boardLegend'),
    onSelect: (bar) => openItem(bar.itemId),
  });
}

async function viewCatalogue(token) {
  view.innerHTML = `
    <div class="title-row">
      <div><h1>Catalogue</h1><p class="sub" id="catSub">&nbsp;</p></div>
      <div class="title-actions">
        ${isManager() ? '<button class="btn" data-act="add-item">Add item</button>' : ''}
      </div>
    </div>
    <div class="tabs tabs-row" role="tablist" aria-label="Status" id="catTabs"></div>
    <div class="toolbar">
      <input class="input slim search-field mobile-only" id="catSearch" type="search" placeholder="Find an item" aria-label="Find an item" value="${esc(state.catalogue.q)}">
      <select class="input slim" id="catCategory" aria-label="Category"></select>
      <select class="input slim" id="catSort" aria-label="Sort">
        <option value="">In catalogue order</option><option value="name">Name, A to Z</option>
        <option value="price">Cheapest first</option><option value="price-desc">Dearest first</option><option value="popular">Most rented</option><option value="rating">Best rated</option>
      </select>
      <span class="spacer"></span><span class="count" id="catCount"></span>
    </div>
    <div class="table-wrap" id="catList"><div class="skeleton"></div></div>`;
  $('#catSort').value = state.catalogue.sort;
  await refreshCatalogue(token);
}

async function refreshCatalogue(token) {
  const c = state.catalogue;
  const params = new URLSearchParams({ status: c.status, category: c.category, sort: c.sort, q: c.q });
  const data = await api(`items?${params}`);
  if (token !== navToken || !$('#catList')) return;

  $('#catSub').textContent = `${data.counts.free} of ${data.counts.total} free right now.`;
  $('#catTabs').innerHTML = [['all', 'All', data.counts.total], ['free', 'Free', data.counts.free], ['out', 'Out', data.counts.out]]
    .map(([id, label, n]) => `<button role="tab" data-act="cat-tab" data-id="${id}" aria-selected="${c.status === id}">${label} ${n}</button>`).join('');
  $('#catCategory').innerHTML = `<option value="">All categories</option>` + data.categories.map((x) => `<option value="${esc(x.category)}">${esc(x.category)} (${x.items})</option>`).join('');
  $('#catCategory').value = c.category;
  $('#catCount').textContent = `${data.items.length} ${data.items.length === 1 ? 'item' : 'items'}`;

  if (!data.items.length) {
    $('#catList').innerHTML = `<div class="empty">Nothing here matches. <button class="card-link" data-act="cat-clear">Clear the filters</button></div>`;
    return;
  }
  const cards = data.items.map((i) => {
    const status = i.rented ? (i.due_date ? dueStatus(i.days_left, i.due_date) : { text: 'Out', cls: '' }) : { text: 'Free', cls: 'pos' };
    const mine = i.rented && i.holder_id === state.user.id;
    let action = '';
    if (!i.rented) action = `<button class="btn primary" data-act="rent" data-id="${i.id}" aria-label="Rent ${esc(i.name)}">Rent</button>`;
    else if (mine || isManager()) action = `<button class="btn" data-act="return" data-id="${i.id}" data-name="${esc(i.name)}" aria-label="Return ${esc(i.name)}">Return</button>`;
    const sub = i.rented && i.holder
      ? `${esc(i.category)}, with ${esc(i.holder)}`
      : `${esc(i.category)}, rented ${i.times_rented} ${i.times_rented === 1 ? 'time' : 'times'}`;
    return `<article class="item-card${i.rented ? ' out' : ''}">
      <button class="item-link" data-act="item" data-id="${i.id}">${glyph(i.name, i.category, 'tile')}<span class="t"><span class="name">${esc(i.name)}</span><small>${sub}</small></span></button>
      ${pill(status)}
      ${i.ratings ? ratingBadge(i.rating, i.ratings) : ''}
      <div class="item-card-foot"><span class="tag">${nf.format(i.price_per_day)} <small>so'm a day</small></span>${action}</div>
    </article>`;
  }).join('');
  $('#catList').innerHTML = `<div class="cat-grid">${cards}</div>`;
}

async function viewMy(token) {
  const d = await api('my-things');
  if (token !== navToken) return;
  const running = d.out.reduce((sum, r) => sum + r.cost_so_far, 0);
  const late = d.out.filter((r) => r.days_left < 0);
  let sub;
  if (late.length) sub = `<b>${esc(late[0].item)} is ${days(-late[0].days_left)} late.</b> A late day costs one and a half normal days.`;
  else if (d.out.length) sub = `Next one to bring back: ${esc(d.out[0].item)}, ${esc(dayDate(d.out[0].due_date))}.`;
  else sub = 'You have nothing out right now.';

  const rows = d.out.map((r) => {
    const total = Math.max(1, dayDiff(r.start_date, r.due_date));
    const used = Math.min(1, Math.max(0, (total - r.days_left) / total));
    return `<tr>
      <td class="id"><button class="item-link" data-act="item" data-id="${r.item_id}">${glyph(r.item, r.category)}<span class="t"><span class="name">${esc(r.item)}</span><small>Rented ${esc(shortDate(r.start_date))}</small></span></button></td>
      <td class="meta">${pill(dueStatus(r.days_left, r.due_date))}</td>
      <td class="hide-phone"><div class="progress ${r.days_left < 0 ? 'late' : ''}" role="img" aria-label="${Math.round(used * 100)}% of the rental used"><i style="width:${(used * 100).toFixed(1)}%"></i></div></td>
      <td class="n key">${som(r.cost_so_far)}</td>
      <td class="act">
        <select class="input slim" data-change="extend" data-id="${r.rental_id}" aria-label="Extend ${esc(r.item)}">
          <option value="">Extend</option><option value="1">+1 day</option><option value="3">+3 days</option><option value="7">+7 days</option>
        </select>
        <button class="btn" data-act="return" data-id="${r.item_id}" data-name="${esc(r.item)}" aria-label="Return ${esc(r.item)}">Return</button>
      </td></tr>`;
  }).join('');

  setHtmlAndCharts(`
    <div class="title-row">
      <div><h1>My things</h1><p class="sub">${sub}</p></div>
      <div class="title-actions"><button class="btn primary" data-act="rent-any">Rent an item</button></div>
    </div>
    <div class="kpis" style="margin-bottom:var(--gap)">
      <div class="kpi"><div class="kpi-label">Out with me</div><div class="kpi-value">${d.out.length}</div></div>
      <div class="kpi"><div class="kpi-label">Running cost</div><div class="kpi-value">${nf.format(running)}<small>so'm</small></div></div>
      <div class="kpi"><div class="kpi-label">Returned so far</div><div class="kpi-value">${d.past}</div></div>
      <div class="kpi"><div class="kpi-label">Paid so far</div><div class="kpi-value">${nf.format(d.spent)}<small>so'm</small></div></div>
    </div>
    ${d.out.length
      ? `<div class="table-wrap"><table class="stack"><thead><tr><th>Item</th><th>Return</th><th>Time used</th><th class="n">Cost so far</th><th><span class="sr">Actions</span></th></tr></thead><tbody>${rows}</tbody></table></div>`
      : `<div class="empty art"><img src="assets/icons/box.webp" alt=""><p>Your rentals will appear here.</p><a class="card-link" href="#/catalogue">Browse the catalogue</a></div>`}`);
}

async function viewHistory(token) {
  const manager = isManager();
  view.innerHTML = `
    <div class="title-row">
      <div><h1>History</h1><p class="sub" id="histSub">&nbsp;</p></div>
      <div class="title-actions">${manager ? '<a class="btn" href="/api/history.csv" download>Export CSV</a>' : ''}</div>
    </div>
    <div class="toolbar">
      <input class="input slim search-field" id="histSearch" type="search" placeholder="${manager ? 'Item, person or student ID' : 'Find an item'}" aria-label="Search history" value="${esc(state.historyQuery)}">
      <span class="spacer"></span><span class="count" id="histCount"></span>
    </div>
    <div class="table-wrap" id="histList"><div class="skeleton"></div></div>`;
  await refreshHistory(token);
}

async function refreshHistory(token) {
  const data = await api(`history?${new URLSearchParams({ q: state.historyQuery })}`);
  if (token !== navToken || !$('#histList')) return;
  const manager = isManager();
  $('#histSub').textContent = data.rows.length ? `${data.rows.length} finished ${data.rows.length === 1 ? 'rental' : 'rentals'}, ${somText(data.sum)} in total.` : 'No finished rentals here.';
  $('#histCount').textContent = `${data.rows.length} ${data.rows.length === 1 ? 'rental' : 'rentals'}`;
  if (!data.rows.length) {
    $('#histList').innerHTML = `<div class="empty">${state.historyQuery ? 'Nothing matches that search.' : 'Finished rentals will be listed here.'}</div>`;
    return;
  }
  const rows = data.rows.map((r) => `<tr>
    <td class="id"><button class="item-link" data-act="item" data-id="${r.item_id}">${glyph(r.item, r.category)}<span class="t"><span class="name">${esc(r.item)}</span><small>${esc(r.category)}</small></span></button></td>
    ${manager ? `<td class="meta">${esc(r.person)}<small class="mono">${esc(r.student_id)}</small></td>` : ''}
    <td class="n meta">${esc(shortDate(r.start_date))}</td>
    <td class="n meta">${esc(shortDate(r.returned_date))}</td>
    <td class="n meta">${r.late_days ? `<span class="pill neg">${days(r.late_days)} late</span>` : '<span class="dash">On time</span>'}</td>
    <td class="n key">${som(r.total)}</td>
    <td class="n meta">${historyRating(r)}</td>
  </tr>`).join('');
  $('#histList').innerHTML = `<table class="stack"><thead><tr><th>Item</th>${manager ? '<th>Person</th>' : ''}<th class="n">Rented</th><th class="n">Returned</th><th class="n">Return</th><th class="n">Paid</th><th class="n">Rating</th></tr></thead><tbody>${rows}</tbody></table>`;
}

function historyRating(r) {
  if (r.rating) return `<span class="rate" title="${esc(r.review || '')}"><span class="rate-star" aria-hidden="true">★</span> ${r.rating}<span class="sr"> out of 5</span></span>`;
  if (r.person_id === state.user.id) return `<button class="btn" data-act="rate" data-id="${r.id}" data-name="${esc(r.item)}" aria-label="Rate ${esc(r.item)}">Rate</button>`;
  return '<span class="dash">—</span>';
}

async function viewDemo(token) {
  const d = await api('demo');
  if (token !== navToken) return;
  setHtmlAndCharts(`
    <div class="title-row">
      <div><h1>Demo</h1><p class="sub">Practice situations on your own account. Clearing removes them and puts your balance back.</p></div>
      <div class="title-actions"><button class="btn danger" data-act="demo-clear" ${d.active ? '' : 'disabled'}>Clear demo</button></div>
    </div>
    <div class="desk-grid">
      <section class="panel tight" aria-label="Scenarios"><div class="rows">
        ${d.scenarios.map((s) => `<div class="row">
          <div class="grow"><span class="name" style="font-weight:500">${esc(s.title)}</span><span class="demo-row-text">${esc(s.text)}</span></div>
          <button class="btn" data-act="demo-run" data-id="${esc(s.id)}" data-screen="${esc(s.screen)}" aria-label="Run ${esc(s.title)}">Run</button>
        </div>`).join('')}
      </div></section>
      <section class="rail-block">
        <h2>A good order to show it</h2>
        <div class="panel">
          <ol class="demo-steps">
            <li>Top up on Balance and rent something.</li>
            <li>Run “3 days left” and open the bell.</li>
            <li>Run “3 days late”, return it and see the charge.</li>
            <li>Rate the rental when you are asked.</li>
            <li>Run “Not enough money” and try to rent.</li>
            <li>Clear the demo.</li>
          </ol>
        </div>
      </section>
    </div>`);
}

async function runDemoScenario(el) {
  el.disabled = true;
  try {
    const result = await api('demo/run', { scenario: el.dataset.id });
    toast(result.message);
    const target = `#/${el.dataset.screen}`;
    if (location.hash === target) refresh(); else location.hash = target;
  } catch (e) { toast(e.message, true); el.disabled = false; }
}

async function clearDemoScenarios() {
  const ok = await confirmBox('Clear the demo?', 'Demo rentals and demo money movements are removed, and your balance goes back to what it was.', 'Clear', true);
  if (!ok) return;
  try {
    const result = await api('demo/clear', {});
    toast(result.message);
    refresh();
  } catch (e) { toast(e.message, true); }
}

async function viewReports(token) {
  const weeks = state.reportWeeks;
  const r = await api(`report?weeks=${weeks}`);
  if (token !== navToken) return;

  const today = new Date();
  const byWeek = new Map(r.earnings.map((w) => [w.week_ago, w]));
  const labels = [], values = [];
  for (let ago = weeks - 1; ago >= 0; ago--) {
    labels.push(shortDate(addDays(today, -7 * ago - 6)));
    values.push(byWeek.get(ago)?.earned ?? 0);
  }
  const t = r.totals;
  const best = r.byCategory[0];
  const sub = t.rentals ? `${esc(best.category)} earned the most: ${esc(somText(best.earned))} of ${esc(somText(t.earned))}.` : 'No rentals finished in this period.';

  setHtmlAndCharts(`
    <div class="title-row">
      <div><h1>Reports</h1><p class="sub">${sub}</p></div>
      <div class="title-actions segmented" role="group" aria-label="Period">
        ${[4, 8, 12].map((w) => `<button data-act="weeks" data-id="${w}" aria-pressed="${w === weeks}">${w} weeks</button>`).join('')}
      </div>
    </div>
    <div class="kpis">
      <div class="kpi"><div class="kpi-label">Earned</div><div class="kpi-value">${nf.format(t.earned)}<small>so'm</small></div></div>
      <div class="kpi"><div class="kpi-label">Rentals finished</div><div class="kpi-value">${t.rentals}</div></div>
      <div class="kpi"><div class="kpi-label">Returned late</div><div class="kpi-value">${t.late}<small>of ${t.rentals}</small></div></div>
      <div class="kpi"><div class="kpi-label">Average length</div><div class="kpi-value">${(+t.avg_days).toFixed(1)}<small>days</small></div></div>
    </div>
    <div class="report-grid">
      <section class="panel wide-col"><header><h2>Earned per week</h2><span class="meta">by return date, in so'm</span></header><div class="chart" id="weeklyChart"></div></section>
      <section class="panel"><header><h2>By category</h2></header><div id="catChart"></div></section>
      <section class="panel"><header><h2>Top items</h2></header><div id="topChart"></div></section>
    </div>`);

  Charts.bars($('#weeklyChart'), { labels, values, height: 200, highlight: labels.length - 1, format: (v) => `${nf.format(v)} so'm`, tickFormat: Charts.fmt.compact });
  const money = (v) => `${nf.format(v)} so'm`;
  if (r.byCategory.length) Charts.barList($('#catChart'), r.byCategory.map((x) => ({ label: x.category, value: x.earned })), { format: money, thin: true });
  else $('#catChart').innerHTML = '<div class="empty">No rentals in this period.</div>';
  if (r.topItems.length) Charts.barList($('#topChart'), r.topItems.map((x) => ({ label: x.name, value: x.earned })), { format: money, thin: true });
  else $('#topChart').innerHTML = '<div class="empty">No rentals in this period.</div>';
}

async function viewBalance(token) {
  const d = await api('balance');
  if (token !== navToken) return;
  showBalance(d.balance);
  const prefill = state.topupPrefill;
  state.topupPrefill = null;
  const sub = d.balance > 0
    ? 'A rental is paid up front. Unused days come back when you return early.'
    : 'Top up first: a rental is paid up front.';
  setHtmlAndCharts(`
    <div class="title-row"><div><h1>Balance</h1><p class="sub">${sub}</p></div></div>
    <div class="report-grid" style="margin-top:0">
      <section class="panel">
        <div class="kpi-label">On your balance</div>
        <div class="balance-now ${d.balance < 0 ? 'low' : ''}">${nf.format(d.balance)} <small class="u">so'm</small></div>
        <form id="topupForm" novalidate>
          <div class="field">
            <label for="topupAmount">Amount, so'm</label>
            <input class="input" id="topupAmount" inputmode="numeric" autocomplete="off" value="${prefill ?? ''}" aria-describedby="topupHint">
            <p class="hint" id="topupHint">Up to ${nf.format(d.maxTopUp)} so'm at a time.</p>
          </div>
          <div class="topup-picks">
            ${[50000, 100000, 200000, 500000].map((v) => `<button type="button" class="btn" data-act="pick-amount" data-id="${v}">${nf.format(v)}</button>`).join('')}
          </div>
          <p class="form-error" id="topupError" role="alert" hidden></p>
          <button class="btn primary wide" type="submit">Top up</button>
        </form>
      </section>
      <section class="panel">
        <header><h2>Movements</h2><span class="meta">latest ${d.movements.length}</span></header>
        ${d.movements.length ? `<div class="rows">${d.movements.map((m) => `<div class="row">
          <div class="grow"><span class="name">${esc(m.note)}</span><small>${esc(shortDate(m.created_on))}</small></div>
          <div class="amount ${m.amount > 0 ? 'plus' : ''}">${m.amount > 0 ? '+' : '−'}${nf.format(Math.abs(m.amount))} <small class="u">so'm</small></div>
        </div>`).join('')}</div>` : '<div class="empty">Top-ups and payments will be listed here.</div>'}
      </section>
    </div>`);
  $('#topupAmount').focus();
}

async function submitTopUp(event) {
  event.preventDefault();
  const error = $('#topupError');
  error.hidden = true;
  try {
    const result = await api('balance/top-up', { amount: $('#topupAmount').value.trim().replace(/[\s,]/g, '') });
    toast(result.message);
    refresh();
  } catch (e) {
    error.textContent = e.message;
    error.hidden = false;
  }
}

function showBalance(amount) {
  state.user.balance = amount;
  const link = $('#balanceLink');
  link.textContent = `${nf.format(amount)} so'm`;
  link.classList.toggle('low', amount < 0);
}

// ---------- item drawer ----------

async function openItem(id) {
  let data;
  try { data = await api(`items/${id}`); } catch (e) { toast(e.message, true); return; }
  const { item, current, past } = data;
  const reviews = data.reviews || [];   // older servers send no ratings
  const mine = current && current.person_id === state.user.id;
  const manager = isManager();
  let status, action = '';
  if (!item.rented) {
    status = '<span class="pill pos">Free</span>';
    action = `<button class="btn primary" data-act="rent" data-id="${item.id}">Rent this item</button>`;
  } else {
    status = current ? pill(dueStatus(current.days_left, current.due_date)) : '<span class="pill">Out</span>';
    if (mine || manager) action = `<button class="btn primary" data-act="return" data-id="${item.id}" data-name="${esc(item.name)}">Return</button>`;
  }
  const drawer = $('#drawer');
  drawer.innerHTML = `<div class="dialog-body">
    <div class="dialog-head"><h2 id="drawerTitle">${esc(item.name)}<small>${esc(item.category)}</small></h2>
      <button class="btn ghost icon" data-act="drawer-close" aria-label="Close">${ICONS.close}</button></div>
    <div class="drawer-hero">${glyph(item.name, item.category, true)}
      <div><div>${status}</div><div><span class="tag big">${nf.format(item.price_per_day)} <small>so'm a day</small></span></div></div></div>
    <dl class="facts">
      ${current ? `<div><dt>With</dt><dd>${esc(current.person)}</dd></div><div><dt>Comes back</dt><dd>${esc(dayDate(current.due_date))}</dd></div>` : ''}
      <div><dt>Rating</dt><dd>${ratingBadge(item.rating, item.ratings)}</dd></div>
      <div><dt>Times rented</dt><dd>${item.times_rented}</dd></div>
      ${manager ? `<div><dt>Earned so far</dt><dd>${som(item.earned)}</dd></div>` : ''}
    </dl>
    ${action ? `<div class="drawer-actions">${action}</div>` : ''}
    <section><h3>${manager ? 'Last rentals' : 'My past rentals'}</h3>
      ${past.length ? `<div class="rows">${past.map((p) => `<div class="row"><div class="grow"><span class="name">${manager ? esc(p.person) : 'You'}</span><small>${esc(shortDate(p.start_date))} to ${esc(shortDate(p.returned_date))}</small></div><div class="amount">${som(p.total)}</div></div>`).join('')}</div>`
        : '<p class="muted" style="margin-top:8px">Nothing finished yet.</p>'}
    </section>
    ${reviews.length ? `<section><h3>Ratings</h3>${reviews.map((r) => `<div class="review">
      <div class="review-head"><span style="font-weight:500">${esc(r.person)}</span><span class="rate"><span class="rate-star" aria-hidden="true">★</span> ${r.rating}<span class="sr"> out of 5</span></span></div>
      ${r.review ? `<p class="muted">${esc(r.review)}</p>` : ''}
    </div>`).join('')}</section>` : ''}
    ${manager ? `<div class="drawer-actions"><button class="btn" data-act="edit-item" data-id="${item.id}" data-name="${esc(item.name)}" data-category="${esc(item.category)}" data-price="${item.price_per_day}">Edit</button>
      <button class="btn danger" data-act="retire" data-id="${item.id}" data-name="${esc(item.name)}" ${item.rented ? 'disabled title="It must be back at the desk first"' : ''}>Remove from catalogue</button></div>` : ''}
  </div>`;
  if (!drawer.open) drawer.showModal();
}

// ---------- rent ----------

let quoteTimer, quoteSeq = 0;

async function openRent(itemId) {
  const box = $('#rentDialog');
  let freeItems = [], people = [];
  try {
    freeItems = (await api('items?status=free')).items;
    if (isManager()) people = (await api('people')).people;
  } catch (e) { toast(e.message, true); return; }
  if (!freeItems.length) { toast('Every item is out right now.', true); return; }
  if (!itemId) itemId = freeItems[0].id;
  if ($('#drawer').open) $('#drawer').close();

  box.innerHTML = `<form class="dialog-body" id="rentForm" novalidate>
    <div class="dialog-head"><h2 id="rentTitle">Rent an item</h2><button type="button" class="btn ghost icon" data-act="rent-close" aria-label="Close">${ICONS.close}</button></div>
    <div class="field"><label for="rentItem">Item</label>
      <select class="input" id="rentItem">${freeItems.map((i) => `<option value="${i.id}">${esc(i.name)}</option>`).join('')}</select></div>
    ${isManager() ? `<div class="field"><label for="rentPerson">Rent for</label>
      <select class="input" id="rentPerson">${people.map((p) => `<option value="${p.id}">${esc(p.name)} (${esc(p.student_id)})</option>`).join('')}</select></div>` : ''}
    <div class="field"><label for="rentDays">For how many days</label>
      <div class="day-picks">
        <input class="input" id="rentDays" inputmode="numeric" value="3" maxlength="2" aria-describedby="daysHint">
        ${[1, 3, 7, 14].map((n) => `<button type="button" class="btn" data-act="pick-days" data-id="${n}">${n}</button>`).join('')}
      </div>
      <p class="hint" id="daysHint">1 to 60 days.</p></div>
    <div class="quote" id="quote" aria-live="polite"></div>
    <p class="form-error" id="rentError" role="alert" hidden></p>
    <div class="dialog-foot"><button type="button" class="btn" data-act="rent-close">Cancel</button><button class="btn primary" id="rentSubmit" type="submit">Rent</button></div>
  </form>`;
  $('#rentItem').value = String(itemId);
  if (isManager()) $('#rentPerson').value = String(state.user.id);
  box.showModal();
  updateQuote();
}

function updateQuote() {
  clearTimeout(quoteTimer);
  quoteTimer = setTimeout(async () => {
    const seq = ++quoteSeq;
    const submit = $('#rentSubmit');
    const params = new URLSearchParams({ item: $('#rentItem').value, days: $('#rentDays').value.trim() });
    const personSelect = $('#rentPerson');
    if (personSelect) params.set('person', personSelect.value);
    const forSelf = !personSelect || Number(personSelect.value) === state.user.id;
    try {
      const q = await api(`quote?${params}`);
      if (seq !== quoteSeq) return;
      const short = q.total - q.balance;
      let moneyLine = `<div class="muted-line"><span>Balance after paying</span><span>${esc(somText(q.balance - q.total))}</span></div>`;
      if (short > 0) {
        moneyLine = `<div class="short"><span>Short by ${esc(somText(short))}</span>${forSelf ? `<button type="button" class="card-link" data-act="go-topup" data-id="${short}">Top up</button>` : '<span>on their balance</span>'}</div>`;
      }
      $('#quote').innerHTML = `
        <div class="muted-line"><span>${nf.format(q.price_per_day)} so'm × ${days(q.days)}</span><span>Bring it back by ${esc(dayDate(q.due_date))}</span></div>
        <div class="total"><span>Total</span><span>${esc(somText(q.total))}</span></div>
        <div class="muted-line"><span>Each late day</span><span>${esc(somText(q.late_per_day))}</span></div>
        ${moneyLine}`;
      submit.disabled = short > 0;
      submit.textContent = short > 0 ? 'Not enough money' : `Pay and rent for ${days(q.days)}`;
    } catch (e) {
      if (seq !== quoteSeq) return;
      $('#quote').innerHTML = `<div class="muted-line"><span>${esc(e.message)}</span></div>`;
      submit.disabled = true;
      submit.textContent = 'Rent';
    }
  }, 120);
}

async function submitRent(event) {
  event.preventDefault();
  const form = { days: $('#rentDays').value.trim() };
  if ($('#rentPerson')) form.person = $('#rentPerson').value;
  const submit = $('#rentSubmit');
  submit.disabled = true;
  try {
    const result = await api(`items/${$('#rentItem').value}/rent`, form);
    $('#rentDialog').close();
    toast(result.message);
    refresh();
  } catch (e) {
    const error = $('#rentError');
    error.textContent = e.message;
    error.hidden = false;
    submit.disabled = false;
  }
}

// ---------- rate a finished rental ----------

function openRate(id, name) {
  const box = $('#rateDialog');
  box.dataset.id = id;
  box.innerHTML = `<form class="dialog-body" id="rateForm" novalidate>
    <div class="dialog-head"><h2 id="rateTitle">How was ${esc(name)}?</h2><button type="button" class="btn ghost icon" data-act="rate-close" aria-label="Close">${ICONS.close}</button></div>
    <fieldset class="stars"><legend>Your rating</legend>
      ${[1, 2, 3, 4, 5].map((n) => `<label class="star" data-n="${n}"><input class="sr" type="radio" name="stars" value="${n}"><span aria-hidden="true">★</span><span class="sr">${n} out of 5</span></label>`).join('')}
    </fieldset>
    <div class="field"><label for="rateReview">Comment, if you like</label><input class="input" id="rateReview" maxlength="300" autocomplete="off"></div>
    <p class="form-error" id="rateError" role="alert" hidden></p>
    <div class="dialog-foot"><button type="button" class="btn" data-act="rate-close">Not now</button><button class="btn primary" id="rateSubmit" type="submit" disabled>Save rating</button></div>
  </form>`;
  if (!box.open) box.showModal();
}

function paintStars() {
  const chosen = Number($('input[name="stars"]:checked', $('#rateDialog'))?.value || 0);
  for (const star of document.querySelectorAll('#rateDialog .star')) star.classList.toggle('on', Number(star.dataset.n) <= chosen);
  $('#rateSubmit').disabled = !chosen;
}

async function submitRate(event) {
  event.preventDefault();
  const box = $('#rateDialog');
  const stars = $('input[name="stars"]:checked', box)?.value;
  try {
    const result = await api(`rentals/${box.dataset.id}/rate`, { stars, review: $('#rateReview').value });
    box.close();
    toast(result.message);
    refresh();
  } catch (e) {
    const error = $('#rateError');
    error.textContent = e.message;
    error.hidden = false;
  }
}

// ---------- notifications ----------

function renderNotices() {
  $('#noticePanel').innerHTML = `<h2>Notifications</h2>${state.notices.length
    ? `<div class="notice-list">${state.notices.map((n, i) => `<button class="notice ${esc(n.kind)} ${n.unread ? 'new' : ''}" data-act="notice" data-id="${i}"><span class="notice-title">${esc(n.title)}</span><span class="notice-text">${esc(n.text)}</span></button>`).join('')}</div>`
    : '<p class="muted">Nothing needs your attention.</p>'}`;
}

function setBellCount(unread) {
  const count = $('#bellCount');
  count.textContent = unread > 9 ? '9+' : unread;
  count.hidden = !unread;
  $('#bellBtn').setAttribute('aria-label', unread ? `Notifications, ${unread} new` : 'Notifications');
}

async function updateNotices() {
  try {
    const d = await api('notifications');
    state.notices = d.notices;
    const panelOpen = !$('#noticePanel').hidden;
    setBellCount(panelOpen ? 0 : d.unread);
    if (panelOpen) renderNotices();
    if (!state.noticeToasted && d.unread) {
      const first = d.notices.find((n) => n.unread);
      state.noticeToasted = true;
      toast(first.title, first.kind === 'late' || first.kind === 'money');
    }
    state.noticeToasted = true;
  } catch { /* the bell is a convenience */ }
}

function closeNotices() {
  const panel = $('#noticePanel');
  if (panel.hidden) return;
  panel.hidden = true;
  $('#bellBtn').setAttribute('aria-expanded', 'false');
  state.notices = (state.notices || []).map((n) => ({ ...n, unread: false }));
}

function toggleNotices() {
  const panel = $('#noticePanel');
  if (!panel.hidden) { closeNotices(); return; }
  renderNotices();
  panel.hidden = false;
  $('#bellBtn').setAttribute('aria-expanded', 'true');
  setBellCount(0);
  api('notifications/read', {}).catch(() => {});
}

function openNotice(index) {
  const n = state.notices[index];
  closeNotices();
  if (!n) return;
  if (n.kind === 'rate') openRate(n.rental_id, n.item);
  else if (n.kind === 'money') location.hash = '#/balance';
  else if (n.kind === 'desk') openItem(n.item_id);
  else location.hash = '#/my';
}

// ---------- add or edit an item ----------

async function openItemForm(existing) {
  let categories = [];
  try { categories = (await api('items')).categories; } catch (e) { toast(e.message, true); return; }
  if ($('#drawer').open) $('#drawer').close();
  const box = $('#itemDialog');
  box.innerHTML = `<form class="dialog-body" id="itemForm" novalidate>
    <div class="dialog-head"><h2 id="itemTitle">${existing ? 'Edit item' : 'Add item'}</h2><button type="button" class="btn ghost icon" data-act="item-close" aria-label="Close">${ICONS.close}</button></div>
    <div class="field"><label for="itemName">Name</label><input class="input" id="itemName" maxlength="80" value="${esc(existing?.name ?? '')}"></div>
    <div class="field"><label for="itemCategory">Category</label><input class="input" id="itemCategory" maxlength="80" list="categoryList" value="${esc(existing?.category ?? '')}">
      <datalist id="categoryList">${categories.map((c) => `<option value="${esc(c.category)}">`).join('')}</datalist></div>
    <div class="field"><label for="itemPrice">Price per day, so'm</label><input class="input" id="itemPrice" inputmode="numeric" value="${esc(existing?.price ?? '')}"></div>
    <p class="form-error" id="itemError" role="alert" hidden></p>
    <div class="dialog-foot"><button type="button" class="btn" data-act="item-close">Cancel</button><button class="btn primary" type="submit">${existing ? 'Save' : 'Add item'}</button></div>
  </form>`;
  box.dataset.id = existing?.id ?? '';
  box.showModal();
  $('#itemName').focus();
}

async function submitItem(event) {
  event.preventDefault();
  const box = $('#itemDialog');
  const form = { name: $('#itemName').value, category: $('#itemCategory').value, price: $('#itemPrice').value.trim().replace(/[\s,]/g, '') };
  try {
    const result = await api(box.dataset.id ? `items/${box.dataset.id}/update` : 'items', form);
    box.close();
    toast(result.message);
    refresh();
  } catch (e) {
    const error = $('#itemError');
    error.textContent = e.message;
    error.hidden = false;
  }
}

// ---------- actions ----------

async function doReturn(id, name) {
  const ok = await confirmBox(`Return ${name}?`, 'It goes back to the catalogue and the rental is closed. Today counts as a used day.', 'Return it');
  if (!ok) return;
  try {
    const result = await api(`items/${id}/return`, {});
    if ($('#drawer').open) $('#drawer').close();
    let text = result.message;
    if (result.total != null) {
      text = `Returned. It cost ${somText(result.total)}.`;
      if (result.refund) text += ` ${somText(result.refund)} went back to the balance.`;
      if (result.extra) text += ` ${somText(result.extra)} was taken for late days.`;
    }
    toast(text);
    refresh();
    if (result.mine && result.rental_id > 0) openRate(result.rental_id, name);
  } catch (e) { toast(e.message, true); }
}

async function doRetire(id, name) {
  const ok = await confirmBox(`Remove ${name}?`, 'It leaves the catalogue. Its past rentals stay in History and Reports.', 'Remove', true);
  if (!ok) return;
  try {
    const result = await api(`items/${id}/retire`, {});
    if ($('#drawer').open) $('#drawer').close();
    toast(result.message);
    refresh();
  } catch (e) { toast(e.message, true); }
}

const ACTIONS = {
  retry: () => route(),
  'menu-open': () => $('#sidebar').classList.add('open'),
  'menu-close': () => $('#sidebar').classList.remove('open'),
  logout: async () => { await api('auth/logout', {}).catch(() => {}); state.user = null; location.hash = ''; showAuth(); },
  item: (el) => openItem(el.dataset.id),
  rent: (el) => openRent(el.dataset.id),
  'rent-any': () => openRent(null),
  return: (el) => doReturn(el.dataset.id, el.dataset.name),
  retire: (el) => doRetire(el.dataset.id, el.dataset.name),
  'add-item': () => openItemForm(null),
  'edit-item': (el) => openItemForm({ id: el.dataset.id, name: el.dataset.name, category: el.dataset.category, price: el.dataset.price }),
  'drawer-close': () => $('#drawer').close(),
  'rent-close': () => $('#rentDialog').close(),
  'item-close': () => $('#itemDialog').close(),
  'pick-days': (el) => { $('#rentDays').value = el.dataset.id; updateQuote(); },
  'pick-amount': (el) => { $('#topupAmount').value = el.dataset.id; },
  bell: () => toggleNotices(),
  notice: (el) => openNotice(Number(el.dataset.id)),
  rate: (el) => openRate(el.dataset.id, el.dataset.name),
  'rate-close': () => $('#rateDialog').close(),
  'demo-run': (el) => runDemoScenario(el),
  'demo-clear': () => clearDemoScenarios(),
  'go-topup': (el) => { state.topupPrefill = el.dataset.id; $('#rentDialog').close(); location.hash = '#/balance'; },
  'cat-tab': (el) => { state.catalogue.status = el.dataset.id; refreshCatalogue(navToken).catch(showViewError); },
  'cat-clear': () => { Object.assign(state.catalogue, { status: 'all', category: '', q: '' }); $('#globalSearch').value = ''; route(); },
  weeks: (el) => { state.reportWeeks = Number(el.dataset.id); route(); },
};

document.addEventListener('click', (event) => {
  const el = event.target.closest('[data-act]');
  if (el && ACTIONS[el.dataset.act]) ACTIONS[el.dataset.act](el);
  if (!event.target.closest('.bell-wrap')) closeNotices();
  if (event.target.matches('dialog')) event.target.close();   // a click on the backdrop
});

document.addEventListener('submit', (event) => {
  if (event.target.id === 'rentForm') submitRent(event);
  if (event.target.id === 'itemForm') submitItem(event);
  if (event.target.id === 'topupForm') submitTopUp(event);
  if (event.target.id === 'rateForm') submitRate(event);
});

let searchTimer;
function setItemSearch(text) {
  state.catalogue.q = text;
  clearTimeout(searchTimer);
  searchTimer = setTimeout(() => {
    if (!location.hash.startsWith('#/catalogue')) location.hash = '#/catalogue';
    else refreshCatalogue(navToken).catch(showViewError);
  }, 140);
}

document.addEventListener('input', (event) => {
  const id = event.target.id;
  if (id === 'rentDays') updateQuote();
  else if (id === 'topupAmount') $('#topupError').hidden = true;
  else if (id === 'globalSearch') setItemSearch(event.target.value);
  else if (id === 'catSearch') setItemSearch(event.target.value);
  else if (id === 'histSearch') {
    state.historyQuery = event.target.value;
    clearTimeout(searchTimer);
    searchTimer = setTimeout(() => refreshHistory(navToken).catch(showViewError), 140);
  }
});

document.addEventListener('change', async (event) => {
  const el = event.target;
  if (el.name === 'stars') paintStars();
  else if (el.id === 'rentItem' || el.id === 'rentPerson') updateQuote();
  else if (el.id === 'catCategory') { state.catalogue.category = el.value; refreshCatalogue(navToken).catch(showViewError); }
  else if (el.id === 'catSort') { state.catalogue.sort = el.value; refreshCatalogue(navToken).catch(showViewError); }
  else if (el.dataset.change === 'extend' && el.value) {
    try {
      const result = await api(`rentals/${el.dataset.id}/extend`, { days: el.value });
      toast(result.message);
      refresh();
    } catch (e) { toast(e.message, true); el.value = ''; }
  }
});

document.addEventListener('keydown', (event) => {
  if (event.key === 'Escape') closeNotices();
  const typing = /^(INPUT|SELECT|TEXTAREA)$/.test(document.activeElement?.tagName || '');
  if (event.key === '/' && !typing && !document.querySelector('dialog[open]') && !$('#shell').hidden) {
    event.preventDefault();
    $('#globalSearch').focus();
  }
});

// ---------- navigation ----------

const NAV = [
  { id: 'desk', label: 'Desk', view: viewDesk },
  { id: 'catalogue', label: 'Catalogue', view: viewCatalogue },
  { id: 'my', label: 'My things', view: viewMy },
  { id: 'balance', label: 'Balance', view: viewBalance },
  { id: 'history', label: 'History', view: viewHistory },
  { id: 'reports', label: 'Reports', view: viewReports, manager: true },
  { id: 'demo', label: 'Demo', view: viewDemo, manager: true },
];

function buildNav(current) {
  $('#nav').innerHTML = NAV.filter((n) => !n.manager || isManager())
    .map((n) => `<a class="nav-item" href="#/${n.id}" ${n.id === current ? 'aria-current="page"' : ''}>${ICONS[n.id]}<span>${n.label}</span>${n.id === 'my' ? '<span class="nav-count" id="myCount"></span>' : ''}</a>`).join('');
}

async function updateMyCount() {
  try {
    const d = await api('my-things');
    showBalance(d.balance);
    const el = $('#myCount');
    if (!el) return;
    el.textContent = d.out.length || '';
    el.classList.toggle('late', d.out.some((r) => r.days_left < 0));
  } catch { /* the count is a convenience */ }
}

async function route() {
  if (!state.user) return;
  const id = location.hash.replace('#/', '') || 'desk';
  const target = NAV.find((n) => n.id === id && (!n.manager || isManager()));
  if (!target) { location.hash = '#/desk'; return; }
  $('#sidebar').classList.remove('open');
  buildNav(id);
  updateMyCount();
  updateNotices();
  $('#topTitle').textContent = target.label;
  document.title = `${target.label} · Rental`;
  const token = ++navToken;
  if (!view.dataset.screen || view.dataset.screen !== id) {
    view.dataset.screen = id;
    view.innerHTML = '<div class="skeleton"></div>';
  }
  try {
    await target.view(token);
  } catch (e) {
    if (e.status !== 401 && token === navToken) showViewError(e);
  }
}
const refresh = route;

window.addEventListener('hashchange', route);

// ---------- sign in and create account ----------

let registering = false;

function setAuthMode(register) {
  registering = register;
  $('#tabLogin').setAttribute('aria-selected', String(!register));
  $('#tabRegister').setAttribute('aria-selected', String(register));
  $('#authTitle').textContent = register ? 'Create your account' : 'Sign in';
  $('#authSubmit').textContent = register ? 'Create account' : 'Sign in';
  $('#authSub').textContent = register
    ? 'Your student ID and a password are all it takes.'
    : 'Use your CAU student ID to pick up where you left off.';
  $('#nameField').hidden = !register;
  $('#passwordHint').hidden = !register;
  $('#firstHint').hidden = !(register && !state.hasAccounts);
  $('#authPassword').autocomplete = register ? 'new-password' : 'current-password';
  $('#authError').hidden = true;
}

function showAuth() {
  for (const d of document.querySelectorAll('dialog[open]')) d.close();
  document.title = 'Sign in · Rental';
  $('#shell').hidden = true;
  $('#auth').hidden = false;
  $('#authForm').reset();
  setPasswordShown(false);
  setAuthMode(!state.hasAccounts);
  view.dataset.screen = '';
  view.innerHTML = '';
  state.noticeToasted = false;
  closeNotices();
  (registering ? $('#authName') : $('#authId')).focus();
}

function showApp() {
  $('#auth').hidden = true;
  $('#shell').hidden = false;
  const u = state.user;
  const initials = u.name.split(/\s+/).map((w) => w[0]).slice(0, 2).join('').toUpperCase();
  const avatar = $('#userAvatar');
  avatar.textContent = initials;
  $('#userName').textContent = u.name;
  $('#userRole').textContent = isManager() ? 'Desk manager' : `Student ${u.student_id}`;
  $('#todayStamp').textContent = dayDate(new Date());
  showBalance(u.balance);
  route();
}

function setPasswordShown(shown) {
  const toggle = $('#passwordToggle');
  $('#authPassword').type = shown ? 'text' : 'password';
  toggle.innerHTML = shown ? ICONS.eyeOff : ICONS.eye;
  toggle.setAttribute('aria-pressed', String(shown));
  toggle.setAttribute('aria-label', shown ? 'Hide password' : 'Show password');
}
$('#passwordToggle').addEventListener('click', () => setPasswordShown($('#authPassword').type === 'password'));

$('#tabLogin').addEventListener('click', () => setAuthMode(false));
$('#tabRegister').addEventListener('click', () => setAuthMode(true));

$('#authForm').addEventListener('submit', async (event) => {
  event.preventDefault();
  const submit = $('#authSubmit');
  const error = $('#authError');
  error.hidden = true;
  submit.disabled = true;
  const form = { student_id: $('#authId').value.trim(), password: $('#authPassword').value };
  if (registering) form.name = $('#authName').value;
  try {
    const result = await api(registering ? 'auth/register' : 'auth/login', form);
    state.user = result.user;
    state.hasAccounts = true;
    showApp();
  } catch (e) {
    error.textContent = e.message;
    error.hidden = false;
  } finally {
    submit.disabled = false;
  }
});

// ---------- start ----------

for (const el of document.querySelectorAll('[data-mark]')) el.innerHTML = MARK;
for (const el of document.querySelectorAll('[data-icon]')) el.innerHTML = ICONS[el.dataset.icon];
$('#logoutBtn').innerHTML = ICONS.logout;
$('#menuBtn').innerHTML = ICONS.menu;
$('#bellIcon').innerHTML = ICONS.bell;
$('.close-menu').innerHTML = ICONS.close;

(async function start() {
  try {
    const me = await api('auth/me');
    state.user = me.user;
    state.hasAccounts = me.hasAccounts;
    if (state.user) showApp(); else showAuth();
  } catch (e) {
    document.body.innerHTML = `<p style="padding:24px">${esc(e.message)}</p>`;
  }
})();

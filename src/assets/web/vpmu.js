// Stern SPIKE 2 games with VPMU (docs/steam-frame/Stern SPIKE 2 Tables.md in the application's source):
// - ROM sets: the game's SD card image is uploaded to SDCARD_FOLDER, then the application makes the set with the VPMU app, moves it to the ROM
//   folder and deletes the image (romset-build, see RomSetBuilder.h);
// - tables: the library as vpmu-patcher sees it (vpmu-tables, scanned by the application), and the conversion of the tables chosen here
//   (vpmu-convert, see TableConverter.h).

const SDCARD_FOLDER = 'pinmame/sdcard-images';
const UPLOAD_CHUNK_SIZE = 1024 * 512;
const POLL_INTERVAL_MS = 1000;

const State = {
  romsetPoll: null,
  romsetUpload: null, // { name, size, offset } while an image uploads
  tablesPoll: null,
  selected: new Set(), // uuids of the tables to convert
  autoScanned: new Set(), // uuids of the tables the page scanned by itself (each once)
  lastData: null
};

const $ = (id) => document.getElementById(id);

function element(tag, className, text) {
  const node = document.createElement(tag);
  if (className)
    node.className = className;
  if (text !== undefined)
    node.textContent = text;
  return node;
}

function showStatus(id, message, type) {
  const node = $(id);
  node.textContent = message;
  node.className = `status-message ${type || ''}`;
}

///////////////////////////////////////////////////////////////////////////////
// Server

// Servers that require pairing answer 401 until the code displayed by the application has been entered
async function ensurePaired() {
  for (;;) {
    const response = await fetch('/info');
    if (response.status !== 401)
      return response.ok ? response.json() : {};
    const code = window.prompt('Enter the pairing code displayed by Visual Pinball');
    if (code === null) {
      document.body.textContent = 'Pairing is required to manage this device. Reload the page to try again.';
      return null;
    }
    await fetch(`/pair?code=${encodeURIComponent(code.trim())}`, { method: 'POST' });
  }
}

// The JSON reply, or an Error with the message of the server
async function request(url, options = {}) {
  const response = await fetch(url, { cache: 'no-store', ...options });
  const text = await response.text();
  let data = null;
  try {
    data = text ? JSON.parse(text) : null;
  } catch (e) {
    data = null;
  }
  if (!response.ok)
    throw new Error(data?.error || text || `Error ${response.status}`);
  return data;
}

// Uploads a file in chunks to the folder of the tables (the Files page's way)
async function uploadBlob(folder, file, onProgress) {
  let offset = 0;
  for (;;) {
    onProgress(offset);
    const chunk = file.slice(offset, offset + UPLOAD_CHUNK_SIZE);
    const response = await fetch(`/upload?offset=${offset}&q=${encodeURIComponent(folder)}&file=${encodeURIComponent(file.name)}&length=${file.size}`, {
      method: 'POST',
      body: chunk
    });
    if (!response.ok) {
      const message = await response.text().catch(() => '');
      throw new Error(response.status === 507 ? (message || 'Not enough free space on the device') : `upload failed (${response.status}) ${message}`);
    }
    const written = parseInt(await response.text(), 10);
    if (chunk.size === 0 || (Number.isFinite(written) && written >= file.size))
      return;
    offset += chunk.size;
  }
}

///////////////////////////////////////////////////////////////////////////////
// ROM sets

function formatSize(bytes) {
  return bytes >= 1024 ** 3 ? `${(bytes / 1024 ** 3).toFixed(1)} GB` : `${Math.round(bytes / 1024 ** 2)} MB`;
}

function renderRomSet(data) {
  const state = $('romset-state');
  const log = $('romset-log');
  const running = data.state === 'running';
  if (State.romsetUpload) {
    const { name, size, offset } = State.romsetUpload;
    state.textContent = `Uploading ${name}: ${Math.floor((offset * 100) / Math.max(size, 1))} % (${formatSize(offset)} of ${formatSize(size)})`;
    state.className = 'romset-state';
  } else if (running) {
    state.textContent = `Making the ROM set from ${data.image}...`;
    state.className = 'romset-state';
  } else if (data.state === 'done') {
    const sets = data.sets || [];
    state.textContent = `${sets.length > 1 ? 'ROM sets' : 'ROM set'} added to the ROM folder: ${sets.join(', ')}` + (data.message ? ` (${data.message})` : '');
    state.className = 'romset-state success';
  } else if (data.state === 'failed') {
    state.textContent = `No ROM set was made from ${data.image}: ${data.message} The image was deleted.`;
    state.className = 'romset-state error';
  } else {
    state.textContent = '';
  }
  if (!State.romsetUpload) {
    const lines = data.log || [];
    log.textContent = lines.join('\n');
    log.hidden = lines.length === 0;
    log.scrollTop = log.scrollHeight;
  }
  $('romset-cancel').hidden = !running;
  $('romset-choose').disabled = running || State.romsetUpload !== null;
}

async function refreshRomSet() {
  try {
    const data = await request('romset-build');
    const wasRunning = State.romsetPoll !== null;
    renderRomSet(data);
    if (data.state === 'running' && !State.romsetPoll)
      State.romsetPoll = setInterval(refreshRomSet, POLL_INTERVAL_MS);
    else if (data.state !== 'running' && State.romsetPoll) {
      clearInterval(State.romsetPoll);
      State.romsetPoll = null;
    }
    if (wasRunning && data.state !== 'running')
      refreshTables(); // A new set: the tables that need it
    return data;
  } catch (error) {
    showStatus('romset-status', `Failed to read the ROM set build: ${error.message}`, 'error');
    return null;
  }
}

function chooseSdImage() {
  const input = document.createElement('input');
  input.type = 'file';
  input.addEventListener('change', () => {
    if (input.files.length > 0)
      uploadSdImage(input.files[0]);
  });
  input.click();
}

async function uploadSdImage(file) {
  showStatus('romset-status', '');
  const current = await refreshRomSet();
  if (current && current.state === 'running') {
    showStatus('romset-status', 'A ROM set is being made: wait for it to end.', 'error');
    return;
  }
  State.romsetUpload = { name: file.name, size: file.size, offset: 0 };
  let uploaded = false;
  try {
    await fetch(`/folder?q=${encodeURIComponent(SDCARD_FOLDER)}`, { method: 'POST' }).catch(() => {});
    renderRomSet({});
    await uploadBlob(SDCARD_FOLDER, file, (offset) => {
      State.romsetUpload.offset = offset;
      renderRomSet({});
    });
    uploaded = true;
    State.romsetUpload = null;
    const data = await request(`romset-build?file=${encodeURIComponent(file.name)}`, { method: 'POST' });
    renderRomSet(data);
    if (!State.romsetPoll)
      State.romsetPoll = setInterval(refreshRomSet, POLL_INTERVAL_MS);
  } catch (error) {
    State.romsetUpload = null;
    showStatus('romset-status', `No ROM set made: ${error.message}`, 'error');
    if (uploaded) // The build did not start: the image would stay
      fetch(`delete?q=${encodeURIComponent(`${SDCARD_FOLDER}/${file.name}`)}`, { method: 'DELETE' }).catch(() => {});
    refreshRomSet();
  }
}

function cancelRomSet() {
  request('romset-build?cancel=1', { method: 'POST' })
    .then(() => refreshRomSet())
    .catch((error) => showStatus('romset-status', `Failed to stop: ${error.message}`, 'error'));
}

///////////////////////////////////////////////////////////////////////////////
// Tables

const CONVERTIBLE = ['patch', 'remake', 'map'];

// What the conversion does, for each kind of table (see frame_patcher.py)
// The remakes VPMU runs in place of Williams and Bally games (vpmu-patcher's REMAKES), by the prefix of their set
const REMAKES = {
  afmr_: ['Chicago Gaming', 'Attack From Mars Remake'],
  ccr_: ['Chicago Gaming', 'Cactus Canyon Remake'],
  mmr_: ['Chicago Gaming', 'Medieval Madness Remake'],
  mbr_: ['Chicago Gaming', 'Monster Bash Remake'],
  fh2_: ['Pedretti Gaming', 'FunHouse 2.0']
};

function describe(table) {
  if (table.kind === 'remake') {
    const [maker, game] = Object.entries(REMAKES).find(([prefix]) => (table.set || '').startsWith(prefix))?.[1] || ['its maker', 'the remake'];
    return `This table plays the original Williams or Bally game with PinMAME, and keeps doing so. Its copy would play ${maker}'s ${game} instead `
      + `(set ${table.set}): another program, with its own rules, whose set is made from ${maker}'s software for that machine.`;
  }
  if (table.kind === 'map')
    return `A table without the game's ROM: VPMU runs the real game (${table.title || table.set}) with the map ${table.map}. Experimental: the table's own rules, music and DMD are off.`;
  if (table.system === 'cgc.vbs')
    return 'Made for Chicago Gaming\'s script (cgc.vbs): its script is updated to run the game on VPMU.';
  return 'Made for spike2.vbs: its script is updated to run the game on VPMU.';
}

function setLine(table) {
  if (!table.set)
    return null;
  const line = element('div', `vpmu-set ${table.setPresent ? 'present' : 'missing'}`);
  line.textContent = table.setPresent ? `ROM set ${table.set}: in the ROM folder`
    : `ROM set ${table.set}: not in the ROM folder${table.kind === 'map' ? ', needed to convert the table' : ', needed to play'} (make it above)`;
  return line;
}

function renderConvertible(listId, tables, busy, emptyText) {
  const list = $(listId);
  list.replaceChildren();
  if (tables.length === 0 && emptyText)
    list.appendChild(element('li', 'vpmu-empty', emptyText));
  for (const table of tables) {
    const item = element('li', 'vpmu-item');
    const label = element('label', 'vpmu-item-header');
    const box = element('input');
    box.type = 'checkbox';
    const blocked = table.kind === 'map' && !table.setPresent;
    box.disabled = busy || blocked;
    box.checked = State.selected.has(table.uuid) && !blocked;
    box.addEventListener('change', () => {
      if (box.checked)
        State.selected.add(table.uuid);
      else
        State.selected.delete(table.uuid);
      updateConvertButton();
    });
    label.appendChild(box);
    const title = element('span', 'vpmu-item-title');
    title.appendChild(element('strong', '', table.name));
    if (table.converted)
      title.appendChild(element('span', 'vpmu-badge', 'Converted'));
    label.appendChild(title);
    item.appendChild(label);
    const body = element('div', 'vpmu-item-body');
    body.appendChild(element('div', 'vpmu-path', table.path));
    body.appendChild(element('div', '', describe(table)));
    const set = setLine(table);
    if (set)
      body.appendChild(set);
    if (table.converted)
      body.appendChild(element('div', 'vpmu-note', `Copy in the library: ${table.converted}. Converting again replaces it.`));
    if ((table.changes || []).length > 0 || (table.warnings || []).length > 0) {
      const details = element('details', 'vpmu-details');
      details.appendChild(element('summary', '', 'What changes'));
      const changes = element('ul');
      for (const change of table.changes || [])
        changes.appendChild(element('li', '', change));
      for (const warning of table.warnings || [])
        changes.appendChild(element('li', 'vpmu-warning', warning));
      details.appendChild(changes);
      body.appendChild(details);
    }
    item.appendChild(body);
    list.appendChild(item);
  }
}

function renderReady(tables) {
  const list = $('ready-list');
  list.replaceChildren();
  if (tables.length === 0)
    list.appendChild(element('li', 'vpmu-empty', 'No table of the library runs on VPMU yet.'));
  for (const table of tables) {
    const item = element('li', 'vpmu-item');
    item.appendChild(element('strong', '', table.name));
    const set = setLine(table);
    if (set)
      item.appendChild(set);
    list.appendChild(item);
  }
}

function renderOthers(tables) {
  const list = $('other-list');
  list.replaceChildren();
  for (const table of tables) {
    const item = element('li');
    item.appendChild(element('strong', '', table.name));
    item.appendChild(element('div', 'vpmu-reason', table.kind === 'unknown' ? 'Not scanned yet.' : table.reason));
    list.appendChild(item);
  }
  $('other-summary').textContent = `Other tables (${tables.length}): VPMU does not run their game`;
  $('other-tables').hidden = tables.length === 0;
}

function renderJobs(data) {
  const jobs = data.jobs || [];
  const list = $('convert-jobs');
  list.replaceChildren();
  const labels = { pending: 'Waiting', running: 'Converting...', done: 'Converted', failed: 'Not converted', cancelled: 'Stopped' };
  for (const job of jobs) {
    const item = element('li', `vpmu-job ${job.state}`);
    item.appendChild(element('strong', '', job.name));
    item.appendChild(element('span', 'vpmu-job-state', job.state === 'done' ? `${labels.done}: ${job.output}` : labels[job.state]));
    if (job.message)
      item.appendChild(element('div', 'vpmu-reason', job.message));
    list.appendChild(item);
  }
  list.hidden = jobs.length === 0;
  const log = $('convert-log');
  const lines = data.log || [];
  log.textContent = lines.join('\n');
  log.hidden = lines.length === 0;
  log.scrollTop = log.scrollHeight;
}

function updateConvertButton() {
  const data = State.lastData;
  const busy = !data || data.scanning || data.converting || !data.available;
  const convertible = new Set((data?.tables || []).filter((t) => CONVERTIBLE.includes(t.kind) && !(t.kind === 'map' && !t.setPresent)).map((t) => t.uuid));
  const count = [...State.selected].filter((uuid) => convertible.has(uuid)).length;
  const button = $('convert-start');
  button.disabled = busy || count === 0;
  button.textContent = count > 1 ? `Convert ${count} tables` : 'Convert selected';
}

function renderTables(data) {
  State.lastData = data;
  const busy = data.scanning || data.converting;
  const tables = data.tables || [];
  // The SPIKE 2 and Chicago Gaming tables first; the Williams and Bally tables that could play a remake instead apart, folded
  const convertible = tables.filter((t) => CONVERTIBLE.includes(t.kind));
  const remakes = convertible.filter((t) => t.kind === 'remake');
  renderConvertible('convert-list', convertible.filter((t) => t.kind !== 'remake'), busy, 'No table of the library needs converting for VPMU.');
  renderConvertible('remake-list', remakes, busy);
  $('remake-summary').textContent = `Williams and Bally tables that can play a remake instead (${remakes.length})`;
  $('remake-tables').hidden = remakes.length === 0;
  $('convert-options').hidden = convertible.length === 0;
  renderReady(tables.filter((t) => t.kind === 'vpmu'));
  renderOthers(tables.filter((t) => !CONVERTIBLE.includes(t.kind) && t.kind !== 'vpmu'));
  renderJobs(data);

  const scanState = $('scan-state');
  if (!data.available)
    scanState.textContent = 'vpmu-patcher is not in this build.';
  else if (data.scanning)
    scanState.textContent = `Scanning the tables: ${data.scanDone} of ${data.scanTotal}...`;
  else if (data.message)
    scanState.textContent = data.message;
  else
    scanState.textContent = `${tables.length} tables in the library`;
  $('scan-start').disabled = busy || !data.available;
  $('convert-cancel').hidden = !busy;
  updateConvertButton();
}

async function refreshTables() {
  try {
    const data = await request('vpmu-tables');
    renderTables(data);
    const busy = data.scanning || data.converting;
    if (busy && !State.tablesPoll)
      State.tablesPoll = setInterval(refreshTables, POLL_INTERVAL_MS);
    else if (!busy && State.tablesPoll) {
      clearInterval(State.tablesPoll);
      State.tablesPoll = null;
    }
    // The tables not scanned yet (all of them when the page opens, the copies a conversion made) are scanned once
    const unscanned = (data.tables || []).filter((t) => t.kind === 'unknown' && !State.autoScanned.has(t.uuid));
    if (data.available && !busy && unscanned.length > 0) {
      unscanned.forEach((t) => State.autoScanned.add(t.uuid));
      scanTables();
    }
    return data;
  } catch (error) {
    showStatus('convert-status', `Failed to read the tables: ${error.message}`, 'error');
    return null;
  }
}

// Scans the tables not scanned yet (all of them after a restart of the application; a table is scanned again when its file changes)
async function scanTables() {
  showStatus('convert-status', '');
  try {
    renderTables(await request('vpmu-tables?scan=1', { method: 'POST' }));
  } catch (error) {
    showStatus('convert-status', error.message, 'error');
  }
  refreshTables();
}

async function convertTables() {
  showStatus('convert-status', '');
  const uuids = [...State.selected].filter((uuid) => (State.lastData?.tables || []).some((t) => t.uuid === uuid && CONVERTIBLE.includes(t.kind)));
  const replaced = (State.lastData?.tables || []).filter((t) => uuids.includes(t.uuid) && t.converted);
  if (replaced.length > 0 && !confirm(`The converted copies of ${replaced.map((t) => t.name).join(', ')} are replaced. Convert again?`))
    return;
  try {
    await request('vpmu-convert', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ uuids, modsol: $('option-modsol').checked, linkDmd: $('option-link-dmd').checked })
    });
    State.selected.clear();
  } catch (error) {
    showStatus('convert-status', error.message, 'error');
  }
  refreshTables();
}

function cancelTables() {
  request('vpmu-tables?cancel=1', { method: 'POST' })
    .then(() => refreshTables())
    .catch((error) => showStatus('convert-status', `Failed to stop: ${error.message}`, 'error'));
}

///////////////////////////////////////////////////////////////////////////////

async function startup() {
  const info = await ensurePaired();
  if (info === null)
    return;
  if (info.version)
    $('version-info').textContent = info.version;
  $('romset-choose').addEventListener('click', chooseSdImage);
  $('romset-cancel').addEventListener('click', cancelRomSet);
  $('scan-start').addEventListener('click', scanTables);
  $('convert-start').addEventListener('click', convertTables);
  $('convert-cancel').addEventListener('click', cancelTables);
  window.addEventListener('beforeunload', (event) => {
    if (State.romsetUpload)
      event.preventDefault(); // The upload stops with the page
  });
  if (info.tableLibrary === false) {
    showStatus('convert-status', 'The tables are converted by the Visual Pinball app on this device.', 'error');
    return;
  }
  refreshRomSet();
  refreshTables();
}

document.addEventListener('DOMContentLoaded', startup);

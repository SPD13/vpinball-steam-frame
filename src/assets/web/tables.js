// The tables of the library, as the table picker of the application shows them: favorites, display names, thumbnails and deletion

const TABS = [
  { id: 'all', label: 'All', empty: 'No table yet' }, // Not shown: an empty library has its own message, see render
  { id: 'recent', label: 'Recent', empty: 'No table was played yet' },
  { id: 'new', label: 'Newly added', empty: 'No table yet' },
  { id: 'played', label: 'Most played', empty: 'No table was played yet' },
  { id: 'favorites', label: 'Favorites', empty: 'No favorite yet: use the star of a table' },
  // The tables running on VPMU (Stern SPIKE 2, Chicago Gaming...), as the picker's VPMU tab: only shown when the library has one
  { id: 'vpmu', label: 'VPMU', empty: 'No table runs on VPMU: see the VPMU page', shown: () => State.tables.some(table => table.vpmu) }
];

function isTabShown(tab) {
  return !tab.shown || tab.shown();
}

const POLL_INTERVAL_MS = 3000; // Changes made in the application (favorites, new tables, played table) show up without reloading

// Uploaded thumbnails are resized to fit in this size (the table picker loads them at 512 pixels at most, this page shows them on high density
// screens), and saved as JPEG, or as PNG when they have transparent parts (wheel images). PNG files must stay under the size of a request
// of the web server (3 MB, MG_MAX_RECV_SIZE): larger ones are made smaller.
const THUMBNAIL_MAX_SIZE = 1024;
const THUMBNAIL_MIN_SIZE = 256;
const THUMBNAIL_MAX_BYTES = 2.5 * 1024 * 1024;
const THUMBNAIL_QUALITY = 0.9;

// Files that "Thumbnail from table directory" offers, the formats that browsers decode
const IMAGE_EXTENSIONS = ['png', 'jpg', 'jpeg', 'webp', 'gif', 'bmp', 'avif'];

const ICONS = {
  star: '<svg viewBox="0 0 24 24" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polygon points="12 2 15.09 8.26 22 9.27 17 14.14 18.18 21.02 12 17.77 5.82 21.02 7 14.14 2 9.27 8.91 8.26 12 2"></polygon></svg>',
  threeDots: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="1"></circle><circle cx="5" cy="12" r="1"></circle><circle cx="19" cy="12" r="1"></circle></svg>',
  image: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="3" width="18" height="18" rx="2" ry="2"></rect><circle cx="8.5" cy="8.5" r="1.5"></circle><polyline points="21 15 16 10 5 21"></polyline></svg>',
  rename: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M11 4H4a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h14a2 2 0 0 0 2-2v-7"></path><path d="M18.5 2.5a2.121 2.121 0 0 1 3 3L12 15l-4 1 1-4 9.5-9.5z"></path></svg>',
  scores: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M8 21h8"></path><path d="M12 17v4"></path><path d="M7 4h10v5a5 5 0 0 1-10 0V4z"></path><path d="M17 5h3v2a3 3 0 0 1-3 3"></path><path d="M7 5H4v2a3 3 0 0 0 3 3"></path></svg>',
  patch: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M14.7 6.3a1 1 0 0 0 0 1.4l1.6 1.6a1 1 0 0 0 1.4 0l3.77-3.77a6 6 0 0 1-7.94 7.94l-6.91 6.91a2.12 2.12 0 0 1-3-3l6.91-6.91a6 6 0 0 1 7.94-7.94l-3.76 3.76z"></path></svg>',
  folder: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M22 19a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h5l2 3h9a2 2 0 0 1 2 2z"></path></svg>',
  up: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polyline points="15 18 9 12 15 6"></polyline></svg>',
  delete: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polyline points="3 6 5 6 21 6"></polyline><path d="M19 6v14a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V6m3 0V4a2 2 0 0 1 2-2h4a2 2 0 0 1 2 2v2"></path><line x1="10" y1="11" x2="10" y2="17"></line><line x1="14" y1="11" x2="14" y2="17"></line></svg>'
};

const State = {
  tables: [],
  scanning: false,
  vr: true, // Played in VR: the tables without a VR room are tagged (not on desktops and cabinets)
  lastResponse: null, // To render again only when something changed
  tab: 'all',
  search: '',
  tiles: new Map(), // uuid -> tile elements, kept between renders so that images are not loaded again
  menu: null, // Open '...' menu: { element, uuid }
  editedUuid: null, // Table of the open dialog
  backglassFile: '', // File name of the backglass of the table whose menu was last opened
  folder: null // "Thumbnail from table directory" dialog: { root, current, selected, request } (folders relative to the tables folder)
};

const $ = (id) => document.getElementById(id);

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

async function fetchTables() {
  try {
    const response = await fetch('/tables', { cache: 'no-store' });
    if (!response.ok)
      return;
    const text = await response.text();
    if (text === State.lastResponse)
      return;
    State.lastResponse = text;
    const data = JSON.parse(text);
    State.tables = data.tables || [];
    State.scanning = !!data.scanning;
    State.vr = data.vr !== false;
    // A tab shown only with some tables: the list may gain or lose them
    if (!isTabShown(TABS.find(tab => tab.id === State.tab)))
      setTab('all');
    else
      renderTabs();
    render();
  } catch (error) {
    console.error('Error fetching tables:', error);
  }
}

async function post(url, body) {
  const response = await fetch(url, { method: 'POST', body });
  if (!response.ok)
    throw response;
  State.lastResponse = null; // Render the outcome even if it matches an older list
  await fetchTables();
}

function showStatus(message, type) {
  const status = $('tables-status');
  status.textContent = message;
  status.style.color = type === 'error' ? 'var(--danger-color)' : type === 'success' ? 'var(--success-color)' : 'var(--text-secondary)';
  clearTimeout(status.clearTimeout);
  status.clearTimeout = setTimeout(() => { status.textContent = ''; }, 4000);
}

///////////////////////////////////////////////////////////////////////////////
// List

// Same as the table picker: the characters of each word must be found in the name, in the same order, ignoring case
function matchesSearch(name, search) {
  const text = name.toLowerCase();
  return search.toLowerCase().split(' ').filter(word => word).every(word => {
    let pos = 0;
    for (const c of word) {
      pos = text.indexOf(c, pos);
      if (pos < 0)
        return false;
      pos++;
    }
    return true;
  });
}

function getVisibleTables() {
  let tables = State.tables.slice(); // Sorted by name by the server
  switch (State.tab) {
  case 'recent':
    tables = tables.filter(table => table.lastPlayedAt > 0).sort((a, b) => b.lastPlayedAt - a.lastPlayedAt);
    break;
  case 'new':
    tables.sort((a, b) => b.createdAt - a.createdAt);
    break;
  case 'played':
    tables = tables.filter(table => table.playCount > 0).sort((a, b) => b.playCount - a.playCount || b.lastPlayedAt - a.lastPlayedAt);
    break;
  case 'favorites':
    tables = tables.filter(table => table.favorite);
    break;
  case 'vpmu':
    tables = tables.filter(table => table.vpmu);
    break;
  }
  if (State.search)
    tables = tables.filter(table => matchesSearch(table.name, State.search));
  return tables;
}

function formatDate(secondsSinceEpoch) {
  return new Date(secondsSinceEpoch * 1000).toLocaleDateString(undefined, { day: 'numeric', month: 'short', year: 'numeric' });
}

function getStatsText(table) {
  const added = `Added on ${formatDate(table.createdAt)}`;
  if (!table.playCount || !table.lastPlayedAt)
    return `${added}\nNever played`;
  return `${added}\nLast played on ${formatDate(table.lastPlayedAt)}\nPlayed ${table.playCount === 1 ? 'once' : `${table.playCount} times`}`;
}

function getFileName(path) {
  return path.split('/').pop();
}

function getParentFolder(path) {
  return path.split('/').slice(0, -1).join('/');
}

function joinPath(folder, name) {
  return folder ? `${folder}/${name}` : name;
}

function formatBytes(bytes) {
  if (bytes < 1024)
    return `${bytes} B`;
  const units = ['KB', 'MB', 'GB'];
  let value = bytes / 1024, unit = 0;
  while (value >= 1024 && unit < units.length - 1) {
    value /= 1024;
    unit++;
  }
  return `${value.toFixed(value < 10 ? 1 : 0)} ${units[unit]}`;
}

function getUnknownGameText(table) {
  return `PinMAME doesn't know the game '${table.unknownGame}': it needs an alias. Click to edit the aliases.`;
}

// The tables asking PinMAME for a game it does not know, whatever the tab or the search: they can not start until they get an alias
function renderUnknownGames() {
  const unknown = State.tables.filter(table => table.unknownGame);
  const warning = $('tables-unknown');
  warning.hidden = unknown.length === 0;
  if (unknown.length === 0)
    return;
  const names = unknown.map(table => `${table.name} ('${table.unknownGame}')`).join(', ');
  warning.replaceChildren(
    Object.assign(document.createElement('strong'), { textContent: unknown.length === 1 ? 'A table can not start: ' : `${unknown.length} tables can not start: ` }),
    `PinMAME doesn't know the game ${unknown.length === 1 ? 'it asks' : 'they ask'} for, ${unknown.length === 1 ? 'it needs' : 'they need'} an alias. ${names}. `,
    Object.assign(document.createElement('span'), { className: 'tables-unknown-link', textContent: 'Edit the aliases' }));
}

function renderTabs() {
  const container = $('tables-tabs');
  container.replaceChildren(...TABS.filter(isTabShown).map(tab => {
    const button = document.createElement('button');
    button.type = 'button';
    button.className = 'tables-tab' + (tab.id === State.tab ? ' current' : '');
    button.textContent = tab.label;
    button.setAttribute('role', 'tab');
    button.setAttribute('aria-selected', tab.id === State.tab);
    button.onclick = () => setTab(tab.id);
    return button;
  }));
}

function setTab(tab) {
  State.tab = tab;
  history.replaceState(null, '', tab === 'all' ? location.pathname : `#${tab}`);
  renderTabs();
  render();
}

function createTile(uuid) {
  const tile = document.createElement('li');
  tile.className = 'table-tile';
  tile.dataset.uuid = uuid;
  tile.innerHTML = `
    <div class="table-tile-image">
      <span class="table-tile-placeholder"></span>
      <img alt="" loading="lazy" decoding="async">
      <span class="table-tile-badge" hidden>Playing</span>
      <span class="table-tile-tags">
        <span class="table-tile-pup" hidden title="Its PinUP Player pack is installed">PuP</span>
        <span class="table-tile-vpmu" hidden title="Runs on VPMU: the game of a Stern SPIKE 2 or Chicago Gaming machine, from its ROM set">VPMU</span>
      </span>
      <a class="table-tile-unknown" href="vpx.html?aliases" hidden>&#9888; Unknown game</a>
      <span class="table-tile-novr" hidden title="No VR room or cabinet: this table was made for desktops and cabinets, it plays in a default pinball cabinet, in the room of the lobby">No VR room</span>
      <a class="table-tile-fix" href="vpx.html?fixes" hidden></a>
      <button type="button" class="table-tile-star">${ICONS.star}</button>
    </div>
    <div class="table-tile-footer">
      <div class="table-tile-text">
        <div class="table-tile-name"></div>
        <div class="table-tile-file"></div>
      </div>
      <button type="button" class="table-tile-menu" title="More actions" aria-label="More actions">${ICONS.threeDots}</button>
    </div>`;
  const refs = {
    tile,
    image: tile.querySelector('img'),
    placeholder: tile.querySelector('.table-tile-placeholder'),
    badge: tile.querySelector('.table-tile-badge'),
    pup: tile.querySelector('.table-tile-pup'),
    vpmu: tile.querySelector('.table-tile-vpmu'),
    unknown: tile.querySelector('.table-tile-unknown'),
    noVr: tile.querySelector('.table-tile-novr'),
    fix: tile.querySelector('.table-tile-fix'),
    star: tile.querySelector('.table-tile-star'),
    name: tile.querySelector('.table-tile-name'),
    file: tile.querySelector('.table-tile-file'),
    menu: tile.querySelector('.table-tile-menu'),
    imageUrl: null
  };
  // Not hidden with display:none while loading, as browsers do not load lazy images which are not displayed
  refs.image.onload = () => { refs.image.classList.add('loaded'); refs.placeholder.hidden = true; };
  refs.image.onerror = () => { refs.image.classList.remove('loaded'); refs.placeholder.hidden = false; };
  refs.star.onclick = (e) => { e.stopPropagation(); toggleFavorite(uuid); };
  refs.menu.onclick = (e) => { e.stopPropagation(); openMenu(uuid, refs.menu); };
  return refs;
}

function updateTile(refs, table) {
  refs.name.textContent = table.name;
  refs.name.title = table.name;
  refs.file.textContent = getFileName(table.path);
  refs.file.title = table.path;
  refs.tile.title = getStatsText(table);
  refs.placeholder.textContent = (table.name.trim()[0] || '#').toUpperCase();
  refs.badge.hidden = !table.playing;
  refs.pup.hidden = !table.hasPupPack;
  refs.vpmu.hidden = !table.vpmu;
  refs.unknown.hidden = !table.unknownGame;
  refs.unknown.title = table.unknownGame ? getUnknownGameText(table) : '';
  refs.noVr.hidden = !State.vr || table.madeForVR !== false;
  // A fix available for the table, or applied to it (see the Table and ROM fixes of the Files page)
  refs.fix.hidden = !!table.unknownGame || (!table.fixesAvailable && !table.fixesApplied);
  refs.fix.classList.toggle('available', table.fixesAvailable > 0);
  refs.fix.textContent = table.fixesAvailable > 0 ? 'Fix available' : 'Patched';
  refs.fix.title = table.fixesAvailable > 0 ? 'A fix is available for this table: use "Patch table" in its menu. Click for the details.'
    : 'This table was patched to work on the Steam Frame. Click for the details.';
  refs.tile.classList.toggle('playing', table.playing);

  refs.star.classList.toggle('on', table.favorite);
  refs.star.setAttribute('aria-pressed', table.favorite);
  refs.star.title = table.favorite ? 'Remove from favorites' : 'Add to favorites';
  refs.star.setAttribute('aria-label', refs.star.title);

  // The modification date changes with the image, which gives a new URL: browsers may keep the images in cache
  const imageUrl = table.hasImage ? `table-image?uuid=${encodeURIComponent(table.uuid)}&v=${table.modifiedAt}` : null;
  if (imageUrl !== refs.imageUrl) {
    refs.imageUrl = imageUrl;
    if (imageUrl)
      refs.image.src = imageUrl;
    else {
      refs.image.removeAttribute('src');
      refs.image.classList.remove('loaded');
      refs.placeholder.hidden = false;
    }
  }
}

function render() {
  const tables = getVisibleTables();
  const total = State.tables.length;

  $('tables-count').textContent = State.scanning ? 'Scanning tables folder...'
    : tables.length !== total ? `${tables.length} of ${total} tables`
    : `${total} table${total === 1 ? '' : 's'}`;
  renderUnknownGames();

  const empty = $('tables-empty');
  empty.hidden = tables.length > 0 || State.scanning;
  if (total === 0) {
    // Whatever the tab or the search, the way to add tables: the file manager
    const link = document.createElement('a');
    link.href = 'vpx.html';
    link.textContent = 'here';
    empty.replaceChildren('Upload tables and ROMs ', link);
  }
  else
    empty.textContent = State.search ? 'No table matches the search' : TABS.find(tab => tab.id === State.tab).empty;

  // Tiles are reused, and moved rather than created again, so that their images are not reloaded
  const known = new Set(State.tables.map(table => table.uuid));
  for (const uuid of [...State.tiles.keys()])
    if (!known.has(uuid))
      State.tiles.delete(uuid);
  const tiles = tables.map(table => {
    let refs = State.tiles.get(table.uuid);
    if (!refs) {
      refs = createTile(table.uuid);
      State.tiles.set(table.uuid, refs);
    }
    updateTile(refs, table);
    return refs.tile;
  });
  $('tables-grid').replaceChildren(...tiles);

  if (State.menu && !tables.some(table => table.uuid === State.menu.uuid))
    closeMenu();
}

function findTable(uuid) {
  return State.tables.find(table => table.uuid === uuid);
}

///////////////////////////////////////////////////////////////////////////////
// Actions

async function toggleFavorite(uuid) {
  const table = findTable(uuid);
  if (!table)
    return;
  // Shown at once, the list from the server confirms it
  table.favorite = !table.favorite;
  render();
  try {
    await post(`table-favorite?uuid=${encodeURIComponent(uuid)}&favorite=${table.favorite ? 1 : 0}`);
  } catch (error) {
    table.favorite = !table.favorite;
    render();
    showStatus('Failed to change the favorites', 'error');
  }
}

// Apply the fixes matching the table, or apply them again (see TableFixes::Patch)
async function patchTable(uuid) {
  const table = findTable(uuid);
  try {
    const response = await fetch(`table-fixes?uuid=${encodeURIComponent(uuid)}`, { method: 'POST' });
    if (!response.ok)
      throw new Error(`HTTP ${response.status}`);
    const result = await response.json();
    showStatus(`${table ? table.name + ': ' : ''}${result.messages.join('. ')}`, result.patched ? 'success' : 'error');
    State.lastResponse = null;
    await fetchTables();
  } catch (error) {
    showStatus(`Failed to patch the table: ${error.message}`, 'error');
  }
}

function openMenu(uuid, anchor) {
  const wasOpen = State.menu && State.menu.uuid === uuid;
  closeMenu();
  if (wasOpen)
    return;
  const table = findTable(uuid);
  if (!table)
    return;

  const menu = document.createElement('div');
  menu.className = 'context-menu table-menu';
  const items = [
    { icon: ICONS.scores, text: 'Show scores', action: () => { location.href = `scores.html?uuid=${encodeURIComponent(uuid)}`; } },
    { icon: ICONS.rename, text: 'Display name', action: () => openNameDialog(uuid) },
    { icon: ICONS.image, text: 'Upload thumbnail', action: () => pickThumbnail(uuid) },
    { icon: ICONS.folder, text: 'Thumbnail from table directory', action: () => openFolderDialog(uuid) },
    ...(table.fixesAvailable || table.fixesApplied
      ? [{ icon: ICONS.patch, text: table.fixesAvailable ? 'Patch table' : 'Re-patch table', action: () => patchTable(uuid) }] : []),
    { icon: ICONS.delete, text: 'Delete backglass', id: 'menu-backglass', disabled: true, hint: 'The table has no backglass', action: () => openBackglassDialog(uuid) },
    { icon: ICONS.delete, text: 'Delete', danger: true, disabled: table.playing, hint: 'The table is being played', action: () => openDeleteDialog(uuid) }
  ];
  for (const item of items) {
    const element = document.createElement('button');
    element.type = 'button';
    element.className = 'context-menu-item' + (item.danger ? ' danger' : '');
    element.disabled = !!item.disabled;
    if (item.id)
      element.id = item.id;
    if (item.disabled)
      element.title = item.hint;
    element.innerHTML = `<span class="context-menu-icon">${item.icon}</span><span class="context-menu-text"></span>`;
    element.querySelector('.context-menu-text').textContent = item.text;
    element.onclick = (e) => {
      e.stopPropagation();
      closeMenu();
      item.action();
    };
    menu.appendChild(element);
  }
  document.body.appendChild(menu);
  State.menu = { element: menu, uuid };
  checkBackglass(uuid, $('menu-backglass'));
  anchor.classList.add('open');

  // Under the button, right aligned, kept in the window
  const anchorRect = anchor.getBoundingClientRect();
  const menuRect = menu.getBoundingClientRect();
  const left = Math.max(8, Math.min(anchorRect.right - menuRect.width, window.innerWidth - menuRect.width - 8));
  const top = anchorRect.bottom + 4 + menuRect.height > window.innerHeight ? anchorRect.top - 4 - menuRect.height : anchorRect.bottom + 4;
  menu.style.left = `${left}px`;
  menu.style.top = `${Math.max(8, top)}px`;
  menu.querySelector('button:not(:disabled)')?.focus({ preventScroll: true });
}

function closeMenu() {
  if (!State.menu)
    return;
  State.menu.element.remove();
  State.tiles.get(State.menu.uuid)?.menu.classList.remove('open');
  State.menu = null;
}

function openNameDialog(uuid) {
  const table = findTable(uuid);
  if (!table)
    return;
  State.editedUuid = uuid;
  const input = $('name-input');
  input.value = table.name;
  input.placeholder = table.defaultName;
  $('name-default').textContent = table.defaultName;
  $('name-dialog').showModal();
  input.select();
}

async function saveName(name) {
  const uuid = State.editedUuid;
  $('name-dialog').close();
  const table = findTable(uuid);
  if (!table || name === table.name)
    return;
  try {
    await post(`table-name?uuid=${encodeURIComponent(uuid)}&name=${encodeURIComponent(name)}`);
    showStatus(name ? `Display name set to “${name}”` : `Display name reset to “${table.defaultName}”`, 'success');
  } catch (error) {
    showStatus(error.status === 404 ? 'This table no longer exists' : 'Failed to change the display name', 'error');
    await fetchTables();
  }
}

function pickThumbnail(uuid) {
  State.editedUuid = uuid;
  const input = $('thumbnail-input');
  input.value = ''; // The same file may be chosen again
  input.click();
}

// The image on a canvas, scaled down to fit in maxSize (never up). Halved in steps first: a single large reduction skips pixels and looks
// grainy in some browsers.
function scaleImage(image, maxSize) {
  const scale = Math.min(1, maxSize / Math.max(image.naturalWidth, image.naturalHeight));
  const width = Math.max(1, Math.round(image.naturalWidth * scale));
  const height = Math.max(1, Math.round(image.naturalHeight * scale));

  let source = image;
  let sourceWidth = image.naturalWidth;
  let sourceHeight = image.naturalHeight;
  while (sourceWidth / 2 >= width && sourceHeight / 2 >= height) {
    const step = document.createElement('canvas');
    step.width = Math.round(sourceWidth / 2);
    step.height = Math.round(sourceHeight / 2);
    step.getContext('2d').drawImage(source, 0, 0, step.width, step.height);
    source = step;
    sourceWidth = step.width;
    sourceHeight = step.height;
  }

  const canvas = document.createElement('canvas');
  canvas.width = width;
  canvas.height = height;
  const context = canvas.getContext('2d');
  context.imageSmoothingQuality = 'high';
  context.drawImage(source, 0, 0, width, height);
  return canvas;
}

function hasTransparency(canvas) {
  const pixels = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height).data;
  for (let i = 3; i < pixels.length; i += 4)
    if (pixels[i] < 255)
      return true;
  return false;
}

// A decoded image resized for the table picker, as a JPEG blob, or a PNG one when it has transparent parts
async function encodeThumbnail(image) {
  for (let maxSize = THUMBNAIL_MAX_SIZE; ; maxSize /= 2) {
    const canvas = scaleImage(image, maxSize);
    const transparent = hasTransparency(canvas);
    const blob = await new Promise(resolve => canvas.toBlob(resolve, transparent ? 'image/png' : 'image/jpeg', THUMBNAIL_QUALITY));
    if (!blob)
      throw new Error('Image encoding failed');
    if (blob.size <= THUMBNAIL_MAX_BYTES || maxSize <= THUMBNAIL_MIN_SIZE)
      return blob;
  }
}

async function resizeThumbnail(file) {
  const url = URL.createObjectURL(file);
  try {
    const image = new Image();
    image.src = url;
    await image.decode(); // The orientation of photos (EXIF) is applied
    return await encodeThumbnail(image);
  } finally {
    URL.revokeObjectURL(url);
  }
}

// Replaces the image of the table, the server copies it next to the table (see WebServer::TableImage)
async function saveThumbnail(table, blob) {
  showStatus(`Uploading the thumbnail of ${table.name}...`, 'info');
  try {
    await post(`table-image?uuid=${encodeURIComponent(table.uuid)}`, blob);
    showStatus(`Thumbnail of ${table.name} replaced`, 'success');
  } catch (error) {
    showStatus(error.status === 404 ? 'This table no longer exists' : `Failed to replace the thumbnail of ${table.name}`, 'error');
    await fetchTables();
  }
}

async function uploadThumbnail(file) {
  const table = findTable(State.editedUuid);
  if (!table || !file)
    return;
  let blob;
  try {
    blob = await resizeThumbnail(file);
  } catch (error) {
    console.error('Error reading the thumbnail:', error);
    showStatus(`${file.name} is not an image that the browser can read`, 'error');
    return;
  }
  await saveThumbnail(table, blob);
}

// "Thumbnail from table directory": the images of the folder of the table, often in its package (wheel, backglass, flyer), and of its
// subfolders, listed by the file manager routes. The chosen one is resized like an uploaded one: the file itself is left as it is.
function openFolderDialog(uuid) {
  const table = findTable(uuid);
  if (!table)
    return;
  State.editedUuid = uuid;
  const root = getParentFolder(table.path);
  State.folder = { root, current: root, selected: null, request: 0 };
  $('folder-title').textContent = `Thumbnail of “${table.name}”`;
  showFolderPreview(null);
  $('folder-dialog').showModal();
  loadFolder(root);
}

function closeFolderDialog() {
  $('folder-dialog').close();
  State.folder = null;
  showFolderPreview(null); // Stops the loading of a large image
}

async function loadFolder(folder) {
  const state = State.folder;
  const request = ++state.request;
  state.current = folder;
  const relative = folder.substring(state.root.length).replace(/^\//, '');
  $('folder-path').textContent = relative ? `Table directory / ${relative.split('/').join(' / ')}` : 'Table directory';
  const list = $('folder-list');
  list.replaceChildren();
  $('folder-empty').hidden = false;
  $('folder-empty').textContent = 'Loading...';
  let files;
  try {
    const response = await fetch(`files?q=${encodeURIComponent(folder)}`, { cache: 'no-store' });
    if (!response.ok)
      throw new Error(`HTTP ${response.status}`);
    files = await response.json();
  } catch (error) {
    if (request === state.request)
      $('folder-empty').textContent = 'The directory could not be read';
    return;
  }
  if (State.folder !== state || request !== state.request)
    return;

  const byName = (a, b) => a.name.localeCompare(b.name, undefined, { numeric: true, sensitivity: 'base' });
  const folders = files.filter(file => file.isDir).sort(byName);
  const images = files.filter(file => !file.isDir && IMAGE_EXTENSIONS.includes((file.ext || '').toLowerCase())).sort(byName);
  const items = [];
  // Never above the folder of the table
  if (folder !== state.root)
    items.push(createFolderItem(ICONS.up, 'Back', '', () => loadFolder(getParentFolder(folder))));
  for (const entry of folders)
    items.push(createFolderItem(ICONS.folder, entry.name, '', () => loadFolder(joinPath(folder, entry.name))));
  for (const entry of images) {
    const path = joinPath(folder, entry.name);
    const item = createFolderItem(ICONS.image, entry.name, formatBytes(entry.size), () => selectFolderImage(path, entry.size));
    item.dataset.path = path;
    item.classList.toggle('selected', path === state.selected?.path);
    items.push(item);
  }
  list.replaceChildren(...items);
  $('folder-empty').hidden = images.length > 0;
  $('folder-empty').textContent = folders.length > 0 ? 'No image here: open a folder' : 'No image in this directory';
}

function createFolderItem(icon, name, detail, action) {
  const item = document.createElement('li');
  item.innerHTML = `<button type="button" class="folder-item"><span class="folder-item-icon">${icon}</span><span class="folder-item-name"></span><span class="folder-item-detail"></span></button>`;
  item.querySelector('.folder-item-name').textContent = name;
  item.querySelector('.folder-item-name').title = name;
  item.querySelector('.folder-item-detail').textContent = detail;
  item.querySelector('button').onclick = action;
  return item;
}

function selectFolderImage(path, size) {
  const state = State.folder;
  state.selected = { path, size };
  for (const item of $('folder-list').children)
    item.classList.toggle('selected', item.dataset.path === path);
  showFolderPreview(state.selected);
}

// The image chosen in the list, at full size: saving encodes it from this element, without loading it again
function showFolderPreview(selected) {
  const image = $('folder-image');
  const info = $('folder-info');
  $('folder-save').disabled = true;
  image.onload = image.onerror = null;
  image.classList.remove('loaded');
  if (!selected) {
    image.removeAttribute('src');
    info.textContent = 'Click an image to see it here';
    return;
  }
  info.textContent = `Loading ${getFileName(selected.path)}...`;
  image.onload = () => {
    image.classList.add('loaded');
    info.textContent = `${getFileName(selected.path)}: ${image.naturalWidth} × ${image.naturalHeight}, ${formatBytes(selected.size)}`;
    $('folder-save').disabled = false;
  };
  image.onerror = () => { info.textContent = `${getFileName(selected.path)} is not an image that the browser can read`; };
  image.src = `download?q=${encodeURIComponent(selected.path)}`;
}

async function saveFolderImage() {
  const table = findTable(State.editedUuid);
  const selected = State.folder?.selected;
  const image = $('folder-image');
  if (!table || !selected || !image.classList.contains('loaded'))
    return;
  let blob;
  try {
    await image.decode();
    blob = await encodeThumbnail(image);
  } catch (error) {
    console.error('Error reading the thumbnail:', error);
    showStatus(`${getFileName(selected.path)} is not an image that the browser can read`, 'error');
    return;
  }
  closeFolderDialog();
  await saveThumbnail(table, blob);
}

// The backglass is looked for when the menu opens, not in the list of the tables, which is asked for every few seconds
async function checkBackglass(uuid, element) {
  try {
    const response = await fetch(`table-backglass?uuid=${encodeURIComponent(uuid)}`);
    const table = findTable(uuid);
    if (!response.ok || !table)
      return;
    const file = (await response.json()).file;
    if (!file || !element.isConnected) // No backglass, or the menu was closed meanwhile
      return;
    State.backglassFile = file;
    element.disabled = table.playing;
    element.title = table.playing ? 'The table is being played' : file;
  } catch (error) {
    console.error('Error looking for the backglass:', error);
  }
}

function openBackglassDialog(uuid) {
  const table = findTable(uuid);
  if (!table)
    return;
  State.editedUuid = uuid;
  $('backglass-title').textContent = `Delete the backglass of “${table.name}”?`;
  $('backglass-path').textContent = State.backglassFile;
  $('backglass-dialog').showModal();
}

async function deleteBackglass() {
  const uuid = State.editedUuid;
  $('backglass-dialog').close();
  const table = findTable(uuid);
  if (!table)
    return;
  try {
    await post(`table-backglass?uuid=${encodeURIComponent(uuid)}&delete=1`);
    showStatus(`The backglass of ${table.name} was deleted`, 'success');
  } catch (error) {
    const message = error.status === 409 ? 'can not be deleted while the table is being played' : error.status === 404 ? 'no longer exists' : 'could not be deleted';
    showStatus(`The backglass of ${table.name} ${message}`, 'error');
  }
}

function openDeleteDialog(uuid) {
  const table = findTable(uuid);
  if (!table)
    return;
  State.editedUuid = uuid;
  $('delete-title').textContent = `Delete “${table.name}”?`;
  $('delete-path').textContent = table.path;
  $('delete-dialog').showModal();
}

async function deleteTable() {
  const uuid = State.editedUuid;
  $('delete-dialog').close();
  const table = findTable(uuid);
  if (!table)
    return;
  showStatus(`Deleting ${table.name}...`, 'info');
  try {
    await post(`table-delete?uuid=${encodeURIComponent(uuid)}`);
    showStatus(`${table.name} was deleted`, 'success');
  } catch (error) {
    const message = error.status === 409 ? 'is being played, exit it first' : error.status === 404 ? 'no longer exists' : 'could not be deleted';
    showStatus(`${table.name} ${message}`, 'error');
    await fetchTables();
  }
}

///////////////////////////////////////////////////////////////////////////////

function setupDialogs() {
  $('name-form').onsubmit = (e) => {
    e.preventDefault();
    saveName($('name-input').value.trim());
  };
  $('name-reset').onclick = () => saveName('');
  $('name-cancel').onclick = () => $('name-dialog').close();

  $('delete-form').onsubmit = (e) => {
    e.preventDefault();
    deleteTable();
  };
  $('backglass-form').onsubmit = (e) => {
    e.preventDefault();
    deleteBackglass();
  };
  $('backglass-cancel').onclick = () => $('backglass-dialog').close();

  $('delete-cancel').onclick = () => $('delete-dialog').close();

  $('thumbnail-input').onchange = (e) => uploadThumbnail(e.target.files[0]);

  $('folder-form').onsubmit = (e) => {
    e.preventDefault();
    saveFolderImage();
  };
  $('folder-cancel').onclick = closeFolderDialog;

  // Only their buttons close the dialogs: not a click outside of the fields (the padding of the dialog is the dialog itself, like
  // its backdrop), nor the Escape key
  for (const dialog of document.querySelectorAll('.tables-dialog'))
    dialog.addEventListener('cancel', (e) => e.preventDefault());
}

async function startup() {
  const info = await ensurePaired();
  if (info === null)
    return;
  if (info.version)
    $('version-info').textContent = info.version;
  if (info.tableLibrary !== true) {
    // The mobile launchers manage their table list themselves, and applications built before this page do not report it
    $('tables-empty').hidden = false;
    $('tables-empty').textContent = info.tableLibrary === false ? 'Tables are managed by the Visual Pinball app on this device.'
      : 'This version of Visual Pinball does not support the tables page: update it, or manage the tables from the Files page.';
    return;
  }

  const tab = location.hash.substring(1);
  State.tab = TABS.some(t => t.id === tab) ? tab : 'all';
  renderTabs();
  setupDialogs();

  $('tables-search').addEventListener('input', (e) => {
    State.search = e.target.value.trim();
    render();
  });
  document.addEventListener('click', (e) => {
    if (State.menu && !State.menu.element.contains(e.target))
      closeMenu();
  });
  document.addEventListener('keydown', (e) => {
    if (e.key === 'Escape')
      closeMenu();
  });
  window.addEventListener('resize', closeMenu);
  $('tables-grid').parentElement.addEventListener('scroll', closeMenu, { passive: true });

  await fetchTables();
  setInterval(() => {
    if (document.visibilityState === 'visible')
      fetchTables();
  }, POLL_INTERVAL_MS);
  document.addEventListener('visibilitychange', () => {
    if (document.visibilityState === 'visible')
      fetchTables();
  });
}

document.addEventListener('DOMContentLoaded', startup);

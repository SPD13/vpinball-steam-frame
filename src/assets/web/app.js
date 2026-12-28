const SVG_ICONS = {
  folder: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M22 19a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h5l2 3h9a2 2 0 0 1 2 2z"></path></svg>',
  file: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8z"></path><polyline points="14 2 14 8 20 8"></polyline></svg>',
  code: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polyline points="16 18 22 12 16 6"></polyline><polyline points="8 6 2 12 8 18"></polyline></svg>',
  settings: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="3"></circle><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 0 1 0 2.83 2 2 0 0 1-2.83 0l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-2 2 2 2 0 0 1-2-2v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 0 1-2.83 0 2 2 0 0 1 0-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1-2-2 2 2 0 0 1 2-2h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 0 1 0-2.83 2 2 0 0 1 2.83 0l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 2-2 2 2 0 0 1 2 2v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 0 1 2.83 0 2 2 0 0 1 0 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 2 2 2 2 0 0 1-2 2h-.09a1.65 1.65 0 0 0-1.51 1z"></path></svg>',
  web: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="10"></circle><line x1="2" y1="12" x2="22" y2="12"></line><path d="M12 2a15.3 15.3 0 0 1 4 10 15.3 15.3 0 0 1-4 10 15.3 15.3 0 0 1-4-10 15.3 15.3 0 0 1 4-10z"></path></svg>',
  zip: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M21 8v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2h14a2 2 0 0 1 2 2z"></path><line x1="16" y1="13" x2="8" y2="13"></line><line x1="16" y1="17" x2="8" y2="17"></line><polyline points="10 9 9 9 8 9"></polyline></svg>',
  video: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polygon points="23 7 16 12 23 17 23 7"></polygon><rect x="1" y="5" width="15" height="14" rx="2" ry="2"></rect></svg>',
  audio: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M9 18V5l12-2v13"></path><circle cx="6" cy="18" r="3"></circle><circle cx="18" cy="16" r="3"></circle></svg>',
  font: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polyline points="4 7 4 4 20 4 20 7"></polyline><line x1="9" y1="20" x2="15" y2="20"></line><line x1="12" y1="4" x2="12" y2="20"></line></svg>',
  edit: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M11 4H4a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h14a2 2 0 0 0 2-2v-7"></path><path d="M18.5 2.5a2.121 2.121 0 0 1 3 3L12 15l-4 1 1-4 9.5-9.5z"></path></svg>',
  delete: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polyline points="3 6 5 6 21 6"></polyline><path d="M19 6v14a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V6m3 0V4a2 2 0 0 1 2-2h4a2 2 0 0 1 2 2v2"></path><line x1="10" y1="11" x2="10" y2="17"></line><line x1="14" y1="11" x2="14" y2="17"></line></svg>',
  extract: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M14 3v4a1 1 0 0 0 1 1h4"></path><path d="M17 21h-10a2 2 0 0 1 -2 -2v-14a2 2 0 0 1 2 -2h7l5 5v11a2 2 0 0 1 -2 2z"></path><path d="M12 10v6"></path><path d="M9.5 12.5l2.5 -2.5l2.5 2.5"></path><path d="M9.5 16.5l2.5 2.5l2.5 -2.5"></path></svg>',
  sortAsc: '<svg xmlns="http://www.w3.org/2000/svg" width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polyline points="18 15 12 9 6 15"></polyline></svg>',
  sortDesc: '<svg xmlns="http://www.w3.org/2000/svg" width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polyline points="6 9 12 15 18 9"></polyline></svg>',
  threeDots: '<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="1"></circle><circle cx="12" cy="5" r="1"></circle><circle cx="12" cy="19" r="1"></circle></svg>',
  rename: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8z"></path><path d="M14 2v6h6"></path><path d="M10 13h4"></path><path d="M10 17h4"></path></svg>',
  download: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4"></path><polyline points="7 10 12 15 17 10"></polyline><line x1="12" y1="15" x2="12" y2="3"></line></svg>',
  logStream: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><line x1="3" y1="6" x2="21" y2="6"></line><line x1="3" y1="12" x2="21" y2="12"></line><line x1="3" y1="18" x2="21" y2="18"></line></svg>'
};

const UPLOAD_CHUNK_SIZE = 1024 * 512;
const MAX_LOG_ENTRIES = 1000;
const VPX_INTERNAL_MIME = "application/x-vpx-source";

const VIEWERS = {
  text: { container: "editor", breadcrumb: "editor-breadcrumb" },
  image: { container: "image-viewer", breadcrumb: "image-breadcrumb", media: "image-display" },
  video: { container: "video-viewer", breadcrumb: "video-breadcrumb", media: "video-display" },
  audio: { container: "audio-viewer", breadcrumb: "audio-breadcrumb", media: "audio-display" }
};

const FileTypeHelper = {
  EDITABLE_EXTENSIONS: new Set(['vbs', 'ini', 'txt', 'xml', 'json', 'fnt', 'nix', 'pup']),
  READ_ONLY_EXTENSIONS: new Set(['log', 'html']),
  IMAGE_EXTENSIONS: new Set(['jpg', 'jpeg', 'png', 'gif', 'bmp', 'webp', 'svg']),
  VIDEO_EXTENSIONS: new Set(['mp4', 'webm']),
  AUDIO_EXTENSIONS: new Set(['mp3', 'wav', 'ogg', 'm4a']),
  EXTRACTABLE_EXTENSIONS: new Set(['zip', 'vpxz']),

  isImage: (ext) => FileTypeHelper.IMAGE_EXTENSIONS.has(ext),
  isVideo: (ext) => FileTypeHelper.VIDEO_EXTENSIONS.has(ext),
  isAudio: (ext) => FileTypeHelper.AUDIO_EXTENSIONS.has(ext),
  isViewable: (ext) => FileTypeHelper.EDITABLE_EXTENSIONS.has(ext) || FileTypeHelper.READ_ONLY_EXTENSIONS.has(ext),
  isEditable: (ext) => FileTypeHelper.EDITABLE_EXTENSIONS.has(ext),
  isExtractable: (ext) => FileTypeHelper.EXTRACTABLE_EXTENSIONS.has(ext),
  isReadOnly: (ext) => FileTypeHelper.READ_ONLY_EXTENSIONS.has(ext),

  viewerKind: (ext) => {
    if (FileTypeHelper.isViewable(ext)) return "text";
    if (FileTypeHelper.isImage(ext)) return "image";
    if (FileTypeHelper.isVideo(ext)) return "video";
    if (FileTypeHelper.isAudio(ext)) return "audio";
    return null;
  },

  getIcon: (ext, isDir) => {
    if (isDir) return SVG_ICONS.folder;

    const iconMap = {
      txt: SVG_ICONS.file, log: SVG_ICONS.file, ini: SVG_ICONS.settings,
      json: SVG_ICONS.code, xml: SVG_ICONS.code, vbs: SVG_ICONS.code,
      html: SVG_ICONS.web, zip: SVG_ICONS.zip, vpxz: SVG_ICONS.zip, rar: SVG_ICONS.zip, '7z': SVG_ICONS.zip, fnt: SVG_ICONS.font,
      nix: SVG_ICONS.settings, pup: SVG_ICONS.settings,
      mp4: SVG_ICONS.video, webm: SVG_ICONS.video,
      mp3: SVG_ICONS.audio, wav: SVG_ICONS.audio, ogg: SVG_ICONS.audio, m4a: SVG_ICONS.audio
    };
    return iconMap[ext] || SVG_ICONS.file;
  }
};

let _directory = "";
let _data = [];
let _sortColumn = "name";
const _sortOrders = { name: "asc", size: "asc", date: "desc" };
let _listToken = 0;
let _routeToken = 0;
let _viewToken = 0;
let _historyIndex = 0;
let _ignoreNextPop = false;
let _searchTimer = null;

let _statusData = null;
let _infoData = null;
let _statusWs = null;

let _editorView = null;
let _currentFilePath = null;
let _isViewingFile = false;
let _viewerPushed = false;
let _isReadOnly = true;
let _originalContent = null;
let _hasChanges = false;
let _isSaving = false;

let _logEventSource = null;
let _logEntries = [];
let _logFilterTimer = null;

let _currentContextMenu = null;
let _activeDragSource = null;

// Upload progress, fixed at the bottom of the window: the status line is at the top of the page and scrolls away with a long file list
const UploadBanner = {
  hideTimeout: null,
  // percent: 0..100, or null while the size of the work is not known yet (reading, analyzing)
  update(text, percent) {
    const banner = byId('upload-banner');
    if (!banner) return;
    clearTimeout(this.hideTimeout);
    banner.hidden = false;
    banner.classList.remove('success', 'error');
    byId('upload-banner-text').textContent = text;
    const fill = byId('upload-banner-fill');
    fill.classList.toggle('indeterminate', percent === null);
    fill.style.width = percent === null ? '100%' : `${Math.max(0, Math.min(100, percent))}%`;
  },
  finish(text, success) {
    const banner = byId('upload-banner');
    if (!banner) return;
    this.update(text, 100);
    banner.classList.add(success ? 'success' : 'error');
    this.hideTimeout = setTimeout(() => { banner.hidden = true; }, success ? 3000 : 8000);
  }
};

const UploadQueue = {
  jobs: [],
  active: false,
  totalFiles: 0,
  completedFiles: 0,
  totalBytes: 0,
  completedBytes: 0,
  currentBytes: 0,
  failures: 0,

  enqueue(jobs) {
    for (const job of jobs) {
      this.jobs.push(job);
      this.totalFiles++;
      this.totalBytes += job.file.size;
    }
    if (!this.active) {
      this.run();
    }
  },

  percent() {
    if (this.totalBytes === 0) return 100;
    return Math.min(100, Math.floor(((this.completedBytes + this.currentBytes) / this.totalBytes) * 100));
  },

  report(name) {
    const count = this.totalFiles > 1 ? ` (${this.completedFiles + 1}/${this.totalFiles})` : "";
    showStatusMessage("main-status", `Uploading ${name}... ${this.percent()}%${count}`, "info", true);
    UploadBanner.update(`Uploading ${name}... ${this.percent()}%${count}`, this.percent());
  },

  async run() {
    this.active = true;
    while (this.jobs.length > 0) {
      const job = this.jobs.shift();
      this.currentBytes = 0;
      try {
        await uploadBlob(job.path, job.file, (offset) => {
          this.currentBytes = offset;
          this.report(job.file.name);
        });
      } catch (error) {
        console.error("Upload failed:", job.path, error);
        this.failures++;
      }
      this.completedBytes += job.file.size;
      this.completedFiles++;
    }
    this.finish();
  },

  finish() {
    const files = this.totalFiles;
    const failures = this.failures;
    this.active = false;
    this.totalFiles = 0;
    this.completedFiles = 0;
    this.totalBytes = 0;
    this.completedBytes = 0;
    this.currentBytes = 0;
    this.failures = 0;

    if (failures > 0) {
      showStatusMessage("main-status", `✗ ${failures} of ${files} file${files === 1 ? "" : "s"} failed to upload`, "error", true);
      UploadBanner.finish(`${failures} of ${files} file${files === 1 ? "" : "s"} failed to upload`, false);
    } else {
      showStatusMessage("main-status", `✓ Uploaded ${files} file${files === 1 ? "" : "s"}`, "success");
      UploadBanner.finish(`${files} file${files === 1 ? "" : "s"} uploaded`, true);
    }
    refreshFiles();
    updateTablePatches();
    updateBackglasses();
  }
};

function byId(id) {
  return document.getElementById(id);
}

function joinPath(directory, name) {
  return directory ? `${directory}/${name}` : name;
}

function splitPath(filePath) {
  const index = filePath.lastIndexOf('/');
  return index === -1
    ? { directory: "", filename: filePath }
    : { directory: filePath.substring(0, index), filename: filePath.substring(index + 1) };
}

function baseName(filePath) {
  return splitPath(filePath).filename;
}

function extensionOf(fileName) {
  const index = fileName.lastIndexOf('.');
  return index === -1 ? "" : fileName.substring(index + 1).toLowerCase();
}

function downloadUrl(filePath) {
  return `download?q=${encodeURIComponent(filePath)}`;
}

function hashFor(directory, fileName = null) {
  if (fileName === null) return directory ? `#${encodeURIComponent(directory)}` : '#';
  return `#${directory ? encodeURIComponent(directory) + '/' : ''}${encodeURIComponent(fileName)}`;
}

function currentHashPath() {
  const hash = window.location.hash ? window.location.hash.substring(1) : '';
  try {
    return decodeURIComponent(hash);
  } catch (error) {
    return hash;
  }
}

function showStatusMessage(elementId, message, type, persistent = false) {
  const statusElement = byId(elementId);
  statusElement.textContent = message;

  if (type === "error") {
    statusElement.style.color = "var(--danger-color)";
  } else if (type === "success") {
    statusElement.style.color = "var(--success-color)";
  } else {
    statusElement.style.color = "var(--text-secondary)";
  }

  if (statusElement.clearTimeout) {
    clearTimeout(statusElement.clearTimeout);
    statusElement.clearTimeout = null;
  }

  if (!persistent) {
    statusElement.clearTimeout = setTimeout(() => {
      statusElement.textContent = "";
      statusElement.clearTimeout = null;
    }, 3000);
  }
}

function fetchInfo() {
  return fetch('/info')
    .then(response => response.json())
    .then(data => {
      _infoData = data;
      // RAR and 7z archives are only supported by some builds
      if (Array.isArray(data.extractableExtensions))
        FileTypeHelper.EXTRACTABLE_EXTENSIONS = new Set(data.extractableExtensions);
      // The tables page manages the table library of the desktop application: hidden for the mobile launchers, which have their own
      const pageNav = byId('page-nav');
      if (pageNav)
        pageNav.hidden = data.tableLibrary === false;
      updateStatusDisplay();
    });
}

function connectStatusWebSocket() {
  const wsProtocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:';
  const ws = new WebSocket(`${wsProtocol}//${window.location.host}/status`);
  _statusWs = ws;

  ws.onmessage = (event) => {
    let newStatusData;
    try {
      newStatusData = JSON.parse(event.data);
    } catch (error) {
      console.error('Error parsing status WebSocket message:', error);
      return;
    }

    const filesChanged = _statusData && newStatusData.lastUpdate && _statusData.lastUpdate !== newStatusData.lastUpdate;
    _statusData = newStatusData;
    updateStatusDisplay();

    if (filesChanged && !UploadQueue.active) {
      refreshFiles();
    }
  };

  ws.onclose = () => {
    if (_statusWs !== ws) return;
    _statusData = null;
    byId('current-table').textContent = 'Connection failed';
    byId('header-actions').style.display = 'none';
    setTimeout(connectStatusWebSocket, 5000);
  };
}

function updateStatusDisplay() {
  if (_infoData) {
    byId('version-info').textContent = _infoData.version;
  }

  if (!_statusData) return;

  const currentTable = byId('current-table');
  currentTable.textContent = '';

  if (_statusData.running && _statusData.currentTable) {
    const { directory, filename } = splitPath(_statusData.currentTable);
    const folder = baseName(directory);
    if (folder) {
      const folderSpan = document.createElement('span');
      folderSpan.style.wordBreak = 'break-all';
      folderSpan.textContent = folder;
      const fileSpan = document.createElement('span');
      fileSpan.style.whiteSpace = 'nowrap';
      fileSpan.textContent = filename;
      currentTable.append(folderSpan, '/', fileSpan);
    } else {
      currentTable.textContent = filename;
    }
  } else {
    currentTable.textContent = 'No table running';
  }

  byId('header-actions').style.display = _statusData.running ? '' : 'none';
}

function sendCommand(cmd) {
  if (cmd === 'shutdown' && !confirm('Are you sure you want to exit the current table?')) return;

  fetch(`command?cmd=${encodeURIComponent(cmd)}`, { method: "POST" })
    .then((response) => {
      if (response.ok) {
        showStatusMessage("main-status", cmd === 'shutdown' ? "Exit table command sent" : `${cmd.toUpperCase()} command sent`, "info");
      } else {
        showStatusMessage("main-status", "Command failed", "error");
      }
    })
    .catch((error) => {
      console.error("Error:", error);
      showStatusMessage("main-status", "Command failed", "error");
    });
}

// ROMs that tables could not find when they were played, recorded by the application. They are only shown in the PinMAME ROM folders
// ('pinmame/roms', shared or along a table), where they must be uploaded, and the application removes them from the list when a file with
// their name is uploaded.
function isRomsFolder(directory) {
  const parts = (directory || '').toLowerCase().split('/').filter(part => part);
  return parts.length >= 2 && parts[parts.length - 2] === 'pinmame' && parts[parts.length - 1] === 'roms';
}

function renderMissingRoms(missingRoms) {
  const list = byId('missing-roms-list');
  list.innerHTML = '';
  // Grouped by table, so that the user knows which table each ROM is for
  const tables = new Map();
  for (const missing of missingRoms) {
    const table = missing.table || 'Unknown table';
    if (!tables.has(table))
      tables.set(table, []);
    tables.get(table).push(missing);
  }
  for (const [table, roms] of [...tables].sort((a, b) => a[0].localeCompare(b[0]))) {
    const group = document.createElement('li');
    group.className = 'missing-roms-table';
    const title = document.createElement('div');
    title.className = 'missing-roms-table-name';
    title.textContent = table;
    group.appendChild(title);
    const romList = document.createElement('ul');
    for (const missing of roms) {
      const item = document.createElement('li');
      const name = document.createElement('span');
      name.className = 'missing-rom-name';
      name.textContent = missing.rom;
      item.appendChild(name);
      let details = '';
      if (missing.files && missing.files.length)
        details += ` (missing: ${missing.files.join(', ')})`;
      if (missing.folder)
        details += `: upload to ${missing.folder}`;
      item.appendChild(document.createTextNode(details));
      romList.appendChild(item);
    }
    group.appendChild(romList);
    list.appendChild(group);
  }
  byId('missing-roms').hidden = missingRoms.length === 0 || !isRomsFolder(_directory);
}

// The shared ROM folder, in the tables folder: a tab of its own next to the tables folder, as it gets lost in a long list of tables
const ROMS_FOLDER = 'pinmame/roms';

// The shared folder of the PinUP Player packs, where pack archives are uploaded (the application extracts them, see TableLibrary::MovePupPacks)
const PUP_FOLDER = 'pinupsystem/pupvideos';

function isPupFolder(directory) {
  const path = (directory || '').toLowerCase();
  return path === PUP_FOLDER;
}

function updateFolderSwitch(directory) {
  const tables = byId('folder-switch-tables');
  const roms = byId('folder-switch-roms');
  const pup = byId('folder-switch-pup');
  if (!tables || !roms) // A page cached from before the switch existed
    return;
  const path = (directory || '').toLowerCase();
  const inRoms = path === ROMS_FOLDER || path.startsWith(ROMS_FOLDER + '/');
  const inPup = path === PUP_FOLDER || path.startsWith(PUP_FOLDER + '/');
  tables.classList.toggle('current', !inRoms && !inPup);
  roms.classList.toggle('current', inRoms);
  tables.setAttribute('aria-selected', String(!inRoms && !inPup));
  roms.setAttribute('aria-selected', String(inRoms));
  if (pup) {
    pup.classList.toggle('current', inPup);
    pup.setAttribute('aria-selected', String(inPup));
  }
}

// The tables whose script uses PinUP Player and whose pack is not installed, from the table list of the library
function updateMissingPups(directory) {
  const help = byId('pup-help');
  if (help)
    help.hidden = !isPupFolder(directory);
  const alpha = byId('pup-alpha');
  if (alpha)
    alpha.hidden = !isPupFolder(directory);
  const panel = byId('missing-pups');
  if (!panel)
    return;
  if (!isPupFolder(directory)) {
    panel.hidden = true;
    return;
  }
  fetch('tables')
    .then((response) => response.json())
    .then((data) => {
      const missing = (data.tables || []).filter((table) => table.usesPup && !table.hasPupPack && table.pupPack);
      const list = byId('missing-pups-list');
      list.replaceChildren(...missing.sort((a, b) => a.name.localeCompare(b.name)).map((table) => {
        const item = document.createElement('li');
        const name = document.createElement('span');
        name.className = 'missing-rom-name';
        name.textContent = table.pupPack;
        item.appendChild(name);
        item.appendChild(document.createTextNode(`: ${table.name}`));
        return item;
      }));
      panel.hidden = missing.length === 0 || !isPupFolder(_directory);
    })
    .catch((error) => console.error('Error fetching the tables:', error));
}

// The options of a PinUP Player pack (the layout .bat files at its root), shown inside the folder of a pack
function renderPupOptions(data) {
  const panel = byId('pup-options');
  if (!panel)
    return;
  if (!data.isPack || !data.options || data.options.length === 0) {
    panel.hidden = true;
    return;
  }
  const list = byId('pup-options-list');
  list.replaceChildren(...data.options.map((option) => {
    const button = document.createElement('button');
    button.type = 'button';
    button.className = 'btn ' + (option.name === data.applied ? 'btn-primary' : 'btn-secondary') + ' pup-option';
    button.textContent = option.name + (option.name === data.applied ? ' (applied)' : '') + (option.recommended ? ' \u2605 VR' : '');
    button.disabled = !option.supported;
    button.title = option.supported ? (option.recommended ? 'Recommended for the Steam Frame' : 'Apply this layout') : `Not available on this device: it ${option.reason}`;
    button.onclick = () => applyPupOption(option.name);
    return button;
  }));
  byId('pup-options-restore').hidden = !data.applied;
  panel.hidden = false;
  if (data.error)
    showStatusMessage("main-status", data.error, "error");
}

function updatePupOptions(directory) {
  const panel = byId('pup-options');
  if (!panel)
    return;
  if (!(directory || '').toLowerCase().includes('pupvideos/')) {
    panel.hidden = true;
    return;
  }
  fetch(`pup-options?q=${encodeURIComponent(directory)}`)
    .then((response) => response.json())
    .then(renderPupOptions)
    .catch((error) => console.error('Error fetching the pack options:', error));
}

function postPupOptions(query, done) {
  fetch(`pup-options?q=${encodeURIComponent(_directory)}&${query}`, { method: 'POST' })
    .then((response) => response.json())
    .then((data) => {
      renderPupOptions(data);
      if (!data.error)
        showStatusMessage("main-status", done, "success");
      refreshFiles();
    })
    .catch((error) => showStatusMessage("main-status", `Failed: ${error}`, "error"));
}

function applyPupOption(name) {
  postPupOptions(`option=${encodeURIComponent(name)}`, `Option '${name}' applied`);
}

function restorePupOptions() {
  if (!confirm('Put back the files of this pack as they were uploaded?'))
    return;
  postPupOptions('restore=1', 'Pack restored as uploaded');
}

// Table patches (.dif files, alone or in the zip they are downloaded in): the application applies them after their upload (see TablePatcher).
// Their progress is followed until none is being applied.
let _tablePatchesTimer = null;
const TABLE_PATCH_BUSY = new Set(['queued', 'checking', 'writing']);

function tablePatchText(patch) {
  switch (patch.state) {
    case 'queued': return 'Waiting for its turn...';
    case 'checking': return `Looking for the original table... ${patch.progress}%`;
    case 'writing': return `Applying to ${patch.original}... ${patch.progress}%`;
    case 'done': return `✓ ${patch.message || 'New table'}: ${patch.output} (from ${patch.original})`;
    case 'waiting': {
      let text = patch.message;
      if (!patch.original) {
        if (patch.closest)
          text += ` The closest name is ${patch.closest}, which is another version, or was modified.`;
        text += ' Upload the original, in the version given on the page of the patch: the patch is then applied by itself.';
      }
      return text;
    }
    default: return `✗ ${patch.message}`;
  }
}

function renderTablePatches(patches) {
  const list = byId('table-patches-list');
  list.replaceChildren();
  for (const patch of patches) {
    const item = document.createElement('li');
    item.className = `missing-roms-table table-patch ${patch.state}`;
    const details = document.createElement('div');
    const name = document.createElement('div');
    name.className = 'missing-roms-table-name';
    name.textContent = patch.name;
    const text = document.createElement('div');
    text.className = 'table-patch-text';
    text.textContent = tablePatchText(patch);
    details.append(name, text);
    item.appendChild(details);
    if (!TABLE_PATCH_BUSY.has(patch.state)) {
      const button = document.createElement('button');
      button.className = 'btn btn-secondary';
      button.textContent = patch.state === 'waiting' ? 'Delete' : 'Dismiss';
      button.onclick = () => removeTablePatch(patch);
      item.appendChild(button);
    }
    list.appendChild(item);
  }
  byId('table-patches').hidden = patches.length === 0;
}

function updateTablePatches() {
  if (!byId('table-patches')) // A page cached from before the panel existed
    return;
  clearTimeout(_tablePatchesTimer);
  fetch('table-patches')
    .then((response) => response.ok ? response.json() : { patches: [] })
    .then((data) => {
      const patches = data.patches || [];
      const busy = patches.some((patch) => TABLE_PATCH_BUSY.has(patch.state));
      renderTablePatches(patches);
      if (busy) {
        clearTimeout(_tablePatchesTimer);
        _tablePatchesTimer = setTimeout(updateTablePatches, 1000);
      }
      if (updateTablePatches.wasBusy && !busy && !UploadQueue.active)
        refreshFiles(); // The new table
      updateTablePatches.wasBusy = busy;
    })
    .catch((error) => console.error('Error fetching the table patches:', error));
}

function removeTablePatch(patch) {
  if (patch.state === 'waiting' && !confirm(`Delete the patch ${patch.name}?`))
    return;
  fetch(`table-patches?remove=${encodeURIComponent(patch.id)}`, { method: 'POST' })
    .then(() => updateTablePatches())
    .catch((error) => console.error('Error removing the table patch:', error));
}

// Backglasses uploaded to the root whose name fits several tables: the user chooses one (see TableLibrary::GetUnplacedBackglasses)
function renderBackglasses(backglasses) {
  const list = byId('backglasses-list');
  list.replaceChildren();
  for (const backglass of backglasses) {
    const item = document.createElement('li');
    item.className = 'missing-roms-table table-patch';
    const name = document.createElement('div');
    name.className = 'missing-roms-table-name';
    name.textContent = backglass.file;
    const choice = document.createElement('div');
    choice.className = 'table-patch-choice';
    const select = document.createElement('select');
    select.setAttribute('aria-label', `Table of ${backglass.file}`);
    if (backglass.tables.length > 1)
      select.add(new Option('Choose a table...', ''));
    for (const table of backglass.tables)
      select.add(new Option(table, table));
    const button = document.createElement('button');
    button.className = 'btn btn-secondary';
    button.textContent = 'Use';
    button.disabled = !select.value;
    select.onchange = () => { button.disabled = !select.value; };
    button.onclick = () => {
      button.disabled = true;
      placeBackglass(backglass.file, select.value);
    };
    const remove = document.createElement('button');
    remove.className = 'btn btn-secondary';
    remove.textContent = 'Delete';
    remove.setAttribute('aria-label', `Delete ${backglass.file}`);
    remove.onclick = () => deleteBackglass(backglass.file);
    choice.append(select, button, remove);
    item.append(name, choice);
    list.appendChild(item);
  }
  byId('backglasses').hidden = backglasses.length === 0;
}

function updateBackglasses() {
  if (!byId('backglasses')) // A page cached from before the panel existed
    return;
  fetch('backglasses')
    .then((response) => response.ok ? response.json() : { backglasses: [] })
    .then((data) => renderBackglasses(data.backglasses || []))
    .catch((error) => console.error('Error fetching the backglasses:', error));
}

function placeBackglass(file, table) {
  fetch(`backglasses?file=${encodeURIComponent(file)}&table=${encodeURIComponent(table)}`, { method: 'POST' })
    .then((response) => {
      if (!response.ok)
        alert(`${file} could not be moved along ${table}.`);
      return refreshFiles(); // Also updates the panel
    })
    .catch((error) => console.error('Error placing the backglass:', error));
}

function deleteBackglass(file) {
  if (!confirm(`Delete the backglass ${file}?`))
    return;
  fetch(`backglasses?file=${encodeURIComponent(file)}&delete=1`, { method: 'POST' })
    .then((response) => {
      if (!response.ok)
        alert(`${file} could not be deleted.`);
      return refreshFiles(); // Also updates the panel
    })
    .catch((error) => console.error('Error deleting the backglass:', error));
}

// The ROMs of the shared folder that no table uses, shown in that folder only
function renderUnusedRoms(roms) {
  const list = byId('unused-roms-list');
  list.innerHTML = '';
  for (const rom of roms) {
    const item = document.createElement('li');
    item.className = 'missing-roms-table table-patch';
    const text = document.createElement('div');
    text.className = 'table-patch-text';
    const name = document.createElement('span');
    name.className = 'missing-rom-name';
    name.textContent = rom.file;
    text.append(name, ` ${formatFileSize(rom.size)}`);
    const remove = document.createElement('button');
    remove.className = 'btn btn-secondary';
    remove.textContent = 'Delete';
    remove.setAttribute('aria-label', `Delete ${rom.file}`);
    remove.onclick = () => deleteUnusedRoms([rom]);
    item.append(text, remove);
    list.appendChild(item);
  }
  const total = formatFileSize(roms.reduce((sum, rom) => sum + rom.size, 0));
  byId('unused-roms-title').textContent = `Unused ROMs (${roms.length}, ${total})`;
  const deleteAll = byId('unused-roms-delete-all');
  deleteAll.hidden = roms.length < 2;
  deleteAll.onclick = () => deleteUnusedRoms(roms);
  byId('unused-roms').hidden = roms.length === 0 || _directory !== ROMS_FOLDER;
}

function updateUnusedRoms(directory) {
  const panel = byId('unused-roms');
  if (!panel) // A page cached from before the panel existed
    return;
  if (directory !== ROMS_FOLDER) {
    panel.hidden = true;
    return;
  }
  fetch('unused-roms')
    .then((response) => response.ok ? response.json() : { unusedRoms: [] })
    .then((data) => renderUnusedRoms(data.unusedRoms || []))
    .catch((error) => console.error('Error fetching the unused ROMs:', error));
}

function deleteUnusedRoms(roms) {
  const files = roms.map((rom) => rom.file);
  const size = formatFileSize(roms.reduce((sum, rom) => sum + rom.size, 0));
  const question = files.length === 1 ? `Delete the ROM ${files[0]} (${size})?` : `Delete these ${files.length} ROMs (${size})?\n\n${files.join('\n')}\n`;
  if (!confirm(`${question}\nThis cannot be undone.`))
    return;
  fetch('unused-roms', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ files }) })
    .then((response) => response.ok ? response.json() : { deleted: [] })
    .then((data) => {
      const kept = files.filter((file) => !(data.deleted || []).includes(file));
      if (kept.length)
        alert(`Not deleted, as a table uses it now or the file could not be removed: ${kept.join(', ')}`);
      return refreshFiles(); // Also updates the panel
    })
    .catch((error) => console.error('Error deleting the unused ROMs:', error));
}

function updateMissingRoms(directory) {
  updateTablePatches();
  updateUnusedRoms(directory);
  updateBackglasses();
  updateFolderSwitch(directory);
  updateMissingPups(directory);
  updatePupOptions(directory);
  const help = byId('roms-help');
  if (help)
    help.hidden = !isRomsFolder(directory);
  const panel = byId('missing-roms');
  if (!panel) // A page cached from before the panel existed
    return;
  if (!isRomsFolder(directory)) {
    panel.hidden = true;
    return;
  }
  fetch('missing-roms')
    .then((response) => response.json())
    .then((data) => renderMissingRoms(data.missingRoms || []))
    .catch((error) => console.error('Error fetching missing ROMs:', error));
}

function clearMissingRoms() {
  if (!confirm('Clear the list of missing ROMs?'))
    return;
  fetch('missing-roms?clear=1', { method: 'POST' })
    .then((response) => response.json())
    .then((data) => renderMissingRoms(data.missingRoms || []))
    .catch((error) => console.error('Error clearing missing ROMs:', error));
}

// PinMAME ROM aliases (Advanced menu of the main actions): the alias file of PinMAME, saved by the application only when PinMAME can read
// all its lines (see RomAliases::Normalize), and the tables asking for a game that PinMAME does not know
function toggleAdvancedMenu() {
  const menu = byId('advanced-menu');
  menu.hidden = !menu.hidden;
  byId('advanced-menu-item').setAttribute('aria-expanded', String(!menu.hidden));
}

let _aliasesSaved = '';

function renderAliases(data, replaceText) {
  byId('aliases-path').textContent = data.path || 'The PinMAME folder is not defined';
  const text = byId('aliases-text');
  if (replaceText) {
    text.value = data.content || '';
    _aliasesSaved = text.value;
  }
  const unknownGames = data.unknownGames || [];
  const list = byId('aliases-unknown-list');
  list.innerHTML = '';
  for (const unknown of unknownGames) {
    const item = document.createElement('li');
    const rom = document.createElement('span');
    rom.className = 'missing-rom-name';
    rom.textContent = unknown.rom;
    item.appendChild(rom);
    item.appendChild(document.createTextNode(` for ${unknown.table} `));
    const add = document.createElement('button');
    add.type = 'button';
    add.className = 'btn btn-secondary aliases-add';
    add.textContent = 'Add a line';
    add.onclick = () => addAliasLine(unknown.rom);
    item.appendChild(add);
    list.appendChild(item);
  }
  byId('aliases-unknown').hidden = unknownGames.length === 0;
}

// A line 'rom,' at the end of the file, with the cursor after the comma for the user to type the game
function addAliasLine(rom) {
  const text = byId('aliases-text');
  if (text.value.length > 0 && !text.value.endsWith('\n'))
    text.value += '\n';
  text.value += `${rom},`;
  text.focus();
  text.setSelectionRange(text.value.length, text.value.length);
  text.scrollTop = text.scrollHeight;
}

// Select a line of the text area (numbered from 1), for the issues of the last save
function selectAliasLine(number) {
  const text = byId('aliases-text');
  const lines = text.value.split('\n');
  let start = 0;
  for (let i = 0; i < number - 1 && i < lines.length; i++)
    start += lines[i].length + 1;
  const end = start + (lines[number - 1] || '').length;
  text.focus();
  text.setSelectionRange(start, end);
  // Bring the line into view: the text area has no API for it, a line is about its line height
  const lineHeight = parseFloat(getComputedStyle(text).lineHeight) || 18;
  text.scrollTop = Math.max(0, (number - 3) * lineHeight);
}

function renderAliasIssues(errors, warnings) {
  const list = byId('aliases-issues');
  list.innerHTML = '';
  const issues = [...errors.map(issue => ({ ...issue, type: 'error' })), ...warnings.map(issue => ({ ...issue, type: 'warning' }))];
  issues.sort((a, b) => a.line - b.line);
  for (const issue of issues) {
    const item = document.createElement('li');
    item.className = `aliases-issue ${issue.type}`;
    const link = document.createElement('a');
    link.href = '#';
    link.textContent = `Line ${issue.line}`;
    link.onclick = (event) => {
      event.preventDefault();
      selectAliasLine(issue.line);
    };
    item.appendChild(link);
    item.appendChild(document.createTextNode(`: ${issue.message}`));
    list.appendChild(item);
  }
}

function openAliasesDialog() {
  renderAliasIssues([], []);
  byId('aliases-status').textContent = '';
  fetch('pinmame-aliases')
    .then((response) => response.json())
    .then((data) => {
      renderAliases(data, true);
      const dialog = byId('aliases-dialog');
      if (!dialog.open)
        dialog.showModal();
    })
    .catch((error) => showStatusMessage('main-status', `Failed to read the PinMAME aliases: ${error.message}`, 'error'));
}

function saveAliases() {
  fetch('pinmame-aliases', { method: 'POST', headers: { 'Content-Type': 'text/plain' }, body: byId('aliases-text').value })
    .then((response) => response.json())
    .then((data) => {
      renderAliasIssues(data.errors || [], data.warnings || []);
      if (data.saved) {
        renderAliases(data, true);
        const warnings = (data.warnings || []).length;
        showStatusMessage('aliases-status', warnings ? `Saved, with ${warnings} warning(s)` : 'Saved', 'success');
      } else {
        renderAliases(data, false);
        showStatusMessage('aliases-status', data.error || 'Not saved: PinMAME can not read the lines listed below', 'error', true);
      }
    })
    .catch((error) => showStatusMessage('aliases-status', `Failed to save: ${error.message}`, 'error', true));
}

function closeAliasesDialog() {
  if (byId('aliases-text').value !== _aliasesSaved && !confirm('Discard the changes to the aliases?'))
    return;
  byId('aliases-dialog').close();
}

// Table and ROM fixes (Advanced menu of the main actions): the tables of the library that fixes match, with their state and a button to patch
// them, and the recipes shipped with the application (see TableFixes.h). Each recipe has its full record in the documentation of the fork.
const FIXES_DOC_URL = 'https://github.com/SPD13/vpinball-steam-frame/blob/master/docs/Table%20and%20ROM%20Fixes.md';
const FIX_STATUS_LABELS = {
  available: 'Available',
  applied: 'Applied',
  outdated: 'Update available',
  pending: 'At the next start',
  notApplicable: 'Not needed'
};

function createFixElement(tag, className, text) {
  const element = document.createElement(tag);
  if (className)
    element.className = className;
  if (text !== undefined)
    element.textContent = text;
  return element;
}

function renderFixes(data) {
  const recipes = new Map(data.recipes.map(recipe => [recipe.id, recipe]));
  byId('fixes-path').textContent = data.localPath || '';

  const tables = byId('fixes-tables');
  tables.replaceChildren();
  if (data.tables.length === 0)
    tables.appendChild(createFixElement('li', 'fixes-empty', 'No table of the library needs a fix.'));
  for (const table of data.tables) {
    const item = createFixElement('li', 'fixes-item');
    const header = createFixElement('div', 'fixes-item-header');
    const name = createFixElement('div', 'fixes-item-title');
    name.appendChild(createFixElement('strong', '', table.name));
    name.appendChild(createFixElement('div', 'fixes-item-path', table.path + (table.rom ? ` (ROM ${table.rom})` : '')));
    header.appendChild(name);
    const canPatch = table.fixes.some(fix => fix.status === 'available' || fix.status === 'outdated');
    const canRepatch = table.fixes.some(fix => fix.status === 'applied' || fix.status === 'pending');
    if (canPatch || canRepatch) {
      const button = createFixElement('button', 'btn ' + (canPatch ? 'btn-primary' : 'btn-secondary'), canPatch ? 'Patch table' : 'Re-patch table');
      button.type = 'button';
      button.onclick = () => patchTable(table.uuid, table.name, button);
      header.appendChild(button);
    }
    item.appendChild(header);
    const list = createFixElement('ul', 'fixes-item-fixes');
    for (const fix of table.fixes) {
      const recipe = recipes.get(fix.id);
      const line = createFixElement('li');
      line.appendChild(createFixElement('span', `fixes-status ${fix.status}`, FIX_STATUS_LABELS[fix.status] || fix.status));
      line.appendChild(document.createTextNode(' ' + (recipe ? recipe.title : fix.id)));
      if (fix.appliedAt)
        line.appendChild(createFixElement('span', 'fixes-detail', ` - applied ${new Date(fix.appliedAt * 1000).toLocaleString()} (version ${fix.appliedVersion})`));
      if (fix.detail)
        line.appendChild(createFixElement('div', 'fixes-detail', fix.detail));
      list.appendChild(line);
    }
    item.appendChild(list);
    tables.appendChild(item);
  }

  const recipeList = byId('fixes-recipes');
  recipeList.replaceChildren();
  for (const recipe of data.recipes) {
    const item = createFixElement('li', 'fixes-item');
    const details = document.createElement('details');
    const summary = document.createElement('summary');
    summary.appendChild(createFixElement('strong', '', recipe.title));
    summary.appendChild(createFixElement('span', 'fixes-tag', recipe.kind === 'rom' ? 'ROM procedure' : 'Script patch'));
    summary.appendChild(createFixElement('span', 'fixes-tag', `version ${recipe.version}`));
    if (recipe.local)
      summary.appendChild(createFixElement('span', 'fixes-tag', 'local'));
    if (recipe.disabled)
      summary.appendChild(createFixElement('span', 'fixes-tag off', 'turned off'));
    details.appendChild(summary);
    const fields = createFixElement('dl', 'fixes-fields');
    const addField = (label, value) => {
      if (!value)
        return;
      fields.appendChild(createFixElement('dt', '', label));
      fields.appendChild(createFixElement('dd', '', value));
    };
    addField('Symptom', recipe.symptom);
    addField('Cause', recipe.cause);
    addField('Change', recipe.change);
    const targets = [];
    if (recipe.files.length)
      targets.push(`tables whose file name contains '${recipe.files.join("', '")}'`);
    if (recipe.roms.length)
      targets.push(`ROMs ${recipe.roms.join(', ')}`);
    addField('Applies to', targets.join(', with the '));
    for (const sequence of recipe.romSequences)
      addField(`Switches (${sequence.roms.join(', ')})`, sequence.switches.join(', '));
    addField('Id', recipe.id);
    details.appendChild(fields);
    if (recipe.doc && !recipe.local) {
      const link = createFixElement('a', 'fixes-doc', 'Full record of this fix');
      link.href = `${FIXES_DOC_URL}#${encodeURIComponent(recipe.doc)}`;
      link.target = '_blank';
      link.rel = 'noopener';
      details.appendChild(link);
    }
    item.appendChild(details);
    recipeList.appendChild(item);
  }
}

function loadFixes() {
  return fetch('table-fixes')
    .then((response) => {
      if (!response.ok)
        throw new Error(`HTTP ${response.status}`);
      return response.json();
    })
    .then(renderFixes);
}

function openFixesDialog() {
  byId('fixes-status').textContent = '';
  loadFixes()
    .then(() => {
      const dialog = byId('fixes-dialog');
      if (!dialog.open)
        dialog.showModal();
    })
    .catch((error) => showStatusMessage('main-status', `Failed to read the table fixes: ${error.message}`, 'error'));
}

function patchTable(uuid, name, button) {
  button.disabled = true;
  fetch(`table-fixes?uuid=${encodeURIComponent(uuid)}`, { method: 'POST' })
    .then((response) => {
      if (!response.ok)
        throw new Error(`HTTP ${response.status}`);
      return response.json();
    })
    .then((result) => {
      showStatusMessage('fixes-status', `${name}: ${result.messages.join('. ')}`, result.patched ? 'success' : 'error', true);
      return loadFixes();
    })
    .catch((error) => {
      button.disabled = false;
      showStatusMessage('fixes-status', `Failed to patch ${name}: ${error.message}`, 'error', true);
    });
}

document.addEventListener('DOMContentLoaded', () => {
  const dialog = byId('aliases-dialog');
  if (dialog) // Escape closes the dialog: keep it open if the user wants the changes
    dialog.addEventListener('cancel', (event) => {
      if (byId('aliases-text').value !== _aliasesSaved && !confirm('Discard the changes to the aliases?'))
        event.preventDefault();
    });
});

async function requestFiles(directory) {
  const response = await fetch(`files?q=${encodeURIComponent(directory)}`);
  if (!response.ok) {
    throw new Error(`Listing failed with status ${response.status}`);
  }
  return response.json();
}

function applyListing(directory, data) {
  if (directory !== _directory) {
    byId("search-input").value = "";
  }
  _directory = directory;
  _data = data;
  sortFiles();
  updateSortIndicators();
  updateBreadcrumb(directory);
  renderFiles();
  updateMissingRoms(directory);
}

async function loadFiles(directory) {
  const token = ++_listToken;
  try {
    const data = await requestFiles(directory);
    if (token !== _listToken) return;
    applyListing(directory, data);
  } catch (error) {
    if (token !== _listToken) return;
    console.error("Error:", error);
    showStatusMessage("main-status", "Could not open folder", "error");
  }
}

function refreshFiles() {
  return loadFiles(_directory);
}

function showDirectory(path) {
  if (path !== _directory) {
    byId("search-input").value = "";
    _data = [];
    renderFiles();
  }
  _directory = path;
  updateBreadcrumb(path);
  return loadFiles(path);
}

function navigateToPath(path) {
  hideViewers();

  const url = hashFor(path);
  if (window.location.hash !== url && !(url === '#' && window.location.hash === '')) {
    pushHistory(url);
  }

  showDirectory(path);
}

function pushHistory(url) {
  _historyIndex++;
  history.pushState({ index: _historyIndex }, '', url);
}

function openEntry(file) {
  if (file.isDir) {
    navigateToPath(joinPath(_directory, file.name));
    return;
  }

  const kind = FileTypeHelper.viewerKind(file.ext);
  if (kind) {
    openViewer(file.name, kind);
  }
}

function createFileListItem(file) {
  const listItem = document.createElement("li");
  listItem.className = "file-item";
  listItem.style.cursor = "pointer";
  listItem.dataset.name = file.name.toLowerCase();

  const filePath = joinPath(_directory, file.name);
  setupFileDragSource(listItem, filePath);
  if (file.isDir) {
    setupDropTarget(listItem, () => filePath);
  }

  listItem.onclick = () => openEntry(file);
  listItem.oncontextmenu = (e) => {
    e.preventDefault();
    showContextMenu(e, file);
  };

  const nameDiv = document.createElement("div");
  nameDiv.className = "file-name";

  const mainRowDiv = document.createElement("div");

  const icon = document.createElement("span");
  icon.className = "file-icon";
  icon.innerHTML = FileTypeHelper.getIcon(file.ext, file.isDir);
  mainRowDiv.appendChild(icon);

  const link = document.createElement("a");
  link.href = "#";
  link.textContent = file.name;
  link.draggable = false;
  link.onclick = (e) => e.preventDefault();
  mainRowDiv.appendChild(link);

  nameDiv.appendChild(mainRowDiv);
  listItem.appendChild(nameDiv);

  const dateDiv = document.createElement("div");
  dateDiv.className = "file-date";
  dateDiv.textContent = formatDate(file.date);
  listItem.appendChild(dateDiv);

  const sizeDiv = document.createElement("div");
  sizeDiv.className = "file-size";
  sizeDiv.textContent = file.isDir ? "" : formatFileSize(file.size);
  listItem.appendChild(sizeDiv);

  const actionsDiv = document.createElement("div");
  actionsDiv.className = "file-actions";

  const menuIcon = document.createElement("span");
  menuIcon.className = "menu-icon";
  menuIcon.innerHTML = SVG_ICONS.threeDots;
  menuIcon.title = "More actions";
  menuIcon.onclick = (e) => {
    e.stopPropagation();
    showContextMenu(e, file);
  };
  actionsDiv.appendChild(menuIcon);
  listItem.appendChild(actionsDiv);

  return listItem;
}

function createParentDirItem(parentDirectory) {
  const listItem = document.createElement("li");
  listItem.className = "file-item";
  listItem.style.cursor = "pointer";
  setupDropTarget(listItem, () => parentDirectory);
  listItem.onclick = () => navigateToPath(parentDirectory);

  const nameDiv = document.createElement("div");
  nameDiv.className = "file-name";
  const mainRowDiv = document.createElement("div");

  const folderIcon = document.createElement("span");
  folderIcon.className = "file-icon";
  folderIcon.innerHTML = SVG_ICONS.folder;
  mainRowDiv.appendChild(folderIcon);

  const link = document.createElement("a");
  link.href = "#";
  link.textContent = "..";
  link.onclick = (e) => e.preventDefault();
  mainRowDiv.appendChild(link);
  nameDiv.appendChild(mainRowDiv);
  listItem.appendChild(nameDiv);

  listItem.appendChild(document.createElement("div"));
  listItem.appendChild(document.createElement("div"));
  listItem.appendChild(document.createElement("div"));

  return listItem;
}

function renderFiles() {
  const fragment = document.createDocumentFragment();

  if (_directory !== "") {
    fragment.appendChild(createParentDirItem(splitPath(_directory).directory));
  }

  _data.forEach((file) => fragment.appendChild(createFileListItem(file)));

  byId("file-list").replaceChildren(fragment);
  applyFileFilter();
}

function formatDate(dateString) {
  if (!dateString) return "";

  const date = new Date(dateString);
  if (isNaN(date.getTime())) return "";

  return date.toLocaleDateString() + ' ' + date.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' });
}

function formatFileSize(size) {
  if (size === 0) return "0 Bytes";
  const units = ["Bytes", "KB", "MB", "GB", "TB"];
  const i = Math.min(units.length - 1, Math.floor(Math.log(size) / Math.log(1024)));

  if (i === 0) {
    return `${size} ${units[i]}`;
  }

  return `${(size / Math.pow(1024, i)).toFixed(2)} ${units[i]}`;
}

function updateSortIndicators() {
  for (const column of ["name", "size", "date"]) {
    const icon = _sortOrders[column] === "asc" ? SVG_ICONS.sortAsc : SVG_ICONS.sortDesc;
    byId(`${column}-sort-indicator`).innerHTML = column === _sortColumn ? icon : "";
  }
}

function toggleSort(column) {
  if (_sortColumn === column) {
    _sortOrders[column] = _sortOrders[column] === "asc" ? "desc" : "asc";
  } else {
    _sortColumn = column;
  }

  sortFiles();
  updateSortIndicators();
  renderFiles();
  return false;
}

function sortFiles() {
  const direction = _sortOrders[_sortColumn] === "asc" ? 1 : -1;
  const time = (file) => (file.date ? new Date(file.date).getTime() : 0) || 0;

  _data.sort((a, b) => {
    if (a.isDir !== b.isDir) return a.isDir ? -1 : 1;

    let result;
    if (_sortColumn === "size") {
      result = a.size - b.size;
    } else if (_sortColumn === "date") {
      result = time(a) - time(b);
    } else {
      result = 0;
    }

    if (result === 0) {
      result = a.name.localeCompare(b.name, undefined, { numeric: true, sensitivity: "base" });
    }
    return result * direction;
  });
}

function applyFileFilter() {
  const searchTerm = byId("search-input").value.toLowerCase();

  byId("file-list").querySelectorAll(".file-item").forEach((item) => {
    const name = item.dataset.name;
    item.style.display = name === undefined || name.includes(searchTerm) ? "" : "none";
  });
}

function filterFiles() {
  clearTimeout(_searchTimer);
  _searchTimer = setTimeout(applyFileFilter, 200);
}

function newFolder() {
  let folderName = prompt("Enter the folder name:");
  if (folderName === null || folderName.trim() === "") return;

  folderName = folderName.trim();
  fetch(`folder?q=${encodeURIComponent(joinPath(_directory, folderName))}`, { method: "POST" })
    .then((response) => {
      if (response.ok) {
        showStatusMessage("main-status", "Folder created successfully!", "success");
        refreshFiles();
      } else {
        showStatusMessage("main-status", "Failed to create folder", "error");
      }
    })
    .catch((error) => {
      console.error("Error:", error);
      showStatusMessage("main-status", "Error creating folder", "error");
    });
}

function uploadFile() {
  const fileInput = document.createElement("input");
  fileInput.type = "file";
  fileInput.multiple = true;

  fileInput.addEventListener("change", () => {
    enqueueFiles(fileInput.files, _directory);
  });

  fileInput.click();
}

function enqueueFiles(files, targetDir) {
  UploadQueue.enqueue(Array.from(files).map((file) => ({ path: joinPath(targetDir, file.name), file })));
}

// Upload a whole folder chosen with the browser's folder picker, for example a table with its backglass, ROMs and music.
// Dropping a folder on the page does the same, but drag and drop is not available on every device.
function uploadFolder() {
  const folderInput = document.createElement("input");
  folderInput.type = "file";
  folderInput.webkitdirectory = true;
  folderInput.multiple = true;

  folderInput.addEventListener("change", async () => {
    // Skip hidden files like .DS_Store
    const files = Array.from(folderInput.files).filter(file => !(file.webkitRelativePath || file.name).split('/').some(part => part.startsWith('.')));
    if (files.length === 0) {
      return;
    }

    const targetDir = _directory;
    showStatusMessage("main-status", `Found ${files.length} files. Starting upload...`, "info", true);
    UploadBanner.update(`Found ${files.length} files. Starting upload...`, null);
    const createdDirs = new Set();
    const jobs = [];
    for (const file of files) {
      const relativePath = file.webkitRelativePath || file.name;
      const parts = relativePath.split('/');
      parts.pop();
      let dirPath = targetDir || '';
      for (const part of parts) {
        dirPath = joinPath(dirPath, part);
        if (!createdDirs.has(dirPath)) {
          createdDirs.add(dirPath);
          await fetch(`/folder?q=${encodeURIComponent(dirPath)}`, { method: 'POST' }).catch(() => {});
        }
      }
      jobs.push({ path: joinPath(targetDir, relativePath), file });
    }
    UploadQueue.enqueue(jobs);
  });

  folderInput.click();
}

async function uploadBlob(filePath, blob, onProgress) {
  const { directory, filename } = splitPath(filePath);
  let offset = 0;

  while (true) {
    if (onProgress) onProgress(offset);

    const chunk = blob.slice(offset, offset + UPLOAD_CHUNK_SIZE);
    const response = await fetch(`/upload?offset=${offset}&q=${encodeURIComponent(directory)}&file=${encodeURIComponent(filename)}&length=${blob.size}`, {
      method: "POST",
      body: chunk
    });
    if (!response.ok) {
      const message = await response.text().catch(() => '');
      if (response.status === 507)
        showStatusMessage("main-status", message || "Not enough free space on the device", "error");
      throw new Error(`Upload failed with status ${response.status}: ${message}`);
    }

    const written = parseInt(await response.text(), 10);
    if (chunk.size === 0 || (Number.isFinite(written) && written >= blob.size)) {
      return;
    }
    offset += chunk.size;
  }
}

function readEntry(entry) {
  return new Promise((resolve, reject) => entry.file(resolve, reject));
}

function readDirectory(directoryEntry) {
  const reader = directoryEntry.createReader();
  const entries = [];
  return new Promise((resolve, reject) => {
    const next = () => {
      reader.readEntries((batch) => {
        if (batch.length === 0) {
          resolve(entries);
          return;
        }
        entries.push(...batch);
        next();
      }, reject);
    };
    next();
  });
}

async function collectUploadJobs(entries, targetDir, jobs) {
  for (const entry of entries) {
    const path = joinPath(targetDir, entry.name);
    if (entry.isFile) {
      jobs.push({ path, file: await readEntry(entry) });
    } else if (entry.isDirectory) {
      await fetch(`/folder?q=${encodeURIComponent(path)}`, { method: 'POST' }).catch(() => {});
      await collectUploadJobs(await readDirectory(entry), path, jobs);
    }
  }
}

async function uploadDataTransferToDir(dataTransfer, targetDir) {
  const entries = Array.from(dataTransfer.items || [])
    .filter((item) => item.kind === 'file')
    .map((item) => item.webkitGetAsEntry())
    .filter(Boolean);

  if (entries.length === 0) {
    enqueueFiles(dataTransfer.files, targetDir);
    return;
  }

  showStatusMessage("main-status", "Preparing upload...", "info", true);
  UploadBanner.update("Preparing upload...", null);
  const jobs = [];
  try {
    await collectUploadJobs(entries, targetDir, jobs);
  } catch (error) {
    showStatusMessage("main-status", `✗ Could not read dropped files: ${error.message}`, "error", true);
    return;
  }
  UploadQueue.enqueue(jobs);
}

async function moveFileToDir(sourcePath, targetDir) {
  const fileName = baseName(sourcePath);
  const destPath = joinPath(targetDir, fileName);

  if (sourcePath === destPath) return;

  showStatusMessage("main-status", `Moving ${fileName}...`, "info", true);
  try {
    const response = await fetch(`/move?q=${encodeURIComponent(sourcePath)}&dest=${encodeURIComponent(destPath)}`, { method: "POST" });
    if (response.ok) {
      showStatusMessage("main-status", `✓ Moved ${fileName}`, "success");
      refreshFiles();
    } else if (response.status === 409) {
      showStatusMessage("main-status", `✗ ${fileName} already exists in target folder`, "error", true);
    } else {
      showStatusMessage("main-status", `✗ Failed to move ${fileName}`, "error", true);
    }
  } catch (error) {
    showStatusMessage("main-status", `✗ Move failed: ${error.message}`, "error", true);
  }
}

function isExternalFileDrag(e) {
  return e.dataTransfer && e.dataTransfer.types && e.dataTransfer.types.includes('Files');
}

function isInternalMoveDrag(e) {
  return e.dataTransfer && e.dataTransfer.types && e.dataTransfer.types.includes(VPX_INTERNAL_MIME);
}

function isSelfOrAncestorMove(sourcePath, targetDir) {
  if (splitPath(sourcePath).directory === (targetDir || '')) return true;
  if (targetDir === sourcePath) return true;
  if (targetDir && targetDir.startsWith(sourcePath + '/')) return true;
  return false;
}

function setupDropTarget(element, getTargetDir, options = {}) {
  const { acceptInternalMove = true } = options;
  let counter = 0;

  const accepts = (e) => isExternalFileDrag(e) || (acceptInternalMove && isInternalMoveDrag(e));
  const rejectsMove = (e) => acceptInternalMove && isInternalMoveDrag(e) && _activeDragSource &&
    isSelfOrAncestorMove(_activeDragSource, getTargetDir());

  element.addEventListener("dragenter", (e) => {
    if (!accepts(e) || rejectsMove(e)) return;
    e.preventDefault();
    e.stopPropagation();
    counter++;
    element.classList.add("drag-over");
  });

  element.addEventListener("dragover", (e) => {
    if (!accepts(e) || rejectsMove(e)) return;
    e.preventDefault();
    e.stopPropagation();
    e.dataTransfer.dropEffect = isInternalMoveDrag(e) ? "move" : "copy";
  });

  element.addEventListener("dragleave", (e) => {
    if (!accepts(e)) return;
    counter--;
    if (counter <= 0) {
      counter = 0;
      element.classList.remove("drag-over");
    }
  });

  element.addEventListener("drop", async (e) => {
    if (!accepts(e)) return;
    e.preventDefault();
    e.stopPropagation();
    counter = 0;
    element.classList.remove("drag-over");

    const targetDir = getTargetDir();

    if (acceptInternalMove && isInternalMoveDrag(e)) {
      const sourcePath = e.dataTransfer.getData(VPX_INTERNAL_MIME);
      if (sourcePath && !isSelfOrAncestorMove(sourcePath, targetDir)) {
        await moveFileToDir(sourcePath, targetDir);
      }
      return;
    }

    await uploadDataTransferToDir(e.dataTransfer, targetDir);
  });
}

function setupFileDragSource(element, sourcePath) {
  element.draggable = true;

  element.addEventListener("dragstart", (e) => {
    e.dataTransfer.effectAllowed = "move";
    e.dataTransfer.setData(VPX_INTERNAL_MIME, sourcePath);
    _activeDragSource = sourcePath;
    element.classList.add("dragging");
  });

  element.addEventListener("dragend", () => {
    _activeDragSource = null;
    element.classList.remove("dragging");
  });
}

function setupDragAndDrop() {
  let dragCounter = 0;

  document.addEventListener("dragenter", (e) => {
    if (!isExternalFileDrag(e)) return;
    e.preventDefault();
    dragCounter++;
    document.body.classList.add("dragging-files");
  }, true);

  document.addEventListener("dragover", (e) => {
    if (!isExternalFileDrag(e)) return;
    e.preventDefault();
    e.dataTransfer.dropEffect = "none";
  }, true);

  document.addEventListener("dragleave", (e) => {
    if (!isExternalFileDrag(e)) return;
    dragCounter--;
    if (dragCounter <= 0) {
      dragCounter = 0;
      document.body.classList.remove("dragging-files");
    }
  }, true);

  document.addEventListener("drop", (e) => {
    if (!isExternalFileDrag(e)) return;
    dragCounter = 0;
    document.body.classList.remove("dragging-files");
  }, true);

  setupDropTarget(byId("file-list"), () => _directory, { acceptInternalMove: false });
}

async function performFileOperation(url, method, messages) {
  showStatusMessage("main-status", messages.loading, "info", true);

  try {
    const response = await fetch(url, { method });

    if (response.ok) {
      showStatusMessage("main-status", messages.success, "success");
      refreshFiles();
    } else {
      showStatusMessage("main-status", messages.statusCodes?.[response.status] || messages.error, "error");
    }
  } catch (error) {
    console.error("Error:", error);
    showStatusMessage("main-status", messages.error, "error");
  }
}

function deleteFile(fileName) {
  if (!confirm(`Are you sure you want to delete ${fileName}?`)) return;

  performFileOperation(`delete?q=${encodeURIComponent(joinPath(_directory, fileName))}`, 'DELETE', {
    loading: `Deleting ${fileName}...`,
    success: `Deleted ${fileName}`,
    error: `Failed to delete ${fileName}`
  });
}

function extractFile(fileName) {
  performFileOperation(`extract?q=${encodeURIComponent(joinPath(_directory, fileName))}`, 'POST', {
    loading: `Extracting ${fileName}...`,
    success: `Extracted ${fileName}`,
    error: `Failed to extract ${fileName}`
  });
}

function renameFile(fileName) {
  const newName = prompt(`Rename ${fileName} to:`, fileName);
  if (!newName || newName === fileName) return;

  performFileOperation(`rename?q=${encodeURIComponent(joinPath(_directory, fileName))}&name=${encodeURIComponent(newName)}`, 'POST', {
    loading: `Renaming ${fileName}...`,
    success: `Renamed ${fileName}`,
    error: `Failed to rename ${fileName}`,
    statusCodes: {
      409: `${newName} already exists`,
      404: `${fileName} not found`
    }
  });
}

function downloadFile(filePath) {
  const link = document.createElement('a');
  link.href = downloadUrl(filePath);
  link.download = baseName(filePath);
  link.style.display = 'none';
  document.body.appendChild(link);
  link.click();
  document.body.removeChild(link);
}

function downloadCurrentFile() {
  if (_currentFilePath) {
    downloadFile(_currentFilePath);
  }
}

function showContextMenu(event, file) {
  closeContextMenu();

  const menuItems = [];
  const kind = file.isDir ? null : FileTypeHelper.viewerKind(file.ext);

  if (kind) {
    const isEditable = FileTypeHelper.isEditable(file.ext);
    menuItems.push({
      icon: isEditable ? SVG_ICONS.edit : SVG_ICONS.logStream,
      text: isEditable ? 'Edit' : 'View',
      action: () => openViewer(file.name, kind)
    });
  }

  if (!file.isDir && FileTypeHelper.isExtractable(file.ext)) {
    menuItems.push({ icon: SVG_ICONS.extract, text: 'Extract', action: () => extractFile(file.name) });
  }

  if (!file.isDir) {
    menuItems.push({ icon: SVG_ICONS.download, text: 'Download', action: () => downloadFile(joinPath(_directory, file.name)) });
  }

  menuItems.push({ icon: SVG_ICONS.rename, text: 'Rename', action: () => renameFile(file.name) });
  menuItems.push({ icon: SVG_ICONS.delete, text: 'Delete', action: () => deleteFile(file.name) });

  const menu = document.createElement('div');
  menu.className = 'context-menu';
  menu.style.position = 'fixed';
  menu.style.left = event.clientX + 'px';
  menu.style.top = event.clientY + 'px';
  menu.style.zIndex = '1000';

  menuItems.forEach(item => {
    const menuItem = document.createElement('div');
    menuItem.className = 'context-menu-item';
    menuItem.innerHTML = `
      <span class="context-menu-icon">${item.icon}</span>
      <span class="context-menu-text">${item.text}</span>
    `;
    menuItem.onclick = () => {
      closeContextMenu();
      item.action();
    };
    menu.appendChild(menuItem);
  });

  document.body.appendChild(menu);
  _currentContextMenu = menu;

  const rect = menu.getBoundingClientRect();
  if (rect.right > window.innerWidth) {
    menu.style.left = Math.max(0, event.clientX - rect.width) + 'px';
  }
  if (rect.bottom > window.innerHeight) {
    menu.style.top = Math.max(0, event.clientY - rect.height) + 'px';
  }
}

function closeContextMenu() {
  if (_currentContextMenu) {
    _currentContextMenu.remove();
    _currentContextMenu = null;
  }
}

function toggleDropdown(id) {
  const dropdown = byId(id);
  const show = !dropdown.classList.contains('show');
  hideDropdowns();
  dropdown.classList.toggle('show', show);
}

function hideDropdowns() {
  document.querySelectorAll('.actions-dropdown-content.show').forEach((dropdown) => dropdown.classList.remove('show'));
}

function menuAction(action) {
  hideDropdowns();
  action();
  return false;
}

function updateBreadcrumb(currentPath, fileName = null, containerId = 'breadcrumb') {
  const breadcrumb = byId(containerId);
  breadcrumb.innerHTML = '';

  const addLink = (text, path, isCurrent) => {
    const item = document.createElement('a');
    item.className = isCurrent ? 'breadcrumb-item current' : 'breadcrumb-item';
    item.href = hashFor(path);
    item.textContent = text;
    item.onclick = (e) => {
      e.preventDefault();
      if (!isCurrent) {
        confirmUnsavedChanges(() => navigateToPath(path));
      }
    };
    breadcrumb.appendChild(item);
  };

  const addSeparator = () => {
    const separator = document.createElement('span');
    separator.className = 'breadcrumb-separator';
    separator.textContent = '/';
    breadcrumb.appendChild(separator);
  };

  addLink('My Drive', '', !currentPath && !fileName);

  const parts = currentPath ? currentPath.split('/').filter(part => part.length > 0) : [];
  let buildPath = '';

  parts.forEach((part, index) => {
    addSeparator();
    buildPath = joinPath(buildPath, part);
    addLink(part, buildPath, index === parts.length - 1 && !fileName);
  });

  if (fileName) {
    addSeparator();

    const fileItem = document.createElement('span');
    fileItem.className = 'breadcrumb-item current';
    fileItem.textContent = fileName;
    if (containerId === VIEWERS.text.breadcrumb) {
      fileItem.id = 'editor-breadcrumb-filename';
    }
    breadcrumb.appendChild(fileItem);
  }
}

function hideViewers() {
  _viewToken++;

  for (const viewer of Object.values(VIEWERS)) {
    byId(viewer.container).style.display = "none";

    if (viewer.media) {
      const element = byId(viewer.media);
      if (element.pause) element.pause();
      element.removeAttribute("src");
      if (element.load) element.load();
    }
  }

  if (_editorView) {
    _editorView.destroy();
    _editorView = null;
  }

  byId("main").style.display = "flex";
  _currentFilePath = null;
  _isViewingFile = false;
  _viewerPushed = false;
  _originalContent = null;
  _hasChanges = false;
}

async function createEditor(content, fileName, readOnly) {
  const container = byId("editor-content");

  try {
    _editorView = await createMonacoEditor(container, content, {
      readOnly: readOnly,
      fileName: fileName,
      theme: 'light'
    });
  } catch (error) {
    console.error('Failed to create Monaco editor:', error);
    _editorView = null;
    container.innerHTML = '<div class="monaco-error"></div>';
    container.firstChild.textContent = `Failed to load editor. Error: ${error.message}`;
  }
}

async function openViewer(fileName, kind, push = true) {
  const directory = _directory;
  const filePath = joinPath(directory, fileName);
  const token = ++_viewToken;
  let text = null;

  if (kind === "text") {
    try {
      const response = await fetch(downloadUrl(filePath));
      if (!response.ok) throw new Error(`Download failed with status ${response.status}`);
      text = await response.text();
    } catch (error) {
      console.error("Error:", error);
      if (token === _viewToken) {
        showStatusMessage("main-status", `Error loading ${fileName}`, "error");
      }
      return;
    }
    if (token !== _viewToken) return;
  }

  hideViewers();

  const viewer = VIEWERS[kind];
  _currentFilePath = filePath;
  _isViewingFile = true;
  _viewerPushed = push;

  if (push) {
    pushHistory(hashFor(directory, fileName));
  }

  updateBreadcrumb(directory, fileName, viewer.breadcrumb);
  byId("main").style.display = "none";
  byId(viewer.container).style.display = "flex";

  if (kind === "text") {
    const viewToken = _viewToken;
    _originalContent = text;
    _isReadOnly = FileTypeHelper.isReadOnly(extensionOf(fileName));
    updateEditorMenu();

    await createEditor(text, fileName, _isReadOnly);
    if (viewToken !== _viewToken) {
      if (_editorView) {
        _editorView.destroy();
        _editorView = null;
      }
      return;
    }
    if (_editorView) {
      _editorView.focus();
    }
    return;
  }

  const element = byId(viewer.media);
  if (kind === "image") {
    element.style.opacity = "0.5";
    element.alt = fileName;
    element.onload = () => { element.style.opacity = "1"; };
    element.onerror = () => {
      element.style.opacity = "1";
      element.alt = "Failed to load image";
    };
  }
  element.src = downloadUrl(filePath);
}

function closeViewer() {
  if (!_isViewingFile) return;

  confirmUnsavedChanges(() => {
    _hasChanges = false;
    if (_viewerPushed) {
      history.back();
    } else {
      navigateToPath(_directory);
    }
  });
}

function unsavedChangesMessage() {
  const fileName = _currentFilePath ? baseName(_currentFilePath) : 'file';
  return `You have unsaved changes in ${fileName}. Are you sure you want to leave without saving?`;
}

function confirmUnsavedChanges(callback) {
  if (!_hasChanges || confirm(unsavedChangesMessage())) {
    callback();
  }
}

function setHasChanges(hasChanges) {
  _hasChanges = hasChanges;
  updateEditorMenu();

  const filenameElement = byId('editor-breadcrumb-filename');
  if (filenameElement && _currentFilePath) {
    const fileName = baseName(_currentFilePath);
    filenameElement.textContent = hasChanges ? fileName + ' *' : fileName;
    filenameElement.classList.toggle('has-changes', hasChanges);
  }
}

function checkForChanges() {
  if (!_editorView || _originalContent === null || _isReadOnly) return;

  const hasChanges = _editorView.editor.getValue() !== _originalContent;
  if (hasChanges !== _hasChanges) {
    setHasChanges(hasChanges);
  }
}

function saveCurrentFile() {
  if (!_editorView || !_currentFilePath || _isReadOnly || !_hasChanges || _isSaving) return;

  const filePath = _currentFilePath;
  const content = _editorView.editor.getValue();

  _isSaving = true;
  showStatusMessage("editor-status", "Saving...", "info", true);
  uploadBlob(filePath, new Blob([content])).then(() => {
    showStatusMessage("editor-status", "File saved successfully!", "success");
    if (_currentFilePath === filePath) {
      _originalContent = content;
      checkForChanges();
    }
  }).catch((error) => {
    console.error("Save failed:", error);
    showStatusMessage("editor-status", "Save failed", "error");
  }).finally(() => {
    _isSaving = false;
  });
}

function revertChanges() {
  if (_editorView && _originalContent !== null && _hasChanges) {
    _editorView.editor.setValue(_originalContent);
    showStatusMessage("editor-status", "Changes reverted", "info");
  }
}

function updateEditorMenu() {
  const saveAction = byId('editor-save-action');
  const revertAction = byId('editor-revert-action');

  saveAction.style.display = _isReadOnly ? 'none' : 'block';
  revertAction.style.display = _isReadOnly ? 'none' : 'block';
  saveAction.classList.toggle('disabled', !_hasChanges);
  revertAction.classList.toggle('disabled', !_hasChanges);
  byId('editor-download-action').classList.toggle('disabled', _hasChanges);
}

function toggleLogViewer() {
  if (byId('log-viewer').style.display === 'flex') {
    closeLogViewer();
  } else {
    document.body.classList.remove('dragging-files');
    byId('log-viewer').style.display = 'flex';
    connectToLogStream();
  }
}

function closeLogViewer() {
  byId('log-viewer').style.display = 'none';
  if (_logEventSource) {
    _logEventSource.close();
    _logEventSource = null;
    byId('log-status').textContent = 'Disconnected';
  }
}

function connectToLogStream() {
  if (_logEventSource) {
    _logEventSource.close();
  }

  byId('log-status').textContent = 'Connecting...';

  const eventSource = new EventSource('/log-stream');
  _logEventSource = eventSource;

  eventSource.onopen = () => {
    byId('log-status').textContent = 'Connected';
    resetLogEntries();
  };

  eventSource.onmessage = (event) => {
    addLogEntry(event.data);
  };

  eventSource.onerror = () => {
    if (_logEventSource !== eventSource) return;
    byId('log-status').textContent = 'Connection error';
    if (eventSource.readyState === EventSource.CLOSED) {
      setTimeout(() => {
        if (_logEventSource === eventSource) {
          connectToLogStream();
        }
      }, 3000);
    }
  };
}

function logEntryMatches(logText, filter) {
  return filter === '' || logText.toLowerCase().includes(filter);
}

function resetLogEntries() {
  _logEntries = [];
  byId('log-content').replaceChildren();
  updateLogCount();
}

function addLogEntry(logText) {
  const logContent = byId('log-content');
  const filter = byId('log-filter').value.toLowerCase();

  _logEntries.push(logText);
  while (_logEntries.length > MAX_LOG_ENTRIES) {
    _logEntries.shift();
    logContent.firstChild.remove();
  }

  const logEntry = document.createElement('div');
  logEntry.className = 'log-entry';
  logEntry.textContent = logText;
  logEntry.style.display = logEntryMatches(logText, filter) ? 'block' : 'none';
  logContent.appendChild(logEntry);

  updateLogCount();

  if (byId('auto-scroll').checked) {
    logContent.scrollTop = logContent.scrollHeight;
  }
}

function updateLogCount() {
  const filter = byId('log-filter').value.toLowerCase();
  const total = _logEntries.length;

  if (filter === '') {
    byId('log-count').textContent = `${total} entries`;
  } else {
    const visible = _logEntries.filter((logText) => logEntryMatches(logText, filter)).length;
    byId('log-count').textContent = `${visible} visible (${total} total)`;
  }
}

function applyLogFilter() {
  const filter = byId('log-filter').value.toLowerCase();

  byId('log-content').querySelectorAll('.log-entry').forEach((entry) => {
    entry.style.display = logEntryMatches(entry.textContent, filter) ? 'block' : 'none';
  });

  updateLogCount();
}

function filterLogs() {
  clearTimeout(_logFilterTimer);
  _logFilterTimer = setTimeout(applyLogFilter, 200);
}

function clearLogs() {
  const logStatus = byId('log-status');
  const originalText = logStatus.textContent;
  const restoreStatus = () => setTimeout(() => { logStatus.textContent = originalText; }, 2000);

  fetch('/command?cmd=cls', { method: 'POST' })
    .then((response) => {
      logStatus.textContent = response.ok ? 'Logs cleared' : 'Error clearing server logs';
    })
    .catch((error) => {
      console.error('Error clearing logs:', error);
      logStatus.textContent = 'Error clearing server logs';
    })
    .finally(() => {
      resetLogEntries();
      restoreStatus();
    });
}

function downloadLogs() {
  const blob = new Blob([_logEntries.join('\n')], { type: 'text/plain' });
  const url = URL.createObjectURL(blob);

  const link = document.createElement('a');
  link.href = url;
  link.download = `vpinball-logs-${new Date().toISOString().slice(0, 19).replace(/:/g, '-')}.txt`;
  link.style.display = 'none';
  document.body.appendChild(link);
  link.click();
  document.body.removeChild(link);

  URL.revokeObjectURL(url);
}

function refreshTables() {
  showStatusMessage("main-status", "Refreshing tables...", "info");

  fetch('/command?cmd=refresh_tables', { method: 'POST' })
    .then(response => {
      if (response.ok) {
        showStatusMessage("main-status", "Tables refreshed successfully", "success");
        refreshFiles();
      } else {
        showStatusMessage("main-status", "Failed to refresh tables", "error");
      }
    })
    .catch(error => {
      console.error('Error refreshing tables:', error);
      showStatusMessage("main-status", "Error refreshing tables", "error");
    });
}

async function routeFromLocation() {
  const target = currentHashPath();
  const token = ++_routeToken;

  hideViewers();

  if (!target) {
    showDirectory('');
    return;
  }

  const { directory, filename } = splitPath(target);
  let entries;
  try {
    entries = await requestFiles(directory);
  } catch (error) {
    if (token === _routeToken) showDirectory(target);
    return;
  }
  if (token !== _routeToken) return;

  const entry = entries.find((candidate) => candidate.name === filename);
  if (entry && !entry.isDir) {
    _listToken++;
    applyListing(directory, entries);
    const kind = FileTypeHelper.viewerKind(entry.ext);
    if (kind) {
      openViewer(entry.name, kind, false);
    }
  } else {
    showDirectory(target);
  }
}

function handlePopState(event) {
  if (_ignoreNextPop) {
    _ignoreNextPop = false;
    return;
  }

  hideDropdowns();
  closeContextMenu();

  const index = event.state && typeof event.state.index === 'number' ? event.state.index : null;

  if (_hasChanges && !confirm(unsavedChangesMessage())) {
    _ignoreNextPop = true;
    history.go(index === null ? -1 : _historyIndex - index);
    return;
  }

  if (index === null) {
    _historyIndex++;
    history.replaceState({ index: _historyIndex }, '', window.location.href);
  } else {
    _historyIndex = index;
  }

  routeFromLocation();
}

function handleKeyDown(e) {
  if (e.key === 'Escape') {
    if (_currentContextMenu) {
      closeContextMenu();
    } else if (document.querySelector('.actions-dropdown-content.show')) {
      hideDropdowns();
    } else if (byId('log-viewer').style.display === 'flex') {
      closeLogViewer();
    } else {
      closeViewer();
    }
    return;
  }

  if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 's' && _isViewingFile && _editorView) {
    e.preventDefault();
    saveCurrentFile();
  }
}

function startup() {
  setupDragAndDrop();

  document.addEventListener('click', (e) => {
    if (_currentContextMenu && !_currentContextMenu.contains(e.target)) {
      closeContextMenu();
    }

    document.querySelectorAll('.actions-dropdown-content.show').forEach((dropdown) => {
      if (!dropdown.parentElement.contains(e.target)) {
        dropdown.classList.remove('show');
      }
    });
  });

  window.addEventListener('popstate', handlePopState);
  window.addEventListener('beforeunload', (e) => {
    if (_hasChanges) {
      e.preventDefault();
      e.returnValue = unsavedChangesMessage();
    }
  });
  document.addEventListener('keydown', handleKeyDown);

  byId('search-input').addEventListener('input', filterFiles);
  byId('log-filter').addEventListener('input', filterLogs);

  if (history.state && typeof history.state.index === 'number') {
    _historyIndex = history.state.index;
  } else {
    history.replaceState({ index: _historyIndex }, '', window.location.href);
  }

  // 'vpx.html?aliases': the tables page links the tables asking for a game that PinMAME does not know to the alias editor. The parameter
  // is removed, so that reloading the page does not open it again.
  if (new URLSearchParams(window.location.search).has('aliases')) {
    history.replaceState(history.state, '', window.location.pathname + window.location.hash);
    openAliasesDialog();
  }
  // 'vpx.html?fixes': the same for the badges of the patched tables
  if (new URLSearchParams(window.location.search).has('fixes')) {
    history.replaceState(history.state, '', window.location.pathname + window.location.hash);
    openFixesDialog();
  }

  fetchInfo().catch((error) => console.error('Error fetching info:', error));
  connectStatusWebSocket();
  routeFromLocation();
}

// Servers that require pairing answer 401 until the code displayed by the application has been entered
async function ensurePaired() {
  for (;;) {
    const response = await fetch('/info');
    if (response.status !== 401) {
      return true;
    }
    const code = window.prompt('Enter the pairing code displayed by Visual Pinball');
    if (code === null) {
      document.body.textContent = 'Pairing is required to manage this device. Reload the page to try again.';
      return false;
    }
    await fetch(`/pair?code=${encodeURIComponent(code.trim())}`, { method: 'POST' });
  }
}

document.addEventListener("DOMContentLoaded", () => {
  ensurePaired().then(paired => {
    if (paired) {
      startup();
    }
  });
});

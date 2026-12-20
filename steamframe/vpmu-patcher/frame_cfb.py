"""A portable writer of Visual Pinball X tables (OLE compound files), in place of vpxfile.write_patched for vpmu-patcher on the Steam Frame.

vpmu-patcher (MIT, github.com/stenou/vpmu-patcher) reads tables with olefile, which cannot add streams, and writes them through the
Windows structured-storage API (pywin32). This module writes the whole compound file instead: every storage and stream of the source
table, read with olefile, with the patcher's changes applied (GameData, the signature MAC, the new GameItem streams, the replaced and the
dropped streams), as a version 3 compound file (512-byte sectors, small streams in the mini stream, the directory as red-black trees).
The streams the patcher does not change are copied byte for byte, so VPX reads the same table, and the signature is the patcher's own.

write_patched() has the arguments and the result of vpxfile.write_patched; frame_patcher.py puts it in its place.
"""
import struct

import olefile

SECTOR = 512
MINI_SECTOR = 64
MINI_CUTOFF = 4096
ENTRIES_PER_SECTOR = SECTOR // 4
DIFAT_IN_HEADER = 109

FREESECT = 0xFFFFFFFF
ENDOFCHAIN = 0xFFFFFFFE
FATSECT = 0xFFFFFFFD
DIFSECT = 0xFFFFFFFC
NOSTREAM = 0xFFFFFFFF

STORAGE, STREAM, ROOT = 1, 2, 5
RED, BLACK = 0, 1


class Node:
    """A storage or a stream of the file."""

    def __init__(self, name, kind, data=None, clsid=b"\0" * 16, state=0, created=0, modified=0):
        self.name = name
        self.kind = kind
        self.data = data            # a stream's bytes
        self.children = []          # a storage's nodes
        self.clsid = clsid
        self.state = state
        self.created = created
        self.modified = modified

    def child(self, name):
        lower = name.lower()
        return next((c for c in self.children if c.name.lower() == lower), None)

    def set_stream(self, name, data):
        node = self.child(name)
        if node is None:
            node = Node(name, STREAM)
            self.children.append(node)
        node.data = bytes(data)

    def remove(self, name):
        self.children = [c for c in self.children if c.name.lower() != name.lower()]


def _clsid_bytes(text):
    """olefile's CLSID string (8-4-4-4-12 hex digits, or '') back to its 16 bytes."""
    if not text:
        return b"\0" * 16
    digits = text.replace("-", "")
    return struct.pack("<IHH", int(digits[0:8], 16), int(digits[8:12], 16), int(digits[12:16], 16)) + bytes.fromhex(digits[16:32])


def read_tree(ole):
    """The storages and streams of an open olefile.OleFileIO, with their data."""
    def build(entry, path):
        kind = {olefile.STGTY_ROOT: ROOT, olefile.STGTY_STORAGE: STORAGE}.get(entry.entry_type, STREAM)
        node = Node(entry.name, kind, clsid=_clsid_bytes(entry.clsid), state=entry.dwUserFlags or 0,
                    created=entry.createTime or 0, modified=entry.modifyTime or 0)
        if kind == STREAM:
            node.data = ole.openstream(path).read()
        else:
            for kid in entry.kids:
                node.children.append(build(kid, path + [kid.name]))
        return node
    return build(ole.root, [])


def _less(a, b):
    """The order of the names in a storage: the shorter first, then by upper case (the compound file rule)."""
    if len(a) != len(b):
        return len(a) < len(b)
    return a.upper() < b.upper()


def _sorted_names(nodes):
    import functools
    return sorted(nodes, key=functools.cmp_to_key(lambda x, y: -1 if _less(x.name, y.name) else (1 if _less(y.name, x.name) else 0)))


def write_tree(root, path):
    """Writes the tree as a compound file."""
    # The directory: the root first, then each storage's children, as a balanced binary tree by name. Its deepest level is red when it
    # is not full, so that every path has as many black nodes (a red-black tree, as the format asks); nulls are only on the last two levels.
    entries = []                    # [node, left, right, child, color]

    def add(node):
        entries.append([node, NOSTREAM, NOSTREAM, NOSTREAM, BLACK])
        return len(entries) - 1

    def place(storage_index):
        node = entries[storage_index][0]
        children = _sorted_names(node.children)
        if not children:
            return
        ids = [add(c) for c in children]
        height = len(children).bit_length()  # the levels of a balanced tree of n nodes: floor(log2(n)) + 1

        def build(low, high, depth):
            if low > high:
                return NOSTREAM
            mid = (low + high + 1) // 2
            index = ids[mid]
            entries[index][1] = build(low, mid - 1, depth + 1)
            entries[index][2] = build(mid + 1, high, depth + 1)
            entries[index][4] = RED if depth == height - 1 and depth > 0 else BLACK
            return index
        entries[storage_index][3] = build(0, len(ids) - 1, 0)
        for index, child in zip(ids, children):
            if child.kind != STREAM:
                place(index)

    place(add(root))

    # The small streams go to the mini stream, in 64-byte mini sectors chained by the mini FAT
    mini_stream = bytearray()
    mini_fat = []
    start = {}                      # entry index -> its first (mini) sector
    big = []                        # entry indexes of the streams in sectors of their own
    for index, (node, *_rest) in enumerate(entries):
        if node.kind != STREAM:
            continue
        size = len(node.data)
        if size == 0:
            start[index] = ENDOFCHAIN
        elif size < MINI_CUTOFF:
            first = len(mini_stream) // MINI_SECTOR
            count = (size + MINI_SECTOR - 1) // MINI_SECTOR
            mini_fat += [first + i + 1 for i in range(count - 1)] + [ENDOFCHAIN]
            mini_stream += node.data + b"\0" * (count * MINI_SECTOR - size)
            start[index] = first
        else:
            big.append(index)

    def sectors(size):
        return (size + SECTOR - 1) // SECTOR

    directory_sectors = sectors(len(entries) * 128)
    mini_fat_sectors = sectors(len(mini_fat) * 4)
    mini_stream_sectors = sectors(len(mini_stream))
    data_sectors = directory_sectors + mini_fat_sectors + mini_stream_sectors + sum(sectors(len(entries[i][0].data)) for i in big)

    # FAT sectors, and DIFAT sectors for the FAT sectors past the 109 of the header, cover themselves too
    fat_sectors = difat_sectors = 0
    while True:
        need = (data_sectors + fat_sectors + difat_sectors + ENTRIES_PER_SECTOR - 1) // ENTRIES_PER_SECTOR
        need_difat = max(0, need - DIFAT_IN_HEADER + ENTRIES_PER_SECTOR - 2) // (ENTRIES_PER_SECTOR - 1) if need > DIFAT_IN_HEADER else 0
        if need == fat_sectors and need_difat == difat_sectors:
            break
        fat_sectors, difat_sectors = need, need_difat

    # The layout: FAT, DIFAT, directory, mini FAT, mini stream, then the large streams
    fat = []
    fat += [FATSECT] * fat_sectors
    fat += [DIFSECT] * difat_sectors
    next_sector = fat_sectors + difat_sectors

    def chain(count):
        nonlocal next_sector
        if count == 0:
            return ENDOFCHAIN
        first = next_sector
        fat.extend([first + i + 1 for i in range(count - 1)] + [ENDOFCHAIN])
        next_sector += count
        return first

    directory_start = chain(directory_sectors)
    mini_fat_start = chain(mini_fat_sectors)
    mini_stream_start = chain(mini_stream_sectors)
    for index in big:
        start[index] = chain(sectors(len(entries[index][0].data)))
    fat += [FREESECT] * (fat_sectors * ENTRIES_PER_SECTOR - len(fat))

    fat_ids = list(range(fat_sectors))
    header_difat = fat_ids[:DIFAT_IN_HEADER] + [FREESECT] * (DIFAT_IN_HEADER - min(fat_sectors, DIFAT_IN_HEADER))
    header = (b"\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1" + b"\0" * 16
              + struct.pack("<HHHHH", 0x3E, 3, 0xFFFE, 9, 6) + b"\0" * 6
              + struct.pack("<IIIIIIIII", 0, fat_sectors, directory_start, 0, MINI_CUTOFF,
                            mini_fat_start if mini_fat_sectors else ENDOFCHAIN, mini_fat_sectors,
                            fat_sectors + 0 if difat_sectors else ENDOFCHAIN, difat_sectors)
              + struct.pack("<109I", *header_difat))
    assert len(header) == SECTOR

    def entry_bytes(index):
        if index >= len(entries):
            return b"\0" * 64 + struct.pack("<HBBIII", 0, 0, 0, NOSTREAM, NOSTREAM, NOSTREAM) + b"\0" * 16 + struct.pack("<IQQIQ", 0, 0, 0, 0, 0)
        node, left, right, child, color = entries[index]
        name = node.name.encode("utf-16-le")[:62]
        if node.kind == ROOT:
            first, size = (mini_stream_start, len(mini_stream)) if mini_stream else (ENDOFCHAIN, 0)
        elif node.kind == STREAM:
            first, size = start[index], len(node.data)
        else:
            first, size = 0, 0
        return (name + b"\0" * (64 - len(name)) + struct.pack("<HBB", len(name) + 2, node.kind, color)
                + struct.pack("<III", left, right, child) + node.clsid
                + struct.pack("<IQQIQ", node.state, node.created, node.modified, first, size))

    def pad(data):
        return data + b"\0" * (-len(data) % SECTOR)

    with open(path, "wb") as f:
        f.write(header)
        for i in range(fat_sectors):
            f.write(struct.pack("<%dI" % ENTRIES_PER_SECTOR, *fat[i * ENTRIES_PER_SECTOR:(i + 1) * ENTRIES_PER_SECTOR]))
        rest = fat_ids[DIFAT_IN_HEADER:]
        for i in range(difat_sectors):
            ids = rest[i * (ENTRIES_PER_SECTOR - 1):(i + 1) * (ENTRIES_PER_SECTOR - 1)]
            ids += [FREESECT] * (ENTRIES_PER_SECTOR - 1 - len(ids))
            following = fat_sectors + i + 1 if i + 1 < difat_sectors else ENDOFCHAIN
            f.write(struct.pack("<%dI" % ENTRIES_PER_SECTOR, *(ids + [following])))
        f.write(b"".join(entry_bytes(i) for i in range(directory_sectors * SECTOR // 128)))
        if mini_fat_sectors:
            f.write(pad(struct.pack("<%dI" % len(mini_fat), *mini_fat)
                        + struct.pack("<I", FREESECT) * (mini_fat_sectors * ENTRIES_PER_SECTOR - len(mini_fat))))
        if mini_stream_sectors:
            f.write(pad(bytes(mini_stream)))
        for index in big:
            f.write(pad(entries[index][0].data))


def write_patched(src, dst, gamedata=None, new_items=(), script=None, streams=None, drop=()):
    """vpxfile.write_patched without Windows: the same changes and signature, the whole file written by write_tree."""
    import vpxfile
    table = vpxfile.VpxTable(src)
    gd = table.gamedata if gamedata is None else gamedata
    if script is not None:
        gd = vpxfile.with_script(gd, script)
    n0 = table.item_count()
    if new_items:
        gd = vpxfile.with_item_count(gd, n0 + len(new_items))
    mac = table.digest(gd)
    try:
        root = read_tree(table.ole)
    finally:
        table.ole.close()
    game = root.child("GameStg")
    if game is None:
        raise ValueError("the table has no GameStg storage")
    game.set_stream("GameData", gd)
    game.set_stream("MAC", mac)
    for i, item in enumerate(new_items):
        game.set_stream("GameItem%d" % (n0 + i), item)
    for name, data in sorted((streams or {}).items()):
        game.set_stream(name, data)
    for name in drop:
        game.remove(name)
    write_tree(root, dst)
    return mac

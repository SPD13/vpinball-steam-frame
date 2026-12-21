"""vpmu-patcher on the Steam Frame (and any system with Python 3.9 or later), run by VPX's web server (steamframe/TableConverter.h).

vpmu-patcher (github.com/stenou/vpmu-patcher, MIT) converts Visual Pinball X tables to run the real game on VPMU. Its source ships
unchanged beside this file (vpmu_patcher/, maps/, its LICENSE), with olefile (BSD), and two stand-ins for what only exists on Windows:
- Crypto/Hash/MD2.py, a pure Python MD2 for `from Crypto.Hash import MD2` (pycryptodome), which signs the tables;
- frame_cfb.py, which writes the whole table file, in place of vpxfile.write_patched (the Windows structured-storage API).

    python3 frame_patcher.py scan <tables.json>      one JSON line per table of the list (a JSON array of paths): what the patcher would do
    python3 frame_patcher.py convert <table> [vpmu-patcher's options]     vpmu-patcher's own command line, writing VPMU's new start
                                                                           of a script (see OLD_START)

The scan asks the patcher's own rules, without writing anything nor needing a ROM set:
- "vpmu": the table is made for VPMU already (it creates VPMU.Controller, was patched by vpmu-patcher, or loads spike2.vbs and the patch
  has nothing to change);
- "patch": a table built on spike2.vbs or cgc.vbs, which a script patch moves to VPMU (script.patch);
- "remake": a Williams table built on WPC.VBS (Attack From Mars, Cactus Canyon, Medieval Madness, Monster Bash, FunHouse), which the
  same patch moves to Chicago Gaming's or Pedretti Gaming's remake: another game, which needs that remake's set;
- "map": a table with no ROM that one of the patcher's maps fits (a tribute of a SPIKE 2 game): converted with the set the map names;
- "none": nothing to convert, with the patcher's reason; "error": the table could not be read.
"""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def setup():
    """The stand-ins first on the path, then the patcher (whose package adds its upstream folder), with frame_cfb as its writer."""
    sys.path.insert(0, HERE)
    import vpmu_patcher  # noqa: F401  (puts upstream/ on the path)
    import vpxfile
    import frame_cfb
    vpxfile.write_patched = frame_cfb.write_patched


LOAD = re.compile(r'\bLoadVPM(?:ALT)?\s*\(?\s*"[^"]*"\s*,\s*"([^"]+\.vbs)"', re.I)
VPMU = re.compile(r'CreateObject\s*\(\s*"VPMU\.Controller"', re.I)

# VPMU's start of a table's script since VPMU 1.2.16: make VPMU's controller and name the game, on one line, after controller.vbs.
# Naming the game adds the system script (spike2.vbs, cgc.vbs), which the plugin holds, to the table's script, then does the rest of
# controller.vbs's LoadVPMALT (the table's options, B2S.Server beside VPMU for the backglass and DOF). vpmu-patcher 0.2.12 still writes
# the older start, LoadVPMALT "", "spike2.vbs", 3.61: it runs through the small spike2.vbs VPMU leaves in VPX's scripts folder, and VPMU
# shows a notice on the playfield each time the game starts ("This table's script is out of date for this version of VPMU").
OLD_START = re.compile(r'^(?P<indent>[ \t]*)(?:Call[ \t]+)?LoadVPMALT[ \t]*\(?[ \t]*"[^"\r\n]*"[ \t]*,[ \t]*"(?:spike2|cgc)\.vbs"'
                       r'[ \t]*,[ \t]*[0-9.]+[ \t]*\)?(?P<rest>[ \t]*(?:\'[^\r\n]*)?)(?=\r?$)', re.I | re.M)
NEW_START = 'Set Controller = CreateObject("VPMU.Controller") : Controller.GameName = cGameName'
NEW_START_CHANGE = "start VPMU's controller and name the game (VPMU 1.2.16's start of a script), in place of loading %s"
# A table that carries its own copy of controller.vbs's loader subs may have an older LoadController(TableType): VPMU calls
# LoadController "VPMALT", "", "", 0, which that one refuses (wrong number of arguments, under On Error Resume Next), so B2S.Server
# would not start. The new start calls it then, as the table's LoadVPMALT did; LoadVPinMAME in it does nothing by then (VPMU's).
OWN_LOAD_CONTROLLER = re.compile(r'^[ \t]*(?:Public[ \t]+|Private[ \t]+)?Sub[ \t]+LoadController[ \t]*\([ \t]*\w+[ \t]*\)', re.I | re.M)


def new_start(text):
    """The script with VPMU's new start in place of the older one, and the system script it loaded ("" when none)."""
    loaded = [m[0] for m in OLD_START.finditer(text)]
    if not loaded:
        return text, ""
    system = re.search(r'"((?:spike2|cgc)\.vbs)"', loaded[0], re.I)[1].lower()
    start = NEW_START + (' : LoadController "VPMALT"' if OWN_LOAD_CONTROLLER.search(text) else "")
    return OLD_START.sub(lambda m: m["indent"] + start + m["rest"], text), system


def convert_to_new_start():
    """vpmu-patcher's results, as its command line takes them from its modules, with VPMU's new start (see OLD_START)."""
    from vpmu_patcher import convert, godzilla, script

    patch = script.patch

    def patch_new_start(*args, **kwargs):
        patched = patch(*args, **kwargs)
        patched.script, system = new_start(patched.script)
        if system:
            patched.changes.append(NEW_START_CHANGE % system)
        return patched
    script.patch = patch_new_start

    for engine in (convert, godzilla):
        class Conversion(engine.Conversion):
            def __init__(self, *args, **kwargs):
                super().__init__(*args, **kwargs)
                self.script, system = new_start(self.script)
                if system:
                    print("  * " + NEW_START_CHANGE % system)
        engine.Conversion = Conversion


def read_script(path):
    """The script VPX runs: the .vbs beside the table when there is one, else the table's own."""
    from vpmu_patcher import table
    sidecar = os.path.splitext(path)[0] + ".vbs"
    if os.path.isfile(sidecar):
        with open(sidecar, "rb") as f:
            return table.decode_script(f.read())[0].lstrip("﻿")
    import olefile
    import vpxfile
    with olefile.OleFileIO(path) as ole:
        gamedata = ole.openstream("GameStg/GameData").read()
    for tag, payload, _ in vpxfile.biff_records(gamedata):
        if tag == "CODE":
            return table.decode_script(payload[4:])[0]
    raise ValueError("the table has no script")


def scan_one(path):
    from vpmu_patcher import convert, script
    result = {"path": path}
    try:
        text = read_script(path)
    except Exception as e:  # noqa: BLE001  (any unreadable table is reported, the scan goes on)
        result.update(kind="error", reason="cannot read the table: %s" % e)
        return result
    code = [script.split_comment(line)[0] for line in text.replace("\r\n", "\n").split("\n")]
    if any(VPMU.search(line) for line in code) or script.MARK in text or convert.MARKER in text:
        result.update(kind="vpmu", set=(script.Script(text).capture(r'\bcGameName\s*=\s*"([^"]*)"') or "").lower())
        return result
    try:
        patched = script.patch(text, None, False)
        system = next((m[1].lower() for m in map(LOAD.search, code) if m), "")
        if not patched.changes:
            result.update(kind="vpmu", set=patched.set)
        else:
            result.update(kind="remake" if system == "wpc.vbs" else "patch", system=system, set=patched.set,
                          changes=patched.changes, warnings=patched.warnings)
    except script.Refused as refused:
        try:
            map_path = convert.find_map(text)
        except convert.ConvertError as e:
            map_path, refused = None, e
        if map_path:
            m = convert.load_map(map_path)
            result.update(kind="map", map=os.path.basename(map_path), set=(convert.default_set(m) or "").lower(),
                          title=m.get("title", ""))
        else:
            result.update(kind="none", reason=str(refused))
    return result


def scan(list_path):
    with open(list_path, encoding="utf-8") as f:
        paths = json.load(f)
    for path in paths:
        print(json.dumps(scan_one(path)), flush=True)
    return 0


def main(argv):
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(errors="replace", line_buffering=True)
    setup()
    if argv[:1] == ["scan"] and len(argv) == 2:
        return scan(argv[1])
    if argv[:1] == ["convert"]:
        convert_to_new_start()
        from vpmu_patcher import cli
        return cli.main(argv[1:])
    print("usage: frame_patcher.py scan <tables.json> | convert <table> [options]", file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

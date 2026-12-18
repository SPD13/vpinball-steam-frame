#!/usr/bin/env python3
"""spike2_frame_sidecar.py - Steam Frame wrapper around spike2-vpx's padsidecar.py.

Keeps spike2-vpx unmodified while adapting two Steam Frame / aarch64 specifics:
  1. Points native_session.LINUX_RUNTIME to <plugin_dir>/engine/s2v-engine
     (headless Turnip Adreno 750 EGL, spatial audio FIFO, no fuse2fs/X11 required).
  2. Allows pre-extracted titles in $PAD_ROOT/games/<game> (e.g. ~/Spike2Vpx/
     spike2root/games/<title>) to launch without needing a duplicate 8-16 GB .raw
     card image or debugfs on the Steam Frame, while still supporting .raw cards
     unchanged if configured via `padvpx.py card` / `library`.
"""
from dataclasses import asdict
from hashlib import file_digest, sha256
import json
import os
from pathlib import Path
import re
import shutil
import sys
from tempfile import TemporaryDirectory

PLUGIN_DIR = Path(os.environ.get("SPIKE2_PLUGIN_DIR") or Path(__file__).resolve().parent)
RIG = Path(os.environ["SPIKE2_VPX_RIG"]).resolve()
VPX_DIR = RIG / "vpx"

for p in (str(VPX_DIR), str(RIG)):
    if p not in sys.path:
        sys.path.insert(0, p)

os.environ.setdefault("PAD_VPX_NATIVE", "1")
if os.environ.get("PAD_NATIVE_LCD"):
    os.environ.setdefault("PAD_VPX_LCD", os.environ["PAD_NATIVE_LCD"])


def _find_extracted_game(title):
    import padlaunch

    game = padlaunch.game_for(title)
    candidates = []
    if os.environ.get("PAD_ROOT"):
        candidates.append(Path(os.environ["PAD_ROOT"]) / "games" / game)
    if os.environ.get("PAD_HOME"):
        candidates.append(Path(os.environ["PAD_HOME"]) / "spike2root" / "games" / game)
    candidates.append(RIG.parent / "spike2root" / "games" / game)
    candidates.append(Path.home() / "Spike2Vpx" / "spike2root" / "games" / game)
    candidates.append(Path.home() / ".local" / "share" / "VPinballX" / "spike2" / "spike2root" / "games" / game)
    candidates.append(Path.home() / "spike2root" / "games" / game)
    for cand in candidates:
        if (cand / "game").is_file():
            return str(cand.resolve())
    return None


def _dir_identity(game_dir):
    elf = game_dir / "game"
    info = elf.stat()
    hex_names = sorted(
        name for name in os.listdir(game_dir)
        if re.fullmatch(r"[A-Za-z0-9_-]+\.hex", name)
    )
    return ["extracted-dir", str(game_dir), info.st_size, info.st_mtime_ns, hex_names]


def _derive_from_extracted_dir(card_dir, title, cache=None, *, cancelled=None):
    import devicexy
    import native_card
    import nbdir
    import padlaunch

    game = padlaunch.game_for(title)
    if not padlaunch.table_map(title) or not re.fullmatch(r"[A-Za-z0-9_-]+", game):
        raise ValueError(f"No SPIKE 2 VPX table map was found for {title}.")

    elf = card_dir / "game"
    if not elf.is_file():
        raise ValueError(f"Extracted SPIKE 2 directory {card_dir} has no 'game' binary.")

    identity = _dir_identity(card_dir)
    saved = None
    if cache is not None:
        cache = Path(cache)
        key = sha256(json.dumps([native_card.PROFILE_SCHEMA, nbdir.HEADER, identity, game],
                                ensure_ascii=True).encode()).hexdigest()
        saved = cache / (key + ".json")
        try:
            cached = json.loads(saved.read_text(encoding="utf-8"))
            if isinstance(cached, dict) and isinstance(cached.get("device_table"), str):
                cached.pop("switch_table", None)
                profile = native_card.CardProfile(**cached)
                if (isinstance(profile.node_identities, str) and profile.node_identities
                        and isinstance(profile.env, dict) and profile.env.get("PAD_NB_IDENT")):
                    return profile
        except (OSError, ValueError, TypeError):
            pass

    native_card._check_cancelled(cancelled)
    with elf.open("rb") as stream:
        header = stream.read(20)
        if header[:6] != b"\x7fELF\x01\x01" or header[18:20] != b"\x28\x00":
            raise ValueError(f"The game executable for {game} is not a 32-bit ARM ELF.")
        stream.seek(0)
        digest = file_digest(stream, "sha256").hexdigest()

    with TemporaryDirectory(prefix="spike2-extracted-") as folder:
        hexdir = Path(folder) / "firmware"
        hexdir.mkdir()
        for entry in card_dir.iterdir():
            if entry.is_file() and re.fullmatch(r"[A-Za-z0-9_-]+\.hex", entry.name):
                target = hexdir / entry.name
                if entry.name.startswith("magsensornode-"):
                    shutil.copyfile(entry, target)
                else:
                    target.touch()
        env, nodes, boot_switches, fallback_switch_table = native_card._analysis(
            elf, game, hexdir, cancelled=cancelled
        )
        native_card._check_cancelled(cancelled)
        guarded_adjustments = native_card._guarded_adjustments(elf)
        native_card._check_cancelled(cancelled)
        try:
            devices = devicexy.build(game, elf_path=elf)
            device_table = devicexy.text(game, devices, None, devicexy.PF_W, devicexy.PF_H, elf)
        except (OSError, ValueError, IndexError, AssertionError, SystemExit) as exc:
            padlaunch.log(f"Could not derive cabinet devices for {game}: {exc}")
            device_table = ""
        native_card._check_cancelled(cancelled)

    profile = native_card.CardProfile(
        game, 2, 1, 3, "/" + game, digest, env, nodes, False,
        boot_switches, guarded_adjustments, fallback_switch_table, device_table,
    )
    if saved is not None and nodes:
        native_card._write_json(saved, asdict(profile))
    return profile


def _install_hooks():
    import native_card
    import native_session

    engine_dir = PLUGIN_DIR / "engine"
    if (engine_dir / "s2v-engine").is_file():
        native_session.LINUX_RUNTIME = engine_dir

    orig_registered_card = native_session.registered_card

    def registered_card_or_extracted(title):
        card = orig_registered_card(title)
        if card and Path(card).exists():
            return card
        return _find_extracted_game(title)

    native_session.registered_card = registered_card_or_extracted

    orig_derive_profile = native_card.derive_profile

    def derive_profile_or_extracted(runtime, card, title, cache=None, *, cancelled=None):
        p = Path(card).resolve()
        if p.is_dir():
            return _derive_from_extracted_dir(p, title, cache=cache, cancelled=cancelled)
        return orig_derive_profile(runtime, card, title, cache=cache, cancelled=cancelled)

    native_card.derive_profile = derive_profile_or_extracted


def main():
    _install_hooks()
    import padsidecar
    padsidecar.main()


if __name__ == "__main__":
    main()

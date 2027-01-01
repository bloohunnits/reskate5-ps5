#!/usr/bin/env python3
"""ReSkate 5: puts YOUR OWN copy of the game on your PS5, next to the ReSkate 5 app.

  python3 install.py --game "/path/to/your ReSkate game folder" --ps5 PS5-ADDRESS

The game folder is the one that holds Skate.exe and ReSkate.dll (a working ReSkate setup on a computer).
Nothing of the game is in this kit; it comes from your folder and goes only to your PS5, over FTP.
--dry-run lists what would be sent and sends nothing. Running it again sends only what is missing.
"""
import argparse, ftplib, hashlib, os, re, shutil, sys, tempfile

KNOWN_RESKATE = "1dcafae1f35c9b5d5e0790784deade3cd101a6d5a76a94864f3c3d438678dd98"   # ReSkate.dll 20261215, the version the memory savings were checked against
DEST = "/data/prospero-win/prefixes/reskate/drive_c/Games/ReSkate"
SKIP_DIRS = {"logs", ".reskate", ".reskate-official", ".reskate-builtin", ".reskate-download"}
HERE = os.path.dirname(os.path.abspath(__file__))
# Memory settings written into the player's own two script files: replay MB, model KB, model headroom KB, texture KB.
REPLAY_MB, MESH_KB, MESH_HEAD_KB, TEXTURE_KB = 200, 413344, 16384, 641040
# The app's own settings for this game on the PS5 (screen size, graphics memory told to the game).
SETTINGS = "/data/prospero-win/prefixes/reskate/pc5/controls.txt"
SETTINGS_FILE = "pc5-controls.txt"
SETTINGS_KEYS = {"video_memory": "5gb", "resolution": "1440p"}   # 5 GB: large custom maps need it; 1440p: what was tested


def settings_text(old):
    """The settings to write: the kit's tested file on a fresh PS5, else the player's own with the two keys set."""
    if not old:
        return open(os.path.join(HERE, "game-files", SETTINGS_FILE), encoding="utf-8").read()
    out, seen = [], set()
    for line in old.splitlines():
        key = line.split("=")[0].strip()
        if key in SETTINGS_KEYS and not line.lstrip().startswith("#"):
            line = f"{key} = {SETTINGS_KEYS[key]}"; seen.add(key)
        out.append(line)
    out += [f"{k} = {v}" for k, v in SETTINGS_KEYS.items() if k not in seen]
    return "\n".join(out) + "\n"


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def edited_scripts(game, out):
    """Copies the game's two settings scripts to `out` with the PS5 memory sizes. Returns {relative path: local file}."""
    made = {}
    base = "scripts/Game/Licensee"
    win = os.path.join(game, base, "DefaultSettings/Platform/Win32.lua")
    gfx = os.path.join(game, base, "QualitySettings/GraphicsPC.lua")
    if not (os.path.isfile(win) and os.path.isfile(gfx)):
        print("note: the game's settings scripts were not found; the PS5 memory sizes are left out")
        return made
    s = open(win, newline="").read()
    nl = "\r\n" if "\r\n" in s else "\n"
    key = "\tReplay.RamDisk true // no writing the replay buffer to disk on windows" + nl
    if s.count(key) == 1 and "Replay.BufferSizeInMB" not in s:
        s = s.replace(key, key + f"\t// Port: smaller replay memory (the game's own is 800 MB){nl}\tReplay.BufferSizeInMB {REPLAY_MB}{nl}")
    p = os.path.join(out, "Win32.lua"); open(p, "w", newline="").write(s)
    made[base + "/DefaultSettings/Platform/Win32.lua"] = p
    s = open(gfx, newline="").read()
    s = re.sub(r"MeshStreaming\.PoolSize \d+", f"MeshStreaming.PoolSize {MESH_KB}", s)
    s = re.sub(r"MeshStreaming\.PoolHeadroomSize \d+", f"MeshStreaming.PoolHeadroomSize {MESH_HEAD_KB}", s)
    s = re.sub(r"TextureStreaming\.PoolSize \d+", f"TextureStreaming.PoolSize {TEXTURE_KB}", s)
    p = os.path.join(out, "GraphicsPC.lua"); open(p, "w", newline="").write(s)
    made[base + "/QualitySettings/GraphicsPC.lua"] = p
    return made


def plan(game, tmp):
    """Every file to send: [(path on the PS5 under DEST, local file)]. The kit's own files go last and win."""
    files = {}
    for root, dirs, names in os.walk(game):
        dirs[:] = [d for d in dirs if d not in SKIP_DIRS]
        for n in names:
            if n.startswith(".") or n.endswith(".orig"):
                continue
            local = os.path.join(root, n)
            files[os.path.relpath(local, game).replace(os.sep, "/")] = local
    files.update(edited_scripts(game, tmp))
    kit = os.path.join(HERE, "game-files")
    for n in os.listdir(kit):
        if n != SETTINGS_FILE:
            files[n] = os.path.join(kit, n)
    return sorted(files.items())


class Ftp:
    def __init__(self, host, port):
        self.f = ftplib.FTP(); self.f.connect(host, port, timeout=30); self.f.login(); self.made = set()

    def mkdirs(self, path):
        at = ""
        for part in path.strip("/").split("/"):
            at += "/" + part
            if at in self.made:
                continue
            try:
                self.f.mkd(at)
            except ftplib.error_perm:
                pass  # there already
            self.made.add(at)

    def size(self, path):
        try:
            self.f.voidcmd("TYPE I"); return self.f.size(path)
        except ftplib.all_errors:
            return None

    def text(self, path):
        buf = []
        try:
            self.f.retrbinary("RETR " + path, buf.append)
        except ftplib.all_errors:
            return None
        return b"".join(buf).decode("utf-8", "replace")

    def put_text(self, text, path):
        import io
        self.mkdirs(os.path.dirname(path)); self.f.storbinary("STOR " + path, io.BytesIO(text.encode("utf-8")))

    def put(self, local, path):
        with open(local, "rb") as f:
            self.f.storbinary("STOR " + path, f, blocksize=1 << 20)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--game", required=True); a.add_argument("--ps5"); a.add_argument("--port", type=int, default=2121)
    a.add_argument("--dry-run", action="store_true")
    a.add_argument("--keep-settings", action="store_true", help="leave the app's screen and graphics memory settings on the PS5 as they are")
    o = a.parse_args()
    game = os.path.abspath(os.path.expanduser(o.game))
    for need in ("Skate.exe", "ReSkate.dll"):
        if not os.path.isfile(os.path.join(game, need)):
            sys.exit(f"{need} is not in {game}. Point --game at the folder of a working ReSkate setup.")
    if sha256(os.path.join(game, "ReSkate.dll")) != KNOWN_RESKATE:
        print("note: this is not ReSkate 20261215. It should still start; the memory savings switch themselves off on other versions.")
    tmp = tempfile.mkdtemp(prefix="reskate-ps5-")
    try:
        files = plan(game, tmp)
        total = sum(os.path.getsize(l) for _, l in files)
        print(f"{len(files)} files, {total / 1e9:.1f} GB, to {DEST}")
        if o.dry_run:
            for rel, local in files:
                print(f"  {os.path.getsize(local):>12}  {rel}")
            if not o.keep_settings:
                print(f"  and the app's settings at {SETTINGS}: " + ", ".join(f"{k} = {v}" for k, v in SETTINGS_KEYS.items()))
            return
        if not o.ps5:
            sys.exit("--ps5 <address of your PS5> is needed (or --dry-run).")
        ftp = Ftp(o.ps5, o.port); sent = skipped = 0
        kit = {n for n in os.listdir(os.path.join(HERE, "game-files"))}
        for i, (rel, local) in enumerate(files, 1):
            path = DEST + "/" + rel; want = os.path.getsize(local)
            ftp.mkdirs(os.path.dirname(path))
            # Same size already there: kept, except the small files this kit owns, which are always sent.
            if rel not in kit and not rel.endswith(".lua") and ftp.size(path) == want:
                skipped += 1; continue
            ftp.put(local, path)
            if ftp.size(path) not in (want, None):
                sys.exit(f"{rel} arrived with the wrong size. Run the same command again.")
            sent += 1
            if i % 50 == 0 or want > (200 << 20):
                print(f"  {i} of {len(files)}")
        if not o.keep_settings:
            old = ftp.text(SETTINGS); new = settings_text(old)
            if new != old:
                ftp.put_text(new, SETTINGS)
                if ftp.text(SETTINGS) != new:
                    sys.exit("The app's settings file did not arrive right. Run the same command again.")
            print("settings: " + ("already right" if new == old else "written (new file)" if not old else "updated") + " (" + ", ".join(f"{k} = {v}" for k, v in SETTINGS_KEYS.items()) + ")")
        print(f"done: {sent} sent, {skipped} already there. Start ReSkate 5 from the PS5 home screen.")
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    main()

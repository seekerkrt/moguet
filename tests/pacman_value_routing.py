"""Observe delegated argv and RPCs with isolated pacman metadata and recording stubs."""
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, HTTPServer
from urllib.parse import urlsplit, parse_qs

DEFAULT = ["default-alpha", "default-beta"]
ALT = ["alternate-foreign"]
STUB = r'''#!/usr/bin/python3 -I
import json, os, sys
from pathlib import Path
command = Path(sys.argv[0]).name
args = sys.argv[1:]
log = {"cmd": command, "args": args}
if command == "pacman-conf":
    directory = Path(os.environ["SIMULATED_DEFAULT"])
    if args == ["--verbose", "RootDir", "DBPath"]:
        log["reply"] = f"RootDir = {directory}\nDBPath = {directory}/var/lib/pacman\n"
    elif args == ["--repo-list"]:
        log["reply"] = "core\n"
    elif args == ["--repo", "core", "Usage"]:
        log["reply"] = "All\n"
with open(os.environ["EVENTS"], "a") as f:
    print(json.dumps(log), file=f)
if command == "pacman-conf" and "reply" in log:
    print(log["reply"], end="")
    sys.exit(0)
if command in ("pacman", "sudo"):
    if command == "sudo" and args[:1] != ["pacman"]:
        sys.exit(126)
    status = int(os.environ["RESULT_" + command.upper()])
    if status == 0:
        print("fixture-official-match")
    sys.exit(status)
sys.exit(125)
'''

def create(path, text, mode=0o600):
    path.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
    with path.open("x") as f:
        f.write(text)
    path.chmod(mode)

def schema(name):
    return f"%NAME%\n{name}\n\n%VERSION%\n1-1\n\n%BASE%\n{name}\n\n%ARCH%\nany\n\n%REASON%\n0\n\n%DESC%\nfixture\n\n"

def database(root, names):
    db = root / "var/lib/pacman"
    create(db / "local/ALPM_DB_VERSION", "9\n")
    for name in [*names, "filesystem"]:
        create(db / f"local/{name}-1-1/desc", schema(name))
    (db / "sync").mkdir()
    with tarfile.open(db / "sync/core.db", "x") as tar:
        content = (schema("filesystem") + "%FILENAME%\nfilesystem-1-1-any.pkg.tar\n\n%CSIZE%\n1\n\n%ISIZE%\n1\n\n").encode()
        info = tarfile.TarInfo("filesystem-1-1/desc")
        info.size = len(content)
        tar.addfile(info, io.BytesIO(content))
    create(root / "etc/pacman.conf", f"[options]\nRootDir = {root}\nDBPath = {db}\nArchitecture = x86_64\n[core]\nServer = file:///unreachable\n")

def payload(names, kind="search"):
    return dict(type=kind, version=5, resultcount=len(names), results=[
        dict(Name=n, PackageBase=n, Version="2-1", Maintainer="fixture") for n in names])

class Rpc(BaseHTTPRequestHandler):
    def do_GET(self):
        query = parse_qs(urlsplit(self.path).query)
        names = query.get("arg[]", [])
        self.server.requests.append(names)
        self.send_response(200)
        self.end_headers()
        self.wfile.write(json.dumps(payload(names, "multiinfo") if names else payload(["hit"])).encode())


def check(argv, status, delegate=None, requests=(), default="D"):
    events.write_text("")
    server.requests = []
    result = subprocess.run([binary, *argv], cwd=root, stdin=subprocess.DEVNULL,
                            env=dict(env, SIMULATED_DEFAULT=root / default),
                            capture_output=True, timeout=10)
    records = [json.loads(line) for line in events.read_text().splitlines()]
    calls = [(r["cmd"], r["args"]) for r in records if r["cmd"] != "pacman-conf"]
    expected = [] if not delegate else [(delegate, (["pacman"] if delegate == "sudo" else []) + argv)]
    assert (result.returncode, calls, server.requests) == (status, expected, list(requests)), (
        argv, result, records, server.requests)
    if not delegate and not requests:
        assert not records and result.stderr, (argv, result, records)


binary = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as temp, HTTPServer(("127.0.0.1", 0), Rpc) as server:
    root = Path(temp)
    for directory in ("config", "state", "cache"):
        (root / directory).mkdir(mode=0o700)
    events = root / "events"
    for name in ("pacman-conf", "pacman", "sudo", "git", "makepkg"):
        create(root / "bin" / name, STUB, 0o700)
    database(root / "D", DEFAULT)
    database(root / "A", ALT)
    env = dict(HOME=root, XDG_CONFIG_HOME=root / "config", XDG_STATE_HOME=root / "state",
               XDG_CACHE_HOME=root / "cache", LC_ALL="C", PATH=root / "bin", EVENTS=events,
               RESULT_PACMAN="37", RESULT_SUDO="43", MOGUET_TEST_COMMAND_LOG=root / "commands",
               MOGUET_TEST_AUR_RPC_BASE_URL=f"http://127.0.0.1:{server.server_port}/rpc/")
    threading.Thread(target=server.serve_forever, daemon=True).start()
    for args in ("-F -b/tmp/mydb pkg", "-Fb/tmp/mydb", "-F -b /tmp/mydb pkg", "-F -lb -y",
                 "-Flb --refresh", "-F -r/tmp/myroot", "-F -- -y", "-Qb/tmp/quasar",
                 "-Qb /tmp/quasar"):
        check(args.split(), 37, "pacman")
    # -Si maps a failed repository lookup command to the CLI's ordinary failure.
    check(["-Si", "-r/tmp/myroot", "filesystem"], 1, "pacman")
    for args in ("-Fyb/tmp/db", "-F -lyr /tmp/root", "-F -b/tmp/db -y", "-Fy", "-Fyy",
                 "-F -y", "-F --refresh"):
        check(args.split(), 43, "sudo")
    for args in ("-Ss -b/tmp/mydb keyword", "-Ssb/tmp/mydb keyword"):
        check(args.split(), 0, "pacman", [[]])
    for default, names, alternate in (("D", DEFAULT, "A"), ("A", ALT, "D")):
        for args in ("-Qua", "-Qau", "--details -Qua --noconfirm", "-Qua --no-devel", "-Qua --devel"):
            check(args.split(), 0, requests=[names], default=default)
        db = str(root / alternate / "var/lib/pacman")
        for option, value in (("--dbpath", db), ("--config", str(root / alternate / "etc/pacman.conf")),
                              ("--sysroot", str(root / alternate)), ("--root", str(root / alternate)), ("-b", db)):
            check(["-Qua", option, value], 1, default=default)
    for args in ("-Qua --needed", "-Qua default-alpha", "-Qua --", "-Qua -- target", "-Quaq",
                 "-Qau --details", "-Qau --devel", "-Qau --no-devel", "-Quab/tmp/db", "-Qua -r/tmp",
                 "-Qau --noconfirm", "-Qua --dbpath=/tmp/db", "-Quua"):
        check(args.split(), 1)
    for args in ("-Q -u -a", "-Qu -a", "--query --upgrades --foreign"):
        check(args.split(), 37, "pacman")
    server.shutdown()

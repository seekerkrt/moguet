"""Observe delegated argv and RPCs with isolated pacman metadata and recording stubs."""
import io
import json
import os
from pathlib import Path
import signal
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
        status, body = self.server.replies.pop(0) if self.server.replies else (200, payload(names, "multiinfo") if names else payload(["hit"]))
        if status == 'interrupt':
            self.server.waiting.set()
            self.connection.settimeout(5)
            self.connection.recv(1)
            return
        if status is None:
            self.close_connection = True
            return
        self.send_response(status)
        self.end_headers()
        self.wfile.write(body if isinstance(body, bytes) else json.dumps(body).encode())


def check(argv, status, delegate=None, requests=(), default="D", replies=(), official=37, forwarded=None):
    events.write_text("")
    server.requests = []
    server.replies = list(replies)
    result = subprocess.run([binary, *argv], cwd=root, stdin=subprocess.DEVNULL,
                            env=dict(env, SIMULATED_DEFAULT=root / default, RESULT_PACMAN=str(official), RESULT_SUDO=str(official if replies else 43)),
                            capture_output=True, timeout=10)
    records = [json.loads(line) for line in events.read_text().splitlines()]
    calls = [(r["cmd"], r["args"]) for r in records if r["cmd"] != "pacman-conf"]
    expected = [] if not delegate else [(delegate, (["pacman"] if delegate == "sudo" else []) + (forwarded or argv))]
    assert (result.returncode, calls, server.requests) == (status, expected, list(requests)), (
        argv, result, records, server.requests)
    if not delegate and not requests:
        assert not records and result.stderr, (argv, result, records)
    assert not server.replies
    return result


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
    # #173 places the generated global after the whole operation, including its value.
    check(["--noconfirm", "-Fb", "/tmp/mydb", "pkg"], 37, "pacman",
          forwarded=["-Fb", "/tmp/mydb", "--noconfirm", "pkg"])
    check(["-Ssb", "-y", "term", "--noconfirm"], 0, "pacman", [[]],
          forwarded=["-Ssb", "-y", "--noconfirm", "term"])
    check(["-F", "-lb", "--noconfirm", "pkg"], 37, "pacman")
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
    # Real libalpm, including spelling-equivalent versions, plus a failed
    # middle batch. Only --details adds the individual progress lines.
    names = [f"foreign-{i:03}" for i in range(201)]
    database(root / "mixed", names)
    groups = [names[:100], names[100:200], names[200:]]
    first = payload(groups[0], "multiinfo")
    first["results"][0]["Version"] = "01-01"
    replies = [(200, first), (503, b"unavailable"), (200, payload(groups[2], "multiinfo"))]
    for details in ([], ["--details"]):
        result = check(["-Qua", *details], 1, requests=groups, default="mixed", replies=replies)
        lines = result.stdout.decode().splitlines()
        assert [s for s in lines if s.startswith("foreign-")] == [
            f"{n} 1-1 -> 2-1" for n in names[1:100]+names[200:]]
        assert sum("metadata unavailable for foreign package:" in s for s in lines) == 100
        assert sum("Checking package " in s for s in lines) == (201 if details else 0)
        assert b"503" in result.stderr

    # Wait for the second request before signalling, without a sleep race.
    server.requests = []
    server.waiting = threading.Event()
    server.replies = [replies[0], ("interrupt", None)]
    with subprocess.Popen([binary, "-Qua"], cwd=root, stdin=subprocess.DEVNULL,
                          env=dict(env, SIMULATED_DEFAULT=root / "mixed"),
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE) as child:
        try:
            assert server.waiting.wait(5)
            child.send_signal(signal.SIGINT)
            out, err = child.communicate(timeout=5)
            assert child.returncode == -signal.SIGINT and server.requests == groups[:2]
            assert b" -> " not in out and not err
        finally:
            if child.poll() is None:
                child.kill()

    hit = (200, payload(["healthy"]))
    empty = (200, payload([]))
    failed = payload(["excluded"])
    result = check(["-Ss", "--aur", "word"], 1, requests=[[]], replies=[empty])
    assert b"Warning:" not in result.stdout and not result.stderr
    for response, reason in [
        ((429, failed), b"429"), ((503, failed), b"503"), ((302, failed), b"302"),
        ((200, dict(failed, error="unavailable")), b"RPC"),
        ((200, dict(failed, type="error")), b"RPC"), ((200, b""), b"empty response")
    ]:
        for replies in ([response], [hit, response], [response, hit]):
            result = check(["-Ss", "--aur", *["first", "second"][:len(replies)]],
                           0 if len(replies) == 2 else 1, requests=[[]] * len(replies), replies=replies)
            assert (b"healthy" in result.stdout) == (len(replies) == 2)
            assert b"excluded" not in result.stdout and result.stdout.count(b"Warning:") == 1
            assert reason in result.stdout and not result.stderr, result
        result = check(["-Ss", "first"], 0, "pacman", [[]], replies=[response], official=0)
        assert b"excluded" not in result.stdout and reason in result.stdout
        result = check(["-Ssy", "first", "second"], 1, requests=[[]], replies=[response])
        assert reason in result.stderr and b"Warning:" not in result.stdout
        result = check(["-Ssy", "first"], 0, "sudo", [[], []], replies=[empty, response], official=0)
        assert b"excluded" not in result.stdout and result.stdout.count(b"Warning:") == 1 and reason in result.stdout
    for bad in (b"{", {"results": [None]}):
        result = check(["-Ss", "--aur", "first", "second"], 1, requests=[[]], replies=[(200, bad)])
        assert result.stderr and b"Warning:" not in result.stdout
    for args, delegate in [(["-Ss", "--aur", "first", "second"], None), (["-Ssy", "first"], "sudo")]:
        result = check(args, 0, delegate, [[], []], replies=[(None, None), hit])
        assert b"healthy" in result.stdout and result.stdout.count(b"Warning:") == 1
    server.shutdown()

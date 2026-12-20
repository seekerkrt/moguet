"""Mixed root selection through the actual search, solver and repository metadata."""
from http.server import BaseHTTPRequestHandler, HTTPServer
import io
import json
import os
from pathlib import Path
import pty
import subprocess
import sys
import tarfile
import tempfile
import threading
from urllib.parse import parse_qs, urlsplit

BINARY = Path(sys.argv[1]).resolve(strict=True)
STUB = r'''#!/bin/sh
{ printf '%s' "${0##*/}"; printf ' <%s>' "$@"; printf '\n'; } >> "$FIX/events"
[ "${0##*/}" = pacman-conf ] || exit 97
case "$*" in
    "--verbose RootDir DBPath") printf 'RootDir = %s/root\nDBPath = %s/db\n' "$FIX" "$FIX";;
    "--repo-list") echo vault; [ -f "$FIX/change" ] && [ "$CASE" = removed ] || echo core;;
    "--repo vault Usage") echo Sync;;
    "--repo core Usage")
        if [ -f "$FIX/change" ]; then echo "$CASE"; else echo All; fi;;
    *) exit 97;;
esac
'''


def sync_database(path, version, name="unit-repo"):
    pkg = f"{name}-{version}-1"
    content = (f"%NAME%\n{name}\n\n%VERSION%\n{version}-1\n\n%BASE%\n{name}\n\n%ARCH%\nany\n\n"
               f"%FILENAME%\n{pkg}-any.pkg.tar\n\n%CSIZE%\n1\n\n%ISIZE%\n1\n\n%PROVIDES%\nfeature={version}\n\n")
    with tarfile.open(path, "x") as db:
        info = tarfile.TarInfo(pkg + "/desc")
        info.size = len(content)
        db.addfile(info, io.BytesIO(content.encode()))


class Rpc(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_GET(self):
        case = self.server.case
        url = urlsplit(self.path)
        self.server.requests.append(self.path)
        search = "/search/" in url.path
        if search:
            term = url.path.split("/")[-1]
            names = {"unit": ["unit-app"], "virtual-a": ["first-a", "first-b"],
                     "virtual-b": ["next-a", "next-b"]}[term]
            if term == "virtual-b":
                self.server.second_layer = True
        else:
            names = parse_qs(url.query)["arg[]"]
            # Advance only as the resolver revisits the root after the second choice.
            if self.server.second_layer and "unit-app" in names:
                change = self.server.root / "change"
                if case == "missing" and not change.exists():
                    change.mkdir()
                    sync_database(change / "new.db", 2, "another-package")
                    (change / "new.db").replace(self.server.root / "db/sync/core.db")
                elif case in ("Sync", "Search", "Install", "invalid", "removed"):
                    change.touch()
                elif case == "exact":
                    self.server.packages["virtual-a"] = {}
                elif case == "drift":
                    self.server.packages["first-b"]["Provides"] = ["virtual-a=3"]
        items = []
        for name in names:
            if name in self.server.packages:
                base = "suite" if case == "split" and name in ("first-b", "next-a") else name
                items.append(dict(Name=name, Version="1.01-1", PackageBase=base, Maintainer="fixture",
                                  Description="fixture", **self.server.packages[name]))
        self.send_response(200)
        self.end_headers()
        self.wfile.write(json.dumps(dict(version=5, type="search" if search else "multiinfo",
                                         resultcount=len(items), results=items)).encode())


def check(case, *, execute=False, conflicts=(), pick="1 2", reason=""):
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        for sub in ("root", "db/local", "db/sync", "config", "state", "cache", "bin"):
            (root / sub).mkdir(mode=0o700, parents=True)
        (root / "db/local/ALPM_DB_VERSION").write_text("9\n")
        sync_database(root / "db/sync/vault.db", 7)
        sync_database(root / "db/sync/core.db", 2)
        for name in ("pacman-conf", "pacman", "sudo", "git", "makepkg", "pkgctl"):
            path = root / "bin" / name
            path.write_text(STUB)
            path.chmod(0o700)
        env = dict(LC_ALL="C", PATH=root / "bin", FIX=root, CASE=case, HOME=root, TMPDIR=root,
                   XDG_CONFIG_HOME=root / "config", XDG_STATE_HOME=root / "state", XDG_CACHE_HOME=root / "cache",
                   MOGUET_TEST_AUR_RPC_BASE_URL=f"http://127.0.0.1:{server.server_port}/rpc/")
        server.root, server.case, server.requests = root, case, []
        server.second_layer = False
        server.packages = {
            "unit-app": dict(Depends=["virtual-a>=1.1"], Conflicts=conflicts),
            "first-a": dict(Provides=["virtual-a=1.01"]),
            "first-b": dict(Provides=["virtual-a=1.01"], Depends=["virtual-b"]),
            "next-a": dict(Provides=["virtual-b=1"]),
            "next-b": dict(Provides=["virtual-b=2"]),
        }
        args = [] if execute else ["--details", "--dry-run"]
        master, slave = pty.openpty()
        try:
            last = {"cancel": b"q\n", "eof": b""}.get(case, b"1\n")
            os.write(master, f"{pick}\n2\n".encode() + last + b"\x04")
            result = subprocess.run([BINARY, *args, "-S", "--select", "unit"], env=env, cwd=root, stdin=slave,
                                    text=True, capture_output=True, timeout=15)
        finally:
            os.close(master)
            os.close(slave)
        out = result.stdout
        commands = (root / "events").read_text().splitlines()
        mutations = [s for s in commands if not s.startswith("pacman-conf ")]
        delegate = execute and not reason
        assert result.returncode == (97 if delegate else int(bool(reason))), (case, result, commands)
        assert mutations == (["sudo <pacman> <-S> <--> <core/unit-repo>"] if delegate else []), (case, commands)
        if reason:
            assert not list((root / "cache").iterdir()), case
            assert reason in out + result.stderr, (case, reason, result)
            if not execute:
                assert "Status: Ready" not in out
            if case == "conflict":
                assert "input #1 requested unit-app" in result.stderr
                assert "configured repository core (order #2); roots: input #2 requested unit-repo" in result.stderr
        if case in ("Sync", "Search", "Install", "invalid", "removed", "missing"):
            assert (root / "change").exists()
        if pick != "1 2" or case in ("cancel", "eof"):
            assert commands.count("pacman-conf <--repo> <core> <Usage>") == 1
        if pick == "2":
            assert not any("virtual-" in url for url in server.requests)
        else:
            assert out.count("Choose a provider for virtual-") == 2, (case, out)
        if not execute and not reason:
            assert "Status: Ready" in out
            assert "Stored constraint result: Satisfied" in out
            assert "1) source=AUR package=unit-app" in out and "2) source=repository repository=core" in out
            assert "2) source=AUR package=first-b" in out and "1) source=AUR package=next-a" in out
            if not conflicts:
                assert "Package relation assessments: None" in out
            if pick == "1 2":
                assert out.index("Identity: core/unit-repo") < out.index("Identity: AUR/unit-app")
            else:
                assert "Identity: core/unit-repo" not in out
            assert out.count("Required target:") == 3
            for i, pkg in enumerate(("next-a", "first-b", "unit-app"), 1):
                assert f"unit #{i} (PackageBase: {pkg})" in out and f"target: {pkg}/{pkg}" in out
        return server.requests


with HTTPServer(("127.0.0.1", 0), Rpc) as server:
    threading.Thread(target=server.serve_forever, daemon=True).start()
    normal = check("stable")
    check("stable", pick="1")
    check("stable", pick="2", execute=True)
    check("split", reason="SplitPackageSelectionRequired")
    for execute in (False, True):
        for case in ("cancel", "eof"):
            prefix = check(case, execute=execute, reason="ambiguous providers: virtual-b")
            assert len(prefix) < len(normal) and prefix == normal[:len(prefix)]
            assert parse_qs(urlsplit(prefix[-1]).query)["arg[]"] == ["next-b"]
        check("exact", execute=execute, reason="no longer a candidate")
        check("drift", execute=execute, reason="candidate changed")
        check("conflict", execute=execute, conflicts=["feature=2"], reason="provided component feature=2")
        for conflicts in ([], ["unrelated=5"]):
            if conflicts or execute:
                check("stable", conflicts=conflicts, execute=execute)
            check("Sync", conflicts=conflicts, execute=execute, reason="Repository authority changed")
        for case in ("Search", "Install", "removed", "missing"):
            check(case, execute=execute, reason="Repository authority changed")
        check("invalid", execute=execute, reason="Usage")
    server.shutdown()

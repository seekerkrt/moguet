#!/usr/bin/env python3
"""Loopback RPC through the real update query and CLI, with fixture-only inventory."""

from http.server import HTTPServer
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from urllib.parse import parse_qs, urlsplit

from aur_rpc_fixture_server import Handler


ROOT = Path(__file__).resolve().parent.parent
OVERRIDES = json.loads((ROOT / "tests/fixtures/aur-rpc-validation.json").read_text())["info_response_overrides"]
BATCH = [f"pkg-{i:03}" for i in range(100)]
TAIL = ["next-pkg"]
TAIL_UPDATE = "next-pkg 1.0-1 -> 3.0-1"
FETCH_ERROR = "Failed to fetch AUR info:"
FALLBACK = "Falling back to per-package checks"


def reply(names=(), *, status=200, override=None, body=None):
    results = [{"Name": name, "PackageBase": name,
                "Version": "3.0-1" if name in TAIL else "2.0-1"} for name in names]
    return results, status, override, body


OPERATIONS = ("search-legacy", "search-strict", "provides-legacy", "provides-strict",
              "info-legacy", "info-strict", "info-many")
WARN_ONLY = ("search-legacy", "provides-legacy")


class BatchHandler(Handler):
    def send_transfer(self, mode, kind):
        body = json.dumps({"version": 5, "type": kind, "resultcount": 1,
                           "results": reply(["alpha"])[0]}).encode()
        length_header = "HTTP/1.1 200 OK\r\nContent-Length: {}\r\n\r\n"
        header = length_header.format(len(body)).encode()
        if mode == "disconnect":
            return
        if mode == "truncated":
            self.wfile.write(header + body[:10])
            return
        if mode == "resume":
            self.wfile.write(header + body[:10])
            time.sleep(0.05)
            self.wfile.write(body[10:])
            return
        if mode == "slow":
            self.wfile.write(header)
            for offset in range(0, len(body), 8):
                try:
                    self.wfile.write(body[offset:offset + 8])
                except ConnectionError:
                    return
                time.sleep(0.06)
            return

        # Even a complete JSON value must not escape a failed HTTP transfer.
        prefixes = {
            "stall": b"",
            "header": b"HTTP/1.1 200 OK\r\nContent-Len",
            "no-body": header,
            "body": header + body[:10],
            "chunk": b"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\na\r\n" + body[:5],
            "complete-json": length_header.format(len(body) + 1).encode() + body,
        }
        self.wfile.write(prefixes[mode])
        self.server.waiting.set()
        # Independent upper bound even if the test client hangs.
        self.connection.settimeout(8)
        self.connection.recv(1)

    def do_GET(self):
        # A singleton batch and its fallback can have identical URLs.
        index = len(self.server.requests)
        self.server.requests.append(parse_qs(urlsplit(self.path).query))
        if index >= len(self.server.replies):
            self.send_error(500, "Unexpected RPC")
            return
        response = self.server.replies[index]
        if response is None:
            self.close_connection = True
            return
        kind = "search" if "/v5/search/" in self.path else "multiinfo"
        if isinstance(response, str):
            self.send_transfer(response, kind)
        else:
            self.send_rpc_response(kind, *response)


class TransportTest(unittest.TestCase):
    def request(self, operation, response, mode=None):
        with HTTPServer(("127.0.0.1", 0), BatchHandler) as server:
            server.requests = []
            server.waiting = threading.Event()
            server.replies = [response]
            env = dict(LANG="C", LC_ALL="C", no_proxy="127.0.0.1", NO_PROXY="127.0.0.1",
                       MOGUET_TEST_AUR_RPC_BASE_URL=f"http://127.0.0.1:{server.server_port}/rpc/")
            if mode:
                env["MOGUET_TEST_AUR_RPC_TRANSFER"] = mode
            worker = threading.Thread(target=server.serve_forever, args=(0.01,))
            worker.start()
            try:
                result = subprocess.run([ENVELOPE, operation, "alpha"], env=env,
                                        text=True, capture_output=True, timeout=5)
            finally:
                server.shutdown()
                worker.join()
            self.assertEqual(len(server.requests), 0 if mode in ("invalid", "invalid-connect") else 1)
            return result

    def test_transport_contracts(self):
        for operation in OPERATIONS:
            for response in ("resume", "disconnect", "truncated",
                             reply(["alpha"], status=429), reply(["alpha"], status=503)):
                with self.subTest(operation=operation, response=response):
                    result = self.request(operation, response)
                    # #719 supersedes #717 only for ordinary search responses.
                    # The CLI handles this typed failure per term, or stops before refresh.
                    if isinstance(response, tuple) and operation == "search-legacy":
                        self.assertEqual(result.returncode, 1)
                        self.assertNotIn("alpha", result.stdout)
                        self.assertIn(f"HTTP status {response[1]}", result.stderr)
                        continue
                    accepted = response == "resume" or (
                        isinstance(response, tuple) and operation in WARN_ONLY)
                    self.assertEqual(result.returncode, 0 if accepted or operation in WARN_ONLY else 1)
                    output = result.stdout + result.stderr
                    if accepted:
                        self.assertIn("alpha", result.stdout)
                        self.assertEqual(result.stderr, "")
                        self.assertNotIn("Warning:", output)
                    else:
                        self.assertNotIn("alpha", output)
                        self.assertNotIn("not-found", output)
                        self.assertEqual(output.count("AUR request failed:"), 1)
                        self.assertEqual("Warning:" in output, operation in WARN_ONLY)

    def test_limits_and_curl_failures(self):
        for operation in OPERATIONS:
            with self.subTest(operation=operation):
                result = self.request(operation, "resume", "defaults")
                self.assertEqual(result.returncode, 0)
                self.assertIn("rpc-ms 10000 30000 curl 0", result.stderr)
                self.assertIn("alpha", result.stdout)
                result = self.request(operation, "resume", "short")
                self.assertEqual(result.returncode, 0)
                self.assertIn("rpc-ms 10000 400 curl 0", result.stderr)
                self.assertIn("alpha", result.stdout)

            # CURLE_OPERATION_TIMEDOUT, PARTIAL_FILE, GOT_NOTHING, HTTP_RETURNED_ERROR
            cases = [(mode, 28) for mode in ("stall", "header", "no-body", "body", "chunk", "complete-json")]
            cases.extend([("truncated", 18), ("disconnect", 52)])
            if operation not in WARN_ONLY:
                cases.append((reply(status=503), 22))
            if operation == "info-strict":
                cases.append(("slow", 28))
            # Negative values exercise both setopt failures before any request.
            invalid_limits = {"invalid": "10000 -1", "invalid-connect": "-1 30000"}
            cases.extend((mode, 43) for mode in invalid_limits)
            for response, code in cases:
                with self.subTest(operation=operation, response=response):
                    if code == 43:
                        limits = invalid_limits[response]
                        result = self.request(operation, reply(["alpha"]), response)
                    else:
                        limits = "10000 400"
                        result = self.request(operation, response, "short")
                    self.assertEqual(result.returncode, 0 if operation in WARN_ONLY else 1)
                    self.assertIn(f"rpc-ms {limits} curl {code}", result.stderr.splitlines())
                    output = result.stdout + result.stderr
                    self.assertEqual(output.count("AUR request failed:"), 1)
                    self.assertEqual("Warning:" in output, operation in WARN_ONLY)
                    self.assertNotIn("alpha", output)
                    self.assertNotIn("not-found", output)
                    self.assertNotIn("validation failed", output)


class BatchTest(unittest.TestCase):
    def check_cli(self, names, exchanges, comparisons, status, *args, interactive=False, interrupt=False, short=False):
        with tempfile.TemporaryDirectory() as tmp, HTTPServer(("127.0.0.1", 0), BatchHandler) as server:
            directory = Path(tmp)
            env = dict(LANG="C", LC_ALL="C", PATH=f"{ROOT}/tests/stubs:/usr/bin:/bin",
                       NO_PROXY="127.0.0.1", no_proxy="127.0.0.1",
                       MOGUET_TEST_AUR_RPC_BASE_URL=f"http://127.0.0.1:{server.server_port}/rpc/",
                       MOGUET_TEST_PACMAN_CONF_REPOSITORY_LIST="core",
                       MOGUET_TEST_PACMAN_EXIT_CODE="1", MOGUET_TEST_SUDO_EXIT_CODE="99",
                       MOGUET_TEST_VERCMP_OUTPUT="invalid", MOGUET_TEST_VERCMP_EXIT_CODE="7",
                       MOGUET_TEST_ALPM_VERCMP_EXPECTED_LHS="2.0-1",
                       MOGUET_TEST_ALPM_VERCMP_EXPECTED_RHS="1.0-1",
                       MOGUET_TEST_ALPM_VERCMP_RESULT="1",
                       MOGUET_TEST_ALPM_VERCMP_EXPECTED_LHS_2="3.0-1",
                       MOGUET_TEST_ALPM_VERCMP_EXPECTED_RHS_2="1.0-1",
                       MOGUET_TEST_ALPM_VERCMP_RESULT_2="1")
            for command in ("git", "sudo", "pacman", "pacman-conf", "makepkg", "vercmp"):
                stub = ROOT / "tests/stubs" / command
                self.assertFalse(stub.is_symlink())
                self.assertEqual(shutil.which(command, path=env["PATH"]), str(stub))
            for key in ("HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME", "XDG_STATE_HOME"):
                path = directory / key
                path.mkdir(mode=0o700)
                env[key] = str(path)
            inventory = directory / "inventory"
            inventory.write_text("".join(f"{name} 1.0-1\n" for name in names))
            commands = directory / "commands"
            commands.touch()
            env["MOGUET_TEST_FOREIGN_PACKAGE_INVENTORY_STATE_FILE"] = str(inventory)
            env["MOGUET_TEST_COMMAND_LOG"] = str(commands)
            env["MOGUET_TEST_ALPM_VERCMP_LOG"] = str(commands)
            server.requests = []
            server.waiting = threading.Event()
            if short:
                env["MOGUET_TEST_AUR_RPC_TRANSFER"] = "short"
            server.replies = [response for _, response in exchanges]
            worker = threading.Thread(target=server.serve_forever, args=(0.01,))
            worker.start()
            command = [BINARY, *args]
            if interactive:
                command = [sys.executable, ROOT / "tests/run-with-pty.py", "--", *command]
            try:
                if interrupt:
                    with subprocess.Popen(command, cwd=tmp, env=env, text=True, stdin=subprocess.DEVNULL,
                                          stdout=subprocess.PIPE, stderr=subprocess.PIPE) as child:
                        try:
                            self.assertTrue(server.waiting.wait(5))
                            child.send_signal(signal.SIGINT)
                            out, err = child.communicate(timeout=5)
                        finally:
                            if child.poll() is None:
                                child.kill()
                                child.wait()
                        result = subprocess.CompletedProcess(command, child.returncode, out, err)
                else:
                    result = subprocess.run(command, cwd=tmp, env=env, input="y\n" if interactive else "",
                                            text=True, capture_output=True, timeout=30)
            finally:
                server.shutdown()
                worker.join()
            log = commands.read_text().splitlines()
            self.assertFalse([line for line in log if line.split()[0] in ("git", "sudo", "pacman", "makepkg", "vercmp")])
            expected = [{"v": ["5"], "type": ["info"], "arg[]": batch} for batch, _ in exchanges]
            self.assertEqual(server.requests, expected)
            self.assertEqual([line for line in log if line.startswith("alpm-compare ")],
                             [f"alpm-compare {version} 1.0-1" for version in comparisons])
            self.assertEqual(result.returncode, status, result.stdout + result.stderr)
            return result.stdout, result.stderr

    def test_interrupt_stops_before_next_batch(self):
        _, err = self.check_cli(BATCH + TAIL, [(BATCH, "stall")], [], -signal.SIGINT,
                                "-Qua", interrupt=True)
        self.assertNotIn(FETCH_ERROR, err)

    def test_middle_batch_failure(self):
        middle = [f"middle-{i:03}" for i in range(100)]
        exchanges = [(BATCH, reply(reversed(BATCH))), (middle, "truncated"), (TAIL, reply(TAIL))]
        out, err = self.check_cli(BATCH + middle + TAIL, exchanges, ["2.0-1"] * 100 + ["3.0-1"], 1, "-Qua")
        self.assertEqual(err.count(FETCH_ERROR), 1)
        self.assertNotIn(FALLBACK, out)
        self.assertEqual([line.split()[0] for line in out.splitlines() if " -> " in line], BATCH + TAIL)
        self.assertEqual(out.count("AUR metadata unavailable for foreign package:"), 100)

    def test_timeout_discards_batch_and_continues(self):
        first = [f"first-{i:03}" for i in range(100)]
        for prefix, failed in [
            ([], [(BATCH, "stall")]),
            ([(first, reply(reversed(first)))], [(BATCH, "body")]),
            ([], [(BATCH, reply()), (BATCH[:1], reply(BATCH[:1])), (BATCH[1:2], "stall")]),
        ]:
            with self.subTest(prefix=len(prefix), failed=len(failed)):
                names = (first if prefix else []) + BATCH + TAIL
                exchanges = prefix + failed + [(TAIL, reply(TAIL))]
                versions = (["2.0-1"] * 100 if prefix else []) + ["3.0-1"]
                out, err = self.check_cli(names, exchanges, versions, 1, "-Qua", short=True)
                self.assertEqual(err.count(FETCH_ERROR), 1)
                self.assertEqual(err.count("curl 28"), 1)
                self.assertEqual(out.count(FALLBACK), int(len(failed) > 1))
                rows = [line.partition("Warning: ")[2] if "Warning: " in line else line
                        for line in out.splitlines() if "metadata unavailable" in line or " -> " in line]
                expected = [f"{name} 1.0-1 -> 2.0-1" for name in first] if prefix else []
                expected.extend(f"AUR metadata unavailable for foreign package: {name}" for name in BATCH)
                self.assertEqual(rows, expected + [TAIL_UPDATE])
                self.assertNotIn("not found in AUR", out)

    def test_timeout_blocks_execution(self):
        for args in [("upgrade-aur",), ("upgrade-aur", "--dry-run")]:
            out, err = self.check_cli(TAIL, [(TAIL, "stall")], [], 1, *args, short=True)
            self.assertEqual(err.count("curl 28"), 1)
            self.assertIn("metadata unavailable", out)
            if "--dry-run" in args:
                self.assertIn("Status: Blocked", out)
                self.assertIn("Build units: 0; required artifacts: 0; transaction intents: 0", out)
            else:
                self.assertIn("AUR update: blocked before execution", out)

    def test_success(self):
        self.check_cli([], [], [], 0, "-Qua")
        for names in (BATCH, BATCH + TAIL):
            with self.subTest(count=len(names)):
                exchanges = [(BATCH, reply(reversed(BATCH)))]
                if names != BATCH:
                    exchanges.append((TAIL, reply(TAIL)))
                versions = ["2.0-1"] * 100 + (["3.0-1"] if names != BATCH else [])
                out, err = self.check_cli(names, exchanges, versions, 0, "-Qua")
                self.assertEqual([line.split()[0] for line in out.splitlines() if " -> " in line], names)
                self.assertNotIn(FALLBACK, out)
                self.assertEqual(err, "")

    def test_inventory_order_and_unavailable_comparison(self):
        names = ["zeta", "missing", "held-git", "alpha"]
        rows = [{"Name": name, "PackageBase": name, "Version": version}
                for name, version in [("alpha", "2.0-1"), ("held-git", "--help"), ("zeta", "3.0-1")]]
        for policy in ("--devel", "--no-devel"):
            out, _ = self.check_cli(names, [(names, (rows, 200, None, None))],
                                    ["3.0-1", "2.0-1"], 0, "-Qua", policy)
            self.assertIn("Failed to compare versions: 1.0-1 -> --help", out)
            self.assertNotIn("held-git 1.0-1 ->", out)
            self.assertIn("Foreign package not found in AUR: missing", out)
            held = ["held-git"]
            for options, interactive in [(("--noconfirm",), False), (("--dry-run",), False),
                                         ((), False), ((), True)]:
                out, err = self.check_cli(held, [(held, ([rows[1]], 200, None, None))],
                                          [], 1, "upgrade-aur", policy, *options, interactive=interactive)
                self.assertIn("version comparison unavailable", out + err)
                self.assertNotIn("held-git 1.0-1 ->", out)
                if "--dry-run" in options:
                    self.assertIn("Status: Blocked", out)
                    self.assertIn("Build units: 0; required artifacts: 0; transaction intents: 0", out)

    def test_only_valid_empty_batch_falls_back(self):
        names = ["zeta", "alpha"]
        exchanges = [(names, reply()), (["zeta"], reply(["zeta"])), (["alpha"], reply())]
        out, _ = self.check_cli(names, exchanges, ["2.0-1"], 0, "-Qua")
        self.assertIn(FALLBACK, out)
        self.assertIn("zeta 1.0-1 -> 2.0-1", out)
        self.assertIn("Foreign package not found in AUR: alpha", out)
        out, _ = self.check_cli(TAIL, [(TAIL, reply()), (TAIL, reply(TAIL))], ["3.0-1"], 0, "-Qua")
        self.assertIn(TAIL_UPDATE, out)

    def test_unavailable_batch_continues(self):
        responses = {
            "disconnect": None,
            "zero bytes": reply(body=""),
            "204": reply(status=204),
            "302": reply(BATCH[:1], status=302),
            "404 empty": reply(status=404, body=""),
            "429": reply(status=429, override={"set": {"type": "error", "error": "limit"}}),
            "500 HTML": reply(status=500, body="<html>unavailable</html>"),
            "503 newer": reply(BATCH[:1], status=503),
        }
        for case, response in responses.items():
            with self.subTest(case=case):
                out, err = self.check_cli(BATCH + TAIL, [(BATCH, response), (TAIL, reply(TAIL))],
                                          ["3.0-1"], 1, "-Qua")
                self.assertEqual(err.count(FETCH_ERROR), 1)
                self.assertNotIn(FALLBACK, out)
                self.assertEqual([line for line in out.splitlines() if " -> " in line], [TAIL_UPDATE])

    def test_unavailable_then_update_and_confirmed_absence(self):
        tail = TAIL + ["missing"]
        exchanges = [(BATCH, reply(status=503)), (tail, reply(TAIL))]
        out, err = self.check_cli(BATCH + tail, exchanges, ["3.0-1"], 1, "-Qua")
        self.assertEqual(err.count(FETCH_ERROR), 1)
        self.assertNotIn("Warning:", err)
        rows = [line.partition("Warning: ")[2] if "Warning: " in line else line
                for line in out.splitlines() if "Warning: " in line or " -> " in line]
        self.assertEqual(rows, [f"AUR metadata unavailable for foreign package: {name}" for name in BATCH]
                         + [TAIL_UPDATE, "Foreign package not found in AUR: missing"])

    def test_invalid_response_stops_entire_query(self):
        cases = {
            "json": reply(body="{"),
            "whitespace": reply(body="  "),
            "duplicate": reply([BATCH[0]] * 2),
            "unrequested": reply(TAIL),
            "invalid entry": reply(override={"set": {"results": [None], "resultcount": 1}}),
            "rpc empty": reply(override={"set": {"type": "error", "error": "limit"}}),
        }
        # These fail before the comparison boundary, even after a valid batch.
        for version in ("", "1\x00x"):
            rows = [{"Name": TAIL[0], "PackageBase": TAIL[0], "Version": version}]
            _, err = self.check_cli(BATCH + TAIL, [(BATCH, reply(BATCH)), (TAIL, (rows, 200, None, None))],
                                    [], 1, "-Qua")
            self.assertIn("field Version", err)
            self.assertNotIn(FETCH_ERROR, err)

        for key in ("error-string", "error-null", "version-unsupported", "type-wrong",
                    "resultcount-missing", "resultcount-string", "resultcount-negative", "resultcount-mismatch"):
            cases[key] = reply(BATCH[:2], override=OVERRIDES["strict-" + key])
        for case, response in cases.items():
            with self.subTest(case=case):
                out, err = self.check_cli(BATCH + TAIL, [(BATCH, response)], [], 1, "-Qua", "--details")
                self.assertIn("failed for multiinfo", err)
                self.assertNotIn(FETCH_ERROR, err)
                self.assertNotIn("Checking package ", out)
                self.assertNotIn(FALLBACK, out)

        bad_tail = reply(TAIL, override=OVERRIDES["strict-type-wrong"])
        out, err = self.check_cli(BATCH + TAIL, [(BATCH, reply(BATCH)), (TAIL, bad_tail)],
                                  [], 1, "-Qua", "--details")
        self.assertIn("failed for multiinfo", err)
        self.assertNotIn("Checking package ", out)

    def test_fallback_failure_discards_partial_batch(self):
        start = [(BATCH, reply()), (BATCH[:1], reply(BATCH[:1]))]
        exchanges = start + [(BATCH[1:2], reply(status=503)), (TAIL, reply(TAIL))]
        out, err = self.check_cli(BATCH + TAIL, exchanges, ["3.0-1"], 1, "-Qua")
        self.assertEqual(err.count(FETCH_ERROR), 1)
        self.assertIn(TAIL_UPDATE, out)
        invalid = reply(override=OVERRIDES["strict-version-unsupported"])
        _, err = self.check_cli(BATCH + TAIL, start + [(BATCH[1:2], invalid)], [], 1, "-Qua")
        self.assertIn("failed for info[", err)

    def test_failed_metadata_blocks_update_routes(self):
        names = ["first", "second"]
        routes = [("upgrade-aur",), ("upgrade-aur", "--dry-run"), ("upgrade-all", "--dry-run"),
                  ("-Syu", "--dry-run"), ("-Su", "--dry-run")]
        for route in routes:
            with self.subTest(route=route):
                out, err = self.check_cli(names, [(names, reply(names, status=503))], [], 1, *route)
                self.assertEqual(err.count(FETCH_ERROR), 1)
                self.assertNotIn("non-AUR foreign", out)
                if "--dry-run" in route:
                    self.assertIn("Status: Blocked", out)
                    self.assertIn("update candidates: 0", out)
                    self.assertIn("Build units: 0; required artifacts: 0; transaction intents: 0", out)
                    self.assertEqual(out.count("(AurUpdateQueryFailure)"), 1)
                    for name in names:
                        self.assertIn(f"{name}: metadata unavailable", out)
                else:
                    self.assertIn("AUR update: blocked before execution", out)
                    for name in names:
                        self.assertIn(f"{name}: incomplete: AUR metadata unavailable", out)

                invalid = reply(BATCH[:1], override=OVERRIDES["strict-type-wrong"])
                out, err = self.check_cli(BATCH + TAIL, [(BATCH, invalid)], [], 1, *route)
                self.assertIn("validation failed for multiinfo", out + err)
                self.assertNotIn(FETCH_ERROR, err)
                self.assertNotIn("AUR update: no updates", out)
        self.check_cli(names, [], [], 0, "-Syu", "--repo", "--dry-run")

    def test_later_candidate_has_separate_preflight(self):
        # The third request rechecks the healthy root, not a failed batch member.
        exchanges = [(BATCH, reply(BATCH[:1], status=503)), (TAIL, reply(TAIL)), (TAIL, reply(TAIL))]
        for policy in ("--devel", "--no-devel"):
            with self.subTest(policy=policy):
                out, err = self.check_cli(BATCH + TAIL, exchanges, ["3.0-1"], 1,
                                          "upgrade-aur", "--dry-run", policy)
                self.assertIn("Status: Blocked", out)
                self.assertIn("update candidates: 1;", out)
                self.assertEqual(err.count(FETCH_ERROR), 1)
                self.assertEqual(out.count("(AurUpdateQueryFailure)"), 1)
                for name in BATCH:
                    self.assertIn(f"{name}: metadata unavailable", out)
                self.assertNotIn(FALLBACK, out)


if __name__ == "__main__":
    BINARY = Path(sys.argv.pop(1)).resolve()
    ENVELOPE = Path(sys.argv.pop(1)).resolve()
    unittest.main()

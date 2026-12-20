#!/usr/bin/env python3
"""Isolated production -Syu bootstrap, review, S4/S5/S6 and reassessment."""

import http.server
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import urllib.parse

ROOT = Path(__file__).resolve().parent.parent
PACKAGE = "moguet-slice4-bootstrap-git"


class Rpc(http.server.BaseHTTPRequestHandler):
    observation_log = None
    version = "0-1"
    names = [PACKAGE]
    decisions_only = False
    relation = ""
    provider_case = ""
    split = False
    mixed = False

    def log_message(self, *args):
        pass

    def do_GET(self):
        requested = urllib.parse.parse_qs(urllib.parse.urlsplit(self.path).query).get("arg[]", [])
        fail_batch = False
        if self.observation_log is not None and self.observation_log.exists():
            scenario = self.observation_log.read_text().rsplit("begin ", 1)[-1].splitlines()[0]
            fail_batch = len(requested) > 1 and scenario == "rpc-error"
            with self.observation_log.open("a") as trace:
                print("rpc", *requested, file=trace)
        packages = []
        for name in self.names + (["not-installed"] if self.observation_log and "not-installed" in requested else []):
            if requested and name not in requested:
                continue
            base = "example-base" if name == PACKAGE or (self.split and name == PACKAGE + "-tools") or (self.relation == "shared-base" and name == "bootstrap-a") else name
            dependency = "virtual-bootstrap<2" if self.relation == "required-provider" else PACKAGE + "<2"
            depends = [dependency] if self.relation and name == "bootstrap-a" else []
            if self.provider_case and name == ("bootstrap-a-git" if self.decisions_only else "bootstrap-a"):
                depends = ["virtual-active"]
            if self.provider_case in ("multi-provider-decline", "multi-provider-failure") and name == PACKAGE:
                depends = ["virtual-declined"]
            provides = ["virtual-bootstrap=1"] if self.relation == "required-provider" and name == PACKAGE else []
            packages.append(dict(Name=name, PackageBase=base,
                                 Version="0.5-1" if self.mixed and name == PACKAGE + "-tools" else self.version if name == PACKAGE or self.decisions_only or (self.split and name == PACKAGE + "-tools") else "2-1",
                                 Description="isolated devel bootstrap fixture", Maintainer="fixture",
                                 Depends=depends, MakeDepends=[], CheckDepends=[], OptDepends=[],
                                 Provides=provides, Conflicts=[], Replaces=[], OutOfDate=None))
        response_type = "multiinfo"
        if "/search/" in self.path:
            response_type = "search"
            packages = [package for package in packages if self.relation == "required-provider" and package["Name"] == PACKAGE]
        body = b"{}" if fail_batch else json.dumps(dict(version=5, type=response_type, resultcount=len(packages), results=packages)).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)


def check_upgrade_all_observations(trace, output):
    # Initial source planning may query each preference. Count only RPCs
    # following the fresh foreign batch, independently of preference order.
    batch = f"rpc bootstrap-a {PACKAGE} zz-bootstrap-c"
    for scenario in ("execute-cancel", "no-registration", "success", "off", "git-error", "timeout",
                     "rpc-error", "absent", "cancel-zero", "cancel-nonzero"):
        events = trace.split(f"begin {scenario}\n", 1)[1].split("end ", 1)[0].splitlines()
        block = output.split(f"A09 begin {scenario}\n", 1)[1].split(f"A09 end {scenario} status=", 1)
        status = block[1].splitlines()[0]
        print(f"A09 {scenario} status={status}: " + " -> ".join(events))
        print(block[0].strip())
        expected = "0" if scenario in ("no-registration", "success", "off", "absent") else "1"
        if scenario == "execute-cancel":
            expected = "cancelled"
        if status != expected or events.count(batch) != 1:
            raise SystemExit(f"unexpected upgrade-all status or foreign inventory for {scenario}")
        observed = events[events.index(batch) + 1:]
        if scenario == "off":
            if observed:
                raise SystemExit("tracking disabled but observed devel metadata")
            continue
        if scenario == "execute-cancel" or scenario.startswith("cancel-"):
            code = 42 if scenario == "cancel-nonzero" else 0
            expected_events = ["metadata bootstrap-a", f"metadata {PACKAGE}", f"git exit={code} SIGINT"]
            if scenario == "execute-cancel":
                expected_events.append("system completed, inventory completed, AUR not attempted, cancelled")
            elif "Remote revision observation was cancelled." not in block[0] or "AurQueryFailed" in block[0]:
                raise SystemExit("dry-run lost the cancellation diagnostic or reported an ordinary query failure")
            if observed != expected_events:
                raise SystemExit(f"cancelled {scenario} continued observations")
            continue
        if scenario == "rpc-error":
            if "AurQueryFailed" not in block[0]:
                raise SystemExit("ordinary RPC failure lost its aggregate issue")
        else:
            git = {"git-error": "git exit=42", "timeout": "git timeout"}.get(scenario, "git exit=0")
            expected_events = ["metadata bootstrap-a", f"metadata {PACKAGE}", git]
            if git == "git exit=0":
                expected_events.append("post-check")
            elif "DevelObservationUnknown" not in block[0]:
                raise SystemExit("ordinary Git failure became cancellation")
            expected_events.append("metadata zz-bootstrap-c")
            if observed[:len(expected_events)] != expected_events:
                raise SystemExit(f"foreign assessment changed for {scenario}")
            observed = observed[len(expected_events):]
        expected_registered = [] if scenario == "no-registration" else ["bootstrap-a", "zz-bootstrap-c"]
        if sorted(observed) != sorted(f"{kind} {name}" for name in expected_registered for kind in ("rpc", "metadata")):
            raise SystemExit(f"registered observation lost, added or repeated for {scenario}")


def main():
    cases = {
        "patch-selection": b"n\ny\n",
        "accept": b"y\ny\n",
        "supplemental": b"y\ny\n",
        "no-cache": b"y\ny\n",
        "clean-cache": b"y\ny\n",
        "dirty-pkgbuild": b"y\ny\n",
        "overlay": b"y\ny\n",
        "ignored": b"y\ny\n",
        "wrong-head": b"y\ny\n",
        "malicious-config": b"y\ny\n",
        "supplemental-collision": b"y\ny\n",
        "advance-after-revalidation": b"y\ny\n",
        "acquire-cleanup": b"y\ny\n",
        "s3-failure": b"y\ny\n",
        "acquire-launch": b"y\n",
        "acquire-nonzero": b"y\n",
        "acquire-timeout": b"y\n",
        "acquire-signal": b"y\n",
        "acquire-cancel": b"y\n",
        "acquire-cancel-zero": b"y\n",
        "acquire-metadata": b"y\n",
        "acquire-unavailable": b"y\n",
        "acquire-unsafe": b"y\n",
        "observation-cancel-initial": b"",
        "observation-cancel-initial-42": b"",
        "observation-cancel-before-42": b"",
        "observation-cancel-approved-42": b"y\n",
        "observation-cancel-execution-42": b"y\n",
        "observation-cancel-before": b"",
        "observation-cancel-approved": b"y\n",
        "observation-cancel-execution": b"y\n",
        "advance-before-revalidation": b"y\n",
        "review-eof": b"y\n\x04",
        "review-decline-cleanup": b"y\nn\n",
        "review-cancel-cleanup": b"y\nq\n",
        "multi-acquire-launch": b"y\n",
        "multi-acquire-cancel-zero": b"y\n",
        "older": b"y\ny\n",
        "newer": b"y\n",
        "reviewed-same": b"y\ny\n",
        "reviewed-changed": b"y\ny\n",
        "decline": b"n\n",
        "default-no": b"\n",
        "cancel": b"q\n",
        "eof": b"\x04",
        "non-tty": b"y\ny\n",
        "noconfirm": b"y\ny\n",
        "nodiff": b"y\ny\n",
        "diff-skip": b"y\ny\n",
        "unsupported": b"",
        "invalid": b"",
        "corrupt": b"",
        "future": b"",
        "unsafe": b"",
        "review-decline": b"y\nn\n",
        "review-cancel": b"y\nq\n",
        "build-failure": b"y\ny\n",
        "nonzero": b"y\ny\n",
        "binding-failure": b"y\ny\n",
        "publication-failure": b"y\ny\n",
        "publication-unknown": b"y\ny\n",
        "multi-provider-ordinary": b"1\ny\n",
        "multi-provider-decline": b"1\n1\nn\n",
        "multi-provider-failure": b"1\n1\n\n",
        "multi-accept": b"y\ny\n",
        "multi-decline": b"n\n",
        "multi-cancel": b"q\n",
        "multi-review-cancel": b"y\nq\n",
        "multi-build-failure": b"y\ny\n",
        "multi-publication-failure": b"y\ny\n",
        "multi-publication-unknown": b"y\ny\n",
        "multi-all-decline": b"n\nn\nn\n",
        "multi-decision-cancel": b"y\nq\n",
        "multi-decisions": b"y\nn\ny\n",
        "multi-before-cache": b"y\nn\ny\n",
        "multi-before-provider": b"1\ny\nn\ny\n",
        "multi-required-dependency": b"",
        "multi-required-provider": b"",
        "multi-shared-base": b"",
    }
    for name in ("decline", "review-decline", "review-cancel", "review-eof", "multi-decision-cancel"):
        cases["optin-" + name] = b"y\n\x04" if name == "multi-decision-cancel" else cases[name]
    closure_failure_details = {
        "closure-acquire-nonzero": ("pinned source object unavailable", "Git process exit code: 42"),
        "closure-acquire-timeout": ("Git process failed", "Git process timed out"),
        "closure-acquire-cancel-zero": ("source acquisition cancelled", "Git process exit code: 0", "source acquisition cancellation signal: 2"),
        "closure-acquire-launch": ("Git process failed", "Git process launch/setup failed (errno 2)"),
        "closure-acquire-signal": ("Git process failed", "Git process terminated by signal: 15"),
        "closure-acquire-io": ("Git process failed", "Git process I/O/wait failed (errno 5)"),
        "closure-acquire-limit": ("Git process failed", "Git process output limit exceeded (1024 bytes)"),
        "closure-acquire-cleanup": ("pinned source object unavailable", "Git process exit code: 42", "source acquisition cleanup incomplete; temporary source data may remain"),
    }
    cases |= {case: b"y\ny\n" for case in closure_failure_details}
    # Initial Missing now has a separate exact-closure review after recipe
    # acceptance. Old scenarios retain their original recipe answers.
    for case in cases:
        cases[case] += b"y\n"
    pinned_cases = {name: b"y\ny\ny\n" for name in (
        "pinned-recursive", "pinned-branch", "pinned-generated-output", "pinned-generated-prepared", "pinned-native-output",
        "pinned-generated-extra", "pinned-native-output-extra", "pinned-prepared-root", "pinned-prepared-child",
        "pinned-post-child", "pinned-gitlink", "pinned-declaration", "pinned-missing",
        "pinned-extra", "pinned-cancel", "pinned-build-failure", "pinned-cleanup-refusal")}
    interaction_cases = {
        "multi-pinned-review-q": b"y\ny\nq\n",
        "multi-pinned-review-eof": b"y\ny\n\x04",
        "multi-pinned-review-no": b"y\ny\nn\n",
        "multi-pinned-review-q-cleanup": b"y\ny\nq\n",
    }
    pinned_cases |= interaction_cases
    split_cases = {name: b"y\ny\ny\n" for name in (
        "split-partial", "split-partial-update", "split-both", "split-both-mixed-version", "split-partial-reordered", "split-both-reordered", "split-both-selected-missing", "split-both-nonzero", "split-both-binding-failure", "split-both-publication-failure")}
    split_cases["multi-split-review-cancel"] = b"y\nq\n"
    split_cases["split-both-mixed-decline"] = b"n\n"
    # Bootstrap approval/recipe/closure, then ordinary closure No and Yes.
    split_cases["split-partial-update"] += b"y\n"
    topology_cases = {name: b"y\ny\ny\nn\ny\n" for name in (
        "topology-tree-sitter", "topology-wezterm", "topology-xpadneo")}
    cases |= split_cases | topology_cases
    version_only_cases = {"version-only-" + mode: b"y\ny\n" for mode in (
        "newer", "build-failure", "nonzero", "unknown", "publication-failure",
        "publication-unknown", "cleanup-failure", "multi-publication-failure", "rpc-unmet", "multi-rpc-unmet")}
    version_only_cases |= {"version-only-same": b"", "version-only-older": b""}
    registered_version_cases = {"registered-legacy-version-" + mode: b"" for mode in ("newer", "rpc-unmet", "transaction-failure", "cleanup-failure")}
    ordinary_version_split_cases = {"version-only-split-" + mode: b"y\ny\n" for mode in (
        "newer", "su", "branch", "reordered", "legal-baseline", "build-failure", "selected-attribution", "prepared-child", "dynamic-drift",
        "extra", "missing", "foreign-base", "source-drift", "artifact-drift", "guard-same", "guard-older", "rpc-unmet",
        "nonzero", "unknown", "publication-failure", "publication-unknown", "cleanup-failure")}
    ordinary_version_split_cases |= {
        "tracking-version-split-newer": b"y\ny\n",
        # Exact recipe/closure acceptance has no blank-input default. A blank
        # must prompt again; the following No terminates without approval.
        "version-only-split-closure-default-no": b"y\n\nn\n",
        "version-only-split-closure-decline": b"y\nn\n",
        "version-only-split-closure-cancel": b"y\nq\n",
        "version-only-split-closure-eof": b"y\n\x04",
        "version-only-split-closure-non-tty": b"y\n",
        "version-only-split-recipe-default-no": b"\nn\n",
        "version-only-split-recipe-decline": b"n\n",
        "version-only-split-recipe-cancel": b"q\n",
        "version-only-split-recipe-eof": b"\x04",
        "version-only-split-non-tty": b"",
        "version-only-split-noconfirm": b"",
        "version-only-split-nodiff": b"",
        "version-only-multi-split-rpc-unmet": b"y\ny\n",
        "version-only-multi-split-publication-failure": b"y\ny\n",
    }
    # CTest runs the ordinary Version split shard separately alongside this
    # existing suite, keeping both required without increasing its timeout.
    cases |= version_only_cases | registered_version_cases
    if len(sys.argv) > 2 and sys.argv[2] == "--version-only":
        cases = version_only_cases | registered_version_cases
    elif len(sys.argv) > 2 and sys.argv[2] == "--ordinary-version-split":
        cases = ordinary_version_split_cases
    elif len(sys.argv) > 2 and sys.argv[2] == "--update-presentation":
        selected = ("decline", "default-no", "non-tty", "noconfirm",
                    "advance-before-revalidation", "cancel", "eof",
                    "acquire-cleanup", "review-decline-cleanup",
                    "review-cancel-cleanup", "multi-pinned-review-q-cleanup")
        cases = {case: (cases | interaction_cases)[case] for case in selected}
    elif len(sys.argv) > 2:
        cases = ({case: cases[case] for case in closure_failure_details} if sys.argv[2] == "--closure-acquisition" else topology_cases if sys.argv[2] == "--topologies" else split_cases if sys.argv[2] == "--split" else interaction_cases if sys.argv[2] == "--closure-interaction" else pinned_cases if sys.argv[2] == "--pinned-s4"
                 else {sys.argv[2]: (cases | pinned_cases | split_cases | ordinary_version_split_cases)[sys.argv[2]]})
    with tempfile.TemporaryDirectory() as scratch, http.server.ThreadingHTTPServer(("127.0.0.1", 0), Rpc) as server:
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        for case, answer in cases.items():
            policy_case = case.removeprefix("optin-").removeprefix("version-only-").removeprefix("tracking-version-")
            split_mode = policy_case.removeprefix("multi-").removeprefix("split-")
            Rpc.relation = case.removeprefix("multi-") if case in ("multi-required-dependency", "multi-required-provider", "multi-shared-base") else ""
            Rpc.provider_case = case if case.startswith("multi-provider-") or case == "multi-before-provider" else ""
            Rpc.version = "3-1" if case in ordinary_version_split_cases and split_mode in ("guard-same", "guard-older") else "3-1" if case in registered_version_cases and case.endswith("rpc-unmet") else "1-1" if case in registered_version_cases else "2-1" if policy_case.endswith("rpc-unmet") else "1-1" if case in ordinary_version_split_cases or (case in version_only_cases and policy_case not in ("same", "older")) else "1-1" if Rpc.relation else "1-1" if case in ("newer", "multi-provider-ordinary") else "0-0" if policy_case == "older" else "0-1"
            Rpc.decisions_only = policy_case in ("multi-all-decline", "multi-decision-cancel", "multi-decisions", "multi-before-cache", "multi-before-provider")
            suffix = "-git" if Rpc.decisions_only else ""
            Rpc.names = ["bootstrap-a" + suffix, PACKAGE, "zz-bootstrap-c" + suffix] if policy_case.startswith("multi-") else [PACKAGE]
            Rpc.split = "split-" in case
            Rpc.mixed = "mixed-" in case
            if case.startswith("split-both"):
                Rpc.names.append(PACKAGE + "-tools")
            env = {key: value for key, value in os.environ.items()
                   if not key.startswith("MOGUET_TEST_")}
            env.update(LANG="C", LC_ALL="C", LANGUAGE="", no_proxy="127.0.0.1",
                       NO_PROXY="127.0.0.1",
                       MOGUET_TEST_AUR_RPC_BASE_URL=f"http://127.0.0.1:{server.server_port}/rpc/")
            command = [sys.argv[1], "--devel-bootstrap", case]
            Rpc.observation_log = Path(scratch) / "observations" if case == "multi-accept" else None
            if Rpc.observation_log is not None:
                env["MOGUET_TEST_OBSERVATION_LOG"] = str(Rpc.observation_log)
            # Representative cases now include an additional refused source
            # review and a complete subsequent update, not only reassessment.
            case_timeout = 180 if case in topology_cases else 90
            if case != "non-tty" and case != "version-only-split-non-tty":
                command = [sys.executable, str(ROOT / "tests/run-with-pty.py"),
                           "--timeout", str(case_timeout), "--", *command]
            completed = subprocess.run(command, input=answer, stdout=subprocess.PIPE,
                                       stderr=subprocess.STDOUT, env=env, cwd=ROOT,
                                       timeout=case_timeout + 10, check=False)
            output = completed.stdout.decode("utf-8", errors="replace").replace("\r", "")
            if completed.returncode or f"S553 production {case} PASS" not in output:
                print(output)
                raise SystemExit(f"bootstrap fixture {case} failed: exit {completed.returncode}")
            if Rpc.observation_log is not None:
                check_upgrade_all_observations(Rpc.observation_log.read_text(), output)
            if case in version_only_cases:
                if any(text in output for text in (
                        "tracking baseline is missing", "Accept this full source review for devel tracking bootstrap?",
                        "devel update requires check", "same Git revision", "Git revision matches")):
                    print(output)
                    raise SystemExit(f"VersionOnly claimed tracking or prompted for migration: {case}")
                expected_reviews = 0 if policy_case in ("same", "older", "build-failure") else 1
                if output.count("Use this exact upstream source snapshot as build input?") != expected_reviews:
                    raise SystemExit(f"VersionOnly source acceptance was skipped/repeated: {case}")
                if "rollback" in output.lower():
                    raise SystemExit(f"VersionOnly partial claimed rollback: {case}")
            if case in ordinary_version_split_cases:
                if any(text in output for text in ("tracking baseline is missing", "Accept this full source review for devel tracking bootstrap?")):
                    raise SystemExit(f"ordinary Version split was converted to bootstrap: {case}")
                no_closure = split_mode in ("build-failure", "selected-attribution", "closure-non-tty", "non-tty", "noconfirm", "nodiff") or split_mode.startswith("recipe-")
                expected_closure_prompts = 0 if no_closure else 2 if split_mode == "closure-default-no" else 1
                if output.count("Use this exact upstream source snapshot as build input?") != expected_closure_prompts:
                    print(output)
                    raise SystemExit(f"ordinary Version split skipped/repeated exact closure approval: {case}")
                if split_mode in ("closure-default-no", "recipe-default-no"):
                    question = "Use this exact upstream source snapshot as build input?" if split_mode == "closure-default-no" else "Accept this reviewed upstream revision?"
                    if output.count(question) != 2 or output.count("Please answer yes, no, or cancel.") != 1:
                        print(output)
                        raise SystemExit(f"ordinary Version split blank input became approval or skipped retry/decline: {case}")
                if split_mode in ("newer", "su", "branch", "reordered", "legal-baseline"):
                    route = "-Su" if split_mode == "su" else "-Syu"
                    prefix = f"S673 ordinary Version split native {case} route={route} "
                    if len([line for line in output.splitlines() if line.startswith(prefix)]) != 1:
                        print(output)
                        raise SystemExit(f"ordinary Version split native typed evidence missing/repeated: {case}")
                if "rollback" in output.lower():
                    raise SystemExit(f"ordinary Version split partial claimed rollback: {case}")
            bootstrap_reasons = {
                "decline": "devel tracking bootstrap was declined; rerun when ready to review the source",
                "default-no": "devel tracking bootstrap was declined; rerun when ready to review the source",
                "advance-before-revalidation": "source/update observation changed before bootstrap; re-check the current state before retrying",
            }
            if policy_case in ("multi-decision-cancel", "multi-cancel"):
                if (f"{PACKAGE}: Cancelled" not in output or
                        not any(f"required child: {PACKAGE} (" in line and line.endswith("): Cancelled")
                                for line in output.splitlines())):
                    raise SystemExit(f"cancelled child lost its own status: {output}")
                if "prior work item stopped" in output:
                    raise SystemExit(f"bootstrap questions were still in progress: {output}")
            if policy_case == "multi-decision-cancel":
                if ("the shared devel tracking bootstrap did not proceed" in output or
                        "bootstrap-a-git: not attempted\n" not in output or
                        "required child: bootstrap-a-git (explicit): not attempted\n" not in output):
                    raise SystemExit(f"accepted item misreported after cancellation: {output}")
            if case == "split-both-mixed-decline":
                if ("The repository system upgrade completed." not in output or "AUR update: incomplete" not in output
                        or output.count("not attempted: the shared devel tracking bootstrap did not proceed") != 2 or "prior work item stopped" in output
                        or "result is inconsistent" in output or output.count("bootstrap was declined") != 1):
                    print(output)
                    raise SystemExit("shared bootstrap decline lost its ordinary child or completed prefix")
            if case in bootstrap_reasons:
                reason = bootstrap_reasons[case]
                if output.count(reason) != 1 or "AUR update: Cancelled" in output or "Error:" in output:
                    print(output)
                    raise SystemExit(f"bootstrap skip reason/classification was lost: {case}")
                if not output.index("AUR update:") < output.index("Attention-required details:") < output.index("PackageBase result:") < output.index(reason):
                    raise SystemExit(f"bootstrap attention/detail hierarchy drifted: {case}")
            if case == "decline" and "S607 retained InteractionUnavailable projection PASS" not in output:
                raise SystemExit("retained unavailable projection oracle did not run")
            if case in ("non-tty", "noconfirm"):
                if "Requires check: skipped: devel update requires check" not in output or "devel tracking bootstrap interaction was unavailable" in output or "AUR update: Cancelled" in output or "Error:" in output:
                    raise SystemExit(f"ineligible bootstrap invented a decision or failed: {case}")
            if case.startswith("observation-cancel-initial"):
                if ("The repository system upgrade completed." not in output or
                        "The AUR update was not attempted." not in output or
                        "Remote revision observation was cancelled." not in output or "Query failure" in output):
                    raise SystemExit(f"initial observation lost cancellation or completion: {output}")
            if policy_case in ("cancel", "eof", "review-cancel", "review-eof") or case.startswith("observation-cancel-"):
                if "AUR update: Cancelled" not in output or any(reason in output for reason in bootstrap_reasons.values()):
                    raise SystemExit(f"bootstrap cancellation became an optional skip: {case}")
            if case in ("acquire-cleanup", "review-decline-cleanup", "review-cancel-cleanup", "multi-pinned-review-q-cleanup"):
                if "Source acquisition/review workspace cleanup failed for PackageBase" not in output or "after a package transaction" in output:
                    print(output)
                    raise SystemExit(f"pre-transaction cleanup was misrepresented: {case}")
            if case in closure_failure_details:
                for detail in ("source closure acquisition failed during root source acquisition:",
                               "authoritative execution incomplete", *closure_failure_details[case]):
                    if detail not in output:
                        print(output)
                        raise SystemExit(f"closure acquisition CLI detail missing: {case}: {detail}")
                if "closure process output must not be dumped" in output or "Use this exact upstream source snapshot as build input?" in output:
                    raise SystemExit(f"closure acquisition failure leaked output or reached review: {case}")
            if case in topology_cases:
                if output.count("Use this exact upstream source snapshot as build input?") != 3:
                    raise SystemExit(f"representative snapshot acceptance was skipped/repeated: {case}")
                second = output.split("S564 second ordinary begin\n", 1)[1].split("S564 second ordinary end\n", 1)[0]
                if any(word in second for word in ("Warning:", "tracking baseline is missing", "Accept this", "Use this exact", "[y/N]")):
                    raise SystemExit(f"steady-state warning/prompt: {case}: {second}")
                if "The repository system upgrade and normal AUR update completed." not in second:
                    raise SystemExit(f"steady-state normal success presentation missing: {case}")
                if f"S564 topology {case} migration=Complete" not in output:
                    raise SystemExit(f"representative authority-chain oracle missing: {case}")
                for disposition in ("decline", "accept"):
                    begin = f"S564 ordinary changed {disposition} begin\n"
                    end = f"S564 ordinary changed {disposition} end\n"
                    if output.count(begin) != 1 or output.count(end) != 1:
                        raise SystemExit(f"ordinary lifecycle evidence missing: {case}/{disposition}")
                    ordinary = output.split(begin, 1)[1].split(end, 1)[0]
                    if ordinary.count("Use this exact upstream source snapshot as build input?") != 1:
                        raise SystemExit(f"ordinary source acceptance skipped/repeated: {case}/{disposition}")
                    if any(text in ordinary for text in (
                            "tracking baseline is missing", "Accept this full source review for devel tracking bootstrap?")):
                        raise SystemExit(f"ordinary update repeated Missing migration: {case}/{disposition}")
                if f"S564 ordinary {case} decline-preserved=1 update=Complete generation=2 same=UpToDate" not in output:
                    raise SystemExit(f"ordinary update/provenance oracle missing: {case}")
            if case in interaction_cases:
                if f"S564 FG1 {case.removeprefix('multi-')} PASS" not in output or output.count("Use this exact upstream source snapshot as build input?") != 1:
                    raise SystemExit(f"closure interaction oracle missing: {case}")
                expected = "review could not produce explicit acceptance" if case == "multi-pinned-review-no" else "AUR update: Cancelled"
                if expected not in output or "authoritative execution incomplete" in output:
                    print(output)
                    raise SystemExit(f"closure interaction presentation was flattened: {case}")
            if case.startswith("pinned-"):
                if f"S564 4B2 {case} PASS" not in output:
                    raise SystemExit(f"missing closure integration oracle: {case}")
                if output.count("Use this exact upstream source snapshot as build input?") != 1:
                    raise SystemExit(f"closure review was skipped/repeated: {case}")
            if case in ("supplemental", "supplemental-collision"):
                for reviewed_input in ("fix.patch", "config.toml", "reviewed-patch-applied", "reviewed-config"):
                    if reviewed_input not in output:
                        raise SystemExit(f"supplemental full review omitted {reviewed_input}")
            if "S553 lifecycle " in output:
                if output.count("tracking baseline is missing") != 1 or output.count("Accept this full source review for devel tracking bootstrap?") != 1:
                    raise SystemExit(f"migration/review prompt count changed on second ordinary update: {case}")
            if "malicious-old" in output:
                raise SystemExit(f"old cache bytes reached full review: {case}")
            for line in output.splitlines():
                if line.startswith(("S673 ", "S607 ", "S604 ", "S593 ", "S553 lifecycle ", "S564 4B2 ", "S564 FG1 ", "S564 topology ", "S564 ordinary ")):
                    print(line)
            print(f"S553 production {case} PASS")
        server.shutdown()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Upgrade recipe patches through the real CLI, Git, makepkg and ALPM fixture."""
import ctypes
import difflib
import hashlib
import json
import os
from pathlib import Path
import pty
import re
import select
import signal
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
import tomllib

from patch_cli_fixture import BINARY, REPO, Case, RECIPE, require, write

DIRECTORY_PROMPT = "Patch directory (absolute path or relative to the command's starting directory; '~' is not expanded):"
DIRECTORY_RULE = "Use an existing patch directory with an absolute path or a path relative to the command's starting directory; '~' is not expanded."


def recipe(base, version='2', child=None):
    return RECIPE.replace('patch-cli-base', base).replace('patch-cli-child', child or base).replace('pkgver=1', 'pkgver='+version)


class UpgradeCase(Case):
    def __init__(self, root, rpc, packages=('patch-upgrade',)):
        super().__init__(root, rpc)
        self.packages = packages
        self.recipes = {}
        self.git_log = root/'git-log'
        self.git_log.touch()
        self.env['PATCH_GIT_LOG'] = str(self.git_log)
        self.env['PATCH_REMOTES'] = str(root/'remotes')
        self.env['PATCH_SYSTEM_LOG'] = str(root/'system-log')
        write(root/'bin/sudo', '''#!/usr/bin/python3
import os, sys, shutil, tarfile
from pathlib import Path
args=sys.argv[1:]
root=Path(__file__).resolve().parents[1]
if os.environ.get('MOGUET_TEST_REGISTERED_PATCH_PREFLIGHT_BARRIER'):
    with open(root/'sudo-attempts','a') as trace: trace.write(repr(args)+'\\n')
if args[:2]==['pacman','-U'] and '--' in args:
    separator=args.index('--')
    if not set(args[2:separator]) <= {'--noconfirm','--needed','--asdeps','--asexplicit'}: raise SystemExit(125)
    for arg in args[separator+1:]:
        path=Path(arg)
        if not path.resolve().is_relative_to(root/'cache') or not tarfile.is_tarfile(path): raise SystemExit(125)
        with tarfile.open(path) as archive:
            if not archive.extractfile('.PKGINFO').read(): raise SystemExit(125)
        shutil.copyfile(path,root/'archives'/path.name)
    with open(root/'commands','a') as f: f.write(' '.join(args)+'\\n')
    raise SystemExit(0)
if args not in (['pacman','-Syu'], ['pacman','-Syu','--noconfirm'], ['pacman','-Su'], ['pacman','-Su','--noconfirm']):
    raise SystemExit(125)
with open(os.environ['PATCH_SYSTEM_LOG'],'a') as f: f.write(' '.join(args)+'\\n')
version=os.environ.get('PATCH_SYSTEM_VERSION')
if version:
    if not version.replace('-','').isdigit(): raise SystemExit(125)
    records=list((root/'db/local').glob('patch-upgrade-*'))
    if len(records)!=1 or records[0].resolve()!=records[0]: raise SystemExit(125)
    record=records[0]
    text=(record/'desc').read_text()
    old=text.split('%VERSION%\\n',1)[1].split('\\n',1)[0]
    (record/'desc').write_text(text.replace('%VERSION%\\n'+old+'\\n','%VERSION%\\n'+version+'\\n'))
    record.rename(record.parent/('patch-upgrade-'+version))
raise SystemExit(int(os.environ.get('PATCH_SYSTEM_EXIT','0')))
''', 0o755)
        write(root/'bin/git-fixture', '''#!/usr/bin/python3
import os, subprocess, sys
from pathlib import Path
args=sys.argv[1:]
root=Path(__file__).resolve().parents[1]
with open(root/'git-log','a') as f: f.write(' '.join(args)+'\\n')
expected_blob = os.environ.get('MOGUET_TEST_MISMATCH_SRCINFO_BLOB')
if (expected_blob and args[-3:] == ['cat-file', 'blob', expected_blob] and
        os.environ.get('MOGUET_TEST_TRUSTED_GIT_DISPLAY_COMMAND') == 'git cat-file blob <exact-metadata>'):
    with (root/'mismatched-blob').open('a') as log: print(expected_blob, file=log)
    sys.stdout.buffer.write(subprocess.check_output(['/usr/bin/git', *args]) + b'\\n')
    raise SystemExit(0)
operations=('clone','fetch','ls-remote')
index=next((i for i,a in enumerate(args) if a in operations),None)
canonical=None
if index is not None:
    if args[index]=='clone': args.insert(index+1,'--no-local')
    for i,a in enumerate(args):
        if a.startswith('https://aur.archlinux.org/') and a.endswith('.git'):
            canonical=a
            args[i]=str(root/'remotes'/a.rsplit('/',1)[1])
    if args[index]=='fetch' and canonical is None:
        url=subprocess.check_output(['/usr/bin/git','config','--local','--get','remote.origin.url'], text=True).strip()
        if not url.startswith('https://aur.archlinux.org/') or not url.endswith('.git'): raise SystemExit(125)
        # remote.origin.url is multi-valued: adding -c remote.origin.url
        # retains the canonical AUR URL and can fetch it first. Rewrite only
        # the transport while preserving the stored canonical identity.
        local_prefix=(root/'remotes').as_uri()+'/'
        args[index:index]=['-c','url.'+local_prefix+'.insteadOf=https://aur.archlinux.org/']
        index+=2
    args[index:index]=['-c','protocol.file.allow=always']
code=subprocess.call(['/usr/bin/git',*args])
if code==0 and 'clone' in args and canonical:
    code=subprocess.call(['/usr/bin/git','-C',args[-1],'remote','set-url','origin',canonical])
raise SystemExit(code)
''', 0o755)
        self.env['MOGUET_TEST_GIT_EXECUTABLE'] = str(root/'bin/git-fixture')
        for base in packages:
            self.add_upstream(base, recipe(base))
            self.install_record(base)

    def install_record(self, name, version='1-1', base=None):
        for previous in (self.root/'db/local').glob(name+'-*'):
            if previous.is_dir(): shutil.rmtree(previous)
        write(self.root/f'db/local/{name}-{version}/desc', f'%NAME%\n{name}\n\n%VERSION%\n{version}\n\n%BASE%\n{base or name}\n\n%ARCH%\nany\n\n%REASON%\n0\n\n%DESC%\nfixture\n\n')

    def add_upstream(self, base, contents, install_files=None):
        work=self.root/'upstreams'/base
        work.mkdir(parents=True, exist_ok=True)
        git=lambda *args: subprocess.run(['/usr/bin/git','-C',str(work),*args], check=True, capture_output=True)
        if not (work/'.git').exists():
            git('init','-q','-b','main')
            git('config','user.email','fixture@example.invalid')
            git('config','user.name','Fixture')
        write(work/'PKGBUILD', contents)
        for name, text in (install_files or {}).items():
            require('/' not in name and name.endswith('.install'), 'fixture install name is not top-level')
            write(work/name, text)
        result=subprocess.run(['/usr/bin/makepkg','--printsrcinfo'], cwd=work, env=self.env, text=True, capture_output=True, check=True)
        write(work/'.SRCINFO',result.stdout)
        git('add','PKGBUILD','.SRCINFO',*((install_files or {}).keys())); git('commit','-qm','recipe')
        remote=self.root/'remotes'/f'{base}.git'
        remote.parent.mkdir(exist_ok=True)
        if not remote.exists():
            subprocess.run(['/usr/bin/git','clone','--bare','-q',str(work),str(remote)],check=True,capture_output=True)
        else:
            git('push','-q',str(remote),'main')
        self.recipes[base]=contents

    def save(self, base, after=None, files=None, url=None):
        before=self.recipes[base]
        after=after or before.replace("pkgdesc='before'", "pkgdesc='custom'")
        material=self.material/base
        material.mkdir(exist_ok=True)
        if files is None:
            files={'one.patch': 'diff --git a/PKGBUILD b/PKGBUILD\n'+''.join(difflib.unified_diff(
                before.splitlines(True),after.splitlines(True),fromfile='a/PKGBUILD',tofile='b/PKGBUILD',n=1))}
        for name,text in files.items(): write(material/name,text)
        url=url or f'https://aur.archlinux.org/{base}.git'
        key=hashlib.sha256(b'moguet-aur-recipe-patch-v2\0aur\0'+url.encode()+b'\0'+base.encode()).hexdigest()
        record=self.root/'config/moguet/patches.d'/f'{key}.toml'
        entries=', '.join('{file='+json.dumps(name)+', sha256="'+hashlib.sha256(text.encode()).hexdigest()+'"}' for name,text in files.items())
        write(record, f'schema_version=2\nsource_kind="aur"\nsource_url={json.dumps(url)}\npackage_base={json.dumps(base)}\nmaterial_root={json.dumps(str(material))}\npatches=[{entries}]\n', 0o600)
        record.parent.chmod(0o700)
        record.parent.parent.chmod(0o700)
        return record,material

    def run_upgrade(self, route='upgrade-aur', choices=('y',), ok=True, tty=True, options=(), before_answer=None, allow_retained=False,
                    review_edit=False, save_choice='n', destination='patches', unsupported_edit=False, targets=(), scripted_answers=None, editor_sentinel=False):
        self.command_log.write_text(''); self.eval_log.write_text(''); self.build_log.write_text(''); self.git_log.write_text('')
        if route=='upgrade':
            for base in self.packages: write(self.root/'config/moguet/source-build.d'/base, '', 0o600)
            (self.root/'config/moguet').chmod(0o700)
            (self.root/'config/moguet/source-build.d').chmod(0o700)
        if review_edit:
            write(self.root/'bin/editor-fixture', '''#!/usr/bin/python3
import os, sys
from pathlib import Path
path=Path(sys.argv[-1])
text=path.read_text()
if path.name.endswith('.install'):
    text += '\\n# saved install marker\\n'
elif os.environ.get('PATCH_UNSUPPORTED_EDIT') == '1':
    text=''.join(line.rstrip('\\n')+' \\n' for line in text.splitlines(True))
elif os.environ.get('PATCH_EDIT_INSTALL') != 'only':
    text=text.replace("pkgdesc='before'", "pkgdesc='custom'")
path.write_text(text)
shape=os.environ.get('PATCH_INSTALL_TOPOLOGY')
if path.name=='PKGBUILD' and shape=='add':
    (path.parent/'added.install').write_text('post_install() { :; }\\n')
if path.name=='PKGBUILD' and shape=='nested':
    (path.parent/'nested').mkdir(exist_ok=True)
    (path.parent/'nested/hidden.install').write_text('post_install() { :; }\\n')
if path.name.endswith('.install') and shape=='mode':
    path.chmod(0o700)
if os.environ.get('PATCH_EDIT_SRCINFO') == '1':
    (path.parent/'.SRCINFO').write_text('pkgbase = patch-devel\\n\\tpkgver = 2\\n\\tpkgrel = 1\\n\\tarch = any\\npkgname = patch-devel\\n')
''', 0o755)
            self.env['EDITOR']=str(self.root/'bin/editor-fixture')
            self.env['VISUAL']=self.env['EDITOR']
            self.env['PATCH_UNSUPPORTED_EDIT']='1' if unsupported_edit else '0'
        self.answers = []
        argv=[BINARY,*([] if review_edit else ['--noedit']),*options,route,*targets]
        if not tty:
            result=subprocess.run(argv,input='yes\n',env=self.env,text=True,capture_output=True,timeout=60)
            code,text=result.returncode,result.stdout+result.stderr
        else:
            pid,fd=pty.fork()
            if pid==0:
                if review_edit: os.chdir(self.root)
                os.execve(BINARY,argv,self.env)
            output=bytearray(); answered=0; selection=0; destination_answered=False; deadline=time.monotonic()+70
            script = None if scripted_answers is None else {
                question: list(answers) if isinstance(answers, list) else [answers]
                for question, answers in scripted_answers.items()
            }
            sentinel_sent = False
            try:
                while True:
                    require(time.monotonic()<deadline,'PTY timeout: '+output.decode(errors='replace'))
                    ready,_,_=select.select([fd],[],[],.1)
                    if not ready: continue
                    try: data=os.read(fd,65536)
                    except OSError: data=b''
                    if not data: break
                    output.extend(data)
                    if editor_sentinel and not sentinel_sent and b'Accepting the displayed recipe' in output:
                        # Queue a real negative answer before the editor asks. The
                        # policy path cannot consume it or synthesize a replacement.
                        os.write(fd, b'n\n')
                        sentinel_sent = True
                    prompts=list(re.finditer(rb':: ([^\r\n]+?) \[(?:Y/n|y/N|y/n)\] ',output))
                    for match in prompts[answered:]:
                        question=match.group(1).decode(errors='replace')
                        if script is not None:
                            require(question in script, 'unexpected prompt: '+question)
                            answer = script[question].pop(0)
                            if not script[question]:
                                del script[question]
                        else:
                            answer='n' if question.startswith(('Show ', 'Edit ', 'Clean ', 'Rebuild ')) else 'y'
                            if review_edit and question=='Edit PKGBUILD?':
                                answer='n' if self.env.get('PATCH_EDIT_INSTALL')=='only' else 'y'
                            if review_edit and question.startswith('Edit install script '):
                                answer='y' if self.env.get('PATCH_EDIT_INSTALL') in ('only','both') else 'n'
                            if question=='Save this edit as patch customization?': answer=save_choice
                            if question.startswith('Apply saved patch customization to this update of '):
                                require(selection<len(choices),'unexpected repeated patch selection')
                                answer=choices[selection]; selection+=1
                        if before_answer: before_answer(question)
                        if answer is None:
                            require(sentinel_sent and question == 'Edit PKGBUILD?', 'missing queued editor answer')
                            answered += 1
                            continue
                        os.write(fd,b'\x04' if answer=='EOF' else (answer+'\n').encode())
                        self.answers.append((question, answer))
                        answered+=1
                    if (DIRECTORY_PROMPT+' ').encode() in output and not destination_answered:
                        os.write(fd,(destination+'\n').encode()); destination_answered=True
                _,status=os.waitpid(pid,0); code=os.waitstatus_to_exitcode(status)
            except BaseException:
                try: os.killpg(pid,signal.SIGKILL)
                except ProcessLookupError: pass
                os.waitpid(pid,0)
                raise
            finally: os.close(fd)
            require(not script, 'missing prompts: '+str(script))
            text=output.decode(errors='replace').replace('\r','')
        require((code==0)==ok,f'{argv}: exit={code}\n{text}\nGit (last calls):\n'+ '\n'.join(self.git_log.read_text().splitlines()[-8:]))
        if not allow_retained:
            require(not list((self.root/'cache/moguet').glob('.local-source-workspace*')), 'candidate was not cleaned')
        return text

    def native_install_effect(self):
        self.env['MOGUET_TEST_PATCH_NATIVE_DB']='1'
        write(self.root/'native-db-fixture','moguet-upgrade-patch-cli\n')

    def probe_aur(self,base='patch-upgrade',version='2'):
        with tarfile.open(self.root/'archives'/f'{base}-{version}-1-any.pkg.tar') as archive:
            return archive.extractfile('usr/share/patch-cli/probe').read().decode()


def check_detached_build_daemon(case):
    # Check the actual checkout flock at both sides of the build boundary.
    # Keep a copy of its locked OFD, as a daemon that does not close FDs might.
    write(case.root/'bin/checkout-lease-probe', '''#!/usr/bin/python3
import fcntl, os, subprocess, sys, time
from pathlib import Path
root = Path(__file__).resolve().parents[1]
checkout = root/'cache/moguet/patch-upgrade'
if sys.argv[1] == 'hold':
    deadline = time.monotonic() + 30
    while not (root/'release-daemon').exists():
        if time.monotonic() >= deadline:
            raise SystemExit(1)
        time.sleep(.02)
    raise SystemExit(0)
probe = os.open(checkout, os.O_RDONLY | os.O_DIRECTORY)
try:
    try:
        fcntl.flock(probe, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        pass
    else:
        raise SystemExit('PackageBase lease was available during ' + sys.argv[1])
finally:
    os.close(probe)
record = root/'daemon-fd'
if sys.argv[1] == 'build' and not record.exists():
    guards = [int(entry.name) for entry in Path('/proc/self/fd').iterdir()
              if entry.exists() and entry.samefile(checkout) and
              ' FLOCK ' in (Path('/proc/self/fdinfo')/entry.name).read_text()]
    if len(guards) != 1:
        raise SystemExit('expected one inherited checkout flock FD: ' + str(guards))
    guard, = guards
    child = subprocess.Popen([__file__, 'hold'], cwd='/', start_new_session=True, pass_fds=(guard,),
                             stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    record.write_text(f'{child.pid} {guard}')
''', 0o755)
    write(case.root/'bin/makepkg', '''#!/bin/sh
if [ "$1" = -sc ]; then checkout-lease-probe build || exit $?; fi
exec /usr/bin/makepkg "$@"
''', 0o755)
    case.env['MOGUET_TEST_EXPECT_LOCKED_PACKAGE_BASE'] = 'patch-upgrade'

    libc = ctypes.CDLL(None, use_errno=True)
    pr_set_child_subreaper, pr_get_child_subreaper = 36, 37
    original = ctypes.c_int()
    require(libc.prctl(pr_get_child_subreaper, ctypes.byref(original), 0, 0, 0) == 0 and
            libc.prctl(pr_set_child_subreaper, 1, 0, 0, 0) == 0, 'could not adopt fixture daemon')
    record = case.root/'daemon-fd'
    try:
        # The install stub leaves the installed DB at v1. The second actual
        # upgrade must acquire the same PackageBase while the first daemon lives.
        for _ in range(2):
            case.run_upgrade('-Syu', choices=())
            require(case.probe_aur() == '2:before:stock' and
                    'checkout locked during pacman -U' in case.command_log.read_text().splitlines(),
                    'detached build did not retain its lease through the install stub')
            require(not list((case.root/'cache/moguet').glob('.artifact-workspace~*')),
                    'successful install retained the artifact workspace')
            pid, guard = record.read_text().split()
            inherited = Path('/proc', pid, 'fd', guard)
            require(inherited.exists() and inherited.samefile(case.root/'cache/moguet/patch-upgrade'),
                    'transaction waited for the daemon or closed its inherited checkout FD')
    finally:
        try:
            (case.root/'release-daemon').touch()
            if record.exists():
                try:
                    _, status = os.waitpid(int(record.read_text().split()[0]), 0)
                except ChildProcessError:
                    # Before the fix the supervisor itself reaps the daemon
                    # after its timeout, and the liveness assertion fails.
                    pass
                else:
                    require(os.waitstatus_to_exitcode(status) == 0, 'fixture daemon did not exit normally')
        finally:
            require(libc.prctl(pr_set_child_subreaper, original.value, 0, 0, 0) == 0, 'could not restore fixture subreaper')


def fixture_oid(case, base, revision='HEAD'):
    return subprocess.check_output(
        ['/usr/bin/git', '-C', case.root/'upstreams'/base, 'rev-parse', revision], text=True).strip()


MIXED_CHOICES = {
    'patch-second': ('n', '3:before:stock'),
    'patch-upgrade': ('y', '3:custom:stock'),
}


def assert_mixed_reviews(tips, answers, notices, artifacts, records):
    expected = sorted(MIXED_CHOICES)
    require(sorted(tips) == expected, 'incorrect Git fixture bases')
    require(sorted(answers) == sorted((base, pair[0]) for base, pair in MIXED_CHOICES.items()),
            'patch question/answer differs by base')
    require(sorted(notices) == sorted(tips.items()), 'policy notice base or OID differs')
    require(sorted(artifacts) == sorted((base, '3-1', pair[1]) for base, pair in MIXED_CHOICES.items()),
            'artifact identity/version/payload differs by base')
    require(sorted(base for base, record in records) == expected, 'missing or duplicate R')
    for base, record in records:
        require(record == dict(schema_version=2, source_kind='aur', package_base=base,
                               canonical_git_remote=f'https://aur.archlinux.org/{base}.git',
                               reviewed_commit=tips[base], acceptance_origin='policy_cli'),
                f'wrong successor R for {base}: {record}')


def check_mixed_evidence(case, tips, baseline, text):
    notices = re.findall(r'Accepting the displayed recipe for ([^ ]+) at exact revision ([0-9a-f]+) under the command-line policy\.', text)
    require(text.count('Accepting the displayed recipe') == len(notices), 'malformed policy notice')
    answers = [(q.removeprefix('Apply saved patch customization to this update of ').removesuffix('?'), answer)
               for q, answer in case.answers if q.startswith('Apply saved patch customization')]
    artifacts = []
    for path in (case.root/'archives').glob('*-3-1-any.pkg.tar'):
        with tarfile.open(path) as archive:
            info = archive.extractfile('.PKGINFO').read().decode().splitlines()
            name, = [line.removeprefix('pkgname = ') for line in info if line.startswith('pkgname = ')]
            version, = [line.removeprefix('pkgver = ') for line in info if line.startswith('pkgver = ')]
            require(all(line == 'pkgbase = '+name for line in info if line.startswith('pkgbase = ')), 'archive PackageBase differs')
            artifacts.append((name, version, archive.extractfile('usr/share/patch-cli/probe').read().decode()))
    records = []
    generations = {}
    for base, (raw, initial_tip) in baseline.items():
        directory = case.root/'state/moguet/reviewed-sources/aur'/base
        initial = directory/'1.toml'
        require(initial.read_bytes() == raw and tomllib.loads(raw.decode()) == dict(
            schema_version=1, source_kind='aur', package_base=base, canonical_git_remote=f'https://aur.archlinux.org/{base}.git',
            reviewed_commit=initial_tip), 'incorrect manual predecessor')
        st = initial.stat()
        seconds, ns = divmod(st.st_ctime_ns, 10**9)
        successor = f'2.{st.st_dev}-{st.st_ino}-{seconds}-{ns}.{hashlib.sha256(raw).hexdigest()}.toml'
        require({p.name for p in directory.iterdir()} == {'1.toml', successor}, 'incorrect generation or predecessor binding')
        successor_text = (directory/successor).read_text()
        records.append((base, tomllib.loads(successor_text)))
        generations[base] = {successor:successor_text}
    assert_mixed_reviews(tips, answers, notices, artifacts, records)
    print('[mixed base evidence]', json.dumps(dict(tips=tips, answers=answers, notices=notices, artifacts=artifacts,
          records=generations, baseline={base:raw.decode() for base,(raw, _) in baseline.items()})), flush=True)
    # Exercise the same oracle on copies of the observed evidence.
    changed = [(name, ver, payload) for (name, ver, _), (_, _, payload) in zip(artifacts, reversed(artifacts))]
    for label, args in (
        ('swapped', (answers, notices, changed, records)),
        *((payload, (answers, notices, [(n,v,payload) for n,v,_ in artifacts], records))
          for payload in ('3:before:stock','3:custom:stock')),
        ('notice OID', (answers, [(notices[0][0], '0'*40), notices[1]], artifacts, records)),
        ('record OID', (answers, notices, artifacts, [(records[0][0],records[0][1] | {'reviewed_commit':'0'*40}),records[1]])),
        ('record base', (answers, notices, artifacts, [(records[0][0],records[0][1] | {'package_base':records[1][0]}),records[1]])),
        ('duplicate', (answers, notices + notices[:1], artifacts, records)),
        ('missing', (answers, notices, artifacts, records[:1])),
    ):
        try:
            assert_mixed_reviews(tips, *args)
        except AssertionError:
            print('  ok: mixed evidence rejected '+label, flush=True)
        else:
            raise AssertionError('mixed oracle accepted '+label)


def check_local_dependency_and_metadata(root, rpc, prompt, notice):
    base = 'patch-upgrade'
    case = UpgradeCase(root/'policy-local-dependency', rpc, ())
    write(case.root/'config/moguet/config.toml', 'schema_version=1\n[review]\nauto_accept_upstream=true\n', 0o600)
    case.add_upstream(base, recipe(base))
    write(case.source/'PKGBUILD', RECIPE.replace('depends=()', "depends=('patch-upgrade')"))
    info = subprocess.check_output(['/usr/bin/makepkg', '--printsrcinfo'], cwd=case.source, env=case.env, text=True)
    write(case.source/'.SRCINFO', info)
    local = dict(route='build', targets=('--local', str(case.source)), ok=False, scripted_answers={prompt:'q'})
    state = case.root/'state/moguet/reviewed-sources/aur'/base
    def snapshot(directory):
        return {p.name:p.read_bytes() for p in directory.glob('*.toml')}
    text = case.run_upgrade(**local)
    require(not snapshot(state) and notice not in text, 'initial local cancellation advanced R')
    initial_text = case.run_upgrade(route='build', targets=(base,), scripted_answers={prompt:'y'})
    require(notice not in initial_text and case.probe_aur(base, '2') == '2:before:stock' and case.command_log.read_text(),
            'original standalone preparation failed its initial manual build/install control')
    before = snapshot(state)
    require(set(before) == {'1.toml'} and tomllib.loads(before['1.toml'].decode())['reviewed_commit'] == fixture_oid(case, base),
            'local dependency lacks an exact manual baseline')
    case.add_upstream(base, recipe(base, '3'))
    text = case.run_upgrade(**local)
    print('[local dependency forward cancellation]', text, '[retained R]', before['1.toml'].decode(), flush=True)
    require('Interactive confirmation stopped the current operation.' in text and notice not in text and snapshot(state) == before and not case.build_log.read_text() and not case.command_log.read_text(),
            'local dependency update accepted or continued after q: '+text)
    text = case.run_upgrade(route='-S', options=('--aur','--cleanbuild'), targets=('--needed', '--', base), scripted_answers={})
    require(f'{notice} for {base} at exact revision {fixture_oid(case, base)} under the configuration policy.' in text and
            'No canonical AUR recipe' not in text and any(tomllib.loads(raw.decode()).get('acceptance_origin')=='policy_config'
            for raw in snapshot(state).values()), 'remote positive control lost the eligible update: '+text)
    print('  ok: local dependency q retained exact R, same remote --needed -- target accepted via configuration', flush=True)

    case = UpgradeCase(root/'policy-early-srcinfo', rpc)
    state = case.root/'state/moguet/reviewed-sources/aur'/base
    case.run_upgrade(options=('--auto-accept-upstream',), scripted_answers={prompt:'y'})
    before = snapshot(state)
    case.add_upstream(base, recipe(base,'3'))
    blob = fixture_oid(case, base, 'HEAD:.SRCINFO')
    case.env['MOGUET_TEST_MISMATCH_SRCINFO_BLOB'] = blob
    text = case.run_upgrade(options=('--auto-accept-upstream',), ok=False, scripted_answers={prompt:'q'})
    require('AUR update: Cancelled' in text and (case.root/'mismatched-blob').read_text().splitlines() == [blob] and notice not in text and
            snapshot(state) == before and set(before) == {'1.toml'} and not case.build_log.read_text() and not case.command_log.read_text(),
            'exact metadata mismatch did not stop on manual q: '+text)
    print('[early .SRCINFO]', blob, '[retained R sha256]', hashlib.sha256(before['1.toml']).hexdigest(), text, flush=True)
    print('  ok: early .SRCINFO blob mismatch fell back to manual review, q retained R', flush=True)


def check_review_policy(root, rpc, *, refusals=False):
    package = 'patch-upgrade'
    prompt = 'Accept this reviewed upstream revision?'
    notice = 'Accepting the displayed recipe'
    positive = '--auto-accept-upstream'
    negative = '--no-auto-accept-upstream'
    for name, configured, overrides, origin in (
            ('default', None, (), None),
            ('negative', True, (negative, negative), None),
            ('cli', False, (positive, positive), 'policy_cli'),
            ('config', True, ('--diff',), 'policy_config')):
        case = UpgradeCase(root/('review-policy-'+name), rpc)
        config_path = case.root/'config/moguet/config.toml'
        if configured is not None:
            diff = 'skip' if name == 'config' else 'prompt'
            config_bytes = f'schema_version=1\n[review]\ndiff="{diff}"\nauto_accept_upstream={str(configured).lower()}\n'
            write(config_path, config_bytes, 0o600)
        if refusals:
            state = case.root/'state/moguet/reviewed-sources/aur'/package
            # Declining the record can still install. Cancellation must not.
            for answer in ('q', 'EOF', 'n'):
                declined = answer == 'n'
                text = case.run_upgrade(options=overrides, ok=declined, scripted_answers={prompt: answer})
                require(not list(state.glob('*.toml')) and notice not in text,
                        'initial refusal advanced review history: '+text)
                require(bool(case.build_log.read_text()) == declined and
                        bool(case.command_log.read_text()) == declined,
                        'initial refusal crossed the wrong execution boundary: '+text)
            continue
        makepkg_argv = case.root/'makepkg-argv'
        case.env['RECIPE_MAKEPKG_ARGV'] = str(makepkg_argv)
        write(case.root/'bin/makepkg', """#!/usr/bin/python3
import json, os, sys
with open(os.environ['RECIPE_MAKEPKG_ARGV'], 'a') as log:
    print(json.dumps(sys.argv[1:]), file=log)
os.execv('/usr/bin/makepkg', ['makepkg', *sys.argv[1:]])
""", 0o755)
        state = case.root/'state/moguet/reviewed-sources/aur'/package
        first = case.run_upgrade(options=overrides, scripted_answers={prompt: 'y'})
        initial = state/'1.toml'
        initial_bytes = initial.read_bytes()
        initial_record = tomllib.loads(initial_bytes.decode())
        require(initial_record['schema_version'] == 1 and 'acceptance_origin' not in initial_record and notice not in first,
                'initial review must be manual/v1: '+first)

        case.add_upstream(package, recipe(package, '3'))
        oid = subprocess.check_output(['/usr/bin/git', '-C', case.root/'upstreams'/package, 'rev-parse', 'HEAD'], text=True).strip()
        answers = {'Edit PKGBUILD?': None} if origin else {prompt: 'y'}
        # --cleanbuild selects the existing build mode without an additional
        # clean/rebuild question. Editor No leaves the source bytes intact.
        text = case.run_upgrade(options=(*overrides, '--cleanbuild'), review_edit=bool(origin),
                                scripted_answers=answers, editor_sentinel=bool(origin))
        records = list(state.glob('2*.toml'))
        require(initial.read_bytes() == initial_bytes and len(records) == 1, 'generation chain changed unexpectedly')
        record = tomllib.loads(records[0].read_text())
        require(record['reviewed_commit'] == oid and record.get('acceptance_origin') == origin and
                record['schema_version'] == (2 if origin else 1), 'incorrect persisted origin/revision: '+str(record))
        require(case.probe_aur(version='3') == '3:before:stock', 'queued editor No was lost')
        if origin:
            require(text.index('overall review readiness: complete') < text.index('+pkgver=3') < text.index(notice)
                    < text.index('Edit PKGBUILD?') and prompt not in text and text.count(notice) == 1,
                    'policy presentation sequence differs: '+text)
            require(oid in text[text.index(notice):text.index('Edit PKGBUILD?')], 'notice omitted the exact revision')
        else:
            require(notice not in text, 'manual acceptance emitted policy notice')
        if configured is not None:
            require(config_path.read_text() == config_bytes, 'invocation override changed persistent config')
        require(positive not in case.command_log.read_text() and negative not in case.command_log.read_text(), 'pacman received policy flag')
        commands = [json.loads(line) for line in makepkg_argv.read_text().splitlines()]
        require(commands and all(positive not in args and negative not in args for args in commands),
                'makepkg received policy option')
        # CTest retains this fixture output for independent comparison of the
        # PTY presentation, recorded origins and the external command boundary.
        print(f'[{name}] initial review\n{first}\n[{initial.name}]\n{initial_bytes.decode()}')
        print(f'[{name}] forward update\n{text}\n[{records[0].name}]\n{records[0].read_text()}')
        print(f'[{name}] pacman\n{case.command_log.read_text()}makepkg argv\n{makepkg_argv.read_text()}')
        print(f'  ok: {name}: generation 1 manual/v1 -> {oid} v{record["schema_version"]}/{origin or "manual"}', flush=True)

    if refusals:
        return
    case = UpgradeCase(root/'policy-authoritative-devel', rpc)
    case.run_upgrade(options=(positive,), scripted_answers={prompt:'y'})
    state = case.root/'state/moguet/reviewed-sources/aur'/package
    prior = {p.name:p.read_bytes() for p in state.iterdir()}
    case.add_upstream(package, recipe(package, '3').replace('depends=()', "depends=()\nsource=('git+https://example.invalid/upstream.git')\nsha256sums=('SKIP')"))
    text = case.run_upgrade(options=(positive,), ok=False, scripted_answers={prompt:'q'})
    require(notice not in text and not case.build_log.read_text() and not case.command_log.read_text() and
            {p.name:p.read_bytes() for p in state.iterdir()} == prior, 'authoritative devel bypassed manual acceptance')

    # The same Git-shaped recipe can be accepted by an ordinary --needed
    # work item. Stop its build at the makepkg boundary before any source
    # download, then re-enter the authoritative route against that exact R.
    write(case.root/'bin/makepkg', """#!/bin/sh
case "$1" in --packagelist|--printsrcinfo) exec /usr/bin/makepkg "$@" ;; *) exit 89 ;; esac
""", 0o755)
    text = case.run_upgrade(route='-S', targets=('--needed',package), options=('--aur',positive,'--cleanbuild'),
                            ok=False, scripted_answers={})
    records = list(state.glob('2*.toml'))
    require(notice in text and len(records) == 1 and tomllib.loads(records[0].read_text())['acceptance_origin'] == 'policy_cli',
            'ordinary route did not establish the policy baseline: '+text)
    prior = {p.name:p.read_bytes() for p in state.iterdir()}
    full_prompt = 'Accept this complete recipe review manually for this build?'
    text = case.run_upgrade(options=(positive,), ok=False, scripted_answers={full_prompt:'q'})
    require('PKGBUILD' in text and notice not in text and not case.build_log.read_text() and
            {p.name:p.read_bytes() for p in state.iterdir()} == prior, 'same-target policy record skipped manual review')
    print('[same-target manual-only review]\n'+text)
    print('  ok: authoritative devel forward and same-target full review stopped on manual q', flush=True)

    check_local_dependency_and_metadata(root, rpc, prompt, notice)

    case = UpgradeCase(root/'policy-mixed-patches', rpc, (package, 'patch-second'))
    case.run_upgrade(scripted_answers={prompt:['y','y']})
    baseline = {base: ((case.root/'state/moguet/reviewed-sources/aur'/base/'1.toml').read_bytes(), fixture_oid(case,base)) for base in case.packages}
    for base in case.packages:
        case.add_upstream(base, recipe(base, '3'))
        case.save(base)
    text = case.run_upgrade(options=(positive,'--cleanbuild'), scripted_answers={
        'Apply saved patch customization to this update of patch-second?': 'n',
        'Apply saved patch customization to this update of patch-upgrade?': 'y',
        'Evaluate PKGBUILD metadata with makepkg --printsrcinfo?': 'y',
        'Evaluate patched PKGBUILD metadata with makepkg --printsrcinfo?': 'y',
        'Proceed with build?': 'y',
    })
    require(prompt not in text, 'unexpected manual recipe prompt')
    check_mixed_evidence(case, {base:fixture_oid(case, base) for base in case.packages}, baseline, text)
    print('  ok: independently declined and accepted patches with two policy-reviewed forward updates', flush=True)

    for route in ('upgrade-aur', 'upgrade-all', '-Su', '-Syu'):
        case = UpgradeCase(root/('policy-no-updates-'+route), rpc)
        case.install_record(package, '2-1')
        if route == 'upgrade-all':
            # This isolated repository transaction really changes the local DB.
            # No AUR work is selected once the post-transaction query runs.
            case.env['PATCH_SYSTEM_VERSION'] = '3-1'
        text = case.run_upgrade(route=route, options=(positive,), scripted_answers={})
        if route == 'upgrade-all':
            require((case.root/'db/local'/f'{package}-3-1/desc').is_file(), 'repository-only change missing')
        require('No canonical AUR recipe updates were selected for execution.' in text and notice not in text and not case.git_log.read_text() and not case.command_log.read_text() and
                not (case.root/'state/moguet/reviewed-sources/aur'/package).exists(),
                'no-update operation fabricated acceptance: '+text)
        if route in ('-Su', '-Syu', 'upgrade-all'):
            require((case.root/'system-log').read_text().strip() in ('pacman -Su', 'pacman -Syu'),
                    'legitimate repository phase did not run exactly once: '+route)
        print('  ok: '+route+' with no AUR updates created no acceptance', flush=True)


with tempfile.TemporaryDirectory(prefix='moguet-upgrade-patch-cli-') as temporary:
    root=Path(temporary)
    names=('patch-upgrade','patch-second','patch-split-child','patch-split-base','patch-devel','patch-forced-git',
           'patch-blocked-git','patch-cycle-a','patch-cycle-b','patch-provider','patch-consumer',
           'patch-new-root','patch-new-dep','patch-unused-root','patch-unused-b','patch-unused-c','patch-external-root','patch-pref-blocked')
    packages={name:{'Name':name,'PackageBase': 'patch-split-base' if name=='patch-split-child' else name,
                    'Version':'1-1' if name in ('patch-forced-git','patch-blocked-git') else '2-1','Description':'fixture','Depends':[],'MakeDepends':[], 'CheckDepends':[],
                    'Provides':[], 'Conflicts':[], 'Replaces':[], 'Maintainer':'fixture'} for name in names}
    packages['patch-cycle-a']['Depends']=['patch-cycle-b']
    packages['patch-unused-b']['Depends']=['patch-unused-c']
    packages['patch-provider']['Provides']=['old-virtual']
    packages['patch-external-root']['Depends']=['patch-upgrade']
    packages['patch-pref-blocked']['Depends']=['missing-stock-dependency']
    fixture=root/'rpc.json'; fixture.write_text(json.dumps({'packages':packages, 'providers': {'old-virtual':['patch-provider']}}))
    port=root/'port'
    server=subprocess.Popen([sys.executable,str(REPO/'tests/aur_rpc_fixture_server.py'),str(fixture),str(port)],stdout=subprocess.DEVNULL)
    try:
        deadline=time.monotonic()+10
        while not port.exists():
            require(server.poll() is None and time.monotonic()<deadline,'RPC fixture failed'); time.sleep(.02)
        rpc='http://127.0.0.1:'+port.read_text().strip()+'/rpc/'
        if sys.argv[2:] in (['reviewed-source-policy'], ['review-refusals']):
            check_review_policy(root, rpc, refusals=sys.argv[2] == 'review-refusals')
            sys.exit(0)
        require(not sys.argv[2:], 'unknown fixture selection')
        # #650 producer: actual review/editor/Proceed -> separate Save consent,
        # native makepkg identity/build/archive and existing #649 later reuse.
        for shape, save in (('ordinary','n'), ('ordinary','y'), ('unsupported','n'), ('unsupported','y')):
            c=UpgradeCase(root/f'generated-{shape}-{save}',rpc)
            # Stable upstream context around pkgdesc is independent of version.
            # A version change within the generated hunk must remain conflict.
            producer_recipe=lambda version: recipe('patch-upgrade',version).replace('pkgrel=1\n',
                'pkgrel=1\n# stable review context one\n# stable review context two\n# stable review context three\n')
            c.add_upstream('patch-upgrade',producer_recipe('2'))
            existing_material={p.name:p.read_bytes() for p in c.material.iterdir()}
            text=c.run_upgrade(review_edit=True,save_choice=save,unsupported_edit=shape=='unsupported',
                               ok=not (shape=='unsupported' and save=='y'))
            require(text.count('Save this edit as patch customization?')==1, 'ordinary reviewed edit missed or repeated Save prompt')
            if shape=='unsupported' and save=='y':
                require('generation or exact reproduction verification failed' in text and not c.build_log.read_text() and
                        not c.command_log.read_text() and not list(c.material.glob('PKGBUILD-*.patch')),
                        'unsupported Yes did not stop at generation: '+text+'\nbuilds='+c.build_log.read_text()+
                        '\ncommands='+c.command_log.read_text()+'\nmaterial='+str(list(c.material.iterdir())))
                continue
            require(c.probe_aur()==('2:custom:stock' if shape=='ordinary' else '2:before:stock'), 'current build lost the accepted edit')
            records=list((c.root/'config/moguet/patches.d').glob('*.toml'))
            if save=='n':
                require(not records and not list(c.material.glob('PKGBUILD-*.patch')) and DIRECTORY_PROMPT not in text, 'Save No performed persistence')
            else:
                require(text.count(DIRECTORY_PROMPT)==1, 'Save destination prompt lost path rules')
                generated=list(c.material.glob('PKGBUILD-*.patch'))
                require(len(records)==1 and len(generated)==1, 'explicit Save Yes did not register ordinary AUR')
                record=records[0].read_text(); material=generated[0]
                require(str(c.material) in record and hashlib.sha256(material.read_bytes()).hexdigest() in record,
                        'relative command-start destination or expected digest lost')
                c.add_upstream('patch-upgrade',producer_recipe('3'))
                c.run_upgrade()
                require(c.probe_aur(version='3')=='3:custom:stock', '#649 could not reuse the generated customization')
            require(all((c.material/name).read_bytes()==data for name,data in existing_material.items()),
                    'save modified unrelated user material')
        # #665: an existing top-level install script is a separate material in
        # the same ordered AUR v2 association; both later replay paths use a
        # genuine pinned fixture version transition, not a fabricated public update.
        for shape in ('install-only', 'pkgbuild-and-install'):
            c=UpgradeCase(root/('generated-'+shape),rpc)
            original_install="post_install() {\n  :\n}\n"
            recipe_with_install=lambda version: recipe('patch-upgrade',version).replace(
                'pkgrel=1\n',
                'pkgrel=1\n# stable install context one\n# stable install context two\n# stable install context three\n').replace(
                'depends=()\n', 'depends=()\ninstall=patch-upgrade.install\n')
            c.add_upstream('patch-upgrade',recipe_with_install('2'),
                           {'patch-upgrade.install':original_install})
            c.env['PATCH_EDIT_INSTALL']='only' if shape=='install-only' else 'both'
            text=c.run_upgrade(review_edit=True,save_choice='y')
            require(text.count('Save this edit as patch customization?')==1,
                    'install edit missed explicit Save consent')
            records=list((c.root/'config/moguet/patches.d').glob('*.toml'))
            require(len(records)==1, 'install edit did not register one logical series')
            material_names=[p.name for p in c.material.glob('*.patch')]
            install_names=[name for name in material_names if name.startswith('INSTALL-')]
            pkgbuild_names=[name for name in material_names if name.startswith('PKGBUILD-')]
            require(len(install_names)==1 and len(pkgbuild_names)==(0 if shape=='install-only' else 1),
                    'generated install material set mismatch')
            if shape!='install-only':
                require(records[0].read_text().index('PKGBUILD-') < records[0].read_text().index('INSTALL-'),
                        'combined material order changed')
            for name in install_names+pkgbuild_names:
                require(hashlib.sha256((c.material/name).read_bytes()).hexdigest() in records[0].read_text(),
                        'install series digest missing from association')
            with tarfile.open(c.root/'archives/patch-upgrade-2-1-any.pkg.tar') as archive:
                require(b'# saved install marker' in archive.extractfile('.INSTALL').read(),
                        'current build lost accepted install edit')
            c.add_upstream('patch-upgrade',recipe_with_install('3'),
                           {'patch-upgrade.install':original_install})
            c.run_upgrade()
            with tarfile.open(c.root/'archives/patch-upgrade-3-1-any.pkg.tar') as archive:
                require(b'# saved install marker' in archive.extractfile('.INSTALL').read(),
                        'future Apply lost saved install edit')
            require(c.probe_aur(version='3')==
                    ('3:before:stock' if shape=='install-only' else '3:custom:stock'),
                    'future replay changed PKGBUILD material selection')
            if shape=='pkgbuild-and-install':
                c.add_upstream('patch-upgrade',recipe_with_install('4'),
                               {'patch-upgrade.install':"post_install() {\n  echo upstream-change\n}\n"})
                failed=c.run_upgrade(ok=False)
                require('Saved recipe patch application failed' in failed and
                        not c.build_log.read_text() and not c.command_log.read_text() and
                        not (c.root/'archives/patch-upgrade-4-1-any.pkg.tar').exists(),
                        'second material failure built a partial candidate or used stock fallback')
        for topology in ('add','nested','mode'):
            c=UpgradeCase(root/('generated-install-unsupported-'+topology),rpc)
            c.add_upstream('patch-upgrade',
                           recipe('patch-upgrade').replace('depends=()\n',
                               'depends=()\ninstall=patch-upgrade.install\n'),
                           {'patch-upgrade.install':"post_install() {\n  :\n}\n"})
            c.env['PATCH_EDIT_INSTALL']='only' if topology=='mode' else 'both'
            c.env['PATCH_INSTALL_TOPOLOGY']=topology
            text=c.run_upgrade(review_edit=True,save_choice='y',ok=False)
            require(text.count('Save this edit as patch customization?')==1 and
                    'generation or exact reproduction verification failed' in text and
                    not list((c.root/'config/moguet/patches.d').glob('*.toml')) and
                    not list(c.material.glob('INSTALL-*.patch')) and
                    not list(c.material.glob('PKGBUILD-*.patch')) and
                    not c.build_log.read_text() and not c.command_log.read_text(),
                    'unsupported install topology persisted or reached build: '+topology)
        c=UpgradeCase(root/'generated-install-save-no',rpc)
        c.add_upstream('patch-upgrade',
                       recipe('patch-upgrade').replace('depends=()\n',
                           'depends=()\ninstall=patch-upgrade.install\n'),
                       {'patch-upgrade.install':"post_install() {\n  :\n}\n"})
        c.env['PATCH_EDIT_INSTALL']='only'
        text=c.run_upgrade(review_edit=True,save_choice='n')
        require(text.count('Save this edit as patch customization?')==1 and
                not list((c.root/'config/moguet/patches.d').glob('*.toml')) and
                not list(c.material.glob('INSTALL-*.patch')) and
                DIRECTORY_PROMPT not in text,
                'install-only Save No persisted material')
        with tarfile.open(c.root/'archives/patch-upgrade-2-1-any.pkg.tar') as archive:
            require(b'# saved install marker' in archive.extractfile('.INSTALL').read(),
                    'install-only Save No lost invocation-local edit')
        # Source environment promotion never supplies the separate recipe Save consent.
        for patch_choice in ('n', 'y'):
            c=UpgradeCase(root/('environment-promotion-patch-'+patch_choice),rpc)
            # Keep PATH-resolved Git subprocesses in the same local fixture.
            # Managed Git separately uses the explicit test executable hook.
            shutil.copyfile(c.root/'bin/git-fixture', c.root/'bin/git')
            (c.root/'bin/git').chmod(0o755)
            text=c.run_upgrade(route='build',targets=('patch-upgrade','CUSTOM=first','CUSTOM=second','EMPTY=','--save-preference'),
                               review_edit=True,save_choice=patch_choice)
            preference=c.root/'config/moguet/source-build.d/patch-upgrade'
            require(preference.read_text()=='CUSTOM="first"\nCUSTOM="second"\nEMPTY=""\n',
                    'recipe edit was included in environment preference')
            require(text.count('Save this edit as patch customization?')==1,
                    'environment promotion changed separate patch consent')
            records=list((c.root/'config/moguet/patches.d').glob('*.toml'))
            require(len(records)==(1 if patch_choice=='y' else 0),
                    'environment promotion supplied implicit patch consent')
            c.run_upgrade(route='build',targets=('patch-upgrade','--use-preference'),options=('--nodiff',))
            require(preference.read_text()=='CUSTOM="first"\nCUSTOM="second"\nEMPTY=""\n',
                    'preference reuse changed saved bytes')
        for spelling in ('absolute', 'literal-tilde'):
            c=UpgradeCase(root/('generated-'+spelling),rpc)
            destination=c.material if spelling=='absolute' else c.root/'~'/'patches'
            destination.mkdir(parents=True,exist_ok=True)
            home_destination=c.root/'home/patches'
            home_destination.mkdir()
            text=c.run_upgrade(review_edit=True,save_choice='y',
                               destination=str(destination) if spelling=='absolute' else '~/patches')
            records=list((c.root/'config/moguet/patches.d').glob('*.toml'))
            generated=list(destination.glob('PKGBUILD-*.patch'))
            require(text.count(DIRECTORY_PROMPT)==1 and len(records)==1 and len(generated)==1 and
                    str(destination) in records[0].read_text() and c.probe_aur()=='2:custom:stock',
                    'absolute/literal-tilde destination changed save behavior: '+spelling+'\n'+text)
            require(not list(home_destination.iterdir()), 'literal tilde published into HOME')
        for existing in (True, False):
            c=UpgradeCase(root/('generated-tilde-'+str(existing)),rpc)
            leaf='patches' if existing else 'missing-patches'
            home_destination=c.root/'home'/leaf
            if existing: home_destination.mkdir()
            libc=ctypes.CDLL(None,use_errno=True); fd=libc.inotify_init1(os.O_NONBLOCK|os.O_CLOEXEC)
            require(fd>=0,'inotify failed')
            # Existing HOME material must not be opened/read/published into;
            # absent material must not be created under HOME.
            mask=(0x1|0x20|0x100|0x80) if existing else (0x100|0x80)
            require(libc.inotify_add_watch(fd,os.fsencode(home_destination if existing else c.root/'home'),mask)>=0,
                    'HOME destination watch failed')
            try:
                text=c.run_upgrade(review_edit=True,save_choice='y',destination='~/'+leaf,ok=False)
                try: events=os.read(fd,65536)
                except BlockingIOError: events=b''
                require(not events, 'tilde destination accessed/created/published HOME material')
            finally: os.close(fd)
            require(DIRECTORY_PROMPT in text and 'Patch directory is empty, unsafe or unavailable' in text and
                    DIRECTORY_RULE in text and not c.build_log.read_text() and not c.command_log.read_text() and
                    not list(c.material.glob('PKGBUILD-*.patch')) and not (c.root/'config/moguet/patches.d').exists() and
                    not (c.root/'~').exists(), 'invalid tilde destination did not fail closed')
            require(not list(home_destination.iterdir()) if existing else not home_destination.exists(),
                    'tilde destination changed HOME material')
        c=UpgradeCase(root/'generated-unsafe',rpc)
        text=c.run_upgrade(review_edit=True,save_choice='y',destination='cache/moguet',ok=False)
        require('Patch directory is empty, unsafe or unavailable' in text and DIRECTORY_RULE in text and not c.build_log.read_text() and
                not c.command_log.read_text(), 'unsafe destination failed after build continuation')
        c=UpgradeCase(root/'generated-authoritative-devel',rpc,('patch-devel',))
        c.add_upstream('patch-devel',recipe('patch-devel').replace('depends=()', "depends=()\nsource=('git+https://example.invalid/upstream.git')\nsha256sums=('SKIP')"))
        c.env['PATCH_EDIT_SRCINFO']='1'
        text=c.run_upgrade(review_edit=True,save_choice='y',ok=False)
        require('Saving patch customization for authoritative devel builds is unsupported' in text and
                not c.build_log.read_text() and not c.command_log.read_text() and not list(c.material.glob('PKGBUILD-*.patch')),
                'edited SRCINFO downgraded upstream authoritative devel or saved material')
        for route in ('upgrade','upgrade-aur','upgrade-all'):
            c=UpgradeCase(root/route,rpc); record,material=c.save('patch-upgrade')
            saved=record.read_bytes()
            text=c.run_upgrade(route)
            require(text.count('Saved patch customization found for patch-upgrade.')==1,'route missed or repeated discovery')
            require(text.index('Running: git clone') < text.index('Cloning into'), 'source command was presented after execution')
            require(c.probe_aur()=='2:custom:stock','route did not build selected recipe')
            require(record.read_bytes()==saved,'consumer rewrote association')
            require((c.root/'upstreams/patch-upgrade/PKGBUILD').read_text()==recipe('patch-upgrade'),'consumer changed upstream')
        c=UpgradeCase(root/'absence',rpc)
        text=c.run_upgrade(choices=())
        require('Saved patch customization found' not in text and c.probe_aur()=='2:before:stock','absence changed stock behavior')
        check_detached_build_daemon(UpgradeCase(root/'detached-build-daemon', rpc))
        for mode in ('no','missing','changed','noconfirm','non-tty'):
            c=UpgradeCase(root/mode,rpc); record,material=c.save('patch-upgrade'); saved=record.read_bytes()
            if mode=='missing': (material/'one.patch').unlink()
            if mode=='changed': (material/'one.patch').write_text('changed external material')
            libc=ctypes.CDLL(None,use_errno=True); fd=libc.inotify_init1(os.O_NONBLOCK|os.O_CLOEXEC)
            require(fd>=0,'inotify failed')
            require(libc.inotify_add_watch(fd,os.fsencode(material),0x1|0x20)>=0,'material watch failed')
            try:
                text=c.run_upgrade(choices=('n',),tty=mode!='non-tty',options=('--noconfirm',) if mode=='noconfirm' else ())
                try: events=os.read(fd,65536)
                except BlockingIOError: events=b''
                require(not events,'No opened/read external material')
            finally: os.close(fd)
            require(c.probe_aur()=='2:before:stock' and record.read_bytes()==saved,'No did not retain stock/association')
        c=UpgradeCase(root/'reuse',rpc); c.save('patch-upgrade'); c.run_upgrade()
        c.add_upstream('patch-upgrade',recipe('patch-upgrade','3'))
        c.run_upgrade(); require(c.probe_aur(version='3')=='3:custom:stock','old candidate reused instead of current upstream')
        c=UpgradeCase(root/'mixed',rpc,('patch-upgrade','patch-second'))
        c.save('patch-upgrade'); c.save('patch-second')
        c.run_upgrade(choices=('n','y'))
        outputs={c.probe_aur(name) for name in c.packages}
        require(outputs=={'2:before:stock','2:custom:stock'},'selection leaked between PackageBases')
        # A material path can change after acquisition; only the already-owned
        # digest-verified bytes may reach Git check/apply.
        c=UpgradeCase(root/'owned-bytes',rpc); record,material=c.save('patch-upgrade')
        replaced=[False]
        def replace_material(question):
            if question.startswith('Evaluate PKGBUILD') and not replaced[0]:
                (material/'one.patch').write_text('changed after strict acquisition')
                replaced[0]=True
        c.run_upgrade(before_answer=replace_material)
        require(replaced[0] and c.probe_aur()=='2:custom:stock','material was reopened after digest verification')
        # The child label's association must not select a different PackageBase.
        c=UpgradeCase(root/'split-child',rpc,('patch-split-child',))
        c.add_upstream('patch-split-base',recipe('patch-split-base',child='patch-split-child'))
        c.install_record('patch-split-child',base='patch-split-base')
        c.save('patch-split-child')
        text=c.run_upgrade(choices=())
        require('Saved patch customization found' not in text and c.probe_aur('patch-split-child')=='2:before:stock','child-only association was selected')
        c.save('patch-split-base'); c.run_upgrade()
        require(c.probe_aur('patch-split-child')=='2:custom:stock','resolved PackageBase association not selected')
        # Registry corruption is failure even when a corrupt record is not the
        # requested identity. These failures must precede any source acquisition.
        for mode in ('corrupt','unsupported','key-mismatch','wrong-url'):
            c=UpgradeCase(root/('registry-'+mode),rpc)
            record,material=c.save('patch-upgrade',url='https://example.invalid/patch-upgrade.git' if mode=='wrong-url' else None)
            if mode=='corrupt': record.write_text('schema_version =')
            if mode=='unsupported': record.write_text(record.read_text().replace('schema_version=2','schema_version=99'))
            if mode=='key-mismatch': record.rename(record.with_name('0'*64+'.toml'))
            text=c.run_upgrade(ok=False,choices=())
            require(not c.git_log.read_text() and not c.build_log.read_text() and 'Apply saved patch' not in text,'registry failure became absence or execution')
        for mode in ('missing','changed','shape'):
            c=UpgradeCase(root/('yes-'+mode),rpc); record,material=c.save('patch-upgrade')
            if mode=='missing': (material/'one.patch').unlink()
            if mode=='changed': (material/'one.patch').write_text('changed')
            if mode=='shape':
                record,material=c.save('patch-upgrade',files={'one.patch':'arbitrary shell text\n'})
            text=c.run_upgrade(ok=False)
            require('Saved patch customization failed' in text and not c.git_log.read_text() and not c.build_log.read_text(), 'invalid selected material reached acquisition/build')
        for mode in ('base','child','metadata','dependency','conflict','upstream-child'):
            c=UpgradeCase(root/('failure-'+mode),rpc)
            before=c.recipes['patch-upgrade']
            after=before.replace("pkgdesc='before'", "pkgdesc='custom'")
            if mode=='base': after=after.replace('pkgbase=patch-upgrade','pkgbase=wrong-base')
            if mode=='child': after=after.replace("pkgname=('patch-upgrade')", "pkgname=('wrong-child')")
            if mode=='metadata': after=after.replace("pkgdesc='custom'", "pkgdesc='custom'\nexit 7")
            if mode=='dependency': after=after.replace('depends=()', "depends=('missing-custom-dependency')")
            c.save('patch-upgrade',after)
            if mode=='conflict': c.add_upstream('patch-upgrade',before.replace("pkgdesc='before'", "pkgdesc='upstream'").replace('pkgver=2','pkgver=3'))
            if mode=='upstream-child': c.add_upstream('patch-upgrade',before.replace("pkgname=('patch-upgrade')", "pkgname=('wrong-child')"))
            text=c.run_upgrade(ok=False)
            require(not c.build_log.read_text() and not c.command_log.read_text() and "'makepkg' '-sc'" not in text,'selected failure fell through to stock/build/install')
        c=UpgradeCase(root/'fresh-dependency',rpc)
        c.save('patch-upgrade',c.recipes['patch-upgrade'].replace('depends=()', "depends=('patch-dep')"))
        c.run_upgrade()
        with tarfile.open(c.root/'archives/patch-upgrade-2-1-any.pkg.tar') as archive:
            require('depend = patch-dep' in archive.extractfile('.PKGINFO').read().decode(),'fresh dependency absent from archive')
        c=UpgradeCase(root/'candidate-drift',rpc); c.save('patch-upgrade')
        def drift(question):
            if question=='Proceed with build?':
                candidate=Path(c.eval_log.read_text().splitlines()[-1].split('|')[0])/'PKGBUILD'
                candidate.write_text(candidate.read_text()+'\n# external candidate change\n')
        c.run_upgrade(ok=False,before_answer=drift)
        require(not c.build_log.read_text() and not c.command_log.read_text(),'changed candidate reached build/install')
        # Ordinary version update: current upstream is authoritative before an
        # overlay could silently change the selector to Legacy.
        c=UpgradeCase(root/'ordinary-devel',rpc,('patch-devel',))
        c.add_upstream('patch-devel',recipe('patch-devel').replace('depends=()', "depends=()\nsource=('git+https://example.invalid/upstream.git')\nsha256sums=('SKIP')"))
        c.save('patch-devel')
        text=c.run_upgrade(ok=False)
        require('not supported by authoritative devel execution' in text and not c.build_log.read_text() and not c.eval_log.read_text(),'ordinary devel was downgraded or evaluated')
        # Existing devel-observation stub supplies GitRevision intent; all patch
        # discovery/selection/failure handling and the public route are real.
        c=UpgradeCase(root/'forced-devel',rpc,('patch-forced-git',))
        c.save('patch-forced-git'); c.env['MOGUET_TEST_INSPECTION_SCENARIO']='foreign-authoritative-different'
        text=c.run_upgrade(ok=False, options=('--devel',))
        require('not supported by authoritative devel execution' in text and not c.git_log.read_text() and not c.eval_log.read_text(),'forced devel entered candidate acquisition')
        for registered_route, change in (('upgrade', 'drift'), ('upgrade-all', 'drift'), ('upgrade', 'lose-tty')):
            c = UpgradeCase(root/f'registered-preflight-{change}-{registered_route}', rpc)
            c.save('patch-upgrade')
            write(c.root/'config/moguet/source-build.d/patch-upgrade', '', 0o600)
            c.env['MOGUET_TEST_REGISTERED_PATCH_PREFLIGHT_BARRIER'] = change
            (c.root/'config/moguet/source-build.d').chmod(0o700)
            observed = []
            cache_watch = libc.inotify_init1(os.O_NONBLOCK|os.O_CLOEXEC)
            require(cache_watch >= 0, 'cannot create cache mutation observer')
            def change_after_preparation(question):
                if question != 'Prepared registered patch ready?':
                    return
                # New/moved-in entries are cache acquisition/build evidence.
                # Later cleanup may remove the prepared private workspace.
                require(libc.inotify_add_watch(cache_watch, os.fsencode(c.root/'cache/moguet'), 0x100|0x80) >= 0,
                        'cannot observe production cache')
                candidate = Path(c.eval_log.read_text().splitlines()[-1].split('|')[0])/'PKGBUILD'
                observed.append(candidate)
                if change == 'drift':
                    candidate.write_bytes(candidate.read_bytes() + b'\n# changed after registered preparation\n')
            try:
                text = c.run_upgrade(registered_route, ok=False, before_answer=change_after_preparation,
                                     options=('--auto-accept-upstream',) if change == 'lose-tty' else ())
                try:
                    cache_events = os.read(cache_watch, 65536)
                except BlockingIOError:
                    cache_events = b''
            finally:
                os.close(cache_watch)
            require(len(observed) == 1, 'prepare/execute boundary was not observed exactly once')
            reason = (f'Local source entry content changed during the operation: {observed[0]}' if change == 'drift'
                      else 'Prepared recipe policy work requires interactive review.')
            require(reason in text and 'Fixture observed prepared correlation rejection before execution.' in text and
                    'Fixture execution cache call:' not in text and not cache_events and not (c.root/'sudo-attempts').exists() and not (c.root/'system-log').exists() and
                    not c.command_log.read_text() and not c.build_log.read_text() and not list((c.root/'archives').iterdir()),
                    'registered pre-mutation rejection failed: ' + text)
            print(f'{registered_route}/{change}: PreparedCorrelationInconsistent, BlocksExecution, Preparation: {reason} '
                  f'cache_calls={text.count("Fixture execution cache call:")} cache_events_bytes={len(cache_events)} '
                  f'sudo={int((c.root/"sudo-attempts").exists())} system={int((c.root/"system-log").exists())} '
                  f'provider/install_commands={len(c.command_log.read_text().splitlines())} '
                  f'source_builds={len(c.build_log.read_text().splitlines())} artifacts={len(list((c.root/"archives").iterdir()))}')
        c=UpgradeCase(root/'registered-current',rpc); c.save('patch-upgrade'); c.install_record('patch-upgrade','2-1')
        c.env['MOGUET_TEST_REGISTERED_PATCH_PREFLIGHT_BARRIER'] = 'observe-only'
        text = c.run_upgrade('upgrade')
        require(all('Fixture execution cache call: ' + step in text for step in ('acquire', 'seed', 'activate')) and
                (c.root/'sudo-attempts').exists(), 'registered positive control did not reach execution cache and system observers')
        require(not c.build_log.read_text() and not c.command_log.read_text(),'up-to-date registered source built after Yes')
        print('registered unchanged positive: ' + ', '.join(
            f'{step}={text.count("Fixture execution cache call: " + step)}' for step in ('acquire', 'seed', 'activate')) +
              f', system_commands={len((c.root/"sudo-attempts").read_text().splitlines())}')
        c=UpgradeCase(root/'system-failure',rpc); c.save('patch-upgrade'); c.env['PATCH_SYSTEM_EXIT']='17'
        c.run_upgrade('upgrade',ok=False)
        require(not c.build_log.read_text() and not c.command_log.read_text(),'system failure continued into custom build/install')
        # Dry-run and exact targetless forms never even read a poisoned registry.
        for route in ('upgrade','upgrade-aur','upgrade-all','-Su','-Syu'):
            c=UpgradeCase(root/('zero-read-'+route.replace('-','')),rpc); record,material=c.save('patch-upgrade')
            record.write_text('schema_version = malformed')
            fd=libc.inotify_init1(os.O_NONBLOCK|os.O_CLOEXEC)
            require(libc.inotify_add_watch(fd,os.fsencode(record),0x1|0x20)>=0,'registry watch failed')
            try:
                opts=('--dry-run',) if route.startswith('upgrade') else ('--noconfirm',)
                text=c.run_upgrade(route,choices=(),options=opts)
                try: events=os.read(fd,65536)
                except BlockingIOError: events=b''
                require(not events and 'Saved patch customization found' not in text,'zero-read route consulted patch registry')
                if '--dry-run' in opts:
                    require(not c.git_log.read_text() and not c.eval_log.read_text() and not c.build_log.read_text(),'dry-run acquired/evaluated a candidate')
            finally: os.close(fd)
        # Stock graph blockers keep their original preference zero-read and
        # typed failure authority, including after an explicit patch No.
        for choice in ('absent','no'):
            c=UpgradeCase(root/('preference-blocker-'+choice),rpc,('patch-pref-blocked',))
            if choice=='no': c.save('patch-pref-blocked')
            preferences=c.root/'config/moguet/source-build.d';preferences.mkdir(parents=True,exist_ok=True);preferences.chmod(0o700)
            (c.root/'config/moguet').chmod(0o700)
            target=c.root/'unsafe-preference-target';write(target,'PATCH_FLAG=unexpected\n')
            (preferences/'patch-pref-blocked').symlink_to(target)
            fd=libc.inotify_init1(os.O_NONBLOCK|os.O_CLOEXEC)
            require(fd>=0 and libc.inotify_add_watch(fd,os.fsencode(preferences),0x1|0x20)>=0,'preference watch failed')
            try:
                text=c.run_upgrade(choices=('n',) if choice=='no' else (),ok=False,options=('--details',))
                try: events=os.read(fd,65536)
                except BlockingIOError: events=b''
                require(not events and 'missing-stock-dependency' in text and not c.git_log.read_text(),
                        'No/absence changed stock graph/preference authority: '+text)
            finally: os.close(fd)
        c=UpgradeCase(root/'selected-preference',rpc);c.save('patch-upgrade')
        preference=c.root/'config/moguet/source-build.d/patch-upgrade';write(preference,'PATCH_FLAG=from-preference\n',0o600);preference.parent.chmod(0o700)
        c.run_upgrade()
        require(c.probe_aur()=='2:custom:from-preference','selected recipe lost its existing saved build environment')
        # Ordered AUR series: the second input only applies after the first.
        c=UpgradeCase(root/'ordered',rpc)
        before=c.recipes['patch-upgrade']; first=before.replace("pkgdesc='before'","pkgdesc='first'"); second=first.replace("pkgdesc='first'","pkgdesc='second'")
        def delta(a,b): return 'diff --git a/PKGBUILD b/PKGBUILD\n'+''.join(difflib.unified_diff(a.splitlines(True),b.splitlines(True),fromfile='a/PKGBUILD',tofile='b/PKGBUILD',n=1))
        c.save('patch-upgrade',files={'first.patch':delta(before,first),'second.patch':delta(first,second)})
        c.run_upgrade(); require(c.probe_aur()=='2:second:stock','AUR ordered series was reordered')
        c=UpgradeCase(root/'mixed-absence',rpc,('patch-upgrade','patch-second'))
        c.save('patch-second'); text=c.run_upgrade(choices=('y',))
        require(text.count('Apply saved patch customization to this update of ')==1 and c.probe_aur()=='2:before:stock' and c.probe_aur('patch-second')=='2:custom:stock','absence borrowed another selection')
        c=UpgradeCase(root/'preserve-reason',rpc);c.native_install_effect();c.save('patch-upgrade')
        desc=c.root/'db/local/patch-upgrade-1-1/desc';desc.write_text(desc.read_text().replace('%REASON%\n0\n','%REASON%\n1\n'))
        c.run_upgrade()
        require('%REASON%\n1\n' in (c.root/'db/local/patch-upgrade-2-1/desc').read_text(),'custom update promoted a dependency-installed root')
        # Both recipes replace stale RPC graph facts: stock A -> B becomes
        # custom B -> A. The archive and build-event order must follow the latter.
        c=UpgradeCase(root/'fresh-order',rpc,('patch-cycle-a','patch-cycle-b'))
        c.native_install_effect()
        c.save('patch-cycle-a',c.recipes['patch-cycle-a'].replace("pkgdesc='before'","pkgdesc='A'"))
        c.save('patch-cycle-b',c.recipes['patch-cycle-b'].replace("pkgdesc='before'","pkgdesc='B'").replace('depends=()',"depends=('patch-cycle-a')"))
        c.run_upgrade(choices=('y','y'))
        require(c.build_log.read_text().splitlines()==['2:A:stock','2:B:stock'],'fresh combined graph did not replace stock order')
        # RPC advertises only old-virtual. The selected current recipe provides
        # new-virtual; provider discovery and refresh must share fresh metadata.
        c=UpgradeCase(root/'fresh-provider',rpc,('patch-provider','patch-consumer'))
        c.native_install_effect()
        c.save('patch-provider',c.recipes['patch-provider'].replace("pkgdesc='before'","pkgdesc='provider'").replace('depends=()',"depends=()\nprovides=('new-virtual')"))
        c.save('patch-consumer',c.recipes['patch-consumer'].replace("pkgdesc='before'","pkgdesc='consumer'").replace('depends=()',"depends=('new-virtual')"))
        c.run_upgrade(choices=('y','y'))
        require(c.build_log.read_text().splitlines()==['2:provider:stock','2:consumer:stock'],'fresh Provides did not determine provider/order')
        # A new dependency has an independent saved series, discovered only
        # after the root's modified metadata makes it a source-build candidate.
        c=UpgradeCase(root/'new-dependency',rpc,('patch-new-root',)); c.native_install_effect()
        c.add_upstream('patch-new-dep',recipe('patch-new-dep'))
        c.save('patch-new-root',c.recipes['patch-new-root'].replace("pkgdesc='before'","pkgdesc='root'").replace('depends=()',"depends=('patch-new-dep')"))
        c.save('patch-new-dep',c.recipes['patch-new-dep'].replace("pkgdesc='before'","pkgdesc='dependency'"))
        c.run_upgrade(choices=('y','y'))
        require(c.build_log.read_text().splitlines()==['2:dependency:stock','2:root:stock'],'new dependency did not get its own selected candidate')
        require('%REASON%\n1\n' in (c.root/'db/local/patch-new-dep-2-1/desc').read_text(),'dependency install reason changed')
        # Explicit source satisfaction must exclude dependency B before later
        # AUR patch lookup, even though B is still present in the raw RPC graph.
        c=UpgradeCase(root/'external-satisfaction',rpc,('patch-upgrade','patch-external-root'))
        c.save('patch-upgrade')
        preference=c.root/'config/moguet/source-build.d/patch-upgrade'; write(preference,'',0o600);preference.parent.chmod(0o700)
        text=c.run_upgrade('upgrade-all',choices=('y',))
        require(text.count('Apply saved patch customization to this update of patch-upgrade?')==1,'externally satisfied source was selected again')
        require(c.build_log.read_text().splitlines()==['2:custom:stock','2:before:stock'],'externally satisfied source built twice')
        for version,ok in (('3-1',True),('0-1',False)):
            c=UpgradeCase(root/('post-system-'+version),rpc); c.save('patch-upgrade');c.env['PATCH_SYSTEM_VERSION']=version
            c.run_upgrade('upgrade',ok=ok)
            require(not c.build_log.read_text() and not c.command_log.read_text(),'pre-system update decision was reused after DB change')
        c=UpgradeCase(root/'query-blocker',rpc,('patch-upgrade','patch-blocked-git'));c.save('patch-upgrade')
        c.run_upgrade(choices=(),ok=False, options=('--devel',))
        require(not c.git_log.read_text() and not c.eval_log.read_text(),'query-level blocker entered dependency patch discovery')
        for route in ('upgrade','upgrade-aur','upgrade-all'):
            for response in ('q','EOF'):
                c=UpgradeCase(root/(route+'-cancel-'+response),rpc);c.save('patch-upgrade')
                text=c.run_upgrade(route,choices=(response,),ok=False,options=('--details',) if route=='upgrade-all' else ())
                require('cancelled' in text.lower() and 'Unexpected' not in text and not c.git_log.read_text() and not c.eval_log.read_text(),'confirmation stop lost its disposition')
                if route=='upgrade-all':
                    require((c.root/'system-log').exists() and 'system/source: Verified unchanged' in text and
                            'diagnostic: Cancelled' in text and 'failures: 0' in text,
                            'late cancellation lost completed system phase or became execution failure: '+text)
        c=UpgradeCase(root/'build-failure',rpc)
        c.save('patch-upgrade',c.recipes['patch-upgrade'].replace('build() {', 'build() { return 7;'))
        text=c.run_upgrade(ok=False)
        require(not c.command_log.read_text() and not list((c.root/'archives').iterdir()),'build failure fell back or installed')
        c=UpgradeCase(root/'cleanup-failure',rpc);c.native_install_effect();c.save('patch-upgrade')
        c.env['MOGUET_TEST_PATCH_CANDIDATE_CLEANUP_FAILURE']='1'
        text=c.run_upgrade(ok=False,allow_retained=True)
        require(len(list((c.root/'cache/moguet').glob('*.cleanup-displaced')))==1,'cleanup failure was not injected')
        require('cleanup failed' in text and 'updated, but cleanup failed' in text and c.probe_aur()=='2:custom:stock','cleanup failure lost successful install or became success')
        # C is selected from stock B's dependency graph, then B's fresh metadata
        # removes C. The unused candidate must be cleaned without being built.
        c=UpgradeCase(root/'unused-cleanup',rpc,('patch-unused-root',))
        for name in ('patch-unused-b','patch-unused-c'): c.add_upstream(name,recipe(name));c.save(name)
        c.save('patch-unused-root',c.recipes['patch-unused-root'].replace('depends=()',"depends=('patch-unused-b')"))
        c.native_install_effect()
        text=c.run_upgrade(choices=('y','y','y'))
        require(c.build_log.read_text().splitlines()==['2:custom:stock','2:before:stock'] and
                not (c.root/'archives/patch-unused-c-2-1-any.pkg.tar').exists(),
                'unused selected candidate was built')
        print('upgrade patch CLI passed: three routes; exact base; No material zero-read; strict Yes; owned bytes; current upstream; fresh metadata; devel rejection; independent choices; zero-read routes')
    finally:
        server.terminate(); server.wait(timeout=5)

# Development Workflow

Moguetは、`main` / `develop` / `feature/*` / `fix/*` / `docs/*` / `release/*`を使った軽量Git Flow型の運用を行う。canonical repositoryは[GitHub](https://github.com/seekerkrt/moguet)、backup mirrorは[GitLab](https://gitlab.com/seekerkrt/moguet)である。

branch / tag同期のownerはGitHub Actionsのmirror workflowとする。同じrefをGitHubとGitLabへ二重に手動pushせず、GitHubをauthority、GitLabをmirror destinationとして扱う。

バージョン番号の付け方は [versioning.md](versioning.md) を参照する。developmentからrelease
candidateまでのvalidation selection、approval evidence、evidence reuse / invalidation、review closureは
[validation.md](validation.md)をpolicy authorityとする。

能力と責任範囲は[project stance](project-stance.md)、設計上の根拠とauthorityのphase / lifetimeは
[設計ポリシーの責務境界](decisions.md#decision-6)、具体的な保証は[contract index](contracts/README.md)から確認する。
変更するcontractを特定したうえで、上記validation policyから段階に応じたevidenceを選ぶ。

## Branches

### main

`main` は最新安定版を表す。

- GitHub の default branch とする
- `VERSION` / `PKGBUILD` / man page / Git tag / GitHub Release と整合している状態を保つ
- 通常の機能追加や修正作業は直接取り込まない
- release branch からの PR のみを取り込む

### develop

`develop` は次リリース候補を集約する integration branch とする。

- 普段の Issue 対応や小修正は `develop` から分岐する
- feature / fix / docs branch は原則 `develop` へ PR する
- 未リリース変更を含んでよい
- 次の release branch は `develop` から分岐する

### feature / fix / docs branches

Issue ごとの作業ブランチ。

例:

- `feature/issue-XX-aur-deps`
- `fix/issue-XX-search-exit-code`
- `docs/issue-XX-branch-workflow`

原則として `develop` から分岐し、`develop` へ PR する。

### release branches

リリース準備用ブランチ。

例:

- `release/v2.1.0`
- `release/v2.0.1`

`develop` から分岐し、以下を整える。

- `VERSION`
- generated man page
- `PKGBUILD` / package metadata
- English / Japanese sectionを持つtracked `RELEASE_NOTES.md`
- 必要な README / docs 更新

準備が完了したら`main`へPRする。merge後にrelease merge commitへannotated Git tagを作成し、tagをGitHubへだけpushする。GitHub Release本文はtracked `RELEASE_NOTES.md`をauthorityとし、GitLabのbranch / tag / Releaseは各mirror workflowで同期する。

## Typical flow

### Normal development

    git switch develop
    git pull --ff-only origin develop
    git switch -c feature/issue-XX-topic

実装中は`validation.md`のrisk classificationに従い、incremental buildとaffected / focused
targetを使う。例:

    env -u MAKEFLAGS -u MFLAGS make -j8 --output-sync=target test-<affected-area>

Slice completionでは変更contractのfocused supersetと必要なhost / deterministic regressionを確認する。
PR / merge approvalのcanonical host gateは次の1回である。同じcandidateの有効なevidenceがある場合は、
`validation.md`のinvalidation ruleに従って不要な再実行を避ける。

    env -u MAKEFLAGS -u MFLAGS make -j8 --output-sync=target test-host-release
    git diff --check
    git status --short

    git add .
    git commit -m "..."
    git push -u origin feature/issue-XX-topic

    gh pr create --base develop --head feature/issue-XX-topic

PR merge 後:

    git switch develop
    git pull --ff-only origin develop

GitLab側の同一refはmirror workflowの完了後に確認する。通常flowで手動pushしない。

### CMake / CTest build authority

Issue #463の最終状態では、CMakeがproject-ownedなC++ compile / link / build / install graph、
CTestがC++ test registration / executionを所有する。Makefileはdeveloper shortcutとrepository
validation frontendであり、production / test source list、C++ standard、warning、compile definition、
include / link graph、negative compile recipeを所有しない。

用途別build treeは次の2つを基本とする。

| Tree | Policy | Consumer |
| --- | --- | --- |
| `build/cmake-production` | `BUILD_TESTING=OFF` | 通常の`make`、install / uninstall、production smoke |
| `build/cmake-testing` | `BUILD_TESTING=ON` | developer、CTest、host / release validation、focused test |

通常の`make`はproduction treeだけから`moguet`をbuildし、C++ test executableや
`EXCLUDE_FROM_ALL` installed transport fixture harnessをbuildせず、CTestも登録しない。
`make test`はtesting treeをbuildし、CTestを実行してから
gettext、shell、docs、packaging等のrepository-specific validationを実行する。`make test-<area>`は
互換entrypointとして残るが、exact target / CTest selectionは
`cmake/MoguetFocusedTests.cmake`が所有する。

#### Developer debug preset / compile database

tracked `CMakePresets.json`の`dev-debug` presetは、既存testing treeをDebug、
`BUILD_TESTING=ON`、`CMAKE_EXPORT_COMPILE_COMMANDS=ON`でconfigureし、fresh treeのcompilerを
Make frontendと同じ`g++`で初期化する。

    make cmake-dev-configure
    cmake --build build/cmake-testing
    ctest --test-dir build/cmake-testing --output-on-failure

`make cmake-dev-configure`はtracked presetでconfigureし、そのprocessがconfigure / generateを
含めてexit 0となった後だけpost-success publisherを実行する。repository rootの
`compile_commands.json`は
`build/cmake-testing/compile_commands.json`を指すgenerated symlinkとなる。presetの再configureはexactな
root artifactをcurrent treeへ更新する。configure-phaseまたはgenerate-phaseで失敗した場合は
以前のvalidなlinkを維持し、first failureではroot artifactを公開しない。rawな
`cmake --preset dev-debug`はCMakeのconfigure-only入口であり、process終了後のpublicationを所有しないため
root linkを更新しない。`make clean`はbuild treeとroot linkを削除する。package / release buildはroot
compile databaseを必要とせず、`PKGBUILD`もこのdeveloper optionを有効にしない。

CMake PresetsはCMake 3.19で導入されたため、`dev-debug`には3.19以降が必要である。project本体の
`cmake_minimum_required(VERSION 3.18)`は維持し、3.18ではpresetを使わずdirect configureする。
Ninjaはoptional generatorであり、必要な環境では別treeで次のように確認できる。

    cmake -S . -B build/cmake-ninja -G Ninja -DBUILD_TESTING=ON
    cmake --build build/cmake-ninja
    ctest --test-dir build/cmake-ninja --output-on-failure

`build/cmake-ninja`はvalidation時の一時的な別backendであり、恒常的な第三のauthorityではない。
Ninjaを`PKGBUILD`のmandatory dependencyへ追加しない。

#### External toolchain inputs

project-ownedなstrict C++20、`-Wall -Wextra`、default `-O2 -pipe`、version macro、include、libraryは
CMake target propertyが所有する。`CPPFLAGS`、`CXXFLAGS`、`LDFLAGS`、`CCACHE`、compiler selectionは
外部toolchain inputであり、Make / PKGBUILD frontendはconfigureごとに明示的に同期する。direct
CMakeはfrontend syncを既定で無効とし、explicit `-D` cache authorityと通常のCMake初期化規則を
尊重する。

Make frontendでは、未定義の`CXXFLAGS`だけがCMake-owned defaultを要求する。command lineまたは
environmentで明示した空値はdefaultを抑止する。persistent treeで値をA、B、explicit emptyへ変更しても、
configureごとにcurrent valueへ同期し、stale flagやlauncherを残さない。

ccacheを導入済みの環境ではcompile launcherを明示できる。

    make CCACHE=ccache -j8 --output-sync=target test
    ccache --show-stats
    make CCACHE= -j8 --output-sync=target test

launcherはcompile commandだけへ入り、link commandへは入らない。ccacheはruntime / package dependencyでも
defaultでもない。optional linkerも外部`LDFLAGS`から指定できるが、mold等をproject defaultやmandatory
dependencyにしない。

Make / PKGBUILDはexisting treeのcached compilerとrequested compilerを、CMake-compatibleな
executableとimmutable required argumentsへ分けてconfigure前に比較する。`g++`、`/usr/bin/g++`、
同一実体へのsymlinkは許可し、`CXX='g++ -m64'`のようなrequired argumentもfresh treeとsame-argument
reuseで維持する。異なるcompiler実体、argumentの変更、argumentの削除はcacheやtreeを変更する前に
停止する。frontendからraw spellingを毎回`-DCMAKE_CXX_COMPILER`へ再注入しない。

#### CMake policy contract

`cmake/MoguetPolicies.cmake`はminimumを3.18に保ち、target作成前に次のbehaviorを明示する。
policy version rangeの一括引き上げは、未検証のpolicyまでNEWにするため行わない。

| Policy | Behavior | Moguetで維持する契約 |
| --- | --- | --- |
| [CMP0200](https://cmake.org/cmake/help/latest/policy/CMP0200.html) | NEW（利用可能なCMake） | `IMPORTED_CONFIGURATIONS`をavailable configurationsのauthorityとする。current ArchのCURLはgeneric / RELEASEとも同じshared library、ALPM / JSONはconfiguration-independentなINTERFACE targetであり、選択名が変わってもcompile / link inputsは変わらない。 |
| [CMP0156](https://cmake.org/cmake/help/latest/policy/CMP0156.html) | NEW（CMake 3.29以降） | libraryの重複排除はlinkerの能力に従う。CMP0156が存在しないCMakeではguardにより設定をスキップする。 |
| [CMP0181](https://cmake.org/cmake/help/latest/policy/CMP0181.html) | OLD（利用可能なCMake） | `CMAKE_*_LINKER_FLAGS`を既存command fragmentとして消費する。`LDFLAGS`には`-Wl,...`等のcompiler-driver形式を使用し、`LINKER:` prefixへの移行や再引用をこの整理へ含めない。 |

JSONのexportは内部の`cmake_policy(VERSION ...)`でCMP0200を未設定へ戻すため、その
`find_package`呼び出し中だけ`CMAKE_POLICY_DEFAULT_CMP0200=NEW`を与え、終了後に元の値／未定義へ
戻す。header-onlyなJSON usage requirementsにはconfiguration選択に依存するlocationやdefinitionが
なく、このdefaultで意味は変わらない。packageが明示的に選んだpolicyは上書きしない。

Issue #530のCMake 4.4.3 / GCC 16.2.1 / GNU ld 2.47でのfresh reproductionでは、通常configureの
対象warningは0件だった。`--trace-expand`を付けるとCMP0200はimported target selection、
CMP0156はMoguetのlibrary de-duplication、CMP0181は`CMAKE_CXX_CREATE_CONSOLE_EXE`の
command fragmentを起点にwarningが出た。CMP0156 / CMP0181は単なる未設定では通常warnせず、
[trace / debugによるpolicy診断の有効化](https://cmake.org/cmake/help/latest/variable/CMAKE_POLICY_WARNING_CMPNNNN.html)
が発生条件だった。当時は外部linker指定時にもstatic libraryの反復とshared libraryの最後の出現を
維持するため、CMP0156を明示的にOLDとした。completion frontend fixtureも同じpolicy moduleを読み、
standalone projectのpolicy未設定を持ち込まない。warning suppression optionは使用しない。

Issue #696では、この明示OLDが通常configureで出すdeprecation warningを解消するためNEWへ移行した。
CMake 3.18–3.28ではguardの適用条件を確認し、実行検証は未実施。
ArchのCMake 4.5.1でGNU ld 2.47とmold 3.0.0をそれぞれ検証し、OLDとNEWでproduction 7本・testing
133本の生成link commandが一致した。本体・worker・helperのELFでも、各条件内で動的未定義symbolと
`DT_NEEDED`の順序が一致した。CMP0179は未設定を維持し、`--debug-output`で出るその診断は
今回の解消対象に含めない。

外部flagのauthorityは上記External toolchain inputsのままとする。Moguet自身が同期するのは
`CMAKE_EXE_LINKER_FLAGS`だけで、shared / module flagsとconfiguration別flagsはCMakeの
environment初期化、cache、toolchainに委ねる。今回のfresh configureはGNU ldとmoldをそれぞれ検出した。
既存のMake build treeで`LDFLAGS`をmoldへ切り替えると生成commandには新しいflagが入り、
CMakeのlinker IDには初回のGNUが残った。linkerを変えて能力を検証するときはfresh treeを使う。
CMP0181のNEWへの移行は、必要になった時点でexternal flagsとlinker別のgenerated command /
symbol closureを検証して決める。

#### Test composition / link firewall

`cmake/MoguetTests.cmake`、`MoguetTestTargets.cmake`、`MoguetTestRegistrations.cmake`が次のfail-closed
inventoryを所有する。

C++ test executable、support / stub source、link firewall、firewall descriptorは、独立した
expected一覧とactual graphのexact membership / uniquenessをconfigure時に照合する。
CTest runtime targetとの対応、descriptorのtargetとhash、installed transport fixtureの
`EXCLUDE_FROM_ALL`も検証する。configure summaryのinventory件数は各一覧から導出する。
CTest registrationは、`MoguetFocusedTests.cmake`の独立したfrontend要求集合をexpectedとして、
registration helperの名前集合とCMakeの実test集合をそれぞれexact照合する。全registrationは
focused frontendから要求され、複数aliasによる同一testの共有は許す。closureの各shardも
frontend側で明示的に要求し、actual登録から要求集合を生成しない。余剰・欠落の検出は総数に
依存せず、表示件数はactual集合から導出する。この照合は名前のmembershipを保証し、個々の
名前とselectorの意味の対応は既存の登録宣言とbehavioral testが所有する。

stub / real implementation exclusion、replacement ABI、ALPM stub、exact source closureをtarget-localに
維持する。単一production libraryを全testへ無条件linkしない。negative compileはCTest registrationから
effective CMake compiler / launcher / compile optionを取得し、GNU Make recursive compileへ戻さない。
Makeの互換focused alias一覧とCMakeの実target集合を照合し、重複とmissing / unexpectedを拒否する。

`make test-installed-fixture-compile`は既存のinstalled transport fixture全体をcompile/linkする
host gateであり、fixtureを実行しない。`make test`のrepository validationにも含め、production headerと
fixture内のreplacement definitionとのsignature driftをcontainer acceptanceより前に検出する。
対象source、test-only macro、include/link profileは`MoguetTestTargets.cmake`の既存targetをそのまま使う。
`EXCLUDE_FROM_ALL`を維持し、通常のproduction/testing `all`やinstall payloadには追加しない。
fixture runtimeのownerは引き続きinstalled container laneであり、host compile PASSはactual S5/S6の
transaction/publication acceptanceを代替しない。

completion生成が使う`moguet-cli-authority-exporter`もCMake targetであり、Python generatorはcompilerを
直接起動しない。このtargetは`EXCLUDE_FROM_ALL`なので通常のproduction/package buildへ混ざらず、
repository validationが必要時だけ明示buildする。tracked completionのcanonical write入口は
`make generate-completions`であり、exporterへ依存するCMake targetがcurrent sourceに対してbuildした後、
Pythonのstdout rendererを実行して3つのtracked fileをpublishする。
`scripts/generate_completions.py`はcheck-only / stdout-onlyでtracked write modeを持たず、callerが
environment markerを自称してもこのfreshness boundaryを代替できない。

tracked completionはinstall prefixに依存しないhelper置換tokenを持つ。CMakeはcanonical
generated fileを`configure_file @ONLY`でbuild treeへ投影し、resolved
`MOGUET_FULL_INTERNAL_EXECUTABLE_DIRECTORY`のprivate prefix helperへshell別にquoteしてbindする。
installはこのconfigured版を使う。source-treeのprovider fixtureはgeneratorの
`--render <shell> --repository-prefix-helper <absolute-path>`で同じadapterを生成できる。
実行時PATH lookupやnormal Moguet startupはproviderのauthorityにしない。

delegated `-Q`のupstream option spellingは、実pacmanのraw help/versionとhash metadataを
`completions/upstream/pacman-query/`へ固定した入力から生成する。usual generation/freshnessは
installed pacmanに依存しない。operatorによるtarget pacmanからの明示refreshとread-only host validationを
分離する。bounds、失敗、ownership、opaque tailは[pacman query completion contract](contracts/pacman-query-completion.md)を正とする。

#### Install / package consumer

CMake install graphと`install_manifest.txt`がinstall / uninstall payloadのcanonical authorityである。
Makeの`PREFIX`、`BINDIR`、internal `LIBEXECDIR`、completion、man、license、doc、locale destination overrideはCMake cacheへ
mappingし、別のMake install graphを持たない。`PKGBUILD`はgenerator-neutralなCMake configure / build /
install consumerで、`BUILD_TESTING=OFF`を指定する。package payload / permission / layout validationは
repository validation側で維持し、通常のpackage buildへfull CTestを追加しない。current internal payloadには
`/usr/libexec/moguet/moguet-alpm-receipt-helper`と
`/usr/libexec/moguet/moguet-source-artifact-install-helper` mode `0755`を含む。両者をpublic commandとして
扱わず、owner-specific production root hookはconfigure / install graphが確定した対応するabsolute
helper pathだけを使用する。

canonical uninstall helperはmanifestのabsolute lexical entryとconfigure済みinstall rootsを検証し、
manifest内のregular fileだけをdescriptor-relativeな`unlinkat`で削除する。directory cleanupは行わない。
missing target / ancestorは`Already absent`とし、invalid manifest、unsafe topology / owner / mode、
観測したreplacementは全entryのpreflightで拒否する。削除直前にもancestorとleafのidentityを再検証し、
unlink failureは非0で直ちに停止する。先行削除をrollbackせず、成功したentryは`Removed`として表示する。

ancestorはrootまたは実行userの所有するdirectoryで、group / other writableを拒否する。
DESTDIRなしのtemporary prefixではinstall rootより上のsticky directoryだけを例外とする。
payloadは実行user所有、group / other non-writableのregular fileを要求し、leaf symlinkへのreplacementを拒否する。
DESTDIRのcomponentは従来どおりnofollowで開き、DESTDIR内のpayloadへ同じlogical path契約を適用する。
唯一のancestor alias例外はfilesystem packageの`/usr/local/share/man -> ../man`である。
exact link text、実行user ownership、link identityを検証し、保持した`/usr/local` descriptorから
`man` directoryをnofollowで開く。alias destinationを含む全ancestorのowner / mode / identityを再検証し、
任意symlink traversal、canonicalizationだけによる削除authority、trusted rootsの一般的な拡張は行わない。
同UID / rootのconcurrent writerに対するatomicなcheck-and-unlinkや、install以後のcontent変更検出は保証しない。
manifestは利用者が選んだtrusted build treeのauthorityであり、sudo利用時にuser-ownedであることだけを理由に拒否しない。

completionとlocaleのabsolute `/usr/share` destinationはnon-`/usr` PREFIXでも維持する既存契約であり、
canonical manifestに含まれる。`/usr/share`を一律除外するpolicyではないが、manifestはpacman ownershipや
後から同pathへreinstallされたpackage payloadを識別するreceiptではない。packageのremove / restoreはpacmanへ委ねる。
manual installとpackage payloadが重なるhostはcanonical uninstallのsupported ownership条件を満たさない。
特にpacmanでstable packageを復元した後、その古いmanual manifestでcanonical uninstallを実行してはいけない。
coexistence検証はDESTDIR、またはcompletion / localeも含めた独立destinationで行う。
この制限はinstall layoutを変更したり、package database ownership engineを追加したりするものではない。

### Host validation execution graph

`test`はfull host A–Dを所有し、`release-check-exclusive`はversion、license、packaging、tracked
Markdownのrelease固有4 checkerだけを所有する。`test-host-release`は同じtop-level runで`test`を
完了してから`release-check-exclusive`を1回実行するため、A–DとGを重複なく構成できる。
実行段階とevidenceの扱いは[validation.md](validation.md)を正とする。

既存`release-check`のstandalone互換性は維持し、従来のA–D subset prerequisiteを完了してから同じ
`release-check-exclusive`へ委譲する。`release-check`単独をfull A–Dへ拡張したものではない。

### Arch Linux container validation

実機Arch Linuxでの最終smoke testより前に、official `archlinux:latest`を使う隔離laneを
明示的に実行できる。Docker CLI、起動中のDocker daemon、およびcommitとして解決できる
local `v1.16.0` tagを用意し、repository rootで次を実行する。

    make test-container

image buildではnetwork利用を許可し、`--pull`でbase imageを確認し、cache miss時はArch
repositoryからdependency packageを取得する。Dockerのlayer cacheは再利用し得るため、このlaneは
base imageとpackage repositoryの現在状態に対するvalidationであり、長期固定された再現imageでは
ない。test containerの実行時は`--network=none`とし、public AUR、real Git clone、actual package
transactionを行わない。

default build contextからsource snapshotだけをcontainer内へcopyし、host worktreeをbind mount
しない。`.git`、host build artifact、XDG data、credential、Docker socket、host pacman database /
config / cacheは共有せず、`--privileged`も使用しない。package transition testのlegacy sourceは
local `v1.16.0` tagからtemporary archiveとして生成し、Git metadataとは分離したnamed build
contextで渡す。build、test、release validationはcontainer固有のHOME / XDG directoryを使う
一般userとして実行する。image buildがclean production buildを1回所有し、runtimeはそのbinaryが
存在することを確認してfull host A–Dとrelease固有Gを1回ずつ実行する。

image build:

    env -u MAKEFLAGS -u MFLAGS make clean
    env -u MAKEFLAGS -u MFLAGS make -j8 --output-sync=target

runtime:

    env -u MAKEFLAGS -u MFLAGS make -j8 --output-sync=target test-host-release

Docker command、daemon、image build、またはvalidation stepが失敗した場合、diagnosticとnon-zero
statusをhostへ返す。実行containerは成功時・失敗時とも`--rm`で破棄し、temporary legacy archiveも
削除する。build cacheとlocal image `moguet-arch-validation:local`は後続実行で再利用できるよう残す。

このlaneはhostの通常build、`make test`、`make release-check`を置き換えず、それらから再帰的に
呼び出さない。release前にはhost validationとcontainer validationを別々に確認する。

Issue #404 Slice 3.6のroot trust / ALPM receipt boundaryは、追加のsecurity-specific installed fixtureで
確認する。

    make test-container-receipt

このtargetは既存のlocal `moguet-arch-validation:local` imageをdependency/toolchain baseとしてreuseし、
current sourceをhost bindではなくstandalone Docker contextからcopyする。image buildとruntimeはいずれも
`--network=none`で、CMake install graphが配置したroot-owned
`/usr/libexec/moguet/moguet-alpm-receipt-helper`だけをhookから実行する。actual Install、Upgrade non-match、
solver-introduced dependency、transaction failure / ABORTをephemeral container package databaseで確認し、
host package database、host `/run`、development-tree helperを共有しない。このtargetはsecurity Slice evidenceであり、
host A–D、offline E、actual provider / AUR / local Fを相互に代替しない。

Issue #485 Slice 2のSourceArtifactInstall boundaryは、selected-provider laneを上書きせず、別targetで確認する。

    make test-container-source-artifact-receipt

同じstandalone image infrastructureをreuseするが、実行owner、helper、protocol、`/run` state、assertionは
`SourceArtifactInstall`専用である。write-sealed artifact bytesからroot-owned stagingを作り、actual
`pacman -U`のInstall、Upgrade、same-version reinstall、downgrade、`--needed` skip、failure、
multi-artifact、replay / cross-owner isolationをephemeral container package databaseで確認する。単一artifact
matrixはproduction C++ transportから`SourceArtifactInstallReceiptObservation`とcausal evidenceまで通す。
`test-container-receipt`のselected-provider evidenceとは相互に代替しない。

Issue #476 Slice 1のinstalled binding feasibilityは、同じnetworkless imageを使うがproduction helperへ
接続しない専用characterizationで確認する。

    make test-container-installed-binding-characterization

runtimeはhost `/var/lib/pacman`を共有せず、自動破棄されるanonymous volumeだけをpacman root / local DB
authorityにする。Install、Upgrade、`--needed` skip、same-version different artifact reinstall、identical artifact
reinstall、identical same-second reinstallをactual `pacman -U`で実行し、fresh `desc` / `files` / `mtree`と
通常userから再取得したfilesystem-scoped opaque file handleを比較する。`name_to_handle_at(2)`をsupportしない
filesystem/runtime、またはidentical same-second replacementを区別できない環境はPASSへ丸めずfail closedする。
このtargetはfeasibility evidenceであり、provenance publication、host A–D、offline E、actual Fを代替しない。

Issue #476 Slice 2のstorage foundationは、host focused target
`test-xdg-generation-store`と`test-devel-build-provenance-store`で確認する。前者は#411から抽出した
raw immutable-generation/CAS機械層、後者は別namespace、strict codec、exact #411 binding、future-schema
refusal、typed lookup/publicationを所有する。normal queryは7-Bからreadし、7-C→S6がpublicationする。
このfocused evidenceはinstalled characterizationやcontainer transaction evidenceを代替しない。

Issue #476 Slice 3のbuild-context foundationは、host focused target
`test-invocation-owned-source-build-context`で確認する。`PinnedReviewedSourceBuild`だけをproduction mint入口とし、
exact reviewed Git treeから`.git`を含まないprivate recipe snapshotを作り、同じ一意なownerへprivate
`PKGDEST` / `BUILDDIR` / `SRCDEST`と固定`/usr/bin/makepkg` identityを束縛する。tracked symlink / gitlink、
editor overlay、dirty / untracked drift、unsafe path / root、shared fallbackはfail closedとする。fixed `/tmp`
parentはrootまたはeffective user所有だけを許し、group / other writableならsticky bitを必須とし、retained
descriptorとnamed identityをcontext lifetime中も再検証する。partial construction failureはretain済みのroot / child
だけをdescriptor-relativeにcleanupし、abort cleanup failureをprimary creation failureと別のtyped consequenceへ
保持する。current normal source-buildは7-Cからこのcontextを作り、S4のmakepkg phaseへ渡す。
context producer自体はinstall/publicationやdevel comparisonを呼ばない。

Issue #476 Slice 4のactual-build proofは、host focused target
`test-evaluated-devel-source-build`で確認する。exact reviewed snapshotと同じcontext内のprivate working recipeを
分離し、retained `/usr/bin/makepkg` FD、raw/evaluated source一致、`--nobuild`後のprivate mirror/worktree、
pre/post-build complete Git OID、dynamic version、fresh one-artifact inventory、retained-FD libalpm metadata、
archive / ALPM-MTREE SHA-256を一つのmove-only capabilityへ束縛する。pre-build stale packagelist、source shape drift、
ambiguous workspace、PKGDEST contamination、artifact replacement/mismatch、cross-context compositionはfail closedする。
このproofはcontextとartifactをSlice 5向けに保持するが、current source-build / install / CLI、provenance
publication、#475 observationを直接呼ばない。S5-A/B producerがretained artifactをtrusted transactionへ渡し、
S6-Bは完成したS5 result内のsemantic valuesだけを読む。詳細は
[`evaluated-devel-source-build-proof.md`](contracts/evaluated-devel-source-build-proof.md)を正とする。

Issue #476 S5-Bのpurpose/operation protocol、root helper publication、fresh local DB/generation、live mintの結合は
`test-exact-artifact-transaction-protocol`、`test-exact-artifact-transaction-receipt`、
`test-installed-package-record-observation`、`test-exact-installed-binding`で確認する。
最後のtargetは既存Slice 4/transport fixture executableの専用modeを使用し、通常host DBのtransactionは行わない。
canonical negative compileにはsame-name observer spoof、raw generation/binding/path/fd/tuple、historical decodeからの
fresh mint、private entry/receipt constructorの拒否を登録する。

    make test-container-exact-installed-binding

このinstalled acceptanceはnetworkless Dockerとanonymous volumeのDBを使用し、actual Slice 4 proofから
first Install、Upgrade、same-version reinstall、downgradeを通す。fixed pacman-confで解決した同じDB world、
PostTransaction anchor、通常userのnew ALPM handle、raw MTREE、opaque record generation、live bindingを確認する。
S5-Cの`InstalledDevelSourceBuildProof`完成までを確認し、XDG provenanceが作られないことを要求する。
host package DBはmount/変更しない。S5 laneはpublicationなしを維持する。
Slice 6-Bの内部publisherは`test-devel-build-provenance-publication`と`test-devel-build-provenance-publication-result`で
deterministic S4/S5 fixtureから検証する。6-Cのactual publicationは同じinstalled laneの別modeで確認する。

    make test-container-devel-publication

1つのfresh anonymous DB volumeで4 transactionsを順次実行し、各S5 receipt/fresh binding/final proofを
先に確認してからproduction publisherを呼ぶ。store世代1→2→3→4とopaque installed generationを
別々に記録する。same-version reinstallでも新世代へ進み、downgradeでもpublication順は逆行しない。
raw persistent bytesのSHA-256、schema v1/27 keys、final proofとの全field一致、旧世代の保存と
contiguous historyを確認する。runnerはcopied source hashesとraw documentsをstdoutへ出し、
検証者はcurrent candidateとの照合とrepository外へのevidence保存を行う。
S5-only targetはpublication-noneを引き続き要求する。#475 comparisonは7-B coordinator内だけに接続し、
7-Dがnormal routeから7-B/7-Cへ接続する。Slice 8の最終契約とmigration判断は
[devel tracking contract](contracts/devel-tracking.md)、final acceptanceの選択とevidenceは
[VALIDATION](validation.md)を参照する。S4/S5/S6のowner contractは変更しない。
詳細は[`exact-installed-artifact-binding.md`](contracts/exact-installed-artifact-binding.md)を正とする。

S5-Cのsingle-child coreのfinal construction/lineageは`test-installed-devel-source-build-proof`、lossless aggregateとcleanup consequenceは
`test-devel-source-artifact-install-result`で確認する。同じS5-B fixtureの出力を消費し、41-case matrixは複製しない。
同一fixture executableをbuildするfocused targetは別invocationで実行し、同じbuild outputへの重複buildを避ける。
finalizerのcomplete private authority、raw tuple/decoded binding/contradictory resultのconstruction firewallも
canonical negative compileへ含める。contractは[`installed-devel-source-build-proof.md`](contracts/installed-devel-source-build-proof.md)を正とする。

Issue #476 Slice 7-Aは`test-current-installed-artifact-binding`と`test-devel-git-revision-comparison`で確認する。
current observerは各callのfresh DB observationであり、S5 transaction proofではない。
Git comparatorはsource/algorithmを先に照合するpure value comparisonで、networkやassessmentを実行しない。
7-Bだけがこのcomparison foundationを消費し、normal routeは7-Dを参照する。詳細は
[`current installed observation contract`](contracts/current-installed-artifact-observation.md)を参照する。

Issue #476 Slice 7-Bは`test-devel-package-assessment`でtip-only P/I/R gates、#475 remote mapping、
remote成功後のone-time local recheckとcall countを確認する。normal routeは7-Dから接続し、assessmentからS6 publisherを呼ばない。
approved-source mintはown-I/O coordinatorだけで、canonical negative compileにS7-B firewallを追加する。
詳細は[`read-only assessment contract`](contracts/devel-package-assessment.md)を正とする。

Issue #476 Slice 7-Cは`test-reviewed-devel-source-build-execution`でtyped pinからS4/S5/S6を結合する。
normal ownerがtype erasure前に選べる専用variantを提供するが、7-Dがnormal finalizerからLegacy/AuthoritativeDevelを選択する。
S5/S6 contractを変更せず、partial install/publication/cleanup outcomesとlive context lifetimeを保持する。
詳細は[`reviewed devel execution bridge`](contracts/reviewed-devel-source-build-execution.md)を正とする。

Issue #485 Slice 5のclosed lifecycle / authoritative candidate gateは、同じnetworkless installed imageを
使う専用targetで確認する。

    make test-container-cleanup-authority

このtargetはsynthetic remote AUR rootとproduction collectorを使い、session mint、mutation前baseline、
actual `SourceArtifactInstall` dependency transaction、Install-only receipt、full successful invocation、
post-success current / policy query、correlation、aggregate、classifierまでを通してexact candidateが
`Eligible`になることを確認する。同じrunner内のUpgrade / reinstall / downgrade / `--needed` / failure / multi / owner isolation
matrixはnegative authorityを維持する。public `--rmdeps`、preview、prompt、removalを実行せず、host package DB / `/run`を共有しない。

Issue #372のlive aggregate gateは、provider selection、real AUR install、real local
PKGBUILD build / installを単一のfail-fast recipeから別containerで順に実行する。parallel makeの
contextでも後続laneを並行開始せず、providerまたはAUR failure後は残りのlaneを開始しない。
current Arch repository、public AUR、
container内のactual package transactionを使うため、`make test` / `make release-check`へ
actual executionを混ぜない。final RCでは下記Release flowの`release-validate`がhost / offlineの後に
このaggregateを呼ぶ。three live laneの詳細は既存runner出力で確認する。単独で調査する場合の入口は次のとおり。

    make test-container-live

`release-check`はlive targetのisolation、standalone Dockerfile、aggregate compositionを
static `test-live-contract`として確認するが、networkやcontainer runtimeが必要なこのgateの
成功を代替しない。

### Release flow

#### Publication statusとtag内の案内

root `VERSION`はそのsource treeのbuild versionの正本であり、公開済みreleaseの台帳ではない。
release preparationで次versionへ進んだRCと、最新の公開stableが異なることは正常である。
公開状態のauthorityはGitHub Releaseのtag、`draft=false`、`prerelease=false`、公開日時であり、
`main`へのmerge、tag作成、RCのVALID、milestoneの完了だけでは正式公開を証明しない。
`main`はstable line、`develop`はintegrationという役割を維持し、公開までの遷移を区別する。

README英日とcurrent project stanceの公開案内には、原則としてversion-neutralな
[最新のGitHub Release](https://github.com/seekerkrt/moguet/releases/latest)への導線を置く。
特定stableを併記する場合は「As of YYYY-MM-DD, the current released stable version is …」／
「YYYY-MM-DD時点の公開stableは …」という観測日付きのsnapshotと正式Release URLを使い、英日・stanceで揃える。
snapshotはその日までに実際に公開されたreleaseだけを指す。次releaseを準備するときも候補を先に公開済みへ昇格しない。
予定scopeはmilestone、機能の導入versionと移行はrelease notes / contractへ分離する。

tagへ入るcurrent-status文書には「このtreeはvX.Y.Zの準備中」「未公開」など、公開操作だけで
真偽が反転する無期限の断定を残さない。準備中の状態はrelease PR / Issueの時点付きevidenceへ記録する。
pre-tag reviewではRCとして正しいかに加え、同じbytesが公開直後や次release後も矛盾しないかを確認する。
version-neutralな導線と日付付きの既公開snapshotは、このimmutable tagでの読み方を保つための方針である。

#### 状態遷移とreview責任

release operatorは各遷移の実施責任を持ち、maintainerは次のreview結果とevidenceを確認して進行を判断する。
operatorとmaintainerが同一の場合も、実行とreviewの記録を分ける。

| 状態 | 完了条件 / 次の遷移 |
| --- | --- |
| Preparation / RC | release branchのexact candidateを固定し、RC validationとpre-tag reviewを完了してrelease PRをmainへmergeする。 |
| Tagged / publication pending | reviewed release merge commitへのannotated tagを確認する。tagだけで公開済みとは扱わず、review済みpayloadでGitHub Releaseを公開する。 |
| Published | 正式Releaseのtag・公開日時・draft / prereleaseとtag内文書をpost-publication reviewで照合する。mirror結果を確認し、main → develop回収PRへ進む。 |
| Recovered | 回収PRのmergeとmirrorを確認し、developのcurrent public docsを公開実態へ同期する。次の予定releaseと公開stableを分ける。 |
| Closed out | post-publication review、current docsの同期、回収・mirror・cleanupのevidenceが揃ってからcloseout完了を記録する。 |

pre-tag reviewはoperatorが対象SHA / candidate treeと文書を提示し、maintainerがtag作成前に確認する。

- README EN/JAのProject statusとDevelopment、project stanceの概要とcurrent capabilityを確認する。
- 最新の正式Releaseをread-onlyで確認し、stableのversion / URL / 観測日、milestoneの予定と履歴を区別する。
  RCの`VERSION`とpublished releaseの一致は要求しない。
- current-status内の準備中 / 未公開断定、古いstableの無期限断定、次releaseの先行公開表記を検出する。
  historical release preparation記録は当時の事実として保持する。
- `make test-public-documentation`、`make test-markdown-links`、`git diff --check`のevidenceと、
  英日本文の意味・migration・tracking default / opt-in案内を確認する。
  full RC approvalの必要laneは`validation.md`に従う別責務である。

未取得の公開状態、文書不整合、checker failure、公開後に誤りになる文言があれば、tag作成・公開へ進まない。
修正後はcandidateを再固定し、`validation.md`のinvalidation ruleに従って必要なevidenceを更新する。
tag作成後・公開前に不整合を発見した場合も公開を止め、tagを暗黙に移動・再作成せずmaintainer判断へ戻す。

#### Preparationとcandidate validation

    git switch develop
    git pull --ff-only origin develop
    git switch -c release/vX.Y.Z

リリース準備のactual diffと生成済みman等を整合させ、対象candidateを固定する。
新規fileを含む場合は候補に含めるpathを明示して先にstageし、非ignored untrackedが残らない状態にする。
trackedのstaged / unstaged変更は許容される。実行中は編集・stage操作や同じbuild treeの別validationを並行しない。
candidate / hygiene / default profileの詳細は[`validation.md`のRC policy](validation.md#4-release-candidate)を正とする。

    env -u MAKEFLAGS -u MFLAGS make release-validate

このentrypointはclean、production build、host、offline/current Arch、liveまでを実行するため、
Docker image buildのnetwork利用とcontainer内actual transactionを含む。default環境のsanitationはscriptが所有する。
summaryとexit statusを確認し、必要なlog pathをcandidate / 時刻 / exact commandとともに記録する。
INVALIDや取得失敗では停止原因を解消してcandidateを再固定し、新candidateへ古いPASSを転用しない。
個別targetはdebug / focused確認に利用できるが、それだけで最終RCの完了とはしない。

VALID後もactual release-preparation diffとstatusを確認し、stage / commit、release PR、
main merge後のtag、release notes抽出・目視確認、GitHub Release、mirror確認、develop回収とcleanupを
operatorが行う。automated VALIDはこれらの実行許可や完了を意味しない。
stage対象はそのreleaseのexact path setを実行直前にactual diffと照合して選び、historical listを流用しない。
pre-tag review済みcandidateをcommitし、release branchからmain向けPRのreview / mergeを完了してから次のtag段階へ進む。

ccache / mold parityは必要なreleaseでの追加validationであり、上記default gateの代替にしない。
それぞれのexact compile / link scopeとclean / incremental条件を`validation.md`に従って記録する。

#### TagとGitHub Release公開

pre-tag reviewを完了したrelease PRのmerge後:

    git switch main
    git pull --ff-only origin main

    git tag -a vX.Y.Z -m "vX.Y.Z"
    git push origin vX.Y.Z

    if ! release_notes_payload=$(mktemp); then
        printf '%s\n' 'release notes payload: unable to create temporary file; release was not created' >&2
        exit 1
    fi
    trap 'rm -f "$release_notes_payload"' EXIT HUP INT TERM

    if ! sh scripts/extract-release-notes.sh >"$release_notes_payload"; then
        printf '%s\n' 'release notes extraction failed; release was not created' >&2
        exit 1
    fi

    printf '%s\n' 'Inspect the release notes payload before creating the release:'
    if ! cat "$release_notes_payload"; then
        printf '%s\n' 'release notes payload inspection failed; release was not created' >&2
        exit 1
    fi

    if [ ! -s "$release_notes_payload" ]; then
        printf '%s\n' 'release notes payload is empty; release was not created' >&2
        exit 1
    fi

    if ! version=$(tr -d '[:space:]' < VERSION); then
        printf '%s\n' 'VERSION could not be read; release was not created' >&2
        exit 1
    fi
    if ! grep -Fqx "# Moguet v$version" "$release_notes_payload"; then
        printf '%s\n' 'release notes payload verification failed; release was not created' >&2
        exit 1
    fi

    gh release create vX.Y.Z --title "vX.Y.Z" --notes-file "$release_notes_payload"

tag mirrorとGitLab Release mirrorの完了を確認する。uploaded assetがないreleaseではGitLab asset linkが0件でも正常とする。

`RELEASE_NOTES.md`は過去releaseの履歴も保持するため、そのまま`--notes-file`へ渡さない。
`sh scripts/extract-release-notes.sh`は`VERSION`と一致するcurrent top-level sectionだけを出力し、
current headingが0件または複数なら失敗する。GitHub Release作成前にこの出力を確認し、実際に
渡すpayloadがcurrent release sectionだけであることを確認する。

#### Post-publication reviewとdevelop回収

operatorは公開直後に正式Release URL、tag / peeled commit、公開日時、draft / prereleaseをread-onlyで確認し、
maintainerは公開済みtagのREADME EN/JAとproject stanceを再読する。公開前のworking treeだけで代用しない。
version-neutralな導線、日付付きsnapshotの事実、移行案内、historical / planned scopeの区別をpre-tagと同じ観点で照合する。
mirror完了や回収PRのmergeだけで文書の整合を確認済みとは扱わない。

公開後の不一致や取得失敗はcloseoutを停止する。published tagの移動・再作成やReleaseの削除・unpublishで修復しない。
文書のforward fixをdevelop向け通常PRへ分離し、公開済みartifactに残る制限と修正予定を記録する。
mainへの反映は次のrelease PRで行う。必要な回収は続けられるが、未解消findingをcloseout完了へ丸めない。

`main`から`develop`への回収PRを作成する。protected branchをlocal mergeやdirect pushで更新しない。

    gh pr create --base develop --head main

回収PRのmergeとmirror完了後、local branchを更新する。

    git switch develop
    git pull --ff-only origin develop

#### Current docs同期とcloseout review

回収後、operatorはdevelopのREADME EN/JAとproject stanceを正式Releaseへ照合し、
日付付きstable snapshotを最新の公開結果へ更新する。次の予定releaseはmilestoneへ接続し、
source `VERSION`の値だけで公開済みと断定しない。修正があれば通常のdevelop向けPRとfocused docs validationを通す。
maintainerはexact diff、英日parity、Release URL、現在のproduct説明を確認し、tag内の案内との違いも記録する。

`scripts/check_public_documentation.py`はcurrent-statusの限定領域で、version-neutralな公開導線、
日付付きstable snapshotのversion / URL / 観測日の文書間整合、既知の無期限な準備中表現をdeterministicに検査する。
GitHub API、公開日時の実在、snapshotが最新か、milestoneのopen / closed、任意の自然文の意味は自動判定しない。
これらはpre-tag / post-publication / closeout reviewの手動checkであり、checker PASSを公開状態の証明にしない。

closeout evidenceへreview担当、観測日時、正式Release URL、tag object / peeled commit、main / develop SHA、
文書のexact diffとvalidation結果、mirror / 回収 / cleanup結果、残存findingを記録する。
不整合・未取得・必要な修正PRの未完了があればcloseout完了やmilestone完了を記録しない。
cleanupはそのreleaseで承認された対象だけに行い、下記historical path setやv2.1.0 closure例をそのまま実行しない。

#### Historical release preparation examples

以下のstage例とその説明は**v2.8.0 release preparationのhistorical example**であり、当時のpath名を含む。
current releaseのscope / stage対象のauthorityではない。各releaseのscopeは対象milestoneを正とし、release preparationでは
actual diffから新たなexact path setを定める。下記listをそのまま実行しない。

    git status --short

    git add -- \
        Makefile \
        VERSION \
        README.md \
        README.ja.md \
        RELEASE_NOTES.md \
        containers/arch-live-validation/Dockerfile.aur \
        containers/arch-live-validation/Dockerfile.local \
        containers/arch-live-validation/aur-pacman-gateway.sh \
        containers/arch-live-validation/local-pacman-gateway.sh \
        containers/arch-live-validation/aur-stage-artifact.py \
        containers/arch-live-validation/local-stage-artifact.py \
        containers/arch-live-validation/run-aur-install.sh \
        containers/arch-live-validation/run-local-install.sh \
        docs/DEVELOPMENT.md \
        docs/contracts/evaluated-devel-source-build-proof.md \
        docs/contracts/devel-normal-routes.md \
        docs/contracts/reviewed-devel-source-build-execution.md \
        source/reviewed_devel_source_build_execution.cpp \
        tests/evaluated_devel_source_build_test.cpp \
        tests/test-devel-tracking-bootstrap.py \
        tests/fixtures/devel-production-topologies.md \
        tests/test-install-layout.sh \
        man/moguet.1 \
        man/ja/moguet.1 \
        po/moguet.pot \
        po/ja.po \
        tests/test-live-contract.sh

    git diff --cached --name-only | LC_ALL=C sort
    git status --short
    git commit -m "vX.Y.Z release準備"
    git push -u origin release/vX.Y.Z

    gh pr create --base main --head release/vX.Y.Z

上記の`git add`は、v2.8.0 release preparationでstage対象とする27 pathsを1件ずつ明示した
当時のrelease用のexact path setです。`git add .`や代表pathだけのpartial listへ置き換えません。
commit前にcached path一覧をactual diffと再照合し、release scopeのunstaged / untracked pathや
unrelatedなstaged pathがないことを確認します。

root `VERSION`、README EN/JA、`RELEASE_NOTES.md`、generated man EN/JA、gettext metadataを同期します。
`docs/DEVELOPMENT.md`自身は今回のexact path setとその理由を保持します。v2.8.0は機能追加と
correctness改善を含むMINOR releaseであり、v2.7.1のmaintenance PATCHとは異なります。
`docs/COMPATIBILITY.md`と`docs/contracts/**`は実装時に更新済みで、v2.8.0の記述は安定した
contractまたは機能の導入versionを表します。追加のdevelopment-candidateからreleasedへの
状態遷移はなく、release-state変更のための編集は不要です。
`docs/contracts/evaluated-devel-source-build-proof.md`は新しいrelease metadata authorityではなく、
Issue #562完了後に再混入したrepo-wide markdownlint regression（F-01）のrelease-blocking最小修正として、
余分な空行1行の削除だけを含めます。
追加のlive AUR/local Dockerfile 2件、`run-local-install.sh`、`tests/test-live-contract.sh`は
release metadata authorityではなく、release validationで発見されたtrusted-helper transport driftの
release-blocking finding fixです。canonical installed helperと限定sudo authority、local runnerの
production invocation assertionを同期し、static contractで再発を検出します。
さらにlive AUR/localのcross-UID sealed procfd capability不足とtrusted-helper root stagingへの
live gateway driftをrelease-blocking fixとして修正します。Makefileの両live runだけにSYS_PTRACEを追加し、
両gateway / staging helper / runnerを同期します。negative casesとpackage inventory / reason検証を維持します。
さらに通常Autoのauthoritative devel更新を既存のexact closure / SourceReady経路へ接続します。
上記production source 1件、C++ / Python lifecycle test、対応するnormal route / execution contractと
代表topology文書を含め、bootstrap後のGitRevision更新もbuild / install / S6まで検証します。
Missing trialの偽装や保存済みbaselineの削除は行いません。closure declineによる既存P/R保持も検証します。
この追加修正のvalidationは新candidateに帰属し、WIP以前のgate結果を転用しません。
さらに`tests/test-install-layout.sh`のnested Makeはtest-owned `BUILD_DIR` / `TARGET`へ隔離し、
custom `PREFIX` / `LIBEXECDIR`検証がrepositoryのcanonical `build/cmake-production`や
repo-root `moguet`を再configure / rewriteしないことをtest自身で確認します。

`scripts/check_public_documentation.py`はroot `VERSION`からcurrent release sectionを動的に求め、
`tests/test-public-documentation-checker.py`のversion文字列はその動作を検証する独立fixtureです。
そのため今回のrelease versionを複製する変更は行いません。過去releaseの導入versionも書き換えません。

`PKGBUILD`はroot `VERSION`を動的に読み、published tagへprojectするためcontent changeはありません。
man templateの`man/moguet.1.in` / `man/ja/moguet.1.in`は`@VERSION@`でversion independentに保ち、
既存の`September 2026`も維持するため、version bumpだけでは変更しません。
`po/POTFILES.in`はsource extraction inventoryが変わる場合だけ更新し、release numberingでは変更しません。
今回はinventory変更なし、completionもversion independentです。
CMake、fixture package metadata、上記以外のproduction source / container files / testsには
今回のrelease preparationまたはfinding fixによる変更contractがないため、current listへ含めません。
v2.1.0固有の履歴は下記の`v2.1.0 post-release closure`として別に扱います。将来のreleaseでは、このlistを
流用せず、そのreleaseで監査済みのexact path setへ置き換えます。

### v2.11.0 release preparation exact path set

この節はv2.11.0準備当時のhistorical recordであり、current releaseのstage対象や公開状態のauthorityではない。

v2.11.0では、feature / contract / completion / localization等の実装変更はdevelop上で完了済みであり、
release preparation自体のtracked変更は次の15 pathsへ限定する。

    VERSION
    CMakeLists.txt
    Makefile
    README.md
    README.ja.md
    RELEASE_NOTES.md
    docs/development.md
    man/moguet.1
    man/ja/moguet.1
    po/moguet.pot
    po/ja.po
    tests/evaluated_devel_source_build_test.cpp
    tests/fixtures/current-package/install-payload.txt
    tests/test-build-authority-closure.sh
    tests/test-install-layout.sh

`PKGBUILD`はroot `VERSION`を動的に読むため変更しない。
`man/moguet.1.in` / `man/ja/moguet.1.in`は`@VERSION@`を保持するversion-independent templateなので
変更せず、generated manだけを再生成する。completionもversion-independentであり、
`po/POTFILES.in`もextraction inventory変更がないためrelease preparationでは変更しない。

fresh final RCのhost laneでは、completion CTestが使用する`EXCLUDE_FROM_ALL`の
`moguet-cli-authority-exporter`がclean build後のfull CTest frontendからbuildされない
dependency edge欠落を検出した。`cmake-test-build`がexporterをexplicit prerequisiteとして
buildするよう修正し、`tests/test-build-authority-closure.sh`でそのedgeをregression guardする。

fresh final RC epoch 2では、installed `README.md` / `README.ja.md`が
`RELEASE_NOTES.md`を相対参照する一方、canonical install payloadへ
`RELEASE_NOTES.md`が含まれていないdocumentation closure欠落を検出した。
release notesを正式なinstalled public documentとしてCMake / Make frontend /
current-package payload authorityへ追加し、install-layoutの通常・custom・uninstall
contractで所有を固定する。package-transitionはcurrent-package payload authorityを
そのままconsumeするため、個別のtransition recipe変更は行わない。

fresh final RC epoch 4ではhost lane通過後、Arch validation containerで
`cpp.devel_tracking_bootstrap`のpatch-selection fixtureが失敗した。
containerは`XDG_CONFIG_HOME`を明示する一方、ReviewedBuildFixtureが
HOME / XDG_CACHE_HOME / XDG_STATE_HOMEだけをfixture-localへ隔離していたため、
先行する`cli.upgrade_patch_bootstrap`とpatch association registryを共有していた。
fixture-localな`XDG_CONFIG_HOME`も所有させ、CTest間のambient config state依存を除去した。
同一のshared XDG_CONFIG_HOMEを使った#31→#157の再現試験と、
`make test-container`全体の再検証はいずれもPASSした。

このpath setはv2.11.0だけのrelease-preparation authorityであり、後続releaseへ流用しない。

### v2.12.0 release preparation exact path set

この節はv2.12.0準備当時のhistorical recordであり、current releaseのstage対象や公開状態のauthorityではない。
当時の公開stable / RC表現を保持する。後続releaseには上記のPublication status方針を適用する。

Issue #673、#674、#677はdevelopへ統合済みであり、release preparationでは再実装しない。
root `VERSION`、current release案内、英日release notesとcanonical generatorの出力を更新する。
今回のrelease metadata差分は次の10 pathsであり、v2.11.0のhistorical listを流用しない。

    VERSION
    README.md
    README.ja.md
    RELEASE_NOTES.md
    docs/development.md
    docs/project-stance.md
    man/moguet.1
    man/ja/moguet.1
    po/moguet.pot
    po/ja.po

manは既存templateからMakeの各man targetで生成し、gettextは`make update-po`でPOT生成とJA同期を行う。
msgmergeが保持するJA catalogの`Project-Id-Version`はrelease metadataとして2.12.0へ更新する。
`PKGBUILD`はroot `VERSION`を動的に読み、man template、completion、`po/POTFILES.in`は今回の
version変更に依存しないため変更しない。production code、tests、build設定の変更も含めない。
READMEとproject stanceは公開stable v2.11.0と準備中のv2.12.0を区別する。
候補固定後のfresh `release-validate`、current release notes payloadと独立監査の確認をもって
RCを判定し、正式公開やcommit / pushの完了とは扱わない。stage対象は実行直前にactual diffと再照合する。

### v2.12.1 release preparation exact path set

この節は2026-10-14のv2.12.1 release preparation記録であり、公開状態のauthorityではない。
scopeは[v2.12.1 milestone #34](https://github.com/seekerkrt/moguet/milestone/34)と、
main `a22990039a7b0b903f3ab2ea435b646485b6fb4d`から
develop `5c2ca012a55adaef7473f1581117beabafd3f2fd`へのactual tree diffで確定した。
Issue #683の公開status / review手順 / offline checkerと、#686のMarkdown lint 17件の最小修正は
developへ統合済みであり、再実装しない。#684は限定調査でMoguet production bugを確認せず、
repository修正なしという完了結果をrelease notesへ反映する。

v2.12.0に対して後方互換なPATCH maintenance releaseとする。
production C++、CLI semantics、config / storage、package install behaviorは変更しない。
release preparation自体のtracked差分は次の7 pathsへ限定し、過去releaseのpath setを流用しない。

    VERSION
    RELEASE_NOTES.md
    docs/development.md
    man/moguet.1
    man/ja/moguet.1
    po/moguet.pot
    po/ja.po

man EN/JAはMakeの各man targetで既存templateから生成し、POT / POは`make update-po`で同期する。
msgmergeが保持するJA catalogの`Project-Id-Version`だけはrelease metadataとして2.12.1へ更新する。
翻訳本文、man template、completion、`po/POTFILES.in`は変更しない。
`PKGBUILD`はroot `VERSION`を動的に読むためcontent changeを必要としない。
`RELEASE_NOTES.md`はv2.12.1の英日sectionを先頭へ追加し、v2.12.0以前のbytesを保持する。

公開文書のpre-tag reviewでは、README EN/JAとproject stanceの2026-10-13時点の
公開stable v2.12.0 snapshot、`releases/latest`、product status、milestoneの予定と履歴、
tracking default OFFと移行案内を正式GitHub Releaseへ照合する。
source `VERSION=2.12.1`を公開済みと読み替えず、同じ文書bytesがv2.12.1公開後も正しいことを確認する。
既存文書はこの条件を満たすため、release preparationでは追加変更しない。

この準備段階はgeneration、current payload抽出、focused validation、独立監査までを対象とし、
fresh final RC、commit / push / PR、tag / Release公開、post-publication / closeout完了は別工程とする。
focused evidenceをRC approvalへ昇格せず、final candidateでは`validation.md`のfresh RC epochを開始する。
Issue #684の自然警告のexact errno / signalは未確定で、任意packageの無害性も保証しない。
次のRC operatorは[#684 closeout](https://github.com/seekerkrt/moguet/issues/684#issuecomment-6140663705)の
限定non-blocking判断と環境・artifact・install境界の再評価条件を適用し、警告を抑制しない。
準備candidate、exact diff、各command / status、pre-tag reviewと監査結果はrepository外の
`~/handoffs/moguet/release-v2.12.1/`に保存する。後続のstage対象は実行直前のactual diffから再確定する。

### v2.1.0 post-release closure

mainからdevelopへの回収PRとGitLab mirror完了後、次の順にreleaseを閉じる。GitHubを
authorityとして扱い、GitLabへ同じrefを手動pushしない。

1. GitHub authority上の`release/v2.1.0`を削除する。
2. GitLab mirror側で同branchの削除/pruneが完了したことを確認する。
3. local、GitHub、GitLabの`main` SHAが一致することを確認する。
4. local、GitHub、GitLabの`develop` SHAが一致することを確認する。
5. local、GitHub、GitLabのannotated `v2.1.0` tag objectが一致することを確認する。
6. annotated `v2.1.0` tagのpeeled commitが一致することを確認する。
7. local、GitHub、GitLabに`release/v2.1.0`が存在しないことを確認する。
8. local worktreeがcleanであることを確認する。

削除操作そのものはGitHub authorityで完了させる。以下は削除後のread-only確認例であり、
placeholderの`<tag-object-sha>`には手順5で確認したGitHub tag object SHAを使う。

    git rev-parse main develop v2.1.0 v2.1.0^{}
    git ls-remote origin refs/heads/main refs/heads/develop refs/tags/v2.1.0 'refs/tags/v2.1.0^{}'
    git ls-remote gitlab refs/heads/main refs/heads/develop refs/tags/v2.1.0 'refs/tags/v2.1.0^{}'
    gh api --method GET repos/seekerkrt/moguet/git/ref/heads/main
    gh api --method GET repos/seekerkrt/moguet/git/ref/heads/develop
    gh api --method GET repos/seekerkrt/moguet/git/ref/tags/v2.1.0
    gh api --method GET repos/seekerkrt/moguet/git/tags/<tag-object-sha>
    git branch --list release/v2.1.0
    git ls-remote --heads origin release/v2.1.0
    git ls-remote --heads gitlab release/v2.1.0
    git status --short --branch

## Notes

- `main` は完成品を置く棚として扱う
- `develop` は普段の作業机として扱う
- `main` / `develop`はprotected branchとして扱い、更新はPR経由とする
- 実装後はPR作成・merge・branch削除・mirror結果・clean確認まで締める
- published tagは移動・再作成せず、通常recoveryでReleaseを削除・unpublishしない
- 大きなリネームや破壊的変更は major release で扱う

Issue #476 Slice 7-Dのnormal routingは`test-aur-devel-route`、normal finalizerのS4/S5/S6結合は
`test-normal-reviewed-devel-execution`で確認する。normal routeの既存query/preflight/runner/reducer/CLI/dry-run tests、
construction firewalls、frontendを併用する。contractは[devel normal routes](contracts/devel-normal-routes.md)。

Issue #564 Slice 5のsplit authorityは、追加したfocused target
`make test-split-devel-artifact-authority`と、同じproduction bootstrap fixtureの`--split`選択で確認する。
後者は`devel-tracking-bootstrap-test`をbuildしたうえで
`python3 tests/test-devel-tracking-bootstrap.py build/cmake-testing/tests/devel-tracking-bootstrap-test --split`
を実行する。D/I/T/B、非連続artifact index、partial binding/publication、mixed eligibility、#545を対象とする。
既存S5/S6 coreのfocused evidenceを併用し、canonical/actual/container evidenceへ読み替えない。

Issue #564 Slice 6の代表recipeは同じfixtureの`--topologies`選択で確認する。
`python3 tests/test-devel-tracking-bootstrap.py build/cmake-testing/tests/devel-tracking-bootstrap-test --topologies`
は3 topologyを既存production chainへ通す。既定の`make test-devel-tracking-bootstrap`にも含まれる。
[実recipe evidence・fixtureの縮約範囲](../tests/fixtures/devel-production-topologies.md)を参照する。

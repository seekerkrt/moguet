# Moguet

[English](README.md)

<!-- parity:overview -->
## 概要

Moguetは、Arch Linuxで日常的なAUR利用を扱うpacman-first AUR helperです。
検索、依存関係の解決、取得、review、build、install、updateをworkflowとして組み立て、
必要に応じてpackageごとのsource-build preferenceも扱います。package transactionは
`pacman`、PKGBUILDの評価とbuildは`makepkg`、Git objectとtransportは`git`へ委ねます。
Moguetはlibalpmからpackage metadataとrelationshipをread-onlyで取得し、各toolの間で
対象、実行順序、review、validationを組み立てます。

MoguetはArch Linux、pacman、AURの公式projectではありません。独立したpackage
manager、既存AUR helperの完全なclone、pacmanやmakepkgの契約を置き換えるtoolでも
ありません。

<!-- parity:name -->
## 名称とidentity

project / brandの正式名称は **Moguet**、読みは **モグエット** です。command、
binary、package、XDG application名は`moguet`、projectが所有するenvironment
variableは`MOGUET_*` prefixを使います。

名称は、日本語の「もぐもぐ」と、小さなものを表す英語の接尾辞`-let`を出発点に
しています。そこから生まれた*Mogulet*を、フランス語で「すずらん」を意味する
*muguet*へ寄せました。小さく慎ましい姿でありながら毒を持つ花の性質を、危険や
曖昧さを警告し、authoritativeな判断ができなければexternal mutation前に停止する
小さなhelperへ重ねています。

Moguetはproject固有の造語です。正式なproject表記は **Moguet**、正式な読みは
**モグエット** です。

Moguetは、作者自身のArch LinuxやAURへの興味と学習から始まり、AIを活用した開発も取り入れながら育ててきた個人projectです。現在も開発を通じて成長を続けています。
v2では日常利用できることを目指し、correctnessとregression preventionを重視して
保守的に設計してきました。automated regression、controlled integration、container検証、
実packageのdogfoodで根拠を積み重ねていますが、bug-freeやupstream codeの安全性を
保証するものではありません。検証の考え方は[validation policy](https://github.com/seekerkrt/moguet/blob/develop/docs/validation.md)を
参照してください。

<!-- parity:status -->
## Project status

2026-12-06時点の公開stableは **[v2.13.0](https://github.com/seekerkrt/moguet/releases/tag/v2.13.0)** です。
最新の公開stableは[最新のGitHub Release](https://github.com/seekerkrt/moguet/releases/latest)で確認してください。
継続開発は`develop`へ統合し、`main`はdefault branch / stable release lineとして維持します。
source treeの`VERSION`はbuild versionを表し、
最新の公開releaseとは異なる場合があります。trackingの既定変更と移行案内は
[release notes](RELEASE_NOTES.md#moguet-v2120)を参照してください。
以下は現在の実装状況です。

### 実装済みのcurrent機能

- 日常的なAUR helperの主要workflowであるsearch/info、dependencyの調査・plan、fetch/review、
  build/install、repository + AURのupdate orchestration、provider選択、source-aware routingを
  実装済みです。split packageや混在dependencyの対応範囲には、文書化されたroute別の制限があります。
- package単位のsource-build environmentには、明示的に使い分ける3つの形があります。
  `moguet build <pkg> V=K...`は今回限りの指定です。
  `moguet add-src <pkg> V=K...` / `moguet edit-src <pkg>`でpersistent preferenceを管理し、
  `moguet build <pkg> --use-preference`で明示的に再利用します。
  `moguet build <pkg> V=K... --save-preference`はremote build/install lifecycle成功後に、
  明示したassignmentだけを保存済みpreferenceへ昇格します。明示assignmentが必須で、既存preferenceを
  黙って上書きしません。通常のone-off buildは保存せず、patch編集のauthorityとも分離しています。
  詳細は[source preference contract](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/source-build-preference-xdg.md)を参照してください。
- Bash / Zsh / Fishのcontext-aware completionは、plain `moguet -S`のlocal sync package名prefix、
  有限のtyped `--build-mode=`値、versionを特定したupstream snapshot由来のboundedなdelegated
  `-Q` option tokenに対応します。package lookupはlocal-onlyでdatabaseをrefreshせず、provider failure時は
  static completionへfallbackします。任意のpacman semanticsの推測や全operationのdynamic対応は行いません。

### 実装済みのExperimental機能

**Patch customizationは実装済みで、Experimentalです。** local association/listing、AUR association、
upgrade-familyでの発見と明示Applyに対応します。reviewed ordinary AUR経路では、既存root `PKGBUILD`と
既存top-level `*.install`のaccepted content editを、変更fileごとに1 patchを持つordered seriesとして
明示保存し、将来のupstream更新へ再適用できます。series全体をstrictにreplayし、旧PKGBUILD-only recordとの
互換性も維持します。永続的なadd/delete/rename/type/mode変更、任意・nested・binaryのsource payloadは
非対応です。local consumerはPKGBUILD-onlyのままです。
詳細は[patch customization contract](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/patch-customization.md)を参照してください。

Experimentalはpublic surface、record schema、selection UXが今後も変わり得ることを示します。
未実装やunsafeという意味ではなく、reviewやprovenanceによるupstreamの安全保証でもありません。
patch保存と将来のApplyには、それぞれ別の明示選択が必要です。

### 将来の拡張候補

customization対応のauthoritative devel proof/provenanceや、現在の対応範囲を越えるcompletion contextは
別follow-upです。特定releaseへの収録を約束するものではありません。generic profile abstractionは
current requirementとして採用していません。

### 非目標と制限

pacmanやmakepkgの再実装、`makepkg.conf`の置換、`/etc/makepkg.conf`の自動編集は行いません。
pacman完全互換や全AUR package・全dependency topologyへの対応も主張しません。defaultのTab時AUR network検索や、
利用者の明示的な意図なしでのpersistent config書き込みはcurrent contractに含めません。

customizationの開発はv2.xで続けます。過去のv3 planning labelは次majorの予約ではなく、具体的なbreaking change、
rebranding、generation reset等の互換性上の理由が生じた時点でmajorを改めて判断します。
Experimental機能の実装だけを理由にmajor bumpするものではありません。
詳しくは[project stance](https://github.com/seekerkrt/moguet/blob/develop/docs/project-stance.md)を参照してください。

GitHubがcanonical、GitLabはmirrorです。MoguetがAUR helperであることと、Moguet自身のAUR package公開は別です。
repositoryのPKGBUILDはrepository提供のpackaging手段であり、公開済みMoguet AUR pageはありません。
AUR publicationは別の判断として残します。packageは`jpacker` command aliasを提供しません。
過去のtransitionとrelease詳細は[release notes](RELEASE_NOTES.md)と[migration guide](docs/migration/v1-to-v2.ja.md)を参照してください。

他のAUR helperではそのまま進む操作でも、Moguetでは追加の確認や選択が必要な場合があります。
処理を進めてよいと確立できなければ、warningや理由を示して停止します。reviewとprovenanceは
判断と実際のbuild/installの対応を保つ仕組みであり、upstream codeやpackageの安全性を保証しません。

<!-- parity:safety -->
## 設計と安全境界

- `moguet`は通常ユーザーで実行します。system package transactionが必要な操作だけ
  `sudo pacman`を呼び、AUR sourceの取得・review・buildをrootでは実行しません。
- package transactionは`pacman`が所有し、Moguetはlibalpmでpackage metadataと
  relationshipを読み取り、AUR更新確認の版を比較します。PKGBUILDの評価とpackage buildは`makepkg`、
  AUR repository取得は`git`が所有し、Moguetはこれらを再実装しません。
- `deps`と`plan`は調査・表示だけを行い、clone、build、installしません。`fetch`は
  未取得repositoryをcloneし、既存cloneでは`git fetch origin`だけを実行します。
  pull、merge、reset、working tree更新、build、installは行いません。
- repository metadataの取得失敗と、確認済みの不在は区別します。Auto `-Si`は不在を
  確認できた場合だけAURへfallbackし、取得失敗targetをdiagnostic付きで除外して独立targetを
  続行します。`revert`は対象ごとのmetadata確認をpreference削除前に行い、失敗targetの
  preferenceを保持し、成功したrepository targetを既存のgrouped reinstallへ渡します。
- 通常のAUR検索ではHTTP非2xx、明示的なRPCエラー、空本文の候補を除外し、
  失敗した検索語ごとに標準出力へ警告します。正常な空配列には警告しません。
  他の語は検索を続け、公式検索の成功または正常なAUR候補があれば終了0です。
  refresh前の確認でこれらの応答失敗が分かった場合は権限要求前に停止します。
- AUR RPCの接続期限は10秒、接続時間を含む1要求全体の期限は30秒です。
  低速で受信が続いていても期限を超えると通信に失敗します。更新確認では、
  そのバッチを取得不能として後続のバッチを照会します。複数の要求を送る操作は
  合計で30秒を超えることがあります。応答待ちは `Ctrl+C` で中断できます。
- AUR infoはinstalled stateを取得できない場合、`no`ではなく取得不能表示とwarningを出します。
  Auto searchの`[installed]`は成功したforeign inventoryへの所属だけで付け、取得不能時は
  warningとともにannotationを省略します。これらのoptional表示だけではsearch / infoの
  成功規則を変更しません。AurOnly searchはinstalled / repository metadataをqueryしません。
- dependency edgeはtyped requirement、source-aware candidate、constraint resultを保持します。
  `deps`は`Unsatisfied` / `Unknown`をwarning付きで継続し、`plan`はincompleteとして表示します。
  `Invalid` / `Conflicting`はfail-closedです。`fetch`、build、install、upgrade、local buildは
  `Unsatisfied` / `Unknown`の場合、clone、fetch、source mutation、build、sudo、pacman、transaction
  より前に停止します。
- AURの`Conflicts` / `Replaces`宣言は、provided componentとversion付きrelationを含め、
  build / install前にinstalled packageとplanned packageへ照合します。diagnosticはinstalled
  packageとのconflictとplanned targetとのconflictを分け、matching replacementはreviewが
  必要なpotential impactとしてだけ表示します。Moguetはpackageの削除、replacement targetの
  選択、conflict解決を自動実行しません。
- relation assessmentが利用不能（`Unknown`）またはinvalidならfail-closedとし、absenceとして
  表示しません。completeな観測でcurrent / planned packageまたはprovided componentに一致が
  ないと確認できた場合だけ、そのrelation guardを解除します。宣言自体は残り、transaction
  authorityはpacman / libalpmです。`-Si`はsource metadataを表示し、このstatefulな判定を
  plan / build preflightへ明示的に延期します。
- 複数provider candidateが残る場合、interactive TTYではsource-aware candidateを番号付きで
  表示します。確定済みのrepositoryまたはAUR候補集合内で、番号1件、複数番号（`1 3`、
  `1,3`）、inclusive range（`1-3`）、除外（`^4`、`^2-4`）を使えます。`a` または `all`
  （大文字小文字を区別しません）で未インストールの候補も含めて表示中の全候補を選べます。
  `all,^2` のように除外も指定できます。defaultはありません。
  empty input、`q`、`quit`、`cancel`、EOFは選択を取り消し、invalid inputは再入力します。
- interactive provider一覧では、candidateのpackage名と同名のpackageがread-only local
  package databaseにあればlocalizedな`[installed]`を末尾へ付けます。未install candidateには
  suffixを付けず、lookup不能時はwarningと`[installed state unknown]`を表示します。この
  name-only observationはprovenanceやversion compatibilityを証明せず、candidate順、番号、
  明示選択の必要性を変更しません。
- non-TTYと`--noconfirm`ではprovider inputをstdinから読まず、candidateを自動選択しません。
  未選択のambiguous providerはfail-closedで停止します。
- `moguet -S --select [--needed] <query>`はofficial repositoryとAURからsource-awareなroot
  package candidateを検索します。interactive TTYではpackage番号、空白・comma区切りの
  複数番号（`1 3`、`1,3`）、inclusive range（`1-2,4`）、除外（`^4`、`^2-4`）、
  表示済みofficial groupの`@group` selectorを受理します。group展開後にも除外を適用します。
  provider選択も同じ数値構文を使います。root candidateが1件でもdefaultは
  ありません。empty input、`q`、`quit`、`cancel`、EOFは取消とし、invalid inputは同じ
  candidate一覧に対して再入力します。
- root package discoveryはnon-TTY stdinまたは`--noconfirm`ではcandidate queryもpromptも
  開始しません。selectionとstatic preflightの完了後、selected repository rootをexactな
  `repository/package`の1 transactionとして先に実行し、成功した場合だけselected AUR
  rootを既存source-build lifecycleへ渡します。後続AUR failureは完了済みrepository
  transactionをrollbackしません。
- 選択したproviderから新たな曖昧な依存が見つかると、対話時は候補が揃った要求について
  追加で質問し、既存の選択も再取得した候補と照合します。取消後は再探索しません。
  1回の依存解決で再計画は最大32回で、未解決のまま実行することはありません。
- provider choiceは現在のinvocation内だけで所有します。`deps` / `plan`はselectedと
  ambiguous providerを区別し、selected AUR providerのPackageBaseはfetch / build planへ
  渡し、selected repository providerはofficial `repository/package` dependencyとして
  導入します。`deps --recursive`ではprovided dependencyのうちuser-selected AUR
  providerだけをさらに辿り、unique providerとselected repository providerは終端の
  まま表示します。
- constraint resultはprovider candidateのfilter、sort、番号変更、recommend、default、
  auto-selectを行わず、source fallbackの根拠にもなりません。selected AUR provider metadataを
  refreshした場合はcurrent matching capabilityを再評価し、古いresultを再利用しません。
- source-build routeはroute固有のlifecycleを維持します。standalone official
  repository buildは`PackageBaseSet`、registered official sourceは
  `OnlyIfUpdated` preparation後の`PackageBaseSet`を使います。sync repository
  routeは既存`--needed`付きの`SingularCompatibility`、registered AUR sourceは
  既存provider / split-package guard付きの`SingularCompatibility`のままです。
- official repository source identityはconfigured libalpmのexact snapshotを
  authorityとします。confirmed `NotFound`だけがAUR fallbackを許し、query、config、
  metadata failureでは停止します。standalone / registered buildはauthoritativeな
  PackageBaseを1回buildし、requested `Explicit` childだけをinstallします。sibling / debug
  outputはunselectedかつnot installedとして保持します。
- registered AUR routeは、candidateがすべてofficial repository由来の場合だけprovider
  selectionを行います。AUR providerを含むcandidate setは、このsingular compatibility
  routeでそのproviderのPackageBaseをscheduleできないためambiguousのままsystem / source
  execution前に停止します。
- 未解決dependency、未選択のambiguous provider、cycle、blockingなconflict / replacement
  assessment、証明できないartifact identityは、対応するmutation前に拒否します。
- `--noconfirm`は対話停止を避ける指定であり、「すべてyes」ではありません。source
  selection、plan、identity、conflict、ownershipのguardを突破せず、自動削除や自動置換を
  許可しません。
- Moguet-owned boolean confirmationは、`[Y/n]`をYes default、`[y/N]`をNo default、
  `[y/n]`をdefaultなしとして扱います。fixedかつcase-insensitiveなASCII tokenとして
  `y` / `yes`、`n` / `no`、`q` / `quit` / `cancel`を受理します。`[y/n]`でのEnterは
  approvalではなくwarning後の再promptです。`--noconfirm`は宣言済みdefaultだけを使い、
  non-TTY inputはsafe Noだけを利用できます。どちらもapproval-requiredなdefaultなし
  promptをYesへ変えません。question固有のDeclined、current operationのCancelled、actual
  input / command / internal failureは互いに区別します。cancellationは後続処理を停止しますが、
  完了済みphaseをrollbackしません。詳細は[interactive confirmation contract](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/interactive-confirmation.md)を
  参照してください。
- 複数phaseのupgradeは単一atomic transactionではありません。failure時は後続処理を
  止めますが、完了済みpackage transactionをrollbackしません。install成功後にcleanup
  だけ失敗した場合、packageはinstall済みの可能性があるため、結果を確認せず再試行
  しないでください。`upgrade-all`のprovider selectionはfiltered AUR phaseのclone、build、
  pacman、sudoより前に行いますが、それ以前のphaseは完了済みの場合があります。
- exact target-less `moguet -Syu` / `moguet -Su`もsequentialです。通常はofficial repository system updateを
  完了してから、freshなinstalled foreign / AUR inventoryを取得し、normal AUR updateを
  実行します。repository mutation前にread-only preflightでpossibleなrepo/AUR exact-version
  lockを診断し、`--dry-run -Syu`でも同じ種類の根拠を表示します。refreshしていない現在の
  local / sync databaseを使うため、update中にcandidateが変わる可能性があります。
  Partial / Failedは別途明示し、transaction可否やexecution authorityへ昇格しません。
  repository failure時はAUR phaseを開始せず、freshなread-only観測による補足診断だけを
  行います。repository完了後のblocker、
  execution failure、cleanup failureはnon-zeroのpartial outcomeとして報告し、完了済み
  repository transactionをrollbackしません。

  完全かつ一意なpreflight evidenceが揃う場合、旧foreign consumerの一時削除 →
  repository **system upgrade** → AUR replacementのrebuild/install → exact relationの確認、
  というread-only coordinated transition candidateも表示します。単一consumerの削除後も
  installed runtime dependency（Providesを含む）が充足され、既知のinstall reasonを
  保持できることが必要です。これはexpected-state snapshotであり、execution authorityや
  system upgrade後の全状態の証明ではありません。実行にはexplicit confirmationと
  freshなmutation-time revalidationが必要です。遷移はnon-atomicで、後続failureにより
  consumerが未installのまま残り得ます。automatic rollbackはありません。
  actual Auto経路の`ReadOnlyReady`だけが、このcoordinated executionを提示します。
  確認前と削除直前の両方で、再導入候補が導入済みの版より新しいと確認できる場合だけ処理を続けます。
  defaultなしの`[y/n]`で明示的な`yes`が必要で、`--noconfirm`や非対話入力は承認になりません。
  確認後に全根拠をfreshに再取得し、version、requirement、reason、削除安全性を含む
  確認済みsnapshotと一致しなければ、mutation前に停止して再実行を求めます。
  通常のdependency checkを有効にした単一consumerの削除後、full repository system upgradeを
  実行します。実際のrepository versionを確認し、freshで一致するAUR authorityを取得して、
  対象replacementだけを既存の安全なbuild/install経路で処理します。artifact versionを固定し、
  旧Explicit / Dependency reasonを保持し、最後に両packageのinstalled versionとexact runtime
  requirementをfreshに検証します。failure時はretryやrollbackをせず、完了phaseと観測できた
  consumer状態を報告します。dry-runは確認もmutationも行いません。RepoOnly、target付きsync、
  `upgrade-all`、non-ready planは既存経路を維持します。

詳細なcompatibility / routing契約は
[docs/compatibility.md](https://github.com/seekerkrt/moguet/blob/develop/docs/compatibility.md)、
採用済み設計判断は
[docs/decisions.md](https://github.com/seekerkrt/moguet/blob/develop/docs/decisions.md)を
参照してください。

<!-- parity:installation -->
## インストール

### Build requirements

- `base-devel`を事前導入したArch build環境。現在の構成packageがC++ toolchain、
  `pkgconf`、GNU gettext development toolを提供します
- `cmake` 3.18以降。optionalなtracked developer presetには3.19以降が必要です
- `pacman`、`pacman-conf`、libalpm development metadata
- `git`
- `curl`
- `nlohmann-json`
- `tomlplusplus`

development treeは次のようにbuildして確認できます。

```bash
git clone https://github.com/seekerkrt/moguet.git
cd moguet
make
./moguet --help
```

C++ build / install targetのauthorityはCMake、C++ test registration / executionの
authorityはCTestです。root `Makefile`は従来のdeveloper shortcutとrepository固有validationを
維持します。通常の`make`は`BUILD_TESTING=OFF`の`build/cmake-production`、`make test`は
`BUILD_TESTING=ON`の`build/cmake-testing`を使い、CTestの後にrepository validation layerを
実行します。既存のfocused入口も`make test-<area>`として利用できます。

再現可能なdebug / editor設定にはtracked developer presetのpost-success frontendを使います。

```bash
make cmake-dev-configure
cmake --build build/cmake-testing
ctest --test-dir build/cmake-testing --output-on-failure
```

このpresetは`BUILD_TESTING=ON`、Debug build、`CMAKE_EXPORT_COMPILE_COMMANDS=ON`を有効にし、
生成したdatabaseをrepository rootの`compile_commands.json` symlinkからclangd等のeditor / analysis
toolへ公開します。`make cmake-dev-configure`は`cmake --preset dev-debug`を実行し、configureと
generateを含むprocess全体が成功した後だけlinkをpublishします。configure / generate failureでは
以前のvalidなpublicationを維持し、first failureでは何もpublishしません。rawな
`cmake --preset dev-debug`はconfigure-onlyのCMake入口として残り、root linkをpublishしません。
`make clean`はwrapper所有build treeとroot linkを削除します。CMake Presetsの利用にはCMake
3.19以降が必要です。optionalなpreset CLIを使わないdirect configureでは、projectが宣言する
CMake 3.18 minimumを維持します。

live filesystemへ書き込まないpackaging用dry runは、payloadを一時directoryへstageします。

```bash
stage_dir=$(mktemp -d)
make PREFIX=/usr DESTDIR="$stage_dir" install
find "$stage_dir" -type f -print
```

`make install` / `make uninstall`はcanonical CMake install graphとexactな
`install_manifest.txt`へのfrontendです。上記destination overrideは別のMake install recipeではなく、
同じCMake graphへmappingされます。

canonical uninstallはmanifest内のregular fileだけを削除し、directoryと無関係なfileを保持します。
unsafe owner、group / otherが書込み可能なinstall directory / payload、leaf symlink、任意のancestor symlinkを拒否し、
検証済みのfilesystem alias `/usr/local/share/man -> ../man`には対応します。
completionとlocaleのdefaultは`PREFIX=/usr/local`でもabsoluteな`/usr/share` destinationです。
manual manifestはpacman ownershipや、後のpackage reinstallで復元されたfileを識別する証拠ではありません。
package版の削除はpacmanで行い、stable packageを復元した後に古いmanual manifestでcanonical uninstallを
実行しないでください。coexistence検証には`DESTDIR`、またはcompletion / localeも独立させたdestinationを使います。
詳細は[install ownership contract](https://github.com/seekerkrt/moguet/blob/develop/docs/development.md#install--package-consumer)を参照してください。

current development packageはprivate implementation helper
`/usr/libexec/moguet/moguet-alpm-receipt-helper`と
`/usr/libexec/moguet/moguet-source-artifact-install-helper`もinstallします。両者はowner / protocol /
stateを分離したpackage-owned root transaction authorityで、public commandではありません。`PATH`外で
man pageを持たず、executable、state root、destination pathを引数に取らず、source / build treeのhelperで
置き換えてはなりません。source-artifact helperはwrite-sealedなvalidated artifact bytesだけをprivateな
root-owned transaction stateへstageしてからfixed `pacman -U`へ渡します。

remote AUR packageには、`moguet build <package> --rmdeps`でdependency install前のcleanup baselineを
開始できます。build全体とartifact installの成功後に限り、今回新規に導入されたbuild/check dependencyの
判定済み候補を表示し、`Remove build dependencies? [y/N]`（default No）で確認します。
explicit Yes後にもidentity、install reason、policy、HoldPkg、runtime dependencyをfreshに再確認し、
残るexact candidateだけを1回の`pacman -R --noconfirm --` transactionへ渡します。
このinternal optionは承認後のpacman重複prompt抑止であり、user `--noconfirm`はcleanup approvalではありません。
non-TTYも削除を承認しません。No / cancel / EOFは完了済みinstallをそのまま保持します。
`pacman -Qdt`やbroad autoremoveではありません。

cleanup resultはbuild/install resultと独立しています。候補なし、decline、cancel、再検証で全候補skipは成功扱いです。
blocked/unavailableやremoval failureはcommand status 1になりますが、install成功を保持して別に報告します。
削除失敗時はattempted setと既知のexit statusを表示し、実際の削除成否を推測したりretryしたりしません。
`--rmdeps`未指定の通常buildではcleanup flowもcleanup messageも起動しません。dry-runもcleanupしません。
local/repository source build、`-S --aur`、upgrade系は既存のreject boundaryを維持し、
pacman-only compatible routeでは`--rmdeps`を消費してno-opにします。
詳細は[cleanup contract](docs/contracts/source-build-rmdeps.md)を参照してください。

v2.0.0のpackage名と唯一のexecutableは`moguet`で、`/usr/bin/jpacker`をinstall
しません。payloadはjpacker v1.16.0 packageと重複しないため、metadataには
`jpacker`への`provides`、`conflicts`、`replaces`を意図的に設定しません。manual
migrationとrollbackを検証する間、両packageはcoexistできます。source-preference
storeは共有せず、Moguetはuser所有のXDG config authorityだけを使い、legacy
`/etc/jpacker/package.build/` storeを参照・変更しません。Moguet packageはuser XDG dataも
legacy directoryも作成・所有しません。

package runtime dependencyは`curl`、`git`、`libalpm.so`、`libarchive`、`nano`、
`pacman`、`sudo`です。package metadataへ記録するexactな`makedepends` setは
`cmake`、`nlohmann-json`、`tomlplusplus`です。Arch package buildは`base-devel`の事前導入を
前提とし、現在の構成packageがGNU gettextと`pkgconf`を提供するため、`base-devel`、
`gettext`、`pkgconf`は`makedepends`へ含めません。`git`はruntime dependencyのまま
とし、重複して列挙しません。gettextはcatalog build toolを提供し、runtime binaryは
独立したlibintl dependencyを持ちません。

Moguet v2.0.0にはAUR publicationを含めません。AUR URLを作り上げたり、development
payloadをlive systemへinstallしたりしないでください。installed systemを変更する前に
[v1からv2へのMigration Guide](docs/migration/v1-to-v2.ja.md)を確認してください。

### `PKGBUILD`によるpackage installation

repository rootの`PKGBUILD`は、checkout済みのworking treeではなく公開済みreleaseを
package化します。`pkgver()`はrepository自身の`VERSION` fileからversionを読み取り、
対応する公開済みGit tag（`v<version>`）をbuild sourceとして取得するため、未release
のworking tree commitをpackage化することはありません。

```bash
git clone https://github.com/seekerkrt/moguet.git
cd moguet
makepkg -si
```

`makepkg -si`は、そのtag付きreleaseをbuildし、同じ操作で`pacman -U`によってlive
systemへinstallします。これは、development treeをその場でbuild・確認するだけで
何もinstallしない、上記の`make`や`./moguet --help`とは異なります。`PKGBUILD`はcanonicalな
production CMake build / install consumerとして`BUILD_TESTING=OFF`を指定し、115個のdeveloper
C++ test-ledger executable、1個の`EXCLUDE_FROM_ALL` installed transport fixture harness、146件のCTest
registrationはhost / CI / release validation側で扱います。
この`PKGBUILD`は
repository同梱のpackaging経路であり、AUR submissionではありません。Moguetはまだ
AUR pageを公開していません。

<!-- parity:usage -->
## 基本的な使い方

現在のcommand / option surfaceは`moguet --help`をruntime authorityとします。command
tokenとoption tokenはlocaleによって変わりません。

Moguet-owned / interceptedのclosed grammarは次のとおりです。

<!-- CLI CANONICAL GRAMMAR BEGIN -->
```text
build [--use-preference] [--save-preference] <pkg> [V=K...]
build --local [--use-patches] <directory> [V=K...]
upgrade
upgrade-aur
upgrade-all
clean
deps [--recursive] <pkg>...
plan <pkg>...
fetch <pkg>...
add-src <item>...
edit-src <pkg>...
list-src
del-src <pkg>...
revert <pkg>...
add-patch <directory> <patch-directory> <patch-file>...
update-patch <directory> <patch-directory> <patch-file>...
del-patch <directory> <package-base>
list-patch
-G <pkg> [--output-dir=DIR]
-Gp <pkg>
-S --select [--needed] <query>
-Syu [--needed]
-Syu --repo [--needed]
-Su [--needed]
-Su --repo [--needed]
```
<!-- CLI CANONICAL GRAMMAR END -->

exact target-less `-Syu` / `-Su` formはMoguetがinterceptするsemantic routeです。
repository-only formはcompatibleなdelegated pacman tailを引き続き受理します。
その他のpacman operation formは、Moguetのallowlistではなくdelegated open grammarのまま
です。closed grammarはremote / local `build`の2つ目のbare operandを拒否し、`upgrade`、
`upgrade-aur`、`upgrade-all`、`clean`、`list-src`、`list-patch`のtarget operandを拒否します。`...`を
示したinspection / source-maintenance formはmulti-target behaviorを維持します。

```bash
# packageのinstall、search、info表示
moguet -S <pkg>
moguet -S --select [--needed] <query>
moguet -Ss <query>
moguet -Si <pkg>

# 通常のAUR helper update: official repositoryの後にnormal installed AUR
moguet -Syu

# repository-only system upgrade
moguet -Syu --repo

# configured source package、installed AUR package、または両方を更新
moguet upgrade
moguet upgrade-aur
moguet upgrade-all

# remote package 1件、またはlocal PKGBUILD root 1件をbuild・install
moguet build <pkg> [V=K...]
moguet build <pkg> --use-preference
moguet build --local [--use-patches] <directory> [V=K...]

# buildせずAUR dependencyとbuild orderを調査
moguet deps --recursive <pkg>...
moguet plan <pkg>...

# build / installせずbuild repositoryを取得
moguet fetch <pkg>...

# source-build preferenceを1件以上maintenance
moguet add-src <item>...
moguet edit-src <pkg>...
moguet list-src
moguet del-src <pkg>...
moguet revert <pkg>...

# PackageBase checkoutをexport、またはPKGBUILDだけを表示
moguet -G wezterm-git
moguet -G wezterm-git --output-dir=./exports
moguet -G wezterm-git --output-dir="$HOME/src/aur"
moguet -G wezterm-git --output-dir=/home/user/src/aur
moguet -Gp <pkg>

# persistent stateを変更せず、対応する全mutating routeを観測
moguet --dry-run -S <pkg>
moguet --dry-run -Syu
moguet --dry-run -Syu --repo
moguet --dry-run fetch <pkg>...
moguet --dry-run build <pkg>
moguet --dry-run build --local <directory>
moguet --dry-run upgrade
moguet --dry-run upgrade-aur
moguet --dry-run upgrade-all
```

`-G`は`--output-dir`未指定時、command開始時current directoryへexportします。
`--output-dir=DIR`はそのinvocationだけの既存parent directoryを指定し、relative valueは
command開始時current directoryを基準に解決します。validated PackageBaseが常にdirect-childの
destination nameです。Moguetはparentを作成せず、指定pathのsymlink componentをfollowせず、
existing destinationを上書きせず、独自のtilde expansionも行いません。
`--output-dir=~/src/aur`ではなく、`--output-dir="$HOME/src/aur"`またはabsolute pathを
使用してください。このoptionは`-Gp`や他operationではunsupportedで、attached formだけを
受理します。

`--dry-run`は、Moguet-owned `-S` install / system-update route、`fetch`、remote / local
`build`、`upgrade`、`upgrade-aur`、`upgrade-all`のglobal observation modifierです。
`deps`、`plan`、`-Ss`、`-Si`、`clean`、generic pacman pass-through routeではpacmanへ
転送せず明示的に拒否します。rendererは`Ready` / `NoOp`を終了code 0、`Blocked`を
non-zeroで報告します。

dry-runはproduction preflightと同じread-only filesystem / network discoveryと、exact
allowlist済みのpacman discovery queryを実行し得ますが、state logやpersistent stateを書かず、
cache、workspace、worktreeを作成せず、Git clone / fetch / checkout mutation、
`makepkg --printsrcinfo`その他のlocal metadata評価、build output、sudo、pacman transactionの
開始・mutation、pacman transaction lock、package install、cleanup mutationへ進みません。そのためlocal
buildでmetadata評価が必要な場合はreadyを推測せず`Blocked`になります。観測結果をapproval
token、execution capability、cached provider choiceとして再利用せず、後のactual invocationは
current stateを再validationします。v2.2.0のsurfaceはhuman-readableだけで、JSONその他の
machine-readable plan schemaは追加しません。

exact target-less `moguet --dry-run -Syu` / `moguet --dry-run -Su`では、repository system-update intentと後続の
normal-AUR transaction intentを分けて表示します。AUR assessmentはrepository transactionを
仮に実行した後のstateではなく、現在インストールされている状態に基づきます。actual
`moguet -Syu`はこのobservationやprepared capabilityを再利用せず、repository upgrade成功後に
freshなinstalled-foreign inventory、AUR metadata、plan、provider decision、preflightを
取り直します。`moguet --dry-run -Syu --repo`はrepository intentだけを表示し、AURや
source-build preferenceへqueryしません。

`plan`と`deps`は通常、対象と要確認の結果を簡潔に示します。`deps`は非emptyな依存一覧を残し、
空categoryとpackage名に等しいPackageBaseを省略します。正常な制約は件数へ集約し、
未充足・不明・不正な結果は個別に残します。`moguet --details plan <pkg>` /
`moguet --details deps <pkg>`でstate/readiness、由来情報、relation診断、全制約の理由と
既存の空category一覧を確認できます。両modeは同じtyped結果を使い、provider選択、readiness、
終了statusを変えません。[plan/deps表示policy](https://github.com/seekerkrt/moguet/blob/develop/docs/compatibility.md#compat-plan-deps-presentation)を参照してください。

human-readable diagnosticはtyped stateのprojectionであり、classificationを決める
authorityではありません。英日ともnormal summary、attention-required detail、route-owned
necessary detailの順を保ちます。operation outcomeとpackage state observationを分け、plan
construction、completeness、execution readinessを独立して表示します。successfulだが
unverifiedな観測はrequired check付きのsuccessとして維持し、`Unknown`を`NoOp`へ書き換えず、
severity、blocking、exit-status effectも別dimensionとして扱います。

`-Qua` は既定のデータベースで導入済みの外部パッケージを調べ、AUR に更新を照会します。
登録済みのソースビルド設定は適用しません。通常表示では、注意が必要な場合を除き、
更新のない対象を省略します。最新の件数や個別のスキップ理由は表示しません。
`--details` は結果表示時に各対象の通し番号と名前を加えます。`--devel` で Git のリビジョンが
変わっていれば専用の更新行を表示し、同じなら更新行は出しません。判定に必要な情報が
足りない場合は確認を求める警告が出ることがあります。

AUR に存在しない、版を比較できない、要確認、追跡非対応といった警告だけなら終了値は 0 です。
一括照会や Git の観測に失敗すると、他の更新候補を表示しても終了値は 1 になります。
不正な RPC 応答では個別の結果を表示する前に停止することがあります。

`-Qua`、exact target-less `-Syu` / `-Su`（`--repo`を含む）、`upgrade-aur`、
`upgrade-all`、`--dry-run -S <pkg>`でも`--details`を指定できます。更新処理や dry-run では、通常表示は
最新のAUR targetを集約し、更新候補、AUR以外のforeign package、要確認、ブロッカー、
部分完了を残します。詳細表示では個別のskip理由と、dry-runの経路、phase、依存authority、
build、artifact、transactionの情報を確認できます。表示密度はrouting、readiness、実行、
確認、終了statusを変えません。既存のremote buildと`-S --select`の詳細指定もdry-run表示へ適用します。
その他のdry-run経路は既存の表示を維持します。

**upgrade commandの選択:** 通常のAUR helper updateにはexact target-less
`moguet -Syu`を使います。official repository system upgradeを完了した後、installed
foreign / AUR stateを再評価し、normal AUR updateを実行します。このrouteはsaved
source-build preferenceを列挙・readせず、PackageBase fallback preferenceも参照せず、
preference dataをAUR work environmentへ適用しません。valid、invalid、unreadable、その他
failureとなるsaved preferenceのいずれも、このrouteへ影響しません。

明示的な`upgrade*` commandはMoguetのsource-aware workflowであり、saved preferenceを
Strictに扱います。`upgrade`はrepository system updateとconfigured source-build
preference、`upgrade-aur`はinstalled AUR packageだけを更新しつつ、対応するsaved
source-build preferenceを確認・適用します。`upgrade-aur`はrepository system updateを
実行しません。`upgrade-all`はrepository update、configured-source lifecycle、remaining
AUR updateを実行します。これらは通常の`-Syu`の別名ではありません。

combined routeへ入るのはexact target-less `-Syu` / `-Su` tokenだけです。
`-Su`はrefreshを追加せず現在のsync DBを使い、repository-first、fresh AUR、dry-run、
source selection、safetyの契約を`-Syu`と共有します。`-Sy`、`-Syy`、
modifierのalternate / separated spelling、target-bearing `-Syu <pkg>` / `-Su <pkg>`、unknown modifier
formは既存routingを維持し、installed-AUR sweepを開始しません。Auto combined `-Syu`で
initially対応するpacman semantic optionは`--needed`だけで、repository transactionだけへ
適用します。他のpacman semantic optionやunsupported argument formはrepository mutation前に
失敗し、元のoperationに応じて`moguet -Syu --repo`または`moguet -Su --repo`を案内します。repository-only formはsemantic selectorを
pacmanへ渡さず、compatibleなpacman pass-through surfaceを維持し、AUR inventory、AUR RPC、
preference、cache、Git、makepkgへ到達しません。`moguet -Syu --aur` / `moguet -Su --aur`はunsupportedです。
AUR-only source-aware updateには`moguet upgrade-aur`を使います。`--noconfirm`はprovider、
conflict / replacement、required `RequiresCheck`等のsafety guardを突破せず、未検証の
devel updateを承認しません。

v2.12.0ではVCS/develのGit revision trackingは**既定でOFF**です。通常のAUR更新は、
VCS packageも含めてinstalled full package versionとAUR RPC Versionを比較します。
OFFでもVCS packageを通常のVersion更新対象から除外しません。Git revision assessmentも
必要な場合は`--devel`を指定し、継続して使う場合はuser configの`[updates]`に
`devel = true`を設定します。configによるONを当回だけ解除する指定は`--no-devel`です。
優先順位はexplicit CLI > user config > built-in OFFです。

```sh
moguet -Syu
moguet -Syu --devel
moguet -Syu --no-devel
moguet -Su --devel
moguet -Qua --devel
moguet upgrade-aur --devel
moguet upgrade-all --devel
```

両optionは値を取りません。同じoptionの反復は許可し、`--devel`と`--no-devel`の併用は
last-one-winsにせずusage error（exit 1）とします。対象はexact target-less Auto
`-Syu` / `-Su`、exact target-less `-Qua`、`upgrade`、`upgrade-aur`、`upgrade-all`です。
5つのupdate routeでは`--dry-run`との併用も対応しますが、`-Qua --dry-run`は非対応です。
対応する`-Qua`はpacman tailや`--` markerを伴わないformで、既存のMoguet `--details`と
`--noconfirm`は引き続き利用できます。
既定のDBを照会します。対象、DBや設定の変更、追加の修飾子、終端記号は
DB照会やRPCの前に終了1で拒否します。単独の`-Qau`は追跡設定にかかわらず
版だけを比較します。`-Qu -a` などの分離形は引き続きpacmanに委譲します。
明示optionはOFF指定も含め、`--repo` / `--aur`、target-bearing form、`-Qau`、pacmanへの委譲形、`build`、inspection、source maintenance routeでmutation前に拒否します。
help/versionでも実際のoption指定はconfig読込み・XDG/logging初期化前に拒否します。
pacman optionの値や`--`後のoperandとして消費される同名tokenは、Moguetのpolicy指定へ
変えません。config trueだけでは対象外routeへtrackingを追加しません。

VersionOnly表示はGit remote revisionの**未観測**を意味し、Git変更なしやGit UpToDateの
証拠にはなりません。suffixはhintであり、Git sourceやrevision一致のproofではありません。
`--devel`はassessmentを要求するだけで、source review、bootstrap、build、installを承認せず、
`--noconfirm`も初回tracking bootstrapを承認しません。OFFでも通常Version更新のsource
review、build proof、install safety、対応するprovenance publicationは維持します。

過去のMoguet v2.5.0では、exact AUR packageとして解決できるinstalled packageについて、
`-git`、`-svn`、`-hg`、`-bzr`、`-cvs`、`-darcs`というconventionalなsuffix
根拠をdevel candidateとして扱いました。normal AUR versionが新しくなく、suffix根拠しか
ない場合、`moguet -Qua`はsilentに最新扱いせず、package、PackageBase / child根拠、
reason付きの`RequiresCheck`を表示しました。normal AUR versionが新しい場合は既存の
update candidate authorityを優先しました。

追跡を有効にした場合、`-Qua` の要確認表示と登録済みソースの再構築確認には、PackageBase、対象の子パッケージ、確認が必要な理由が表示されます。

tracking ON時の`RequiresCheck`は`UpToDate`でもautomatic rebuild decisionでもありません。通常のexact
target-less `-Syu` / `-Su`では、independentなtargetだけをnon-blocking warning付きでskipし、
unrelatedなnormal AUR updateを継続してaggregate successを許します。update statusは
未検証のままです。別のupdate candidateがdependency、provider、required-child relationとして
そのtargetを必要とする場合は、affected rootをblockしてoperationをnon-zeroにします。
`upgrade-aur`、そのdry-run、`upgrade-all`のfresh AUR phaseは、strictなwhole-operation
blocker semanticsを維持します。non-TTYや`--noconfirm`でもpromptを追加せずrebuildを承認しません。

初回provenance観測が真のMissingであるindependent targetには、tracking ONのinteractiveなexact target-less
`-Syu` / `-Su`からdefault-Noの明示tracking bootstrapを提示できます。先にexact AUR recipeをread-onlyで
観測し、cache/stateを変更せず試行適格性を確認します。trialはdeclared PackageBase child setとone floating
HTTPS Git source、boundedなrecipe直下のrenameなしlocal patch/config inputを扱います。
multiple declared architectureは対応しますが、architecture-qualified sourceは非対応です。
tracked regular-file identityとexact bytesはfull reviewとisolated build stageで証明します。
unsupportedまたは判定不能なら従来のwarning/skipを維持します。
このtrialはbuildやprovenanceのproofではありません。

bootstrap確認は対象由来のcache/provider/dependency mutationより前に行います。Yes後は観測したexact recipeを
fresh private workspaceへ取得し、old recipe cacheをauthorityとして読まず変更もせず、取得失敗時もfallbackしません。
既存reviewの有無によらず別途full source reviewと明示承認、対応build、exact install、fresh installed binding、
provenance publication成功を要求します。exact upstream snapshot（remote、selector、root/tree、file identity、
submodule pin）をbuild inputにする承認も別途必要です。これはsource-codeの安全性保証や全upstream blobの
全文reviewではなく、binary/large assetの存在だけでは拒否しません。recipe-local inputはfull content reviewを維持します。
通常表示はclosure size、root tag数、submodule数を示し、`--details`はcomplete root tag mapping、file identity、
exact submodule pinを示します。`--noedit`は利用できますが、`--nodiff`、`review.diff=skip`、`--noconfirm`、non-TTY入力は
bootstrapを承認しません。Noは対象をskipし、cancelまたは後段のfailureは後続処理を停止します。
rollbackやinvalid/corrupt/future/mismatched/unsafe stateのrepairは行いません。`upgrade-aur`、`upgrade-all`、
query/dry-run、explicit target routingは変更しません。

過去のv2.5.0ではupstream VCS revisionのquery / 比較やdevel build provenanceのpublicationを
行いませんでした。現在のMoguetには
[Issue #475](https://github.com/seekerkrt/moguet/issues/475)のtrusted HTTPS Git remote revision
observer foundationが入り、default HEAD / exact branchとcompleteなSHA-1 / SHA-256 resultだけへ
限定されています。[Issue #476](https://github.com/seekerkrt/moguet/issues/476) Slice 7-Bのinternal coordinatorは、
provenance tipとfresh installed / reviewed stateを照合した後だけremoteを観測し、local stateを再確認してから
`UpdateAvailable` / `UpToDate`を返します。tracking ON時にSlice 7-Dはnormal AUR update、registered AUR update、
`-Qua`、対応するdry-runをこのproducerへ接続します。normal AUR versionが新しい場合はGit queryなしで
既存のversion authorityを優先し、same/olderの場合だけvalidated Git assessmentで補完します。
Git revision差分はpackage version変更と区別して表示します。

initial authoritative executionは実際のreviewed pinと対応HTTPS Git subsetを要求します。ordinary更新ではsplit
PackageBaseを一度だけbuildし、選択したchildだけをinstallしてchild別のv1 provenanceを保持します。
未選択siblingを自動installしません。S4/S5/S6を一度だけconsumeし、開始後にlegacyへfallbackしません。
install成功とprovenance publication失敗は
別のpartial outcomeとして保持し、non-zeroにします。registered RequiresCheckはdefault-Noの明示rebuild確認へ進みますが、
それがsource reviewを代替することはありません。`--noconfirm`からreview authorityを作りません。
詳細は[normal devel route contract](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/devel-normal-routes.md)を参照してください。
exact target-less Auto `-Syu` / `-Su`の自動Version更新では、選択childが1件で対応するfloating HTTPS Git sourceが
1件のsplit PackageBaseにも、このreviewed build経路を使います。source準備後のdynamic `pkgver()`と生成した全childを
検証し、選択childだけをinstallします。exact recipe acceptanceと別途source snapshotの明示承認が必要で、
`--devel` / `--noconfirm`は承認になりません。upgrade-family、registered / explicit build、multiple Git、
複数selected child、非対応build/install intentの拡張は含みません。その他のLegacy dynamic recipeには既存制約が残ります。
provenanceは別XDG state namespaceのschema v1を維持します。unknown/future schema、corrupt/unsafe historyは
fail closedとし、updaterはrecord修復、external history adoption、missing baselineの自動生成を行いません。
baselineには明示的にreviewした対応build、実install、publication成功が必要です。同version reinstallでも
installed artifact bindingが変わればhistorical provenanceは無効です。詳細は
[devel tracking / migration contract](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/devel-tracking.md)を参照してください。

**Version basis**で選ばれた自動AUR更新はinstall前にactual artifactも確認します。selected childごとの
actual full versionがfresh installed versionより新しく、かつ観測済みAUR RPC Version以上であることを
要求します。Arch/libalpm準拠の比較にはepochとpkgrelを含め、RPCとの完全一致は要求しないため、
より新しいdynamic versionも許容します。同version/古いartifact、RPC Version未達、installed childの
変化/消失、installed観測失敗、version evidence不正、比較authority不足、child/PackageBase/source identity不整合は
`AutomaticAurVersionGuardFailure`として対象install transaction前に停止しnon-zeroを返します。
先行完了は保持し、対象installを成功扱いしません。自動rebuild/retry/rollbackは行いません。
GitRevision更新、初回tracking bootstrap、explicit build、registered独自baseline rebuild、dependency、
未選択split siblingへ同じguardを無差別適用しません。確認とpacman transactionの完全なatomicityは
保証しません。tracking OFFでもregistered AUR `OnlyIfUpdated`の`.SRCINFO`とsystem前後baselineの
既存判定を維持します。

`--aur`は対応する`-S`、`-Ss`、`-Si`をAURへ限定します。`--repo`はこれらのformを
official binary repositoryへ限定し、exact target-less `-Syu` / `-Su`ではrepository-only selectorに
なります。`--aur`はどちらのformでも受理しません。両selectorの併用はexternal commandやAUR query
より前に失敗します。pacman-only routeではcompatibleなpacman optionを保持し、source-build
routeで意味を維持できないoptionは黙って無視せず拒否します。

`-S --select [--needed] <query>`はinteractiveなsource-aware discovery形式です。source selectorを
指定しなければofficial repositoryとAURの両方を検索し、`--aur`または`--repo`でcandidate
sourceを限定します。両selected routeで同じ意味を持つoptionは`--needed`だけです。
non-TTYと`--noconfirm`ではqueryやpackage選択を行わず失敗します。

source-build preferenceはmulti-targetの`add-src`、`edit-src`、`del-src`、`revert`と、
target-lessの`list-src`で管理します。`build <pkg> [V=K...]`はremote packageを
解決し、今回指定したassignmentだけを使います。`build <pkg> --use-preference`は
そのpackageの保存済みpreferenceを読みます。未登録、またはempty値を含む任意の
`V=K`併用時はbuild前に失敗します。保存済みempty値は既存どおり省き、
今回指定したempty値はforwardします。

### Reviewed AUR source workflow

AUR Git source buildでは、最後に受諾したexact upstream commitをPackageBaseごとの
persistent XDG stateとして保持します。fetch / clone後は1つのexact target commitをpinします。
このworkflowより前から存在するcacheを含め、reviewed stateがなければ、最初に対象となる
PackageBaseのtracked file全体をfull reviewします。後続targetはprevious reviewed revisionから
reviewし、通常のbuildでは同じtargetなら新しいpromptもstate writeも不要です。ただし、上記の明示devel tracking
bootstrapでは、同じtargetでもfull reviewを要求します。old commit objectが利用できない
場合、cache checkoutへfallbackせずfull rebaseline reviewを提示します。invalid、corrupted、
source-mismatched stateにはexplicitなfull rebind reviewが必要で、future / unsafe stateは
fail-closedで停止します。

review inventoryはextension allowlistではなく、全tracked fileのadd、modify、delete、rename、
type changeを扱います。root `PKGBUILD`とtop-level `*.install`にはreview-sensitive guidanceを
付けますが、patch、service unit、helper script、local source / config、binary change、その他の
tracked contentも表示します。`.SRCINFO`はlower-priorityなgenerated metadataとして残し、
source reviewの代用にはしません。

既定では、completeなreview後にinteractive `y` / `yes`を明示入力した場合だけ保存revisionを進めます。
`--auto-accept-upstream`を使うと、有効なbaselineから別のexact commitへの通常のforward updateに限り、
canonical AUR recipeを入力なしで受諾できます。全reviewを表示してflushし、対象revisionと受諾元の
通知もflushした後で、`policy_cli`または`policy_config`を受諾元として記録します。初回/full、
history divergence、rebaseline/rebind、authoritative develの全経路は手動です。手動必須の経路で同一targetの
policy由来recordに出会った場合は、full reviewを再表示します。provider/root選択、editor、build mode、
patchとmetadata、upstream application source、submodule closure、install、removalは各々の確認に従います。

通常の AUR レシピの手動確認で n を選ぶと、受諾履歴は更新されません。
自動受諾が有効な初回でも、ビルドと導入に進む場合があります。
処理を止めるには q、quit、cancel のいずれかを入力してください。対話中の EOF も取消です。
公式パッケージの更新など、すでに完了した処理は取り消されません。

Git 追跡の初期登録を開始するか尋ねられたとき [y/N] に n を選ぶと、その PackageBase の
初期登録を見送ります。独立した更新は続行できます。同じベースに通常更新の対象もある場合、
その更新は未試行となり、終了値は非 0 です。開始後の必須レビュー [y/n] で n を選ぶと、
ビルドせずに後続の処理も停止します。

対象はremote `build`、対応するtarget付き`-S` install（Auto・`--aur`・`--select`）、
登録済みAUR sourceの`upgrade`、`upgrade-aur`、`upgrade-all`、targetなしのexact Auto `-Su` / `-Syu`です。
対応するcleanup経路を含め、AUR rootと既存のsource planが生成したcanonical AUR依存には各々のreviewが必要です。
official root単独ではAUR依存の解決を開始しません。
混在planでは適格なAUR分だけに適用します。単独のremote buildやtarget付きinstallがofficialだけに解決された
場合、明示した正負いずれのflagも最初のpackage transaction前にエラーになります。複合upgradeに対象が
ない場合は正常終了できます。`build --local`（そこから派生するAUR依存を含む）、`--repo`、inspection、
plan、deps、fetch、dry-run、`-Qua`等の情報取得、pacmanへの委譲、help/version、非対応の構文では
正負ともusage errorです。configによる有効化だけならこれらの操作も従来どおり使えます。

対応invocationで有効にした場合、non-TTY stdin、`--noconfirm`、diff表示のskipは、log作成・clone・
複合upgradeの先頭を含むpackage transactionの前にexit 1となります。configのskipは`--diff`で
上書きできます。当回だけpolicyを解除することもできます。policyがOFFなら、`--nodiff`、review decline、
`--noconfirm`、non-TTY inputでは既存のcompatibility build behaviorを維持し得ますが、reviewed
stateは進めません。cancellation、EOF、input failure、unsupported review、unsafe / future stateは、
stateを進めず停止します。

accept済みbuildはexact target commitへcheckoutし、mutableなcheckout HEAD、branch、remote refを
build authorityにしません。publicationはcompare-and-swap guardを使い、並行processのreviewを
上書きしません。後続build / install failureでも、正常にacceptされたrevisionをrollbackしません。
`--edit` / `--noedit`はinvocation-localなPKGBUILD / `.install`編集を制御するもので、upstream
acceptanceではありません。editor changeはreviewed commit上の別overlayです。official repository
と`build --local` routeはこのstateを作りません。詳細は
[reviewed AUR source state contract](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/reviewed-source-state.md)を
参照してください。

### Package単位のbuild customization

既存v2.xの`[V=K...]`とsource-build preferenceを使うと、system-wideな
`/etc/makepkg.conf`を編集せず、1つのpackageだけbuild environmentを調整できます。
complete replacementと、system-wide valueを引き継いでから局所変更する方法は別の
patternです。どちらかを常にdefaultとせず、目的に応じて選びます。

one-offでcomplete overrideする例:

```bash
moguet build example-package \
  CFLAGS="-O3 -pipe" \
  CXXFLAGS="-O3 -pipe"
```

指定した各variableは、このpackage build向けの明示値へ置き換わり、対応する
system-wide valueとはmergeされません。問題の切り分けのためにflagsを意図的に
単純化する場合や、package固有の設定を試す場合に使えます。ここでの`-O3`は説明用で、
performance recommendationではありません。

現在のsystem settingを引き継ぎ、一部分だけ変更する例:

```bash
source /etc/makepkg.conf

moguet build obs-studio \
  CFLAGS="${CFLAGS/-O2/-O3}" \
  CXXFLAGS="${CXXFLAGS/-O2/-O3}"
```

ここで`source`は`/etc/makepkg.conf`をbaselineとしてcurrent shellへ読み込むだけで、
file自体を変更しません。各substitutionはその他の既存flagsを維持し、現在の値に
`-O2`が含まれる場合だけその部分を変更します。含まれなければ値は変わりません。
これは万能なoptimization recipeではなく、`-O3`も説明用の値です。

C / C++ mixed packageでは`CFLAGS`と`CXXFLAGS`の両方が必要になり得ますが、
C-only / C++-only packageでは必要なvariableが異なり得ます。実際にどのenvironment flagsを
利用するかはpackageの`PKGBUILD`とupstream build systemが決めるため、Moguetはこれらの
variableがcompiler invocationへ作用することを保証しません。

plain `build`はone-offのままです。remote build/install成功後に今回のassignmentを保存する場合は
同じinvocationへ`--save-preference`を指定します。保存済みpreferenceがあればbuild前に停止し、
`edit-src <pkg>`を案内します。最低1件のexplicit V=Kが必要で、`--use-preference`、`--dry-run`、
local buildとの併用は拒否します。ordered duplicateとemptyを保存し、再利用時のemptyは従来どおり省きます。
optional `--rmdeps` cleanupだけの失敗はbuild/install成功後の保存を妨げませんが、終了codeは失敗です。
`--noconfirm`は保存を意味せず、PKGBUILD / `.install`のpatch保存同意も別のままです。
`add-src`で直接そのpackageのsource-build preferenceを登録することもできます。
`--save-preference`だけは既存parser/formatでordered environment全体をexactに再利用できる値へ限定します。
variable展開、comment、改行処理で値が変わる場合（literalな`$HOME`、埋込み改行等）はbuild前に拒否します。
plain one-offのvalue contractと既存preference parser/formatは変更しません。
complete overrideを保存する例:

```bash
moguet add-src example-package \
  CFLAGS="-O3 -pipe" \
  CXXFLAGS="-O3 -pipe"
```

代入は、同じコマンドでそれまでに指定した全パッケージに順番に追記されます。
対象を追加しても先行対象への追記は続きます。追加した対象には、それより前の代入は適用されません。

```sh
moguet add-src target-a KEY1=value1 target-b KEY2=value2
```

この例では、target-a に `KEY1=value1` と `KEY2=value2`、target-b に `KEY2=value2` だけを追記します。
設定を分けるにはコマンドを分けてください。`'REF=$KEY1'` のように引用するとシェルによる展開を防げます。
Moguet は読み込み時に、同じファイルでそれまでに定義された最新の値を参照します。
未定義の参照は空文字列になります。空の値は保存され、再利用時のビルド引数からは省かれます。
途中で失敗した場合も、それまでの追記は残ることがあります。

system-wide valueを引き継いで局所変更した結果を保存する例:

```bash
source /etc/makepkg.conf

moguet add-src obs-studio \
  CFLAGS="${CFLAGS/-O2/-O3}" \
  CXXFLAGS="${CXXFLAGS/-O2/-O3}"
```

`build --local [--use-patches] <directory> [V=K...]`は、代わりにuser所有directoryを
exactly oneのlocal PackageBase sourceとして扱います。pathらしいpackage operandからlocal
rootを推測せず、そのrootをAURへqueryしません。

local routeは安全な`.SRCINFO`を変更せずに読みます。metadataがmissing、invalid、または
known-staleの場合、PKGBUILD reviewとdefaultなしの明示同意を終えてから
`makepkg --printsrcinfo`を実行します。non-TTY inputや`--noconfirm`は評価を許可せず停止
します。Moguetはinvocation-owned source snapshotからbuildし、user-owned treeを変更せず、
採用metadataが宣言するvalidかつuniqueな全`pkgname` childをexplicit rootとしてinstall
します。dependency artifactはdependency install reasonを保持し、既にexplicitなinstalled
packageをdependencyへ降格しません。

インストールされたBash・Zsh・Fish completionは、plain `moguet -S`の最初のoperandに
local sync package名のliteral prefix候補を追加します。例は`moguet -S ch<Tab>`です。
defaultの既存sync DBを読み、refreshしません。追加optionや既存operand、search (`-Ss`)、
`--select`、`--aur`、別database/root指定、`--`がある行ではproviderを呼びません。
providerが利用できない場合や失敗した場合も、通常のstatic option補完は継続します。
`--build-mode=`のfiniteなattached valueは、compatible aliasを考慮してpublic CLI
authorityから補完します。より広いruntime-aware completionは今後のscopeです。

delegated `-Q`では、versionを特定したraw query-help snapshotからupstream pacmanのoption tokenも
投影します。Tab時にhelpを実行せず、helpからoption semanticsを推測しません。`--`、pending value、
arity未確認のtailの後では補完を止めます。限定したtoken projectionで、完全なpacman互換性の表明ではありません。

ZshはCLI ownershipごとにoption候補をgroup化し、Fishは説明欄にcategoryを表示します。
Bashは生のoption tokenを保持します。これらのlabelは候補集合や挿入されるcommand引数を変更しません。

### Local recipe patch

Patch customizationは**Experimental**です。CLI・record schema・表示はdogfoodで変更され得ますが、
safetyとfailure semanticsは厳密に維持します。

`moguet list-patch`は保存associationを一覧し、選択・適用はしません。Normalではassociationごとに
PackageBase、source kindとcanonical source location、patch件数、material rootを1行で表示します。
行はPackageBase→source kind（local、AUR）→source locationのbyte順で安定化し、series内は保存済みpatch順を維持します。
`moguet list-patch --details`ではrecord schema version、ordered patch file名と**保存済み期待値**の
SHA-256 digestも表示します。どちらも外部source / material pathのopen・存在確認、patch bytesの
read、material digest再計算を行いません。materialが消失・変更されていても一覧でき、materialの
健全性を保証する表示ではありません。壊れた・非対応・unsafe・identity不一致のregistry recordは
skipせずcommand全体をerrorで停止します。storeがない場合も作成せず登録なしと表示します。
local v1とAUR v2のassociationを混在して一覧できます。AURはcanonical Git URLと解決済みPackageBaseで
識別し、listingからremoteへ接続しません。AUR登録・更新はinternal APIを使い、通常review済みAURの編集は
以下の明示saveからassociationを作成できます。既存patch commandの登録対象はlocal sourceのままです。

root `PKGBUILD`または既存のtop-level `*.install`を編集し、`Proceed with build?`をacceptしたnormal reviewed ordinary AUR経路では、
別の保存同意として`Save this edit as patch customization? [y/N]`を尋ねます。Noや空入力なら
patch生成・公開・登録をせず、今回のaccepted editで継続します。`--noconfirm`とnon-TTYは安全なNoとし、
piped `yes`を保存許可へ昇格しません。Yes後にdefaultなしでpatch directoryを入力します。
cache・source checkout・registry外の既存user-owned directoryを指定してください。絶対パスを受理し、
相対パスはコマンド開始時の作業ディレクトリ基準で解決します。この入力はshellを経由せず、`~`をHOMEへ展開しません。
`~user`の解決や`$HOME`等の環境変数展開も行いません。保存先の自動作成はせず、symlink、unsafe permission、
traversal pathを拒否します。

Yesでは変更したsupported fileごとにstrictなGit patchを1つ生成し、ordered series全体でaccepted recipe stateの
exact reproductionを検証します。既存top-level `*.install`のcontent editを対象とし、add・delete・rename・type・mode変更、
nested fileや他のsource payloadは保存対象外です。
別の明示的な`makepkg --printsrcinfo`同意でowned copy内のsource identityを確認し、今回のmanual-edit
dependency planは変更しません。`PKGBUILD-<SHA-256>.patch`または
`INSTALL-<pathのSHA-256>-<patchのSHA-256>.patch`をfileごとに上書きせず公開し、complete ordered seriesと
**生成時の期待digest**を登録します。既存のPKGBUILD-only associationはそのまま読取・適用できます。
既存associationへのappend・update・replaceはしません。全phase成功後だけsame accepted editでbuildを継続します。
保存失敗はnonzeroで停止し、公開後の登録失敗ではuser materialを残してregistryが未完了または不確実と報告します。
cancel・EOF・input failureはNoと分けて停止します。このExperimental creation flowはcompatibility、official/local、
Auto `-S`、targetless、dry-runを対象としません。authoritative develのSave Yesは非対応停止し、編集した`.SRCINFO`で
黙示降格しません。Save Noは既存manual-edit behaviorを維持します。Save同意は将来のApply同意とは別で、
source payloadやsource-buildの`V=K` preferenceは保存しません。

`upgrade` / `upgrade-aur` / `upgrade-all`はexact source解決後にAUR associationを発見し、
PackageBaseごとに今回の適用を`[y/N]`で尋ねます。No、空入力、non-TTY、`--noconfirm`では
materialをopen・read・hashせずstock経路へ進み、associationを変更しません。registry破損は
未登録とは区別して停止します。Yesではseries全体をstrict取得・digest検証し、freshなcurrent
upstream candidateへorderedで再適用し、supported recipe file全体を確認します。変更後のfresh metadataからcombined dependency planを作ります。
upstream reviewとpatch前後の明示的metadata評価同意は別に維持し、選択seriesへ追加editor編集を
合成しません。Yes後のfailureは停止し、stock / Legacy fallbackやautomatic repairは行いません。

custom recipeのclone・review・metadata評価は最終dependency planより前に行い、`upgrade`では
system phaseより前に行う場合があります。package transactionの順序は維持し、先行transactionを
rollbackしません。required childがfreshなchild集合外の場合やenvironmentが変わった場合はprepared candidateを失効させます。
dry-runはstock planだけを観測し、patch選択・評価を行いません。exact targetless `-Su` / `-Syu`、
Auto `-S`、plain remote build、plain local buildではsaved patchを発見しません。

**authoritative devel executionとsaved patchの組合せは非対応**です。forced GitRevision / bootstrap
intentと、通常version更新でも未改変current recipe・install policyからauthoritativeを選ぶ場合の
双方で、Yesは明示停止します。overlay追加によってLegacyへ黙って降格しません。Noは既存stock
のdevel経路を維持します。customization対応のdevel proof / provenanceは別follow-upです。

`moguet add-patch <directory> <patch-directory> <patch-file>...`で、local sourceの
canonical pathとPackageBaseにorderedなGit unified text patch seriesを関連付けます。
patch fileは指定directory内の重複しないleaf名です。directoryはabsoluteか`..`を含まない
relative pathを使います。初期consumerは既存regular `PKGBUILD`だけをstrip 1で変更します。
material原本は利用者が所有し、Moguetはreference・順序・SHA-256 digestを
`${XDG_CONFIG_HOME:-$HOME/.config}/moguet/patches.d/`へ保存します。

`moguet build --local --use-patches <directory> [V=K...]`で保存seriesを明示選択します。
通常のlocal buildはassociation storeを読みません。登録は自動適用や実行同意を意味しません。
selectionはlocal専用・1回だけで、`--edit`、`--dry-run`、`--use-preference`とは併用できません。
原本とpatch後recipeをread-only表示でき、`--noedit`はこのpreviewだけを省略します。
metadata評価にはdefaultなしの明示同意が必要で、patch適用後にも別の評価確認があります。
non-TTYと`--noconfirm`は評価を許可しません。既存build / installの確認も維持します。

全patchをstrict取得・digest検証した同一owned bytesを、freshなinvocation-owned candidateへ適用します。
postpatchのfresh metadataだけからplan / buildを作り、original sourceは変更しません。
upstream recipe更新後もcurrent candidateで適用可能性を再確認します。missing / changed / unsafe /
corrupt、identity変更、apply / build failureは停止し、stock buildへのfallbackや自動修復はしません。

material編集をreviewした後、
`moguet update-patch <directory> <patch-directory> <patch-file>...`で順序・期待digestを明示更新します。
重複登録と未登録のupdate / forgetは失敗します。
`moguet del-patch <directory> <package-base>`はassociationだけを削除し、material消失時にも使えます。
recipeを評価せず、materialを書換え・削除しません。source patch payloadはこのconsumerの対象外であり、
将来もPKGBUILDのsource / checksum / prepare lifecycleとmakepkgが適用authorityを持ちます。
詳細は[patch customization contract](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/patch-customization.md)を参照してください。

<!-- parity:configuration -->
## 設定

Moguetはuser所有のoptionalなTOML fileを1つ読みます。

```text
$XDG_CONFIG_HOME/moguet/config.toml
fallback: ~/.config/moguet/config.toml
```

repository checkoutではcanonical copyを`sample/config.toml`として参照できます。
standard Arch packageのinstall後は、同じfileを
`/usr/share/doc/moguet/examples/config.toml`で参照できます。編集前に
`$XDG_CONFIG_HOME/moguet/config.toml`へcopyし、`XDG_CONFIG_HOME`が未設定の場合だけ
上記fallbackを使用してください。enum valueの`prompt`、`skip`、`normal`、`rebuild`、
`clean`はTOML stringなのでquoteが必要で、canonical sampleではdouble quoteを使用します。

schema versionは1を維持し、現在のbuilt-in defaultは次のとおりです。

```toml
schema_version = 1

[review]
pkgbuild = "prompt"
diff = "prompt"
# Accept eligible forward AUR recipe updates after complete interactive display.
# Initial reviews still require a manual answer. At an ordinary recipe prompt,
# n declines recording but may allow installation. Use q to cancel.
# Remove this key entirely before using an older binary, even when false.
auto_accept_upstream = false

[build]
mode = "normal"

# Git revision tracking is opt-in. This is a strict TOML boolean, not a string
# or number. CLI --devel / --no-devel overrides this value for one invocation.
# Older Moguet binaries may reject [updates]; check this manually on downgrade.
[updates]
devel = false
```

値は次の順で合成します。

```text
built-in default -> user config -> CLI override
```

canonical CLI overrideは`--edit` / `--noedit`、`--diff` / `--nodiff`、
`--build-mode=normal|rebuild|clean`、`--devel` / `--no-devel`、
`--auto-accept-upstream` / `--no-auto-accept-upstream`です。最後の2つは当回だけ
`[review] auto_accept_upstream = false`を上書きします。値はstrict TOML boolean、既定はfalseです。
負のflagでも不正なconfigはエラーになります。同値反復は可能で、正負の併用（順不同）と値付きflagは
usage errorです。pacman optionが取る値と`--`以降のoperandはそのまま扱います。正規のflagは
Moguetが消費し、pacmanやmakepkgへ渡しません。

旧版へ戻す前にconfigから`auto_accept_upstream`を行ごと外してください。`false`でも旧parserには未知keyです。
旧readerはv2のreviewed-source stateを拒否します。policyを使わなかった場合でも、版不明tipの明示的な
手動復旧でv2が書かれることがあります。元のstateを保全して対応binaryで使用してください。旧版が必須なら、
そのinvocationに限り別の私有`XDG_STATE_HOME`を指定し、必要なbaselineを手動で確立し直します。
`updates.devel`はstrictなTOML boolean（`true` / `false`）で、`"true"`等のstringや
数値は拒否します。`--rebuild`と`--cleanbuild`は対応する
build modeのcompatibility aliasです。conflicting overrideはlast-one-winsにせず、
external mutation前に失敗します。

既存の公式ソースの差分表示は任意です。表示を希望して失敗した場合は
reset、ビルド、導入の前に停止します。完了したfetchや先行のシステム更新は残ります。

`review.diff`と`--diff` / `--nodiff`はAUR reviewed-source prompt policyを選びます。
promptをskipしてもreviewed stateは進みません。`review.pkgbuild`と`--edit` / `--noedit`は
invocation-localなPKGBUILD / `.install` editor behaviorを選び、upstream review acceptanceには
なりません。

config fileがない状態は正常です。fileが存在する場合は`schema_version = 1`が必須で、
invalid TOML、unknown key、type error、invalid enum、未対応future schema versionは
invocationを停止します。Moguetはfileを自動作成・rewrite・migrationせず、
`/etc/moguet`をsystem-wide config layerとして使用しません。

v2.11.0までの通常devel trackingから移行する場合、v2.12.0では既定がVersionOnlyに変わります。
従来相当のtracking policyが必要なら`[updates]`に`devel = true`を追加してください。
invocationだけ有効化するなら`--devel`、config trueを当回だけ解除するなら`--no-devel`を使います。
既存configは自動書換えしません。古いbinaryは新しい`[updates]` sectionをunknown configとして
拒否する可能性があるため、downgrade前にuser configを手動確認してください。このopt-inへの移行は
provenance historyの削除・修復・migrationを行いません。behavior changeとversion classificationは
[versioning policy](https://github.com/seekerkrt/moguet/blob/develop/docs/versioning.md)に記録します。

source-build preferenceは、次のpackage別fileです。

```text
${XDG_CONFIG_HOME:-$HOME/.config}/moguet/source-build.d/<package-name>
```

TOML configではありません。`add-src`、`edit-src`、`list-src`、`del-src`、`revert`と、
source-aware build / 明示的な`upgrade*`側の全readerがこの1つのauthorityを使います。
exact target-less `-Syu`とそのdry-runは、このdirectoryのsnapshot、列挙、readを意図的に
行わず、child名 / PackageBase名のfallback preferenceも適用しません。Strict readerでは
storeまたはentryがない場合だけを保存済みpreferenceなしとして扱い、invalid name、unsafe
entry、permission error、I/O failureはhard errorです。read / list operationはdirectoryを
作成しません。storageを最初に必要とする`add-src`、`edit-src`、または成功後の明示的な
remote `build --save-preference` publicationがmanaged directoryを
mode `0700`、entryをmode `0600`で作成します。package install / reinstall / uninstallは
XDG preferenceもlegacy dataもcreate、migrate、removeしません。

<!-- parity:xdg -->
## XDG config・source preference・state・cache

| 責務 | XDG path | fallback |
| --- | --- | --- |
| user config | `$XDG_CONFIG_HOME/moguet/` | `~/.config/moguet/` |
| source-build preference | `$XDG_CONFIG_HOME/moguet/source-build.d/` | `~/.config/moguet/source-build.d/` |
| 永続runtime state、reviewed AUR revision、log | `$XDG_STATE_HOME/moguet/` | `~/.local/state/moguet/` |
| 再生成可能cache | `$XDG_CACHE_HOME/moguet/` | `~/.cache/moguet/` |

clean は、Moguet の cache が設定・状態の管理領域と重なる場合や、経路に symlink がある場合は pacman 実行前に停止します。XDG の各領域には独立したディレクトリを指定してください。

default logはstate directory内の`moguet.log`です。cacheはauthorityではなく再生成可能で、
cache削除によってconfigやpersistent stateを失ってはいけません。directoryはcommandが
必要としたときだけ作成し、help / version表示では作成しません。

accept済みAUR revisionは`$XDG_STATE_HOME/moguet/reviewed-sources/aur/`以下へ保存し、
HOME fallbackでは`~/.local/state/moguet/`以下を使います。これはcache metadataではなく
PackageBase stateであり、cache削除やreclone後も保持します。read-only lookupはstoreを
作成しません。

source-preference accessでは、`XDG_CONFIG_HOME`がunsetまたはemptyならHOME fallbackを
使います。明示的な`XDG_CONFIG_HOME`はabsoluteで、既存かつownership、type、permissionの
検証に成功する必要があり、Moguetはwrite commandが最初に必要としたときだけ配下のmanaged
`moguet/source-build.d`を作成します。HOME fallbackでは同じsource-preference safety
boundaryが必要なconfig階層を作成できます。relative path等の安全でないXDG pathはfail
closedとします。rootでMoguetを実行した場合はroot自身のXDG contextを使い、`SUDO_USER`等
から別userを推測してそのhomeへ書き込みません。このpath規則はAUR source buildのroot実行を
許可するものではありません。

<!-- parity:localization -->
## Localization

英語textをsource authorityかつbuilt-in fallbackとし、日本語を正式対応します。
Moguetはstandard GNU gettext behaviorによりprocess locale（`LC_ALL`、
`LC_MESSAGES`、`LANG`、`LANGUAGE`）へ従い、`--lang`やTOMLのlanguage settingを
独自実装しません。

英語で再現したい場合は`LC_ALL=C`を使えます。catalogやentryが欠けても、意味が
完結した英語messageへfallbackします。command / option token、package / repository
identity、path、TOML key / enum、machine-readable field、external programの出力は
翻訳しません。

英語manと日本語manはstandard locale-specific layoutへ配置され、適切なlocaleでは
`man moguet`が日本語pageを選び、存在しないlocaleでは英語へfallbackします。

<!-- parity:compatibility -->
## Compatibilityとmigration

Moguetはpacman-firstですが、すべてのsource-build routeで完全なpacman互換を宣言しません。
pacmanだけで完結するoperationはMoguetが消費しないoptionをpass-throughします。AUR /
source-build routeをMoguetが所有する場合は、対応関係を明示したoptionだけを保持し、
意味を維持できないものはmutation前に拒否します。

exact target-less `moguet -Su`もrepository成功後にnormal installed AUR packageを更新します。
refreshせずrepository-only動作を維持する場合は`moguet -Su --repo`を使ってください。

Moguet v2.6.0では、exact target-less `moguet -Syu`をrepository-onlyから通常のAUR helper
behaviorへ変更します。repository system updateの後にnormal installed-AUR updateを行い、
saved source-build preferenceはread・適用しません。以前のrepository-only behaviorが必要な
利用者は`moguet -Syu --repo`へmigrationしてください。saved source-build preferenceを確認・
適用する場合は`moguet upgrade`、`moguet upgrade-aur`、`moguet upgrade-all`を使います。
new combined routeはsequentialでatomicではありません。後続AUR failure時も完了済み
repository transactionをrollbackせず、non-zeroのpartial completionとして報告します。

reviewed-source stateが存在する前からのAUR cacheに手動migrationは不要です。recordがない状態は
正常で、最初に対象となるPackageBaseを一度initial full reviewします。legacy checkout HEAD、
branch、remote ref、build artifactからreviewed revisionを捏造しません。invalid、corrupted、
source-mismatched、future、unsafe stateをmissingとして扱わず、reviewed-source contractに従って
fail-closedを維持します。

Moguetは`/etc/jpacker/jpacker.conf`を通常config layerとして読まず、
`/etc/jpacker/package.build/`をsource-preference fallbackとして使用しません。
`/etc/jpacker`を自動copy・merge・rewrite・deleteせず、root-owned legacy dataの移行先userを
推測しません。[English Migration Guide](docs/migration/v1-to-v2.md)または
[日本語Migration Guide](docs/migration/v1-to-v2.ja.md)に従い、v1 stateをbackupし、対象user
ごとに理解したentryだけを手動で再作成してrollback dataを保持してください。

正式かつpackageが提供する唯一のv2 commandは`moguet`で、`jpacker` binary aliasは
ありません。Moguetとjpacker v1.16.0のpackage fileは重複せず、transition / rollback用に
同時installできます。preference storeは共有しませんが、両helperのpackage-mutating
operationを同時実行しないでください。Moguetはlegacy storeを無視して保持し、明示的な
per-user migrationだけがXDG authorityを変更します。

<!-- parity:development -->
## 開発

canonical development repositoryは
[GitHub](https://github.com/seekerkrt/moguet)、backup mirrorは
[GitLab](https://gitlab.com/seekerkrt/moguet)です。質問、不具合かもしれない相談、機能要望は
[GitHub Discussions](https://github.com/seekerkrt/moguet/discussions)を最初の入口にしてください。
[GitHub Issues](https://github.com/seekerkrt/moguet/issues)はmaintainerが管理する具体的な作業を
追跡します。十分な再現・観測情報があるbugは、
[Bug Issue Form](https://github.com/seekerkrt/moguet/issues/new?template=bug-report.yml)から
直接報告できます。pull requestはGitHubで管理します。

変更を提案する前に
[CONTRIBUTING.md](https://github.com/seekerkrt/moguet/blob/develop/CONTRIBUTING.md)を
確認してください。Security-sensitiveな内容をpublicなDiscussionやIssueへ投稿せず、
[SECURITY.md](https://github.com/seekerkrt/moguet/blob/develop/SECURITY.md)に従って
[非公開で報告してください](https://github.com/seekerkrt/moguet/security/advisories/new)。

active integration branchは`develop`、stable releaseは`main`です。
[docs/development.md](https://github.com/seekerkrt/moguet/blob/develop/docs/development.md)、
[docs/versioning.md](https://github.com/seekerkrt/moguet/blob/develop/docs/versioning.md)を
参照してください。release planningは[GitHub milestones](https://github.com/seekerkrt/moguet/milestones)で追跡し、
予定scopeを公開状態の根拠にはしません。
current capabilityは`develop`の実装、public help/man、[current contracts](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/README.md)で確認できます。
closedの[customization/release roadmap #344](https://github.com/seekerkrt/moguet/issues/344)は
歴史的な経緯であり、current statusのauthorityではありません。

<!-- parity:license -->
## License

Moguet releaseとjpacker v1.15.0からv1.16.0は、`GPL-3.0-or-later`で提供します。
jpacker v1.14.0以前のreleaseはMIT Licenseで提供されました。これらhistorical releaseは
元のlicenseのまま利用でき、Moguet renameによってtag、release、付与済みpermissionは
変わりません。

- GNU GPL version 3全文: [LICENSE](https://github.com/seekerkrt/moguet/blob/develop/LICENSE)
- version境界と配布方針: [docs/LICENSING.md](docs/LICENSING.md)
- link / compile対象とexternal program: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)
- v1.14.0以前のhistorical MIT本文: [LICENSES/jpacker-MIT-legacy.txt](https://github.com/seekerkrt/moguet/blob/develop/LICENSES/jpacker-MIT-legacy.txt)

Moguetはlibalpmとlibcurlへ直接dynamic linkし、systemのnlohmann-jsonとtoml++ headerを
binaryへcompileします。pacman、pacman-conf、makepkg、git、vercmp、およびnoticeに記載した
他のprogramはprocess boundary越しに実行する別programです。

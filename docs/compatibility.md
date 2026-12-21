# Moguet 互換性と pass-through policy

MoguetはArch Linux向けの **pacman-first wrapper** として扱う。日常的な`pacman` workflowをできるだけ自然に通しつつ、AUR build / installとsource-build preferenceを補助する。MoguetはArch Linux / pacman / AURの公式toolではなく、pacmanや既存AUR helperとの完全互換を宣言しない。

この文書は、利用者がroute差分、pacman / makepkgとの差、pass-through、対応 / 非対応範囲を理解するためのcompatibility summaryである。Issue別production contractの詳細なnormative authorityは[`docs/contracts/`](contracts/README.md)に置き、この文書へ独立した全文contractを重複保持しない。

<a id="compat-route-overview"></a>

## 基本方針

- Moguetが明示的に扱うoperation / optionはMoguet側で解釈する。
- Moguet固有optionはpacman executionやreview前の`.SRCINFO`更新判定へ渡さない。
- pacmanが自然に扱えるoperation / optionは、Moguetがrouteの意味を安全に保てる範囲でpacmanへpass-throughする。
- AUR / source-build経路では、pacman transaction optionを無条件にmakepkg optionへ置き換えない。
- 未対応option、曖昧なselection、authoritative metadataのfailure、安全に意味を保てないpacman optionは黙って無視せず、external mutationより前に停止する。
- `--noconfirm`は「全部yes」ではなく、対応済みpromptの確認を省略する指定である。未解決dependency、provider、conflict / replacement、削除、source selection、local PKGBUILD metadata evaluation、artifact identityの曖昧さを承認しない。
- 値を取るoptionは、値をtargetと誤認しない。値が欠けている場合は停止する。

<a id="compat-general-route-matrix"></a>

## Route matrix

| Operation / route | Moguetのauthorityと動作 | pacman / makepkgとの差 |
| --- | --- | --- |
| plain `-S` Auto | official packageはbinary repository、source preferenceがあるofficial packageはofficial source-build、officialにないtargetはAURへ分類する | pacman単独のbinary repository searchにAUR/source-build分類を補う |
| `-S --aur` | AUR RPC / PackageBase / AUR build planだけを使い、official packageやsource preferenceへfallbackしない | `--aur`はMoguet selectorでありpacmanへ渡さない |
| `-S --repo` | official binary repositoryへ限定し、AUR / source-buildへfallbackしない | selectorを除いたargvをpacmanへ渡す |
| exact target-less `-Syu` / `-Su` Auto | official repository system update成功後にfreshなinstalled foreign inventoryを取得し、normal installed AUR Version updateを行う。tracking ON時のindependent devel `RequiresCheck`はattention付きskip、required relationはblocker。saved source-build preferenceはzero-readで適用しない | ordinary AUR-helper updateとしてrepository transactionと後続AUR transactionをsequentialにorchestrateする |
| exact target-less `-Syu --repo` / `-Su --repo` | official repository system updateだけを行い、AUR inventory / RPC、source preference、cache / Git / makepkgへ到達しない | semantic `--repo`を除き、compatibleなpacman argumentをrepository phaseへpass-throughする |
| `-Ss` | official searchとAUR searchを組み合わせる。非対話でprovider / root selectionを開始しない | pacman searchを表示し、MoguetがAUR searchを補完する |
| `-Si` | officialを優先し、見つからない場合だけAUR metadataを表示する。`--aur` / `--repo`はsourceを限定する | AUR infoはpacman infoではなくtyped AUR metadataを表示する |
| remote `build` / local `build --local` / `upgrade` | remote package routeとlocal PKGBUILD production routeを、source preference、BuildPlan、makepkg、artifact validation、`pacman -U`を分離したsource lifecycleで扱う | `makepkg -sic`一括委譲へ戻さない |
| `deps` / `plan` | dependency inspection / plan表示だけを行い、build / install / cloneを開始しない | read-only observationとmutationを分ける |
| `fetch` | 未取得repositoryのclone、既存cloneの`git fetch origin`までに留める | working tree update、pull、merge、reset、build、installを行わない |
| `-G` / `-Gp` | root PackageBaseだけを一時cloneし、exportまたはPKGBUILD表示を行う | dependency plan、makepkg、pacman、sudo、persistent checkoutを行わない |

source routeのselection、preflight、partial completion、failureの詳細は各contractが正本である。routeの結果をpackage nameだけへflattenして別sourceを再推定しない。

<a id="compat-moguet-operations"></a>

## Closed CLI grammar

Moguet-owned operationと、Moguetがinterceptするsource-aware `-S --select`のcanonical
grammarは次のとおりである。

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

remote / local `build`はprimary operandをexactly oneだけ取り、その後には`V=K`
assignmentだけを許すため、extra bare operandを拒否する。`upgrade`、`upgrade-aur`、
`upgrade-all`、`clean`、`list-src`、`list-patch`はtarget-lessであり、target operandを拒否する。一方、
`deps`、`plan`、`fetch`と`add-src`、`edit-src`、`del-src`、`revert`は表示どおり
multi-targetを維持する。`add-src` の各代入は、それまでに列挙した全対象に順に追記する。対象の追加で範囲をリセットせず、追加前の代入は遡って適用しない。

`--local`はlocal `build`、`--recursive`は`deps`、`--select`はplain `-S`だけが所有する。
`-S --select`の`--needed`はroute-owned final installationだけへ作用する。Moguet固有routeに
scope外optionを指定した場合は黙って無視せず停止する。上記以外のpacman operation formは
delegated open grammarであり、この一覧をpacman parserのclosed allowlistとして扱わない。

exact target-less `-Syu` / `-Su` formはMoguet-intercepted semantic routeである。Auto formの
closed compatibility surfaceと、RepoOnly formのcompatibleなdelegated repository tailを
区別する。RepoOnlyのcanonical syntaxに全pacman optionを列挙しないことは、そのopen
pass-throughをclosed allowlistへ縮める意味ではない。

`deps`、`plan`、`fetch`、`-G`、`-Gp`は調査・表示・取得段階であり、build / installを
混ぜない。

<a id="compat-syu-normal-aur-update"></a>

## Exact target-less `-Syu` / `-Su` compatibility

exact tokenかつtargetを持たない`moguet -Syu` / `moguet -Su`をordinary AUR-helper updateとして
interceptする。`-Su`はsync DBをrefreshせず、元のrepository argvを保持する。
以下のfresh authority、dry-run、source selection、failure、coordinated transition契約は両formで共有する。`ReadOnlyReady`のcoordinated planがない場合のactual phase順は次である。

```text
read-only cross-source version-lock preflight / diagnostic
  -> official repository system update
  -> success
  -> fresh installed foreign inventory / exact AUR metadata
  -> normal AUR plan, provider / relation / artifact preflight
  -> AUR build / install
```

`ReadOnlyReady`の場合は、下記の明示確認・fresh matching revalidation・bounded removalを前置する
coordinated routeへ切り替える。

通常経路のrepository transactionが失敗した場合、AUR execution phaseはtyped `NotAttempted`のまま0-callで終了し、
commandはnon-zeroである。primary failureを保持したまま、下記version-lock診断用のread-only
secondary observationだけをbest-effortで行う。これはnormal AUR update query / preparation / execution
を開始せず、観測failureもprimary repository failureを上書きしない。repository成功後にinventory、AUR metadata、plan、provider decision、
preflightをfreshに取得し、repository前またはdry-runのobservation / prepared capabilityをactual
authorityとして再利用しない。repository completion後のAUR blocker / query / preparation /
execution failureはtyped partial failureかつnon-zeroであり、完了済みrepository transactionを
rollbackしない。cleanup failureはinstall resultからflattenせず、inconsistent aggregateはfail
closedとしてsuccessを表示しない。repository package stateのauthoritativeなbefore / after
evidenceを持たないため、AUR `NoUpdates`だけを根拠にoperation全体を`NoOp`と呼ばない。

このnormal AUR phaseはsaved registered / package preferenceをtarget selectionへ使わないだけで
なく、`${XDG_CONFIG_HOME:-$HOME/.config}/moguet/source-build.d/`のsnapshot / 列挙 / strict read、
childからPackageBaseへのfallback read、preference-derived environmentへの適用を行わない。
valid / invalid / unreadable preferenceやinjected read failureが存在してもconsume / `Absent`化せず、
このrouteへ影響させない。一方、`upgrade`、`upgrade-aur`、`upgrade-all`のactual / dry-runは
source-awareなStrict readerとしてsaved preferenceを確認・適用する。`upgrade-aur`のAUR-onlyは
repository system updateを行わないscopeを表し、saved preferenceを無視する意味ではない。

Auto combined routeでinitially対応するpacman semantic optionは`--needed`だけで、exact ordered
repository argvへだけ保持し、later AUR installへ伝播しない。他のpacman semantic optionや
unsupported argument formはrepository mutation前にfail closedし、repository phaseだけを実行して
AURを黙ってskipしない。full compatible pacman pass-throughが必要なら
`moguet -Syu --repo`または`moguet -Su --repo`を使う。このRepoOnly formはsemantic selectorをpacmanへforwardせず、
repository upgradeだけを行い、AUR inventory / RPC、source preference、cache、Git、makepkg、
source runnerを呼ばない。`moguet -Syu --aur` / `moguet -Su --aur`はunsupportedであり、AUR-only source-aware
operationのcanonical surfaceは`moguet upgrade-aur`である。`--noconfirm`はprovider ambiguity、
conflict / replacement、required VCS/devel `RequiresCheck`その他のguardを突破せず、independent
`RequiresCheck`をautomatic updateへ昇格させない。

composite化するのは上記exact formだけである。`-Sy`、`-Syy`、`-Suy`、`-S -y -u`、
`-S --refresh --sysupgrade`、target-bearing `-Syu <pkg>` / `-Su <pkg>`、unknown modifier formはcurrent routingを
維持し、installed-AUR sweepへ拡張しない。

<a id="compat-dry-run"></a>

## Unified dry-run compatibility

global `--dry-run`は、Moguet-owned supported `-S` install / system-update、`fetch`、remote `build`、local `build --local`、`upgrade`、`upgrade-aur`、`upgrade-all`だけを統一planとして観測する。nested `dry-run` commandやpacman自身の`--print`への委譲ではない。`deps`、`plan`、`-Ss`、`-Si`、`clean`、`-G` / `-Gp`、source-preference command、未裁定generic pacman pass-throughを含むその他のrouteでは明示的にnon-zeroで拒否する。

観測は各routeの既存production pre-mutation authorityを使い、root discovery、route projection、`BuildPlan`、provider selection、constraint evaluation、read-only local descriptor validation、AUR update preflight、required artifact、repository transaction intentをhuman-readableに表示する。read-only filesystem / network accessと、`pacman -Si` / `pacman -Qm`等のexact allowlist済みread-only discovery queryは実行し得る。statusは既存authorityから得た`Ready` / `NoOp`を終了code 0、`Blocked`をnon-zeroとし、renderer-local completenessから再計算しない。partial source failureやtyped blockerをreadyへflattenしない。

absolute no-mutation boundaryとして、dry-runはstate log / persistent stateのwriteやdirectory作成、cache、workspace、worktree、Git clone / fetch / checkout mutation、`makepkg --printsrcinfo`その他のlocal metadata生成・評価、build output、sudo、pacman transactionの開始・mutation、pacman transaction lock、install、cleanup mutationへ到達しない。local routeは安全な既存descriptorだけを使い、metadata評価が必要ならreadyを推測せず`Blocked`とする。

dry-run observationはapproval token、prepared execution capability、cached provider choiceではない。後続のactual invocationへ渡さず、actual routeはcurrent stateからproduction validationとprovider selectionを再実行する。v2.2.0ではhuman-readable outputだけを提供し、JSON / machine-readable schemaは追加しない。

exact target-less `moguet --dry-run -Syu`はrepository system-update intentとlater normal-AUR
transaction intentを別childとして表示する。AUR assessmentは現在インストールされている状態に
基づき、repository update後のfuture stateを保証しないこと、actual executionではrepository
upgrade成功後にAUR stateをfreshに再評価することを明示する。current AUR assessmentがNoUpdatesでも
repository intentを持つouter operationを`NoOp`へ落とさない。RepoOnlyの
`moguet --dry-run -Syu --repo`はrepository intentだけを表示し、AUR / preference authorityへ
到達しない。どちらもactual capabilityを作成・再利用しない。

Auto dry-runもactualと同じ`SkipIndependentTarget` policyを使う。independent devel
`RequiresCheck`だけならcurrent-state AUR childを`NoOp`、outer operationを`Ready`として
attentionを表示し、unrelated `UpdateAvailable`があればAUR child / outerとも`Ready`を維持する。
required dependency / provider / child relationへ再登場した`RequiresCheck`はAUR child / outerを
`Blocked`にする。RepoOnlyはtyped attentionを含むAUR authorityを一切保持しない。

diagnostic presentationはtyped stateからlocalizeする一方向のprojectionであり、localized / raw
stringからclassificationを逆算しない。English / Japaneseともnormal summary、
attention-required detail、route-owned necessary detailの順を保つ。operation outcomeとpackage
state observation、plan constructionとcompletenessとexecution readiness、severityとblockingと
exit-status effectはそれぞれ独立したdimensionである。successful-unverifiedはrequired actionを
伴うsuccessとして保持し、failureへ丸めない。`Unknown`も`NoOp`へ丸めない。

### Terminal-safe human-readable presentation

unified plan、runtime diagnostic、reviewed-source contentのterminal-facingなopaque textは、共通の
terminal-safe UTF-8 policyを使う。通常のvalid Unicodeは元のUTF-8のまま表示する一方、invalid
UTF-8、C0 / C1 / DEL、backslash、U+2028 / U+2029、Unicode bidi control、U+FEFFは、元byteを
uppercase `\xHH`として可視化する。U+FEFFを削除・正規化したり、invalid UTF-8をreplacement
characterへ置換したりしない。

これはhuman-readable presentationのsecurity hardeningであり、JSON等のmachine-readable schemaを
追加・変更するものではない。escape後のtextをpackage identity、path operation、comparison、
dependency / source判断、subprocess argument、exit statusのauthorityへ逆流させない。localizedな
program-owned textもcontrol-flow authorityにはしない。

<a id="compat-interactive-confirmation"></a>

## Interactive confirmation compatibility

Moguet-owned boolean confirmationは、`[Y/n]`をYes default、`[y/N]`をNo default、`[y/n]`をdefaultなしとして扱う。fixed ASCII / locale-neutral / case-insensitive tokenとして`y` / `yes`、`n` / `no`、`q` / `quit` / `cancel`だけを受理し、日本語response tokenは追加しない。q-familyは全boolean confirmationでformal cancellationであり、question固有のNoへflattenしない。invalid inputとdefaultなしのempty inputはwarning後に再promptする。

`--noconfirm`は宣言済みdefaultだけを利用し、`[y/n]`をapprovalへ変えない。対話時は再質問を含めて確認文の出力とflushが成功してから入力を消費し、出力失敗は承認にしない。non-TTY stdinは`[Y/n]`のYes defaultを選ばずUnavailableとなり、`[y/N]`だけがsafe Noへ進める。interactive clean EOFはCancelled / EndOfInput、actual stream read failureはInputFailureとして区別する。

Declinedはquestion固有のnegative answer、Cancelledはcurrent Moguet operationの停止であり、actual command / input / internal failureとも区別する。presentation classificationとprocess exit statusは別dimensionで、optional No、normal skip、inspection result等はroute contractに従ってexit 0となり得る一方、required operationを未完了にするDeclined / Cancelled / EOF / Unavailableとactual failureはnon-zeroとなる。cancellationはその時点以降を停止するだけで、既に完了したGit、editor、pacman、system等のphaseをrollbackしない。詳細は[interactive confirmation contract](contracts/interactive-confirmation.md)を正本とする。

<a id="compat-aur-update"></a>

## AUR update operation summary

v2.12.0のpublic defaultはVersionOnly（VCS/devel tracking OFF）である。VCS packageも通常のRPC
Version更新対象に含め、OFFでもsource review/build proof/install safetyと対応するS6 publicationを維持する。
`--devel` / `--no-devel`のexplicit CLI > user config `[updates] devel = true|false` > built-in falseで選ぶ。
config schemaは1、値はstrict boolean。string/numberは拒否し、既存configを自動書換えしない。
VersionOnlyは`DisabledByPolicy`とsuffix evidenceを保ち、未観測Git revisionをGit UpToDateへ変換しない。
ONでは下記の既存P/I/R・GitRevision assessmentを追加する。

明示optionはexact target-less Auto `-Syu` / `-Su`、exact target-less `-Qua`、`upgrade` / `upgrade-aur` /
`upgrade-all`だけに対応する。5 update routeのdry-runにも対応するが、`-Qua --dry-run`は非対応。
既定のDBを照会します。対象、DBや設定の変更、追加の修飾子、終端記号は
DB照会やRPCの前に終了1で拒否します。単独の`-Qau`は追跡設定にかかわらず
版だけを比較します。`-Qu -a` などの分離形は引き続きpacmanに委譲します。
同値反復は可、ON/OFF併用はusage error（exit 1）。`--repo` / `--aur`、target-bearing、alternate `-Qau`や
delegated tail、build/inspection/source maintenanceではOFF指定も含め副作用前に拒否する。
help/versionの実際のoption occurrenceはconfig/XDG/logging前に拒否するが、pacman option valueや`--`後の
opaque operandはpolicy optionではない。config trueだけではscope外へtrackingを追加しない。
tracking指定はreview/bootstrap/build/install承認を作らず、`--noconfirm`もbootstrapを承認しない。

v2.11.0までの通常trackingからのdefault変更であり、完全な後方互換性は主張しない。従来相当が必要なら
config true、当回だけなら`--devel`、config ONの当回解除なら`--no-devel`を使う。古いbinaryは新sectionを
unknown configとして拒否する可能性があるため、downgrade前に手動確認する。provenanceを自動削除・修復・
migrationせず履歴も自動消失しない。詳細は[devel tracking](contracts/devel-tracking.md)、
v2.12.0限りのclassification判断は[versioning](versioning.md)を正とする。

`upgrade-aur`はinstalled foreign inventoryを起点にする。AUR RPCでexact packageとして解決でき、installed versionより新しいnormal AUR packageは従来どおりupdate candidateである。normal versionが新しくないexact AUR packageでも、PackageBaseまたはinstalled childに`-git`、`-svn`、`-hg`、`-bzr`、`-cvs`、`-darcs`のsuffix根拠があれば、v2.5.0ではsilentな`UpToDate`へ丸めず`RequiresCheck(SuffixCandidateOnly)`として保持する。suffixはcandidate evidenceだけであり、supported VCS、source metadata、tracking readiness、update有無を証明しない。AUR exact packageが存在しないsuffix付きforeign packageは`NonAurForeign`のままで、metadata / version comparison failureも既存failure semanticsを維持する。

AUR更新照会はlibalpmでAUR版と導入済み版をこの順に比較する。空文字、埋め込みNUL、AUR版の
`-h` / `--help`、旧コマンド全体（引用符の展開と終端を含む）がLinuxの1引数上限（32ページ）を
超える場合は比較不能として保留する。PATH上の`vercmp`はこの判定に影響しない。
source buildの`.SRCINFO`由来の版比較では引き続き外部`vercmp`を使う。

normal AUR `UpdateAvailable`は両policyでdevel assessmentより優先し、suffix候補やauthoritative baseline不足を理由に取り消さない。tracking ONの`moguet -Qua`は`RequiresCheck`をpackage、PackageBase / child根拠、reason付きで表示し、installed versionからAUR Versionへのupdate arrowへ偽装しない。check-required自体はquery transport failureではないため、それだけならqueryの終了codeは0である。

登録済みAURの更新でも、追跡ON/OFFにかかわらず完全一致する子の不存在・メタデータ取得不能・版比較不能の診断を区別する。追跡で確認が必要になった場合は、再構築の質問にBase・child・理由を添える。

`RequiresCheck`はautomatic update / rebuild candidateへ昇格しない。`upgrade-aur`はcurrent all-target contractに従い、1件でもあればoperation全体をAUR mutation前にblockする。dry-runは同じ状態を`Blocked`とnon-zeroへ投影し、`upgrade-all`はsystem、registered source、fresh foreign inventoryまでの完了済みphaseを保持したままfresh AUR phaseをblockする。non-TTYと`--noconfirm`はmanual rebuild promptやimplicit approvalを追加しない。query、recursive plan、provider selection、conflicts / replaces metadata、preparationを全targetについて確認してからexecutionへ進み、blocking targetが1件でもあればcache作成、git checkout、makepkg、`pacman -U`、sudoを開始しない。

v2.5.0のconservative connectionはupstream VCS revisionをquery / 比較せず、provenanceを保存しない。
現在のMoguetはIssue #476のinstalled provenanceとP/I/R revalidationを持ち、tracking ON時だけ7-Bが#475を呼ぶ。
ONのnormal AUR updateとregistered AUR updateは7-Dからassessmentを使い、GitRevision candidateのexecutionは
reviewed pinから7-C→S4→S5→S6を通す。当初のsubsetはnon-split/one childだったが、現在のordinary routeは
selected child別provenanceを持つsplit集合にも対応する。no overlay、one floating HTTPS Git、
default HEAD/exact branch、architecture-independent sourceとreviewed tracked regular local inputsの境界を維持する。
full VCS trackingの主張ではない。public contract・identity invariants・schema v1の
no-auto-migration policyは[devel tracking contract](contracts/devel-tracking.md)を参照する。

official repository package、AURに存在しないforeign package、source preferenceだけで選ばれるpackageはautomatic AUR update対象にしない。

exact target-less `-Syu`のnormal AUR phaseも同じexact inventory / AUR query / plan / provider /
conflict / replaces / artifact / `RequiresCheck` safety authorityを使う。ordinary `-Syu`では
independent `RequiresCheck`を`Skipped(IndependentDevelRequiresCheck)`としてwarning / attentionへ
投影し、unrelatedなnormal updateをblockせず、他のhard failureがなければexit 0を許す。ただし
`RequiresCheck`を`UpToDate` / `NoChange`へ変換せず、package-state observationは`Unknown`のまま
保持する。dependency、provider、required artifact childとして必要なtargetは
`Skipped(RequiredDevelRequiresCheck)`とaffected rootのtyped blockerを保持し、current global
preparation barrierに従ってnon-zeroとなる。saved source preference policyは別authorityのIgnoreで
zero-I/Oとする。`upgrade-aur`と`upgrade-all`は`BlockOperation` + Strictのままであり、normal
`-Syu`からsource preference登録packageをsource-build routeへ自動routingしない。

tracking ONのinteractiveなexact target-less Auto `-Syu` / `-Su`では、初回P観測が
`ProvenanceMissing` / `Stage::Provenance` / `before=Missing`の独立targetだけに、
明示tracking bootstrapを提示できる。exact AUR recipeのread-only trial観測で、complete declared/installed child set・
one floating HTTPS Git sourceとboundedなrecipe直下のrenameなしlocal patch/config declarationsを確認する。
multiple declared archは対応するが、architecture-qualified sourceは拒否する。local inputのtracked/regular/exact bytesは
後段full review/S3/S4が証明する。試行適格性が不明なら従来のwarning/skipとし、この観測をS4/S5/S6 proofにしない。
old persistent recipe checkoutのdirty/overlay/HEAD/origin/configはtrial・再検証のauthorityにしない。

default-No確認は対象由来のcache/provider/dependency mutationより前に行う。Yesは開始の許可だけで、
fresh isolated workspaceへ事前観測したexact recipeを取得する。old cacheのread authority・mutation・fallbackはない。
既存review stateがあっても別途full source reviewとexplicit acceptanceを要求し、reviewed exact source、対応build、
actual install、fresh installed binding、S6 Completeをすべて要求する。RのMissing偽装やstate削除はしない。
`--noedit`は利用できるが、`--nodiff` / `review.diff=Skip` / `--noconfirm` / non-TTYでは提示しない。
declineはtyped RequiresCheck skip、cancel/EOFはtyped operation cancellation、後続は停止する。
accepted後のreview/build/install/publication failureも既存first-failure policyに従う。
既存valid provenance、通常Version update、required dependency/provider/child blockerは維持する。
invalid/corrupt/future/unsafe/binding mismatchのrepairは行わない。publication FailedとOutcomeUnknownを区別し、
install成功だけをtracking成功へ変換しない。ordinary split PackageBaseは1回だけreview/buildし、選択したchildだけを
1 transactionでinstallしてchild別v1 provenanceを保持する。未選択siblingを自動install/publicationしない。
詳細は[normal devel routes](contracts/devel-normal-routes.md)を参照する。

exact target-less Auto `-Syu` / `-Su`の通常Version更新では、対応するone floating HTTPS Gitの
split PackageBaseから選択したchildが1件の場合にも、既存reviewed source-build経路を利用する。
dynamic `pkgver()`後の全artifact集合を検証し、選択childだけをinstall / eligible provenance publicationへ渡す。
recipeのexact acceptanceと別途source closureの明示承認を要求し、未承認からLegacyへfallbackしない。
`--devel` / `--noconfirm`は承認にならない。tracking OFF/ONとも同じsource safetyを保つ。
upgrade-family / registered / explicit、multiple Git、複数selected child、overlay / needed / rmdeps / promotion、
coordinated replacementの新しい対応は含まない。その他のLegacy dynamic recipe更新には既存制約が残る。

自動Version-basis AUR更新は、OFF/ONともにselected childのactual artifact full versionがfresh installed
より新しく、observed RPC Version以上であることをinstall前に要求する。epoch/pkgrelを含むlibalpm比較を使い、
RPCとの完全一致は要求しない。same/older artifact、RPC未達、installed drift/消失/観測失敗、version evidence不正、比較authority不足、
selected child/source identity不整合はtyped `AutomaticAurVersionGuardFailure`で対象installをNotAttemptedに保ち
nonzeroとする。完了済みprefix/未実行suffixとcleanup consequenceを保持し、自動rebuild/retry/rollbackをしない。
GitRevision/bootstrap/explicit build/registered独自baseline rebuild/非対象dependency/split siblingへ無差別適用しない。
観測とpacman transactionの完全atomicityは保証しない。詳細は[Version install guard](contracts/devel-normal-routes.md#automatic-version-install-guard)を正とする。

<a id="compat-git-remote-revision-observer"></a>

## Trusted Git remote revision observer foundation compatibility

Issue #475のobserverはproduction buildへ含まれるinternal read-only componentであり、7-B assessmentだけが呼ぶ。raw `ParsedSourceEntry` /
`ParsedSrcinfoSourceMetadata`、bare VCS identity、suffix classificationをnetwork authorityへ昇格せず、
Issue #476 Slice 7-B coordinatorがP/I/R local gates後に作るauthority-approved source capabilityだけをrequest前段として要求する。
normal CLI/AUR update routeは7-Dからこのassessmentへ接続する。observer自身はbuild/install/publicationを呼ばない。

current supported subsetはGit、HTTPS、default HEAD、exact branch、canonical lowercase SHA-1 40 hex / SHA-256
64 hexである。HTTP、SSH、file / local path、`git://`、ext、tag / annotated tag / peeling、fixed commit、
other VCSはunsupportedである。HTTPS remoteはcredential / userinfo、query、fragment、IPv6 zoneを拒否し、
raw Unicode IDNはunsupportedとする。ASCII punycode spelling、IPv6 literal、default `:443`除去、
non-default portはcurrent canonicalization contractに従う。

observerはfixed `/usr/bin/git`、HTTPS-only config / protocol profile、complete environment allowlist、
30 s hard timeout、500 ms termination grace、16 KiB stdout capture、strict full-transcript parserを使う。
`Observed`、`RefNotFound`、`Timeout`、`ProcessFailure`、`GitExitFailure`、`CaptureLimitExceeded`、
`MalformedOutput`、`AmbiguousOutput`を区別し、stderr textから`TransportFailure`を捏造しない。HOME / XDG /
cache / current repository / credential / cookie / traceのno-mutationはloopback HTTPS sentinelで検証する。

SHA-1 / SHA-256はOID bytesとactual fixture capabilityで判定し、Git version stringだけから推測しない。
current Arch hostとoffline/current Arch containerではactual SHA-256 HTTPS fixtureがPASSしているが、Git
2.55.0をproject minimumへ固定したものではない。observer foundationの存在はproduction source metadata、
installed provenance、remote comparison、`UpdateAvailable` / `UpToDate`、automatic rebuildを意味しない。
詳細は[trusted Git remote revision observer contract](contracts/git-remote-revision-observer.md)を正本とする。

`upgrade-all`はsystem upgrade、registered source package、remaining installed AUR packageを`system → registered source → fresh foreign inventory → filtered AUR`のphase順で扱う。single atomic transactionやautomatic rollbackではなく、先行phaseの成功、現在のfailure、後続phaseの`NotAttempted`を区別する。`upgrade-aur`と`upgrade-all`の`--rmdeps`、package target、`--needed`、`--aur`、`--repo`はunsupportedであり、queryやcache mutationより前に停止する。

対象がない場合は成功とするが、query failure、preparation failure、cleanup failure、未実行targetを空の成功結果へ丸めない。partial completionはnon-zeroである。source preferenceで選ばれたPackageBaseとautomatic AUR targetが重複する場合はduplicate exclusion / external satisfactionとして扱い、同じsourceを二重buildしない。

### ordinary `-Syu` preflight / system failure後のversion-lock診断

exact target-less Auto `moguet -Syu`はrepository mutation前にも、同じread-only collector / assessorでpossible lockを観測・表示する。`--dry-run -Syu`も同じpreflight evidenceをplanとともに表示する。authorityはrefreshしていない現在のlocal / sync databaseとexact AUR metadataであり、`-y`後の最新candidate、pacmanのselected target、post-repository execution authorityではない。観測時点はtyped `BeforeRepositoryMutation`として保持し、failure後の`AfterRepositoryFailure` observationとは別に取得する。repo-only経路へAUR観測を追加しない。

preflightはsupplemental diagnosticであり、possible candidate、query failure、Partial、Failed、collector exceptionによって新しいinteractive blockerやtransaction可否policyを作らない。Partial / Failedはcandidateが表示できない場合も明示し、absenceへ丸めない。dry-runの既存normal AUR planのReady / Blockedおよび終了codeとは別に診断の不完全性を表示・保持する。Completeでpossible lockがなければlock診断を表示しない。actual経路では下記の`ReadOnlyReady`だけを明示確認付きcoordinated executionへ接続する。それ以外は従来のrepository transactionを実行し、成功後のnormal AUR authorityをfreshに取得する。

`moguet upgrade-all`またはexact target-less Auto `moguet -Syu`のrepository system upgradeが失敗して停止した後には、Moguetはlocal / sync databaseとexact AUR metadataをread-onlyで追加観測する。installed foreign packageのdirect exact runtime dependencyがinstalled repository package versionでは満たされ、観測したより新しいrepository candidate versionでは満たされない相関を1件以上表示できる場合だけ、repository / AURをまたぐpossible version-lock candidateをsupplemental diagnosticとして表示する。すべてのsystem failureへ表示するものではなく、publicに表示できるcoherentなcandidate correlationがなければ既存failure outputのままである。この非表示自体はcandidate absenceの証明ではない。

表示できる根拠は、observed repository candidateと同名のinstalled package / version、observed repository candidate / version、installed foreign package / version、そのinstalled direct exact dependency requirement、observed AUR replacement candidate、およびreplacementのdirect runtime requirementである。`foreign`は、installed packageのexact nameが現在設定されているrepository metadataに存在しないという観測に基づくもので、historical AUR provenanceを証明しない。

observed repository candidateはread-only repository metadataであり、pacmanが実際に選択したtransaction targetではない。possible candidateはconfirmed pacman blockerでもsystem failureの特定済み原因でもない。`CompatibleReplacement`も、observed AUR replacement candidateのdirect runtime requirementがobserved repository candidate versionで満たされるというmetadata correlationだけを表す。pacmanがそのversionを選択したこと、installed foreign packageがfailure原因だったこと、またはsafeなcoordinated updateが許可・証明されたことを意味しない。

replacement assessmentはcompatible、incompatible、matching candidate not found、compatibility unknown、AUR query failure、ambiguous evidenceを区別する。query failureをreplacement missingへ変換せず、candidate observationの`Partial` / `Failed`もabsenceへ丸めない。`Partial` observationからcandidateを表示する場合はsupplemental observationがincompleteであることを明示し、failure後の診断ではcoherentなcandidateがなければsupplemental outputを追加しない。

failure後のdiagnosticは元のpacman / sudo output、既存Moguet failure result、failure exit behaviorを置換しないため、candidateが表示されてもcommandはfailureのままである。failure後の診断が行うのはpossible candidateとversion / dependency constraintを示してmanual reviewを求めるところまでであり、repository / AURのautomatic coordinated update、automatic remove / reinstall、rollback、retry、partial upgrade、dependency bypassは行わない。

### ordinary `-Syu` coordinated transition（Issue #581）

preflightのcorrelationに、ownedな`CrossSourceCoordinatedTransitionPlan`を付随させる。
`ReadOnlyReady`はread-only evidence上の構造成立だけを意味し、execution authorityではない。
通常のunified/dry-run planのReady / Blockedや終了codeとは独立する。actualのexact target-less
Auto `-Syu` / `-Su`でだけ明示確認付きexecutionへ進む。RepoOnlyには生成せず、target付きsyncや
`upgrade-all`にも接続しない。non-readyまたはplanなしの場合は既存behaviorを維持する。

確認前と削除直前の両方で、再導入候補が導入済みの版より新しいと確認できる場合だけ処理を続けます。構造上Readyでも同版・旧版・比較不能なら通常の公式更新にも進まない。

Readyの条件は、refresh前の観測がCompleteでissueがなく、installed A / foreign B /
repository candidate A / AUR replacement Bが一意、旧Bのdirect exact runtime requirementを
旧Aが満たして新Aが破り、新Bのdirect exact requirementを新Aが満たすこと。
さらに全installed identity / version / Providesと全runtime dependency inventoryが対応し、
単一Bの削除後にBのpackage名またはProvidesへ依存する残存packageの要件が満たされ、
Bのinstall reasonがExplicitまたはDependencyとして既知でなければならない。
libalpmから同じpackageとともに読んだruntime dependencyのversionをrelation inventoryと照合し、
foreign inventoryのBのidentity / version / reasonも保持する。PackageBaseはauthoritativeな値が
ある場合だけ保持し、package名から補わない。これらのreadはatomic snapshotではない。

削除判定は現在installedの代替satisfierを観測するだけで、providerを選択・導入しない。
代替がなければBlockedで、cascade、unrelated removal、dependency bypassは提案しない。
Unknown reasonや不完全なinventoryはIncomplete。missing、query failure、incompatible、
ambiguous replacementを区別する。replacementのConflicts / ReplacesはUnsupportedとし、
複数candidateも、overlapの有無をtyped reasonで区別してUnsupportedに留める。
generic solverや独立planの実行順序推測は追加しない。

Readyだけが`RemoveInstalledForeign → RepositorySystemUpgrade → InstallAurReplacement →
VerifyPostState`のtyped intentを持つ。repository phaseはsystem upgradeであり、関連candidateは
その補助metadataである。snapshotにはcorrelation、observation basis / completeness / issues、
全installed relation / runtime evidence、removal-safety evidence、期待install reasonを残す。
全repository transactionのselected target、将来の全installed state、AUR build/installの実行可能性は
証明しない。repository成功後のnormal AUR authorityは従来どおりfreshに再取得する。

actualの確認には旧B、新repository candidate、新B / PackageBase、exact runtime requirement、
旧install reason、non-atomic、rollbackなしを提示する。既存のdefaultなし`[y/n]`を使い、
明示的な`y` / `yes`だけを受理する。`--noconfirm`、non-TTY、Declined、Cancelled / EOF、
input / presentation failureは承認ではなく、mutation 0-call・non-zeroで停止する。
拒否後にlegacy repository transactionへfallbackしない。dry-runは確認やexecutorを呼ばない。

confirmation後、最初のmutation直前にcollector / plannerを再実行する。fresh planが唯一の
`ReadOnlyReady`であり、owned snapshot全体が確認済みplanと一致する場合だけ続行する。
installed A/B、reason、全relation / runtime / Provides、repo candidate、AUR candidate / PackageBase、
requirement、removal evidenceの変化や観測failureはmutation前に停止し、rerunを求める。
無関係なinventory変化も保守的に停止する。新planの自動承認、retry loop、fallbackは行わない。

実行は`sudo pacman -R -- B`による単一削除、既存ownerによる元のfull `-Syu` / `-Su` argv、freshな
installed A version確認、freshなexact AUR replacement確認、対象Bだけの既存filtered AUR
preflight / review / dependency / provider / relation / build / artifact / install経路の順とする。
BuildPlanの再観測も確認済みmetadataと照合し、built artifactのfull versionもinstall前に照合する。
coordinatedなexact-version intentを別のauthoritative devel ownerへ切り替える場合は拒否する。
他のpending AUR / devel更新を追加しない。旧reasonは既存`DesiredInstallReason` policyへ渡し、
未installのDependency replacementでは`--asdeps`を使う。追加のreason変更commandは作らない。

最後にfresh installed metadataからA/B version、Bのexact runtime requirement、そのAによる充足、
旧install reasonとの一致を確認して初めてsuccessとする。install command成功だけではsuccessにしない。
confirmation、revalidation、removal、repository upgrade / post-state、fresh AUR authority、AUR execution、
reason restoration、post-stateをtypedに保持し、未到達phaseは`NotAttempted`とする。

遷移はnon-atomicである。旧B削除後のrepo failure、unexpected repo state、AUR query / preparation /
build / artifact / install / cleanup failure、reason / post-state mismatchはnon-zero partialとなる。
primary command / child failureを保持し、完了済みphaseとfreshに観測できたBのinstalled / absent /
unavailable状態を報告する。Bが未installのまま残り得る。automatic rollback、old B reinstall、
repository downgrade、retry、dependency bypass、cascade / recursive removal、partial repo upgradeは行わない。
この境界はconfirmation → immediate fresh revalidation → bounded first mutationであり、global atomic
snapshot、parallel package manager全般への排他、crash recovery journalを保証しない。

<a id="compat-aur-export"></a>

## AUR PKGBUILD export summary

`-G <pkg>`と`-Gp <pkg>`はexactly oneのAUR root PackageBaseだけを扱う。official repository probe、source preference、repository fallback、dependency plan、dependency repository、makepkg、pacman、sudo、editor、build / installは行わない。

`-G`は`--output-dir`未指定時、command開始時current directory直下の`./<PackageBase>`をdestinationとする。`--output-dir=DIR`は`-G`専用のoperation-local attached-value optionであり、指定した既存parent直下の`<PackageBase>`へexportする。relative valueはcommand開始時current directory基準で解決し、parentを自動作成せず、指定pathのfinal / intermediate symlink componentをfollowしない。Moguet独自のtilde expansionは行わないため、HOME配下には`--output-dir="$HOME/..."`またはabsolute pathを使う。space-separated value、empty value、duplicate、`-Gp`、他operationでは拒否する。

export parentはdirectory fdと`st_dev` / `st_ino` identityでanchorし、publish直前にnamed pathをnofollowで再openして同じfilesystem objectであることを確認する。rename、replacement、symlink replacement、identity driftはfail closedとし、replacement側へredirectしない。destination leafはvalidated PackageBaseのdirect childへ固定する。既存のdirectory、git repository、regular file、symlink、special fileがあればfail closedし、preflight後にdestinationが現れた場合も`renameat2(..., RENAME_NOREPLACE)`相当で置換しない。clone、PKGBUILD、`.git`、remote URL、containment、temporary checkout identityを検証してからpublishする。

`-Gp`はtemporary cloneからregular non-symlink PKGBUILD bytesだけをstdoutへ出し、通常成功・failureでpersistent checkoutやMoguet cacheを変更しない。`--output-dir=DIR`を受理せず、stdout lifecycleも変更しない。identity replacementを証明できないtemporary artifactは手動確認用に保持し得る。

<a id="compat-conflicts-replaces"></a>

## AUR conflicts / replaces summary

AUR RPC、`.SRCINFO`等から得た`Conflicts` / `Replaces`宣言は、dependency resolutionとは分離したtyped metadataとして保持する。Moguetはread-onlyなinstalled package databaseとplanned targetを観測し、package name、PackageBase、source / root attribution、version、provided componentを保ったままversion付きrelationをtransaction前に分類する。public diagnostic、build / install readiness、execution preflightはこのtyped assessmentを共通authorityとし、rendererやrouteごとにraw declarationを再parse・再判定しない。

同一のsync計画で実行する公式rootもplanned targetに含める。`--select`では選択したrepositoryのexact metadataを照合し、`--needed`でも予定対象を除外しない。

classificationは、installed packageとのconfirmed conflict、planned targetとのconfirmed conflict、reviewが必要なpotential replacement impact、judgment不能な`Unknown`、invalid metadata / observation、complete observationによるconfirmed no matching current / planned targetを区別する。replacement matchはautomatic replacementの予告や許可ではない。`Unknown`とinvalid result、およびdeclarationはあるがassessment未完了のfallbackはfail closedとし、「一致対象なし」へ丸めない。completeな観測がpackageとprovided componentのいずれにも一致しないと確認した場合だけrelation guardを解除する。この結果もdeclaration自体が存在しないという意味ではない。

`-Si`はsource metadataとして`Conflicts` / `Replaces`を表示し、installed / planned stateを必要とする判定はplan / build preflightへ延期したことを明示する。`deps` / `plan`はtyped assessmentとreadinessをread-onlyに表示し、既存inspection commandのstatus contractへ新しいexit codeを追加しない。standalone `fetch`はfetch readinessが満たされる限りsource取得だけを行えるが、relation assessmentはBuild / Install readinessを許可しない。blocking conflict、potential replacement、`Unknown`、invalid、assessment未完了の各resultは、source install、local source route、AUR updateを含むexecutionをmakepkg、sudo、pacman install transactionより前に停止する。dry-run / unified planは同じblocking truthを`Blocked`とnon-zero statusへ投影する。complete no-matchだけならrelationを理由にblockせず、他のguardがなければ`Ready` / successを維持する。

Moguetが所有するのはmetadata observation、typed classification、pre-transaction diagnostic、safety stopまでである。automatic package removal、automatic replacement、automatic conflict resolution、replacement targetやproviderのimplicit selection、full dependency / conflict solverの置換、libalpm transaction prepare / commitは行わない。`pacman` / libalpmが最終transaction authorityであり、Moguetのpreflight successはtransaction successを意味しない。`--noconfirm`もrelation guardをbypassせず、自動削除・自動置換を許可しない。

## AUR update / dry-runのNormalとDetailed表示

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

詳細は既存typed結果から直接投影し、通常表示の文字列から再構成しない。通常表示でも
metadata failure、devel Git revision差、RequiresCheck、provider ambiguity、relation blocker、
取消、cleanup failure、未実行target、必要なfreshness警告を保持する。

<a id="compat-plan-deps-presentation"></a>

## plan / depsのNormalとDetailed表示

`plan` / `deps`は同じ`BuildPlan`、typed dependency edge、`ConstraintEvaluation`、relation assessmentを
表示する。既存の`PresentationDetail::Normal` / `Detailed`だけで表示密度を選び、`--details`は
新しい解決、provider choice、constraint評価、readiness判定を開始する指定ではない。

Normalは対象と実行準備を短く示し、attentionを通常の一覧より先に置く。`plan`は入力target、
非Readyのcapability、Incomplete / Unknown、失敗、providerの未決定/取消/利用不可を保持する。
全capabilityがReadyの場合だけ取得/ビルド/インストールの準備完了を1行にまとめる。
依存関係の内訳は観測済みedgeのkind別件数であり、unique package数やinstall件数ではない。
PackageBase単位のbuild順とselected providerの結果も保持する。`deps`は非emptyな依存categoryの
package一覧を残し、空categoryとpackage名に等しいPackageBaseを省略する。異なるPackageBaseは残す。

constraintはtyped `Satisfied` / `Unconstrained`だけを件数へ集約し、`Unsatisfied` / `Unknown` /
`Invalid` / `Conflicting`は個別の結果と理由を保持する。raw constraintの再parseやversion比較を
rendererへ追加しない。relationは宣言元と宣言内容を保った短文にし、installed conflict、planned
conflict、要確認のpotential replacement、complete no-match、Unknown、Invalid、未評価を区別する。
Unknown / Invalid / 未評価とblocking relationの実行不可を省略せず、replacementを自動置換の許可にしない。

Detailedは既存のstate / completeness /各capability readiness、work item counts、attention理由、
source / root attribution、target component、full relation diagnostic、全constraint評価とreason、
空categoryを含む既存inventory、PackageBaseを保持する。通常表示で抑えた成功constraintも全件表示する。
solver、execution eligibility/order、confirmation/cancellation、inspectionの終了codeは両modeで同じである。
TTY / redirected出力で密度policyを切り替えず、既存Loggerと出力channelを維持する。

provider候補一覧・prompt・候補のPackageBase/provides・TTY stylingは#435のinteractive selection owner、
root search/rankingは#436のownerである。ここで扱うのは選択後のprovider結果summaryだけであり、
候補rendererを再設計しない。既存のpackage size表示・取得経路は次節の契約を維持する。

<a id="compat-plan-size"></a>

## Planのofficial package size summary

`plan <pkg>...`で表示するofficial repository dependencyのpackage sizeはpresentation metadataであり、BuildPlanのgraph safety、AUR build unitのsize、dependency resolution、provider selection、transactionを変更しない。全設定順を観測した場合は解決済みのrepoとpackageの組でサイズを照会し、導入対象外の同名packageを合計しない。configured repository orderとread-only sync metadataをauthorityとし、package absence、query failure、malformed metadata、configuration failure、0 bytesを区別する。size metadataが取得できなくても、既存のplan本文を表示できる場合はgraph statusやexit codeを不必要に変えない。

dependency edgeはmetadata trust boundaryで構成したtyped requirement、installed / configured repository / AUR / local / providerのsource-aware candidate、`ConstraintEvaluation`を保持し、production downstreamでraw constraintを再parseしない。`deps`は`Satisfied` / `Unconstrained`を通常表示では件数へ集約し、`Unsatisfied` / `Unknown`をresult / reason付きwarningとして継続する。`plan`は同じ2状態をincompleteとする。`Invalid` / `Conflicting`はread-only plan constructionでもfail-closedとする。`fetch`、build、install、upgrade、local buildは`Unsatisfied` / `Unknown`を含め、成功を証明できないconstraint resultをclone、fetch、source mutation、build、sudo、pacman、transaction開始前に拒否する。preflight successはtransaction successを意味しない。

<a id="compat-aur-status"></a>

## AUR status display summary

`-Ss`は軽いsearch / discovery表示として、AUR resultの状態tagを`[installed]`、`[out-of-date]`、`[orphaned]`の順に表示する。`-Si`はAUR metadataの`Maintainer`、`Installed`、`Orphaned`、`Out of Date`を表示する。repository packageの`-Si`はpacmanへ委譲し、AUR metadata表示と混ぜない。status表示はselectionやbuild executionを開始しない。

<a id="compat-split-package"></a>

## Patch customization（Experimental）

`add-patch <directory> <patch-directory> <patch-file>...`、`update-patch`の同形、
`del-patch <directory> <package-base>`をclosed grammarとして公開する。
`list-patch` / `list-patch --details`で保存recordを一覧する。Normalはassociationの概要、Detailedは
保存順のfile名・expected digest・schema versionを追加し、外部materialのopen・存在確認・再hashはしない。
local v1とAUR専用v2を混在でき、AUR sourceのnetwork / 存在確認も行わない。
AUR登録・更新は既存resolved source authorityを受けるinternal APIを使う。通常review済みAURの
root PKGBUILDまたは既存top-level *.installのcontent editは、
existing Proceed acceptance後に別の `Save this edit as patch customization? [y/N]` から明示保存できる。
No・empty・--noconfirm・non-TTYはpatch生成・公開・registry I/Oなしでsame accepted editを継続する。
Yes後だけdefaultなしのpatch directoryを入力し、command-start cwdからrelativeを解決する。
changed supported fileごとのstrict materialをPKGBUILD先頭・*.install lexical順で保存し、series全体のexact reproductionを確認する。
add/delete/rename/type/mode変更とnested fileはpersistent save対象外で、Yes時にfail closedする。
既存PKGBUILD-only recordはmigrationなしでread/applyできる。
safe existing user-owned directory、no-overwrite、register-only、expected generated digestのcommitまでの保持を要求する。
既存associationへのimplicit append/update/replace、future Apply同意への流用はない。Yes後failureはnonzero停止し、
公開済みmaterialを残してregistry未変更/uncertain、両commit後ならその完了factを保持する。
compatibility、official/local、Auto -S、targetless、dry-runへsaveを起動しない。
authoritative devel + Yesはhard stop、判断にはpre-editor upstream metadataを使う。
metadata評価には別の明示同意が必要で、今回のmanual-edit planは再構成しない。
exact lookupもregistry全体をstrictに読み、unknown identity / 不正recordをabsenceにしない。
不正recordはskipせず一覧全体を失敗させる。表示順とread契約は[patch contract](contracts/patch-customization.md)を正とする。
localでは`build --local --use-patches <directory> [V=K...]`が保存associationを明示選択する。
通常local buildはpatch storeを読まず、登録・選択・実行同意を分離する。
selectionのremote使用・誤配置・重複・attached value、`--edit` / `--dry-run`との併用はpre-logで拒否する。
`--use-preference`は従来どおりremote専用。lifecycleは余分なoperand / optionをmutation前に拒否する。
原本・patch後recipeのread-only previewとdefaultなしのmetadata評価確認を持ち、
`--noconfirm` / non-TTYは評価同意を代替しない。forgetは明示PackageBaseによってrecipe評価を避ける。
strict material取得後の同一owned bytesをfresh candidateへ適用し、postpatch metadataから既存buildへ渡す。
選択後のfailureにstock fallbackはない。詳細は[patch contract](contracts/patch-customization.md)を正とする。

### Upgrade-familyのAUR patch選択（Experimental）

actual `upgrade` / `upgrade-aur` / `upgrade-all`は、exact current AUR sourceとKnown PackageBaseの確定後に
保存associationをstrict lookupする。associationなしはpromptもmaterial取得もなくstockへ進む。
発見時はPackageBaseごとにdefault-No確認を行い、No・空入力・non-TTY・`--noconfirm`はmaterialを
open/read/hashせずstockへ進む。recordは変更しない。registry failureはabsenceへ丸めない。
Yesだけがdigest検証済みの同一owned bytesをfresh current upstream candidateへ適用し、fresh metadataから
batch planを作る。追加editor overlayは合成せず、upstream review・patch前後metadata評価・build確認を分離する。

custom recipeではdependencyを知るためにrecipe自体の準備が必要であるため、上記の一般的なpreflight-before-Git規則に
限定例外を設ける。query-level blockerは候補mutation前に判定し、explicit Yes後のrecipe-only clone/review/evaluationだけを
最終batch planより前に許す。`upgrade` / `upgrade-all`の登録sourceではsystem transactionより前に行う場合がある。
shared provider transaction・build・installは最終plan後、package transactionの既存順で実行する。
post-system installed/devel observationとOnlyIfUpdated判定は実行時に維持し、準備時のskip/build判定を流用しない。
fresh child集合外のrequired targetやenvironment drift、candidate変更、material/apply/metadata/plan/build/cleanup failureはhard stopであり、
stock fallback・automatic repair・先行transactionのrollbackは行わない。

既存no-overlay proofを持つauthoritative develとの組合せは非対応。forced intentと、ordinary version updateでも
未改変current upstream recipe・install policyからauthoritativeを選ぶ場合の双方をYesで停止する。
判定にpatch後overlayを使ってLegacyへ黙って降格しない。Noはstock authoritative経路を変更しない。
customized devel recipe/build/provenance supportは別follow-upである。

dry-runはstock planのread-only観測でありpatch storeを読まず、選択・candidate取得・評価へ進まない。
exact targetless `-Su` / `-Syu`、Auto `-S`、plain remote/local buildにはsaved patchの自動選択を追加しない。
plain reviewed AUR buildで#650のSave Yesを選んだ場合だけproducerがduplicate/registrationのregistryを利用する。
CLI grammar / completion / #362 preference selectionは変えない。

## Remote source-build PackageBase summary

PackageBaseはclone / fetch / build repositoryの単位であり、package nameはinstall targetである。official repositoryでは、requested childとPackageBaseの対応をconfigured repository順のstrict libalpm exact snapshotから取得する。`Present`だけをrepository sourceとして採用し、confirmed `NotFound`だけをAUR fallbackへ渡す。query / config / metadata failureをabsenceへflattenせず停止し、requested name、filename、URL、artifact pathからPackageBaseを推測しない。

`deps` / `plan` / `fetch` / `-G` / `-Gp`はPackageBaseとrequested packageの違いを表示・取得のidentityとして保持するだけで、splitであることだけを理由にincomplete扱いしたり全artifactをinstallしたりしない。build / install routeはsource-build upper projectionが確定したrequired childとartifact metadata identityがexactly one一致する場合だけselected childを渡し、sibling / debug outputを暗黙にinstallしない。official repositoryのstandalone / registered routeではrequested `Explicit` childだけをinstallし、全unselected sibling / debugをresultへ保持する。詳細なselection、transaction、partial completionは[PackageBase contract](contracts/packagebase-child-selection.md)を参照する。

<a id="compat-contract-summary"></a>

## Production contract summary

各contract本文の日本語がnormative source of truthである。ここでは利用者がroute差分を判断するための要約だけを示す。

| Behavior / safety contract | User-visible compatibility summary | Normative contract |
| --- | --- | --- |
| common source-aware identity | package child、PackageBase、source、revision、release、architectureを別fieldで保持するinternal foundation。既存routeを置換せず、incomplete evidenceをcomplete identityへ推測しない | [source-aware package identity](contracts/source-package-identity.md) |
| reviewed AUR source state | AUR PackageBaseごとに受諾済みexact revisionとその由来を保持し、previous reviewed revisionからexact targetまでをreviewする。skipではstateを進めず、accepted targetだけをpinned build authorityにする | [reviewed AUR source state](contracts/reviewed-source-state.md) |
| trusted Git remote revision observer | authority-approved sourceだけを受けるHTTPS Git read-only observer foundation。default HEAD / exact branchとstrict SHA-1 / SHA-256 resultに限定し、7-B coordinatorだけがproduction comparisonに使用 | [trusted Git remote revision observer](contracts/git-remote-revision-observer.md) |
| PackageBase / child selection | PackageBase単位でbuildするが、installするのはsource-build upper projectionが要求しmetadata identityで選択したchildだけ。sibling / debugは暗黙installしない | [PackageBase / required-child selection](contracts/packagebase-child-selection.md) |
| separated source-build `--rmdeps` | remote AUR buildだけ明示承認・fresh再検証後のexact cleanupをsupport。他のsource routeは拒否。pacman-onlyではMoguetが消費するが作用させず、pacmanへ転送しない | [source-build `--rmdeps`](contracts/source-build-rmdeps.md) |
| XDG cache cutover | trusted root、filesystem identity、symlink、root escape、legacy cache非変更を守る。implementation moduleは固定しない | [XDG cache safety](contracts/xdg-cache-safety.md) |
| source-build preference | `${XDG_CONFIG_HOME:-$HOME/.config}/moguet/source-build.d/`をreader / writer共通のauthorityとする。legacy storeへfallbackしない | [source-build preference XDG authority](contracts/source-build-preference-xdg.md) |
| interactive confirmation | `[Y/n]` / `[y/N]` / `[y/n]`、fixed yes / no / cancel token、non-TTY / `--noconfirm` gate、Declined / Cancelled / failure、route-owned exit、non-rollbackを統一する | [interactive confirmation](contracts/interactive-confirmation.md) |
| ambiguous provider | exact / unique provider以外は候補順で選ばず、interactive TTYの明示selectionだけを受け付ける。non-TTY / `--noconfirm`は停止 | [ambiguous provider selection](contracts/ambiguous-provider-selection.md) |
| root package selection | `-S --select`だけが対話root selection。`-Ss`は非対話search。候補が1件でもdefault選択せず、source identityを保持する | [root package selection](contracts/root-package-selection.md) |
| local PKGBUILD | `build --local <directory>`を明示入口とし、local treeをAUR rootへfallbackせず、metadata / source identity / artifactをfail closedで検証するproduction接続済みroute | [local PKGBUILD](contracts/local-pkgbuild.md) |

<a id="compat-reviewed-source-state"></a>

## Reviewed AUR source state compatibility

AUR Git source-buildでは、最後に受諾したcomplete commit OIDと受諾元をPackageBase単位で
XDG stateへ保持する。fetch / clone後にexact targetをpinし、reviewed continuationのreview、
acceptance、detached checkout、state publication、build continuationへ同じOIDを渡す。cache
checkoutのHEAD、branch、`origin/<branch>`等のmutable refをreview baselineやreviewed build
authorityとして再利用しない。

reviewed stateがない場合はempty treeからexact targetまでのinitial full review、valid baselineが
targetと異なる場合はprevious reviewed revisionからexact targetまでのupdate review、同じ場合は
通常prompt / rewriteなしのalready-reviewed continuationとなる。手動必須経路でpolicy由来の同一targetを
再利用するときはfull reviewを再提示し、今回の手動receiptをpinに結び付ける。baseline objectが利用不能ならcache HEADへ
fallbackせずfull rebaseline reviewを行う。current-schemaのinvalid / corrupted / source-mismatched
stateはreason付きfull rebind reviewを要求し、unsupported future schema、unsafe history、store /
observation failureはoverwriteせずfail closedとする。

review inventoryはAUR Git treeのtracked file全体であり、added / modified / deleted / renamed /
type-changedを保持する。root `PKGBUILD`とtop-level `*.install`をreview-sensitiveとして強調するが、
patch、service unit、helper script、config / local source、binary / non-text change等をextensionで除外
しない。`.SRCINFO`はgenerated metadataとして表示に残すが、source-review authorityにはしない。

review表示とacceptanceは別eventである。手動受諾ではdefaultなしのinteractive promptへ明示入力した`y` /
`yes`だけがstate advancementを許可する。対応する通常のforward updateでは、明示的に選択したpolicyでも
受諾できる。全reviewと対象・由来の通知をそれぞれflushした後、入力を読まずにreceiptを発行する。
初回/full、divergence、rebaseline/rebind、authoritative develは手動必須である。policy受諾は人間による明示reviewを証明しない。
通常の AUR レシピの手動確認で n を選ぶと、受諾履歴は更新されません。
自動受諾が有効な初回でも、ビルドと導入に進む場合があります。
処理を止めるには q、quit、cancel のいずれかを入力してください。対話中の EOF も取消です。
公式パッケージの更新など、すでに完了した処理は取り消されません。

Git 追跡の初期登録を開始するか尋ねられたとき [y/N] に n を選ぶと、その PackageBase の
初期登録を見送ります。独立した更新は続行できます。同じベースに通常更新の対象もある場合、
その更新は未試行となり、終了値は非 0 です。開始後の必須レビュー [y/n] で n を選ぶと、
ビルドせずに後続の処理も停止します。

policyがOFFなら、`--nodiff`、review decline、safe default No、
`--noconfirm`、non-TTYはreviewed authorityを作らず、compatibility buildを継続し得る場合もstateを
進めない。q-family、EOF、input failure、materialization / presentation failure、manual inspection
required、review-sensitive source unrenderable等のstop outcomeではbuildへ進まない。unsafe / future /
inconsistent stateをcompatibility routeで迂回しない。

`--auto-accept-upstream` / `--no-auto-accept-upstream`は当回だけschema version 1のstrict TOML boolean
`[review] auto_accept_upstream = false`を上書きする。対応はremote build、target付きAuto / `--aur` /
`--select` install、登録済みAUR upgrade、`upgrade-aur` / `upgrade-all`、targetなしのexact Auto `-Su` /
`-Syu`の適格なcanonical AUR itemとその依存に限る。対象外operationへの明示flagは正負ともusage error。
config ONだけなら対象外operationは実行できる。対応invocationで有効なときはdiff skip、`--noconfirm`、
non-TTYを副作用前に拒否する。config skipには`--diff`、config opt-inの当回解除には負のflagを使う。

**旧版へ戻すとき**はconfigから`auto_accept_upstream`を行ごと外す。`false`でも旧parserには未知keyである。
正常な手動v1履歴はそのまま利用できる。policy受諾後のv2を旧readerは拒否する。policy未使用でも、
版不明の後続tipを警告後に明示手動復旧するとv2/manualになり得る。OFFへの変更はschemaを戻さない。
元のgeneration chainは保全し、対応binaryで継続する。旧版が必須ならそのinvocation専用の別の安全な私有
`XDG_STATE_HOME`を選び、真にstateのない状態からfull manual reviewと必要なdevel baselineを確立し直す。
既存stateの削除・手編集・generation chainの部分コピーは復旧手順に含めない。

compatibility-only buildはreviewed authorityを持たず、legacy checkout continuationをreview済みまたは
pinned reviewed buildとして表示しない。この経路からreviewed revision provenanceやstate publicationを
作らない。

state publicationはreview開始時のexact record identityとraw contentsをguardにするCAS semanticsを
持つ。並行processが別targetへ進めたstateをstale writerが上書きせず、same exact targetだけを
idempotent successとして扱う。acceptance後もexact checkout、editor boundary、既存preflightを
完了してからmakepkg前にpublishする。正常にpublishしたreviewed revisionは、後続build / install /
cleanup failureでrollbackしない。reviewed、built、installed outcomeは別々に表示する。

`--edit` / `--noedit`と`review.pkgbuild`はinvocation-localなPKGBUILD / detected top-level
`*.install` editor policyであり、upstream reviewed-source acceptanceではない。editor changeは
reviewed exact commit上のoverlayとしてcurrent buildにだけ作用し、persistent reviewed revision、
将来invocationのpatch、generic source identityへ昇格しない。

Issue #411より前から存在するAUR cacheにmanual migrationは不要である。reviewed stateが本当に
存在しない状態だけをnormalな`Missing`として扱い、最初に対象となるPackageBaseを一度full review
する。legacy checkout HEAD、branch、remote ref、artifactからreviewed revisionを捏造しない。
Invalid / Corrupted / SourceMismatch / UnsupportedFutureやunsafe stateをMissingへ丸めない。

official repository source-buildとlocal PKGBUILD routeはreviewed-source stateをread / writeしない。
official routeはconfigured repository / libalpm snapshot、local routeはuser-owned filesystem /
content provenanceをそれぞれ維持する。詳細は
[reviewed AUR source state contract](contracts/reviewed-source-state.md)を正本とする。

<a id="compat-common-source-identity"></a>

## Common source-aware identity compatibility

Issue #355のcommon identityはinternal foundationであり、それ自体はpublic CLIやproduction selection / build / install semanticsを変更しない。package child、PackageBase、repository / AUR / local source、source location、source revision、package release、architectureを別fieldで保持し、package名またはderived string keyへflattenしない。

Issue #355のgeneric current repository / AUR modelはexact source commitを保持しないためrevisionは`Unknown`であり、known commitとして推測しない。Issue #411のreviewed-source lifecycleはAUR review / build用のexact OIDを別のpersistent / capability authorityとして保持するが、そのOIDをgeneric `source_package_identity_projection`へ注入して`Known`へ昇格させない。generic source identity projectionとreviewed-source persistent / build authorityは同じものではない。current local routeはGit repositoryをauthorityにせずfilesystem / content provenanceを使うためrevisionは`Inapplicable`である。`Unknown`、`Absent`、`Unavailable`、`Inapplicable`をknown matchやabsenceへ丸めない。

repository root candidateはPackageBaseを保持しない。actual artifactはarchive内のPackageBase / architectureをread-only libalpm metadataとして保持するが、source / revisionは保持しない。internal read-only adapterはactual child / version / PackageBase / architectureと既存typed contextをexactに相関できる場合だけcomplete common identityを返し、`Missing` / `Malformed` / `Unavailable`なactual metadataをupper contextで補完しない。filename、package name、URL leaf、canonical source keyから不足fieldを逆算しない。PackageBaseを持たないrepository root、source contextを持たないartifact、installed-only dependency等はtyped failureであり、partial identityを公開しない。

internal compatibility evaluatorはsource、PackageBase、child、revision、release、architectureをdimension別に判定し、`ExactMatch`、`SamePackageChild`、`SamePackageBase`、`Incompatible`、`Indeterminate`を区別する。structurally equalな`Unknown` / `Absent` / `Unavailable` / `Inapplicable`も`ExactMatch`へ昇格しない。

read-only projectionの一部はIssue #485のinternal production pathに限定接続されている。`project_dependency_source_package_identity()`は`SourceArtifactInstall`のtrusted bindingとinvocation-owned cleanup correlation / evidenceに、`project_artifact_source_package_identity()`はtrusted bindingのartifact整合とreceipt evidenceに利用される。このprojectionは既存のtrusted ownerへtyped identity / correlation evidenceを渡すだけであり、source-build routing、artifact identity、`SourceArtifactInstall` trusted transport、invocation-owned cleanupのauthorityをcommon modelへ移さず、既存routeを置換しない。

generic compatibility evaluatorは引き続きpublic production workflow / routing decisionへ未接続である。generic revision authorityやgeneric compatibility-driven routingはcurrent featureではなく、generic profile abstractionはcurrent requirementとして採用していない。実装済みpatch customizationは別のselection / consent / acquisition authorityに従う。詳細なstate、equality、compatibility、projection contractは[source-aware package identity contract](contracts/source-package-identity.md)を正本とする。

<a id="compat-packagebase-child-selection"></a>

## PackageBase / required-child compatibility

PackageBaseはrepository / build / workspace / package transactionの単位、required childはinstall-selectionの単位である。1 PackageBaseを1 fresh workspaceで1回buildし、`makepkg --packagelist`のexpected aggregateとbuild後package metadata identityを照合する。required childがexactly one選択できない場合、filename、先頭artifact、PackageBase名、`--noconfirm`で補わずfail closedする。

remote source-buildのcurrent route matrixは次である。

| Route | PackageBase lifecycle / preparation |
| --- | --- |
| standalone repository | `PackageBaseSet` |
| registered repository | `OnlyIfUpdated` preparation後の`PackageBaseSet` |
| sync repository | `SingularCompatibility` + existing `--needed` |
| registered AUR | `SingularCompatibility` + existing provider / split guard |

official repositoryのrequested child / PackageBase authorityはstrict libalpm exact snapshotである。confirmed `NotFound`だけがAUR fallbackを許し、metadata query / config / malformed identityは停止する。standalone / registered repository routeはsingle / multiple outputに関係なくrequested `Explicit` childだけをinstallし、sibling / debug artifactはunselectedかつnot installedとして保持する。sync / registered AUR routeの既存capabilityを、このSet対応から推測して拡張しない。

selected childだけがinstall input、install reason、installed / skipped-as-needed outcome、target attributionを持つ。unselected sibling / debug artifactはresult dataとして保持する。transaction failureでchild successを推測せず、cleanup failureはcompleted childを保持するpartial successとして扱う。詳細は[contract](contracts/packagebase-child-selection.md)を参照する。

<a id="compat-rmdeps"></a>

## `--rmdeps` compatibility

`--rmdeps`はMoguet-owned global optionであり、pacmanへforwardしない。
remote `build <AUR package> --rmdeps`に限り、build前baselineから今回のbuild / check dependency候補を収集し、
root artifact installを含むfull success後にexact previewとexplicit `[y/N]`（default No）を提示する。
Yes後もfresh identity / reason / policy / HoldPkg / runtime consumer revalidationを通し、safe Ready subsetだけを
1回の`pacman -R --noconfirm --`へ渡す。内部`--noconfirm`は二重prompt抑止であり、user optionの自動承認ではない。
pre-existing / Explicit / Unknown / protected / still-requiredを削除せず、`-Qdt`やbroad autoremoveを行わない。

未指定の通常buildではcleanup専用のbaseline / candidate / interaction / query / removalを起動しない。
NoCandidates / Declined / Cancelled / NoCandidatesReadyはbuild成功とexit 0を保持する。
Blocked / InteractionUnavailable / RemovalFailedはbuild成功をtyped resultに保持したままcommand exit 1。
user `--noconfirm`とnon-TTYはInteractionUnavailableとなりremove 0。`--dry-run`もcleanup mutation 0。

| Route | `--rmdeps` contract |
| --- | --- |
| remote `build <AUR package>` | 明示要求時だけ上記cleanupをsupport |
| repository `build <package>` | exact source解決後、build/install mutation前にreject |
| local `build --local` | local root inspection前のrejectを維持 |
| source sync / `-S --aur` / separated lower lifecycle | 既存preflight rejectを維持 |
| `upgrade-aur` / `upgrade-all` | query / mutation前のrejectを維持 |
| registered `upgrade`にvalid source targetあり | source / system mutation前にreject |
| registered `upgrade`にsource targetなし、その他pacman-only compatible route | consumeしてno-op、pacmanへforwardしない |

詳細なauthority、失敗時のresult / reportingは[専用contract](contracts/source-build-rmdeps.md)を正本とする。

<a id="compat-xdg-cache-safety"></a>

## XDG cache compatibility

cacheのdestructive operationはtrusted root内へ限定し、symlink / root escapeをfollowせず、identity replacement、ownership不明、preflight不足をfail closedとする。cache cleanupは全targetのpreflight前に開始しない。legacy cacheを自動read / migrate / modify / deleteしない。Git executionも親processの危険なroutingやconfig environmentを暗黙継承しない。

source-buildは既存cacheのremote不一致、directoryでないentry、`.git`欠落を検出すると、entryを保持して
non-zeroで停止する。自動削除・recloneで同じ操作を続けない。正常な既存cacheの更新、欠落時のfresh clone、
今回新規作成したentryの取得失敗時の安全なrollbackは維持する。

このsectionはuser-visibleな安全要約であり、filesystem identity、rollback、implementation proportionalityの正本は[XDG cache safety contract](contracts/xdg-cache-safety.md)である。

v2.8.0では、trusted cache recursive cleanupの作業FDをentry総数ではなくtree depthに応じた量へ制限する。
preflightからconsumeまでのfilesystem object generationを安全に証明できないtargetは、filesystem / kernelの
capability不足も含めて拒否する。従来の小さいcacheでの成功を、当該runtimeでの継続的なcleanup対応とは扱わない。
全targetの事前検証とpacman / confirmationの順序は維持する。cooperative leaseは対象subtreeの検証・削除中に
保持し、全targetをcommand終了まで予約しない。途中で対象がbusyになった場合もskipせずincomplete / non-zeroで停止し、
既に削除したcacheは復元しない。

<a id="compat-source-preference-xdg"></a>

## Source-build preference authority compatibility

canonical rootは次である。

```text
${XDG_CONFIG_HOME:-$HOME/.config}/moguet/source-build.d/<package-name>
```

unset / emptyの`XDG_CONFIG_HOME`は`$HOME/.config`へfallbackし、明示値はabsoluteかつ安全で既存base directoryでなければfail closedとする。root実行時もroot自身のXDG contextを使い、`SUDO_USER`から別userを推測しない。add / editとremote `build --save-preference`の成功後publicationが必要なdirectoryをsafe creation boundary経由で作成し、read / list / plain build / upgrade / missing delete / revertはdirectoryを作成しない。

`build <pkg> V=K... --save-preference`はexplicit ordered assignmentsだけをbuild/install lifecycle成功後に
新規preferenceへ昇格する。assignmentが0件、`--use-preference` / `--dry-run`との併用、local buildを
mutation前に拒否する。既存entryはbuild前に停止して`edit-src`を案内し、publicationでも既存entryを
上書きしない。optional `--rmdeps` cleanupだけのfailureでは保存可能だが終了codeは失敗のままである。
plain build / `--noconfirm`は保存を意味せず、recipe editのpatch保存同意とは別のauthorityである。
保存時だけ、既存parserをoracleとしてenvironment全体のlength/key/value/orderのexact round-tripを要求し、
表現不能な値はbuild前に拒否する。preflightで確定したowned bytesをそのまま公開し、既存parser/formatと
plain one-offのvalue contractは変更しない。

explicit `upgrade` / `upgrade-aur` / `upgrade-all`とsource-aware buildはこのauthorityをStrictに
扱う。exact target-less `-Syu`のactual / dry-runはnormal AUR routeのIgnore policyを使い、
directory snapshot、strict read、PackageBase fallback read、preference-derived environment適用を
すべて行わない。preference read failureをconsumeしてmissingへ変換することもしない。

`/etc/jpacker`と`/etc/moguet`をruntimeで作成・参照せず、legacy storeへのfallback、merge、自動copy / rewrite / deleteを行わない。source preference filesystem操作はsudoを使わず、revert後のpacman transactionのsudoとは分離する。詳細は[source-build preference contract](contracts/source-build-preference-xdg.md)を参照する。

<a id="compat-ambiguous-provider"></a>

## Dependency provider compatibility

選択したproviderから新たな曖昧な依存が見つかると、対話時は候補が揃った要求について
追加で質問し、既存の選択も再取得した候補と照合します。取消後は再探索しません。
1回の依存解決で再計画は最大32回で、未解決のまま実行することはありません。

official exact、AUR exact、unique providerを先に扱い、複数providerはambiguousとして扱う。候補identityはsource kind、package、repositoryまたはPackageBase、provided dependency、available constraint metadataを保持する。interactive TTYでは同一sourceの候補について番号1件、ASCII空白・comma区切りの複数番号、inclusive range、`^N` / `^N-M`の除外を受け付ける。provider promptで独立した `a` / `all` はASCIIの大文字小文字を区別せず、未インストールの候補も含め表示中の全候補を `1-N` と同じ順序で選ぶ。includeからexcludeを引き、exclude-onlyは全候補から引く。`all,^2` のように全選択にも除外を適用する。重複を除き候補順に正規化し、invalid lineと空resultは取消にせずatomicに再入力する。defaultは設けない。

non-TTY、`--noconfirm`、cancel、EOFではpromptや自動選択を開始しない。choiceはinvocation-localであり、config / cacheへ保存しない。selected repository providerはexact `repository/package`のofficial dependency、selected AUR providerはPackageBase build unitとして扱う。selectionとstatic preflight前にclone、build、pacman、sudoを開始しない。詳細は[ambiguous provider contract](contracts/ambiguous-provider-selection.md)を参照する。

constraint resultはcandidateのfilter、sort、番号、default、recommend、auto-selection、choice reuseを変更しない。`Unsatisfied` / `Unknown`はprompt上のpresentation-only warningであり、`Invalid` / `Conflicting`だけをprompt前にfail-closedとする。constraintによるrepository / AUR / local source fallbackは行わない。provider metadata refresh後はcurrent matching capabilityで再評価し、古いprovided version / resultを再利用しない。

legacy SONAME v1の保守的な認識形をtyped provider capabilityが申告する場合、Normal candidate行にはlocalizedな`[SONAME: 32-bit]` / `[SONAME: 64-bit]`を`[provides: ...]`と併記し、Detailedには同じ判定の`soname-class=...`を追加する。これは実ELFの検査結果やrequesting ABIではなく、判定不能なら無注記とする。package arch、package名、repository名、installed stateをclass推測に使わず、candidate集合・順序・番号を変えない。classでのfilterやprovider familyのsilent reuseも行わない。詳細は[ambiguous provider contract](contracts/ambiguous-provider-selection.md)を参照する。

interactive candidate listには、read-only local package databaseにcandidateの`package_name`と同名packageがある場合だけlocalizedな`[installed]`を末尾へ付ける。authoritativeなabsenceはsuffixなし、configuration / local DB / query / malformed metadata failureはlocalizedな`[installed state unknown]`と別warningで表示する。これはname-only observationであり、source provenance、PackageBase、version / constraint、install reasonを証明しない。state表示はcandidate identity、順序、番号、選択、choice reuse、BuildPlan、routingを変更せず、non-TTY、`--noconfirm`、candidate数1以下、reuse、cancelled dependencyではlookupを開始しない。

<a id="compat-root-package-selection"></a>

## Root package selection compatibility

正式入口は`moguet -S --select [--needed] <query>`であり、`-Ss`は非対話search / presentationのままである。repository / AUR candidateはsource identityを保持し、同名packageでもsourceが違えば別候補とする。official searchはread-only libalpm metadata、AUR searchはtyped AUR responseをauthorityとし、pacmanのhuman-readable search outputをparseしない。

interactive stdinで番号、ASCII空白・comma区切りの複数番号、inclusive range、`^N` / `^N-M`の除外、表示済みofficial groupの`@group` selectorを扱う。`1,3`と`1-2,4`はvalidなpublic syntaxとなる。includeからexcludeを引き、exclude-onlyは全候補から引く。groupはroot側でincludeへ展開してからexcludeを適用する。除外後の空集合と空comma fieldはinvalidでありcancelではない。empty、cancel、EOF、non-TTY、`--noconfirm`はnon-zeroで停止し、invalid lineはatomically retryする。selection、identity validation、全static preflightが終わるまでpacman、sudo、clone、build、install、cache / workspace mutationを開始しない。selected repository rootとAUR rootは明示routeへprojectし、package nameからsourceを再推定しない。共通numeric grammarは#631 Slice 2でroot、Slice 5でproviderのpublic選択へ接続した。root固有の`@group` selectorはproviderには適用しない。詳細は[root package selection contract](contracts/root-package-selection.md)を参照する。

<a id="compat-local-pkgbuild"></a>

## Local PKGBUILD compatibility（production接続済み）

正式入口は`moguet build --local [--use-patches] <directory> [V=K...]`であり、`build <pkg>`はremote package routeとして維持する。local PKGBUILD routeはproduction CLIへ接続済みである。local directory、root `PKGBUILD`、`.SRCINFO`のfilesystem identity、owner、mode、containmentをdescriptor-firstで検証し、unsafe stateはfail closedとする。local rootをAUR RPCへqueryせず、metadata failureをAUR absenceやempty dependencyへfallbackしない。

safe `.SRCINFO`をread-only authorityの第一候補とし、missing / invalid / known-staleとPKGBUILD evaluationを区別する。`--noedit`はevaluation consentではなく、`--noconfirm`、non-TTY、cancel、EOFはevaluationを自動承認しない。local source treeをreset、clean、overwrite、deleteせず、local rootはExplicit、dependency artifactsはDependencyとして扱い、existing Explicitを降格しない。artifactはPackageBase / required-child contractへ接続する。Issue #271 Slice 2〜5でmetadata、dependency plan、source workspace、artifact / install、public surfaceを揃え、production CLIへ接続済みである。詳細なfilesystem、execution、cleanup contractは[local PKGBUILD contract](contracts/local-pkgbuild.md)を参照する。

<a id="compat-source-selection"></a>

## Package source selection policy

source selectionは排他的な3状態である。

- Auto: selector未指定時のdefault。既存の分類を維持する。
- AurOnly (`--aur`): root targetをAURへ限定し、officialへfallbackしない。
- RepoOnly (`--repo`): targetをofficial binary repositoryへ限定し、AUR / source-buildへfallbackしない。

exact target-less `-Syu`では、この一般selector taxonomyを専用semantic routeへ投影する。Autoは
repository + normal AURかつsaved preference Ignore、RepoOnlyはrepository-onlyかつfull compatible
pacman pass-throughである。AurOnlyはinvalidであり、`-Syu --aur`をAUR-only aliasとして追加しない。

`--aur`と`--repo`の同時指定はconflictとして、pacman、sudo、AUR RPC、git、makepkg、cache mutationより前に停止する。scope外のoperationでselectorを認識した場合も黙って無視しない。selectorはpacman option value待ち、`--`後のopaque operand、`--` markerより優先されず、通常位置のtokenだけを消費する。

## Package metadata compatibility probes

repository packageの分類はtyped exact metadataを使用し、confirmed `NotFound`だけをAUR fallback条件とする。
Auto `-Si`はmetadata failure対象をdiagnostic付きで失敗扱いにし、AURへ照会せず、後段pacman operandからも除外する。
独立targetの表示とqualified target、option value、operand順序、refresh barrierは維持する。

`revert`は対象ごとにrepository metadataを確認してからsource preferenceを削除する。metadata failure対象は
preferenceを保持し、binary reinstallへ含めず、最終non-zeroにする。独立成功targetの継続、grouped reinstall、
preference削除failure時の継続、pacman failureの診断優先順位を維持し、rollbackは追加しない。

AUR infoのinstalled表示はtyped local metadataを使い、成功時のyes / noを維持する。取得不能時は
`unavailable`とwarningを表示する。Auto searchの`[installed]`は正常なforeign inventoryへの所属だけで付け、
正常0件では省略する。inventory failureではpartial resultを採用せず、取得不能のwarningとともにannotationを省略する。
これらはoptional presentationであり、そのfailureだけではsearch / info本体の成功規則を変更しない。
AurOnly searchはこのmetadata queryを開始しない。表示用の継続policyをplanning / executionのabsence判定へ流用しない。

## pacman由来 operationのpass-through

MoguetがAUR / source-buildへ介入しない場合、次のoperationは基本的にpacmanへ委譲する。

- `-S`系（sourceへ分岐しない場合）
- `-R`系
- `-Q`系
- `-U`系
- `-D`系
- `-F`系
- `-T`系

`-Sc`は`sudo pacman -Sc`へ委譲し、Moguet build/cacheは削除しない。Moguetのbuild/cacheをcleanしたい場合は`clean`を使う。exact target-less `-Syu` / `-Su`だけは上記combined semantic routeまたは明示RepoOnly routeとしてinterceptする。`-Sy`、`-Syy`、alternate / separated modifier、target-bearing form等はcurrent delegated routingを維持する。`-Syu`からregistered source preferenceを走査・適用せず、source-awareな全体走査は明示的な`upgrade*` commandへ分離する。

read-only queryのpacman標準出力・標準エラーはできるだけ保ち、Moguetが主要なexternal commandを実行する場合はcommandを実行前に表示する。pacmanのtransaction ownerはpacman、source artifact build ownerはmakepkg、source repository retrieval ownerはgitである。

<a id="compat-pacman-options"></a>

## pacman / makepkg由来 option

pacmanへ直接委譲する経路では、Moguetが明示的に消費しないpacman-compatible optionをpacmanへ渡す。AUR / source-build経路では、pacman optionをそのままmakepkg optionとはみなさない。

### Moguet固有 option

- `--edit` / `--noedit`: PKGBUILD / detected top-level `.install`のinvocation-local editor prompt policyを選ぶ。upstream reviewed-source acceptanceではない。
既存の公式ソースの差分表示は任意です。表示を希望して失敗した場合は
reset、ビルド、導入の前に停止します。完了したfetchや先行のシステム更新は残ります。

- `--diff`: previous reviewed revisionからexact targetまでのreviewed source change、またはinitial / rebaseline full reviewのprompt policyを選ぶ。state advancementには別の手動受諾、または適格なforward updateへのpolicy受諾が必要である。
- `--nodiff`: reviewed source changeのreview / acceptance導線を省略し、reviewed stateを進めない。
- `--rebuild`: build-only makepkgの`-f`へ変換する。
- `--cleanbuild`: build-only makepkgの`-C`へ変換する。
- `--rmdeps`: remote AUR buildだけ明示cleanupをsupportし、他source routeは拒否、pacman-onlyでは消費してno-op。
- `--aur` / `--repo`: Moguetのsource selectorであり、pacman / makepkgへ渡さない。
- `--output-dir=DIR`: `-G`だけが消費するoperation-local export parentであり、configやpacman / makepkgへ渡さない。

### `--noconfirm`

pacman-onlyではpacmanへ、separated source-buildではbuild-only makepkgとtyped `sudo pacman -U`へ渡す。ただし、未解決依存、循環依存、ambiguous provider、root candidate、unknown / duplicate artifact identity、mixed install reason、conflicts / replaces、未指定のrebuild / cleanbuild、危険な削除 / reset、PKGBUILD evaluationを自動承認しない。

### `--needed`

pacman-onlyではordered pacman argvへ保持する。対応済み`-S`でsource routeが生じる場合は、build skipではなく検証済みartifactへ渡すtyped `pacman -U`のinstall-only policyとして1回だけ扱い、makepkgへ渡さない。selection、metadata、provider、artifact、safety guardは省略しない。

Auto combined `-Syu`ではinitially唯一対応するpacman semantic optionであり、repository phaseの
exact ordered argvへだけ保持する。later normal-AUR transactionへ`needed` policyを伝播しない。
RepoOnly `-Syu --repo`ではcompatible pacman pass-throughの一部としてrepository phaseへ保持する。

### AUR / source-buildで単純pass-throughできないoption

`--asdeps`、`--asexplicit`、`--ignore`、`--ignoregroup`、`--overwrite`、`--config`、`--dbpath`、`--root`、`--sysroot`、`--cachedir`、`--gpgdir`、`--hookdir`、`--logfile`、`--print-format`、`--nodeps` / `--assume-installed`、`--dbonly` / `--noscriptlet`、`--downloadonly`、`--print`は、source-buildで同じ意味を保てないため、対応範囲外ではmutation前に停止する。pacmanが見ているworldとMoguetのmetadata / installed state / cacheがずれるoptionを黙って変換しない。

### 値を取るoption

`--arch`、`--assume-installed`、`--cachedir`、`--color`、`--config`、`--dbpath`、`--gpgdir`、`--hookdir`、`--ignore`、`--ignoregroup`、`--logfile`、`--overwrite`、`--print-format`、`--root`、`--sysroot`、および`-b`、`-r`はvalueとの組として扱う。先頭operation内の短縮形にも適用し、値を次の引数から取る場合は生成する`--noconfirm`をその値の後に置く。option value待ちのtokenや`--`後のopaque operandをMoguet global optionとして再解釈しない。

## Exit code、partial completion、failure

- 通常のAUR検索ではHTTP非2xx、明示的なRPCエラー、空本文の候補を除外し、
  失敗した検索語ごとに標準出力へ警告します。正常な空配列には警告しません。
  他の語は検索を続け、公式検索の成功または正常なAUR候補があれば終了0です。
  refresh前の確認でこれらの応答失敗が分かった場合は権限要求前に停止します。
- AUR RPCの接続期限は10秒、接続時間を含む1要求全体の期限は30秒。低速でも受信が続いている応答が期限を超えた場合は通信失敗とし、受信途中の本文は使わない。検索語、バッチ、個別確認などで複数回要求する操作は合計30秒を超え得る。端末で応答待ちを中断するには `Ctrl+C` を使う。
- AUR更新照会で通信に失敗したバッチは全件を取得不能として扱い、後続バッチの照会を続ける。取得不能のパッケージは版比較・更新の対象にしない。正常な全件空の場合だけ個別確認し、その途中で通信に失敗した場合も同じバッチの途中結果を破棄する。正常な部分応答を補う追加照会は行わず、応答の構造・意味の違反では照会を停止する。
- pacmanへ直接委譲したcommandはpacmanの終了codeを返す。
- AURの単一package infoはquery failureと正常応答による不存在を区別する。transport / configuration / HTTP / 空応答 / parse / RPC errorはcallerへ例外として伝え、`-Si`のAurOnly / Autoやsource buildでpackage not foundへ変換しない。不存在とfailureはいずれも既存のnon-zero終了を維持する。`info_strict`の追加envelope検証とsearchのmatch policyは変更しない。
- exact target-less Auto `-Syu`はrepository + normal AUR aggregateのtyped resultを使い、complete successは0とする。independent devel `RequiresCheck`だけはwarning / attention付きsuccessを許すが、repository failure、required `RequiresCheck`を含むrepository完了後のAUR blocker / failure、inconsistent resultはnon-zeroとする。
- repository failureではAURをnot attemptedとして示す。repository完了後のAUR failureではrepository completionを隠さずpartial completionとして示し、rollbackを行わない。
- AUR install resultとcleanup failureをflattenせず、AUR `NoUpdates`だけをwhole-operation `NoOp`へ昇格しない。
- integrated searchはofficialまたはAURのmatchを表示できた場合に成功とするが、query failureをempty resultへflattenしない。
- `plan` / inspectionのwarningと、plan作成自体のfailureを区別する。
- build / install / cleanup、package transaction、source phaseのfailureはpartial completionとunattempted targetを保持し、successへ丸めない。
- 先行phaseの成功をautomatic rollbackや後続phaseの成功と解釈しない。

## Out of scope

この方針はpacman完全互換、provider choiceの永続化、arbitrary multiple-outputの全自動install、debug package default install、conflicts / replacesの自動解決、dependency solver強化、pacman database write、package verificationの独自再実装を宣言しない。詳細なproduction safety contractは[`docs/contracts/`](contracts/README.md)と[`decisions.md`](decisions.md)へ分離している。

## Authoritative devel update routes (#476 Slice 7-D)

normal AUR RPC version-newerを両policyで優先し、tracking ONのsame/olderだけを7-Bのtip-only P/I/R + remote assessmentで補完する。
GitRevision updateはpackage version増加と別basisであり、-Qua/unified planは架空のversion arrowを作らない。
ordinary -Syuのindependent RequiresCheck skip、required re-entry block、strict AUR routeのnonzeroを維持する。
Unknownはremote observation failureとしてbuildせず、RequiresCheckとは別reasonを保持する。
registered AUR OnlyIfUpdatedはONでは共通coreをversion-only shortcutより先に使い、RequiresCheckはdefault-Noの明示rebuild確認を要求する。
OFFでは既存`.SRCINFO`とsystem前後source baseline判定へ継続し、Git一致を捏造しない。
dry-runは同じcurrent query policyを使い、source/build/transaction/publicationを実行しない。
actual prior-phase後のfuture stateと同一とは主張しない。explicit reviewed buildだけが7-Cからbaselineをbootstrapできる。
詳細は[normal devel routes](contracts/devel-normal-routes.md)、identity・schema/migration・compatibility matrixは
[devel tracking](contracts/devel-tracking.md)を正とする。この対応範囲と安全境界を現行契約とする。

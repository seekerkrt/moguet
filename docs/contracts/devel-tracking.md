# Installed devel Git tracking contract

## 位置づけ

Issue #476で完成したauthority chainと、そのpublic compatibility / migration境界をまとめる。
Moguet v2.7.0で導入するauthoritative devel trackingの対応範囲と安全境界を定める。
各producerの詳細は下記の既存contractを正とし、新しいproof、store、transaction semanticsを定義しない。

## Public opt-in policy（Issue #673 / v2.12.0）

通常AUR更新の既定は`VersionOnly`（VCS/devel tracking OFF）とする。
VCS packageを更新対象から除外せず、installed full versionとAUR RPC Versionの比較を維持する。
`--devel` / `--no-devel`とuser configの`[updates] devel = true|false`で選び、
優先順位はexplicit CLI > user config > built-in false。config schemaは1を維持し、strict boolean
以外のstring/numberを拒否する。configを自動作成・書換えしない。

明示optionは値なし・同値反復可、ON/OFF conflictはusage error（exit 1）。対象はexact target-less
Auto `-Syu` / `-Su`、exact target-less `-Qua`、`upgrade` / `upgrade-aur` / `upgrade-all`。
5つのupdate routeでは既存dry-runにも対応するが、`-Qua --dry-run`には対応しない。
対応する`-Qua`はpacman tail/`--` markerなしで、既存Moguet `--details`/`--noconfirm`は利用できる。
既定のDBを照会します。対象、DBや設定の変更、追加の修飾子、終端記号は
DB照会やRPCの前に終了1で拒否します。単独の`-Qau`は追跡設定にかかわらず
版だけを比較します。`-Qu -a` などの分離形は引き続きpacmanに委譲します。
`--repo` / `--aur`併用、target-bearing form、alternate `-Qau`とその他delegated route、build、
inspection/source maintenance routeはOFF明示も含め副作用前に拒否する。help/versionは実際の
option occurrenceをconfig/XDG/logging初期化前に拒否する。pacman optionの値や`--`後の
opaque operandはpolicy optionではない。config trueだけでは対象外routeへtrackingを追加しない。
canonical option/route authorityは`source/cli_authority.hpp`とruntime scope validationにある。

`VersionOnly`はsuffix evidenceとVersion分類を保持し、tracking originは`DisabledByPolicy`。
package versionのsame/olderをGit `UpToDate`やrevision一致へ投影しない。ONでは従来の
P/I/R → remote → local recheckを追加する。RPC Version newerのprecedenceは両policyで維持する。
OFFはsource review、authoritative build proof、install binding、S6 publicationを無効化しない。
tracking policy自体はreview/bootstrap/build/installの承認ではなく、`--noconfirm`もbootstrapを承認しない。

## Authority chain

```text
#411 reviewed exact AUR recipe / typed pin
  → invocation-owned recipe / PKGDEST / BUILDDIR / SRCDEST
  → same-context evaluated source selection (4A0)
  → actual pre/post-build Git revision (S4)
  → actual dynamic-version artifact identity / archive + MTREE digest (S4)
  → exact selected-artifact Install / Upgrade receipt (S5)
  → fresh transaction-bound installed binding (S5)
  → InstalledDevelSourceBuildProof (S5)
  → persistent historical provenance (S6)
  → current provenance / installed / reviewed (P/I/R) revalidation (7-B)
  → #475 remote observation → P/I/R one-time recheck
  → typed Git revision assessment
  → normal route policy (7-D)
  → authoritative reviewed execution (7-C)
  → new S4 → S5 → S6 publication
```

図のevaluated sourceとbuild contextは独立inputではない。S3でpinからcontextを作り、prepare前の
`EvaluatedDevelSourceSelection`がsame-context initial evaluationとreviewed projection一致を証明して
実行状態を所有する（Issue #564 Slice 4A0）。S4は同じownerをresumeし、初回評価を繰り返さない。
このselection自身はexact root X取得やsubmodule対応を意味しない。4Aの[object-level closure foundation](pinned-submodule-closure.md)と
4B0の[別途明示closure review](pinned-submodule-closure-review.md)、4B1の[SourceReady workspace](pinned-submodule-workspace.md)を
4B2がinitial Missing bootstrapのcommon S4へ接続する。
[S4](evaluated-devel-source-build-proof.md)がactual build authority、
[S5 receipt/binding](exact-installed-artifact-binding.md)と[final proof](installed-devel-source-build-proof.md)が
実install authority、[S6](devel-build-provenance-publication.md)がhistorical publicationを所有する。
[assessment](devel-package-assessment.md)のsnapshotはbuild authorizationやleaseではない。
[normal execution](reviewed-devel-source-build-execution.md)はexecution時のtyped reviewed pinから始め、
planning remote OIDをactual built OIDへ注入しない。

## Identity invariants

| 区別するidentity / outcome | 意味と検証owner |
| --- | --- |
| installed version != AUR RPC Version | normal RPC version precedenceとGit basisを分離。`test-aur-devel-route` |
| reviewed recipe OID != upstream Git OID | #411はrecipe、S4はactual working source。`test-evaluated-devel-source-build` |
| remote observed OID != actual built OID | observationは後日のref、build proofは同一invocationの実source。S4と`test-devel-package-assessment` |
| pacman exit 0 != installed binding proof | exact receipt、Post anchor、fresh DBとgenerationが別途必要。`test-exact-installed-binding` |
| current installed snapshot != transaction proof | 7-Aはcurrent observation、S5はtransaction-bound proof。`test-current-installed-artifact-binding`、canonical negatives |
| persistent provenance != fresh current authority | tip-only P/I/Rを再確認し、history fallbackしない。`test-devel-package-assessment` |
| transaction success != publication success | install成功＋publication Failed/OutcomeUnknownをpartial nonzeroで保持。`test-normal-reviewed-devel-execution` |
| store generation != installed-record generation | publication順とpacman record replacementは別。`test-container-devel-publication` |
| Git revision different != semver/newer/descendant | 同じsource/object formatのOID equalityだけを比較。`test-devel-git-revision-comparison` |

値が偶然一致してもauthorityを代替できない。installed versionが変わらなくてもMTREE、raw DB digest、
opaque record generationのいずれかが変わればhistorical bindingは無効となる。
identical artifactのsame-version / same-second reinstallもgenerationで区別する。安定したgenerationを
証明できないfilesystem/runtimeではtimestampへfallbackせずfail closedする。
installed versionがAUR/.SRCINFOと等しくても、全P/I/R gatesが成立しremote OIDがactual built OIDと異なれば
`UpdateAvailable(GitRevision)`となる。

## Initial authoritative subset / compatibility

AUR、valid #411 exact reviewed pin、observed editor overlayなし、architecture-independentなone floating
HTTPS Git source、DefaultHead/exact Branchに限定する。ordinary #564 routeではsplit childrenを集合対応し、
selected child別のv1 provenanceを保持する。追加sourceはreviewed tracked regular local fileだけ。他VCS/transport、
arbitrary PKGBUILD shell proof、external history adoptionは含まない。

post-preparationの`--packagelist`とactual inventoryの集合を照合し、required subsetだけをinstallする。
makepkgのdebug設定による追加outputも対象外で、Moguetがdebug policyを暗黙に上書きすることはない。
deterministic positive fixtureはreviewed recipeに`options=('!debug')`を明示し、Archのglobal defaultへ依存しない。

| Route / state | Current behavior |
| --- | --- |
| normal RPC Version newer | Version precedence。Git queryなしで既存candidateを維持 |
| tracking OFF / VersionOnly | version比較のみ。tracking専用P/I/R・remote観測なし。Git revision未観測を維持 |
| valid Git same | UpToDate、automatic buildなし |
| valid Git different | GitRevision candidate。normal preflightとreviewed executionを通す |
| RequiresCheck | automatic buildなし。ordinary -Syu / -Suのindependent targetはwarning/skip。初回Missingの試行適格性を確認できる場合だけ明示bootstrapを提示。required relationとstrict routeはblock |
| Unknown | remote observation failureを保持、automatic buildなし／nonzero |
| Unsupported / unsupported devel source | automatic authoritative buildなし。suffixだけでVCSを確定しない。local proof不足はRequiresCheck |
| ordinary non-devel AUR | normal version policy。missing provenanceからGit baselineを生成しない |
| overlay / legacy source build | eligibleなauthoritative routeへ偽装しない。explicit supported legacy intentは既存route、publicationなし |
| registered AUR OnlyIfUpdated | ONはversion-only shortcutより先に共通current assessment。RequiresCheckはdefault-Noの明示rebuild確認、source reviewは別途必要。OFFは既存`.SRCINFO` / system前後baseline判定へ継続 |
| registered repository / local source | 既存source/version policy、#476 provenanceへ昇格しない |
| repo-only -Syu / standalone plan・deps | #476 Git query、build、publicationを追加しない |
| dry-run | normalと同じexplicit query policyのread-only observation。checkout、PKGBUILD評価、execution、publicationは0 |
| -Qua | VersionOnlyとGit観測済みのVersion/GitRevisionを区別。同version Git差分にfake version arrowを出さない |

表のGit same/different、RequiresCheck、Unknown等のassessmentはtracking ON時のもの。
OFFからそのGit状態を新たに主張しない。観測済みUnknown/Invalid/UnsupportedからOFFへsilent fallbackしない。

authoritative branch開始後にlegacyへfallbackしない。`--needed` skipをinstall済みとしてpublishしない。
unsupported needed/rmdeps/AsDeps/promotion intentをDefaultへ丸めず、既存install reason policyを守る。

ordinary Auto `-Syu` / `-Su`の自動Version候補は、one floating HTTPS Gitのsplit PackageBaseで
selected childが1件の場合にも、相関するordinary / Version intentから既存reviewed S4経路を選択できる。
recipeとsource closureの明示承認、complete output検証、selected childだけのS5/S6を要求する。
tracking OFF/ONはこのbuild authorityの代替ではない。upgrade-family / registered / explicit、複数selection、
multiple Gitや既存unsupported intentを拡張しない。詳細は[normal routes](devel-normal-routes.md#ordinary-version-split)を参照する。
route別の詳細は[normal route contract](devel-normal-routes.md)を参照する。

## Schema / migration decision

v2.11.0までの通常trackingと異なり、v2.12.0は既定でtrackingしないbehavior changeを含む。
従来相当のtrackingが必要なら`[updates] devel = true`、当回だけなら`--devel`、config ONの
当回解除には`--no-devel`を使う。古いbinaryは新sectionを未知設定として拒否する可能性があり、
downgrade時は利用者がconfigを手動確認する。このpolicy移行は既存provenanceの削除・修復・
migrationや履歴の消失を伴わない。v2.12.0限りのclassification判断は[versioning](../versioning.md)を正とする。

current [provenance store](devel-build-provenance-store.md)はschema v1 / 27 keysを維持する。
Slice 8でschema変更もmigration commandも追加しない。

```text
${XDG_STATE_HOME:-$HOME/.local/state}/moguet/devel-build-provenance/aur/<PackageBase>/
```

canonical AUR recipeのpolicy受諾とGit revisionのtrackingは別設定である。
`--auto-accept-upstream`でもauthoritative develとbootstrapは手動限定である。policy由来の同一recipe
recordがあればfull reviewを再提示し、今回の手動receiptを要求する。保存済みoriginの書換えは行わない。
Pはschema v1（27 keys）を維持し、実際のR generation/digest、選択child、対応するIとのbindingを照合する。
upstream application sourceの選択とclosureの確認は独立している。[Reviewed-source契約](reviewed-source-state.md)

Issue #411 reviewed-source stateとはnamespace、schema、CAS、publication timingが異なる。
serialized dataはhistorical evidenceであり、parser resultからlive proofをmintできない。
transaction token、FD、Post anchor、ALPM session、build-context lifetimeは永続化しない。

- known valid v1 recordはそのまま読むが、current authorityには必ずP/I/R revalidationを要求する。
- unknown/future schemaはfail closed。future versionを現行schemaとしてparse、downgrade、overwriteしない。
- corrupt/invalid/unsafe history、fork/gap/orphan、source mismatchをrepair/adoptしない。
- missing baselineはRequiresCheck（devel根拠なしならNotApplicable）。ordinary updaterは自動生成しない。
- #411、既存cache、AUR RPC、external helper履歴、installed snapshotからrecordを変換・昇格しない。
- 初回baselineは明示的にreviewした対応buildがS4→S5→S6を完了した場合だけ作る。
  `--noconfirm`、non-TTY、diff bypassはreview authorityを作らない。
- 有効tipの更新はexact predecessorのCASだけ。失敗後のretry/rebase、古いmatching recordへのfallbackはしない。

利用者によるstate fileの作成や編集は移行手順ではない。異常recordの自動修復やhistory adoptionは提供しない。
publication順がtransaction順と一致する保証はなく、後のcurrent readでinstalled bindingが合わなければ拒否する。

## Partial outcome / construction boundary

自動Version-basis AUR更新のinstall前guardはOFF/ONにかかわらずselected childごとのactual artifact
full versionをfresh installedより新しく、observed AUR RPC以上と要求する。epoch/pkgrelを含むlibalpm比較を
使い、RPCとの完全一致は要求しない。失敗はtyped `AutomaticAurVersionGuardFailure`として対象installを
NotAttemptedに保ち、S6を開始しない。GitRevision/bootstrap/explicit build/registered独自baseline rebuild/
非対象dependencyやsplit siblingへこのguardを転用しない。S4のactual artifact authorityと既存S5 binding、
S6 publicationは別の責務を維持し、観測からpacman transactionまでの完全atomicityは保証しない。
詳細なfailure/intent contractは[normal routes](devel-normal-routes.md#automatic-version-install-guard)を正とする。

install成功＋publication Failed、install成功＋publication OutcomeUnknown、cleanup Failed＋publication Complete、
publication後の表示projection allocation failureはlive S4/S5/S6 productとtyped factsを保持し、partial nonzeroを返す。
後続work itemはNotAttempted。retry、rollback claim、exception-only aggregateへの偽装は行わない。
元のproduct/contextは最後のownerまで生存する。

actual production objectsのdirect callerは次だけである。

| Protected producer | Sole caller |
| --- | --- |
| observe_git_remote_revision | 7-B devel_package_assessment |
| observe_current_installed_artifact_binding | 7-B devel_package_assessment |
| publish_installed_devel_source_build | 7-C reviewed_devel_source_build_execution |

normal routeはこれらを直接呼ばない。S5-A/G9、S5-B、S5-C、S6-B、S7-A、S7-B、S7-Cのcanonical
construction negativesと意味のあるcompiler diagnosticsを維持する。raw DTO、persistent decode、parser resultは
live proofのconstructorへ到達できない。test seamは専用CMake profileだけに閉じる。

## Acceptance evidence boundary

[VALIDATION](../validation.md)のfinal acceptanceを同一candidateで実行する。
deterministic normal route/partial acceptance、actual Git/makepkg/archive、loopback HTTPS、actual isolated pacman
transactionを区別して記録する。S5-only laneはpublicationなし、S6 laneはraw document SHA-256・27 keys・
exact predecessor chain・actual S4 OID / artifact / S5 bindingとのreadback一致を要求する。
public provider/AUR/local live acceptanceやrelease approvalをdeterministic seamから推定しない。

## Ordinary initial bootstrap (#553)

tracking ONのexact target-less ordinary `-Syu` / `-Su` Autoだけが、initial ProvenanceMissingの独立targetへdefault-Noの
bootstrap確認を提示できる。試行適格性はexact recipeとcurrent local observationsに結び付くread-only値であり、
review/build/install/publication proofではない。one Git rootとboundedなrecipe直下のrenameなしlocal inputsを候補にできる。
追加source fileのtracked/regular/exact bytesはfull review/S3/S4で証明する。old recipe cacheのclean/dirty/HEAD/originに依存せず、
Yes後はfresh private workspaceへexact observed recipeを取得し、取得失敗時もold cacheへfallbackしない。

Yes後にもfull source reviewを要求する。既存RをMissingへ偽装せず、exact observed predecessorをCASへ保持する。
reviewed exact recipe→S4→S5→S6を完了した場合だけ初回baselineが成立し、次回P/I/Rとsame remote OIDはUpToDate、
different OIDはGitRevision updateとなる。--noconfirm/non-TTY/--nodiff/config review Skipは承認ではない。

既存valid provenanceのfast pathと通常Version updateは維持する。invalid/corrupt/future/unsafeやstale bindingは
bootstrapでrepairしない。Rはbuild前に進み得るがPとは別であり、install failureはpartial effectを持ち得る。
S6 OutcomeUnknownではrecordが存在する可能性を保ち、baseline successとは報告せず、後続を停止する。
詳細なowner/interaction境界は[normal routes](devel-normal-routes.md)を正とする。

### Initial Missingのpinned closure integration（#564 Slice 4B2）

上記exact routeのtyped intentだけが、recipe full review/acceptance→exact S3→actual initial evaluation→
4A parent-pinned recursive closure→別途explicit closure review→SourceReady→native makepkg→common S4→S5→S6を通る。
root-onlyを含むこのbootstrap chainでは、recipe内容reviewとは別にexact upstream snapshotをbuild inputとして
使う明示承認を要求する。Slice 6ではremote/selector/root/tree、closure/inventory/bytes/submodule数、root tag数を
Normalで提示する。`--details`ではcomplete inventory metadata、submodule pin、root tagのfull name/raw OID/annotated peeled OID mappingも表示する。
いずれの表示でも内部のcomplete mappingを取得・保持・検証し、上流全blobの全文reviewは要求しない。binary/large blobの存在だけでは拒否しない。承認はsource-codeの
安全性保証ではなくsnapshot選択である。metadata/取得/workspaceの上限とidentity不整合の拒否は維持する。
通常のvalid provenanceやnon-devel経路にはこの承認を追加しない。

SourceReady whole ownerがsame selection/accepted root X/child pinsを保持する。prepared metadata/packagelist後と
post-buildにHEAD、gitlinks、exact `.gitmodules`、native metadata identityを再証明し、通常source contentの
合法的なprepare/build mutationを許可する。root workspace/private mirrorの全tag namespaceもaccepted mappingへ
再照合する。tag mappingはinvocation-localに限定し、root X不変のtag-only更新検出やprovenance schema変更は追加しない。phase-point proofでありcontinuous attestationではない。

root `ActualBuiltGitRevision == X`を既存producerで証明し、child pinsはinvocation-localな別evidenceとして保持する。
root treeのgitlinksがchild/nested pinsをtransitively固定するため、schema v1 / 27 keysは変更しない。
root X不変のchild remote-only advanceはUpToDate、root X→YはGitRevision updateという既存root trackingを維持する。

Slice 5はordinary split PackageBase authorityを接続する。Slice 6の
[代表topology fixture](../../tests/fixtures/devel-production-topologies.md)は実recipeのsource形状、binary/large asset、
submodule・DKMS packagingをdeterministicに確認する。live Cargo取得や全upstream application build、
汎用sandbox/network firewall/cache managerの保証には読み替えない。

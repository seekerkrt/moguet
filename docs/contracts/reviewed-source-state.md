# Reviewed AUR source state contract

## 文書の位置づけ

この文書は、AUR Git sourceについて、最後に受諾したexact revisionとその受諾元を
PackageBase単位で保持し、そのrevisionから次のbuild targetまでをreviewするproduction
contractである。規範上の正本は日本語本文である。

- Origin Issue: [#411](https://github.com/seekerkrt/moguet/issues/411)
- Historical parent roadmap (closed): [#344](https://github.com/seekerkrt/moguet/issues/344)
- Follow-up to: [#151](https://github.com/seekerkrt/moguet/issues/151)
- Related Issues: [#59](https://github.com/seekerkrt/moguet/issues/59)、[#355](https://github.com/seekerkrt/moguet/issues/355)、[#359](https://github.com/seekerkrt/moguet/issues/359)、[#363](https://github.com/seekerkrt/moguet/issues/363)
- Related contracts: [source-aware package identity](source-package-identity.md)、[interactive confirmation](interactive-confirmation.md)、[XDG cache safety](xdg-cache-safety.md)
- Related upper decisions: [decision 1](../decisions.md#decision-1)、[decision 2](../decisions.md#decision-2)、[decision 4](../decisions.md#decision-4)、[decision 5](../decisions.md#decision-5)、[decision 6](../decisions.md#decision-6)、[decision 7](../decisions.md#decision-7)

## Contract本文（日本語normative source of truth）

### Scopeとauthority

このcontractの対象は、canonical AUR Git remoteから取得するsource-buildだけである。
official repository source-buildと`build --local`のlocal PKGBUILD routeには、reviewed-source
stateを追加しない。

source lifecycleでは、少なくとも次を別authorityとして扱う。

```text
fetched revision
reviewed revision
built revision
installed revision
```

このcontractが所有するpersistent authorityは`reviewed revision`だけである。fetch、review
表示、build、installの成功だけからreviewed revisionを推測しない。built / installed stateを
reviewed stateへ昇格させず、後段のbuild / install結果をreview済みかどうかの証拠にしない。

### PackageBase単位とpersistent state

reviewed-source stateの単位はPackageBaseである。split packageのchildrenは同じAUR
PackageBase stateを共有し、childごとの重複recordを作らない。identityは少なくともsource kind
`Aur`、canonical Git remote、PackageBase、exact reviewed commitを保持する。package child、
cache path、checkout HEAD、branch、remote ref、`.SRCINFO`、artifact version、canonical source
key、URL leafから不足fieldを推測しない。

stateはcacheと分離したXDG state authorityに保存する。

```text
${XDG_STATE_HOME:-$HOME/.local/state}/moguet/reviewed-sources/aur/
```

cacheは再生成可能であり、cacheのcleanup、削除、recloneからreviewed-source stateを独立させる。
read-only lookupはstate directoryやrecordを作成しない。recordはcurrent schema、source identity、
complete Git object IDを検証し、unsafe file type、owner、mode、hardlink、symlink、lineage、I/O
failureを正常なabsenceへ丸めない。

### Lifecycle

exact target commitをpinした後、persistent observationとGit object availabilityから次を選ぶ。

| Observation | Review lifecycle | State publication |
| --- | --- | --- |
| stateなし（`Missing`） | empty treeからexact targetまでのinitial full review | explicit acceptance後に最初のrecordを作る |
| valid reviewed revision == exact target | 通常はalready reviewed。手動必須でpolicy由来ならfull reviewを再提示する | fresh readで既存recordを維持する |
| valid reviewed revision != exact target | previous reviewed revisionからexact targetまでのupdate review | 手動受諾、または適格なforward updateに対するpolicy受諾後にtargetへ進める |
| valid baseline objectがmissingまたはcommitではない | cache HEADへfallbackせず、empty treeからexact targetまでをfull rebaseline review | explicit rebaseline acceptance後だけ置換する |
| current-schema stateがinvalid / corrupted / source-mismatched | reviewed済みと推測せず、empty treeからexact targetまでをfull rebind / rebaseline review | reasonを保持したexplicit acceptance後だけ置換する |
| unsupported future schema、unsafe history、store failure、inconsistent observation | fail closed | overwriteしない |

update baselineがtargetのancestorでない場合も、cache HEADへfallbackしない。exact baseline treeと
exact target treeの差分を示し、history divergenceを明示して手動受諾を要求する。baseline unavailableのfallbackは
empty-tree full reviewであり、mutable checkoutの状態ではない。

`Invalid`、`Corrupted`、`SourceMismatch`、`UnsupportedFuture`を`Missing`へ丸めない。
current-schemaの異常stateはreasonを保持した明示full rebind reviewを要求する。future schema、
fork / gap等のunsafe history、authorityを証明できないstore stateはcompatibility buildへも
fallbackせず停止し、既存recordをdowngrade overwriteしない。

### Materialized reviewとreview-sensitive source

review eligibilityのauthorityはAUR Git treeのtracked file全体である。extension whitelistを
使わず、added、modified、deleted、renamed、type-changedを保持する。path、mode、object ID、
取得可能なsize、text / non-text classificationを表示し、binary、NUL-containing content、
Gitlink、mode-only changeを「変更なし」へ丸めない。

line-reviewable contentはexact Git blobからboundedにmaterializeし、text patchはstrict replayで
検証してからterminal-safeに表示する。raw Git path / patch / blob bytesをそのままterminalへ
流さない。完全なcontent reviewを表示できないnon-text sourceはmanual inspection requiredとし、
root `PKGBUILD`またはtop-level `*.install`のreview-sensitive contentを安全に表示できない場合は、
より強いfailureとしてacceptanceとbuildを停止する。

root `PKGBUILD`とtop-level `*.install`はreview-sensitive guidanceとして強調するが、これらだけを
review対象にしない。patch、service unit、sysusers / tmpfiles、helper script、local config / source、
その他のtracked fileもinventoryから除外しない。`.SRCINFO`はgenerated metadataとしてinventoryに
残すが、lower-priority表示とし、PKGBUILDやtracked sourceのreview authorityにはしない。

### 手動受諾と通常forward updateのpolicy受諾

reviewのmaterialize / 表示成功とacceptanceは別eventである。表示しただけではstateを進めない。
reviewed-source acceptance promptはdefaultを持たず、interactive TTYで利用者が明示的に入力した
`y` / `yes`だけが手動受諾のauthorityになる。generic confirmation result、default Yes、
`--noconfirm`、non-TTY inputをacceptanceへ昇格させない。

#### Policyの入力と対象

`--auto-accept-upstream` / `--no-auto-accept-upstream`は当回限定の値なしflagである。
優先順位は明示CLI > user configの`[review] auto_accept_upstream` > built-in false。
schema version 1でstrict TOML booleanだけを受理する。負のoverrideでもconfig全体を検証する。
同じflagの反復は可能。正負の併用は順不同でusage error、空値を含む値付きflagもusage errorとなる。
pacman required optionの値と`--`後のoperandはopaqueなデータとして扱う。認識したflagはpacman / makepkgへ転送しない。

| Invocation | Policy対象 |
| --- | --- |
| remote `build <pkg>`、対応するtarget付き`-S` Auto / `--aur` / `--select` install | AUR rootと既存のsource planが生成したcanonical AUR依存について、work itemごとに適格性を判定。official root単独ではAUR依存を探索しない。混在planも生成済みのAUR分だけが対象。単独invocationがofficialのみなら明示した正負flagを最初のpackage transaction前に拒否する |
| 登録済みsourceの`upgrade`、`upgrade-aur`、`upgrade-all`、targetなしのexact Auto `-Su` / `-Syu` | AUR分だけ。対象なしの合法な複合upgradeは受諾を生成せず成功できる |
| 対応invocationのcanonical AUR dependencyと既存cleanup経路 | 各AUR recipe自身のreviewに適用。依存選択やcleanupの実行承認は別 |
| official source-build、`build --local`とそのAUR依存、`--repo`、inspection、plan / deps / fetch / dry-run、`-Qua`等の情報取得、pacmanへの委譲、help/version、非対応構文 | 対象外。静的に非対応のinvocationへの明示flagは正負ともusage error。config ONだけなら既存の操作を続ける |

対応invocationのeffective ONにはinteractive stdin、diff表示、通常の確認が必要である。
non-TTY、`--noconfirm`、`--nodiff`またはeffective `review.diff = "skip"`は、log作成、clone、
複合upgradeのrepo phaseを含む最初のtransactionより前にexit 1とする。configのskipは`--diff`で上書きできる。
configによるONは`--no-auto-accept-upstream`で当回解除できる。CLIでONにした場合は正のflagを外す。

#### 受諾からpublicationまで

通常forward updateだけが対象である。検証済みbaselineはexact targetと異なり、targetのancestorであることを
Gitで確認する。exact targetのinventory・diff・review-sensitive content・警告の完全表示とflushが成功した後、
受諾元・PackageBase・exact revisionを通知してflushする。両方のflushに成功したときだけ、一回限りのpolicy
receiptを発行する。受諾の入力は読み取らない。publicationには同じinvocationとwork item、提示したexact target、
readiness、開始時のCAS predecessorを要求する。configのコピー、prepare/executeをまたぐ場合もidentityと由来を
維持し、別invocation、由来やrouteの差し替えを実行前に拒否する。

Initial/full、divergence、rebaseline/rebind、すべてのauthoritative develは手動受諾を要する。
manual-only経路で同一targetのpolicy由来recordに遭遇した場合は、full reviewを再提示し、今回の
手動receiptを要求する。同じtargetに対する既存recordのbytes、generation、digest、originは保持する。
通常のAlreadyは新規受諾や書込みを伴わない。保存済みoriginは過去の受諾元を表し、今回のreceiptを作らない。

Policy受諾は人間による明示reviewを証明しない。provider / root選択、editor、build-mode、patch適用・保存、
metadata評価、upstream application sourceとsubmodule closure、install / removalは各ownerの既存確認に従う。
ManualInspectionRequiredなど次の停止条件を維持する。

次の経路はreviewed stateをadvanceしない。

- `--nodiff`または`review.diff = "skip"`
- explicitなreview declineまたはsafe default No
- `--noconfirm`
- non-TTY input
- `q` / `quit` / `cancel`
- EOF、input failure
- materialization / presentation failure
- manual inspection requiredまたはreview-sensitive source unrenderable
- lifecycle / Git / checkout / state-store failure

通常の手動質問での明示的な辞退は、policy ONの初回でも履歴を進めず互換ビルドと導入を続け得る。
受諾が必須の経路では辞退しても互換ビルドへ移らない。取消は `q` / `quit` / `cancel` または対話中のEOF。
policyがOFFでcurrent compatibilityを維持できる明示skip、decline、safe No、`--noconfirm`、non-TTY経路は、
reviewed authorityを持たないcompatibility-only buildとして継続し得る。ただしstateは据え置く。
q-family、EOF、input failure、unsupported review、unsafe / future / inconsistent state等、operation
stopに分類された経路はbuildへ進まない。

#### Recordの版と旧reader

通常の手動受諾だけなら既存のv1形式で保存し、最初のpolicy受諾で該当PackageBaseだけv2へ進む。
v1のoriginはmanual。v2の `acceptance_origin` は `manual`、`policy_cli`、`policy_config` のいずれかで、
後続の手動更新もv2を維持する。検証済みchainで壊れた後続tipの版が判別不能な場合には、警告後の明示full
手動復旧でv2/manualを発行し得る。future / unsafe historyは復旧の対象外。旧readerはv2を拒否する。
既存のv1を一括移行せず、OFFへの変更でもrecordを書き戻さない。旧版でのconfigとstateの取り扱いは
[互換性契約](../compatibility.md#compat-reviewed-source-state)に従う。

### Initial devel tracking bootstrapのfull review

ordinary exact target-less `-Su` / `-Syu`の明示bootstrap intentは、通常のreview lifecycleとは別purposeで
full inventory reviewを要求する。valid reviewed stateが同一revisionでもAlreadyReviewedへ短絡せず、
異なるrevisionでも差分reviewだけにはしない。元のstore observationとexact CAS predecessorを保持し、
Missingへの偽装・削除・修復は行わない。bootstrapの開始確認と、このfull reviewの明示acceptanceは別である。
開始時のNoは見送り、開始後の必須受諾でのNoは失敗として停止する。いずれも先行した公式更新を保持する。
このpurposeはexisting valid provenanceのnormal updateやexplicit source-buildへ伝播しない。

### CAS publicationとstate advancement

publicationはreview開始時に読んだexact record identityとraw contentsをguardにするCAS semanticsを
持つ。別processが先に新しいstateをpublishした場合、stale writerはlast-writer-winsで上書きしない。
current stateが同じexact targetへ既に進んでいる場合だけ、先行writerのbytes・generation・digest・originを保持してidempotent same-target successとして扱い、
別target、future schema、unsafe history、観測不能なconflictをretry writeへ変えない。

acceptance tokenを得た直後にはpublishしない。exact targetのdetached checkout materialization、
checkout safety revalidation、editor boundary、build-mode confirmation等、makepkg前の既存preflightを
完了してからpublishする。publicationはmakepkg開始前に完了させ、definite failure、CAS conflict、
post-commit uncertaintyをreview成功へflattenしない。

正常にaccept / publishされたreviewed revisionは、後続のmakepkg、artifact validation、install、
cleanup failureによってrollbackしない。reviewed、built、installedは別authorityであり、結果表示も
それぞれを分ける。publication後にcheckout proofを失った場合はbuildを開始しないが、既にpublish
されたstateを「なかったこと」にしない。

### Exact pinned build authority

fetchまたはclone後にtarget refをcomplete Git commit OIDへresolveし、accepted / already-reviewed
continuationではreview projection、acceptance、exact checkout、state publication、build continuationへ
同じpinned targetを渡す。後段でbranch、`origin/<branch>`、checkout HEAD等のmutable refを再resolveして
reviewed build authorityにしない。

reviewed buildは、exact targetへdetached checkoutし、残留worktree / index stateを除去して、
PackageBase leaseとcheckout filesystem identityを保持する。makepkg開始直前とexternal command後にも
exact checkout / overlay proofを再検証する。mutable checkout HEAD、branch、remote ref、cache path
stringだけではbuild continuationを作らない。

このexact pinned ruleはreviewed-source authorityを持つcontinuationの契約である。明示skip / decline等で
維持するcompatibility-only buildはreviewed authorityを持たず、legacy checkout continuationを
「review済み」またはpinned reviewed buildへ昇格させない。compatibility routeからstate publicationや
reviewed upstream revision provenanceを作らない。

### build-only makepkgの完了とPackageBase lease

remoteのreviewed / compatibility両経路では、makepkg / PKGBUILDがbuild成功に必要なworkerを
同期してから終了する。guard付きbuild commandのdirect childをreapし、正常終了（exit 0）を
確定した時点から、Moguetは既存のcheckout・workspace再検証、artifact検証、install承認へ進む。
この後も常駐するdaemonを待たない。終了後に未登録workerがarchiveを生成・検査し続けるrecipeは
完了保証の対象外とし、PID、session、cwd、FDからworkspaceの安全性を推定しない。
観測したidentityやcontainmentの不一致は従来どおり停止する。

build中はcaller・supervisor・実行側が同じcheckout flockを保持する。正常なbuild後もtransactionの
ownerが元のleaseを保持し、install処理と明示的なworkspace cleanupが成功してから、同じ
open-file-description上の排他ロックを解放する。
daemonに同じopen-file-descriptionのFDが残っても、以後の同一PackageBaseの取得を妨げない。
direct childの失敗・signalではsupervisorが残存する子をreapし、元の結果を返す。
supervisor死亡・待機失敗・後続phaseの失敗では明示unlockを行わず、各ownerのcloseに委ねる。
この場合、残存processが継承したFDの寿命中は次回取得が拒否され得る。
Git mutator、editor、packagelistは従来の全child待機を維持する。

### Editor overlayの分離

`--edit` / `--noedit`と`review.pkgbuild`はPKGBUILD / detected top-level `*.install`を開く
invocation-local editor policyであり、upstream reviewed-source acceptanceではない。editor前後の
exact worktree projectionから変更の有無を観測し、変更がある場合はreviewed upstream commit上の
invocation-local overlayとしてbuild provenanceへ保持する。

editor overlayはupstream reviewed revisionと別authorityである。overlay bytesをpersistent
reviewed stateへ書かず、overlayをacceptance token、upstream commit、将来invocationのpatch、
またはgeneric source identityへ昇格させない。user-authored patchの保存・再適用は#59 / #359 /
Issue #363の別責務である。

### Legacy migration

Issue #411より前の利用者が持つ既存AUR cacheにはreviewed-source stateがない。この状態は異常では
なく、次のnormal lifecycleとして扱う。

```text
no reviewed state
  -> Missing
  -> InitialFullReview
```

legacy cacheのcheckout HEAD、branch、remote ref、file timestamp、build artifactからreviewed revisionを
捏造しない。legacy cacheを「既にreview済み」と推測せず、最初に対象となったAUR PackageBaseは
一度full reviewとexplicit acceptanceを必要とする。userによるstate file作成、cache変換、手動
migrationは不要である。

このnormal migration ruleは、本当にstateがない場合だけに適用する。invalid、corrupted、
source-mismatched、unsupported future、unsafe / inconsistent stateをMissingとして扱うmigrationは
行わない。

### Official repository / local routeのnon-scope

official repository source-buildはconfigured repository / libalpm snapshotのauthorityを維持し、
reviewed-source stateをread / writeしない。local PKGBUILD routeはuser-owned filesystem / content
provenanceとinvocation-owned snapshotをauthorityとし、偶然Git repositoryであってもreviewed-source
stateを作らない。これらのrouteをpackage nameやGit URLからAUR reviewed routeへ再分類しない。

### Issue #355 common identityとの関係

Issue #355のgeneric source-aware identity projectionと、Issue #411のreviewed-source persistent /
build authorityは別boundaryである。

```text
generic source identity projection
  !=
reviewed-source persistent/build authority
```

Issue #355のcurrent repository / AUR projectionは、projection元のgeneric modelがexact commitを保持しない
ため、revisionを引き続き`Unknown`とする。#411はlifecycle内でexact target OIDを取得し、既存の
`PackageBaseIdentity` / `SourceRevisionIdentity` valueをreviewed-source capabilityとして再利用するが、
そのOIDを`source_package_identity_projection`へ注入してgeneric projectionを`Known`へ昇格させない。

reviewed-source state、accepted target、pinned checkoutは、#355のpartial common identityを補完する
fallbackでも、generic compatibility evaluatorのsuccess tokenでもない。両boundaryは同じvalue型を
共有しても、取得元、lifetime、consumer、authorizationを混在させない。

## Non-scope / implementationを固定しない範囲

- user-authored PKGBUILD patchの保存・再適用、patch conflictの自動解決。
- arbitrary source codeのsemantic analysis、malware detection、maintainer trust score。
- reviewed revisionからのautomatic rollback、build / install history database。
- review skipの全面禁止、cross-package atomic transaction。
- state recordのC++ class名、internal capability名、renderer layout、Git command列を恒久固定すること。

## Compatibility

利用者向けのworkflow、option、migration、route差分は、
[`compatibility.md`のreviewed AUR source section](../compatibility.md#compat-reviewed-source-state)を
参照する。

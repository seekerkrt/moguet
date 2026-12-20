# Source-build preference XDG authority contract

## 文書の位置づけ

この文書は、source-build preferenceをuser-owned XDG config authorityへ統一するproduction contractである。文書の規範上の正本は日本語本文であり、旧storeとのmigration手順やruntimeの実装詳細を別のauthorityとして作らない。

- Origin Issue: [#335](https://github.com/seekerkrt/moguet/issues/335)
- Related Issues: [#75](https://github.com/seekerkrt/moguet/issues/75)、[#302](https://github.com/seekerkrt/moguet/issues/302)、[#305](https://github.com/seekerkrt/moguet/issues/305)
- Related PRs: #336（#335 source-preference cutover）、#315〜#318（XDG path / directory safety）
- Update history: Issue #373で旧decision 12の本文から安定contractへ分離。
- Related upper decisions: [decision 1](../decisions.md#decision-1)、[decision 2](../decisions.md#decision-2)、[decision 4](../decisions.md#decision-4)、[decision 5](../decisions.md#decision-5)、[decision 6](../decisions.md#decision-6)、[decision 7](../decisions.md#decision-7)

## Contract本文（日本語normative source of truth）

### Canonical authorityとcontext

canonical source-preference rootは次である。

```text
${XDG_CONFIG_HOME:-$HOME/.config}/moguet/source-build.d/<package-name>
```

`add-src`、`edit-src`、`list-src`、`del-src`、`revert`と、build / upgrade側のreaderは、同じXDG authorityだけを使用する。unsetまたはemptyの`XDG_CONFIG_HOME`は`$HOME/.config`へfallbackする。明示した`XDG_CONFIG_HOME`はabsoluteかつ安全で既存のbase directoryでなければfail closedとし、そのbase自体をMoguetが作成しない。

root実行時もroot自身のXDG contextを使い、`SUDO_USER`等から別userの保存先を推測しない。package install / reinstall / uninstallはuser XDG directoryやsource preference fileを作成・削除しない。必要なmanaged directoryは、最初にstorageを必要とするadd / edit、または後述の明示promotionが既存のXDG directory safety boundaryを通して作成する。

### Filesystem operation

read、list、plain build、upgradeはdirectoryを作成しない。missingなdelete / revertもdirectoryを作成しない。`build --save-preference`の成功後publicationだけは明示writeとしてdirectoryを作成できる。managed directoryはmode `0700`、entryはmode `0600`で作成する。package name validationはdirectory作成とexternal commandより前に完了する。

preference filesystem操作はdescriptor基準とし、final symlinkを拒否し、write / renameをatomicに行う。missing store / entryだけを正常なabsenceとして扱い、次はhard errorとする。

- invalid entry name
- symlink、non-regular file
- owner / mode違反
- permission、I/O、race
- identityやcontainmentを証明できないreplacement

`list-src`はsnapshot全体を検証してから出力し、不正entryがある場合にpartial listingを表示しない。edit failureで入力中の一時内容を安全に保持できる場合は、そのdiagnostic locationを示す。

同じstoreを使うMoguet process同士はdirectory descriptorのcooperative flockに従う。writerはmutation全体で`LOCK_EX`、strict single-entry readとsnapshot / list readerはread / validation全体で`LOCK_SH`を保持する。正常なreaderはwriterのinternal temporary / tombstoneを観測しない。crash後などに残ったinternal artifactはskipせずhard errorにする。strict単件読取では対象packageの内部名（package名、PID、連番の完全一致）を検査し、別packageの残留物を当該対象へ帰属させない。一覧では引き続き全件を検査する。既存登録を成功と判断する前にも同じ対象別検査を行う。新規作成・追記・編集・明示保存では排他ロック取得後、自身の一時名を作る前に対象の残留物を検査し、異常時は正規名と残留物を変更せず停止する。

非協調same-euid processまたはrootがfinal identity checkとpathname syscallの間で行うreplacementまで完全なrace-freeとはしない。ただし、identity mismatchを観測した後は正体を証明できないnameをunlink、exchange、restoreしない。safe cleanupを証明できないartifactは保持し、typed errorで停止する。

source preferenceのfilesystem操作では`sudo`やshell command constructionを使わない。ただし`revert`後のpacman transactionは別責務であり、必要な`sudo`は維持する。

`add-src` は登録に成功した対象を出現順に保持する。各代入はその時点の全対象へ追記し、同名の反復も保持する。変更はファイルごとの置換単位で、先行する成功分は巻き戻さない。

### One-off environmentの明示promotion

remote `build <pkg> V=K... --save-preference`は最低1件のexplicit assignmentを要求し、
`--use-preference`、`--dry-run`、local buildとの併用をfilesystem / network / build mutation前に拒否する。
plain one-offと`--noconfirm`は保存を意味しない。

保存対象は今回の`SourceBuildEnvironment::ordered_assignments`だけで、order、duplicate、emptyを保持する。
inferred environment、build mode、makepkg.conf、PKGBUILD / `.install` editor overlayを取り込まない。
recipe editのpatch customizationは別のexplicit保存同意とlifecycleを維持する。
one-off emptyは`Forward`、saved consumerのemptyは既存の`Omit`のままとする。

`--save-preference`だけは、explicit ordered environment全体をcurrent preference formatでexactに
round-tripできる場合に限定する。既存canonical parserをoracleとし、length、各indexのkey/value、orderが
すべて一致しなければbuild開始前にfail closedする。variable expansionやcomment/quote処理、改行によって
値が変わる保存を認めない。たとえばliteralな`$HOME` / `${HOME}`や埋込み改行は拒否され得る。
保存可能なquote、backslash、`#`、空白は値を変えずに保持する。whitelistやoptimization normalizationは行わない。
preflightで検証したserialized bytesをowned化し、successful build/install後にその同一bytesを公開する。
plain one-off buildのvalue contract、既存reader/parser/formatは変更しない。

成立条件は`ProductionSourceBuildInvocationResult::is_success()`によるbuild/install lifecycle全体の成功である。
Review / Build / ArtifactValidation / InstallPreparation / InstallTransaction / Cleanup / Otherのfailureで保存しない。
後段のoptional `--rmdeps` cleanupだけのfailureはpromotionを妨げないが、command終了codeはそのfailureを保つ。

existing preferenceはbuild前にfail closedし、`edit-src <pkg>`を案内する。overwrite、merge、appendは行わない。
publication時にもdestination absentを要求し、build中またはfinal publication boundaryで作成されたentryを保全する。
全assignmentをtemporary artifactへまとめて書き、既存LOCK_EX / descriptor-first / atomic absent-publication /
fsync / identity validationを再利用する。部分appendやpartial preferenceを成功扱いしない。
publication後のidentity / fsync failureは既存writerと同様に失敗を返し、正体不明の公開済みnameを削除しない。

### Legacy storeとmigration

Moguetは旧system-wide storeと`/etc/moguet`をruntimeで作成・参照せず、legacy storeへのfallback、merge、自動copy / rewrite / deleteを行わない。migrationはMigration Guideに従うuserごとの手動操作だけとする。canonical entryとlegacy entryの双方を自動削除してはならない。

v2.0.1でこのauthorityへ揃えることは、v2.0.0で承認済みのuser XDG storage contractから漏れたsource-build preferenceを修正する限定的なPATCH例外である。新しいstorage migrationをPATCHへ許可する一般的precedentではない。v2.0.0 tag、GitHub Release、公開済みrelease bodyはhistorical artifactとして変更しない。

## Non-scope / implementationを固定しない範囲

- legacy storeの自動migration、dual-read / dual-write、legacy directoryの自動削除。
- source preference formatのTOML化、provider selection、interactive root discovery。
- descriptor、lock、temporary file、atomic renameの具体的なAPI実装を恒久固定すること。
- package installがuser configを生成する挙動。

## Compatibility

canonical XDG path、legacy path非参照、sudo境界、directory creation、filesystem safety、migration summaryは、[`compatibility.md`のsource-build preference authority section](../compatibility.md#compat-source-preference-xdg)を参照する。

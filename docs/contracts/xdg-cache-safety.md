# XDG cache cutover safety contract

## 文書の位置づけ

この文書は、Moguet cacheをXDG user cacheへ切り替える際のfilesystem identity、destructive operation、legacy cache、Git executionの安全契約を定めるnormative production contractである。文書の規範上の正本は日本語本文である。

- Origin Issue: [#305](https://github.com/seekerkrt/moguet/issues/305)
- Related Issues: [#75](https://github.com/seekerkrt/moguet/issues/75)、[#302](https://github.com/seekerkrt/moguet/issues/302)、[#304](https://github.com/seekerkrt/moguet/issues/304)
- Related PRs: #315〜#318（#305 path、directory safety、state / cache cutover）、#312〜#314（identity boundary）
- Update history: Issue #373で旧decision 11の本文から安定contractへ分離。
- Related upper decisions: [decision 1](../decisions.md#decision-1)、[decision 2](../decisions.md#decision-2)、[decision 4](../decisions.md#decision-4)、[decision 5](../decisions.md#decision-5)、[decision 6](../decisions.md#decision-6)、[decision 7](../decisions.md#decision-7)

## Contract本文（日本語normative source of truth）

cache rootはXDG user cache authorityへ切り替える。legacy cacheを正本として扱わず、自動的に読み込み、移行、変更、削除しない。destructive operation、persistent checkout、artifact workspace、rollback、reclone、recursive cleanupは、利用者所有のfilesystem entryへ作用し得るため、最小のpath cutoverだけで安全性を判断してはならない。

将来のimplementationの統合、縮小、置換にかかわらず、少なくとも次を維持する。

- destructive operationをtrusted root内へ限定する。
- symlinkまたはroot escapeをfollowしない。
- 通常のfilesystem identity replacementを検出し、fail closedする。
- rollbackはownershipとidentityを証明できるentryだけを対象にする。
- cleanでは既定log作成前、cache準備前、pacman実行前、削除直前に、管理cacheが設定・状態の各管理領域と同一または包含関係にないことを確認する。既存部分はdirectoryの同一性、未作成部分はpath componentで比較し、symlinkや検査不能時は停止する。
- cache cleanupは全targetのpreflightが完了する前に削除を開始しない。mutation-before-preflightを許可しない。
- legacy cacheを自動的に読み込み、移行、変更、削除しない。
- Git executionは、危険なparent-process routingまたはconfig environmentを暗黙に継承しない。

安全境界を証明できないpath、owner、type、identity、containment、cleanup対象は、利用者の明示的な別操作へ曖昧に委譲せず、external mutation前に停止する。既に完了したpackage transactionやbuildの結果を、cleanup failureや未実行の後続対象と混同しない。

このcontractが固定するのは上記の安全契約であり、現在のmodule、type、capability plumbing、trusted Git policy、removal planningを恒久的architectureとして固定するものではない。現在のproject規模に対してcostが不釣り合いになった場合、安全契約を維持したまま、より小さく比例したarchitectureへ統合、縮小、置換してよい。その簡素化は安全契約の撤回ではない。

### Existing source-build cache inconsistency（#575 / F575-01）

source-build準備では、既存derived cache checkoutのremoteが期待するsource identityと一致しない場合、
entryを保持したまま理由を示して失敗し、現在のoperationを停止する。既存entryがdirectoryでない場合や
`.git`が欠落している場合も、削除してcloneし直す経路へ進めない。unsafeなGit metadata、symlink、
ownership / containment不明等は、それぞれの既存validation failureを維持する。

検出は自動だが、復旧は別の明示操作の責務とする。不整合を検出したentryを自動削除・reclone・
fetch / resetしてbuildを続けず、後続makepkg / installやdurable reviewed / provenance stateの
更新へ進まない。この境界は新しいrecovery commandや任意path削除の許可を意味しない。

期待どおりの既存checkoutの通常fetch / update、entryが本当に欠落している場合のfresh acquisitionは
維持する。このinvocationが新規作成したentryの取得失敗時は、既存のownership、containment、
generation / named-lineage検証に基づくabort rollbackを維持する。

新規の永続checkoutは一時名で保持したFDに排他leaseを取得し、非置換で公開する。
同じFDの複製でleaseを引き継ぎ、clone開始前は確認済みの空ディレクトリだけを回収する。
取得中の失敗は保持した世代の検証を経て回収し、取得確定後のレビュー失敗では保持する。
競合や同一性の不一致で回収できない場合は対象と理由を表示する。

### Bounded recursive cleanup（v2.8.0 / #550）

trusted cacheのrecursive cleanup planはentry総数に比例する同時open descriptorを必要としない。
root authorityの保持に加え、tree depthに応じた作業descriptorだけで検証・削除する。
preflightからconsumeまで同じfilesystem object generationであることを安全に証明できない対象は
fail closedとする。単なるdevice / inode / timestamp / content一致をgeneration証明の代用にせず、
証明不能時に全treeのdescriptor保持へ戻らない。このruntime capability要件はv2.8.0のminor変更であり、
従来の小さいcacheで成功したfilesystem / runtimeでも、新しいgeneration証明を提供できなければ拒否し得る。

全targetのinitial preflightをpacman clean / confirmationより前に完了し、consume時にも全targetを
read-onlyに再検証してから初めてMoguet cacheの削除を開始する。失敗した旧planを現在のtreeで
作り直して削除を続けない。generationはidentity evidenceであり、destructive authorityは
trusted rootから再構築したnamed lineageのままとする。外へ移動したoriginalを追跡して削除しない。

top-level directoryについては、既存PackageBase writerと同じcooperative leaseを対象ごとに取得する。
initial preflightとconsume時の全体再検証では各subtreeの検証中、mutationではそのsubtreeの
直前再検証開始から削除完了まで連続して保持する。pacman / confirmationを跨ぐ全targetの予約や
transactional all-or-nothingは保証しない。busy targetは削除せず、その時点で停止する。
mutation開始後のlease failure等は、先行対象の削除を復元せずincomplete / non-zeroとして扱う。

## Non-scope / implementationを固定しない範囲

- legacy cacheの自動migration、dual-read / dual-write、削除。
- cacheからのpackage transaction、build、Git operationの独自再実装。
- 特定のdirectory descriptor API、module分割、capability type、cleanupアルゴリズムの恒久固定。
- XDG config / stateやsource-build preferenceの個別authority。これらは各contractを参照する。

## Compatibility

XDG cache、legacy path非変更、filesystem identity、symlink / root escape、preflight summaryは、[`compatibility.md`のcache / source-build compatibility section](../compatibility.md#compat-xdg-cache-safety)を参照する。

# Moguet v2.14.0

## English

Moguet can now ask for another provider when your first choice reveals a new
dependency. It also checks more failure conditions before removing packages
and distinguishes an unavailable AUR response from a missing package.

### Upgrading from v2.13.0

* Existing configurations, source registrations and review histories need no
  migration. Git revision tracking and automatic recipe acceptance remain off
  by default. Use `--devel` for one supported invocation or set `devel = true`
  under `[updates]` to enable tracking.
* **Check scripts that use `-Qua`.** Use `moguet -Qua` without targets on the
  default database. Targets, database or configuration overrides, extra
  modifiers and `--` could previously be ignored. They now return status 1
  before database or RPC access. `--details`, `--noconfirm` and either
  `--devel` or `--no-devel` remain supported. Bare `-Qau` compares versions
  only, even with tracking enabled. Separate `-Qu -a` goes to pacman.
* If `clean` stops before running pacman, check your XDG paths. Keep Moguet's
  cache separate from its configuration and state directories, with no
  nesting or symlinks. Moguet stops if it cannot verify the paths. It leaves
  existing data in place.

### AUR searches and update checks

* Each RPC request has 10 seconds to connect and 30 seconds in total,
  including connection time. A slow response can time out even while data
  is arriving. Several requests can take more than 30 seconds altogether.
* Ordinary searches warn on non-2xx HTTP responses, explicit RPC errors and
  empty bodies, and keep results from other terms. A valid empty result needs
  no warning. A failed update batch no longer triggers a request per package.
  Later batches can still succeed. A structurally invalid update response can
  stop the query.
* Check the exit status even when `-Qua` lists updates. A failed batch or Git
  observation can produce partial results and status 1. A missing AUR package
  or a manual check notice alone can give status 0. Registered AUR updates
  also distinguish missing packages, unavailable metadata and versions that
  cannot be compared.

### Selection, updates and cancellation

* Interactive dependency resolution rechecks earlier choices and allows up
  to 32 replans. Unresolved choices still block execution with `--noconfirm`.
  Build planning now respects dependencies introduced by individual split
  packages and preserves dependency order across PackageBases.
  Mixed repository and AUR plans
  check the selected repository, installation eligibility and conflicts
  before the first transaction.
* When a repository upgrade requires temporarily removing an AUR package,
  Moguet verifies a newer replacement before confirmation and again just
  before removal. If a requested diff for an existing official source checkout
  fails to display, Moguet stops before reset, build or installation.
  Completed fetches and system upgrades remain in effect.
* At an ordinary manual AUR recipe prompt, `n` declines recording acceptance
  and can still allow installation. Use `q` to cancel. Declining initial Git
  tracking setup can leave an ordinary update for the same PackageBase
  unattempted, with a nonzero exit status. Cancelling a Git observation
  stops further checks even if the Git process succeeds.

### Files, completion and performance

* Moguet protects existing checkouts, detects interrupted registration
  changes and checks history capacity before writing. With `--needed`,
  skip predictions recognize equivalent full versions while package files
  still undergo exact identity checks.
* For `-G --output-dir=DIR` and patch registration or update, directory
  paths can end in `/` or `/.`. Existing destination checks still apply.
* Bash, Zsh and Fish offer fewer invalid option combinations. Japanese
  diagnostics have been updated. Both manuals clarify review choices and
  how `add-src` applies each assignment to all packages listed so far.
* AUR update checks use libalpm directly for version comparisons. Search,
  selection and plan display do less repeated work. In an
  [isolated comparison](https://github.com/seekerkrt/moguet/issues/719#issuecomment-7884448731)
  before and after Phase 5 of the second audit on Arch Linux (Ryzen 7 7800X3D,
  GCC 16.2.1, Release), median time to select all 5,000 repository packages
  in a simulated CLI fell from 335.551 to 32.865 ms (10 pairs after warm-up).
  In a synthetic relationship check with 400 entries and all pairs matching,
  median peak RSS fell from 126,164 to 15,886 KiB (16 pairs).
  Small inputs can be slower and large selections can use more memory.
  These measurements exclude live downloads and package transactions.

## 日本語

Moguet v2.14.0では、依存先の提供パッケージ（provider）を選んだ後に別の依存先が
見つかった場合も、対話で選択を続けられます。パッケージの削除前に確認する条件を増やし、
AURからの応答を取得できない場合とパッケージが存在しない場合を区別します。

### v2.13.0からの更新

* 既存の設定、ソース登録、レビュー履歴の移行は不要です。Gitリビジョン追跡と
  レシピの自動受諾は引き続き既定で無効です。追跡を有効にするには、対応する操作で
  `--devel` を指定するか、設定の `[updates]` に `devel = true` を記載してください。
* **`-Qua` を使うスクリプトを確認してください。** `moguet -Qua` は対象を指定せず、
  既定のデータベースで使います。従来は無視されることがあった対象、データベースや
  設定の変更、追加の修飾子、`--` は、データベースやRPCへの照会前に終了値1で拒否します。
  `--details`、`--noconfirm`、`--devel` または `--no-devel` は引き続き使用できます。
  単独の `-Qau` は追跡が有効でも版だけを比較し、分離形の `-Qu -a` はpacmanに委譲します。
* `clean` がpacmanの実行前に停止したら、XDGの配置を確認してください。
  Moguetのキャッシュは設定・状態ディレクトリから分離し、入れ子やシンボリックリンクを
  避けてください。経路を検査できない場合も停止し、既存データはそのまま残します。

### AUR検索と更新確認

* RPCの接続期限は10秒、接続時間を含む1要求全体の期限は30秒です。
  低速な応答は受信中でも時間切れになる場合があります。複数の要求を送る操作では
  合計の待ち時間が30秒を超えることがあります。
* 通常検索ではHTTP非2xx、明示的なRPCエラー、空の応答本文を警告し、他の検索語の
  結果を残します。正常な空の検索結果には警告しません。更新の一括照会に失敗したときは
  パッケージごとの再照会を抑え、後続の一括照会を続けます。更新応答の構造が不正な
  場合は照会を停止することがあります。
* `-Qua` に更新候補が表示されても終了値を確認してください。一括照会やGitの観測に
  失敗すると、一部の結果を表示して終了値1を返す場合があります。AURに存在しない旨や
  要確認の警告だけなら終了値は0です。登録済みAURの更新でも、対象の不存在、
  メタデータの取得不能、版の比較不能を区別します。

### 選択・更新・取消

* 対話での依存解決では以前の選択も再照合し、最大32回まで再計画します。
  未解決の選択があれば `--noconfirm` でも実行しません。
  分割パッケージの各構成パッケージが持つ依存関係を考慮し、
  PackageBase単位で依存順にビルドします。
  公式とAURが混在する計画では、最初の取引前に選択したリポジトリ、
  導入の可否、競合を検査します。
* 公式更新でAURパッケージの一時削除が必要な場合、確認を求める前と削除直前の両方で
  再導入候補が導入済みの版より新しいことを確かめます。取得済みの公式ソースで希望した
  差分表示に失敗すると、リセット、ビルド、導入の前に停止します。完了した取得や
  システム更新は取り消されません。
* 通常のAURレシピの手動確認で `n` を選ぶと受諾履歴の更新を辞退しますが、導入に
  進む場合があります。取り消すには `q` を使ってください。Git追跡の初期登録を辞退し、
  同じPackageBaseの通常更新が未試行になると、終了値は非0です。Gitの観測を取り消すと、
  Gitプロセスが成功しても後続の照会を止めます。

### ファイルの保全・補完・性能

* 既存のチェックアウトを保護し、登録変更の中断による残留物を検出します。履歴の
  書き込み前には空きも確認します。`--needed` のスキップ予測は完全な版表記が異なっても
  同値なら考慮し、パッケージファイル自体の同一性は引き続き厳密に検査します。
* `-G --output-dir=DIR` とパッチの登録・更新で、末尾が `/` や `/.` のディレクトリを
  指定できます。既存の出力先検査は維持します。
* Bash・Zsh・Fishの補完で、無効なオプションの組み合わせが出にくくなりました。
  日本語の診断を改善し、英日マニュアルにレビュー時の選択の違いと、`add-src` の各代入が
  それまでに列挙した全対象に適用されることを明記しました。
* AUR更新照会の版比較にはlibalpmを直接使い、検索・選択・計画表示での重複処理を
  減らしました。Arch Linux（Ryzen 7 7800X3D、GCC 16.2.1、Release）で
  第二次総点検のPhase 5前後を比較した
  [隔離測定](https://github.com/seekerkrt/moguet/issues/719#issuecomment-7884448731)では、
  公式パッケージ5,000件を全選択する模擬CLIの所要時間が、予熱後10対の中央値で
  335.551 msから32.865 msに短縮しました。合成した400件の全組み合わせが一致する
  関係評価では、最大常駐メモリ（RSS）が16対の中央値で126,164 KiBから
  15,886 KiBに減りました。少数入力では遅くなる場合があり、
  大量選択でメモリ使用量が増える場合もあります。実通信やパッケージ取引は測定に含みません。

# Moguet v2.13.0

## English

Moguet v2.13.0 adds opt-in acceptance of eligible AUR recipe updates and a
select-all shortcut for interactive dependency provider selection. It also resolves
a CMake configure warning.

### Opt-in upstream review acceptance

* [Issue #698](https://github.com/seekerkrt/moguet/issues/698) adds
  `--auto-accept-upstream` and `--no-auto-accept-upstream`. The
  `auto_accept_upstream` key under `[review]` accepts only TOML booleans and
  defaults to `false`. Explicit CLI flags override configuration for one
  invocation. Combining the two flags or attaching a value is a usage error.
* The policy applies to ordinary forward updates of canonical AUR Git recipes
  from a validated baseline to a different exact descendant commit. Moguet
  displays the complete review and all applicable warnings, checks that the
  output was flushed, then displays and flushes a notice identifying the
  policy origin, PackageBase, and exact revision. Only then can Moguet issue
  a one-time acceptance receipt bound to that work item and revision without
  reading an answer. The reviewed-state write checks the exact predecessor,
  and the build uses the exact reviewed commit.
* Initial and full reviews, divergent history, abnormal recovery including
  rebaseline or rebind, and all authoritative devel reviews require manual
  acceptance. Provider and root selection, editing, build mode, patch and
  metadata decisions, upstream application sources and submodules, and
  install or removal keep their own confirmations. Policy acceptance records
  how the recipe was accepted and provides no guarantee about upstream source safety.
* Eligible routes include remote `build`, supported targeted `-S` installs
  (Auto, `--aur`, or `--select`), `upgrade` for registered AUR sources,
  `upgrade-aur`, `upgrade-all`, and exact target-less Auto `-Su` and `-Syu`.
  In mixed plans the policy applies only to eligible AUR work, including
  eligible recipes for dependencies. A supported composite upgrade can
  succeed with no eligible work. An official-only standalone remote build or
  targeted install rejects either explicit flag before the first package
  transaction. Either flag is a usage error for official source builds,
  `build --local` and its AUR dependencies, repository-only `--repo`,
  inspection or delegated pacman operations, and other unsupported routes.
  Enabling the setting in config alone keeps those routes usable.
* With the policy enabled on a supported invocation, non-TTY input,
  `--noconfirm`, and effective diff skip (`--nodiff` or `review.diff = "skip"`)
  exit with status 1 before logging, cloning, or starting a package
  transaction. Use `--diff` to override configured diff skip.
  With the policy off, existing compatibility builds can still proceed
  in applicable noninteractive or diff-skip cases and leave reviewed state unchanged.

### Interactive provider selection

* [Issue #697](https://github.com/seekerkrt/moguet/issues/697) adds `a` and
  `all` as independent tokens in the provider-only grammar, with ASCII
  case-insensitive matching. They select every displayed candidate from
  the same source, including uninstalled candidates. Existing numbers, ranges,
  commas, ASCII whitespace, and exclusions can be combined with the shortcut.
  For example, `a ^2` selects every candidate except number 2. Exclusions take
  precedence, duplicates are removed, and the result follows the displayed
  candidate order.
* Invalid expressions, including `^all`, `a-3`, and selections made empty by
  exclusions, discard the entire input and prompt again. A blank line, EOF,
  or a case-insensitive `q`, `quit`, or `cancel` still cancels. Non-TTY input and
  `--noconfirm` still stop on an ambiguous provider. The existing preflight,
  identity, dependency constraint, and conflict or replacement checks still
  govern the selection before any package transaction. Root-package
  selection keeps its numeric and `@group` syntax.

### CMake compatibility

* [Issue #696](https://github.com/seekerkrt/moguet/issues/696) sets CMP0156 to
  `NEW` when available. The policy setting itself resolves the deprecation
  warning caused by explicit `OLD`. CMake 3.18 remains the minimum. The guard
  skips the setting before CMake 3.29. The existing link authority and build
  frontends remain in place. On Arch with CMake 4.5.1, the generated link
  commands and representative ELF dependencies and dynamic undefined symbols
  matched across the two policy settings for GNU ld and mold. Execution on
  CMake 3.18–3.28 was outside the measured range.

### Compatibility and downgrade

* This MINOR release keeps the normal manual v1 reviewed-source lineage and
  requires no bulk migration of existing healthy state. The first policy
  acceptance advances only the affected PackageBase's reviewed-source record
  to v2, which distinguishes `manual`, `policy_cli`, and `policy_config`.
  Later manual updates in that lineage remain v2. Explicit manual recovery
  after a warning can produce v2/`manual` when the version of a damaged
  successor tip is unknown, even if the policy has never been used.
* Older readers reject v2. Before downgrading, remove the entire
  `auto_accept_upstream` line from the configuration, even if it is set to
  `false`. Preserve the existing generation chain and use a compatible
  binary with it. If you need an older binary, use a separate, private
  `XDG_STATE_HOME` for that invocation and establish fresh manual baselines.
  Turning the policy off leaves the stored schema and history intact. State
  is never automatically deleted, downgraded, or rewritten to accommodate
  an older reader. VCS/devel Git revision tracking remains off by default.

### Validation

The issue integration checks passed the Owner's Arch host suite (A–D and G)
for #696 and #697 with 171/171 CTest tests each and for #698 with 172/172.
The #696 checks also compared generated link commands and representative
ELF metadata. Final release-candidate validation, including the current Arch
offline container and actual live provider, AUR, and local lanes, is a
separate validation run.

## 日本語

Moguet v2.13.0では、条件を満たすAUR recipeの更新を明示的な設定で自動受諾できるようにし、
対話的な依存provider選択に全選択のショートカットを追加しました。
CMakeのconfigure時の警告も解消します。

### Upstream reviewの明示的な自動受諾

* [Issue #698](https://github.com/seekerkrt/moguet/issues/698)で
  `--auto-accept-upstream` と `--no-auto-accept-upstream` を追加しました。
  `[review]` の `auto_accept_upstream` はTOMLの真偽値だけを受け付け、既定は
  `false` です。明示したCLIフラグが当回の設定に優先します。正負の併用や値付きの指定はusage errorです。
* 対象は、検証済みの基準コミットから、それとは異なる正確な子孫コミットへの、
  正規のAUR Git recipeの通常更新です。review全体と該当する警告を表示してflushの成功を確認し、
  続けてポリシーの由来、PackageBase、正確なリビジョンの通知も表示し、flushを確認します。
  この両方が成功したときだけ、受諾の入力を読まずに、処理対象とリビジョンに結び付いた
  一回限りの受諾証跡を発行します。
  review済み状態の書き込みでは直前の記録を厳密に照合し、ビルドにはreviewした正確なコミットを使います。
* 初回・完全review、履歴の分岐、rebaselineやrebindを含む異常復旧、
  authoritative develのreviewは手動受諾が必要です。provider・root選択、編集、ビルドモード、
  パッチやメタデータの判断、upstreamアプリケーションのソースやsubmodule、
  インストール・削除にはそれぞれの確認が適用されます。ポリシー受諾はrecipeの受諾経路を記録するもので、
  upstreamソースの安全性を保証しません。
* 対応するのはリモートの `build`、対象付き `-S` の対応インストール（Auto、`--aur`、`--select`）、
  登録済みAURソースの `upgrade`、`upgrade-aur`、`upgrade-all`、対象なしのexact Auto
  `-Su`・`-Syu` です。混在する計画では、依存recipeも含め適格なAUR項目だけに適用します。
  対応する複合更新は適格な項目がなくても成功し得ます。単独のリモートビルドや対象付きインストールが
  公式パッケージだけに解決された場合、最初のパッケージトランザクション前に明示した正負のフラグを拒否します。
  公式ソースビルド、`build --local` とそのAUR依存、repository専用の `--repo`、
  調査やpacman委譲などの対象外経路に明示したフラグは、正負ともusage errorです。
  設定で有効にしているだけなら、これらの経路も利用できます。
* 対応する呼び出しでポリシーが有効な場合、非TTY入力、`--noconfirm`、有効なdiffスキップ
  （`--nodiff` または `review.diff = "skip"`）は、ログ作成、clone、パッケージトランザクションの
  開始前に終了コード1で止まります。設定によるdiffスキップは `--diff` で上書きできます。
  ポリシーが無効の場合、該当する非対話経路やdiffスキップでは従来の互換ビルドを継続できる場合があり、
  review済み状態は進みません。

### 対話的なprovider選択

* [Issue #697](https://github.com/seekerkrt/moguet/issues/697)でprovider専用の文法に
  `a` と `all` を独立したトークンとして追加しました。ASCIIの大文字小文字を区別せず、
  未インストールの候補も含め、表示中の同一sourceの全候補を選べます。既存の番号、範囲、
  カンマ、ASCII空白、除外と組み合わせられます。たとえば `a ^2` は2番以外を選びます。
  除外が優先され、重複を取り除き、表示された候補順で結果を保持します。
* `^all`、`a-3`、除外後に空になる選択などの無効な入力は、行全体を破棄して再入力を求めます。
  空行、EOF、大文字小文字を区別しない `q`、`quit`、`cancel` による取消は従来どおりです。
  非TTY入力や `--noconfirm` でproviderが曖昧な場合も従来どおり停止します。
  事前検証、候補の同一性、依存制約、競合・置換の確認はパッケージトランザクション前に引き続き適用します。
  rootパッケージ選択は既存の数値と `@group` の構文を維持します。

### CMake互換性

* [Issue #696](https://github.com/seekerkrt/moguet/issues/696)で、利用できる場合は
  CMP0156を `NEW` に設定します。このポリシー設定の変更で、明示 `OLD` に由来する非推奨警告を解消しました。
  最小バージョンはCMake 3.18のままです。CMake 3.29未満ではガードにより設定をスキップします。
  リンク設定の既存の責務とビルドの入口は維持します。Arch上のCMake 4.5.1ではGNU ldとmoldのそれぞれで、
  両ポリシーの生成リンクコマンド、代表ELFの依存ライブラリと動的未定義シンボルが一致しました。
  CMake 3.18–3.28での実行は未検証です。

### 互換性とダウングレード

* 今回のMINORリリースは通常の手動受諾によるv1履歴を維持し、正常な既存状態の一括移行は不要です。
  最初のポリシー受諾で、対象PackageBaseのreview済み記録だけがv2へ進み、`manual`、
  `policy_cli`、`policy_config` を区別します。その後の手動更新も同じ系譜ではv2です。
  壊れた後続tipの版が判別不能な場合は、ポリシー受諾を使っていなくても、警告後の明示的な
  手動復旧でv2/`manual` になることがあります。
* 旧版はv2を拒否します。旧版へ戻す前に、`false` を設定している場合も
  `auto_accept_upstream` の行を設定ファイルから取り除いてください。
  既存の世代チェーンを保全し、その状態に対応したバイナリで利用してください。旧版が必要な場合は、
  その呼び出し専用の私有 `XDG_STATE_HOME` を使い、手動reviewの基準を新しく確立してください。
  ポリシーを無効にしても保存済みの版と履歴は保持します。旧版に合わせた状態の自動削除・
  ダウングレード・履歴改変は行いません。VCS/develのGitリビジョン追跡は引き続き既定で無効です。

### 検証

Issue統合時にOwnerがArchホストで実行したA–DとGはPASSしました。CTestの結果は
Issue #696と#697でそれぞれ171/171、Issue #698で172/172です。
Issue #696では生成リンクコマンドと代表ELFのメタデータも比較しました。
現行Archのオフラインコンテナと、実際のprovider・AUR・localを含む最終リリース候補の検証は別の実行です。

# Moguet v2.12.2

## English

Moguet v2.12.2 is a backward-compatible PATCH maintenance release relative to
v2.12.1. It fixes a hang between source build and installation.

### Source build completion

* Fix [Issue #691](https://github.com/seekerkrt/moguet/issues/691). After a
  successful build, Moguet's process supervisor could continue waiting for
  adopted descendants, including a long-lived daemon such as an `sccache`
  server. This kept Moguet from reaching installation even after `makepkg` exited.
* For a guarded build-only command, Moguet now continues once it has reaped the
  direct build process and confirmed that `makepkg` exited successfully. Existing
  checkout and workspace revalidation, artifact validation, install authorization,
  and workspace cleanup safeguards still apply. This change adds no
  `sccache`-specific workaround or forced shutdown of daemons.
* Moguet holds the PackageBase lease through installation and explicit workspace
  cleanup. After both succeed, it releases the lock even if a running daemon
  still holds an inherited file descriptor.

### Boundaries and verification

* `makepkg` and the PKGBUILD are responsible for synchronizing all required build
  workers before reporting success. Unregistered workers that continue after
  `makepkg` exits are outside the completion guarantee. A failed or
  signal-terminated build still waits to reap all adopted children, which can
  prolong the wait. If waiting or a later phase fails, inherited file descriptors
  can keep the lease held until they close.
* Targeted verification used real `makepkg` and an isolated, real `sccache`
  server. Two consecutive runs in the same checkout built the package, completed
  the install phase using a fixture, cleaned up the workspace, and allowed
  lease reacquisition while that server remained alive. The original libsoup
  upgrade and installation with the system pacman were outside that verification.

### Compatibility

* CLI commands, options, configuration, and storage layout retain their
  existing contracts. VCS/devel Git revision tracking remains OFF by default.

## 日本語

Moguet v2.12.2は、v2.12.1に対して後方互換なPATCHメンテナンスリリースです。
ソースビルドからインストールへ進めなくなる不具合を修正します。

### ソースビルドの完了判定

* [Issue #691](https://github.com/seekerkrt/moguet/issues/691)を修正します。
  ビルドが正常に終了しても、Moguetのプロセス監視が、引き取った子プロセスに含まれる
  `sccache`サーバーなどの常駐daemonを待ち続けることがありました。
  このため、`makepkg`が終了した後もインストールに進めませんでした。
* ガード付きのビルド専用コマンドでは、直接起動したビルドプロセスを回収し、
  `makepkg`の正常終了を確認した時点で後続処理に進みます。
  checkoutとworkspaceの再検証、artifact検証、インストール承認、workspace cleanupの
  既存の安全条件は引き続き適用します。この修正による`sccache`固有の回避処理や
  daemonの強制停止の追加はありません。
* インストールと明示的なworkspace cleanupが完了するまでPackageBase leaseを保持します。
  両方が成功した後は、動作中のdaemonに継承されたファイルディスクリプタが残っていても、
  ロックを解放します。

### 完了保証の範囲と検証

* ビルドに必須のworkerを同期してから成功を返す責務は、`makepkg`とPKGBUILDにあります。
  `makepkg`の終了後も動き続ける未登録のworkerは、完了保証の対象外です。
  ビルドが失敗した場合やシグナルで終了した場合は、引き取ったすべての子プロセスを
  従来どおり回収するため、待機が長引くことがあります。待機や後続処理が失敗した場合は、
  継承されたファイルディスクリプタが閉じるまでleaseが保持されることがあります。
* 対象を絞った検証では、実際の`makepkg`と、隔離した実際の`sccache`サーバーを使用しました。
  同じcheckoutで2回連続してビルドし、fixtureを使ったインストール段階とworkspace cleanupを
  完了しました。サーバーが動作したままleaseを再取得できました。
  元のlibsoup更新の再試行と、システムのpacmanによる実インストールは、この検証の対象外です。

### 互換性

* CLIのコマンド・オプション、設定、保存先の構成は既存の契約を維持します。
  VCS/develのGit revision trackingは引き続き既定でOFFです。

# Moguet v2.12.1

This tracked file is the source of truth for release bodies. The English and
Japanese sections for each release describe the same scope.

## English

Moguet v2.12.1 is a backward-compatible PATCH maintenance release relative to
v2.12.0. It corrects public release-status documentation and release review
procedures, resolves existing Markdown lint diagnostics, and records a bounded
libfakeroot warning investigation. Moguet production behavior is unchanged;
only documentation, documentation checks, and release metadata are updated.

### Public release status and review procedures

* Correct the stale v2.12.0 publication status in the English and Japanese
  README and project stance through a forward update. The published v2.12.0
  tag, Release, and historical release notes remain unchanged.
* Use the latest GitHub Release link and a dated published-stable snapshot.
  The source tree's `VERSION` identifies its build version, not publication
  status. The same public-document bytes remain accurate before and after
  publication; planned milestone scope does not prove that a release is public.
* Add pre-tag review of the candidate's public documents, post-publication
  review of the actual tagged documents and official Release, and closeout
  review after recovery to `develop`. Offline documentation checks guard
  consistency but do not establish GitHub publication or replace these reviews.

### Markdown maintenance

* Resolve all 17 existing Markdown lint diagnostics with minimal formatting
  changes and an exact-file allowance for existing stable `<a>` anchors.
  Preserve document meaning, links, anchors, historical release procedures,
  and command examples; no global lint rule is disabled for this correction.

### Bounded libfakeroot warning investigation

* [Issue #684](https://github.com/seekerkrt/moguet/issues/684#issuecomment-6140663705)
  classifies `libfakeroot internal error: payload not recognized!` as an upstream
  libfakeroot SysV IPC receive diagnostic. In the fixed v2.12.0 RC image,
  standalone makepkg reproduced the warning without Moguet. Fault injection
  demonstrated an `EINTR` receive/retry path that emits the same diagnostic.
* The exact errno and signal for the original RC warning and its natural
  reproduction remain undetermined. The diagnostic's payload is an IPC message;
  `gdb-add-index: No debugging symbols` is a separate diagnostic. The demonstrated
  `EINTR` path is not asserted to be the exact trigger of either natural event.
* Artifact and isolated install checks found no adverse effect in the tested
  fixture. No Moguet production defect was confirmed, and no production,
  fixture, or stderr-filter fix was made. The bounded result is non-blocking
  under those tested conditions, not a guarantee for arbitrary packages or
  other IPC failures. Debug-package installation and debugger behavior were
  not tested.
* Keep the warning visible. A fresh v2.12.1 RC must re-evaluate it if the image,
  toolchain, makepkg configuration, recipe/source, phase/frequency, exit status,
  subsequent IPC errors, artifact integrity, or install inventory/reasons change.
  This investigation does not replace fresh RC validation or authorize release
  publication.

### Compatibility

* No new command, option, workflow, CLI semantics, config format, storage layout,
  or package installation behavior is introduced. Release version metadata
  advances to 2.12.1.
* VCS/devel Git revision tracking remains OFF by default. The v2.12.0 opt-in and
  migration guidance remains applicable, including `--devel`, `devel = true`
  under `[updates]`, `--no-devel`, and manual config checks before downgrading. See the
  [v2.12.0 release notes](https://github.com/seekerkrt/moguet/releases/tag/v2.12.0).

## 日本語

Moguet v2.12.1は、v2.12.0に対して後方互換なPATCH maintenance releaseです。
公開release statusの文書とrelease review手順を修正し、既存Markdown lint診断を解消して、
libfakeroot警告の限定調査結果を記録します。Moguet production behaviorは変更せず、
文書、文書checker、release metadataだけを更新します。

### 公開release statusとreview手順

* 英日READMEとproject stanceに残っていたv2.12.0の公開status不整合をforward修正します。
  公開済みv2.12.0のtag、Release、過去release notesは変更しません。
* 最新のGitHub Releaseへの導線と、観測日付きの公開stable snapshotを使います。
  source treeの`VERSION`はbuild versionを表し、公開状態を表しません。
  公開前後で同じ公開文書bytesが正しいままになる案内とし、予定milestone scopeを
  公開済みの証明には使いません。
* candidateの公開文書を確認するpre-tag review、実際のtag内文書と正式Releaseを照合する
  post-publication review、`develop`回収後のcloseout reviewを追加します。
  offline文書checkerは整合性を検査しますが、GitHub公開の証明やこれらのreviewの代替にはなりません。

### Markdown maintenance

* 既存Markdown lint診断17件を、最小限の整形と既存stable `<a>` anchorに対する
  exact-file許可で解消します。文書の意味、link、anchor、歴史的release手順、command例を保ち、
  この修正のためのglobal lint rule無効化は行いません。

### libfakeroot警告の限定調査

* [Issue #684](https://github.com/seekerkrt/moguet/issues/684#issuecomment-6140663705)では、
  `libfakeroot internal error: payload not recognized!`をupstream libfakerootのSysV IPC受信診断へ
  分類しました。固定したv2.12.0 RC imageでMoguetなしの通常makepkgでも自然再現し、
  fault injectionでは同文言を出す`EINTR`受信／再試行経路を実証しました。
* 元RCと自然再現時のexact errnoとsignalは未確定です。診断中のpayloadはIPC messageであり、
  `gdb-add-index: No debugging symbols`は別の診断です。実証した`EINTR`経路を、
  いずれの自然発生時のexact triggerとも断定しません。
* 検証したfixtureではartifactと隔離installに実害を確認しませんでした。
  Moguet productionの不具合は確認されず、production、fixture、stderr filterの修正は行っていません。
  この限定結果は検証条件内でnon-blockingですが、任意packageや他のIPC failureの無害性を保証しません。
  debug packageのinstallとdebugger動作は未検証です。
* 警告は表示したまま維持します。freshなv2.12.1 RCでは、image、toolchain、makepkg config、
  recipe/source、発生phase／頻度、終了status、後続IPC error、artifact整合性、
  install inventory／reasonが変わった場合に再評価します。この調査はfresh RC validationや
  release公開許可の代替にはなりません。

### 互換性

* 新しいcommand、option、workflow、CLI semantics、config形式、storage layout、
  package install挙動は追加・変更しません。release version metadataは2.12.1へ進めます。
* VCS/develのGit revision trackingは既定OFFを維持します。`--devel`、`[updates] devel = true`、
  `--no-devel`、downgrade前の手動config確認を含むv2.12.0のopt-inと移行案内を引き続き適用します。
  [v2.12.0 release notes](https://github.com/seekerkrt/moguet/releases/tag/v2.12.0)を参照してください。

# Moguet v2.12.0

This tracked file is the source of truth for release bodies. The English and
Japanese sections for each release describe the same scope.

## English

Moguet v2.12.0 makes VCS/devel Git revision tracking opt-in, adds an
install-time version guard for automatic AUR Version updates, corrects
registered AUR query diagnostics, and introduces a GitLab mirror parity gate.
This release includes a breaking default behavior change from v2.11.0 and
earlier. Its MINOR classification is an explicit v2.12.0-only decision in the
[versioning policy](https://github.com/seekerkrt/moguet/blob/develop/docs/versioning.md), not a claim of full backward compatibility.

### Tracking policy and migration

* VCS/devel Git revision tracking is now **OFF by default**. Normal AUR
  updates still compare the installed full package version with AUR RPC
  Version, including for VCS packages. VersionOnly means Git revisions were
  not observed; it does not mean that upstream Git has no changes.
* Use `--devel` for one invocation, or add the following to your user config
  to restore the previous tracking policy within its supported scope:

  ```toml
  [updates]
  devel = true
  ```

  Use `--no-devel` to disable a config-enabled policy for that invocation.
  Precedence is explicit CLI > user config > built-in OFF. `updates.devel`
  accepts TOML booleans `true` / `false`, not strings or numbers.
* The options apply to exact target-less Auto `-Syu` / `-Su`, exact target-less
  `-Qua`, and `upgrade` / `upgrade-aur` / `upgrade-all`. For example,
  `moguet -Syu --devel` enables tracking and `moguet -Syu --no-devel` disables
  it for that run. They do not authorize source review, tracking bootstrap,
  build, or install; `--noconfirm` does not bypass those guards.
* Existing config is not rewritten automatically. Before downgrading to an
  older binary, **manually check your user config**: that binary may reject
  the new `[updates]` section as unknown. Existing provenance, state, and
  history are not automatically deleted, repaired, or migrated.

### Automatic Version update guard and bounded dynamic builds

* Before installing an automatic AUR update selected on a Version basis,
  each selected child's actual artifact full version must be **newer than
  the freshly observed installed version** and **at least the observed AUR
  RPC Version**. This uses libalpm comparison including epoch and pkgrel;
  exact equality with RPC Version is not required.
* Stale or insufficient artifacts, installed-state drift, missing or invalid
  evidence, and unavailable comparison authority stop the affected install
  transaction with a nonzero result. Completed earlier work is preserved;
  Moguet does not automatically rebuild, retry, or roll back. The guard
  applies with tracking OFF or ON and does not promise atomic observation
  and package installation.
* The additional dynamic `pkgver()` support is limited to automatic Version
  updates on exact target-less Auto `-Syu` / `-Su`: a supported split
  PackageBase with one selected child and one floating HTTPS Git source can
  use the existing reviewed build path. Recipe acceptance and separate
  explicit source-closure approval remain required. All output artifacts
  are checked, and only the selected child is installed and, when eligible,
  published to provenance.
* This does not add general Legacy dynamic recipe support, upgrade-family /
  registered / explicit build support, multiple Git sources, multiple
  selected children, or new support for overlay, `--needed`, `--rmdeps`,
  preference promotion, or coordinated replacement on that path. Declining
  approval does not silently fall back to Legacy execution.

### Registered AUR diagnostics and GitLab mirror gate

* With tracking OFF, registered AUR `OnlyIfUpdated` now distinguishes
  `VersionComparisonUnavailable`, `NonAurForeign`, and `MetadataUnavailable`
  in English and Japanese instead of reporting a generic unsupported devel
  update. Failure remains fail-closed and nonzero, without starting build,
  install, or provenance publication. Tracking-ON semantics are unchanged.
* The GitLab mirror parity gate verifies the PR head and base refs against
  their exact GitHub SHAs. The Active `mirror-check-gitlab` ruleset requires
  `mirror-parity` on `main` and `develop`. This is a pre-merge parity check;
  it does not guarantee propagation of the new commit created by a merge.
  GitHub remains authoritative and GitHub Actions owns mirror updates.

## 日本語

Moguet v2.12.0は、VCS/develのGit revision trackingをopt-inにし、自動AUR Version更新の
install前guard、registered AUR query診断の修正、GitLab mirror parity gateを追加します。
v2.11.0以前からのbreakingな既定挙動変更を含みます。MINOR分類は
[versioning policy](https://github.com/seekerkrt/moguet/blob/develop/docs/versioning.md)に記録したv2.12.0限定の明示判断であり、
完全な後方互換性を主張するものではありません。

### Tracking policyと移行

* VCS/develのGit revision trackingは**既定でOFF**になります。通常のAUR更新はVCS packageも
  対象に含め、installed full package versionとAUR RPC Versionの比較を維持します。
  VersionOnlyはGit revisionを未観測という意味で、upstream Gitに変更がないという意味ではありません。
* 当回だけ有効にするには`--devel`を使います。対応範囲内で従来相当のtracking policyへ戻すには、
  user configへ次を追加します。

  ```toml
  [updates]
  devel = true
  ```

  configによるONを当回だけ解除するには`--no-devel`を使います。優先順位は
  明示CLI > user config > built-in OFFです。`updates.devel`はTOML booleanの`true` / `false`だけを
  受理し、stringやnumberは受理しません。
* optionの対象はexact target-less Auto `-Syu` / `-Su`、exact target-less `-Qua`、
  `upgrade` / `upgrade-aur` / `upgrade-all`です。例えば`moguet -Syu --devel`は当回のtrackingを
  有効にし、`moguet -Syu --no-devel`は無効にします。source review、tracking bootstrap、build、
  installの承認にはならず、`--noconfirm`もこれらのguardを突破しません。
* 既存configは自動書換えしません。古いbinaryは新しい`[updates]` sectionを未知設定として
  拒否する可能性があるため、**downgrade前にuser configを手動確認してください**。
  既存provenance、state、historyの自動削除・修復・migrationは行いません。

### 自動Version更新guardと限定的なdynamic build対応

* Version basisで選ばれた自動AUR更新では、install前にselected childごとのactual artifactの
  full versionが**freshに観測したinstalled versionより新しく**、かつ**観測済みAUR RPC Version以上**
  であることを要求します。epochとpkgrelを含むlibalpm比較を使い、RPC Versionとの完全一致は要求しません。
* 古い／不足するartifact、installed stateのdrift、証拠の欠落・不正、比較authority不足は、
  対象install transaction前にnonzeroで停止します。完了済みの先行処理は保持し、
  自動rebuild・retry・rollbackはしません。guardはtracking OFF/ONとも適用し、
  観測とpackage installの完全なatomicityは保証しません。
* dynamic `pkgver()`の追加対応は、exact target-less Auto `-Syu` / `-Su`の自動Version更新に限ります。
  selected childが1件、floating HTTPS Git sourceが1件の対応するsplit PackageBaseで、
  既存reviewed build経路を利用できます。recipe acceptanceと別途明示的なsource closure承認を要求し、
  全output artifactを検証して、選択childだけをinstallし、適格な場合だけprovenanceを公開します。
* 一般的なLegacy dynamic recipe、upgrade-family / registered / explicit build、multiple Git source、
  複数selected childへの対応拡大ではありません。この経路でのoverlay、`--needed`、`--rmdeps`、
  preference promotion、coordinated replacementの新しい対応も含みません。
  未承認からLegacy executionへ黙ってfallbackしません。

### Registered AUR診断とGitLab mirror gate

* tracking OFFのregistered AUR `OnlyIfUpdated`で、`VersionComparisonUnavailable`、
  `NonAurForeign`、`MetadataUnavailable`を英日で区別し、genericなdevel非対応と誤表示しなくなります。
  fail-closedとnonzeroを維持し、build、install、provenance publicationを開始しません。
  tracking ONのsemanticsは変更しません。
* GitLab mirror parity gateは、PR head/baseのrefがGitHubのexact SHAと一致することを検証します。
  Activeな`mirror-check-gitlab` rulesetにより、`main`と`develop`で`mirror-parity`がrequiredです。
  これはmerge前のparity確認であり、mergeで新たに生成されるcommitの反映保証ではありません。
  GitHubをauthorityとし、mirror更新はGitHub Actionsが所有します。

# Moguet v2.11.0

This tracked file is the source of truth for release bodies. The English and
Japanese sections for each release describe the same scope.

## English

Moguet v2.11.0 is a MINOR feature release that makes source-build
customization more explicit and reusable, expands the Experimental recipe
patch workflow, adds context-aware shell completion, and includes
release-preparation safety and presentation improvements.

### Explicit source-build preferences

* Plain remote `build <pkg>` continues to use only invocation-local settings.
  `build <pkg> --use-preference` explicitly reuses the saved source-build
  preference for that package. Missing preferences and preference/`V=K`
  conflicts fail before build or package mutation instead of silently falling
  back or defining an implicit merge policy.
* `build <pkg> V=K... --save-preference` can promote the explicit ordered
  assignments to the persistent source-build preference only after the remote
  build/install lifecycle succeeds. Existing entries are not silently
  overwritten, and the values must round-trip exactly through the existing
  preference format before the build begins.
* Preference reuse and promotion remain separate from patch customization.
  Plain one-off builds still do not persist settings automatically.

### Experimental patch customization

* Patch customization now supports a complete explicit workflow around the
  existing build authorities: local association and `build --local
  --use-patches`, registry inspection with `list-patch`, source-aware AUR
  associations, and explicit Apply decisions in `upgrade`, `upgrade-aur`, and
  `upgrade-all`.
* A reviewed ordinary AUR edit can be explicitly saved as generated recipe
  patch material. The accepted upstream baseline and edited content are
  correlated, generated patches are replayed against the expected baseline,
  and successful publication registers the resulting ordered customization
  for later use.
* Persistent reviewed-recipe customization now covers content modifications
  to the root `PKGBUILD` and existing top-level `*.install` files. Changed
  files are represented as an ordered file-per-patch series and the complete
  series must reproduce the accepted edited recipe state.
* The feature remains Experimental. Registration is not automatic selection,
  future Apply requires separate consent, and a selected customization that
  becomes missing, changed, unsafe, unsupported, or unapplicable does not
  silently fall back to a stock build. Add/delete/rename/type/mode changes,
  arbitrary nested source payloads, and binary customization remain outside
  the persistent scope.

### Context-aware shell completion

* Bash, Zsh, and Fish completion gained context-aware dynamic projections for
  supported CLI surfaces instead of relying only on static command and option
  lists.
* Plain sync-package completion can query local repository package prefixes
  without refreshing package databases. Finite typed option values such as
  `--build-mode=` are projected from CLI authority, and delegated pacman
  `-Q` option tokens come from a version-identified bounded upstream snapshot.
* Dynamic provider failure falls back conservatively to the static completion
  surface. Completion does not attempt to infer arbitrary pacman semantics or
  turn runtime package lookup into a package-database mutation.

### Safety, project status, and presentation

* Canonical uninstall handling now recognizes the supported
  `/usr/local/share/man -> ../man` filesystem alias through its dedicated
  validated path instead of rejecting the normal Arch filesystem layout.
  Arbitrary symlink traversal is still rejected.
* Patch-save destination input handling was tightened so invalid or ambiguous
  input does not become an implicit storage choice.
* Current-facing README, project stance, compatibility, contract, development,
  versioning, and man-page wording were re-audited against the implemented
  product. Historical v3 planning no longer reserves the next major version;
  future major-version changes require a concrete compatibility reason.
* Final real-package dogfood identified dense reviewed-source output as a UX
  issue. Review entries, content, acceptance, provenance, and build/install
  outcome groups now have clearer visual spacing without changing wording,
  review authority, acceptance, publication, or execution semantics.

## 日本語

Moguet v2.11.0は、source-build customizationをより明示的かつ再利用可能にし、
Experimentalなrecipe patch workflowを拡張し、context-aware shell completionを追加すると
ともに、release前のsafety / presentation改善をまとめたMINOR feature releaseです。

### Source-build preferenceの明示制御

* 通常のremote `build <pkg>`は引き続きinvocation-localな設定だけを使います。
  `build <pkg> --use-preference`を指定した場合だけ、そのpackageの保存済み
  source-build preferenceを明示的に再利用します。未登録やpreferenceと`V=K`の競合は、
  silent fallbackや暗黙のmerge policyを作らず、build / package mutation前に停止します。
* `build <pkg> V=K... --save-preference`では、remote build/install lifecycleが成功した
  後だけ、明示したordered assignmentをpersistent source-build preferenceへ昇格できます。
  既存entryを黙って上書きせず、build開始前に既存formatでexact round-tripできることも
  要求します。
* preferenceの再利用・昇格とpatch customizationは別authorityのままです。
  通常のone-off buildが自動的に設定を永続化することもありません。

### Experimental patch customization

* patch customizationは、既存build authorityを維持したまま、local associationと
  `build --local --use-patches`、`list-patch`によるregistry確認、source-awareな
  AUR association、`upgrade` / `upgrade-aur` / `upgrade-all`での明示的なApply判断まで
  一連のworkflowとして利用できるようになりました。
* reviewed ordinary AURで受理した編集を、generated recipe patch materialとして明示的に
  保存できます。受理したupstream baselineと編集後contentを相関させ、生成patchを期待baselineへ
  replayして検証したうえで、成功したordered customizationを後日の利用向けに登録します。
* persistentなreviewed-recipe customizationは、root `PKGBUILD`に加えて既存top-level
  `*.install`のcontent modificationにも対応しました。変更fileごとのordered patch seriesとし、
  series全体で受理済みrecipe stateをexactに再現できることを要求します。
* この機能は引き続きExperimentalです。登録しただけでは自動選択せず、future Applyには別の
  consentが必要です。選択後にmaterialがmissing / changed / unsafe / unsupported / apply不能に
  なった場合もstock buildへsilent fallbackしません。add / delete / rename / type / mode変更、
  arbitrary nested source payload、binary customizationはpersistent scope外です。

### Context-aware shell completion

* Bash / Zsh / Fish completionで、staticなcommand / option一覧だけでなく、対応CLI surfaceに
  context-awareなdynamic projectionを追加しました。
* plain sync package completionではpackage DBをrefreshせずlocal repository package prefixを
  queryできます。`--build-mode=`等の有限typed valueはCLI authorityから投影し、delegated
  pacman `-Q` option tokenはversionを特定したbounded upstream snapshotを正とします。
* dynamic providerが失敗した場合は保守的にstatic completionへfallbackします。
  arbitraryなpacman semanticsを推測したり、completion用package lookupをpackage DB mutationへ
  変えたりしません。

### Safety、project status、presentation

* canonical uninstallでは、Arch filesystem layoutで利用される
  `/usr/local/share/man -> ../man`を専用の検証済み経路で扱えるようにし、正常なaliasを
  一律拒否しなくなりました。arbitrary symlink traversalは引き続き拒否します。
* patch保存先の入力規則を明確化し、invalid / ambiguousな入力を暗黙の保存先へ変換しません。
* README、project stance、compatibility、contract、development、versioning、man pageの
  current-facing表現を実装済みproductへ再同期しました。過去のv3 planningだけで次majorを
  予約せず、major version変更はconcreteなcompatibility理由が生じた時点で改めて判断します。
* 最終実package dogfoodでreviewed-source出力の情報密度をUX findingとして確認し、
  review entry、content、acceptance、provenance、build/install outcomeの意味のまとまりへ
  visual spacingを追加しました。wording、review authority、acceptance、publication、
  execution semanticsは変更していません。

# Moguet v2.10.1

This tracked file is the source of truth for release bodies. The English and
Japanese sections for each release describe the same scope.

## English

Moguet v2.10.1 is a PATCH release for pinned source snapshot presentation.

* Normal acceptance output shows the root tag count without listing every tag
  name and raw/peeled object ID. `--details` retains the complete mapping.
* Root tag acquisition, verification, retained build input, and snapshot
  confirmation and execution semantics are unchanged.

## 日本語

Moguet v2.10.1は、pinned source snapshotの表示を改善するPATCH releaseです。

* Normalの承認表示ではroot tag数を示し、tag名とraw/peeled object IDの全件列挙を
  省きます。`--details`ではcomplete mappingを引き続き表示します。
* root tagの取得・検証・build inputとしての保持、snapshotの確認と実行の意味は
  変更しません。

# Moguet v2.10.0

This tracked file is the source of truth for release bodies. The English and
Japanese sections for each release describe the same scope.

## English

Moguet v2.10.0 improves interactive provider selection and makes legacy SONAME
provider metadata clearer.

### Provider selection expressions (#631)

* Ambiguous provider prompts accept multiple numbers separated by spaces or
  commas, inclusive ranges, exclusions, and combined include/exclude expressions.
  Examples include `1 3`, `1,3`, `1-3`, `1-2,4`, `^4`, and `^2-4`.
* Invalid expressions discard the entire input and prompt again. Excluding every
  candidate is invalid rather than a cancellation. An empty input, a cancellation
  command, or EOF still cancels the selection.
* Selection remains within the resolved provider candidate set. Repository and
  AUR providers are not mixed into one selection list, and candidate identity,
  source routing, and the selection-before-mutation boundary remain in force.

### SONAME provider clarity (#632)

* For conservatively recognized legacy SONAME v1 capabilities, Normal candidate
  output shows `[SONAME: 64-bit]` or `[SONAME: 32-bit]`. Detailed output shows
  `soname-class=64-bit` or `soname-class=32-bit`.
* Unknown or non-v1 capabilities are left unannotated rather than guessed. The
  annotation reflects provider metadata, not verification of the actual ELF or
  the requesting dependency's required ABI.
* The annotation does not filter candidates, automatically reuse a 32/64-bit
  counterpart, or change candidate order, numbering, or selection semantics.

## 日本語

Moguet v2.10.0では、対話的なprovider選択を拡張し、legacy SONAMEのprovider metadataを
分かりやすく表示します。

### Provider選択式（#631）

* 複数providerの選択で、空白・comma区切りの複数番号、両端を含むrange、除外、
  includeとexcludeの組み合わせを受け付けます。例は`1 3`、`1,3`、`1-3`、
  `1-2,4`、`^4`、`^2-4`です。
* 無効な式は入力行全体を破棄して再入力を求めます。全候補の除外は取消ではなく
  無効な入力です。空入力、取消command、EOFは従来どおり選択を取り消します。
* 選択は解決済みの同一source候補集合内に限ります。repositoryとAURのproviderを
  一つの選択一覧へ混在させず、candidate identity、source routing、mutation前の
  選択完了という安全境界を維持します。

### SONAME provider表示（#632）

* 保守的に認識できるlegacy SONAME v1 capabilityには、Normalの候補表示で
  `[SONAME: 64-bit]`または`[SONAME: 32-bit]`を添えます。Detailedでは
  `soname-class=64-bit`または`soname-class=32-bit`を表示します。
* 判定できないものやv1以外のcapabilityは推測せず無注記にします。この注記は
  provider metadataの表示であり、実際のELFの検証結果や要求側の必須ABIではありません。
* 注記によるcandidateのfilter、32/64-bit counterpartの自動再利用、候補の順序・
  番号・選択semanticsの変更は行いません。

# Moguet v2.9.1

This tracked file is the source of truth for release bodies. The English and
Japanese sections for each release describe the same scope.

## English

Moguet v2.9.1 is a PATCH release for the presentation of pinned source
snapshot acceptance.

* Normal output is more compact while retaining the selected snapshot identity:
  remote, selector, root commit and tree, and root tag mapping. It also shows
  closure node count, inventory file count, total regular/executable blob bytes,
  and submodule count.
* `--details` retains the existing exact per-node and per-file identities,
  including submodule names, paths, URLs, and parent pins.
* This is a presentation change. Verification, acceptance, routing, build,
  install, and exit semantics are unchanged.

## 日本語

Moguet v2.9.1は、pinned source snapshot acceptanceの表示を整えるPATCH releaseです。

* Normal表示をcompact化しつつ、選択したsnapshotのidentityとしてremote、selector、
  root commit / tree、root tag mappingを保持します。closure node数、inventory file数、
  regular / executable blobのtotal bytes、submodule数も表示します。
* `--details`では、submoduleのname、path、URL、parent pinを含むnodeごと・fileごとの
  既存のexact identityを維持します。
* 変更対象は表示です。verification、acceptance、routing、build、install、exit semanticsは
  変更しません。

# Moguet v2.9.0

This tracked file is the source of truth for release bodies. The English and
Japanese sections for each release describe the same scope.

## English

Moguet v2.9.0 is the final planned MINOR release in the v2.x series. It rounds
out the ordinary AUR-helper foundation built throughout v2, adds supported
dependency cleanup for the bounded remote-AUR build route, makes normal CLI
output substantially more compact while retaining detailed diagnostics, and
simplifies internal responsibility boundaries and release validation before
v3 development begins.

### Dependency cleanup and ordinary AUR workflows

* Remote `build <AUR package> --rmdeps` now supports invocation-owned dependency
  cleanup. Eligibility is based on causal installation evidence rather than a
  broad orphan scan or merely observing that a package appeared during the
  invocation.
* Cleanup remains explicitly bounded: Moguet previews eligible packages, asks
  for confirmation, freshly revalidates the approved set immediately before
  removal, and removes only the exact still-eligible packages. Existing,
  explicit, shared, ambiguous, or otherwise unproven packages are preserved.
  `--noconfirm` is not cleanup approval.
* This support is intentionally limited to the public remote AUR `build` route.
  `-S --aur`, local builds, repository source builds, ordinary update routes,
  and coordinated transition routes do not gain `--rmdeps` support from this
  release.
* Additional production-path evidence covers same-PackageBase child
  dependencies and a controlled two-revision AUR lifecycle with both repository
  and AUR dependencies. Explicit/dependency install reasons are retained across
  the lifecycle.
* The v2 support-completeness audit found no new release-blocking gaps in the
  major ordinary AUR workflows. Less common non-Git source backends and
  externally blocked live documentation evidence remain outside the v2
  completion condition rather than being represented as fully verified support.

### Compact normal output and detailed diagnostics

* `--details` establishes a shared Normal/Detailed presentation boundary across
  supported inspection, build, update and dry-run surfaces. Normal output
  prioritizes operation intent, outcomes and attention-required information;
  Detailed output retains the underlying per-target, authority and diagnostic
  information.
* Long runtime command lines are summarized in normal output while detailed
  presentation can still show the complete executable and arguments. Persistent
  execution logs continue to record the exact command evidence independently of
  terminal presentation.
* `plan` and `deps` now emphasize package structure, readiness, selected
  providers, dependency summaries and exceptional constraint/relation states.
  Routine satisfied or unconstrained detail is aggregated instead of dominating
  normal output.
* Interactive source-aware selection uses a more compact candidate display, and
  package search results are ranked by match quality without changing source
  resolution authority.
* Update presentation is more consistent across ordinary and explicit update
  routes. Final real-system dogfooding also removed per-package `-Qua` progress
  spam, repetitive `UpToDate`/`NoUpdates` lines, and full NoOp target expansion
  from normal dry-run output.
* Affected update and dry-run routes accept `--details` where needed so the
  information removed from normal output remains directly accessible. The
  option changes presentation only; routing, readiness, mutation, execution and
  exit semantics remain identical.
* AUR batch progress wording has been clarified in Japanese, and source-closure
  acquisition failures retain their useful underlying diagnostics at the CLI
  boundary.

### Simpler responsibility and workspace boundaries

* Existing cache identity/repository mismatches no longer trigger automatic
  delete-and-reclone recovery. Moguet detects the mismatch, preserves the
  existing cache, reports an actionable error, and fails closed. Missing caches
  may still be acquired normally.
* Local-source cleanup no longer performs a hidden retry after an explicit
  cleanup failure. The failure remains a terminal, observable result instead of
  being retried implicitly by a later lifetime hook.
* Pinned-source acquisition backing is retained only as long as it is needed to
  establish the accepted source-ready state. Later build/install phases keep the
  required semantic proof without holding unnecessary physical backing.
* Redundant full-tree artifact validation and duplicate reviewed-checkout
  projection were reduced while preserving the validation boundaries that
  protect destructive operations, source identity, review state and final
  mutation.
* These changes formalize the v2 responsibility rule: detect invalid,
  inconsistent or unknown state automatically, but keep recovery explicit.
  Moguet does not expand into continuous same-UID surveillance, a generic
  sandbox, arbitrary automatic repair, or broader security mediation.

### Validation and release workflow

* The long pinned-submodule closure test was split into independent CTest shards
  while preserving the same case set and semantic coverage. The change improves
  scheduler flexibility without claiming an unproven overall performance gain.
* Fragile fixed-count validation ledgers were reduced or replaced by semantic
  membership authorities where appropriate. New validation should demonstrate
  a contract rather than exist only to increase a count.
* A dedicated `release-validate` entrypoint now owns the fresh final-RC sequence:
  candidate/hygiene capture, clean production build, host validation, current
  Arch container validation, live validation, post-run diff checks and final
  candidate recheck. Evidence from an older candidate is not reused after the
  candidate changes.
* Controlled lifecycle validation now exercises representative AUR dependency
  relationships and actual package transactions in isolated environments,
  complementing the ordinary host suite rather than replacing it.
* Repository documentation, completion, localization, man pages and CLI
  authority were kept synchronized as presentation surfaces expanded.

### v2 closeout and project direction

* The documented project stance now describes Moguet primarily as an ordinary
  AUR helper: it respects pacman/libalpm, makepkg and Git as their respective
  authorities; automates decisions when they are sufficiently established;
  asks for explicit input when user authority can resolve the choice; and fails
  closed when correctness cannot be established.
* Review and provenance features are evidence about the source and operation
  Moguet used, not a claim that upstream code or packages are safe.
* v2 deliberately does not require a universal dependency solver, support for
  every VCS/source topology, continuous workspace monitoring, or generic repair
  frameworks before it can be considered complete.
* With the ordinary helper foundation complete, future v3 work can be
  reassessed around Moguet-specific value such as profile and patch workflows
  without retroactively expanding the v2 release boundary.

## 日本語

Moguet v2.9.0は、v2.x seriesで予定している最後のMINOR releaseです。v2を通して整備してきた
「普通に使えるAUR helper」としての土台を仕上げ、限定されたremote AUR build経路での
dependency cleanup、通常CLI表示の大幅なcompact化と詳細diagnosticの両立、内部responsibility
boundaryの簡素化、v3開発前のrelease validation整理をまとめています。

### Dependency cleanupと通常AUR workflow

* remote `build <AUR package> --rmdeps`で、invocation-owned dependencyのcleanupを
  対応しました。cleanup eligibilityは、単にinvocation中にpackageが増えたことや広いorphan
  sweepではなく、そのinvocationがinstallしたことを示すcausal evidenceに基づきます。
* cleanupは明示的に限定されています。eligible packageをpreviewし、利用者の確認を取り、
  removal直前に承認済み集合をfreshに再検証して、その時点でもexactにeligibleなpackageだけを
  削除します。既存、Explicit、shared、ambiguous、その他ownershipを証明できないpackageは
  保持します。`--noconfirm`はcleanup approvalにはなりません。
* この対応はpublicなremote AUR `build` routeに限定しています。`-S --aur`、local build、
  repository source build、通常update route、coordinated transition routeへ
  `--rmdeps` supportを広げるものではありません。
* production-path evidenceを追加し、same-PackageBase child dependencyと、repo dependency /
  AUR dependencyを含むcontrolledな2 revisionのAUR lifecycleを確認しました。
  lifecycleを通してExplicit / Dependency install reasonも保持します。
* v2 support-completeness auditでは、主要なordinary AUR workflowに新しいrelease blockerは
  見つかりませんでした。利用頻度の低いnon-Git source backendや、外部要因で取得できなかった
  live documentation evidenceは、未検証部分を誇張せずv2 completion conditionの外に置きます。

### Compactな通常表示と詳細diagnostic

* supportedなinspection、build、update、dry-run surfaceで、`--details`を軸に
  Normal / Detailed presentation boundaryを整備しました。Normalはoperation intent、結果、
  attention-required情報を優先し、Detailedではper-target、authority、diagnostic等の
  underlying detailを確認できます。
* 長大なruntime command argvはNormalでは要約しますが、Detailedではactual executableと
  complete argumentsを確認できます。persistent execution logはterminal表示とは独立して
  exact command evidenceを保持します。
* `plan` / `deps`はpackage構成、readiness、selected provider、dependency summary、
  exceptionalなconstraint / relation stateを優先します。routineなSatisfied /
  Unconstrained detailはNormalでは集約します。
* interactiveなsource-aware selectionはcandidate表示をcompact化し、package search resultは
  source resolution authorityを変えずmatch qualityでrankingします。
* ordinary / explicit update routeのvisible presentationを揃えました。さらに最終実機dogfoodで
  見つかった`-Qua`のper-package progress spam、`UpToDate` / `NoUpdates`の全件列挙、
  NoOp dry-runでの全target展開をNormalから抑制しました。
* 必要なaffected update / dry-run routeでは`--details`を受理し、Normalから省略した情報へ
  引き続き到達できます。`--details`が変えるのはpresentationだけで、routing、readiness、
  mutation、execution、exit semanticsは変わりません。
* AUR batch progressの日本語を自然な語順へ整理し、source closure取得失敗でも利用可能な
  underlying diagnosticをCLI境界まで保持します。

### Responsibility / workspace boundaryの簡素化

* 既存cacheのidentity / repository mismatchを検出しても、自動delete / reclone recoveryを
  行わなくなりました。既存cacheを保持し、actionable diagnosticを表示してfail closedします。
  cache自体が存在しない場合の通常acquisitionは維持します。
* local-source cleanupの明示的な失敗後にhidden retryを行いません。cleanup failureを
  observableなterminal resultとして保持し、後続lifetime hookで暗黙に再試行しません。
* pinned-source acquisitionのphysical backingはaccepted SourceReady stateを成立させるために
  必要な期間だけ保持します。後続build/installは必要なsemantic proofを保持しつつ、不要になった
  backingを引きずりません。
* artifact cleanupの重複full-tree validationとreviewed checkoutのduplicate projectionを削減し、
  destructive operation、source identity、review state、final mutationを守るvalidation boundaryは
  維持しました。
* v2のresponsibility ruleとして、invalid / inconsistent / unknown stateの検出は自動、
  recoveryはexplicitとします。continuousなsame-UID surveillance、generic sandbox、
  arbitrary automatic repair、より広いsecurity mediationへ責任範囲を拡張しません。

### Validationとrelease workflow

* 長時間だったpinned-submodule closure testを独立したCTest shardへ分割し、同じcase集合と
  semantic coverageを維持しました。scheduler flexibilityを高めますが、suite全体の恒久的な
  performance改善が証明されたとは主張しません。
* fragileなfixed-count validation ledgerを必要に応じて簡素化し、semantic membership authorityへ
  置き換えました。新しいvalidationは単に件数を増やすためではなく、contractを証明するために
  追加する方針を明文化しました。
* fresh final RCを一括検証する`release-validate` entrypointを追加しました。candidate / hygiene
  capture、clean production build、host validation、current Arch container、live validation、
  post-run diff check、candidate recheckを一つのrelease epochとして扱います。candidateが変わった
  場合、古いcandidateのPASS evidenceは再利用しません。
* controlled lifecycle validationで代表的なAUR dependency relationとactual package transactionを
  isolated environment上で検証し、通常host suiteを置き換えず補完します。
* presentation surfaceの拡張に合わせてrepository docs、completion、localization、man page、
  CLI authorityを同期しました。

### v2 closeoutと今後のproject direction

* project stanceでは、Moguetを第一にordinary AUR helperとして位置づけました。
  pacman/libalpm、makepkg、Gitそれぞれのauthorityを尊重し、十分に判断できる場合は自動で進め、
  user authorityで確立できる場合は明示入力を求め、correctnessを確立できない場合はfail closedします。
* review / provenanceはMoguetが利用したsourceやoperationについてのevidenceであり、
  upstream codeやpackage自体の安全性を保証するものではありません。
* universal dependency solver、全VCS/source topology対応、continuous workspace monitoring、
  generic repair frameworkをv2 completionの必須条件にはしません。
* ordinary helperとしてのv2の土台を完成させたうえで、今後のv3ではprofile / patch workflow等の
  Moguet固有の価値を改めて査定できます。v3のためにv2 release boundaryを後から無制限に
  広げることはしません。

# Moguet v2.8.0

This tracked file is the source of truth for release bodies. The English and
Japanese sections for each release describe the same scope.

## English

Moguet v2.8.0 is a MINOR feature and correctness release. It completes major
parts of everyday system/AUR updates and supported devel package migration,
with stronger exact-source builds and fixes found during real package use.

### System and AUR updates

* Exact target-less `moguet -Su` now joins `moguet -Syu` in the combined system
  and normal installed-AUR update workflow. `-Su` does not refresh sync databases;
  use `-Su --repo` for repository-only behavior. Normally the repository upgrade
  completes first, then Moguet observes installed packages and AUR metadata afresh.
  AUR failure after repository completion remains a non-zero partial outcome.
* Read-only preflight and dry-run now show possible repo/AUR exact-version locks.
  Failure diagnostics can also retain this evidence without presenting it as a
  confirmed cause or losing the original repository error.
* For a single unambiguous, supported lock, the ordinary Auto route can offer an
  explicitly confirmed transition: remove only the affected foreign consumer,
  perform the full repository system upgrade, rebuild/install its AUR replacement,
  and verify the exact installed relation. Fresh matching evidence and normal
  dependency checks are required; the original install reason is preserved.
  `--noconfirm` is not approval. This is non-atomic: a later failure can leave the
  consumer absent, and completed phases are reported without automatic rollback.

### Devel tracking and migration

* Interactive target-less `-Syu` / `-Su` can offer a default-No tracking bootstrap
  for an independent installed devel package with genuinely missing provenance.
  Explicit migration acceptance, full recipe review, a supported build, exact
  installation and successful provenance publication establish the baseline.
  Existing cache contents, package versions and other helpers' history are not
  adopted as proof; corrupt, unsafe or mismatched records are not repaired this way.
* After a valid baseline, unchanged supported upstream revisions remain
  `UpToDate`; a changed root revision is reported as `UpdateAvailable(GitRevision)`.
  Ordinary split PackageBases are built once, with only selected children
  installed and tracked. Unrequested siblings are not installed automatically.
* Production-path fixtures cover representative `tree-sitter-cli-git`,
  `wezterm-git` and `xpadneo-dkms-git` source/packaging topologies. Repairs to the
  authoritative path also enabled successful real WezTerm dogfooding. This does
  not extend support to arbitrary VCS transports or package layouts.

### Exact Git sources and native builds

* Missing-baseline bootstrap now uses the evaluated source selection, an exact
  root revision and recursively parent-pinned submodules. Separate explicit
  review selects that upstream snapshot as build input, then a deterministic
  source-ready workspace enters the common authoritative build/install path
  through native `makepkg`. Recipe-local inputs retain full content review;
  upstream snapshot acceptance is not a source-code safety certification.
* The supported subset handles one floating HTTPS Git root, declared package
  children, multiple declared architectures, bounded recipe-local patch/config
  inputs, and supported recursive submodule layouts. Architecture-qualified
  sources, other VCS transports and arbitrary PKGBUILD behavior remain outside
  this contract. Binary or large upstream assets alone no longer prevent review.
* Exact root Git tag mappings are retained and checked for tag-dependent
  `pkgver()` builds. Valid Git commit-graph indexes and auxiliary `SRCDEST` caches
  can coexist with the retained native mirror. Tag-only changes with an unchanged
  root revision do not add a new update-detection mode.
* Legitimate generated build output no longer consumes the immutable 1 GiB
  source-authority byte budget during prepared/post-build checks and subsequent
  cleanup. Structural traversal limits and Git, submodule, tag, ownership and
  containment checks remain enforced.

### Persistent state, resources and diagnostics

* Reviewed-source and devel provenance history no longer treats kernel device
  number renumbering as a persistent lineage change. Live identity and concurrent
  replacement checks remain intact.
* Trusted cache cleanup no longer holds file descriptors proportional to the
  total entry count. It retains bounded traversal and fail-closed deletion checks.
  Filesystems/runtimes unable to prove the required object generation can now
  refuse cleanup, even where a smaller cache previously worked.
* Package-level AUR preparation failures preserve the available reviewed-source
  reason. Cancellation retains completed results and unattempted work instead
  of losing the partial outcome, including during closure review.
* AUR search/info descriptions and info maintainer text neutralize terminal
  controls while preserving ordinary Unicode. Version comparison also rejects
  failed or malformed `vercmp` results conservatively; this is robustness
  hardening, not a newly demonstrated package-version ordering bug.

### Documentation and validation

* Repository Markdown hygiene now has explicit, narrow exceptions for historical
  release headings and stable anchors. Public documentation describes the new
  update, migration and compatibility boundaries in English and Japanese.
* Host CTest scheduling uses bounded parallelism while retaining required
  serialization, test isolation and the distinct host/container/live validation
  stages.

## 日本語

Moguet v2.8.0は機能追加とcorrectness改善を含むMINOR releaseです。日常的なsystem/AUR更新と、
対応するdevel package移行の主要部分を完成させ、exact source buildの強化と実packageの利用で
見つかった問題の修正をまとめています。

### SystemとAURの更新

* targetを指定しないexactな`moguet -Su`も、`moguet -Syu`と同じsystem + normal installed-AUR
  更新へ接続しました。`-Su`はsync DBをrefreshしません。repositoryだけを更新する場合は
  `-Su --repo`を使います。通常はrepository upgradeを先に完了し、その後にinstalled packageと
  AUR metadataを新しく観測します。repository完了後のAUR failureはnon-zeroのpartial outcomeです。
* read-only preflightとdry-runで、repo/AUR間のexact-version lockの可能性を表示します。
  failure後の診断も、この根拠を確定した原因と扱わず、元のrepository errorを保って提示できます。
* 単一で曖昧さのない対応範囲内のlockでは、通常のAuto routeが明示確認付きの移行を提示できます。
  対象foreign consumerだけを削除し、repository全体のsystem upgrade、AUR replacementの
  rebuild/install、installed exact relationの検証へ進みます。確認時と一致するfreshな根拠と
  通常のdependency checkを要求し、元のinstall reasonを保持します。`--noconfirm`は承認では
  ありません。移行はnon-atomicで、後段failureによりconsumerが未導入のまま残る場合があります。
  完了済みphaseを報告し、自動rollbackは行いません。

### Devel追跡と移行

* 対話的なtarget-less `-Syu` / `-Su`で、provenanceが実際に欠けている独立したinstalled devel
  packageにdefault-Noのtracking bootstrapを提示できます。明示的な移行承認、recipe全体の
  review、対応build、exact install、provenance publicationの成功によってbaselineを作ります。
  cache内容、package version、他helperの履歴を証明として採用せず、破損・unsafe・不整合な
  recordの修復にも使いません。
* 有効なbaselineができた後は、対応upstream revisionが同じなら`UpToDate`を保ち、root revisionの
  変化を`UpdateAvailable(GitRevision)`として表示します。通常のsplit PackageBaseは1回だけbuildし、
  選択したchildだけをinstall・追跡します。未選択のsiblingを自動導入しません。
* production経路のfixtureは、代表的な`tree-sitter-cli-git`、`wezterm-git`、`xpadneo-dkms-git`の
  source/packaging構成をカバーします。authoritative経路の修正により、実WezTermのdogfoodも
  成功しました。任意のVCS transportやpackage構成への対応を意味するものではありません。

### Exact Git sourceとnative build

* baselineがない状態からのbootstrapでは、評価済みsource selection、exact root revision、
  各parentが固定したrecursive submoduleを使います。別途明示的なreviewでupstream snapshotを
  build inputとして選び、決定的に構築したsource-ready workspaceをnative `makepkg`経由で
  共通のauthoritative build/install経路へ渡します。recipe-local inputは引き続き内容全体をreviewし、
  upstream snapshotの承認をsource codeの安全性保証とは扱いません。
* 対応範囲は、単一のfloating HTTPS Git root、宣言済みpackage children、複数の宣言architecture、
  上限付きのrecipe-local patch/config input、対応するrecursive submodule構成です。
  architecture-qualified source、他のVCS transport、任意のPKGBUILD動作はこの契約の対象外です。
  upstreamにbinaryや大きなassetがあることだけではreviewを拒否しません。
* tag依存の`pkgver()`に必要なexact root Git tag mappingを保持・検証します。正規のGit
  commit-graph indexや補助的な`SRCDEST` cacheも、保持したnative mirrorと共存できます。
  root revisionが同じtag-only変更を検出する新しい更新modeは追加しません。
* prepared/post-build検証と後続cleanupでは、正当なbuild生成物をimmutable source authority用の
  1 GiB byte budgetへ算入しません。構造走査の上限とGit、submodule、tag、所有権、containmentの
  検証は維持します。

### 永続状態、resource、diagnostic

* reviewed-sourceとdevel provenanceの履歴で、kernelのdevice番号付け替えを永続lineageの変化と
  扱わなくなりました。live identityと並行置換の検証は維持しています。
* trusted cache cleanupでentry総数に比例するfile descriptorを保持しません。上限付き走査と
  fail-closedな削除検証を維持します。必要なobject generationを証明できないfilesystem/runtimeでは、
  従来は小さなcacheで成功した場合でもcleanupを拒否し得ます。
* package単位のAUR準備失敗で、利用可能なreviewed-sourceのreasonを保持します。closure reviewを
  含むcancel時にも完了済み結果と未実行部分を残し、partial outcomeを失いません。
* AUR search/infoのdescriptionとinfoのmaintainer textは、通常のUnicodeを保ちながらterminal
  controlを無害化します。version比較も失敗・不正形式の`vercmp`結果を保守的に拒否します。
  これはrobustness強化であり、新たに実証されたpackage version順序のbug修正とは扱いません。

### 文書とvalidation

* repositoryのMarkdownを整理し、historical release見出しやstable anchorに狭い明示例外を
  設けました。public docsも新しい更新・移行・互換性境界を英日で説明しています。
* host CTestを上限付きで並列実行し、必要な直列化、test隔離、host/container/live validationの
  各段階を維持します。

# Moguet v2.7.1

This tracked file is the source of truth for release bodies. The English and
Japanese sections for each release describe the same scope.

## English

Moguet v2.7.1 is a maintenance release for v2.7.0. It fixes issues found by
post-release use and audit without widening Moguet's supported workflows.

### Correctness and diagnostics

* Known devel `RequiresCheck` reasons no longer fall through to an unexpected
  `logic_error` during ordinary presentation. The suffix-only diagnostic stays
  specialized, other known reasons use the existing generic attention message,
  and genuinely unknown enum values remain hard failures.
* Source update checks now include a positive `.SRCINFO` `epoch` in the full
  package version. This prevents source-preference update decisions from
  ignoring an epoch that changes Arch package version ordering.
* AUR single-package `info` now distinguishes query, transport, configuration,
  HTTP, and empty-response failures from a confirmed missing package. Query
  failures are no longer presented as `AUR package not found`.

### Legacy artifact installation hardening

* Legacy artifact installation now binds metadata inspection and installation
  to invocation-owned sealed archive content instead of trusting a later reopen
  of the original workspace pathname.
* Archive and signature bytes are snapshotted before metadata inspection, the
  original retained object is revalidated, and the trusted helper consumes the
  verified sealed content through private staging.
* The associated CLI validation path is isolated from real `sudo`, helper, and
  `pacman` execution and fails closed if its test adapter is unavailable.

### Validation fixes

* Negative compile checks now run their target compiler under a stable C locale,
  avoiding locale-dependent diagnostic matching.
* The reviewed-devel PTY harness now has explicit no-input behavior and a
  bounded inner/outer timeout hierarchy, preventing accidental indefinite input
  waits during release validation.

### Post-release audit

* The v2.7 post-release audit in #537 is complete. Its confirmed v2.7.1 blocker
  findings are fixed in this release.
* Remaining non-blocking follow-ups are tracked separately in #545 and #546.
  The unresolved `vercmp` product-impact investigation remains in #547 and is
  not treated as a confirmed v2.7.1 blocker.

## 日本語

Moguet v2.7.1はv2.7.0向けのmaintenance releaseです。対応workflowを拡大せず、
release後の実利用と監査で確認した不具合・安全境界を修正します。

### Correctnessとdiagnostic

* 既知のdevel `RequiresCheck` reasonが通常presentationでunexpected `logic_error`へ
  落ちないよう修正しました。suffix-only用の専用diagnosticは維持し、その他の既知reasonは
  既存generic attention messageを使います。未知enum valueは引き続きhard failureです。
* source update checkでpositiveな`.SRCINFO` `epoch`をfull package versionへ含めます。
  Arch package version orderingへ影響するepochをsource-preference更新判定が無視しません。
* AUR single-package `info`でquery / transport / configuration / HTTP /
  empty-response failureとconfirmed missing packageを区別します。query failureを
  `AUR package not found`として表示しません。

### Legacy artifact installのhardening

* legacy artifact installでは、元workspace pathnameを後から再openして信頼せず、
  metadata inspectionとinstallをinvocation-ownedなsealed archive contentへ束縛します。
* metadata inspection前にarchive/signature bytesをsnapshotし、元のretained objectを
  再検証したうえで、trusted helperは検証済みsealed contentをprivate staging経由で使います。
* 関連CLI validationはreal `sudo` / helper / `pacman`へ到達しないtest adapterへ隔離し、
  adapterが利用不能ならfail closedします。

### Validation fix

* negative compile checkのtarget compilerをstable C localeで実行し、
  diagnostic matchingがlocaleへ依存しないようにしました。
* reviewed-devel PTY harnessへ明示的なno-input behaviorとinner / outer timeout階層を追加し、
  release validation中の意図しないinput待ちをboundedにしました。

### Post-release audit

* #537 のv2.7 post-release auditは完了し、v2.7.1 blockerとして確定したfindingは
  このreleaseで修正済みです。
* 残るnon-blocking follow-upは #545 / #546 で追跡します。
  `vercmp`の製品影響が未確定な調査は #547 で継続し、confirmedなv2.7.1 blockerとは扱いません。

# Moguet v2.7.0

This tracked file is the source of truth for release bodies. The English and
Japanese sections for each release describe the same scope.

## English

Moguet v2.7.0 adds authoritative Git revision tracking for a limited set of
installed devel packages. It ties update assessment to the source that Moguet
actually built and installed, and makes unavailable package metadata explicit
instead of treating it as confirmed absence.

### Authoritative devel Git tracking

* Supported devel packages can be assessed for upstream Git changes even when
  their package version has not increased. Normal AUR updates, registered AUR
  updates, `-Qua`, and the corresponding dry-run routes share this assessment.
* A newer AUR RPC package Version retains precedence without a Git query.
  For the same or an older RPC Version, Git assessment can refine the result
  only after validating the provenance tip, fresh installed binding, and
  current reviewed recipe/source identity. Local state is checked again after
  a successful remote observation.
* Matching remote and actually built Git OIDs mean `UpToDate`; a differing OID
  produces `UpdateAvailable` with a Git-revision basis. Git OID equality does
  not imply semantic-version ordering, ancestry, or a package-version increase.
  `-Qua` and plan output distinguish Git changes from version changes.
* Missing or invalid local proof remains `RequiresCheck`; a remote observation
  failure remains `Unknown`. Neither authorizes an automatic build. Registered
  AUR `OnlyIfUpdated` evaluates this state before a version-only shortcut;
  its `RequiresCheck` rebuild confirmation defaults to No and does not replace
  source review.

### Supported scope and migration

* The initial authoritative route requires an explicitly reviewed and pinned
  AUR recipe, no observed editor overlay, and exactly one floating,
  architecture-independent HTTPS Git source using default HEAD or an exact
  branch. Additional sources must be reviewed, tracked regular local files.
* It supports a non-split package with exactly one package name, selected
  child, produced artifact, and actually installed child. Extra debug-package
  output is outside this subset; Moguet does not silently override makepkg's
  debug policy. Other VCS implementations/transports, full split provenance,
  arbitrary PKGBUILD shell proofs, and external build-history adoption are
  outside this release's authoritative tracking scope.
* Provenance uses schema v1 in a separate XDG state namespace from reviewed
  source state. Existing valid records still require current-state
  revalidation. Future schemas and corrupt or unsafe history fail closed;
  the updater does not repair records, adopt history, or create a missing
  baseline from cache, installed metadata, or another helper's records.
* A first baseline requires an explicitly reviewed supported build, an actual
  installation, and successful provenance publication. `--noconfirm` and
  non-interactive use do not supply review authority. An external reinstall
  can invalidate historical provenance even at the same package version.

### Installation and provenance safety

* Reviewed recipe identity, actual upstream source revision, built artifact,
  installed binding, and persistent provenance remain distinct. The build
  uses invocation-owned recipe and build directories, evaluates source
  metadata in that context, and proves the actual source and artifact instead
  of treating a planning-time remote OID as the built revision.
* Publication requires an actual selected-artifact Install/Upgrade receipt
  and a fresh installed binding after the transaction; `pacman -U` exit 0
  alone is insufficient. A `--needed` skip does not manufacture a new proof
  or publish a new baseline. Once authoritative execution starts, it does not
  fall back to a legacy build route.
* Installation, proof, publication, and cleanup outcomes remain separate.
  Installation success followed by failed or uncertain publication, or a
  cleanup failure, is retained as a non-zero partial outcome. It does not
  erase the successful installation or claim a rollback; later work remains
  unattempted.
* Dry-run uses the same read-only assessment without checkout, PKGBUILD
  evaluation, build, installation, or publication. Repository-only `-Syu`,
  standalone `plan`, and `deps` do not acquire a new devel Git query or
  execution side effect.

### Metadata failure handling

* Auto `-Si` falls back to AUR only on confirmed repository `NotFound`.
  Unavailable metadata is reported as failure; the affected target is not
  sent to AUR or included in later pacman operands. Independent targets can
  continue through their existing routes.
* `revert` checks each target's repository metadata before deleting its saved
  source-build preference. Failed targets retain their preferences and are
  excluded from the grouped binary reinstall. Independent successful targets
  continue, with failures reflected in the final non-zero result.

### Diagnostics and presentation

* Terminal-facing opaque text in plans, runtime diagnostics, and reviewed
  source output follows a shared UTF-8 policy. Valid ordinary Unicode is
  preserved; invalid bytes, control characters, backslashes, line/paragraph
  separators, bidirectional controls, and U+FEFF are rendered as visible
  uppercase `\xHH` bytes. Display escaping does not change package identity,
  path operations, dependency decisions, subprocess arguments, or exit status.
* AUR info displays an unavailable installed state with a warning instead of
  asserting `no`. Auto search adds `[installed]` only from a successfully read
  foreign inventory; unavailable inventory produces a warning and omits the
  annotation. These optional-display failures do not change the underlying
  search/info success policy. AUR-only search avoids installed/repository
  metadata queries.
* Reviewed-source generation status uses clearer user-facing wording.

### Developer, build, and validation changes

* CMake policy choices are explicit while the minimum remains 3.18:
  CMP0200 uses NEW where available, and CMP0156/CMP0181 retain OLD semantics.
  This preserves the existing external linker-flag and library-ordering
  contracts without a blanket policy-version increase.
* The installed acceptance fixture now has a host compile/link gate included
  in repository validation. It catches declaration drift before container
  acceptance while retaining `EXCLUDE_FROM_ALL`; fixture runtime and actual
  transaction/publication acceptance remain owned by the container lanes.
* `.editorconfig` and `.gitattributes` establish editor and line-ending
  conventions without changing production behavior.

## 日本語

Moguet v2.7.0は、限定したinstalled devel packageにauthoritativeなGit revision
trackingを追加します。Moguetが実際にbuild/installしたsourceへupdate assessmentを
束縛し、package metadataの取得不能を確認済みの不在として扱わず、明示します。

### Authoritative devel Git tracking

* 対応devel packageでは、package versionが増加していなくてもupstream Gitの変更を
  評価できます。normal AUR update、registered AUR update、`-Qua`、対応するdry-runは
  このassessmentを共有します。
* AUR RPC package Versionがnewerなら、Git queryを行わず通常のVersion authorityを
  優先します。same/olderの場合だけ、provenance tip、fresh installed binding、current
  reviewed recipe/source identityの一致を確認してGit assessmentで補完します。
  remote observation成功後にはlocal stateを再確認します。
* remote OIDと実際にbuildしたGit OIDが一致すれば`UpToDate`、異なればGit revisionを
  根拠とする`UpdateAvailable`です。Git OIDの一致・差分をsemantic versionの大小、
  ancestry、package version増加へ読み替えません。`-Qua`とplan出力もGit差分と
  version変更を区別します。
* local proof不足・不正は`RequiresCheck`、remote observation failureは`Unknown`として
  保持し、どちらもautomatic buildを許可しません。registered AUR `OnlyIfUpdated`は
  version-only shortcutより先にこの状態を評価します。`RequiresCheck`のrebuild確認は
  default-Noであり、source reviewを代替しません。

### 対応範囲とmigration

* 初期authoritative routeは、明示的にreview/pinしたAUR recipe、observed editor overlayなし、
  architecture-independentなfloating HTTPS Git source 1件を要求します。selectorはdefault
  HEADまたはexact branchだけです。追加sourceはreviewed・trackedのregular local fileに限ります。
* non-splitで、pkgname、selected child、produced artifact、actually installed childが
  それぞれ1件のpackageに対応します。追加debug package outputは対象外であり、Moguetは
  makepkgのdebug policyを暗黙に上書きしません。他VCS/transport、full split provenance、
  arbitrary PKGBUILD shell proof、external build history adoptionは今回のauthoritative
  tracking scopeに含みません。
* provenanceはreviewed-source stateと別のXDG state namespaceにschema v1で保存します。
  既存のvalid recordにもcurrent stateの再検証が必要です。future schema、corrupt/unsafe
  historyはfail closedとし、updaterはrecord修復、history adoption、cache・installed metadata・
  他helperのrecordからのmissing baseline自動生成を行いません。
* 初回baselineには、明示的にreviewした対応build、実install、provenance publication成功が
  必要です。`--noconfirm`やnon-interactive実行からreview authorityは作りません。
  external reinstallは同じpackage versionでもhistorical provenanceを失効させることがあります。

### Installとprovenanceの安全境界

* reviewed recipe identity、actual upstream source revision、built artifact、installed binding、
  persistent provenanceを別々に保持します。buildはinvocation-ownedなrecipe/build directoryを
  使い、同じcontextでsource metadataを評価してactual source/artifactを証明します。
  planning時のremote OIDをbuilt revisionへ流用しません。
* publicationには、selected artifactのactual Install/Upgrade receiptとtransaction後のfresh
  installed bindingが必要です。`pacman -U`のexit 0だけでは不十分です。`--needed` skipから
  新proofやbaseline publicationを捏造しません。authoritative execution開始後はlegacy build
  routeへfallbackしません。
* install、proof、publication、cleanupの結果を別に保持します。install成功後のpublication
  failure・outcome unknownやcleanup failureは、non-zeroのpartial outcomeです。成功したinstallを
  消したりrollbackを主張したりせず、後続workは未実行として保持します。
* dry-runは同じread-only assessmentを使い、checkout、PKGBUILD評価、build、install、publicationを
  行いません。repository-only `-Syu`、standalone `plan`、`deps`へ新しいdevel Git queryやexecutionの
  副作用を追加しません。

### Metadata failureの扱い

* Auto `-Si`はrepositoryでconfirmed `NotFound`の場合だけAURへfallbackします。
  metadata取得不能はfailureとして報告し、対象をAURへ送らず、後段pacman operandにも含めません。
  独立targetは既存routeで続行できます。
* `revert`は各targetのrepository metadataを確認してからsaved source-build preferenceを
  削除します。失敗targetのpreferenceを保持し、grouped binary reinstallから除外します。
  独立した成功targetは続行し、失敗は最終non-zero resultへ反映します。

### 診断と表示

* plan、runtime diagnostic、reviewed-source出力のterminal-facingなopaque textで、共通の
  UTF-8 policyを使います。通常のvalid Unicodeを維持し、invalid byte、control character、
  backslash、line/paragraph separator、bidi control、U+FEFFをuppercase `\xHH` byteとして
  可視化します。表示escapeをpackage identity、path操作、dependency判断、subprocess引数、
  exit statusのauthorityへ戻しません。
* AUR infoはinstalled stateの取得不能を`no`と断定せず、取得不能表示とwarningを出します。
  Auto searchの`[installed]`は成功したforeign inventoryだけを根拠とし、取得不能時はwarningと
  ともにannotationを省略します。これらoptional表示の失敗はsearch/info本体の成功規則を
  変更しません。AUR-only searchはinstalled/repository metadataをqueryしません。
* reviewed-source generation statusの利用者向けwordingを明確にします。

### 開発・build・validationの変更

* CMake minimum 3.18を維持し、利用可能な場合にCMP0200=NEW、CMP0156/CMP0181=OLDを
  明示します。policy versionの一括引き上げを行わず、external linker flagsとlibrary orderingの
  既存契約を保持します。
* installed acceptance fixtureのhost compile/link gateをrepository validationへ追加します。
  container acceptanceより前にdeclaration driftを検出し、`EXCLUDE_FROM_ALL`を維持します。
  fixture runtimeとactual transaction/publication acceptanceのownerはcontainer laneのままです。
* `.editorconfig`と`.gitattributes`でeditor・改行規約を整備し、production behaviorは変更しません。

# Moguet v2.6.0

This tracked file is the source of truth for release bodies. The English and
Japanese sections for each release describe the same scope.

## English

Moguet v2.6.0 includes a behavior-changing compatibility correction for the
exact target-less `moguet -Syu` command. It now follows ordinary AUR-helper
expectations while keeping Moguet's saved source-build preferences behind the
explicit source-aware `upgrade*` workflows.

### Ordinary AUR-helper `-Syu`

* Before v2.6.0, exact target-less `moguet -Syu` performed only the official
  repository system update.
* Starting with v2.6.0, it performs the official repository system update and,
  only after success, obtains a fresh installed-foreign/AUR inventory and runs
  the normal installed-AUR update.
* The combined meaning applies only to the exact canonical target-less token.
  Alternate or separated modifiers and target-bearing forms retain their
  existing routing and do not start an installed-AUR sweep.
* `--needed` is initially the only supported pacman semantic option for Auto
  combined `-Syu` and applies only to the repository transaction. Other
  pacman semantic options or unsupported argument forms fail before repository
  mutation instead of silently running only the repository phase.
* `moguet -Syu --aur` remains unsupported. The AUR-only source-aware operation
  remains `moguet upgrade-aur`.

### Saved source-build preference boundary

* Actual and dry-run `moguet -Syu` do not snapshot, enumerate, or read the
  source-preference directory, attempt a PackageBase fallback preference, or
  apply a preference-derived environment. Valid, invalid, unreadable, or
  failing saved preferences do not affect the normal AUR phase.
* `moguet upgrade`, `moguet upgrade-aur`, and `moguet upgrade-all` remain
  explicit source-aware workflows and continue to check and apply saved
  source-build preferences strictly.
* `upgrade-aur` remains AUR-only in the sense that it does not run the
  repository system update; it does not ignore saved preferences.

### Independent devel `RequiresCheck` localization

* In ordinary exact target-less `moguet -Syu`, an independent devel target
  whose update status is `RequiresCheck` is skipped with a non-blocking
  warning. It does not prevent unrelated normal AUR updates from continuing,
  and the aggregate can exit successfully when no other hard failure exists.
* `RequiresCheck` remains an unverified package-state observation. It is not
  rewritten as `UpToDate` or `NoChange`, and it never authorizes an automatic
  update, including with `--noconfirm`.
* If another update candidate requires that target through a dependency,
  provider, or required-child relation, the affected root retains a typed
  blocker and the operation remains non-zero.
* `upgrade-aur` and `upgrade-all`, including dry-run, retain their strict
  whole-operation `RequiresCheck` blocker behavior.

### Sequential outcome and dry-run freshness

* Repository and AUR work are separate sequential transactions, not one atomic
  transaction. A repository failure leaves AUR work unattempted. A later AUR
  blocker, execution failure, or cleanup failure is non-zero partial
  completion and does not roll back the completed repository transaction.
* Cleanup state remains distinct from installation outcome, inconsistent
  aggregate results fail closed, and AUR `NoUpdates` alone does not make the
  whole repository-bearing operation `NoOp`.
* `moguet --dry-run -Syu` displays the repository intent separately from the
  normal-AUR intents. Its AUR assessment is based on the current installed
  state; actual execution does not reuse that observation and re-evaluates AUR
  authority after the repository upgrade succeeds.

### Migration

* To keep the former repository-only behavior, use `moguet -Syu --repo`. The
  semantic selector is not forwarded to pacman, compatible repository
  pass-through is preserved, and no AUR, preference, cache, Git, makepkg, or
  source-runner work is started.
* For Moguet's source-aware update behavior, use `moguet upgrade`,
  `moguet upgrade-aur`, or `moguet upgrade-all` according to the required
  repository/AUR scope.

## 日本語

Moguet v2.6.0では、exact target-less `moguet -Syu`にbehavior-changingな
compatibility correctionを行います。通常のAUR helperとして期待されるupdateへ合わせつつ、
Moguetのsaved source-build preferenceは明示的なsource-aware `upgrade*` workflowだけで
扱います。

### 通常のAUR helper `-Syu`

* v2.6.0より前のexact target-less `moguet -Syu`はofficial repository system updateだけを
  実行していました。
* v2.6.0以降はofficial repository system updateを実行し、その成功後にだけfreshな
  installed-foreign / AUR inventoryを取得してnormal installed-AUR updateを実行します。
* combined semanticsを持つのはexact canonical target-less tokenだけです。alternate /
  separated modifierやtarget-bearing formはexisting routingを維持し、installed-AUR sweepを
  開始しません。
* Auto combined `-Syu`でinitially対応するpacman semantic optionは`--needed`だけで、
  repository transactionだけへ適用します。他のpacman semantic optionやunsupported
  argument formはrepository mutation前にfail closedし、repository phaseだけを黙って実行
  しません。
* `moguet -Syu --aur`はunsupportedのままです。AUR-onlyのsource-aware operationは
  `moguet upgrade-aur`です。

### saved source-build preferenceの境界

* actual / dry-runの`moguet -Syu`はsource-preference directoryのsnapshot、列挙、read、
  PackageBase fallback preference、preference-derived environment適用を行いません。valid、
  invalid、unreadable、failureとなるsaved preferenceはnormal AUR phaseへ影響しません。
* `moguet upgrade`、`moguet upgrade-aur`、`moguet upgrade-all`は明示的なsource-aware
  workflowのままで、saved source-build preferenceを引き続きStrictに確認・適用します。
* `upgrade-aur`のAUR-onlyはrepository system updateを行わないことを意味し、saved
  preferenceを無視する意味ではありません。

### independent devel `RequiresCheck`の局所化

* 通常のexact target-less `moguet -Syu`では、update statusが`RequiresCheck`の
  independent devel targetをnon-blocking warning付きでskipします。unrelatedなnormal AUR
  updateは継続し、他にhard failureがなければaggregateはsuccess / exit 0になれます。
* `RequiresCheck`は未検証のpackage-state observationのままです。`UpToDate` / `NoChange`へ
  書き換えず、`--noconfirm`を含めautomatic updateのauthorityにはしません。
* 別のupdate candidateがdependency、provider、required-child relationとしてそのtargetを
  必要とする場合は、affected rootのtyped blockerを維持してoperationをnon-zeroにします。
* `upgrade-aur` / `upgrade-all`とそのdry-runは、strictなwhole-operation
  `RequiresCheck` blocker behaviorを維持します。

### sequential outcomeとdry-run freshness

* repository / AUR workは別のsequential transactionであり、単一atomic transactionでは
  ありません。repository failure時はAUR workを開始しません。後続AUR blocker、execution
  failure、cleanup failureはnon-zeroのpartial completionで、完了済みrepository transactionを
  rollbackしません。
* cleanup stateをinstall outcomeへflattenせず、inconsistent aggregateはfail closedです。
  AUR `NoUpdates`だけを根拠にrepository intentを持つoperation全体を`NoOp`と呼びません。
* `moguet --dry-run -Syu`はrepository intentとnormal-AUR intentを分けて表示します。AUR
  assessmentは現在インストールされている状態に基づき、actual executionはobservationを
  再利用せず、repository upgrade成功後にAUR authorityをfreshに再評価します。

### Migration

* 以前のrepository-only behaviorを維持する場合は`moguet -Syu --repo`を使います。semantic
  selectorはpacmanへforwardせず、compatibleなrepository pass-throughを維持し、AUR、
  preference、cache、Git、makepkg、source runnerへ到達しません。
* Moguetのsource-aware updateには、必要なrepository / AUR scopeに応じて
  `moguet upgrade`、`moguet upgrade-aur`、`moguet upgrade-all`を使います。

# Moguet v2.5.0

This tracked file is the source of truth for release bodies. The English and
Japanese sections for each release describe the same scope.

## English

Moguet v2.5.0 is a minor release focused on safer update classification and
cross-source diagnostics. Conventional VCS/devel AUR packages no longer fall
through to a false `UpToDate` result when authoritative revision tracking is
not yet available, and `upgrade-all` can provide a targeted diagnostic for
repo/AUR exact-version dependency locks after a failed system transaction.

This release also establishes substantial invocation-owned dependency-cleanup
authority without enabling unsafe production removal, and makes the repository
C++ formatting authority and changed-file workflow reproducible.

### Conservative VCS/devel AUR tracking

* Conventional devel-package suffixes such as `-git`, `-svn`, `-hg`, `-bzr`,
  `-cvs`, and `-darcs` are treated as candidate evidence rather than proof of
  an available update or an up-to-date state.
* When normal AUR version comparison says an exact AUR package is current but
  PackageBase or installed-child evidence identifies a conventional devel
  candidate, Moguet reports `RequiresCheck` instead of `UpToDate`.
* `moguet -Qua` exposes the package and reason without presenting the state as
  an ordinary version-update arrow.
* `upgrade-aur`, dry-run, and the AUR phase of `upgrade-all` keep
  `RequiresCheck` as a blocker before mutation. `--noconfirm` and non-TTY use
  do not turn that state into an automatic rebuild or implicit approval.
* A normal authoritative AUR version update remains an update candidate even
  when devel evidence is incomplete.
* v2.5.0 does not perform Git remote revision queries, checkout/fetch/reset,
  PKGBUILD evaluation, or build-provenance publication for this classification.
  Authoritative remote revision observation and installed-build provenance are
  deferred to follow-up work.

### Repo/AUR exact-version lock diagnostics

* `upgrade-all` now models cross-source version-lock observations separately
  from a generic system transaction failure.
* After a failed system phase, Moguet can correlate the repository target,
  installed blocker, dependency relation, and available AUR observations and
  present a dedicated diagnostic when the evidence supports that conclusion.
* Missing, incompatible, ambiguous, or failed AUR observations are not
  promoted to a compatible coordinated update.
* Moguet does not bypass pacman dependency checks, use `--nodeps`, choose a
  partial upgrade, or automatically remove/reinstall an AUR package to force
  the transaction through.
* The completed v2.5.0 scope is diagnostic and fail-closed; automatic
  cross-source transaction orchestration is not implied.

### Invocation-owned dependency cleanup foundation

* The cleanup design now explicitly preserves the rule
  `NewlyObserved != InvocationOwned`: a package merely appearing between
  snapshots is not sufficient proof that the current Moguet invocation owns
  its installation.
* A typed cleanup classifier, install-reason-aware local snapshot, BuildPlan
  and lifecycle correlation, transaction identity/outcome records, and
  machine-readable receipt infrastructure now form the cleanup foundation.
* A trusted ALPM receipt path exists for the selected repository-provider
  transaction boundary, while makepkg-internal sync dependency transactions
  and remaining policy/route authority are intentionally deferred.
* Pre-existing, explicit, shared, unverified, or otherwise unprovable packages
  are never promoted to cleanup candidates by guesswork.
* Broad orphan sweeps are not introduced, and `--noconfirm` is not cleanup
  approval.
* Public source-build `--rmdeps` remains unsupported and fail-closed in
  v2.5.0. Production preview, confirmation, mutation-time revalidation, and
  exact removal continue in follow-up work.

### Repository C++ formatting authority

* Add a repository-root `.clang-format` as the project-owned C/C++ formatting
  authority instead of relying on a HOME-level configuration or formatter
  fallback.
* Normalize the tracked C++ baseline under `source/` and `tests/` to that
  authority without intentional semantic changes.
* Add `scripts/format-changed-cpp.sh` for the normal changed-file workflow.
  It formats or checks only tracked `.cpp` / `.hpp` files changed from `HEAD`.
* Untracked C++ is not modified, zero candidates are a normal no-op, and Git
  changed-file detection failure fails closed instead of falling back to a
  repository-wide format operation.
* Developer and AI-agent documentation now share the same changed-file
  formatting contract before normal validation.

## 日本語

Moguet v2.5.0は、update classificationとcross-source diagnosticの安全性を強化する
minor releaseです。authoritativeなrevision trackingがまだ成立していないconventionalな
VCS/devel AUR packageをfalse `UpToDate`へ流さず、`upgrade-all`ではsystem transaction
failure後にrepo/AUR exact-version dependency lockを根拠付きで診断できるようにします。

さらに、invocation-owned dependency cleanupのauthorityを大きく前進させつつ、安全条件が
揃っていないproduction removalは有効化せず、repository C++ formatting authorityと
changed-file workflowも再現可能な形へ統一します。

### conservativeなVCS/devel AUR tracking

* `-git`、`-svn`、`-hg`、`-bzr`、`-cvs`、`-darcs`等のconventionalな
  devel package suffixは、update / up-to-dateの証明ではなくcandidate evidenceとして扱います。
* normal AUR version comparisonではcurrentでも、exact AUR packageかつPackageBase /
  installed childにconventionalなdevel evidenceがある場合、`UpToDate`ではなく
  `RequiresCheck`を返します。
* `moguet -Qua`はpackageとreasonを明示し、通常のversion update arrowへ偽装しません。
* `upgrade-aur`、dry-run、`upgrade-all`のAUR phaseでは`RequiresCheck`をmutation前の
  blockerとして維持します。`--noconfirm`やnon-TTYからautomatic rebuildやimplicit
  approvalへ昇格させません。
* normal AUR version comparisonでauthoritativeなupdateが確定している場合は、その既存
  update authorityを維持します。
* v2.5.0のclassificationだけを理由にGit remote query、checkout / fetch / reset、
  PKGBUILD evaluation、build provenance publicationは行いません。authoritativeなremote
  revision observationとinstalled build provenanceはfollow-upへ分離しています。

### repo/AUR exact-version lock diagnostic

* `upgrade-all`でcross-source version-lock observationをgenericなsystem transaction
  failureとは別のtyped stateとして扱います。
* system phase失敗後、repository target、installed blocker、dependency relation、
  AUR側observationを相関し、evidenceが成立する場合は専用diagnosticを表示します。
* AUR candidateがmissing / incompatible / ambiguousな場合やquery failure時に、
  coordinated update可能と推測しません。
* pacman dependency checkを無視せず、`--nodeps`、partial upgrade、AUR packageの
  automatic remove/reinstallで強制突破しません。
* v2.5.0で完成するscopeはdiagnostic / fail-closedまでであり、cross-source transactionの
  automatic orchestrationを意味しません。

### invocation-owned dependency cleanup foundation

* cleanup authorityでは`NewlyObserved != InvocationOwned`を明文化し、snapshot間で新しく
  見えたことだけをcurrent invocation所有の証明にしません。
* typed cleanup classifier、install reason付きlocal snapshot、BuildPlan / lifecycle
  correlation、transaction identity / outcome record、machine-readable receipt基盤を
  整備しました。
* selected repository provider transactionにはtrusted ALPM receipt pathを構築しましたが、
  makepkg内部sync dependency transactionと残るpolicy / route authorityはfollow-upへ
  明示的に延期しています。
* pre-existing、Explicit、shared、unverified、その他proof不足のpackageを推測でcleanup
  candidateへ昇格させません。
* broad orphan sweepを追加せず、`--noconfirm`をcleanup approvalとして扱いません。
* v2.5.0でもpublic source-build `--rmdeps`はunsupported / fail-closedのままです。
  production preview、confirmation、mutation-time revalidation、exact removalは
  follow-upで完成させます。

### repository C++ formatting authority

* repository rootへproject-owned `.clang-format`を追加し、HOME側の個人設定やformatter
  fallbackではなくrepository自身をC/C++ format authorityとします。
* `source/` / `tests/`のtracked C++ baselineを、意図的なsemantic changeなしで同じ
  authorityへ統一しました。
* normal workflow用に`scripts/format-changed-cpp.sh`を追加し、`HEAD`との差分にある
  tracked `.cpp` / `.hpp`だけをformat / checkします。
* untracked C++は変更せず、candidate 0件はnormal no-op、Git changed-file detection
  failure時はrepository-wide formattingへfallbackせずfail closedします。
* developer / AI agent documentationも、通常validation前に同じchanged-file formatting
  contractを使用します。

# Moguet v2.4.1

This tracked file is the source of truth for release bodies. The English and
Japanese sections for each release describe the same scope.

## English

Moguet v2.4.1 is a patch maintenance release that makes the strict TOML
user-configuration syntax easier to discover and provides a canonical
configuration example in both the repository and installed documentation.
It does not change the configuration schema, built-in defaults, or
fail-closed handling of malformed configuration.

### Canonical configuration sample

* Add `sample/config.toml` containing the current schema-version 1 defaults:
  * `review.pkgbuild = "prompt"`
  * `review.diff = "prompt"`
  * `build.mode = "normal"`
* Install the example as:
  `/usr/share/doc/moguet/examples/config.toml` under the standard Arch package
  layout.
* README documentation points users to both the repository sample and
  installed example while retaining `$XDG_CONFIG_HOME` / HOME fallback
  ownership.

### Clear TOML string syntax in help

* `moguet --help` now shows string enum values with TOML quotes:
  * `review.pkgbuild = "prompt"|"skip"`
  * `review.diff = "prompt"|"skip"`
  * `build.mode = "normal"|"rebuild"|"clean"`
* This prevents the previous help presentation from suggesting invalid bare
  TOML string values.
* The parser remains strict: malformed existing configuration still fails
  closed rather than being silently accepted or replaced with defaults.

## 日本語

Moguet v2.4.1は、strict TOML user configurationの正しいsyntaxを見つけやすくし、
repositoryとinstalled documentationの双方へcanonicalなconfiguration exampleを提供する
patch / maintenance releaseです。configuration schema、built-in default、malformed configに
対するfail-closed behaviorは変更しません。

### canonical configuration sample

* current schema version 1 / defaultを示す`sample/config.toml`を追加。
* standard Arch package layoutでは
  `/usr/share/doc/moguet/examples/config.toml`としてinstall。
* README英日からrepository sample / installed exampleを案内し、
  `$XDG_CONFIG_HOME`とHOME fallbackのownershipを維持。

### helpのTOML string syntax明確化

* `moguet --help`のstring enumをquoted表記へ変更:
  * `review.pkgbuild = "prompt"|"skip"`
  * `review.diff = "prompt"|"skip"`
  * `build.mode = "normal"|"rebuild"|"clean"`
* bare TOML stringを書けるように見える旧presentationを解消。
* parser自体は変更せず、invalid existing configは引き続きfail closed。

# Moguet v2.4.0

This tracked file is the source of truth for release bodies. The English and
Japanese sections for each release describe the same scope.

## English

Moguet v2.4.0 adds a reviewed-source workflow for AUR updates, an explicit
export parent for `moguet -G`, and clearer phase-level observations in
`upgrade-all`. It also completes the shared source-identity foundation and
repository build-infrastructure work: `source/` avoids the root `makepkg`
workspace collision, while CMake / CTest now own the C++ build and test graph.
These changes preserve pacman / makepkg / Git ownership, existing `make`
developer entrypoints, and fail-closed safety boundaries; reviewed state is
explicit acknowledgement, not automatic security certification.

### Reviewed AUR source revisions

* Moguet records the last AUR upstream revision explicitly accepted by the
  user as reviewed state at PackageBase scope. Fetched, reviewed, built, and
  installed revisions remain distinct, and reviewed state is independent of
  cache cleanup or recloning.
* For later updates, the review baseline is the previous reviewed commit to
  the exact fetched upstream commit, rather than the mutable cache `HEAD`.
  That pinned source revision is carried through review, safety preflight, and
  state publication.
* Review covers tracked repository content rather than a PKGBUILD-only
  extension whitelist. Added, changed, removed, and renamed content such as
  `.install` files, patches, service units, helper/config files, and other
  tracked files remains visible; binary or non-text changes are not treated as
  no change.
* Only explicit acceptance after successful review and preflight advances the
  reviewed state. Fetching, displaying a diff, building, installing,
  `--nodiff`, non-TTY operation, and `--noconfirm` do not manufacture review
  acceptance.
* When no reviewed state exists, including for existing users upgrading to
  this release, Moguet performs an initial full review from the empty tree to
  the exact target.
* If a recorded baseline object is unavailable, or current-schema state is
  invalid, corrupt, or source-mismatched, Moguet requires an explicit full
  rebaseline/rebind review rather than falling back to cache `HEAD`.
* Unsupported future state, unsafe history, store failures, and inconsistent
  observations fail closed instead of being treated as an empty diff or a
  reviewed result.
* This is a review-history and acknowledgement workflow for AUR source. It
  does not certify that an AUR package is safe or replace the user's review.

### Explicit export destination for `moguet -G`

* Existing `moguet -G <pkg>` behavior remains compatible: without an option,
  the PackageBase is exported under the command-start current directory.
* `moguet -G <pkg> --output-dir=DIR` selects an existing export parent for
  that invocation. The attached `--output-dir=DIR` form is the public syntax;
  relative paths use the command-start current directory, and the PackageBase
  remains the direct-child destination.
* Existing destinations are never replaced. Parent identity, symlink, path
  containment, and other export safety checks remain fail-closed, and the
  option is operation-local rather than a persistent or global setting.

### Clearer `upgrade-all` package-state observations

* Aggregate package-state semantics remain unchanged, while normal output now
  makes the system/source and AUR phase-level observations easier to
  distinguish alongside the aggregate result.
* A system/source `Changed` result with an AUR phase that is verified
  unchanged remains aggregate `Changed`, but is no longer as easy to read as
  an AUR update. Solver, update, and transaction semantics are unchanged.

### Common source identity foundation

* A shared typed identity model now relates package children, PackageBases,
  source kind, repository/AUR/local source distinctions, and source revisions
  without flattening those identities into package names.
* This foundation is reused by the reviewed-source workflow and later
  profile/patch work. It does not itself add a public profile or PKGBUILD
  patch command.

### Repository structure cleanup

* Moguet's production C++ tree moved from `src/` to `source/`, with repository
  references updated consistently.
* The structure-only refactor avoids collision with makepkg's root-level
  `src/` working directory and does not change runtime behavior or public CLI
  semantics.

### CMake / CTest build infrastructure

* CMake is now canonical for the project-owned C++ compile, link, build, and
  install graph; CTest owns C++ test registration and execution. The PKGBUILD
  consumes the canonical CMake build/install path, while repository-specific
  validation remains with the Make frontend and scripts.
* The Makefile remains a thin developer shortcut and validation frontend, so
  the normal `make` workflow is retained. CMake presets and compile-database
  support provide the developer-facing build tooling.
* The project CMake minimum remains 3.18; direct configure retains that
  compatibility, while the tracked `dev-debug` preset requires CMake 3.19+.
  Ninja is an optional CMake generator, not a mandatory package dependency,
  and this migration does not change the public CLI contract.

## 日本語

Moguet v2.4.0は、AUR updateのreview済みsource revision workflow、
`moguet -G`の明示的なexport親directory、`upgrade-all`のphase-level
observation明確化を追加します。さらに、common source identity foundationと
repository build infrastructureを整え、root `makepkg` work directoryとの衝突を
避ける`source/`構成と、C++ build/test graphのCMake / CTest authorityを完成させます。
pacman / makepkg / Gitのownership、既存の`make` developer entrypoint、fail-closed
safety boundaryは維持します。review済みstateは明示的なacknowledgementであり、
自動的なsecurity certificationではありません。

### AUR sourceのreview済みrevision

* 利用者が明示的に受理したAUR upstreamの最後のrevisionを、PackageBase単位の
  review済みstateとして保持します。fetched、reviewed、built、installedのrevisionは
  分離され、review済みstateはcache cleanupやrecloneにも依存しません。
* 後続updateでは、mutableなcache `HEAD`ではなく、前回review済みcommitから今回の
  exact fetched upstream commitまでをreview baselineとします。このpinned source
  revisionをreview、安全preflight、state publicationまで一貫して使います。
* review対象はPKGBUILDだけのextension whitelistではなく、tracked repository
  content全体です。`.install`、patch、service unit、helper/config fileなどの追加・
  変更・削除・renameとその他tracked fileを保持し、binary / non-textの変更を変更なし
  として扱いません。
* reviewとpreflightが成功した後の明示的なacceptanceだけがreview済みstateを進めます。
  fetch、diff表示、build、install、`--nodiff`、non-TTY operation、`--noconfirm`から
  review acceptanceを暗黙に生成しません。
* review済みstateが存在しない場合は、既存利用者のupgrade後も含め、empty treeから
  exact targetまでのinitial full reviewを行います。
* 記録済みbaseline objectが利用不能な場合や、current-schema stateがinvalid / corrupt /
  source-mismatchedな場合は、cache `HEAD`へfallbackせず明示的なfull rebaseline /
  rebind reviewを要求します。
* unsupported future state、unsafe history、store failure、inconsistent observationは、
  空のdiffやreview済み結果へ丸めずfail-closedで停止します。
* これはAUR sourceのreview history / acknowledgement workflowです。AUR packageの安全性を
  certifyするものでも、利用者自身のreviewを置き換えるものでもありません。

### `moguet -G`の明示的なexport先

* 既存の`moguet -G <pkg>` behaviorは互換性を維持します。optionを指定しなければ、
  PackageBaseをcommand-start current directoryの下へexportします。
* `moguet -G <pkg> --output-dir=DIR`で、そのinvocationだけの既存export parentを選べます。
  公開syntaxはattached formの`--output-dir=DIR`で、relative pathはcommand-start current
  directory基準、PackageBaseは常にdirect-childのdestinationです。
* existing destinationは置換しません。parent identity、symlink、path containmentなどの
  export safety checkはfail-closedを維持し、このoptionはpersistent / global settingではなく
  operation-localです。

### `upgrade-all`のpackage-state observation明確化

* aggregate package-state semanticsは変更せず、normal outputでsystem/sourceとAURの
  phase-level observationをaggregate resultと並べて区別しやすくします。
* system/sourceが`Changed`でAUR phaseが変更なしを確認済みの場合もaggregate `Changed`は
  維持しますが、AUR updateがあったようには読みにくくなります。solver、update、transaction
  semanticsは変更しません。

### common source identity基盤

* package child、PackageBase、source kind、repository / AUR / local sourceの区別、source
  revisionの関係を、package nameへflattenしないshared typed identity modelで共通化します。
* このfoundationはreviewed-source workflowと後続のprofile / patch workで再利用しますが、
  それ自体でpublic profile commandやPKGBUILD patch commandを追加するものではありません。

### repository structureの整理

* Moguetのproduction C++ treeを`src/`から`source/`へ移し、repository内の参照を一貫して更新しました。
* structure-onlyのrefactorにより、makepkgがroot levelで使う作業用`src/`との名前衝突を避けます。
  runtime behaviorやpublic CLI semanticsは変更しません。

### CMake / CTest build infrastructure

* project-ownedなC++ compile、link、build、install graphのcanonical authorityをCMakeへ移し、
  C++ testのregistration / executionをCTestが所有します。PKGBUILDはcanonicalなCMake
  build/install pathを利用し、repository固有validationはMake frontendとscriptsに残します。
* Makefileはthinなdeveloper shortcut / validation frontendとして維持し、通常の`make` workflow
  を残します。CMake presetとcompile database supportにより、developer向けbuild toolingも整えます。
* projectのCMake minimumは3.18のままで、direct configureは3.18 compatibilityを維持します。
  tracked `dev-debug` presetはCMake 3.19+を必要とします。NinjaはoptionalなCMake generatorであり、
  mandatory package dependencyではありません。このmigrationによるpublic CLI contractの変更もありません。

# Moguet v2.3.2

This tracked file is the source of truth for release bodies. The English and
Japanese sections for each release describe the same scope.

## English

Moguet v2.3.2 is a patch maintenance release that bounds file descriptor use
during large local-source workspace cleanup and corrects the presentation of
already-current split AUR targets in `upgrade-all`. The cleanup change preserves
the existing fail-closed safety invariants, and the presentation change remains
limited to authoritative typed `UpToDate` evidence.

### Bounded local-source cleanup

* Large local source trees could build successfully but fail during cleanup
  with `Too many open files` under a constrained `RLIMIT_NOFILE`.
* Cleanup now uses bounded descriptor traversal instead of retaining one file
  descriptor per descendant. Ownership, symlink, filesystem-boundary, and
  concurrent-replacement checks remain fail-closed; opaque filesystem
  generation identity continues to reject inode-reuse ABA replacement.
* Regression coverage exercises successful cleanup of a large tree under a
  constrained file-descriptor limit.

### Correct UpToDate split AUR presentation

* `upgrade-all` now projects a normal skip with authoritative typed
  `AurUpdateExecutionReason::UpToDate` evidence as `VerifiedUnchanged`, rather
  than `NotObserved` / `ObservationNotPrepared`.
* The requested split child and its `PackageBase` identity remain intact, but
  that identity difference alone no longer makes an authoritative `UpToDate`
  target attention-required.
* Genuine split `Updated`, `Unsupported`, `Incomplete`, failure, and other
  attention states remain visible, while standalone `upgrade-aur` typed-skip
  presentation is unchanged. This does not treat every skipped target as
  `VerifiedUnchanged`.

## 日本語

Moguet v2.3.2は、大規模local source workspace cleanupのfile descriptor使用量を
boundedにし、`upgrade-all`で既に最新のsplit AUR targetを正しく表示するpatch / maintenance
releaseです。cleanupの既存fail-closed safety invariantを維持し、presentation修正は
authoritativeなtyped `UpToDate` evidenceを持つ場合だけに限定します。

### local source cleanupのFD bounded化

* 大規模local source treeではbuildが成功しても、制約された`RLIMIT_NOFILE`の下でcleanupが
  `Too many open files`により失敗することがありました。
* cleanupはdescendantごとにfile descriptorを保持せず、boundedなdescriptor traversalを
  使います。ownership、symlink、filesystem boundary、concurrent replacementに対する
  fail-closed checkを維持し、opaqueなfilesystem generation identityによってinode再利用の
  ABA replacementも引き続き拒否します。
* 制約されたfile descriptor limitの下で大規模treeを正常にcleanupするregressionを
  coverageへ含めています。

### UpToDate split AUR presentationの修正

* `upgrade-all`では、authoritativeなtyped
  `AurUpdateExecutionReason::UpToDate` evidenceを持つnormal skipを、
  `NotObserved` / `ObservationNotPrepared`ではなく`VerifiedUnchanged`へprojectします。
* requested split childと`PackageBase`のidentityは維持し、そのidentity差だけを理由に
  authoritativeな`UpToDate` targetをattention-requiredにしません。
* 実際のsplit `Updated`、`Unsupported`、`Incomplete`、failure、その他attentionが必要な
  stateは引き続き表示し、standalone `upgrade-aur`のtyped skip presentationも変えません。
  すべてのskipped targetを`VerifiedUnchanged`にする変更ではありません。

# Moguet v2.3.1

## English

Moguet v2.3.1 is a maintenance release that makes trusted source checkouts and
installed package-relation observations more reliable, gives Moguet-owned
confirmation and cancellation one consistent contract, and establishes
Discussions-first community routing. It preserves the existing ownership of
Git, pacman, libalpm, and makepkg and keeps ambiguous or malformed states
fail-closed.

### Trusted Git fetch stability

* Managed source-repository fetches pass `--no-auto-maintenance` to Git so
  background automatic maintenance cannot race trusted-checkout revalidation
  after `git fetch` returns.
* Trusted cache, repository binding, descendant, and concurrent-replacement
  validation remain in place; the change does not relax checkout trust.

### Valid libalpm Provides projection

* Installed and repository `Provides` projection accepts valid legacy ALPM
  SONAME v1 metadata instead of misclassifying the whole relation inventory as
  malformed.
* Unversioned and ordinary package-version equality semantics remain intact.
  Missing, unsupported, or genuinely malformed relation data still blocks
  unsafe planning and mutation.

### Consistent confirmation and cancellation

* Moguet-owned `[Y/n]`, `[y/N]`, and `[y/n]` prompts share one grammar for
  affirmative, negative, cancel, empty-input, and EOF handling.
* Declined, cancelled, unavailable-input, input-failure, and actual operation
  failure outcomes remain distinct. Required declines and cancellations stay
  non-zero, while existing optional-skip behavior is preserved.

### Discussions-first community entry

* README and contribution guidance route questions, suspected bugs, feature
  ideas, and design or workflow proposals to GitHub Discussions first, while
  Issues remain maintainer-managed concrete work items.
* A dedicated Bug Issue Form remains available for well-observed reproducible
  bugs, and a low-barrier Bug Discussion Form supports earlier triage.
* Security-sensitive reports continue to use GitHub Private vulnerability
  reporting rather than public Discussions or Issues. English and Japanese
  guidance describe the same routing.

## 日本語

Moguet v2.3.1は、trusted source checkoutとinstalled package relationの観測を
より確実にし、Moguetが所有するconfirmation / cancellationを一貫した契約へ統一し、
Discussions-firstのcommunity routingを整備するmaintenance releaseです。Git、pacman、
libalpm、makepkgの既存ownershipを維持し、ambiguousまたはmalformedなstateでは
fail-closedを保ちます。

### trusted Git fetchの安定化

* managed source repository fetchではGitへ`--no-auto-maintenance`を渡し、`git fetch`
  return後のbackground automatic maintenanceとtrusted checkout再検証のraceを防ぎます。
* trusted cache、repository binding、descendant、concurrent replacementのvalidationは
  維持し、checkout trustを緩和しません。

### 有効なlibalpm Provides projection

* installed / repositoryの`Provides` projectionは、有効なlegacy ALPM SONAME v1
  metadataをrelation inventory全体のmalformedとして誤判定せず受理します。
* unversioned relationと通常package-version equalityのsemanticsを維持します。
  missing、unsupported、または実際にmalformedなrelation dataは、unsafeなplanや
  mutationへ進む前に従来どおり停止します。

### 一貫したconfirmationとcancellation

* Moguetが所有する`[Y/n]`、`[y/N]`、`[y/n]` promptは、yes、no、cancel、empty input、
  EOFを1つのgrammarで扱います。
* Declined、Cancelled、input unavailable、input failure、実際のoperation failureを
  区別します。requiredなdecline / cancelはnon-zeroを維持し、既存のoptional skip
  behaviorも変えません。

### Discussions-firstのcommunity入口

* READMEとcontribution guidanceは、質問、不具合かもしれない相談、機能要望、設計・
  workflow提案をまずGitHub Discussionsへ案内し、Issueはmaintainerが管理する具体的な
  work itemとして維持します。
* 観測・再現情報が十分なbugには専用Bug Issue Formを残し、早いtriageには投稿負担を
  抑えたBug Discussion Formを用意します。
* security-sensitiveな報告はpublic Discussion / Issueではなく、引き続きGitHub Private
  vulnerability reportingへ案内します。English / Japaneseで同じroutingを示します。

# Moguet v2.3.0

## English

Moguet v2.3.0 strengthens release validation, unifies public CLI diagnostics,
and makes source builds safer for repository PackageBases and per-package
customization. It preserves pacman / libalpm as transaction authority and
stops fail closed when Moguet cannot establish a safe pre-transaction result.

### Validation reliability and release-gate clarity

* Validation commands preserve producer failures instead of allowing later
  formatting or status work to mask them.
* Focused and incremental validation tracks dependencies and build signatures
  so stale binaries are not accepted as current evidence.
* The canonical release gate retains full host coverage without duplicating
  release-only checks, while host, offline/current-Arch container, and live
  provider / AUR / local lanes have explicit responsibilities.

### Coherent public CLI and transaction diagnostics

* The parser, help, man pages, and Bash / Zsh / Fish completions derive their
  public operation and option surface from a shared authority.
* Source-aware diagnostics project typed readiness and outcomes through a
  consistent hierarchy of summary, attention, and necessary detail.
* `Conflicts` and `Replaces` receive a typed pre-transaction assessment against
  installed and planned packages, provided components, and applicable version
  relations. Unknown, invalid, or incomplete observations fail closed rather
  than being treated as absence.
* A matching replacement is shown as potential impact that requires review.
  Moguet does not automatically remove packages, choose replacements, or
  resolve conflicts; pacman / libalpm remain transaction authority.

### Repository PackageBase artifact-selection safety

* Official-repository source builds require a strict repository package and
  PackageBase identity, build each PackageBase once, and validate every
  produced artifact.
* Only requested `Explicit` child packages are selected for installation;
  sibling and debug artifacts are not installed implicitly.
* Unknown, duplicate, or otherwise unsafe artifact identity fails closed. This
  allows multiple-artifact PackageBases such as OBS Studio to be handled
  without broadening install selection.

### Effective per-package build customization

* `build <pkg> [V=K...]` supports either a package-specific complete override
  or a local modification layered on the existing `makepkg.conf` baseline.
* A tested one-off assignment can be carried into a persistent `add-src`
  preference without rewriting the system-wide `makepkg.conf`.
* Assignments are applied after makepkg loads its configuration so they remain
  effective overrides.
* Whether variables such as `CFLAGS` or `CXXFLAGS` affect a result still
  depends on the PKGBUILD and upstream build system; this release does not
  recommend any optimization flag.

## 日本語

Moguet v2.3.0はrelease validationを強化し、public CLI diagnosticを一貫させ、
repository PackageBaseとpackage単位customizationのsource buildをより安全にする
releaseです。package transactionのauthorityはpacman / libalpmに維持し、安全な
transaction前判定を確立できない場合はfail-closedで停止します。

### validation reliabilityとrelease gateの明確化

* validation commandはproducer failureを保持し、後続のformattingやstatus処理に
  failureをmaskさせません。
* focused / incremental validationはdependencyとbuild signatureを追跡し、stale binaryを
  current evidenceとして受け入れません。
* canonical release gateはrelease-only checkを重複させずにfull host coverageを維持し、
  host、offline/current Arch container、live provider / AUR / local laneの責務を
  明確に分けます。

### 一貫したpublic CLIとtransaction前diagnostic

* parser、help、man page、Bash / Zsh / Fish completionは、public operation / option
  surfaceをshared authorityから導出します。
* source-aware diagnosticは、typed readinessとoutcomeをsummary、attention、必要なdetailの
  一貫した階層へ投影します。
* `Conflicts` / `Replaces`は、installed / planned package、provided component、適用可能な
  version relationに対してtransaction前にtyped評価します。Unknown、invalid、または
  incompleteなobservationはabsenceとして扱わずfail-closedにします。
* matching replacementはreviewが必要なpotential impactとして表示します。Moguetはpackageの
  remove、replacementの選択、conflict解決を自動化せず、pacman / libalpmをtransaction
  authorityとして維持します。

### repository PackageBaseのartifact選択安全性

* official repository source-buildではstrictなrepository package / PackageBase identityを
  必須とし、各PackageBaseを1回buildして、生成された全artifactを検証します。
* install対象に選ぶのはrequested `Explicit` child packageだけで、sibling / debug artifactを
  暗黙にinstallしません。
* unknown、duplicate、その他unsafeなartifact identityはfail-closedになります。これにより
  OBS Studioのようなmultiple-artifact PackageBaseでもinstall選択を広げずに扱えます。

### 実際に有効になるpackage単位build customization

* `build <pkg> [V=K...]`では、package単位のcomplete override、または既存
  `makepkg.conf` baselineを継承したlocal modificationを指定できます。
* one-offで確認したassignmentをpersistentな`add-src` preferenceへ移行でき、system-wideの
  `makepkg.conf`自体は書き換えません。
* assignmentはmakepkgがconfigを読み込んだ後に適用するため、effective overrideとして残ります。
* `CFLAGS` / `CXXFLAGS`等が実際の結果へ反映されるかはPKGBUILDとupstream build systemに
  依存し、このreleaseは特定のoptimization flagを推奨しません。

# Moguet v2.2.0

## English

Moguet v2.2.0 extends package planning and execution safety while preserving
its pacman-first and fail-closed boundaries. It makes ambiguity visible,
validates version constraints across source observations, and provides one
human-readable plan for supported no-mutation workflows.

### #388 — Ambiguous provider installed-state visibility

* Ambiguous provider candidates now show `[installed]` when a same-name
  installed package is observed.
* If installed-state lookup is unavailable or cannot be trusted, the candidate
  shows `[installed state unknown]` with a warning; an authoritative absence
  remains unmarked.
* Installed-state text is presentation-only. Provider selection policy,
  candidate order, numbering, explicit choice, and routing are unchanged; no
  provider is selected automatically.

### #351 — Version constraint satisfiability

* Consumer requirements and provider capabilities are kept separate and
  evaluated as typed results: `Unconstrained`, `Satisfied`, `Unsatisfied`,
  `Unknown`, `Invalid`, or `Conflicting`.
* Repository, AUR, provider, and local observations retain their source-aware
  identity so version compatibility is not inferred from a name alone.
* Mutation routes perform the same production preflight before clone, fetch,
  build, install, or transaction work. Constraints that cannot be proven safe
  fail closed instead of being guessed or silently routed elsewhere.

### #352 — Unified plan and global dry-run

* A unified human-readable plan describes the observations and decisions for
  supported Moguet-owned routes.
* Global `--dry-run` is supported for:
  `-S` install / system-update, `fetch`, remote build, local build, `upgrade`,
  `upgrade-aur`, and `upgrade-all`.
* Dry-run is no-mutation and unsupported routes fail closed. An actual
  execution revalidates the current state instead of reusing an observation as
  approval or execution capability.

## 日本語

Moguet v2.2.0は、pacman-firstかつfail-closedの境界を保ったまま、package
planningとexecution safetyを拡張するreleaseです。曖昧さを表示し、source
observationをまたぐversion constraintを検証し、supportedなno-mutation workflowを
1つのhuman-readable planで確認できるようにしました。

### #388 — ambiguous providerのinstalled state表示

* ambiguous provider candidateと同名のinstalled packageが観測された場合、候補に
  `[installed]`を表示します。
* installed-state lookupが利用できない、または信頼できない場合は、候補に
  `[installed state unknown]`とwarningを表示します。authoritativeに未installと判定できる
  場合はsuffixを付けません。
* installed-state表示はpresentation-onlyです。provider selection policy、候補順、番号、
  明示選択、routingは変更せず、providerを自動選択しません。

### #351 — version constraint satisfiability

* consumer requirementとprovider capabilityを分離し、`Unconstrained`、`Satisfied`、
  `Unsatisfied`、`Unknown`、`Invalid`、`Conflicting`のtyped resultとして評価します。
* repository、AUR、provider、localのobservationはsource-awareなidentityを保ち、nameだけ
  からversion compatibilityを推測しません。
* mutation routeではclone、fetch、build、install、transactionへ進む前に同じproduction
  preflightを実行します。安全を証明できないconstraintは推測や別経路への黙ったfallbackをせず、
  fail-closedになります。

### #352 — unified planとglobal dry-run

* supportedなMoguet-owned routeのobservationとdecisionを、統一human-readable planで表示します。
* global `--dry-run`は、次のrouteに対応します。
  * `-S` install / system-update
  * `fetch`
  * remote build
  * local build
  * `upgrade`
  * `upgrade-aur`
  * `upgrade-all`
* dry-runはno-mutationで、unsupported routeはfail-closedです。actual executionはobservationを
  approvalやexecution capabilityとして再利用せず、current stateから再validationします。

# Moguet v2.1.0

The following historical notes describe the published v2.1.0 release.

## English

Moguet v2.1.0 expands Moguet's source-aware AUR workflows while preserving its
pacman-first and fail-closed boundaries. It makes ambiguous choices explicit,
adds a local `PKGBUILD` entry point, and strengthens the validation lanes that
protect these workflows.

### Package workflows

* When an AUR dependency has several providers, an interactive TTY now lists
  the source-aware candidates by number and requires one explicit choice. No
  provider is selected by default; non-TTY, EOF, `--noconfirm`, and cancellation
  remain fail-closed.
* `moguet -S --select <query>` provides interactive package discovery across
  official repositories and AUR. It supports explicit package numbers,
  multiple selections, inclusive ranges, and displayed official groups without
  guessing a default choice.
* Selected repository roots are installed first through one exact pacman
  transaction. Only then do selected AUR roots enter the source-build workflow,
  so source-aware install routing stays visible and a later AUR failure does
  not hide an already completed repository transaction.
* `moguet build --local <directory> [V=K...]` builds an explicitly selected
  local PackageBase without treating a path-like remote package operand as a
  local source. It preserves the user-owned source tree and validates the local
  metadata before build and installation.
* Local `PKGBUILD` builds can resolve their AUR dependencies, build the
  required PackageBases, and install the validated dependency and local package
  artifacts through the established build/install boundaries.

### Validation and maintenance

* The Arch Docker offline lane validates a clean source snapshot without
  runtime network access. The live lane separately exercises real provider
  selection, AUR build/install, and local `PKGBUILD` end-to-end flows.
* The heavyweight integration-test binaries now use target-isolated object
  builds with dependency tracking and link firewalls, improving incremental
  validation without changing runtime behavior.
* Developers can opt into `ccache` for compilation and an optional linker such
  as mold through existing Make overrides; neither is a runtime or package
  requirement.
* TTY and locale authority handling is aligned across interactive selection,
  diagnostics, and gettext fallback, so non-interactive calls do not consume
  input intended for prompts.
* Obsolete production artifacts from the jpacker v1.16.0 transition have been
  removed. Historical migration guidance, fixtures, and license evidence remain
  available where they document the supported transition.

### Repositories

* Canonical GitHub repository: <https://github.com/seekerkrt/moguet>
* GitLab mirror: <https://gitlab.com/seekerkrt/moguet>

## 日本語

Moguet v2.1.0は、pacman-firstかつfail-closedの境界を保ったまま、source-awareな
AUR workflowを拡張するreleaseです。曖昧な選択を明示化し、local `PKGBUILD`の入口を追加し、
これらのworkflowを守るvalidation laneを強化しました。

### Package workflow

* AUR dependencyに複数providerがある場合、interactive TTYはsource-awareなcandidateを
  番号付きで表示し、1つの明示選択を求めます。default選択はなく、non-TTY、EOF、
  `--noconfirm`、cancelは引き続きfail-closedです。
* `moguet -S --select <query>`はofficial repositoryとAURをまたぐinteractive package
  discoveryを提供します。package番号、複数選択、inclusive range、表示済みofficial groupを
  明示的に選択でき、defaultを推測しません。
* 選択したrepository rootは、まず正確に1つのpacman transactionでinstallします。その後に
  選択したAUR rootだけがsource-build workflowへ入るため、source-awareなinstall routingは
  見通しを保ち、後続AUR failureが完了済みrepository transactionを隠すことはありません。
* `moguet build --local <directory> [V=K...]`は、pathのように見えるremote package operandを
  local sourceとして扱わず、明示したlocal PackageBaseをbuildします。user所有のsource treeを
  保持し、local metadataを検証してからbuild / installします。
* local `PKGBUILD` buildではAUR dependencyを解決し、必要なPackageBaseをbuildし、確立済みの
  build / install boundaryに従って検証済みのdependencyとlocal package artifactをinstallできます。

### Validationとmaintenance

* Arch Docker offline laneはruntime network accessなしでcleanなsource snapshotを検証します。
  live laneはreal provider selection、AUR build / install、local `PKGBUILD`のend-to-end flowを
  個別に実行します。
* 重量級integration test binaryは、targetごとに分離したobject build、dependency tracking、
  link firewallを使用するようになり、runtime behaviorを変えずにincremental validationを改善しました。
* developerは既存のMake overrideにより、compileへ`ccache`、linkerへmoldなどを任意で使用できます。
  どちらもruntime / package requirementではありません。
* TTYとlocaleのauthorityをinteractive selection、diagnostic、gettext fallbackで整合させ、
  non-interactive callがprompt用inputを消費しないようにしました。
* jpacker v1.16.0移行に由来するobsoleteなproduction artifactを削除しました。supported
  transitionを説明するhistorical migration guidance、fixture、license evidenceは必要な範囲で
  保持しています。

### Repository

* canonical GitHub repository: <https://github.com/seekerkrt/moguet>
* GitLab mirror: <https://gitlab.com/seekerkrt/moguet>

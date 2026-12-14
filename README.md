# zmk-config-torabo-tsuki-lp

[torabo-tsuki LP](https://github.com/sekigon-gonnoc/torabo-tsuki-lp) を
右トラックボール + 左[ミニトラックパッド](https://github.com/sekigon-gonnoc/torabo-tsuki-lp/blob/master/mini-trackpad-option.md)
の構成で、nemu-link ドングル経由で PC につなぐための ZMK ファームウェア設定です。
GitHub Actions でファームウェアを自動ビルドします。キーマップなどの設定は nemu-link Studio で行います。

## ビルドされるファームウェア

Actions の Build ワークフローの成果物（`firmware` にまとめたものと、個別のもの）から取得します。

| 書き込み先                       | 成果物                                                 |
| -------------------------------- | ------------------------------------------------------ |
| 左手側（ミニトラックパッド）     | `torabo_tsuki_lp_left_peripheral_nemu_link.uf2`        |
| 右手側（トラックボール）         | `torabo_tsuki_lp_right_central_nemu_link.uf2`          |
| nemu-link ドングル               | `torabo_tsuki_lp_nemu_link_dongle_right_trackball.uf2` |
| BMP Boost の設定リセット         | `torabo_tsuki_lp_settings_reset.uf2`                   |
| nemu-link ドングルの設定リセット | `torabo_tsuki_lp_nemu_link_dongle_settings_reset.uf2`  |

設定リセット用は、保存済みの設定やペアリングを消したいときだけ書き込み、そのあと通常のファームウェアを書き直してください。

ビルド構成は [build.yaml](build.yaml) にあります。上流の「右トラボ構成」で
コメントアウトされていた trackpad-mini の snippet を有効にしたものです。

- 左 peripheral: `hardware-trackpad-mini input-path-trackpad-mini-send-from-left`
- 右 central: `input-path-trackpad-mini-receive-from-left settings-trackpad-mini-left`
- ドングル: `input-path-trackpad-mini-receive-from-left settings-trackpad-mini-left`

snippet の一覧は [snippets/README.md](snippets/README.md) を参照してください。

## 接続モード

左右は電源を入れると nemu-link の 2.4GHz モードで起動し、それぞれドングルとつながります
（`CONFIG_ZMK_NEMU_LINK_BOOT_ESB=y`）。

- **BLE / 2.4GHz の切り替え**: layer 3（右親指の Enter を長押ししている間）で、
  `&out OUT_USB` の真下（layer 0 の左 Alt の位置）を**2 回続けて**押すと `&nl_mode 2` で BLE と 2.4GHz を切り替えます
  （dynamic-tap-dance の `td_nl_mode`。1 回だけでは何もしません）。
  2.4GHz 中はドングルが、BLE 中は右手側が、左右両方をまとめて切り替えます。
- **起動時の自動 BLE フォールバック**: 電源投入から 10 秒以内にドングルとの 2.4GHz リンクが
  一度もつながらなかった半分は、自動で BLE モードに切り替わります。左右は別々に判断します。
  一度つながったあとは、ドングルが止まっても（PC のスリープなど）BLE には切り替わりません。
  待ち時間は `CONFIG_TSUKI_BOOT_BLE_FALLBACK_TIMEOUT_MS`（ミリ秒、既定 10000）で、
  `CONFIG_TSUKI_BOOT_BLE_FALLBACK=n` で無効にできます。
  ディープスリープからの復帰（キーを押して起きたとき）は電源投入とみなさず、フォールバックしません
  （PC とドングルがまだ寝ていても BLE に落ちないため）。ドングルが無い場所で復帰したときは、
  電源スイッチを入れ直すと BLE にフォールバックします。
- BLE モードでは、右手側（split central）が USB（`CONFIG_ZMK_USB=y`）または BLE で PC につながります。
  出力先は `&out OUT_USB` / `&out OUT_BLE` で選びます。

### 片側だけ BLE になったとき

左右の電源を入れた時刻やドングルとの距離がずれると、片側だけが BLE になり、もう片側は 2.4GHz のままになることがあります。
この状態では左右がつながらず、layer 3 の切替キー（右親指と左手）も使えません。

- **2.4GHz にそろえる**: ドングルを起こします（PC を起こしてドングルを挿したままにする）。そのうえで、BLE になった側だけ電源を入れ直します。
  入れ直した側は 2.4GHz で起動し、ドングルにつながります。
- **BLE にそろえる**: ドングルを PC から外し、左右両方の電源を入れ直します。10 秒後に両方とも BLE に切り替わり、左右がつながります。

### 制限

- 起動時の 2.4GHz への切り替えそのものに nemu-link 側で失敗すると、その半分は BLE も止まったままになり、
  自動フォールバックでも `&nl_mode` でも BLE に戻せません（nemu-link の公開 API にこの状態から BLE を再開する手段がないため）。
  電源を入れ直してください。フォールバックはこの状態を見分けてログ（`2.4GHz did not start at boot ...`）を出し、何もしません。

### 実装と nemu-link の版

自動フォールバックは [modules/nemu-link-boot-fallback](modules/nemu-link-boot-fallback) にある
このリポジトリ独自のコードで、zmk-feature-nemu-link の公開ヘッダー `<zmk/nemu_link/control.h>` の関数だけを呼びます。
リンクがつながったかどうかは `zmk_nemu_link_debug_state()` のビットで判断しています。
このビットの並びは公開ヘッダーでは決まっておらず、確認したコミットの実装から読んだものです。
そのため [config/west.yml](config/west.yml) で zmk-feature-nemu-link を確認済みのコミット `7472dd0` に固定しています。
固定を動かすときは、上流の `src/link/link_esb.c` の `zmk_nemu_link_debug_state()` と
`include/zmk/nemu_link/link.h` の phase の定義を読み、`boot_fallback.c` のビットの読み方が合っているか確認し直してください。

## キーマップ

[config/keymap.keymap](config/keymap.keymap) は S サイズ（44 キー）向けです。ファイルは L 配列（66 キー）の順で書き、
S に無い位置は `&trans` です（S との対応は `torabo_tsuki_lp_layouts.dtsi` の `position_map_s_1`）。

| レイヤー | 入り方                       | 中身                                                                           |
| -------- | ---------------------------- | ------------------------------------------------------------------------------ |
| 0 Base   | いつも                       | QWERTY。親指は BS／Space／英数（LANG2）｜かな（LANG1）／Enter／BS              |
| 1 Mouse  | トラックボールを動かすと自動 | F・J 左クリック、D・K 右クリック、L 中クリック、H 戻る、`;` 長押しでスクロール |
| 2 Symbol | 左親指の Space を長押し      | 数字と記号                                                                     |
| 3 Nav    | 右親指の Enter を長押し      | 矢印、Home／End、PgUp／PgDn、F1〜F12、音量、接続の切り替え                     |

- 英数・かなの親指は、長押しすると Shift です（どちらも左 Shift。右 Shift では記号の変換が効かないため）。
- コンボ（dynamic-combo）: Q+W で Esc（layer 0・1）、layer 3 の V+B で今の BT ペアリングを消去
  （BT 消去は BLE／USB のとき右手側が処理します。2.4GHz のときは働きません）。
  **コンボを使うには、nemu-link Studio で物理配列を「S Layout」にしてください。**
  コンボの位置は、そのとき選んでいる物理配列の番号で比べられ、既定値は S の番号（Q+W＝0・1、V+B＝23・24）で書いています。
  「L Layout」のままだと、この番号は S サイズに無いキー（数字の段と外側の列）になるので、コンボは働きません（別のキーで誤って働くことはありません）。
- 左のミニトラックパッドはスクロール専用です。タップのクリック（BTN_0〜2）は受け取る側（右手側とドングル）で捨てています。
- 自動マウスレイヤーはトラックボールだけで有効、timeout 700ms、delay 300ms が既定値です。
- Studio でキーマップや設定を保存したことがある場合は、保存済みの内容がファームの既定より優先されます。

### このキーマップのファームに初めて書き換えるとき（移行の手順）

settings_reset を書いて、保存済みの内容を消してから書き換えます。
古いコンボの記録が残っていると、別のキーで BLE のペアリングが消えることがあるためです。
リセットすると、保存済みのキーマップ、コンボ、タップダンス、input processor の設定、BLE のペアリングが消えます。
nemu-link の鍵、address、channel は別の領域にあるので、ふつうは残ります（ソースコードから確認したもので、実機では未確認です）。

1. リセット用を書き込む。ドングル（ボタンを押しながら挿すとブートローダーに入る）には `torabo_tsuki_lp_nemu_link_dongle_settings_reset.uf2`、左右にはそれぞれ `torabo_tsuki_lp_settings_reset.uf2`。
2. 通常のファームを、ドングル（`torabo_tsuki_lp_nemu_link_dongle_right_trackball.uf2`）、右手側（`torabo_tsuki_lp_right_central_nemu_link.uf2`）、左手側（`torabo_tsuki_lp_left_peripheral_nemu_link.uf2`）の順に書き込む。
3. 3 台を挿し直し（左右は電源を入れ直す）、2.4GHz でつながれば次の手順へ進む。つながらないときだけ、nemu-link Studio（Chrome／Edge）の「nemu-link管理」タブで鍵を登録し直す。鍵の backup が無ければ「鍵とaddressを生成してbackup」、次に「USB機器を複数選択・接続」で 3 台をつなぎ、「鍵/addressを登録」を押して、3 台を挿し直す。
4. ドングルを Studio につないで、物理配列を「S Layout」にして保存する。
5. コンボの slot 0（BT 消去）が V と B（S の 23・24）でレイヤー 3、slot 1（Esc）が Q と W（S の 0・1）でレイヤー 0 と 1 になっていることを確かめる。記号がキー名どおりに出ること（Shift+2 で `@` など）も確かめる。
6. BLE を使う場合は、layer 3 の左 Alt の位置のキー（2.4GHz／BLE 切替）を 2 回続けて押して BLE に切り替え、PC とペアリングし直す。右手側だけを USB でつないだ Studio でも、物理配列が S Layout になっていることを確かめる。なっていなければ S Layout にして保存する。

### US 配列の名前どおりに記号を出す（zmk-layout-shift）

PC 側のキーボード設定が日本語（JIS／109）のままでも、`&kp AT` で `@`、`&kp COLON` で `:` のように、
US 配列のキー名どおりの記号が出ます。[kot149/zmk-layout-shift](https://github.com/kot149/zmk-layout-shift)（MIT）を使っています。

- keymap の先頭で `&kp` の `compatible` だけを layout-shift の key press に差し替えています。
  ノード名は `key_press` のままなので、Studio で選んだ Key Press、`&mt`／`&lt`、コンボ、タップダンスもすべて変換されます。
- 変換は起動時にオンになります（[modules/layout-shift-default-on](modules/layout-shift-default-on)。モジュールは起動時に全マップ off のため）。
  layer 3 の `/` の位置（`&tog_jis`）で、次にリセットするまでオフにできます（US 配列の PC につなぐとき）。状態は保存しません。
- 変換しないで送る `&kp_raw` もあります（半角/全角は JIS では `GRAVE` の位置なので `&kp_raw GRAVE`）。
- [config/west.yml](config/west.yml) で zmk-layout-shift を固定しています。
  `layout-shift-default-on` はモジュール内部の `layout_shift_map_update()` を呼ぶので、固定を動かすときはその関数を確認してください。

## ZMK の版

[config/west.yml](config/west.yml) の `zmk` は
[ikuradon/zmk](https://github.com/ikuradon/zmk) の `nemu-link` ブランチを指します。
これは [sekigon-gonnoc/zmk](https://github.com/sekigon-gonnoc/zmk) の `v0.4+nemu-link` を
公式 [zmkfirmware/zmk](https://github.com/zmkfirmware/zmk) の `main` に rebase したものです。

ikuradon/zmk の Track nemu-link ワークフローが毎週月曜 03:00 JST に rebase をやり直し、
このリポジトリの全ファームウェアがビルドできた場合だけ `nemu-link` を更新して
`nemu-link-YYYYMMDD` タグを付けます。衝突やビルド失敗のときは ikuradon/zmk に
`nemu-link-tracking` ラベルの Issue を開き、`nemu-link` は更新しません。
詳しくは ikuradon/zmk の `automation` ブランチの README を参照してください。

このリポジトリの Build ワークフローは push 時と、毎週月曜 06:00 JST に実行されます。

## 開発

```sh
scripts/lint.sh        # フォーマットと lint の確認（uv と Node.js が必要）
scripts/lint.sh --fix  # 自動整形してから確認
```

インデントはスペース 2 つです（[.editorconfig](.editorconfig)）。
devicetree（`.dtsi` / `.overlay` / `.keymap`）は [scripts/dts-fmt.py](scripts/dts-fmt.py)、
C は clang-format、YAML / JSON / Markdown は Prettier で整形します。

## 出典とライセンス

`boards/`、`snippets/`、`src/`、`config/`、`zephyr/`、`CMakeLists.txt` は
[sekigon-gonnoc/zmk-keyboard-torabo-tsuki-lp](https://github.com/sekigon-gonnoc/zmk-keyboard-torabo-tsuki-lp)
の `nemu-link` ブランチ（コミット
[`3386d16`](https://github.com/sekigon-gonnoc/zmk-keyboard-torabo-tsuki-lp/commit/3386d166dbaca357d57fae332dd121bba7a821b9)）
から取り込み、インデントの整形、`build.yaml` の構成の絞り込み、`config/west.yml` の `zmk` の参照先の変更、
左右の `.conf` と `config/keymap.keymap` の接続モードまわりの変更を加えたものです。
`modules/`、`Kconfig` はこのリポジトリで書いたものです。
zmk-layout-shift は west でビルド時に取得する外部モジュール（MIT License）で、このリポジトリには含みません。
ファームウェアに含まれるので、Actions の成果物（ZIP）にその LICENSE を `LICENSE-zmk-layout-shift.txt` として同梱しています。

上流と同じく [GNU General Public License v3.0](LICENSE) で配布します。
`.github/workflows/build-firmware.yml` は zmkfirmware/zmk の `build-user-config.yml` を元にしています。
この部分は MIT License（Copyright (c) 2020 The ZMK Contributors）で、全文を [LICENSES/MIT-zmk.txt](LICENSES/MIT-zmk.txt) に同梱しています。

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
から取り込み、インデントの整形、`build.yaml` の構成の絞り込み、`config/west.yml` の `zmk` の参照先の変更を加えたものです。

上流と同じく [GNU General Public License v3.0](LICENSE) で配布します。
`.github/workflows/build-firmware.yml` は zmkfirmware/zmk の `build-user-config.yml` を元にしています。
この部分は MIT License（Copyright (c) 2020 The ZMK Contributors）で、全文を [LICENSES/MIT-zmk.txt](LICENSES/MIT-zmk.txt) に同梱しています。

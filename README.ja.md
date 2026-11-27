# GuiScaleUnlocker for LeviLamina

[English README is here (README.md)](README.md)

**Minecraft: Bedrock Edition**（**LeviLamina Client 26.60.x**）向けの軽量なネイティブ C++20 クライアント MOD です。  
WQHD（1440p）などの高解像度環境でバニラの下限（60%）より小さくできない UI スケールを解放し、ゲームを再起動せずにリアルタイムで調整できます。

![GuiScaleUnlocker ゲーム内プレビュー](assets/screenshot.png)

---

## 対応環境

- **Minecraft: Bedrock Edition**: `1.26.60.5`（Windows x64）
- **LeviLamina Client**: `26.60.x`（LeviLamina `26.60.8` クライアント SDK でビルド）
- **ModMenuBE**: 同梱の `modmenu.json` により対応（日本語・英語ラベル、20%〜100% の 5% 刻みスライダー、再起動不要で即時反映）
- **マルチプレイ**: 完全クライアントサイド動作。チャットコマンド（`.guiscale`, `.gs`, `/guiscale`, `/gs`）はローカルで処理され、サーバーには送信されません。

---

## 主な機能

- **バニラ下限を超えた UI 縮小**: 現在の解像度からバニラ 100%（`offset = 0`）相当の基準スケールを算出し、任意のパーセント（`10%`〜`100%`、初期値 `40%`）を適用します。
  - 例：`2560x1369` ウィンドウ（バニラ 100% = スケール `5.0`、バニラ下限 `-2` = スケール `3.0` / `60%`）の場合：
    - `40%` → ちょうど整数スケール `2.0`
    - `20%` → ちょうど整数スケール `1.0`
- **整数スナップ（`snapToInteger`）**: 計算後のスケールを最も近い整数倍率（最小 `1.0`）へ四捨五入するオプションです。非整数倍率による文字や枠線のにじみを防ぎ、ドットをくっきり保てます。
- **再起動不要の即時反映**: `config.json` の保存・ModMenuBE のスライダー変更・チャットコマンド実行のすべてで `ClientInstance::refreshScreenSizeData()` を即時実行します。
- **無効化時の自動復元**: MOD をオフにすると即座にバニラの UI サイズへ戻ります。

---

## インストール方法

### Lip (LeviMC) を使う場合
```bash
lip install github.com/sh-ayu/GuiScaleUnlocker
```

### 手動インストール
1. Minecraft Bedrock `1.26.60.5` 向けに **LeviLamina Client**（`26.60.x`）を導入します（LeviLauncher 等）。
2. GitHub Releases から `GuiScaleUnlocker-client-windows-x64.zip` をダウンロードします。
3. ZIP 内の `GuiScaleUnlocker` フォルダをインスタンスの `mods/` フォルダへ配置します：
   ```text
   <Instance>/mods/GuiScaleUnlocker/
     ├── GuiScaleUnlocker.dll
     ├── manifest.json
     ├── modmenu.json
     └── LICENSE
   ```
4. Minecraft を起動します。初回起動時に `mods/GuiScaleUnlocker/config/config.json` が初期値 `40%` で自動生成されます。

---

## 使い方

### ModMenuBE から設定
**ModMenuBE → GuiScaleUnlocker → UIサイズ** を開きます：
- **有効**: カスタム UI スケールの有効・無効
- **UIの大きさ**: `20%`〜`100%`（5% 刻みスライダー）
- **整数スケールに揃える**: 計算結果を整数倍率に丸めてドットのにじみを防止
- **チャット通知を表示**: コマンド実行時のローカルチャット通知の表示切替

保存すると約 0.5 秒以内に自動で画面へ反映されます。

### チャットコマンド
`.` と `/` の両方のプレフィックスに対応しています（`.guiscale`, `.gs`, `/guiscale`, `/gs`）。変更内容は自動で `config.json` に保存されます。

| コマンド | 動作 |
| --- | --- |
| `.guiscale` / `.guiscale status` | 現在の状態・パーセント・適用スケール・基準スケールを表示 |
| `.guiscale 40` / `.guiscale 35%` | UI サイズを変更（`10`〜`100`）して保存・即時反映 |
| `.guiscale set 25%` | `.guiscale 25%` と同じ |
| `.guiscale on` / `.guiscale off` | カスタム UI スケールを有効化 / 無効化（バニラに戻す） |
| `.guiscale toggle` | 有効・無効をトグル |
| `.guiscale snap` / `.guiscale snap on\|off` | 整数スナップの切替 |
| `.guiscale reset` | 初期設定（`40%`・有効・`snapToInteger: false`）に戻す |
| `.guiscale reload` | `config/config.json` を即時再読み込み |
| `.guiscale help` | コマンド一覧をローカルチャットに表示 |

### 設定ファイル（`mods/GuiScaleUnlocker/config/config.json`）
```json
{
    "version": 1,
    "enabled": true,
    "scalePercent": 40,
    "snapToInteger": false,
    "showMessages": true
}
```

- `enabled`: 有効・無効（`true` / `false`）
- `scalePercent`: バニラ 100% 基準に対するパーセント（`10`〜`100`、初期値 `40`）。安全のため内部スケールは `0.5`〜`8.0` の範囲にクランプされます。
- `snapToInteger`: `true` にすると計算後のスケールを最も近い整数倍率（最小 `1.0`）へ丸め、ピクセルのにじみを防ぎます。
- `showMessages`: コマンド実行時にローカルチャットへ通知を表示するかどうか。

---

## ソースからビルドする

必要環境: Windows x64, [xmake](https://xmake.io/) 3.0+, LLVM `clang-cl`, Visual Studio Build Tools

```powershell
# コアのユニットテスト実行
xmake f -m release --with_mod=n -y
xmake build guiscale_tests
xmake run guiscale_tests

# LeviLamina クライアント MOD DLL のビルド
xmake f -m release --with_mod=y -y
xmake build GuiScaleUnlocker

# 配布用 ZIP の作成 (release/GuiScaleUnlocker-client-windows-x64.zip)
powershell -ExecutionPolicy Bypass -File scripts/package.ps1
```

---

## ライセンス

MIT License — 詳細は [LICENSE](LICENSE) を参照してください。

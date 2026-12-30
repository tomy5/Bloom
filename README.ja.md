<div align="center">
  <h1>Bloom</h1>
  <p><a href="README.md">English</a> · <strong>日本語</strong></p>
  <p>フラクタルの境界を旅する、macOS と Windows のライブ壁紙。</p>
  <p><a href="#gallery">ギャラリー</a>　·　<a href="#start">はじめる</a>　·　<a href="#controls">使い方</a>　·　<a href="docs/Design.md">描画の仕組み</a></p>
</div>

<p align="center">
  <a href="docs/screenshots/bloom.gif"><img src="docs/screenshots/bloom.gif" alt="マンデルブロ集合の枝を拡大し、ニュートン・フラクタルの3色の境界がゆっくり動く様子へ切り替わる" width="680"></a><br>
  <sub>実際の描画を4倍速で再生 · 10秒ループ · <a href="docs/screenshots/bloom.png">静止画を見る</a></sub>
</p>

デスクトップに戻るたび、少し先の景色が見えます。Bloom は複素数の計算を繰り返し、アイコンの後ろにフラクタルをリアルタイムで描きます。映像素材もネット接続も使いません。アプリを終了すると、いつもの壁紙に戻ります。

<a id="gallery"></a>
## 3つの風景

| マンデルブロ集合 | ニュートン・フラクタル |
| :--- | :--- |
| [![藍色の余白に浮かぶ、青と金の細かな枝](docs/screenshots/mandelbrot.png)](docs/screenshots/mandelbrot.png) | [![青緑と紫、琥珀色の領域をつなぐ細かな輪](docs/screenshots/newton.png)](docs/screenshots/newton.png) |
| 入り組んだ境界を探し、中心を固定してゆっくり拡大します。枝の先に、さらに小さな枝が現れます。 | 3つの根をゆっくり動かし、どの根に収束するかで色を分けます。色の境目に小さな輪が生まれ、形を変えていきます。 |

### ジュリア集合

[![青緑と金色の渦が向かい合うジュリア集合](docs/screenshots/julia.png)](docs/screenshots/julia.png)

画角を固定したまま、渦の巻き方や枝の形が変化します。自動配色では青緑から藤色へと光が移り、渦の内側に珊瑚色や金色が現れます。Mac では「色彩・動き・省電力」の「動きの速度」で調整できます。

**[ニュートン・フラクタルの4K壁紙を開く](docs/wallpapers/Bloom-Newton-4K.png)**（3840 × 2160 · PNG · 約5 MB）

<a id="start"></a>
## はじめる

### macOS 13 以降 · Apple Silicon

Xcode Command Line Tools を用意して、ターミナルで次を実行します。

```sh
git clone https://github.com/unhurriedhelix129/Bloom.git
cd Bloom
./macOS/build.sh
open build/Bloom.app
```

メニューバーに渦巻きのアイコンが現れます。Dock には常駐しません。ジュリア集合から始めるには、最後の行を `open build/Bloom.app --args --julia` に替えます。ニュートン・フラクタルは `--newton` で始められます。

Apple M3 の2画面環境で描画を確認しています。ローカルビルドはアドホック署名で、公証はしていません。

<details>
<summary><strong>Windows 11 x64 · 実験版</strong></summary>

Direct3D 11 の機能レベル 11.0 以上が必要です。Visual Studio Build Tools の C++ 環境、Windows SDK、LLVM Clang、Git を用意し、Developer PowerShell で実行します。

```powershell
git clone https://github.com/unhurriedhelix129/Bloom.git
Set-Location Bloom
./Windows/build.ps1
./build/windows/Bloom.exe
```

通知領域のアイコンから操作します。別の場所へ移す場合は `Bloom.exe` と `Art.hlsl` を同じフォルダに置いてください。Windows 版は未署名で、実機での壁紙表示は未検証です。Explorer の非公開の挙動に依存するため、環境によっては表示できません。

</details>

<a id="controls"></a>
## 使い方

まずメニューでディスプレイを選びます。画面ごとに別の風景と色を楽しめます。

| やりたいこと | Mac での操作 |
| --- | --- |
| 3つの風景を順に眺める | 「3種類を巡る」と「自動探索」を選択。初期設定は5分間隔です。 |
| 同じ場所を深く拡大する | 「マンデルブロ集合」を選択。別の境界に移るときは「次の風景へ」を選びます。 |
| 色や速さを変える | 「色彩・動き・省電力」で自動配色または6つの固定テーマ、ズーム速度、明るさを調整します。 |
| 今の景色を残す | 「高解像度PNGを保存…」で長辺約3,840ピクセルの静止画を保存します。「お気に入り」は計算の初期条件を記録します。 |
| 電池を長持ちさせる | 「バッテリー使用時に省電力」をオンにすると、描画解像度とフレームレートを下げます。 |

<details>
<summary>設定の保存先とアンインストール</summary>

探索履歴・除外・お気に入りは、画面ごとに各48件まで端末内に保存します。Mac では「探索履歴と除外を消去」でお気に入りを残せます。

ログイン時の起動を無効にして Bloom を終了し、アプリまたは展開フォルダを削除してください。設定も削除する場合、Mac では `defaults delete local.hiromu.Bloom` を実行します。Windows ではレジストリエディターで `HKCU\Software\Bloom` を削除します。ログイン登録が残った場合は `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` の値 `Bloom` のみが対象です。書き出した PNG は保存先に残ります。

</details>

## リポジトリ構成

| フォルダ | 内容 |
| --- | --- |
| [macOS/](macOS/) | Swift・AppKit・Metal による Mac 版とビルドスクリプト |
| [Windows/](Windows/) | Win32・Direct3D 11 による Windows 版とビルドスクリプト |
| [Core/](Core/) | 両 OS で共有する探索処理、数式、配色 |
| [Tests/](Tests/) | 共通コードのテスト |
| [docs/](docs/) | 設計資料、検証記録、README の画像 |

## 開発資料

[数式とレンダリング](docs/Design.md) · [技術選定と参考 OSS](docs/Research.md) · [ビルドとテスト](docs/Build.md) · [実測値と制約](docs/Verification.md)

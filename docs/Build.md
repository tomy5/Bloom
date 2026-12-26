# 開発・検証・配布

## Mac

Apple Silicon、SwiftとClangを含むCommand Line Toolsを使用します。シェーダーは起動時にコンパイルします。

```sh
./macOS/build.sh
open build/Bloom.app
```

以下はプロジェクトルートから実行します。画面テストは通常版を終了してデスクトップが見える状態で行います。画像テストはbuild内の同名画像を上書きします。

```sh
mkdir -p build
clang++ -O3 -std=c++17 Core/Core.cpp Tests/Core.cpp -o build/test
build/test
build/test --soak
cd build
app=Bloom.app/Contents/MacOS/Bloom
"$app" --benchmark
"$app" --gallery-test
/usr/bin/time -l "$app" --smoke
/usr/bin/time -l "$app" --tour
```

- benchmark は新しい探索点を毎回選び、CPUとGPUの比較、4Kと1440幅のオフスクリーン計測、JPEG保存を行います。gallery-test は各場を5回描画し、緑成分の範囲とコマンド完了を確認し一覧PNGを作ります。
- smoke は約6秒で深度194からの遷移と省電力切り替えを模擬します。tour は約8秒でメニュー構成、全図形の切り替え、各プレビューのGPU出力、画面への表示完了を確認します。非表示や低速環境ではタイムアウト判定になります。
- `./macOS/package.sh` は再ビルド、ローカル署名、DMG作成、検証を実行します。公開用には証明書をキーチェーンに準備し、環境変数 DEVELOPER_ID に Developer ID Application の署名識別子を指定します。公証時は[Appleの手順](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution)で認証プロファイルを用意します。

```sh
./macOS/package.sh
xcrun notarytool submit build/Bloom-arm64.dmg --keychain-profile Bloom --wait
# Accepted を確認してから実行
xcrun stapler staple build/Bloom-arm64.dmg
xcrun stapler validate build/Bloom-arm64.dmg
```

## Windows

Windows 11 x64でVisual Studio Build ToolsのC++環境、Windows SDK、LLVM Clangを用意し、Developer PowerShellから `./Windows/build.ps1` を実行します。シェーダーと共通コアはClangのベクトル型を使うためMSVC単独は対象外です。共通テスト後、実行ファイルの `--test` でD3DCompileのvs_5_0とps_5_0をコンパイルし、ZIPを生成します。この検査はExplorerに接続しません。署名する場合はWindows SDKのSignToolで `signtool sign /fd SHA256 /a /tr <認証局のタイムスタンプURL> /td SHA256 build\windows\Bloom.exe` を実行し、`signtool verify /pa build\windows\Bloom.exe` で検証してからArt.hlslと再梱包します。

MacからはZig 0.14.1の公式配布物またはziglangパッケージとzipを使用し、`ZIG=/path/to/zig ./Windows/cross.sh` でビルドします。Zigのライセンスファイルがlibの親にある構成を想定します。クロスビルドではWindowsの実行検査は行いません。別途glslangで `glslang -D -V -S frag -e ps build/windows/Art.hlsl -o build/ps.spv` と、fragをvert、psをvsに替えた検査が可能です。

## CI

`.github/workflows/build.yml` はpush、プルリクエスト、手動実行でMacとWindowsの共通テストとビルドを行い、DMGとZIPを成果物として保存する設定です。Macの実機GPU検査は手動です。証明書や秘密情報は含みません。リリースの外部公開は自動化していません。

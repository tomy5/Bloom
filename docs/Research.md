# 技術選定と出典

## 既存実装との比較

既存のAppKit画面管理、メニュー、Metalの倍率間補間、Swiftの倍精度2個による探索、計測ツールを維持しました。調査先のソースは設計の比較に使い、コード・画像・配色・学習データ・モデルは組み込んでいません。元リポジトリにプロジェクト全体のライセンス指定はなく、新しいライセンスは設定していません。公開配布前に権利者が配布条件を決める必要があります。

| 調査先 | 公開ライセンスと確認した処理 | 本アプリでの判断 |
|---|---|---|
| [Driftwood](https://github.com/iamEvanYT/driftwood) | MIT。[画面の遮蔽判定](https://github.com/iamEvanYT/driftwood/blob/HEAD/Driftwood/Engine/ScreenOcclusionMonitor.swift) は画面とウィンドウの重なりを推定。Metal、画面別再生、ロック画面用拡張も提供 | 画面単位で制御。通常のデスクトップに限定し、ウィンドウ一覧取得やロック画面拡張を避けた |
| [XaoS](https://github.com/xaos-project/XaoS) | [zoom.cpp](https://github.com/xaos-project/XaoS/blob/HEAD/src/engine/zoom.cpp) と [autopilot.cpp](https://github.com/xaos-project/XaoS/blob/HEAD/src/ui-hlp/autopilot.cpp) はGPL-2.0-or-later。既存画素の移動と補完、局所構造に基づく探索、色循環 | 既存の倍率2枚の再利用を維持。配色を濃淡計算から分離 |
| [Livepaper](https://github.com/onmyway133/livepaper) | AGPL-3.0。[PlaybackMonitor](https://github.com/onmyway133/livepaper/blob/HEAD/Livepaper/Library/Engine/PlaybackMonitor.swift) でロック、電源、画面被覆を監視 | OSの遮蔽状態とセッション通知を優先。画面別プレビューを追加 |
| [fractal-wallpapers](https://techmatt.github.io/fractals/index.html) | [MIT、Matt Fisher](https://github.com/techmatt/fractal-wallpapers/blob/HEAD/LICENSE)。[評価器](https://github.com/techmatt/fractal-wallpapers/blob/HEAD/src/fractal_wallpapers/models/judges.py) で地点と完成画像を分けて採点 | 少数候補の選別にはルールと知覚ハッシュを採用。ニューラルネットの学習データ、モデル配布、推論負荷を追加する根拠が不足。MLとの定量比較は未実施 |
| [Lively Wallpaper](https://github.com/lively-community/lively) | GPL-3.0。[WinDesktopCore](https://github.com/lively-community/lively/blob/HEAD/src/Lively/Lively/Core/WinDesktopCore.cs) のExplorer再生成、従来構成とraised desktopのWorkerW検出を確認 | 依存箇所をWindows/Shell.hに限定し、見つからない場合は表示せず再試行 |

Appleの[画像URL指定](https://developer.apple.com/documentation/appkit/nsworkspace/setdesktopimageurl(_:for:options:))とMicrosoftの[IDesktopWallpaper](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-idesktopwallpaper-setwallpaper)はファイルを設定するAPIです。GPU面をホストするため各OSで独立したウィンドウを使います。Windowsでは[DPIが異なる親への再設定に関する注意](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setparent)を踏まえ最初から子ウィンドウとして生成します。Windows 10 Home/Proは[通常サポート終了](https://learn.microsoft.com/en-us/lifecycle/products/windows-10-home-and-pro)と追加のShell検証負担を考慮し対象外としました。

## 描画基盤

| 方式 | 性能・精度・互換性 | 費用と依存関係 |
|---|---|---|
| [Rust + wgpu + WGSL](https://github.com/gfx-rs/wgpu) | MetalとD3D12等を統一できる。倍精度参照計算は別途必要 | MIT / Apache-2.0。Swift連携、既存シェーダー移植、Rust依存の追加が必要 |
| Metal + D3D11 + 共通Clang C++ | 既存の精度と倍率キャッシュを維持し、追加の演算をC++、MSL、HLSLで共有。D3D11はFL11.0を要求 | 採用。外部ランタイムの常駐なし。2種類のリソース管理・GPU検証が必要 |
| Vulkan + MoltenVK | 共通のパイプラインを記述可能。MacではMetalへの変換と再検証が必要 | [MoltenVK](https://github.com/KhronosGroup/MoltenVK) と配布物を追加。今回の2環境では置換コストが大きい |

方式間の消費電力は実測比較していません。移植リスクと既存の実測を判断材料としました。クロスビルドしたWindows ZIPにはZig、LLVMランタイム、MinGW-w64の同梱ライセンスをNotices.txtに収録しています。

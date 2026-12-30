<div align="center">
  <h1>Bloom</h1>
  <p><strong>English</strong> · <a href="README.ja.md">日本語</a></p>
  <p>A live wallpaper for macOS and Windows that takes you on a journey through fractal boundaries.</p>
  <p><a href="#gallery">Gallery</a> · <a href="#start">Get started</a> · <a href="#controls">Controls</a> · <a href="docs/Design.md">Rendering design (Japanese)</a></p>
</div>

<p align="center">
  <a href="docs/screenshots/bloom.gif"><img src="docs/screenshots/bloom.gif" alt="A zoom into the branches of the Mandelbrot set transitions into gently moving boundaries of a three-color Newton fractal" width="680"></a><br>
  <sub>Actual rendering played at 4× speed · 10-second loop · <a href="docs/screenshots/bloom.png">View still image</a></sub>
</p>

Each time you return to your desktop, the landscape has moved a little further. Bloom performs repeated calculations with complex numbers to render fractals in real time behind your desktop icons. It uses neither prerecorded footage nor an internet connection. Quit the app to return to your usual wallpaper.

<a id="gallery"></a>
## Three landscapes

| Mandelbrot set | Newton fractal |
| :--- | :--- |
| [![Delicate blue and gold branches floating against a deep indigo background](docs/screenshots/mandelbrot.png)](docs/screenshots/mandelbrot.png) | [![Fine rings at the boundaries of teal, purple, and amber regions](docs/screenshots/newton.png)](docs/screenshots/newton.png) |
| Find an intricate boundary and slowly zoom in around a fixed point. Ever smaller branches appear at the tips. | Three roots move slowly, and each region is colored according to the root it converges to. Small rings emerge along the color boundaries and change shape. |

### Julia set

[![Teal and gold spirals facing each other in a Julia set](docs/screenshots/julia.png)](docs/screenshots/julia.png)

The framing stays fixed while the spirals twist and the branches change shape. With automatic coloring, the light shifts from teal to lavender, with coral and gold emerging inside the spirals. On Mac, adjust the animation under **Color, motion, and power saving** (「色彩・動き・省電力」) → **Motion speed** (「動きの速度」).

**[Open the 4K Newton fractal wallpaper](docs/wallpapers/Bloom-Newton-4K.png)** (3840 × 2160 · PNG · approximately 5 MB)

<a id="start"></a>
## Get started

### macOS 13 or later · Apple silicon

Install the Xcode Command Line Tools, then run the following in Terminal:

```sh
git clone https://github.com/unhurriedhelix129/Bloom.git
cd Bloom
./macOS/build.sh
open build/Bloom.app
```

A spiral icon appears in the menu bar. Bloom does not occupy a permanent spot in the Dock. To start with the Julia set, replace the last line with `open build/Bloom.app --args --julia`. Use `--newton` instead to start with the Newton fractal.

Rendering has been verified on an Apple M3 with two displays. Local builds are ad hoc signed and have not been notarized.

<details>
<summary><strong>Windows 11 x64 · Experimental</strong></summary>

Direct3D 11 with feature level 11.0 or later is required. Install the C++ tools in Visual Studio Build Tools, the Windows SDK, LLVM Clang, and Git, then run the following in Developer PowerShell:

```powershell
git clone https://github.com/unhurriedhelix129/Bloom.git
Set-Location Bloom
./Windows/build.ps1
./build/windows/Bloom.exe
```

Use the icon in the notification area to control Bloom. If you move the app elsewhere, keep `Bloom.exe` and `Art.hlsl` in the same folder. The Windows build is unsigned, and displaying the wallpaper on physical Windows hardware has not been verified. It relies on undocumented Explorer behavior, so the wallpaper may not appear in some environments.

</details>

<a id="controls"></a>
## Controls

First select a display from the menu. Each display can have a different landscape and color scheme. The current menu labels are in Japanese; the labels below are given alongside their English meanings.

| What you want to do | How to do it on Mac |
| --- | --- |
| Cycle through the three landscapes | Select **Cycle through all three patterns** (「3種類を巡る」) and **Automatic exploration** (「自動探索」). The default interval is five minutes. |
| Zoom deeper into the same location | Select **Mandelbrot set** (「マンデルブロ集合」). To move to a different boundary, select **Next landscape** (「次の風景へ」). |
| Change the colors or speed | Under **Color, motion, and power saving** (「色彩・動き・省電力」), choose automatic coloring or one of six fixed themes, and adjust zoom speed and brightness. |
| Keep the current landscape | Select **Save high-resolution PNG…** (「高解像度PNGを保存…」) to save a still image with a long edge of approximately 3,840 pixels. **Favorites** (「お気に入り」) records the initial conditions of the calculation. |
| Extend battery life | Turn on **Power saving on battery** (「バッテリー使用時に省電力」) to reduce rendering resolution and frame rate. |

<details>
<summary>Settings storage and uninstallation</summary>

Exploration history, exclusions, and favorites are stored locally, up to 48 entries of each kind per display. On Mac, **Clear exploration history and exclusions** (「探索履歴と除外を消去」) clears these records while keeping your favorites.

Disable launch at login, quit Bloom, and delete the app or the extracted folder. To remove the settings as well, run `defaults delete local.hiromu.Bloom` on Mac. On Windows, use Registry Editor to delete `HKCU\Software\Bloom`. If a login entry remains, delete only the value named `Bloom` from `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`. Exported PNG files remain wherever you saved them.

</details>

## Repository layout

| Folder | Contents |
| --- | --- |
| [macOS/](macOS/) | Mac implementation using Swift, AppKit, and Metal, plus build scripts |
| [Windows/](Windows/) | Windows implementation using Win32 and Direct3D 11, plus build scripts |
| [Core/](Core/) | Cross-platform exploration logic, formulas, and color palettes |
| [Tests/](Tests/) | Tests for the shared code |
| [docs/](docs/) | Design documents, verification records, and README images |

## Development resources

The following documents are in Japanese.

[Formulas and rendering](docs/Design.md) · [Technology choices and reference OSS projects](docs/Research.md) · [Build and test](docs/Build.md) · [Measurements and limitations](docs/Verification.md)

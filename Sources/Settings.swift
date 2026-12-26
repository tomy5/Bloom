import AppKit
import IOKit.ps
import ServiceManagement

final class Settings: NSObject, NSMenuDelegate {
  let item = NSStatusBar.system.statusItem(withLength: NSStatusItem.squareLength)
  let defaults = UserDefaults.standard
  var paused = false
  var screens: () -> [Desktop] = { [] }
  var selected = 0
  var active: Desktop? {
    screens().indices.contains(selected) ? screens()[selected] : screens().first
  }
  var automatic: Bool { !defaults.bool(forKey: "manual") }
  var interval: Float { [60, 300, 1500][defaults.integer(forKey: "interval")] }
  var animation: Float { [0.5, 1, 1.6][defaults.integer(forKey: "motion")] }
  var quality: Double { [0.55, 0.8, 1][defaults.integer(forKey: "quality")] }
  var light: Float { [0.55, 0.8, 1][defaults.integer(forKey: "light")] }
  let keys = ["theme", "speed", "motion", "light", "quality", "interval"]
  var speed: Double { [0.5, 1, 2][defaults.integer(forKey: "speed")] }

  var eco: Bool {
    if ProcessInfo.processInfo.thermalState.rawValue >= 2
      || ProcessInfo.processInfo.isLowPowerModeEnabled
    {
      return true
    }
    guard defaults.bool(forKey: "battery"),
      let info = IOPSCopyPowerSourcesInfo()?.takeRetainedValue()
    else { return false }
    return IOPSGetProvidingPowerSourceType(info)?.takeUnretainedValue() as String?
      == "Battery Power"
  }
  override init() {
    super.init()
    if !defaults.bool(forKey: "didImportLegacySettings") {
      let old = defaults.persistentDomain(forName: "local.hiromu.Mandelbrot") ?? [:]
      for (key, value) in old
      where keys.contains(key) || key == "manual" || key == "battery" || key.hasPrefix("screen.") {
        if defaults.object(forKey: key) == nil { defaults.set(value, forKey: key) }
      }
      defaults.set(true, forKey: "didImportLegacySettings")
    }
    defaults.register(defaults: [
      "speed": 1, "battery": true, "motion": 1, "quality": 2, "light": 2, "interval": 1,
    ])
    item.button?.toolTip = "Bloom"
    item.button?.image =
      NSImage(systemSymbolName: "spiral", accessibilityDescription: "Bloom")
      ?? NSImage(systemSymbolName: "moon", accessibilityDescription: "Bloom")
    let menu = NSMenu()
    menu.delegate = self
    item.menu = menu
  }
  func menuNeedsUpdate(_ menu: NSMenu) {
    menu.removeAllItems()
    func add(_ title: String, _ tag: Int, _ checked: Bool = false, _ parent: NSMenu? = nil)
      -> NSMenuItem
    {
      let row = (parent ?? menu).addItem(
        withTitle: title, action: #selector(selectItem(_:)), keyEquivalent: "")
      row.target = self
      row.tag = tag
      row.state = checked ? .on : .off
      return row
    }
    guard let screen = active else {
      add("終了", 5).keyEquivalent = "q"
      return
    }
    let g = screen.gallery
    let selector = NSMenu()
    add("画面 · " + screen.name, 0).submenu = selector
    for (i, d) in screens().enumerated() { _ = add(d.name, 300 + i, d === screen, selector) }
    _ = add(screen.recipe.name + "  ·  プレビューと条件…", 6)
    add(paused ? "全画面を再開" : "全画面を一時停止", 1).keyEquivalent = " "
    _ = add("次の風景へ", 2)
    _ = add("自動探索", 7, automatic)
    let modes = NSMenu()
    add("表示する図形", 0).submenu = modes
    for (i, title) in ["すべて", "フラクタル", "カオス・力学系", "自己組織化", "幾何学・複素関数"].enumerated() {
      _ = add(title, 100 + i, g.mask == masks[i], modes)
    }
    modes.addItem(.separator())
    for i in 0..<21 {
      _ = add(String(cString: sceneName(Int32(i))), 120 + i, g.mask & (1 << i) != 0, modes)
    }
    let stars = NSMenu()
    add("お気に入り", 0).submenu = stars
    _ = add("現在の風景を保存", 8, false, stars)
    for (i, r) in g.favorites.enumerated().reversed() {
      _ = add(r.name + String(format: " · %.4f", r.seed), 200 + i, false, stars)
    }
    _ = add("この風景を除外", 9)
    _ = add("高解像度PNGを保存…", 90)
    menu.addItem(.separator())
    let choices = [
      ["自動", "星雲", "苔と翡翠", "琥珀", "紫水晶", "モノクローム", "白金"],
      ["ゆっくり", "標準", "速め"], ["ゆっくり", "標準", "速め"], ["55%", "80%", "100%"],
      ["軽量", "標準", "高精細"], ["1分", "5分", "25分"],
    ]
    for (i, title) in ["色彩", "ズーム速度", "動きの速度", "明るさ", "描画品質", "切り替え間隔"].enumerated() {
      let sub = NSMenu()
      add(title, 0).submenu = sub
      let value = i == 0 ? g.theme : defaults.integer(forKey: keys[i])
      for (j, s) in choices[i].enumerated() { _ = add(s, 10 * (i + 1) + j, value == j, sub) }
    }
    _ = add("探索履歴と除外を消去", 91)
    _ = add("バッテリー使用時に省電力", 3, defaults.bool(forKey: "battery"))
    _ = add("ログイン時に起動", 4, SMAppService.mainApp.status == .enabled)
    menu.addItem(.separator())
    add("Bloom を終了", 5).keyEquivalent = "q"
  }
  let masks: [UInt32] = [0x1fffff, 511, 63 << 9, 7 << 15, 7 << 18]
  @objc func selectItem(_ row: NSMenuItem) {
    if row.tag == 5 {
      NSApp.terminate(nil)
      return
    }
    guard let d = active else { return }
    let g = d.gallery
    switch row.tag {
    case 1: paused.toggle()
    case 2:
      paused = false
      d.requested = true
    case 3: defaults.set(!defaults.bool(forKey: "battery"), forKey: "battery")
    case 4:
      let service = SMAppService.mainApp
      do {
        if service.status == .enabled {
          try service.unregister()
        } else {
          if service.status != .requiresApproval { try service.register() }
          if service.status == .requiresApproval { SMAppService.openSystemSettingsLoginItems() }
        }
      } catch { NSAlert(error: error).runModal() }
    case 6: d.export(true)
    case 7: defaults.set(automatic, forKey: "manual")
    case 8:
      let r = d.recipe
      g.favorites.removeAll { $0.kind == r.kind && $0.seed == r.seed }
      g.favorites = Array((g.favorites + [r]).suffix(48))
      g.save()
    case 9:
      g.bans = Array((g.bans + [d.recipe]).suffix(48))
      g.save()
      paused = false
      d.change()
    case 10...16: g.theme = row.tag - 10
    case 20...62: defaults.set(row.tag % 10, forKey: keys[row.tag / 10 - 1])
    case 90: d.export(false)
    case 91:
      g.entries = []
      g.bans = []
      g.invalidate()
      g.save()
    case 100...104:
      g.mask = masks[row.tag - 100]
      paused = false
      d.change()
    case 120...140:
      let bit: UInt32 = 1 << (row.tag - 120)
      g.mask = (masks.contains(g.mask) && g.mask != bit) ? bit : g.mask ^ bit
      if g.mask == 0 { g.mask = bit }
      paused = false
      d.change()
    case 200...247:
      paused = false
      d.change(to: g.favorites[row.tag - 200])
    case 300...399: selected = row.tag - 300
    default: break
    }
  }
}

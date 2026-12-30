import AppKit

final class App: NSObject, NSApplicationDelegate {
  var gpu: GPU!
  var settings: Settings!
  var desktops = [Desktop]()
  var timer: Timer?
  var sleeping = false, eco = false
  var poll = 0.0
  let tour = CommandLine.arguments.contains("--tour")
  let smoke = CommandLine.arguments.contains("--smoke")

  func applicationDidFinishLaunching(_ notification: Notification) {
    do { gpu = try GPU() } catch {
      if smoke {
        print(error)
        exit(1)
      }
      NSAlert(error: error).runModal()
      NSApp.terminate(nil)
      return
    }
    settings = Settings()
    settings.screens = { [weak self] in self?.desktops ?? [] }
    rebuild()
    let julia = CommandLine.arguments.contains("--julia")
    if julia || CommandLine.arguments.contains("--newton") {
      for d in desktops {
        d.change(
          to: Recipe(
            Scene(
              kind: julia ? 1 : 4, seed: julia ? 0.7366667 : Float.random(in: 0..<1), score: 0,
              hash: 0))
        )
      }
    }
    let workspace = NSWorkspace.shared.notificationCenter
    workspace.addObserver(
      self, selector: #selector(sleepScreen), name: NSWorkspace.screensDidSleepNotification,
      object: nil)
    workspace.addObserver(
      self, selector: #selector(wakeScreen), name: NSWorkspace.screensDidWakeNotification,
      object: nil)
    workspace.addObserver(
      self, selector: #selector(sleepScreen), name: NSWorkspace.sessionDidResignActiveNotification,
      object: nil)
    workspace.addObserver(
      self, selector: #selector(wakeScreen), name: NSWorkspace.sessionDidBecomeActiveNotification,
      object: nil)
    if smoke {
      desktops.forEach {
        $0.testing = true
        $0.level = 194
        $0.limit = 195
      }
      DispatchQueue.main.asyncAfter(deadline: .now() + 2) {
        self.eco = true
        self.poll = Double.infinity
      }
    }
    if tour {
      let testMenu = NSMenu()
      settings.menuNeedsUpdate(testMenu)
      precondition(testMenu.items.count > 12)
      desktops.forEach {
        $0.tour = true
        $0.requested = false
      }
      DispatchQueue.main.asyncAfter(deadline: .now() + 8) {
        for d in self.desktops {
          print(
            "visited", d.visited.sorted(), "failures", d.failures, "snapshots", d.snapshots,
            "presented", d.presented)
        }
        exit(
          !self.desktops.isEmpty
            && self.desktops.allSatisfy {
              $0.visited.count == patterns.count && $0.failures == 0
                && $0.snapshots == patterns.count && $0.presented > 30
            } ? 0 : 2)
      }
    }
    schedule()
    if smoke {
      DispatchQueue.main.asyncAfter(deadline: .now() + 6) {
        print("screens", self.desktops.count)
        for d in self.desktops {
          print(
            d.size, d.window.level.rawValue, d.presented, d.failures, d.elapsed, d.level,
            d.history.count, d.view.drawableSize)
        }
        exit(
          !self.desktops.isEmpty
            && self.desktops.allSatisfy {
              $0.presented > 20 && $0.failures == 0 && $0.history.count == 1 && $0.level >= 195
                && $0.view.drawableSize.width < $0.size.width
            } ? 0 : 2)
      }
    }
  }
  @objc func sleepScreen() { sleeping = true }
  @objc func wakeScreen() { sleeping = false }
  func applicationDidChangeScreenParameters(_ notification: Notification) {
    if gpu != nil { rebuild() }
  }
  func rebuild() { desktops = NSScreen.screens.map { Desktop($0, gpu) } }
  func schedule() {
    let now = ProcessInfo.processInfo.systemUptime
    if now >= poll {
      eco = settings.eco
      poll = now + 5
    }
    var interval = 0.5
    if !sleeping && !settings.paused {
      for d in desktops where d.window.occlusionState.contains(.visible) {
        d.tick(now, settings, eco)
        interval = min(interval, 1 / d.frequency(eco))
      }
    }
    let t = Timer(timeInterval: interval, repeats: false) { [weak self] _ in self?.schedule() }
    t.tolerance = interval * 0.04
    RunLoop.main.add(t, forMode: .common)
    timer = t
  }
}
if CommandLine.arguments.contains("--gallery-test") {
  try galleryTest(GPU())
} else if CommandLine.arguments.contains("--benchmark") {
  try benchmark(GPU())
} else {
  let app = NSApplication.shared
  let delegate = App()
  app.delegate = delegate
  app.setActivationPolicy(.accessory)
  app.run()
}

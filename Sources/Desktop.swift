import MetalKit

final class Backdrop: NSWindow {
  override var canBecomeKey: Bool { false }
  override var canBecomeMain: Bool { false }
}

final class Desktop: NSObject, MTKViewDelegate {
  private var render: (() -> Void)?
  func mtkView(_ view: MTKView, drawableSizeWillChange size: CGSize) {}
  func draw(in view: MTKView) { render?() }
  var presented = 0, failures = 0
  var testing = false
  var tour = false
  var visited = Set<Int32>()
  var snapshots = 0
  let window: Backdrop
  let view: MTKView
  let gpu: GPU
  let size: CGSize
  var scene: Journey
  let gallery: Gallery
  let name: String
  var landscape: Landscape?
  var previous: MTLTexture?
  var fade: Float = 1, sceneTime: Float = 0, brightness: Float = 1
  var recipe: Recipe { landscape?.recipe ?? Recipe(scene, level) }
  var details: String {
    if let art = landscape {
      return String(
        format: "seed %.6f · %.1f s · score %.3f", art.recipe.seed, art.age, art.recipe.score)
    }
    return String(
      format: "c = %.15g %+.15gi · ×%.3g", scene.center.x.h, scene.center.y.h,
      pow(1.25, Double(level)))
  }
  func change(to r: Recipe? = nil) {
    gallery.invalidate()
    gallery.prepare(r)
    requested = true
  }
  var history = [C]()
  var level = 0, limit = Int.random(in: 145...205)
  var elapsed: Float = 0, progress: Float = 0
  var current: MTLTexture?, upcoming: MTLTexture?
  var row = 0
  var busy = false, requested = false
  var last: Double = 0, fps = 24.0, scale = 1.0
  var palette = Palette.all[0]
  var cost = 0.0
  var frames = 0

  init(_ screen: NSScreen, _ gpu: GPU) {
    self.gpu = gpu
    name = screen.localizedName
    let id =
      (screen.deviceDescription[NSDeviceDescriptionKey("NSScreenNumber")] as? NSNumber)?.uint32Value
      ?? 0
    gallery = Gallery("screen.\(id)")
    scene = Explorer.search(avoiding: [])
    size = screen.convertRectToBacking(screen.frame).size
    window = Backdrop(
      contentRect: screen.frame, styleMask: .borderless, backing: .buffered, defer: false)
    window.level = NSWindow.Level(rawValue: Int(CGWindowLevelForKey(.desktopIconWindow)) - 1)
    window.isReleasedWhenClosed = false
    window.isOpaque = true
    window.backgroundColor = .black
    window.hasShadow = false
    window.ignoresMouseEvents = true
    window.collectionBehavior = [.canJoinAllSpaces, .stationary, .ignoresCycle]
    window.animationBehavior = .none
    view = MTKView(frame: NSRect(origin: .zero, size: screen.frame.size), device: gpu.device)
    super.init()
    requested = gallery.mask & 1 == 0
    if gallery.entries.isEmpty { gallery.entries = [Recipe(scene)] }
    view.delegate = self
    view.isPaused = true
    view.enableSetNeedsDisplay = false
    view.autoResizeDrawable = false
    window.contentView = view
    window.setFrame(screen.frame, display: false)
    window.orderFrontRegardless()
  }
  deinit { window.close() }

  func frequency(_ eco: Bool) -> Double {
    eco ? 10 : fps
  }
  func tick(_ now: Double, _ settings: Settings, _ eco: Bool) {
    guard window.occlusionState.contains(.visible), !settings.paused else {
      last = 0
      return
    }
    let target = frequency(eco)
    guard !busy, last == 0 || now - last >= 0.92 / target else { return }
    let dt = Float(last == 0 ? 0 : min(now - last, 0.2))
    let factor = min(
      scale, settings.quality, eco ? 0.62 : 1, sqrt(8_294_400 / (size.width * size.height)))
    let output = CGSize(
      width: max(1, floor(size.width * factor)), height: max(1, floor(size.height * factor)))
    if view.drawableSize != output { view.drawableSize = output }
    render = { [unowned self] in self.encode(now, dt, output, settings, eco) }
    view.draw()
    render = nil
  }
  private func encode(
    _ now: Double, _ dt: Float, _ output: CGSize, _ settings: Settings, _ eco: Bool
  ) {
    guard let pass = view.currentRenderPassDescriptor, let drawable = view.currentDrawable,
      let cmd = gpu.queue.makeCommandBuffer()
    else { return }

    last = now
    let delta = dt * settings.animation
    elapsed += delta
    sceneTime += dt
    let w = Int(output.width)
    let h = Int(output.height)
    brightness += (settings.light - brightness) * min(1, dt * 2)
    let p = elapsed / 95
    let i = Int(p) % 6
    let auto = Palette.all[i].blend(Palette.all[(i + 1) % 6], 0.5 - 0.5 * cos(.pi * (p - floor(p))))
    palette = palette.blend(
      gallery.theme == 0 ? auto : Palette.all[gallery.theme - 1], min(1, dt * 0.85))

    if tour {
      if fade == 1 && sceneTime > 0.55 && !requested {
        let k = patterns[(patterns.firstIndex(of: recipe.kind)! + 1) % patterns.count]
        if k != 0 { change(to: Recipe(Scene(kind: k, seed: 0.37, score: 0, hash: 0))) }
      }
    } else if testing {
      requested = level >= limit
    } else if settings.automatic
      && ((sceneTime >= settings.interval && gallery.mask != 1) || (level >= limit && level < 205))
    {
      requested = true
    }
    if !tour
      && (requested
        || (!testing && settings.automatic && !eco && sceneTime > settings.interval - 12))
    {
      if testing { gallery.prepare(Recipe(scene)) } else { gallery.prepare() }
    }
    if requested, let next = gallery.ready, fade >= 1 {
      previous = snapshot(cmd, min(w, 1920))
      fade = previous == nil ? 1 : 0
      gallery.ready = nil
      let continuing = landscape == nil && next.journey != nil && (level > 0 || progress > 0)
      if let j = next.journey {
        scene = j
        landscape = nil
        history = Array((history + [j.center]).suffix(12))
      } else {
        landscape = next
      }
      level =
        continuing
        ? min(205, max(level + (progress > 0 ? 1 : 0), next.recipe.level ?? 0))
        : (next.recipe.level ?? 0)
      limit = continuing ? 205 : Int.random(in: 145...205)
      current = nil
      upcoming = nil
      progress = 0
      requested = false
      sceneTime = 0
      if !testing && !tour {
        gallery.entries = Array((gallery.entries + [next.recipe]).suffix(48))
        gallery.save()
      }
    }
    fade = min(1, fade + dt / (tour ? 0.42 : testing ? 1.5 : 6))
    if fade >= 1 { previous = nil }
    if let art = landscape {
      let field = art.field(gpu, cmd, w, h, delta)
      current = field
      gpu.draw(
        cmd, pass, field, field, 0, elapsed, palette, flat: true,
        style: art.style(gallery.theme == 0), brightness: brightness,
        previous: previous, fade: fade)
    } else {
      if current == nil {
        current = gpu.texture(w, h)
        gpu.generate(cmd, current!, scene, level)
      }
      if upcoming == nil {
        upcoming = gpu.texture(w, h)
        row = 0
      }
      let a = current!
      let b = upcoming!
      if row < b.height {
        let rows = min(b.height - row, max(1, (b.height + 7) / 8))
        gpu.generate(cmd, b, scene, level + 1, row: row, rows: rows)
        row += rows
      }
      let duration: Float = testing ? 1.5 : 6 / Float(settings.speed)
      if level < min(limit, 205) {
        progress = min(row < b.height ? 0.2 : 1, progress + dt / duration)
      }
      gpu.draw(
        cmd, pass, a, row < b.height ? a : b, progress, elapsed, palette,
        style: V(0, elapsed, 0, gallery.theme == 0 ? 1 : 0), brightness: brightness,
        previous: previous, fade: fade)
      if progress >= 1 {
        level += 1
        current = b
        upcoming = nil
        progress = 0
      }
    }
    if tour && !visited.contains(recipe.kind), let image = snapshot(cmd, 480) {
      cmd.addCompletedHandler { [weak self] buffer in
        if buffer.status == .completed && image.width == 480 {
          DispatchQueue.main.async { self?.snapshots += 1 }
        }
      }
    }
    visited.insert(recipe.kind)
    busy = true
    if testing || tour {
      drawable.addPresentedHandler { [weak self] _ in
        DispatchQueue.main.async { self?.presented += 1 }
      }
    }
    cmd.present(drawable)
    cmd.addCompletedHandler { [weak self] buffer in
      let failed = buffer.status == .error
      let seconds = buffer.gpuEndTime - buffer.gpuStartTime
      DispatchQueue.main.async {
        guard let self else { return }
        self.busy = false
        if failed {
          self.failures += 1
          self.current = nil
          self.upcoming = nil
        }
        self.frames += 1
        self.cost += seconds
        if self.frames >= 60 {
          let mean = self.cost / Double(self.frames)
          if mean > 0.005 {
            self.scale = max(0.55, self.scale - 0.1)
            self.fps = 12
          } else if mean < 0.0025 {
            self.scale = min(1, self.scale + 0.05)
            self.fps = 24
          }
          self.frames = 0
          self.cost = 0
        }
      }
    }
    cmd.commit()
  }
}

import MetalKit

let patterns: [Int32] = [0, 16, 17, 18]
let allPatterns = UInt32(BLOOM_MASK)
let patternNames: [Int32: String] = [0: "マンデルブロ集合", 16: "フローフィールド", 17: "流体", 18: "ボロノイ図"]
struct Recipe: Codable {
  var kind: Int32
  var seed, score: Float
  var hash: UInt64
  var center: [Double]?
  var period: Int?
  var steps: Int?
  var level: Int?
  var name: String { patternNames[kind] ?? "" }
  var raw: Scene { Scene(kind: kind, seed: seed, score: score, hash: hash) }
  init(_ s: Scene) {
    kind = s.kind
    seed = s.seed
    score = s.score
    hash = s.hash
  }
  init(_ j: Journey, _ depth: Int = 0) {
    self.init(Scene(kind: 0, seed: j.phase / 6.28, score: 0, hash: 0))
    center = [j.center.x.h, j.center.x.l, j.center.y.h, j.center.y.l]
    period = j.period
    steps = j.steps
    level = depth
  }
  var point: C? {
    guard let c = center, c.count == 4 else { return nil }
    return C(x: Real(c[0], c[1]), y: Real(c[2], c[3]))
  }
}

final class Landscape {
  var recipe: Recipe
  let journey: Journey?
  private var world: OpaquePointer?
  private var image: MTLTexture?
  private var carry: Float = 0
  var age: Float = 0
  func style(_ auto: Bool) -> V { V(Float(recipe.kind), age, recipe.seed, auto ? 1 : 0) }
  init(_ r: Recipe) {
    recipe = r
    if r.kind == 0 {
      let j =
        r.point.flatMap { Explorer.solve($0, r.steps ?? 3, r.period ?? 2) }
        ?? Explorer.search(avoiding: [])
      journey = Journey(
        center: j.center, orbit: j.orbit, phase: r.seed * 6.28, period: j.period, steps: j.steps)
    } else {
      journey = nil
      world = worldCreate(r.kind, r.seed)
      if let world { _ = worldStep(world, 0) }
    }
  }
  deinit { if let world { worldFree(world) } }
  func field(
    _ gpu: GPU, _ cmd: MTLCommandBuffer, _ width: Int, _ height: Int, _ dt: Float,
    export: Bool = false
  ) -> MTLTexture {
    age += dt
    if let world {
      let n = Int(worldSize(recipe.kind))
      carry += dt
      if image == nil || carry >= 0.05 {
        if image == nil {
          let d = MTLTextureDescriptor.texture2DDescriptor(
            pixelFormat: .r8Unorm, width: n, height: n, mipmapped: false)
          d.storageMode = .shared
          d.usage = .shaderRead
          image = gpu.device.makeTexture(descriptor: d)!
        }
        image!.replace(
          region: MTLRegionMake2D(0, 0, n, n), mipmapLevel: 0, withBytes: worldStep(world, carry),
          bytesPerRow: n)
        carry = 0
      }
      return image!
    }
    // Flow lines are evaluated at the final pixel centers in the fragment pass.
    if recipe.kind == 16 {
      if image == nil { image = gpu.texture(1, 1) }
      return image!
    }
    let cap: Double = 2_600_000
    let factor = export ? 1 : min(1, sqrt(cap / Double(width * height)))
    let w = max(1, Int(Double(width) * factor))
    let h = max(1, Int(Double(height) * factor))
    if image?.width != w || image?.height != h { image = gpu.texture(w, h) }
    let e = cmd.makeComputeCommandEncoder()!
    e.setComputePipelineState(gpu.procedural)
    e.setTexture(image, index: 0)
    var cfg = V(Float(recipe.kind), age, recipe.seed, 0)
    e.setBytes(&cfg, length: 16, index: 0)
    e.dispatchThreads(
      .init(width: w, height: h, depth: 1),
      threadsPerThreadgroup: .init(width: 16, height: 8, depth: 1))
    e.endEncoding()
    return image!
  }
}

final class Gallery {
  static let queue = DispatchQueue(label: "Bloom.explore", qos: .utility)
  let key: String
  var mask: UInt32 {
    didSet {
      save()
      invalidate()
    }
  }
  var theme: Int { didSet { save() } }
  var entries: [Recipe], favorites: [Recipe], bans: [Recipe]
  var ready: Landscape?
  var searching = false
  var revision = 0
  init(_ key: String) {
    self.key = key
    let d = UserDefaults.standard
    mask = UInt32(truncatingIfNeeded: d.integer(forKey: key + ".mask")) & allPatterns
    if mask.nonzeroBitCount != 1 { mask = allPatterns }
    theme = d.object(forKey: key + ".theme") as? Int ?? d.integer(forKey: "theme")
    if !(0...6).contains(theme) { theme = 0 }
    func load(_ name: String) -> [Recipe] {
      (try? JSONDecoder().decode([Recipe].self, from: d.data(forKey: key + name) ?? Data())) ?? []
    }
    entries = load(".history").filter { patterns.contains($0.kind) }
    favorites = load(d.data(forKey: key + ".stars4") == nil ? ".stars" : ".stars4").filter {
      patterns.contains($0.kind)
    }
    bans = load(".bans").filter { patterns.contains($0.kind) }
  }
  func save() {
    let d = UserDefaults.standard
    d.set(Int(mask), forKey: key + ".mask")
    d.set(theme, forKey: key + ".theme")
    for (suffix, list) in [(".history", entries), (".stars4", favorites), (".bans", bans)] {
      d.set(try? JSONEncoder().encode(Array(list.suffix(48))), forKey: key + suffix)
    }
  }
  func invalidate() {
    revision += 1
    ready = nil
    searching = false
  }
  func prepare(_ specific: Recipe? = nil) {
    guard !searching, ready == nil else { return }
    searching = true
    let token = revision
    let m = mask
    let past = entries
    let excluded = bans
    Self.queue.async { [weak self] in
      let a = past.map { $0.raw }
      let b = excluded.map { $0.raw }
      var r =
        specific
        ?? Recipe(discover(m, a, Int32(a.count), b, Int32(b.count), .random(in: 0 ... .max)))
      if specific == nil && r.kind == 0 {
        r = Recipe(Explorer.search(avoiding: (past + excluded).compactMap { $0.point }))
      }
      let next = Landscape(r)
      DispatchQueue.main.async { [weak self] in
        guard let self, token == self.revision else { return }
        self.ready = next
        self.searching = false
      }
    }
  }
}

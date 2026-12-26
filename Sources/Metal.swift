import MetalKit

typealias V = SIMD4<Float>
struct Palette {
  let low, mid, high: V
  static let all = (0..<6).map { i -> Palette in
    let p = paletteAt(Int32(i))!
    return Palette(
      low: V(p[0], p[1], p[2], 0), mid: V(p[3], p[4], p[5], 0), high: V(p[6], p[7], p[8], 0))
  }
  func blend(_ other: Palette, _ t: Float) -> Palette {
    Palette(
      low: low + (other.low - low) * t, mid: mid + (other.mid - mid) * t,
      high: high + (other.high - high) * t)
  }
}
struct Frame {
  var view, motion, low, mid, high, extra: V
}
final class GPU {
  let device: MTLDevice
  let queue: MTLCommandQueue
  let procedural: MTLComputePipelineState
  let compute: MTLComputePipelineState
  let display: MTLRenderPipelineState
  init() throws {
    guard let d = MTLCreateSystemDefaultDevice(), let q = d.makeCommandQueue() else {
      throw NSError(domain: "Metal", code: 1)
    }
    device = d
    queue = q
    let url = Bundle.main.url(forResource: "Fractal", withExtension: "metal")!
    let fields = try String(
      contentsOf: url.deletingLastPathComponent().appendingPathComponent("Fields.inc"),
      encoding: .utf8)
    let source = try String(contentsOf: url, encoding: .utf8).replacingOccurrences(
      of: "// FIELDS", with: fields)
    let lib = try d.makeLibrary(source: source, options: nil)
    procedural = try d.makeComputePipelineState(function: lib.makeFunction(name: "sceneField")!)
    compute = try d.makeComputePipelineState(function: lib.makeFunction(name: "field")!)
    let p = MTLRenderPipelineDescriptor()
    p.vertexFunction = lib.makeFunction(name: "triangle")
    p.fragmentFunction = lib.makeFunction(name: "color")
    p.colorAttachments[0].pixelFormat = .bgra8Unorm
    display = try d.makeRenderPipelineState(descriptor: p)
  }

  func texture(_ w: Int, _ h: Int, output: Bool = false) -> MTLTexture {
    let desc = MTLTextureDescriptor.texture2DDescriptor(
      pixelFormat: output ? .bgra8Unorm : .r16Float, width: w, height: h, mipmapped: false)
    desc.usage = output ? [.renderTarget] : [.shaderWrite, .shaderRead]
    desc.storageMode = output ? .shared : .private
    return device.makeTexture(descriptor: desc)!
  }
  func generate(
    _ cmd: MTLCommandBuffer, _ tex: MTLTexture, _ j: Journey, _ level: Int, row: Int = 0,
    rows: Int? = nil
  ) {
    let e = cmd.makeComputeCommandEncoder()!
    e.setComputePipelineState(compute)
    e.setTexture(tex, index: 0)
    let buf = device.makeBuffer(
      bytes: j.orbit, length: j.orbit.count * 8, options: .storageModeShared)!
    e.setBuffer(buf, offset: 0, index: 0)
    var cfg = V(
      0.18 * pow(0.8, Float(level)), Float(min(1024, 300 + level * 4)), j.phase, Float(row))
    e.setBytes(&cfg, length: 16, index: 1)
    e.dispatchThreads(
      .init(width: tex.width, height: rows ?? tex.height, depth: 1),
      threadsPerThreadgroup: .init(width: 16, height: 8, depth: 1))
    e.endEncoding()
  }
  func draw(
    _ cmd: MTLCommandBuffer, _ pass: MTLRenderPassDescriptor, _ a: MTLTexture, _ b: MTLTexture,
    _ t: Float, _ time: Float, _ palette: Palette, _ transition: Bool = false,
    flat: Bool = false, brightness: Float = 1, previous: MTLTexture? = nil, fade: Float = 1
  ) {
    let out = pass.colorAttachments[0].texture!
    let z: Float = 0.74 * pow(0.8, t)
    let mix = max(0, (t - 0.2) / 0.8)
    var f = Frame(
      view: V(
        1 / Float(out.width), 1 / Float(out.height), z, transition ? 0.81 - 0.07 * t : z * 1.25),
      motion: V(0.029 * sin(time * 0.031), 0.026 * cos(time * 0.046), mix * mix * (3 - 2 * mix), 0),
      low: palette.low, mid: palette.mid, high: palette.high, extra: V(brightness, fade, 0, 0))
    if flat {
      f.view.z = 1
      f.view.w = 1
      f.motion = .zero
      if a.pixelFormat == .r8Unorm {
        let ratio = Float(out.width) / Float(out.height)
        f.extra.z = max(1, ratio) * (a.width == 192 ? -1 : 1)
        f.extra.w = max(1, 1 / ratio)
      }
    }

    let e = cmd.makeRenderCommandEncoder(descriptor: pass)!
    e.setRenderPipelineState(display)
    e.setFragmentBytes(&f, length: MemoryLayout<Frame>.stride, index: 0)
    e.setFragmentTexture(previous ?? a, index: 2)
    e.setFragmentTexture(a, index: 0)
    e.setFragmentTexture(b, index: 1)
    e.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: 3)
    e.endEncoding()
  }
}

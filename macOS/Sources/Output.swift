import MetalKit
import UniformTypeIdentifiers

extension GPU {
  func pass(_ output: MTLTexture) -> MTLRenderPassDescriptor {
    let pass = MTLRenderPassDescriptor()
    pass.colorAttachments[0].texture = output
    pass.colorAttachments[0].loadAction = .dontCare
    pass.colorAttachments[0].storeAction = .store
    return pass
  }
  func bitmap(_ texture: MTLTexture) -> NSBitmapImageRep {
    let w = texture.width
    let h = texture.height
    let rep = NSBitmapImageRep(
      bitmapDataPlanes: nil, pixelsWide: w, pixelsHigh: h, bitsPerSample: 8, samplesPerPixel: 4,
      hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: w * 4,
      bitsPerPixel: 32)!
    let p = rep.bitmapData!
    texture.getBytes(p, bytesPerRow: w * 4, from: MTLRegionMake2D(0, 0, w, h), mipmapLevel: 0)
    for i in stride(from: 0, to: w * h * 4, by: 4) {
      let b = p[i]
      p[i] = p[i + 2]
      p[i + 2] = b
    }
    return rep
  }
}

extension Desktop {
  func snapshot(_ cmd: MTLCommandBuffer, _ width: Int, full: Bool = false) -> MTLTexture? {
    guard var a = current else { return nil }
    let h = max(1, Int(CGFloat(width) * size.height / size.width))
    var b = upcoming ?? a
    if full {
      if let art = landscape {
        a = art.field(gpu, cmd, width, h, 0, export: true)
        b = a
      } else {
        a = gpu.texture(width, h)
        b = gpu.texture(width, h)
        gpu.generate(cmd, a, scene, level)
        gpu.generate(cmd, b, scene, level + 1)
      }
    }
    let out = gpu.texture(width, h, output: true)
    gpu.draw(
      cmd, gpu.pass(out), a, b, progress, elapsed, palette, flat: landscape != nil,
      style: landscape?.style(gallery.theme == 0) ?? V(0, elapsed, 0, gallery.theme == 0 ? 1 : 0),
      brightness: brightness)
    return out
  }
  func export(_ preview: Bool) {
    let panel = NSSavePanel()
    panel.allowedContentTypes = [.png]
    panel.nameFieldStringValue = recipe.name + ".png"
    if !preview && panel.runModal() != .OK { return }
    guard let cmd = gpu.queue.makeCommandBuffer(),
      let out = snapshot(
        cmd, preview ? 860 : Int(3840 * min(1, size.width / size.height)), full: !preview)
    else { return }
    cmd.commit()
    cmd.waitUntilCompleted()
    guard cmd.status == .completed else { return }
    let rep = gpu.bitmap(out)
    if preview {
      let alert = NSAlert()
      alert.messageText = recipe.name
      alert.informativeText = details
      let image = NSImage(size: rep.size)
      image.addRepresentation(rep)
      let box = NSImageView(
        frame: NSRect(x: 0, y: 0, width: 520, height: min(500, 520 * size.height / size.width)))
      box.image = image
      box.imageScaling = .scaleProportionallyUpOrDown
      alert.accessoryView = box
      alert.runModal()
    } else if let url = panel.url {
      do {
        try rep.representation(using: .png, properties: [:])?.write(to: url, options: .atomic)
      } catch { NSAlert(error: error).runModal() }
    }
  }
}

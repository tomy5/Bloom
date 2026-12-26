import MetalKit

typealias V = SIMD4<Float>
struct Palette {
    let low, mid, high: V
    static let all = [
        Palette(low:V(0.025,0.036,0.09,0),mid:V(0.16,0.34,0.54,0),high:V(0.78,0.86,0.93,0)),
        Palette(low:V(0.018,0.055,0.069,0),mid:V(0.10,0.39,0.37,0),high:V(0.84,0.84,0.62,0)),
        Palette(low:V(0.072,0.04,0.085,0),mid:V(0.49,0.24,0.22,0),high:V(0.98,0.81,0.57,0)),
        Palette(low:V(0.041,0.025,0.081,0),mid:V(0.32,0.24,0.49,0),high:V(0.90,0.74,0.81,0))]
    func blend(_ other: Palette, _ t: Float) -> Palette {
        Palette(low:low+(other.low-low)*t,mid:mid+(other.mid-mid)*t,high:high+(other.high-high)*t)
    }
}
struct Frame {
    var view, motion, low, mid, high: V
}
final class GPU {
    let device: MTLDevice
    let queue: MTLCommandQueue
    let compute: MTLComputePipelineState
    let display: MTLRenderPipelineState
    init() throws {
        guard let d = MTLCreateSystemDefaultDevice(), let q = d.makeCommandQueue() else {
            throw NSError(domain:"Metal",code:1)
        }
        device=d; queue=q
        let url = Bundle.main.url(forResource:"Fractal",withExtension:"metal")!
        let lib = try d.makeLibrary(source:String(contentsOf:url,encoding:.utf8), options:nil)
        compute = try d.makeComputePipelineState(function:lib.makeFunction(name:"field")!)
        let p = MTLRenderPipelineDescriptor()
        p.vertexFunction=lib.makeFunction(name:"triangle")
        p.fragmentFunction=lib.makeFunction(name:"color")
        p.colorAttachments[0].pixelFormat = .bgra8Unorm
        display = try d.makeRenderPipelineState(descriptor:p)
    }

    func texture(_ w:Int,_ h:Int, output:Bool=false) -> MTLTexture {
        let desc = MTLTextureDescriptor.texture2DDescriptor(pixelFormat:output ? .bgra8Unorm : .r16Float,width:w,height:h,mipmapped:false)
        desc.usage = output ? [.renderTarget] : [.shaderWrite,.shaderRead]
        desc.storageMode = output ? .shared : .private
        return device.makeTexture(descriptor:desc)!
    }
    func generate(_ cmd: MTLCommandBuffer,_ tex:MTLTexture,_ j:Journey,_ level:Int, row:Int=0, rows:Int?=nil) {
        let e = cmd.makeComputeCommandEncoder()!
        e.setComputePipelineState(compute)
        e.setTexture(tex,index:0)
        let buf=device.makeBuffer(bytes:j.orbit,length:j.orbit.count*8,options:.storageModeShared)!
        e.setBuffer(buf,offset:0,index:0)
        var cfg=V(0.18*pow(0.8,Float(level)),Float(min(1024,300+level*4)),j.phase,Float(row))
        e.setBytes(&cfg,length:16,index:1)
        e.dispatchThreads(.init(width:tex.width,height:rows ?? tex.height,depth:1),threadsPerThreadgroup:.init(width:16,height:8,depth:1))
        e.endEncoding()
    }
    func draw(_ cmd:MTLCommandBuffer,_ pass:MTLRenderPassDescriptor,_ a:MTLTexture,_ b:MTLTexture,
              _ t:Float,_ time:Float,_ palette:Palette,_ transition:Bool=false) {
        let out=pass.colorAttachments[0].texture!
        let z:Float=0.74*pow(0.8,t)
        let mix = max(0,(t-0.2)/0.8)
        var f=Frame(view:V(1/Float(out.width),1/Float(out.height),z,transition ? 0.81-0.07*t : z*1.25),
                    motion:V(0.029*sin(time*0.031),0.026*cos(time*0.046),mix*mix*(3-2*mix),0),
                    low:palette.low,mid:palette.mid,high:palette.high)
        let e=cmd.makeRenderCommandEncoder(descriptor:pass)!
        e.setRenderPipelineState(display)
        e.setFragmentBytes(&f,length:MemoryLayout<Frame>.stride,index:0)
        e.setFragmentTexture(a,index:0); e.setFragmentTexture(b,index:1)
        e.drawPrimitives(type:.triangle,vertexStart:0,vertexCount:3)
        e.endEncoding()
    }
}

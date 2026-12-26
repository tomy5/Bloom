import AppKit
import Metal

func benchmark(_ gpu:GPU) {
    let j=Explorer.solve(C(y:Real(1)),3,2)!
    precondition(j.orbit[5] == j.orbit[3])
    var recent=[C]()
    for index in 0..<3 {
        let scene=Explorer.search(avoiding:recent)
        recent.append(scene.center)
        compare(gpu,scene,0)
        compare(gpu,scene,195)
        print(scene.center,scene.period,scene.steps)
        for level in [0,60,195] {
            autoreleasepool {
                let w=index==0 ? 3840 : 1440, h=w*9/16
                let a=gpu.texture(w,h), b=gpu.texture(w,h), out=gpu.texture(w,h,output:true)
                let pass=MTLRenderPassDescriptor()
                pass.colorAttachments[0].texture=out
                pass.colorAttachments[0].loadAction = .dontCare
                pass.colorAttachments[0].storeAction = .store
                func measure(_ body:(MTLCommandBuffer)->Void)->Double {
                    let cmd=gpu.queue.makeCommandBuffer()!
                    body(cmd); cmd.commit(); cmd.waitUntilCompleted()
                    precondition(cmd.status == .completed)
                    return 1000*(cmd.gpuEndTime-cmd.gpuStartTime)
                }
                let ms=measure {gpu.generate($0,a,scene,level)}
                let stripes=(0..<8).map { i in
                    measure {gpu.generate($0,b,scene,level+1,row:i*h/8,rows:(i+1)*h/8-i*h/8)}
                }
                let draw=measure { cmd in
                    for _ in 0..<10 {gpu.draw(cmd,pass,a,b,0.5,0,Palette.all[index])}
                }/10
                var px=[UInt8](repeating:0,count:w*h*4)
                px.withUnsafeMutableBytes {out.getBytes($0.baseAddress!,bytesPerRow:w*4,from:MTLRegionMake2D(0,0,w,h),mipmapLevel:0)}
                var sum=0.0,sq=0.0
                for i in stride(from:1,to:px.count,by:4){let g=Double(px[i]);sum+=g;sq+=g*g}
                let count=Double(w*h)
                print(w,level,"compute",ms,"max stripe",stripes.max()!,"draw",draw,"green SD",sqrt(sq/count-pow(sum/count,2)))
                let rep=NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:w,pixelsHigh:h,bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,bytesPerRow:w*4,bitsPerPixel:32)!
                for i in stride(from:0,to:px.count,by:4){px.swapAt(i,i+2)}
                rep.bitmapData!.update(from:px,count:px.count)
                try! rep.representation(using:.jpeg,properties:[.compressionFactor:0.9])!.write(to:URL(fileURLWithPath:"frame-\(index)-\(level).jpg"))
            }
        }
    }
}

// Independent direct iteration at the actual pixel coordinates, without rebasing.
func compare(_ gpu:GPU,_ scene:Journey,_ level:Int) {
    let n=64
    let desc=MTLTextureDescriptor.texture2DDescriptor(pixelFormat:.r16Float,width:n,height:n,mipmapped:false)
    desc.storageMode = .shared
    desc.usage = .shaderWrite
    let field=gpu.device.makeTexture(descriptor:desc)!
    let cmd=gpu.queue.makeCommandBuffer()!
    gpu.generate(cmd,field,scene,level)
    cmd.commit()
    cmd.waitUntilCompleted()
    precondition(cmd.status == .completed)
    var data=[Float16](repeating:0,count:n*n)
    data.withUnsafeMutableBytes {
        field.getBytes($0.baseAddress!,bytesPerRow:2*n,from:MTLRegionMake2D(0,0,n,n),mipmapLevel:0)
    }
    let span=Float(0.18)*pow(Float(0.8),Float(level))
    let limit=min(1024,300+4*level)
    var matches=0
    for k in data.indices {
        let x=(Float(k%n)-31.5)*span/64
        let y=(31.5-Float(k/n))*span/64
        let c=scene.center+C(x:Real(Double(x)),y:Real(Double(y)))
        var z=C(), target=0.0
        for i in 0..<limit {
            z=z*z+c
            if z.norm>256 {
                let t=Double(i)+2-log2(0.5*log(z.norm))
                let v=1.62*t/(1+0.012*t)+1.8*log(t)+Double(scene.phase)
                let m=max(0,min(1,(Double(limit)-t)/18))
                target=(0.48+0.30*cos(v)+0.19*cos(0.459*v+1.1))*m*m*(3-2*m)
                break
            }
        }
        if abs(Double(data[k])-target)<0.01 { matches+=1 }
    }
    print("CPU vs GPU",level,matches,"/",data.count)
}

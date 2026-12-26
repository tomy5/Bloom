import MetalKit

final class Backdrop: NSWindow {
    override var canBecomeKey:Bool { false }
    override var canBecomeMain:Bool { false }
}

final class Desktop: NSObject, MTKViewDelegate {
    private var render: (() -> Void)?
    func mtkView(_ view: MTKView, drawableSizeWillChange size: CGSize) {}
    func draw(in view: MTKView) { render?() }
    var presented=0, failures=0
    var testing=false
    let window:Backdrop
    let view:MTKView
    let gpu:GPU
    let size:CGSize
    var scene:Journey
    var pending:Journey?
    var history=[C]()
    var level=0, limit=Int.random(in:145...205)
    var elapsed:Float=0, progress:Float=0
    var current:MTLTexture?, upcoming:MTLTexture?
    var row=0
    var busy=false, requested=false
    var last:Double=0, fps=24.0, scale=1.0
    var palette=Palette.all[0]
    var cost=0.0
    var frames=0

    init(_ screen:NSScreen,_ gpu:GPU) {
        self.gpu=gpu
        scene=Explorer.search(avoiding:[])
        size=screen.convertRectToBacking(screen.frame).size
        window=Backdrop(contentRect:screen.frame,styleMask:.borderless,backing:.buffered,defer:false)
        window.level=NSWindow.Level(rawValue:Int(CGWindowLevelForKey(.desktopIconWindow))-1)
        window.isReleasedWhenClosed=false
        window.isOpaque=true
        window.backgroundColor = .black
        window.hasShadow=false
        window.ignoresMouseEvents=true
        window.collectionBehavior=[.canJoinAllSpaces,.stationary,.ignoresCycle]
        window.animationBehavior = .none
        view=MTKView(frame:NSRect(origin:.zero,size:screen.frame.size),device:gpu.device)
        super.init()
        view.delegate=self
        view.isPaused=true
        view.enableSetNeedsDisplay=false
        view.autoResizeDrawable=false
        window.contentView=view
        window.setFrame(screen.frame,display:false)
        window.orderFrontRegardless()
    }
    deinit {window.close()}

    func tick(_ now:Double,_ settings:Settings,_ eco:Bool) {
        guard window.occlusionState.contains(.visible),!settings.paused else {last=0;return}
        let target=eco ? 10.0 : fps
        guard !busy, last==0 || now-last >= 0.92/target else {return}
        let dt=Float(last==0 ? 0 : min(now-last,0.2))
        let factor=min(scale,eco ? 0.62 : 1,sqrt(8294400/(size.width*size.height)))
        let output=CGSize(width:max(1,floor(size.width*factor)),height:max(1,floor(size.height*factor)))
        if view.drawableSize != output { view.drawableSize=output }
        render = { [unowned self] in self.encode(now,dt,output,settings) }
        view.draw()
        render=nil
    }
    private func encode(_ now:Double,_ dt:Float,_ output:CGSize,_ settings:Settings) {
        guard let pass=view.currentRenderPassDescriptor,let drawable=view.currentDrawable,
              let cmd=gpu.queue.makeCommandBuffer() else {return}

        last=now
        elapsed+=dt
        let w=Int(output.width), h=Int(output.height)
        if current==nil {
            current=gpu.texture(w,h)
            gpu.generate(cmd,current!,scene,level)
        }
        if upcoming==nil {
            if requested || level>=limit {
                history=Array((history+[scene.center]).suffix(12))
                pending=Explorer.search(avoiding:history)
                requested=false
            }
            upcoming=gpu.texture(w,h)
            row=0
        }
        let a=current!, b=upcoming!
        let generating=row<b.height
        if generating {
            let rows=min(b.height-row,max(1,(b.height+7)/8))
            gpu.generate(cmd,b,pending ?? scene,pending==nil ? level+1 : 0,row:row,rows:rows)
            row+=rows
        }
        let duration:Float=testing ? 1.5 : (pending==nil ? 6/Float(settings.speed) : 9)
        progress=min(row<b.height ? 0.2 : 1,progress+dt/duration)
        let p=elapsed/95
        let i=Int(p)%4
        let auto=Palette.all[i].blend(Palette.all[(i+1)%4],0.5-0.5*cos(.pi*(p-floor(p))))
        palette=palette.blend(settings.theme==0 ? auto : Palette.all[settings.theme-1],min(1,dt*0.85))
        gpu.draw(cmd,pass,a,row<b.height ? a : b,progress,elapsed,palette,pending != nil)
        if progress>=1 {
            if let next=pending {
                scene=next; level=0; limit=Int.random(in:145...205); pending=nil
            } else {level+=1}
            current=b; upcoming=nil; progress=0
        }
        busy=true
        if testing {
            drawable.addPresentedHandler { [weak self] _ in
                DispatchQueue.main.async { self?.presented += 1 }
            }
        }
        cmd.present(drawable)
        cmd.addCompletedHandler { [weak self] buffer in
            let failed=buffer.status == .error
            let seconds=buffer.gpuEndTime-buffer.gpuStartTime
            DispatchQueue.main.async {
                guard let self else {return}
                self.busy=false
                if failed {self.failures+=1; self.current=nil; self.upcoming=nil}
                self.frames+=1
                self.cost+=seconds
                if self.frames>=60 {
                    let mean=self.cost/Double(self.frames)
                    if mean>0.005 {
                        self.scale=max(0.55,self.scale-0.1);self.fps=12
                    } else if mean<0.0025 {
                        self.scale=min(1,self.scale+0.05);self.fps=24
                    }
                    self.frames=0;self.cost=0
                }
            }
        }
        cmd.commit()
    }
}

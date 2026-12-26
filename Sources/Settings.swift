import AppKit
import ServiceManagement
import IOKit.ps

final class Settings: NSObject, NSMenuDelegate {
    let item=NSStatusBar.system.statusItem(withLength:NSStatusItem.squareLength)
    let defaults=UserDefaults.standard
    var paused=false
    var next: () -> Void = {}
    var speed:Double { [0.5,1,2][defaults.integer(forKey:"speed")] }
    var theme:Int { defaults.integer(forKey:"theme") }
    var eco:Bool {
        if ProcessInfo.processInfo.isLowPowerModeEnabled { return true }
        guard defaults.bool(forKey:"battery"), let info=IOPSCopyPowerSourcesInfo()?.takeRetainedValue() else {return false}
        return IOPSGetProvidingPowerSourceType(info)?.takeUnretainedValue() as String? == "Battery Power"
    }
    override init() {
        super.init()
        defaults.register(defaults:["speed":1,"battery":true])
        item.button?.image=NSImage(systemSymbolName:"spiral",accessibilityDescription:"Mandelbrot") ?? NSImage(systemSymbolName:"moon",accessibilityDescription:"Mandelbrot")
        let menu=NSMenu()
        menu.delegate=self
        item.menu=menu
    }
    func menuNeedsUpdate(_ menu:NSMenu) {
        menu.removeAllItems()
        func add(_ title:String,_ tag:Int,_ checked:Bool=false,_ parent:NSMenu?=nil)->NSMenuItem {
            let row=(parent ?? menu).addItem(withTitle:title,action:#selector(selectItem(_:)),keyEquivalent:"")
            row.target=self; row.tag=tag; row.state=checked ? .on : .off
            return row
        }
        add(paused ? "再開" : "一時停止",1).keyEquivalent=" "
        _=add("次の風景へ",2)
        menu.addItem(.separator())
        for (title,choices,key,offset) in [("色彩",["自動","星雲","苔と翡翠","琥珀","紫水晶"],"theme",10),
                                           ("ズーム速度",["ゆっくり","標準","速め"],"speed",20)] {
            let sub=NSMenu()
            add(title,0).submenu=sub
            for (i,s) in choices.enumerated(){ _=add(s,offset+i,defaults.integer(forKey:key)==i,sub) }
        }
        _=add("バッテリー使用時に省電力",3,defaults.bool(forKey:"battery"))
        _=add("ログイン時に起動",4,SMAppService.mainApp.status == .enabled)
        menu.addItem(.separator())
        add("Mandelbrot を終了",5).keyEquivalent="q"
    }
    @objc func selectItem(_ row:NSMenuItem) {
        switch row.tag {
        case 1: paused.toggle()
        case 2: paused=false; next()
        case 3: defaults.set(!defaults.bool(forKey:"battery"),forKey:"battery")
        case 4:
            let service=SMAppService.mainApp
            do {
                if service.status == .enabled {try service.unregister()}
                else {
                    if service.status != .requiresApproval {try service.register()}
                    if service.status == .requiresApproval {SMAppService.openSystemSettingsLoginItems()}
                }
            } catch {NSAlert(error:error).runModal()}
        case 5: NSApp.terminate(nil)
        case 10...14: defaults.set(row.tag-10,forKey:"theme")
        case 20...22: defaults.set(row.tag-20,forKey:"speed")
        default:break
        }
    }
}

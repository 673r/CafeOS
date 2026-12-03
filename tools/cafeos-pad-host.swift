import Foundation
import GameController
import Darwin

struct PadPacket {
    var magic: UInt32
    var seq: UInt32
    var buttons: UInt32
    var lx: Int16
    var ly: Int16
    var rx: Int16
    var ry: Int16
    var l2: UInt8
    var r2: UInt8
    var pad: UInt16
}

let PAD_MAGIC: UInt32 = 0x43415044 // "CAPD" LE
let BTN_SOUTH: UInt32 = 1 << 0
let BTN_EAST: UInt32  = 1 << 1
let BTN_WEST: UInt32  = 1 << 2
let BTN_NORTH: UInt32 = 1 << 3
let BTN_L1: UInt32    = 1 << 4
let BTN_R1: UInt32    = 1 << 5
let BTN_L3: UInt32    = 1 << 6
let BTN_R3: UInt32    = 1 << 7
let BTN_SHARE: UInt32 = 1 << 8
let BTN_OPTS: UInt32  = 1 << 9
let BTN_HOME: UInt32  = 1 << 10
let BTN_UP: UInt32    = 1 << 11
let BTN_DOWN: UInt32  = 1 << 12
let BTN_LEFT: UInt32  = 1 << 13
let BTN_RIGHT: UInt32 = 1 << 14
let FLAG_CONN: UInt32 = 1 << 15

func clampAxis(_ v: Float, invert: Bool = false) -> Int16 {
    let val = invert ? -v : v
    if abs(val) < 0.12 { return 0 }
    let scaled = Int(round(max(-1.0, min(1.0, val)) * 32767.0))
    return Int16(max(-32767, min(32767, scaled)))
}

func clampTrigger(_ v: Float) -> UInt8 {
    let scaled = Int(round(max(0.0, min(1.0, v)) * 255.0))
    return UInt8(max(0, min(255, scaled)))
}

class PadHostServer {
    private var listenFd: Int32 = -1
    private var clientFd: Int32 = -1
    private var seq: UInt32 = 0
    private var lastStatePacket: PadPacket?
    private var lastSendTime: TimeInterval = 0
    private var activeController: GCController?

    init(port: UInt16) {
        signal(SIGPIPE, SIG_IGN)
        setupSocket(port: port)
        setupControllers()
    }

    private func setupSocket(port: UInt16) {
        listenFd = socket(AF_INET, SOCK_STREAM, 0)
        guard listenFd >= 0 else {
            fputs("[cafeos-pad-host] socket() failed: \(errno)\n", stderr)
            exit(1)
        }
        var yes: Int32 = 1
        setsockopt(listenFd, SOL_SOCKET, SO_REUSEADDR, &yes, socklen_t(MemoryLayout<Int32>.size))
        let flags = fcntl(listenFd, F_GETFL, 0)
        _ = fcntl(listenFd, F_SETFL, flags | O_NONBLOCK)

        var addr = sockaddr_in()
        addr.sin_len = UInt8(MemoryLayout<sockaddr_in>.size)
        addr.sin_family = sa_family_t(AF_INET)
        addr.sin_port = port.bigEndian
        addr.sin_addr = in_addr(s_addr: inet_addr("127.0.0.1"))

        let bindRes = withUnsafePointer(to: &addr) {
            $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
                Darwin.bind(listenFd, $0, socklen_t(MemoryLayout<sockaddr_in>.size))
            }
        }
        if bindRes != 0 {
            fputs("[cafeos-pad-host] bind(127.0.0.1:\(port)) failed: \(errno)\n", stderr)
            exit(1)
        }
        if listen(listenFd, 4) != 0 {
            fputs("[cafeos-pad-host] listen() failed: \(errno)\n", stderr)
            exit(1)
        }
        fputs("[cafeos-pad-host] Listening on 127.0.0.1:\(port)\n", stderr)
    }

    private func isPlayStation(_ c: GCController) -> Bool {
        if c.extendedGamepad is GCDualShockGamepad || c.extendedGamepad is GCDualSenseGamepad {
            return true
        }
        let name = (c.vendorName ?? "").lowercased()
        let cat = c.productCategory.lowercased()
        return name.contains("dualshock") || name.contains("dualsense") || name.contains("sony") ||
               name.contains("wireless controller") || cat.contains("dualshock") || cat.contains("dualsense")
    }

    private func hasActiveInput(_ gp: GCExtendedGamepad) -> Bool {
        if gp.buttonA.isPressed || gp.buttonB.isPressed || gp.buttonX.isPressed || gp.buttonY.isPressed ||
           gp.leftShoulder.isPressed || gp.rightShoulder.isPressed || gp.buttonMenu.isPressed ||
           gp.buttonOptions?.isPressed == true || gp.buttonHome?.isPressed == true ||
           gp.dpad.up.isPressed || gp.dpad.down.isPressed || gp.dpad.left.isPressed || gp.dpad.right.isPressed ||
           gp.leftThumbstickButton?.isPressed == true || gp.rightThumbstickButton?.isPressed == true {
            return true
        }
        if gp.leftTrigger.value > 0.25 || gp.rightTrigger.value > 0.25 {
            return true
        }
        return abs(gp.leftThumbstick.xAxis.value) > 0.35 ||
               abs(gp.leftThumbstick.yAxis.value) > 0.35 ||
               abs(gp.rightThumbstick.xAxis.value) > 0.35 ||
               abs(gp.rightThumbstick.yAxis.value) > 0.35
    }

    private func setupControllers() {
        GCController.shouldMonitorBackgroundEvents = true
        NotificationCenter.default.addObserver(
            forName: .GCControllerDidConnect,
            object: nil,
            queue: .main
        ) { [weak self] note in
            self?.pickController(preferred: note.object as? GCController)
        }
        NotificationCenter.default.addObserver(
            forName: .GCControllerDidDisconnect,
            object: nil,
            queue: .main
        ) { [weak self] _ in
            self?.pickController()
        }
        GCController.startWirelessControllerDiscovery(completionHandler: nil)
        pickController()
    }

    private func pickController(preferred: GCController? = nil) {
        let ctrls = GCController.controllers().filter { $0.extendedGamepad != nil }
        let chosen: GCController?
        if let pref = preferred, pref.extendedGamepad != nil {
            if let cur = activeController, isPlayStation(cur) && !isPlayStation(pref) && ctrls.contains(where: { $0 === cur }) {
                chosen = cur
            } else {
                chosen = pref
            }
        } else {
            chosen = ctrls.first(where: isPlayStation) ?? ctrls.last
        }
        if chosen !== activeController {
            activeController = chosen
            if let c = chosen {
                fputs("[cafeos-pad-host] Controller connected: \(c.vendorName ?? "Unknown") (\(c.productCategory))\n", stderr)
            } else {
                fputs("[cafeos-pad-host] No active extended controller\n", stderr)
            }
            lastStatePacket = nil
        }
    }

    private func acceptIfNeeded() {
        while true {
            var addr = sockaddr_in()
            var len = socklen_t(MemoryLayout<sockaddr_in>.size)
            let fd = withUnsafeMutablePointer(to: &addr) {
                $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
                    Darwin.accept(listenFd, $0, &len)
                }
            }
            if fd < 0 { break }
            var nodelay: Int32 = 1
            setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &nodelay, socklen_t(MemoryLayout<Int32>.size))
            let flags = fcntl(fd, F_GETFL, 0)
            _ = fcntl(fd, F_SETFL, flags | O_NONBLOCK)
            if clientFd >= 0 {
                close(clientFd)
            }
            clientFd = fd
            lastStatePacket = nil
            fputs("[cafeos-pad-host] Guest pad bridge connected (fd=\(fd))\n", stderr)
        }
    }

    private func currentPacket() -> PadPacket {
        let ctrls = GCController.controllers().filter { $0.extendedGamepad != nil }
        if activeController == nil || !ctrls.contains(where: { $0 === activeController }) {
            pickController()
        } else if let cur = activeController, !isPlayStation(cur), let ps = ctrls.first(where: isPlayStation) {
            activeController = ps
            lastStatePacket = nil
            fputs("[cafeos-pad-host] Switched to PlayStation controller: \(ps.vendorName ?? "Unknown") (\(ps.productCategory))\n", stderr)
        } else if let curGp = activeController?.extendedGamepad, !hasActiveInput(curGp) {
            if let other = ctrls.first(where: { $0 !== activeController && $0.extendedGamepad.map(hasActiveInput) == true }) {
                activeController = other
                lastStatePacket = nil
                fputs("[cafeos-pad-host] Switched active controller: \(other.vendorName ?? "Unknown") (\(other.productCategory))\n", stderr)
            }
        }
        guard let gp = activeController?.extendedGamepad else {
            return PadPacket(magic: PAD_MAGIC, seq: 0, buttons: 0, lx: 0, ly: 0, rx: 0, ry: 0, l2: 0, r2: 0, pad: 0)
        }

        var b: UInt32 = FLAG_CONN
        if gp.buttonA.isPressed { b |= BTN_SOUTH }
        if gp.buttonB.isPressed { b |= BTN_EAST }
        if gp.buttonX.isPressed { b |= BTN_WEST }
        if gp.buttonY.isPressed { b |= BTN_NORTH }
        if gp.leftShoulder.isPressed { b |= BTN_L1 }
        if gp.rightShoulder.isPressed { b |= BTN_R1 }
        if gp.leftThumbstickButton?.isPressed == true { b |= BTN_L3 }
        if gp.rightThumbstickButton?.isPressed == true { b |= BTN_R3 }
        if gp.buttonOptions?.isPressed == true { b |= BTN_SHARE }
        if gp.buttonMenu.isPressed { b |= BTN_OPTS }
        if gp.buttonHome?.isPressed == true { b |= BTN_HOME }
        if gp.dpad.up.isPressed { b |= BTN_UP }
        if gp.dpad.down.isPressed { b |= BTN_DOWN }
        if gp.dpad.left.isPressed { b |= BTN_LEFT }
        if gp.dpad.right.isPressed { b |= BTN_RIGHT }

        return PadPacket(
            magic: PAD_MAGIC,
            seq: 0,
            buttons: b,
            lx: clampAxis(gp.leftThumbstick.xAxis.value, invert: false),
            ly: clampAxis(gp.leftThumbstick.yAxis.value, invert: true),
            rx: clampAxis(gp.rightThumbstick.xAxis.value, invert: false),
            ry: clampAxis(gp.rightThumbstick.yAxis.value, invert: true),
            l2: clampTrigger(gp.leftTrigger.value),
            r2: clampTrigger(gp.rightTrigger.value),
            pad: 0
        )
    }

    private func packetsMatchState(_ a: PadPacket, _ b: PadPacket) -> Bool {
        return a.buttons == b.buttons &&
               a.lx == b.lx && a.ly == b.ly &&
               a.rx == b.rx && a.ry == b.ry &&
               a.l2 == b.l2 && a.r2 == b.r2
    }

    func tick() {
        acceptIfNeeded()
        guard clientFd >= 0 else { return }

        var pkt = currentPacket()
        let now = ProcessInfo.processInfo.systemUptime
        let changed = lastStatePacket == nil || !packetsMatchState(pkt, lastStatePacket!)
        if !changed && (now - lastSendTime) < 0.05 {
            return
        }

        seq &+= 1
        pkt.seq = seq
        var wire = pkt
        let size = MemoryLayout<PadPacket>.size
        let sent = withUnsafeBytes(of: &wire) { buf in
            Darwin.send(clientFd, buf.baseAddress!, size, 0)
        }
        if sent == size {
            lastStatePacket = pkt
            lastSendTime = now
        } else if sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK) {
            // Skip frame if socket buffer full
        } else {
            fputs("[cafeos-pad-host] Guest pad bridge disconnected\n", stderr)
            close(clientFd)
            clientFd = -1
            lastStatePacket = nil
        }
    }
}

let portEnv = ProcessInfo.processInfo.environment["CAFEOS_PAD_PORT"].flatMap { UInt16($0) } ?? 4446
let server = PadHostServer(port: portEnv)
Timer.scheduledTimer(withTimeInterval: 1.0 / 120.0, repeats: true) { _ in
    server.tick()
}
RunLoop.main.run()

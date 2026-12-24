//
//  GameViewController.swift
//  kis macOS
//
//  Created by Sylvain Gibouret on 21/10/2023.
//

import Cocoa
import MetalKit
import KisEngine
import KisRail

// Our macOS specific view controller
class GameViewController: NSViewController {

    var renderer: KisRenderer!
    var keyMonitor: Any?
    var resignObserver: Any?

    override func viewDidLoad() {
        super.viewDidLoad()

        guard let mtkView = self.view as? MTKView else {
            print("View attached to GameViewController is not an MTKView")
            return
        }

        // Select the device to render with.  We choose the default device
        guard let defaultDevice = MTLCreateSystemDefaultDevice() else {
            print("Metal is not supported on this device")
            return
        }

        renderer = KisRenderer()

        mtkView.device = defaultDevice
        mtkView.delegate = renderer

        let engineParams = UnsafeMutablePointer<kisEngineInitParams>.allocate(capacity: 1)

        guard let layer = mtkView.layer else {
            print("No metal layer")
            return
        }

        // MoltenVK sizes the Vulkan surface from the layer's bounds × contentsScale. Here the layer still
        // has the default scale of 1 while MTKView already sizes its drawable for the backing screen
        // (e.g. 2× on Retina), so the swapchain would be created at half resolution and only fill a
        // quarter of the view until the window is resized.
        if mtkView.bounds.width > 0 {
            layer.contentsScale = mtkView.drawableSize.width / mtkView.bounds.width
        }

        engineParams.pointee.m_metalLayer = UnsafeRawPointer(Unmanaged.passUnretained(layer).toOpaque())

        var dataPath : String
        if let resourcePath = Bundle.main.resourcePath {
            dataPath = resourcePath
        }
        else {
            dataPath = Bundle.main.bundlePath
        }

        copyStringToCCharArray(swiftString: dataPath, charArray: &engineParams.pointee.m_dataPath)

        engineParams.pointee.m_game = kisRailGetGame()
        kisEngineInit(engineParams)
        engineParams.deallocate()
        kisEngineSetContentScale(Float(mtkView.window?.backingScaleFactor ?? NSScreen.main?.backingScaleFactor ?? 1.0))

        // Pointer moves anywhere over the view, and keys typed and held while the window is in front.
        // A key typed again by auto-repeat is typed, but it was already held down.
        mtkView.addTrackingArea(NSTrackingArea(rect: .zero, options: [.mouseMoved, .mouseEnteredAndExited, .activeInKeyWindow, .inVisibleRect], owner: self, userInfo: nil))
        keyMonitor = NSEvent.addLocalMonitorForEvents(matching: [.keyDown, .keyUp]) { event in
            guard event.modifierFlags.intersection([.command, .control]).isEmpty else { return event }
            if let characters = event.charactersIgnoringModifiers {
                for scalar in characters.unicodeScalars {
                    let character = UInt32(scalar.value)
                    if event.type == .keyDown {
                        kisEngineKey(character)
                        if !event.isARepeat {
                            kisEngineKeyState(character, 1)
                        }
                    } else {
                        kisEngineKeyState(character, 0)
                    }
                }
            }
            return nil
        }

        // Keys going up while another window has the keyboard never reach us.
        resignObserver = NotificationCenter.default.addObserver(forName: NSWindow.didResignKeyNotification, object: nil, queue: .main) { _ in
            kisEngineReleaseKeys()
        }
    }

    // MARK: - Camera gestures

    // Scrolling (two fingers on a trackpad, a mouse's wheel) drags the view's content; with Command held,
    // it zooms. A trackpad's deltas are points; a wheel's are lines, about 10 points each.
    override func scrollWheel(with event: NSEvent) {
        let height = view.bounds.height
        guard height > 0 else { return }
        let pointsPerDelta: CGFloat = event.hasPreciseScrollingDeltas ? 1.0 : 10.0
        let dx = event.scrollingDeltaX * pointsPerDelta
        let dy = event.scrollingDeltaY * pointsPerDelta
        if event.modifierFlags.contains(.command) {
            kisEngineZoom(Float(exp(dy * 0.005)))
        } else {
            kisEnginePan(Float(dx / height), Float(dy / height))
        }
    }

    // Pinching on a trackpad zooms.
    override func magnify(with event: NSEvent) {
        kisEngineZoom(Float(1.0 + event.magnification))
    }

    // Turning two fingers on a trackpad turns the view; the event's rotation is in degrees, anticlockwise.
    override func rotate(with event: NSEvent) {
        kisEngineRotate(Float(Double(event.rotation) * Double.pi / 180.0))
    }

    // MARK: - Pointer

    // The event's position in the view, from (0, 0) at the top left to (1, 1) at the bottom right.
    func sendPointer(_ event: NSEvent) {
        let point = view.convert(event.locationInWindow, from: nil)
        let size = view.bounds.size
        guard size.width > 0 && size.height > 0 else { return }
        let y = view.isFlipped ? point.y : size.height - point.y
        kisEnginePointerMove(Float(point.x / size.width), Float(y / size.height))
    }

    override func mouseMoved(with event: NSEvent) { sendPointer(event) }
    override func mouseDragged(with event: NSEvent) { sendPointer(event) }
    override func rightMouseDragged(with event: NSEvent) { sendPointer(event) }
    override func mouseEntered(with event: NSEvent) { sendPointer(event) }
    override func mouseExited(with event: NSEvent) { kisEnginePointerExit() }

    override func mouseDown(with event: NSEvent) {
        sendPointer(event)
        kisEnginePointerButton(0, 1)
    }

    override func mouseUp(with event: NSEvent) {
        sendPointer(event)
        kisEnginePointerButton(0, 0)
    }

    override func rightMouseDown(with event: NSEvent) {
        sendPointer(event)
        kisEnginePointerButton(1, 1)
    }

    override func rightMouseUp(with event: NSEvent) {
        sendPointer(event)
        kisEnginePointerButton(1, 0)
    }
}

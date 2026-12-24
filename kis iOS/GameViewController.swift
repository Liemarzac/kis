//
//  GameViewController.swift
//  kis iOS
//
//  Created by Sylvain Gibouret on 21/10/2023.
//

import UIKit
import MetalKit
import KisEngine
import KisRail

// Our iOS specific view controller
class GameViewController: UIViewController {

    var renderer: KisRenderer!
    var mtkView: MTKView!

    override func viewDidLoad() {
        super.viewDidLoad()

        guard let mtkView = self.view as? MTKView else {
            print("View of Gameview controller is not an MTKView")
            return
        }

        // Select the device to render with.  We choose the default device
        guard let defaultDevice = MTLCreateSystemDefaultDevice() else {
            print("Metal is not supported")
            return
        }

        renderer = KisRenderer()

        mtkView.device = defaultDevice
        mtkView.backgroundColor = UIColor.black
        mtkView.delegate = renderer

        let engineParams = UnsafeMutablePointer<kisEngineInitParams>.allocate(capacity: 1)
        engineParams.pointee.m_metalLayer = UnsafeRawPointer(Unmanaged.passUnretained(mtkView.layer).toOpaque())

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
        kisEngineSetContentScale(Float(mtkView.contentScaleFactor))

        // A long press is the secondary button; a two-finger tap types 'r' (rotate).
        let longPress = UILongPressGestureRecognizer(target: self, action: #selector(handleLongPress(_:)))
        mtkView.addGestureRecognizer(longPress)
        let twoFingerTap = UITapGestureRecognizer(target: self, action: #selector(handleTwoFingerTap(_:)))
        twoFingerTap.numberOfTouchesRequired = 2
        mtkView.addGestureRecognizer(twoFingerTap)
    }

    // MARK: - Touch

    // The point's position in the view, from (0, 0) at the top left to (1, 1) at the bottom right.
    func sendPointer(_ point: CGPoint) {
        let size = view.bounds.size
        guard size.width > 0 && size.height > 0 else { return }
        kisEnginePointerMove(Float(point.x / size.width), Float(point.y / size.height))
    }

    // A one-finger tap: the primary button goes down where it lands and up when it lifts. The pointer
    // leaves the view with the finger, so nothing stays highlighted.
    override func touchesBegan(_ touches: Set<UITouch>, with event: UIEvent?) {
        guard touches.count == 1, let touch = touches.first else { return }
        sendPointer(touch.location(in: view))
    }

    override func touchesMoved(_ touches: Set<UITouch>, with event: UIEvent?) {
        guard let touch = touches.first else { return }
        sendPointer(touch.location(in: view))
    }

    override func touchesEnded(_ touches: Set<UITouch>, with event: UIEvent?) {
        guard touches.count == 1, let touch = touches.first, (event?.allTouches?.count ?? 1) == 1 else { return }
        sendPointer(touch.location(in: view))
        kisEnginePointerButton(0, 1)
        kisEnginePointerButton(0, 0)
    }

    override func touchesCancelled(_ touches: Set<UITouch>, with event: UIEvent?) {
        kisEnginePointerExit()
    }

    @objc func handleLongPress(_ gesture: UILongPressGestureRecognizer) {
        if gesture.state == .began {
            sendPointer(gesture.location(in: view))
            kisEnginePointerButton(1, 1)
            kisEnginePointerButton(1, 0)
        }
    }

    @objc func handleTwoFingerTap(_ gesture: UITapGestureRecognizer) {
        kisEngineKey(UInt32(("r" as UnicodeScalar).value))
    }
}

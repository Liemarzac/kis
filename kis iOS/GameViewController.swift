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
class GameViewController: UIViewController, UIGestureRecognizerDelegate {

    var renderer: KisRenderer!
    var mtkView: MTKView!
    var touchStart: CGPoint?        // Where a one-finger touch landed; nil once it moved away or more fingers came.
    var dragPoint: CGPoint?         // Where a one-finger drag last was; nil when there is none.

    let longPress = UILongPressGestureRecognizer()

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
        longPress.addTarget(self, action: #selector(handleLongPress(_:)))
        mtkView.addGestureRecognizer(longPress)
        let twoFingerTap = UITapGestureRecognizer(target: self, action: #selector(handleTwoFingerTap(_:)))
        twoFingerTap.numberOfTouchesRequired = 2
        mtkView.addGestureRecognizer(twoFingerTap)

        // Two fingers move the camera: dragging pans, pinching zooms, twisting turns it, all at once.
        let pan = UIPanGestureRecognizer(target: self, action: #selector(handlePan(_:)))
        pan.minimumNumberOfTouches = 2
        let pinch = UIPinchGestureRecognizer(target: self, action: #selector(handlePinch(_:)))
        let rotation = UIRotationGestureRecognizer(target: self, action: #selector(handleRotation(_:)))
        for gesture in [pan, pinch, rotation] as [UIGestureRecognizer] {
            gesture.delegate = self
            mtkView.addGestureRecognizer(gesture)
        }
    }

    // The status bar's and the camera's height, which changes as the phone turns.
    override func viewSafeAreaInsetsDidChange() {
        super.viewSafeAreaInsetsDidChange()
        kisEngineSetTopInset(Float(view.safeAreaInsets.top))
    }

    func gestureRecognizer(_ gestureRecognizer: UIGestureRecognizer, shouldRecognizeSimultaneouslyWith otherGestureRecognizer: UIGestureRecognizer) -> Bool {
        return true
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
        guard touches.count == 1, let touch = touches.first, (event?.allTouches?.count ?? 1) == 1 else {
            touchStart = nil
            cancelDrag()
            return
        }
        touchStart = touch.location(in: view)
        sendPointer(touch.location(in: view))
    }

    func endDrag() {
        if dragPoint != nil {
            dragPoint = nil
            kisEngineDragEnd()
        }
    }

    // Another finger or a gesture took over: what the drag was doing is dropped.
    func cancelDrag() {
        if dragPoint != nil {
            dragPoint = nil
            kisEngineDragCancel()
        }
    }

    // A touch that moves more than a few points is not a tap but a drag, until it lifts or another
    // finger joins it. The game chooses what a drag does (it pans with the Select tool, and draws track
    // with the Track tool).
    override func touchesMoved(_ touches: Set<UITouch>, with event: UIEvent?) {
        guard let touch = touches.first else { return }
        let point = touch.location(in: view)
        let size = view.bounds.size
        sendPointer(point)
        guard size.width > 0 && size.height > 0 else { return }
        if (event?.allTouches?.count ?? 1) > 1 {
            touchStart = nil
            cancelDrag()
        } else if let start = touchStart, hypot(point.x - start.x, point.y - start.y) > 10 {
            touchStart = nil
            dragPoint = point
            kisEngineDragBegin(Float(start.x / size.width), Float(start.y / size.height))
        } else if let last = dragPoint {
            dragPoint = point
            kisEngineDragMove(Float((point.x - last.x) / size.height), Float((point.y - last.y) / size.height))
        }
    }

    override func touchesEnded(_ touches: Set<UITouch>, with event: UIEvent?) {
        endDrag()
        guard touches.count == 1, let touch = touches.first, (event?.allTouches?.count ?? 1) == 1, touchStart != nil else { return }
        touchStart = nil
        sendPointer(touch.location(in: view))
        kisEnginePointerButton(0, 1)
        kisEnginePointerButton(0, 0)
    }

    // A gesture took the touch over. After a long press the pointer stays where it was, as after a tap,
    // or the press would be lost: the game only sees it at the next frame.
    override func touchesCancelled(_ touches: Set<UITouch>, with event: UIEvent?) {
        touchStart = nil
        cancelDrag()
        if longPress.state != .began && longPress.state != .changed {
            kisEnginePointerExit()
        }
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

    // MARK: - Camera gestures

    @objc func handlePan(_ gesture: UIPanGestureRecognizer) {
        let height = view.bounds.height
        guard height > 0 else { return }
        let translation = gesture.translation(in: view)
        gesture.setTranslation(.zero, in: view)
        kisEnginePan(Float(translation.x / height), Float(translation.y / height))
    }

    @objc func handlePinch(_ gesture: UIPinchGestureRecognizer) {
        kisEngineZoom(Float(gesture.scale))
        gesture.scale = 1
    }

    // UIKit's rotation is clockwise on screen; the engine's is anticlockwise.
    @objc func handleRotation(_ gesture: UIRotationGestureRecognizer) {
        kisEngineRotate(Float(-gesture.rotation))
        gesture.rotation = 0
    }
}

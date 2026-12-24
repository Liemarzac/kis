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
    }
}

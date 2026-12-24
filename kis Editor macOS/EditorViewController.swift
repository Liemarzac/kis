//
//  GameViewController.swift
//  kis macOS
//
//  Created by Sylvain Gibouret on 21/10/2023.
//

import Cocoa
import MetalKit
import KisEditor

// Our macOS specific view controller
class EditorViewController: NSViewController {

    var renderer: KisEditorRenderer!

    override func viewDidLoad() {
        super.viewDidLoad()

        if let window = self.view.window {
            window.isReleasedWhenClosed = true
            window.orderFrontRegardless()
        }

        guard let mtkView = self.view as? MTKView else {
            print("View attached to GameViewController is not an MTKView")
            return
        }

        // Select the device to render with.  We choose the default device
        guard let defaultDevice = MTLCreateSystemDefaultDevice() else {
            print("Metal is not supported on this device")
            return
        }

        renderer = KisEditorRenderer()

        mtkView.device = defaultDevice
        mtkView.delegate = renderer

        let editorParams = UnsafeMutablePointer<kisEditorInitParams>.allocate(capacity: 1)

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

        editorParams.pointee.m_metalLayer = UnsafeRawPointer(Unmanaged.passUnretained(layer).toOpaque())

        var dataPath : String
        if let resourcePath = Bundle.main.resourcePath {
            dataPath = resourcePath
        }
        else {
            dataPath = Bundle.main.bundlePath
        }

        copyStringToCCharArray(swiftString: dataPath, charArray: &editorParams.pointee.m_dataPath)

        kisEditorInit(editorParams)
        editorParams.deallocate()
        kisEditorSetContentScale(Float(mtkView.window?.backingScaleFactor ?? NSScreen.main?.backingScaleFactor ?? 1.0))
    }

    override func viewWillDisappear() {
        print("View will disappear");
    }
}

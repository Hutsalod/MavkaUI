import MetalKit
import UIKit

/// GPU-рендер display list рушія MavkaUI.
/// Прямокутники — signed-distance квад із заокругленням і згладжуванням; текст — текстури (alpha) з кешем.
final class MuiMetalRenderer: NSObject, MTKViewDelegate {
    private struct Vertex {            // має збігатися зі struct V у шейдері (48 байт)
        var pos: SIMD2<Float>
        var uv: SIMD2<Float>
        var color: SIMD4<Float>
        var halfSize: SIMD2<Float>
        var radius: Float
        var pad: Float = 0
    }

    private static let shaderSource = """
    #include <metal_stdlib>
    using namespace metal;
    struct V { float2 pos; float2 uv; float4 color; float2 half_size; float radius; float pad; };
    struct Out { float4 position [[position]]; float2 uv; float4 color; float2 half_size; float radius; };

    vertex Out vs_main(uint vid [[vertex_id]], constant V *verts [[buffer(0)]], constant float2 &viewport [[buffer(1)]]) {
      V a = verts[vid]; Out o;
      o.position = float4(a.pos.x / viewport.x * 2.0 - 1.0, 1.0 - a.pos.y / viewport.y * 2.0, 0.0, 1.0);
      o.uv = a.uv; o.color = a.color; o.half_size = a.half_size; o.radius = a.radius;
      return o;
    }

    fragment float4 fs_rect(Out in [[stage_in]], constant float &scale [[buffer(0)]]) {
      float2 q = abs(in.uv) - in.half_size + in.radius;
      float d = length(max(q, float2(0.0))) + min(max(q.x, q.y), 0.0) - in.radius;
      float a = clamp(0.5 - d * scale, 0.0, 1.0);
      return float4(in.color.rgb, in.color.a * a);
    }

    fragment float4 fs_text(Out in [[stage_in]], texture2d<float> tex [[texture(0)]]) {
      constexpr sampler s(filter::linear, address::clamp_to_edge);
      float a = tex.sample(s, in.uv).r;
      return float4(in.color.rgb, in.color.a * a);
    }
    """

    private let device: MTLDevice
    private let queue: MTLCommandQueue
    private let rectPipeline: MTLRenderPipelineState
    private let textPipeline: MTLRenderPipelineState
    private var textCache: [String: MTLTexture] = [:]
    /// Джерело команд малювання (display list рушія).
    var commands: () -> (UnsafePointer<MuiCmd>?, Int) = { (nil, 0) }

    init?(view: MTKView) {
        guard let device = view.device ?? MTLCreateSystemDefaultDevice(),
              let queue = device.makeCommandQueue(),
              let lib = try? device.makeLibrary(source: Self.shaderSource, options: nil) else { return nil }
        self.device = device; self.queue = queue
        func pipeline(_ frag: String) -> MTLRenderPipelineState? {
            let d = MTLRenderPipelineDescriptor()
            d.vertexFunction = lib.makeFunction(name: "vs_main")
            d.fragmentFunction = lib.makeFunction(name: frag)
            let c = d.colorAttachments[0]!
            c.pixelFormat = view.colorPixelFormat
            c.isBlendingEnabled = true
            c.sourceRGBBlendFactor = .sourceAlpha; c.destinationRGBBlendFactor = .oneMinusSourceAlpha
            c.sourceAlphaBlendFactor = .one; c.destinationAlphaBlendFactor = .oneMinusSourceAlpha
            return try? device.makeRenderPipelineState(descriptor: d)
        }
        guard let r = pipeline("fs_rect"), let t = pipeline("fs_text") else { return nil }
        rectPipeline = r; textPipeline = t
        super.init()
        view.device = device
        view.colorPixelFormat = .bgra8Unorm
        view.framebufferOnly = true
        view.isPaused = true                 // малюємо лише коли рушій позначив зміну
        view.enableSetNeedsDisplay = true
        view.clearColor = MTLClearColor(red: 1, green: 1, blue: 1, alpha: 1)
        view.delegate = self
    }

    func mtkView(_ view: MTKView, drawableSizeWillChange size: CGSize) { view.setNeedsDisplay() }

    private func rgba(_ c: UInt32) -> SIMD4<Float> {
        SIMD4(Float((c >> 16) & 0xFF) / 255, Float((c >> 8) & 0xFF) / 255, Float(c & 0xFF) / 255, Float((c >> 24) & 0xFF) / 255)
    }

    private func quad(x: Float, y: Float, w: Float, h: Float, color: SIMD4<Float>, radius: Float, localUV: Bool, margin: Float) -> [Vertex] {
        let hw = w / 2, hh = h / 2, cx = x + hw, cy = y + hh
        func v(_ sx: Float, _ sy: Float) -> Vertex {
            let ox = sx * (hw + margin), oy = sy * (hh + margin)
            let uv: SIMD2<Float> = localUV ? SIMD2(ox, oy)
                                           : SIMD2((sx + 1) / 2, (sy + 1) / 2)
            return Vertex(pos: SIMD2(cx + ox, cy + oy), uv: uv, color: color, halfSize: SIMD2(hw, hh), radius: radius)
        }
        let a = v(-1, -1), b = v(1, -1), c = v(1, 1), d = v(-1, 1)
        return [a, b, c, a, c, d]
    }

    private func textTexture(_ text: String, size: CGFloat, bold: Bool, w: CGFloat, h: CGFloat, scale: CGFloat) -> MTLTexture? {
        let key = "\(text)|\(size)|\(bold)|\(scale)"
        if let t = textCache[key] { return t }
        let pad: CGFloat = 1
        let pw = max(1, Int(ceil((w + 2 * pad) * scale))), ph = max(1, Int(ceil((h + 2 * pad) * scale)))
        guard let ctx = CGContext(data: nil, width: pw, height: ph, bitsPerComponent: 8, bytesPerRow: pw,
                                  space: CGColorSpaceCreateDeviceGray(), bitmapInfo: CGImageAlphaInfo.none.rawValue) else { return nil }
        ctx.setFillColor(gray: 0, alpha: 1); ctx.fill(CGRect(x: 0, y: 0, width: pw, height: ph))
        ctx.translateBy(x: 0, y: CGFloat(ph)); ctx.scaleBy(x: scale, y: -scale)
        UIGraphicsPushContext(ctx)
        let font = UIFont.systemFont(ofSize: size, weight: bold ? .bold : .regular)
        (text as NSString).draw(at: CGPoint(x: pad, y: pad), withAttributes: [.font: font, .foregroundColor: UIColor.white])
        UIGraphicsPopContext()
        guard let data = ctx.data else { return nil }
        let desc = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .r8Unorm, width: pw, height: ph, mipmapped: false)
        guard let tex = device.makeTexture(descriptor: desc) else { return nil }
        tex.replace(region: MTLRegionMake2D(0, 0, pw, ph), mipmapLevel: 0, withBytes: data, bytesPerRow: pw)
        textCache[key] = tex
        return tex
    }

    func draw(in view: MTKView) {
        guard let drawable = view.currentDrawable, let pass = view.currentRenderPassDescriptor,
              let cb = queue.makeCommandBuffer(), let enc = cb.makeRenderCommandEncoder(descriptor: pass) else { return }
        var viewport = SIMD2<Float>(Float(view.bounds.width), Float(view.bounds.height))
        var scale = Float(view.contentScaleFactor)
        enc.setVertexBytes(&viewport, length: MemoryLayout<SIMD2<Float>>.size, index: 1)
        let (list, count) = commands()
        let pw = Int(drawable.texture.width), ph = Int(drawable.texture.height)
        func fullScissor() -> MTLScissorRect { MTLScissorRect(x: 0, y: 0, width: pw, height: ph) }
        var clips: [MTLScissorRect] = []
        enc.setScissorRect(fullScissor())
        if let list = list {
            for i in 0..<count {
                let c = list[i]
                if c.type == MUI_CLIP {
                    let k = Int(scale)
                    let x0 = max(0, min(pw - 1, Int(c.x) * k)), y0 = max(0, min(ph - 1, Int(c.y) * k))
                    let x1 = max(x0 + 1, min(pw, Int((c.x + c.w).rounded(.up)) * k))
                    let y1 = max(y0 + 1, min(ph, Int((c.y + c.h).rounded(.up)) * k))
                    let r = MTLScissorRect(x: x0, y: y0, width: x1 - x0, height: y1 - y0)
                    clips.append(r); enc.setScissorRect(r)
                } else if c.type == MUI_CLIP_END {
                    _ = clips.popLast(); enc.setScissorRect(clips.last ?? fullScissor())
                } else if c.type == MUI_RECT {
                    var verts = quad(x: c.x, y: c.y, w: c.w, h: c.h, color: rgba(c.color), radius: c.radius, localUV: true, margin: 1)
                    enc.setRenderPipelineState(rectPipeline)
                    enc.setVertexBytes(&verts, length: MemoryLayout<Vertex>.stride * verts.count, index: 0)
                    enc.setFragmentBytes(&scale, length: MemoryLayout<Float>.size, index: 0)
                    enc.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: verts.count)
                } else if let t = c.text {
                    let s = String(cString: t)
                    guard let tex = textTexture(s, size: CGFloat(c.size), bold: c.bold != 0,
                                                w: CGFloat(c.w), h: CGFloat(c.h), scale: CGFloat(scale)) else { continue }
                    var verts = quad(x: c.x - 1, y: c.y - 1, w: c.w + 2, h: c.h + 2, color: rgba(c.color), radius: 0, localUV: false, margin: 0)
                    enc.setRenderPipelineState(textPipeline)
                    enc.setVertexBytes(&verts, length: MemoryLayout<Vertex>.stride * verts.count, index: 0)
                    enc.setFragmentTexture(tex, index: 0)
                    enc.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: verts.count)
                }
            }
        }
        enc.endEncoding()
        cb.present(drawable)
        cb.commit()
    }
}

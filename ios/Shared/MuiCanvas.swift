import SwiftUI
import UIKit
import MetalKit

/// Полотно, яке малює display list рушія MavkaUI (C) і віддає дотики в hit-test.
final class MuiCanvas: UIView {
    private var engine: OpaquePointer!
    private var lastTree = ""
    var onEvent: ((String) -> Void)?
    private var metalView: MTKView?
    private var renderer: MuiMetalRenderer?

    override init(frame: CGRect) {
        super.init(frame: frame)
        backgroundColor = .white
        let measure: MuiMeasureFn = { text, size, bold, w, h, _ in
            let s = String(cString: text!)
            let font = UIFont.systemFont(ofSize: CGFloat(size), weight: bold != 0 ? .bold : .regular)
            let sz = (s as NSString).size(withAttributes: [.font: font])
            w!.pointee = Float(ceil(sz.width)); h!.pointee = Float(ceil(sz.height))
        }
        engine = mui_create(measure, nil)
        // GPU-рендер (Metal); якщо недоступний — лишається CoreGraphics
        let mv = MTKView(frame: bounds, device: MTLCreateSystemDefaultDevice())
        if let r = MuiMetalRenderer(view: mv) {
            r.commands = { [unowned self] in
                var c = 0
                let l = mui_display_list(self.engine, &c)
                return (l, c)
            }
            mv.autoresizingMask = [.flexibleWidth, .flexibleHeight]
            mv.isUserInteractionEnabled = false
            addSubview(mv)
            metalView = mv; renderer = r
        }
        addGestureRecognizer(UITapGestureRecognizer(target: self, action: #selector(tapped(_:))))
        let pan = UIPanGestureRecognizer(target: self, action: #selector(panned(_:)))
        addGestureRecognizer(pan)
    }

    required init?(coder: NSCoder) { fatalError() }
    deinit { flingLink?.invalidate(); animLink?.invalidate(); mui_destroy(engine) }

    // Анімації рушія (перемикач, прогрес, перехід екрана): цикл кадрів працює лише поки є що анімувати.
    private var animLink: CADisplayLink?

    private func kickAnimation() {
        guard animLink == nil, mui_tick(engine, 0) != 0 else { return }
        let link = CADisplayLink(target: self, selector: #selector(animStep(_:)))
        link.add(to: .main, forMode: .common)
        animLink = link
    }

    @objc private func animStep(_ l: CADisplayLink) {
        let dt = Float((l.targetTimestamp - l.timestamp) * 1000)
        let active = mui_tick(engine, dt) != 0
        mui_layout(engine, Float(bounds.width), Float(bounds.height))
        invalidateDirty()
        if !active { animLink?.invalidate(); animLink = nil }
    }

    func setTree(_ text: String) {
        guard text != lastTree else { return }
        lastTree = text
        _ = text.withCString { mui_set_tree(engine, $0) }
        mui_layout(engine, Float(bounds.width), Float(bounds.height))
        invalidateDirty()
        kickAnimation()
    }

    // Інерція (fling): після відпускання пальця швидкість згасає експоненційно, як у UIScrollView.
    private var flingLink: CADisplayLink?
    private var flingVel: CGFloat = 0          // px/с, у напрямку зсуву вмісту
    private var flingPoint: CGPoint = .zero

    private func stopFling() { flingLink?.invalidate(); flingLink = nil }

    private func scrollBy(_ dy: CGFloat, at p: CGPoint) -> Bool {
        guard mui_scroll(engine, Float(p.x), Float(p.y), Float(dy)) != 0 else { return false }
        mui_layout(engine, Float(bounds.width), Float(bounds.height))
        invalidateDirty()
        return true
    }

    /// Жест прокрутки: зсув лише змінює scroll_y — без перебудови дерева й без перерахунку layout.
    @objc private func panned(_ g: UIPanGestureRecognizer) {
        let p = g.location(in: self)
        switch g.state {
        case .began:
            stopFling()
        case .changed:
            let t = g.translation(in: self)
            g.setTranslation(.zero, in: self)
            _ = scrollBy(-t.y, at: p)
        case .ended:
            flingVel = -g.velocity(in: self).y
            flingPoint = p
            guard abs(flingVel) > 40 else { return }
            let link = CADisplayLink(target: self, selector: #selector(flingStep(_:)))
            link.add(to: .main, forMode: .common)
            flingLink = link
        default: break
        }
    }

    @objc private func flingStep(_ l: CADisplayLink) {
        let dt = CGFloat(l.targetTimestamp - l.timestamp)
        flingVel *= pow(0.002, dt)             // ≈ згасання за ~1 с
        if abs(flingVel) < 20 || !scrollBy(flingVel * dt, at: flingPoint) { stopFling() }
    }

#if MAVKA_NATIVE
    private var nativeStarted = false
    /// Скомпільований застосунок: дерево будується напряму, без VM і тексту.
    private func rebuildNative() {
        _ = mui_set_root(engine, app_build())
        mui_layout(engine, Float(bounds.width), Float(bounds.height))
        invalidateDirty()
        kickAnimation()
    }
#endif

    override func layoutSubviews() {
        super.layoutSubviews()
#if MAVKA_NATIVE
        if !nativeStarted { nativeStarted = true; app_init(); rebuildNative(); return }
#endif
        mui_layout(engine, Float(bounds.width), Float(bounds.height))
        invalidateDirty()
    }

    /// Перемальовуємо лише ту ділянку, яку рушій позначив зміненою.
    private func invalidateDirty() {
        var x: Float = 0, y: Float = 0, w: Float = 0, h: Float = 0
        if mui_take_dirty_rect(engine, &x, &y, &w, &h) != 0 {
            if let mv = metalView { mv.setNeedsDisplay() }   // на GPU перемальовуємо кадр цілком
            else { setNeedsDisplay(CGRect(x: CGFloat(x), y: CGFloat(y), width: CGFloat(w), height: CGFloat(h)).insetBy(dx: -2, dy: -2)) }
        }
    }

    // Текстове поле: прихований UITextField бере на себе клавіатуру, зміни тексту йдуть у застосунок.
    private lazy var hiddenField: UITextField = {
        let f = UITextField(frame: .zero)
        f.autocorrectionType = .no
        f.addTarget(self, action: #selector(fieldChanged(_:)), for: .editingChanged)
        addSubview(f)
        return f
    }()
    private var fieldEvent: String?

    @objc private func fieldChanged(_ f: UITextField) {
#if MAVKA_NATIVE
        guard let ev = fieldEvent else { return }
        app_event_text(ev, f.text ?? "")
        rebuildNative()
#else
        // VM: подія, потім текст у третьому рядку з «=»; нові рядки прибираємо, щоб не зламати протокол
        guard let ev = fieldEvent else { return }
        let clean = (f.text ?? "").replacingOccurrences(of: "\n", with: " ").replacingOccurrences(of: "\r", with: " ")
        onEvent?("~~\n\(ev)\n=\(clean)")
#endif
    }

    @objc private func tapped(_ g: UITapGestureRecognizer) {
        let p = g.location(in: self)
        var value: UnsafePointer<CChar>? = nil
        if let ev = mui_hit_field(engine, Float(p.x), Float(p.y), &value) {
            fieldEvent = String(cString: ev)
            hiddenField.text = value.map { String(cString: $0) } ?? ""
            hiddenField.becomeFirstResponder()
            return
        }
        hiddenField.resignFirstResponder(); fieldEvent = nil
        if let ev = mui_hit_test(engine, Float(p.x), Float(p.y)) {
#if MAVKA_NATIVE
            app_event(ev)
            rebuildNative()
#else
            onEvent?(String(cString: ev))
#endif
        }
    }

    private func color(_ c: UInt32) -> UIColor {
        UIColor(red: CGFloat((c >> 16) & 0xFF) / 255, green: CGFloat((c >> 8) & 0xFF) / 255,
                blue: CGFloat(c & 0xFF) / 255, alpha: CGFloat((c >> 24) & 0xFF) / 255)
    }

    override func draw(_ rect: CGRect) {
        var count = 0
        guard let list = mui_display_list(engine, &count) else { return }
        for i in 0..<count {
            let c = list[i]
            let frame = CGRect(x: CGFloat(c.x), y: CGFloat(c.y), width: CGFloat(c.w), height: CGFloat(c.h))
            if c.type == MUI_CLIP {
                UIGraphicsGetCurrentContext()?.saveGState(); UIGraphicsGetCurrentContext()?.clip(to: frame); continue
            }
            if c.type == MUI_CLIP_END { UIGraphicsGetCurrentContext()?.restoreGState(); continue }
            if c.type == MUI_RECT {
                color(c.color).setFill()
                UIBezierPath(roundedRect: frame, cornerRadius: CGFloat(c.radius)).fill()
            } else if let t = c.text {
                let font = UIFont.systemFont(ofSize: CGFloat(c.size), weight: c.bold != 0 ? .bold : .regular)
                (String(cString: t) as NSString).draw(at: frame.origin, withAttributes: [.font: font, .foregroundColor: color(c.color)])
            }
        }
    }
}

struct EngineView: UIViewRepresentable {
    let tree: String
    let onEvent: (String) -> Void

    func makeUIView(context: Context) -> MuiCanvas { MuiCanvas() }
    func updateUIView(_ v: MuiCanvas, context: Context) {
        v.onEvent = onEvent
        v.setTree(tree)
    }
}

#if MAVKA_NATIVE
struct NativeEngineView: UIViewRepresentable {
    func makeUIView(context: Context) -> MuiCanvas { MuiCanvas() }
    func updateUIView(_ v: MuiCanvas, context: Context) {}
}
#endif

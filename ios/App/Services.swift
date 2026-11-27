import Foundation
import UIKit
import CoreLocation

/// Сервіси для застосунку Мавки: інтернет (REST) і API пристрою.
/// Машина друкує «@@тег|вид|поля…», рантайм викликає handle, а результат повертає через reply.
final class Services: NSObject, CLLocationManagerDelegate {
    typealias Reply = (_ status: String, _ body: String) -> Void

    private let session: URLSession = {
        let c = URLSessionConfiguration.default
        c.timeoutIntervalForRequest = 30
        return URLSession(configuration: c)
    }()
    private lazy var location = CLLocationManager()
    private var locationReplies: [Reply] = []

    /// поля після виду, розділені '|' з екрануванням «\\» і «\p»
    static func fields(_ raw: String) -> [String] {
        raw.split(separator: "|", omittingEmptySubsequences: false).map { part in
            var out = "", escaped = false
            for ch in part {
                if escaped { out.append(ch == "p" ? "|" : ch); escaped = false }
                else if ch == "\\" { escaped = true }
                else { out.append(ch) }
            }
            return out
        }
    }

    func handle(kind: String, fields f: [String], reply: @escaping Reply) {
        switch kind {
        case "http": http(f, reply)
        case "буфер_запис":
            DispatchQueue.main.async { UIPasteboard.general.string = f.first ?? "" }
        case "буфер_читання":
            DispatchQueue.main.async { reply("ок", UIPasteboard.general.string ?? "") }
        case "вібрація":
            let ms = Int(f.first ?? "") ?? 50
            DispatchQueue.main.async {
                let g = UIImpactFeedbackGenerator(style: ms >= 100 ? .heavy : (ms >= 40 ? .medium : .light))
                g.impactOccurred()
            }
        case "сховище_запис":
            UserDefaults.standard.set(f.count > 1 ? f[1] : "", forKey: "mavka." + (f.first ?? ""))
        case "сховище_читання":
            if let v = UserDefaults.standard.string(forKey: "mavka." + (f.first ?? "")) { reply("ок", v) }
            else { reply("нема", "") }
        case "геопозиція": DispatchQueue.main.async { self.locate(reply) }
        default: reply("помилка", "невідомий вид: " + kind)
        }
    }

    // MARK: HTTP
    private func http(_ f: [String], _ reply: @escaping Reply) {
        let method = f.count > 0 ? f[0] : "GET"
        guard f.count > 1, let url = URL(string: f[1]) else { reply("0", "некоректна адреса"); return }
        var req = URLRequest(url: url)
        req.httpMethod = method
        if f.count > 2 {
            for h in f[2].split(separator: ";") {
                guard let c = h.firstIndex(of: ":") else { continue }
                req.setValue(h[h.index(after: c)...].trimmingCharacters(in: .whitespaces),
                             forHTTPHeaderField: h[..<c].trimmingCharacters(in: .whitespaces))
            }
        }
        if f.count > 3, !f[3].isEmpty { req.httpBody = f[3].data(using: .utf8) }
        session.dataTask(with: req) { data, resp, err in
            if let err = err { reply("0", err.localizedDescription); return }
            let code = (resp as? HTTPURLResponse)?.statusCode ?? 0
            reply("\(code)", String(decoding: data ?? Data(), as: UTF8.self))
        }.resume()
    }

    // MARK: Геопозиція
    private func locate(_ reply: @escaping Reply) {
        locationReplies.append(reply)
        location.delegate = self
        location.desiredAccuracy = kCLLocationAccuracyHundredMeters
        if location.authorizationStatus == .notDetermined { location.requestWhenInUseAuthorization() }
        location.requestLocation()
    }
    private func flush(_ status: String, _ body: String) {
        let r = locationReplies; locationReplies.removeAll()
        r.forEach { $0(status, body) }
    }
    func locationManager(_ m: CLLocationManager, didUpdateLocations l: [CLLocation]) {
        guard let c = l.last?.coordinate else { return }
        flush("ок", String(format: "%.5f,%.5f", c.latitude, c.longitude))
    }
    func locationManager(_ m: CLLocationManager, didFailWithError e: Error) { flush("помилка", e.localizedDescription) }
}

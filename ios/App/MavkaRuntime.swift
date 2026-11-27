import Foundation
import SwiftUI

/// Постійна VM Мавки у фоновому потоці. Події йдуть у її stdin рядками,
/// кадри (дерево віджетів + "кінець_кадру") читаються з її stdout.
final class MavkaRuntime: ObservableObject {
    @Published var treeText: String = ""
    @Published var error: String?

    private var eventFd: Int32 = -1   // запис у stdin Мавки
    private let writeLock = NSLock()
    private let services = Services()
    private static let marker = "кінець_кадру"
    private static let exitMarker = "\u{1}кінець_мавки"
    private static let ansi = try! NSRegularExpression(pattern: "\u{1B}\\[[0-9;?]*[A-Za-z]")

    init(resource: String, ext: String) {
        func load(_ name: String, _ e: String) -> String? {
            Bundle.main.url(forResource: name, withExtension: e).flatMap { try? String(contentsOf: $0, encoding: .utf8) }
        }
        guard let app = load(resource, ext) else { error = "Немає ресурсу \(resource).\(ext)"; return }
        let script = (load("widgets", "mvk").map { $0 + "\n" } ?? "") + app
        let path = NSTemporaryDirectory() + "app.mvk"
        do { try script.write(toFile: path, atomically: true, encoding: .utf8) }
        catch { self.error = "Не вдалось записати скрипт: \(error)"; return }
        start(path: path)
    }

    private func start(path: String) {
        var inFds: [Int32] = [0, 0], outFds: [Int32] = [0, 0]
        pipe(&inFds); pipe(&outFds)
        dup2(inFds[0], 0); close(inFds[0])                 // stdin Мавки
        dup2(outFds[1], 1); dup2(outFds[1], 2); close(outFds[1])  // stdout+stderr Мавки
        setvbuf(stdout, nil, _IONBF, 0)
        eventFd = inFds[1]

        // читач кадрів
        let readFd = outFds[0]
        Thread.detachNewThread { [weak self] in
            var buf = [UInt8](repeating: 0, count: 8192)
            var pending = Data()
            var frame: [String] = []
            var raw: [String] = []
            while true {
                let n = read(readFd, &buf, buf.count)
                if n <= 0 { break }
                pending.append(buf, count: n)
                while let nl = pending.firstIndex(of: 0x0A) {
                    let lineData = pending[pending.startIndex..<nl]
                    pending.removeSubrange(pending.startIndex...nl)
                    var line = String(decoding: lineData, as: UTF8.self)
                    line = Self.ansi.stringByReplacingMatches(in: line, range: NSRange(line.startIndex..., in: line), withTemplate: "")
                        .replacingOccurrences(of: "\r", with: "")
                    if line.hasPrefix(Self.exitMarker) {
                        let msg = "Мавка завершилась.\n" + raw.joined(separator: "\n")
                        DispatchQueue.main.async { self?.error = msg }
                        return
                    }
                    if line.hasPrefix("@@") {
                        self?.service(String(line.dropFirst(2)))
                        continue
                    }
                    if line.trimmingCharacters(in: .whitespaces) == Self.marker {
                        let text = frame.joined(separator: "\n"); frame.removeAll(); raw.removeAll()
                        DispatchQueue.main.async { self?.error = nil; self?.treeText = text }
                    } else { frame.append(line); raw.append(line) }
                }
            }
        }

        // сама VM — блокується, доки живий stdin
        Thread.detachNewThread {
            let code = mavka_run_file(path)
            let msg = "\n\(Self.exitMarker) \(code)\n"
            _ = msg.withCString { write(1, $0, strlen($0)) }
        }
    }

    private func writeLine(_ text: String) {
        guard eventFd >= 0 else { return }
        writeLock.lock(); defer { writeLock.unlock() }
        var data = Array(text.utf8), off = 0
        while off < data.count {
            let w = data.withUnsafeMutableBytes { write(eventFd, $0.baseAddress! + off, $0.count - off) }
            if w <= 0 { break }
            off += w
        }
    }

    func dispatch(_ event: String) {
        writeLine(event.replacingOccurrences(of: "\n", with: " ") + "\n")
    }

    /// «тег|вид|поля…» від застосунку
    private func service(_ line: String) {
        let parts = line.split(separator: "|", maxSplits: 2, omittingEmptySubsequences: false).map(String.init)
        guard parts.count >= 2 else { return }
        let tag = parts[0], kind = parts[1]
        let fields = Services.fields(parts.count > 2 ? parts[2] : "")
        services.handle(kind: kind, fields: fields) { [weak self] status, body in
            guard !tag.isEmpty else { return }
            let flat = { (s: String) in s.replacingOccurrences(of: "\n", with: " ").replacingOccurrences(of: "\r", with: " ") }
            self?.writeLine("@@\n\(flat(tag))\n=\(flat(status))|\(flat(body))\n")
        }
    }
}

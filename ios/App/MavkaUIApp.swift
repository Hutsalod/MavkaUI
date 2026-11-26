import SwiftUI

@main
struct MavkaUIApp: App {
    @StateObject private var runtime = MavkaRuntime(resource: "counter", ext: "mvk")
    var body: some Scene {
        WindowGroup { ContentView(runtime: runtime) }
    }
}

import SwiftUI

struct ContentView: View {
    @ObservedObject var runtime: MavkaRuntime
    var body: some View {
        if let e = runtime.error {
            ScrollView { Text(e).font(.system(.footnote, design: .monospaced)).foregroundColor(.red).padding() }
        } else {
            EngineView(tree: runtime.treeText) { runtime.dispatch($0) }
        }
    }
}

package studio.hutsalod.mavkaui

import android.app.Activity
import android.os.Bundle
import java.io.File
import java.io.FileNotFoundException

class MainActivity : Activity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        // Режим VM: android-run.sh кладе в assets повний скрипт (widgets.mvk + застосунок). Немає його: нативний режим.
        val script = try {
            val bytes = assets.open("app.mvk").use { it.readBytes() }
            File(filesDir, "app.mvk").apply { writeBytes(bytes) }.path
        } catch (e: FileNotFoundException) { null }
        view = MuiView(this, script)
        setContentView(view)
    }

    private var view: MuiView? = null

    override fun onRequestPermissionsResult(code: Int, permissions: Array<out String>, results: IntArray) {
        super.onRequestPermissionsResult(code, permissions, results)
        view?.services?.onPermission(results.isNotEmpty() && results[0] == android.content.pm.PackageManager.PERMISSION_GRANTED)
    }
}

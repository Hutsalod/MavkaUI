package studio.hutsalod.mavkaui

import android.Manifest
import android.app.Activity
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.pm.PackageManager
import android.location.Location
import android.location.LocationListener
import android.location.LocationManager
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.VibrationEffect
import android.os.Vibrator
import java.net.HttpURLConnection
import java.net.URL
import java.util.Locale

/** Сервіси для застосунку Мавки: інтернет (REST) і API пристрою. Відповідь іде через reply(статус, тіло). */
class Services(private val act: Activity) {
    private val ui = Handler(Looper.getMainLooper())
    private val prefs = act.getSharedPreferences("mavka", Context.MODE_PRIVATE)
    private val waiting = mutableListOf<(String, String) -> Unit>()

    /** поля після виду, розділені '|' з екрануванням «\\» і «\p» */
    private fun fields(raw: String): List<String> = raw.split("|").map { part ->
        val sb = StringBuilder(); var esc = false
        for (ch in part) {
            if (esc) { sb.append(if (ch == 'p') '|' else ch); esc = false }
            else if (ch == '\\') esc = true else sb.append(ch)
        }
        sb.toString()
    }

    fun handle(kind: String, raw: String, reply: (String, String) -> Unit) {
        val f = fields(raw)
        when (kind) {
            "http" -> Thread { http(f, reply) }.start()
            "буфер_запис" -> ui.post { clipboard().setPrimaryClip(ClipData.newPlainText("mavka", f.getOrElse(0) { "" })) }
            "буфер_читання" -> ui.post {
                val c = clipboard().primaryClip
                reply("ок", if (c != null && c.itemCount > 0) c.getItemAt(0).coerceToText(act).toString() else "")
            }
            "вібрація" -> vibrate(f.getOrNull(0)?.toLongOrNull() ?: 50L)
            "сховище_запис" -> prefs.edit().putString(f.getOrElse(0) { "" }, f.getOrElse(1) { "" }).apply()
            "сховище_читання" -> {
                val v = prefs.getString(f.getOrElse(0) { "" }, null)
                if (v != null) reply("ок", v) else reply("нема", "")
            }
            "геопозиція" -> ui.post { locate(reply) }
            else -> reply("помилка", "невідомий вид: $kind")
        }
    }

    private fun clipboard() = act.getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager

    @Suppress("DEPRECATION")
    private fun vibrate(ms: Long) {
        val v = act.getSystemService(Context.VIBRATOR_SERVICE) as Vibrator
        if (Build.VERSION.SDK_INT >= 26) v.vibrate(VibrationEffect.createOneShot(ms, VibrationEffect.DEFAULT_AMPLITUDE)) else v.vibrate(ms)
    }

    private fun http(f: List<String>, reply: (String, String) -> Unit) {
        try {
            val c = URL(f.getOrElse(1) { "" }).openConnection() as HttpURLConnection
            c.requestMethod = f.getOrElse(0) { "GET" }
            c.connectTimeout = 30000; c.readTimeout = 30000
            for (h in f.getOrElse(2) { "" }.split(";")) {
                val i = h.indexOf(':'); if (i > 0) c.setRequestProperty(h.substring(0, i).trim(), h.substring(i + 1).trim())
            }
            val body = f.getOrElse(3) { "" }
            if (body.isNotEmpty()) { c.doOutput = true; c.outputStream.use { it.write(body.toByteArray()) } }
            val code = c.responseCode
            val stream = if (code >= 400) c.errorStream else c.inputStream
            reply(code.toString(), stream?.use { String(it.readBytes()) } ?: "")
        } catch (e: Exception) { reply("0", e.message ?: "помилка з'єднання") }
    }

    private fun locate(reply: (String, String) -> Unit) {
        if (act.checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION) != PackageManager.PERMISSION_GRANTED) {
            waiting.add(reply)
            act.requestPermissions(arrayOf(Manifest.permission.ACCESS_FINE_LOCATION, Manifest.permission.ACCESS_COARSE_LOCATION), 7)
            return
        }
        val lm = act.getSystemService(Context.LOCATION_SERVICE) as LocationManager
        val provider = listOf(LocationManager.GPS_PROVIDER, LocationManager.NETWORK_PROVIDER).firstOrNull { lm.isProviderEnabled(it) }
        if (provider == null) { reply("помилка", "геолокація вимкнена"); return }
        @Suppress("DEPRECATION")
        lm.requestSingleUpdate(provider, object : LocationListener {
            override fun onLocationChanged(l: Location) = reply("ок", String.format(Locale.US, "%.5f,%.5f", l.latitude, l.longitude))
            override fun onStatusChanged(p: String?, s: Int, e: Bundle?) {}
            override fun onProviderEnabled(p: String) {}
            override fun onProviderDisabled(p: String) {}
        }, Looper.getMainLooper())
    }

    /** результат запиту дозволу на позицію (з MainActivity) */
    fun onPermission(granted: Boolean) {
        val pending = waiting.toList(); waiting.clear()
        for (r in pending) if (granted) locate(r) else r("помилка", "немає дозволу на геопозицію")
    }
}

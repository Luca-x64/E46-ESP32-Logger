package it.e46.monitor

import android.content.Context
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import android.net.NetworkRequest
import android.net.wifi.WifiNetworkSpecifier
import android.os.Handler
import android.os.Looper
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import org.json.JSONObject
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL

internal class MonitorNetwork(
    context: Context, private val log: DiagnosticLog, private val onAuthorized: () -> Unit
) {
    private val manager = requireNotNull(context.getSystemService(ConnectivityManager::class.java))
    private val handler = Handler(Looper.getMainLooper())
    private var callback: ConnectivityManager.NetworkCallback? = null
    private var generation = 0L
    var network by mutableStateOf<Network?>(null)
        private set
    var status by mutableStateOf("Configura il Wi-Fi del monitor")
        private set

    fun connect(password: String, previouslyAuthorized: Boolean) {
        disconnect()
        if (password.isEmpty()) return
        log.exclude("Wi-Fi", password)
        var mayRetry = previouslyAuthorized
        val events = object : ConnectivityManager.NetworkCallback() {
            override fun onAvailable(value: Network) {
                if (callback !== this) return
                network = value
                mayRetry = true
                onAuthorized()
                update("Wi-Fi E46-Monitor collegato")
            }
            override fun onLost(value: Network) {
                if (callback !== this || network != value) return
                network = null
                update("Wi-Fi E46-Monitor perso, riconnessione in corso")
                handler.postDelayed({
                    if (callback === this && network == null) connect(password, mayRetry)
                }, 2000)
            }
            override fun onUnavailable() {
                if (callback !== this) return
                disconnect()
                update("Wi-Fi E46-Monitor non disponibile o autorizzazione negata")
                val pending = generation
                if (mayRetry) handler.postDelayed({
                    if (pending == generation) connect(password, true)
                }, 15000)
            }
        }
        callback = events
        try {
            val specifier = WifiNetworkSpecifier.Builder().setSsid("E46-Monitor")
                .setWpa2Passphrase(password).build()
            val request = NetworkRequest.Builder()
                .addTransportType(NetworkCapabilities.TRANSPORT_WIFI)
                .removeCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
                .setNetworkSpecifier(specifier).build()
            manager.requestNetwork(request, events, handler)
            update("Ricerca della rete E46-Monitor")
        } catch (error: RuntimeException) {
            callback = null
            update("Richiesta Wi-Fi non riuscita")
            log.record("ERROR", "Wi-Fi", status, error)
        }
    }

    fun disconnect() {
        generation++
        val previous = callback
        callback = null
        previous?.let { runCatching { manager.unregisterNetworkCallback(it) } }
        if (network != null) update("Connessione Wi-Fi sospesa")
        network = null
    }

    private fun update(message: String) {
        if (status != message) log.record("INFO", "Wi-Fi", message)
        status = message
    }
}

internal enum class MonitorAction(val path: String, val confirmation: String) {
    Start("start", "Acquisizione avviata"),
    Stop("stop", "Arresto dell’acquisizione richiesto"),
    Retry("retry", "Collegamento in verifica"),
    Restart("restart", "Riavvio richiesto")
}

internal class MonitorHttpException(val status: Int) : IOException("HTTP $status")

internal class MonitorApi(private val network: Network) {
    fun get(path: String): JSONObject = request(path)
    fun command(action: MonitorAction, token: String): JSONObject = request("/api/${action.path}", token)

    private fun request(path: String, token: String? = null): JSONObject {
        val connection = network.openConnection(URL("http://192.168.4.1$path")) as HttpURLConnection
        try {
            connection.connectTimeout = 2500
            connection.readTimeout = 2500
            connection.instanceFollowRedirects = false
            if (token != null) {
                connection.requestMethod = "POST"
                connection.setRequestProperty("X-E46-Token", token)
            }
            val status = connection.responseCode
            if (status !in 200..299) throw MonitorHttpException(status)
            return connection.inputStream.bufferedReader(Charsets.UTF_8).use { JSONObject(it.readText()) }
        } finally {
            connection.disconnect()
        }
    }
}

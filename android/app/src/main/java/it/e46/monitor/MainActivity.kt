package it.e46.monitor

import android.Manifest
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.SystemClock
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.runtime.snapshotFlow
import androidx.core.content.FileProvider
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.lifecycleScope
import androidx.lifecycle.repeatOnLifecycle
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.io.IOException

internal class MainActivity : ComponentActivity() {
    private val prefs by lazy { getSharedPreferences("monitor", MODE_PRIVATE) }
    private val log by lazy { (application as MonitorApplication).diagnostic }
    private val network by lazy {
        MonitorNetwork(this, log) { prefs.edit().putBoolean("wifi_authorized", true).apply() }
    }
    private val store by lazy { TripStore(this, log) }
    private val presetStore by lazy { PresetStore(prefs, log) }
    private val tripWrites = Mutex()

    var presets by mutableStateOf(Preset.defaults)
        private set
    var presetIndex by mutableStateOf(0)
        private set
    var fields by mutableStateOf(emptyList<Field>())
        private set
    var trips by mutableStateOf(emptyList<Trip>())
        private set
    var tripData by mutableStateOf<TripData?>(null)
        private set
    var live by mutableStateOf<Live?>(null)
        private set
    var latest by mutableStateOf<Sample?>(null)
        private set
    var history by mutableStateOf(emptyList<Sample>())
        private set
    var fresh by mutableStateOf(false)
        private set
    var notice by mutableStateOf("")
        private set
    var folder by mutableStateOf<Uri?>(null)
        private set
    var logs by mutableStateOf(emptyList<File>())
        private set
    var logText by mutableStateOf("")
        private set
    val wifiStatus get() = network.status
    val wifiConfigured get() = prefs.contains("wifi_password")
    private var liveExpiry = 0L
    private var token = ""
    private var selectedTrip: Trip? = null
    private var boot = ""
    private var copied: Pair<Uri, List<Trip>>? = null

    private val wifiPermission = registerForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) {
        if (wifiAllowed()) connect() else notice = "Autorizzazione Wi-Fi richiesta da Android"
    }
    private val pickFolder = registerForActivityResult(ActivityResultContracts.OpenDocumentTree()) { uri ->
        if (uri != null) perform("Viaggi", "Cartella di copia non disponibile") {
            contentResolver.takePersistableUriPermission(
                uri, Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_WRITE_URI_PERMISSION
            )
            folder = uri
            prefs.edit().putString("folder", uri.toString()).apply()
            copied = null
            copyTrips(uri)
            notice = "Copia dei viaggi completata"
        }
    }
    private data class Export(val trip: Trip, val html: Boolean)
    private var pendingExport: Export? = null
    private val csvExport = registerForActivityResult(ActivityResultContracts.CreateDocument("text/csv")) { export(it) }
    private val htmlExport = registerForActivityResult(ActivityResultContracts.CreateDocument("text/html")) { export(it) }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        presets = presetStore.load()
        presetIndex = presetStore.last(presets.size)
        fields = runCatching {
            JSONArray(prefs.getString("fields", "[]") ?: "[]").objects().map(::Field)
        }.getOrElse {
            log.record("WARN", "Misure", "Catalogo locale illeggibile", it)
            emptyList()
        }
        folder = prefs.getString("folder", null)?.let(Uri::parse)
        setContent { MonitorScreen(this) }
        perform("Viaggi", "Archivio locale illeggibile") {
            trips = withContext(Dispatchers.IO) { store.list() }
        }
        lifecycleScope.launch {
            repeatOnLifecycle(Lifecycle.State.STARTED) {
                if (wifiAllowed()) connect()
                try {
                    launch {
                        while (isActive) {
                            if (SystemClock.elapsedRealtime() >= liveExpiry) fresh = false
                            delay(200)
                        }
                    }
                    snapshotFlow { network.network }.collectLatest { connected ->
                        live = null
                        fresh = false
                        token = ""
                        if (connected != null) poll(MonitorApi(connected))
                    }
                } finally {
                    network.disconnect()
                    live = null
                    fresh = false
                }
            }
        }
    }

    private fun wifiAllowed() = checkSelfPermission(
        if (Build.VERSION.SDK_INT >= 33) Manifest.permission.NEARBY_WIFI_DEVICES
        else Manifest.permission.ACCESS_FINE_LOCATION
    ) == PackageManager.PERMISSION_GRANTED

    private fun connect() {
        network.connect(prefs.getString("wifi_password", "").orEmpty(), prefs.getBoolean("wifi_authorized", false))
    }

    fun configureWifi(password: String) {
        if (password.length !in 8..63) {
            notice = "Inserisci la password Wi-Fi mostrata sulla console del monitor"
            return
        }
        if (prefs.getString("wifi_password", null) != password)
            prefs.edit().putString("wifi_password", password).remove("wifi_authorized").apply()
        requestWifi()
    }

    fun requestWifi() {
        if (wifiAllowed()) connect()
        else wifiPermission.launch(if (Build.VERSION.SDK_INT >= 33)
            arrayOf(Manifest.permission.NEARBY_WIFI_DEVICES)
        else arrayOf(Manifest.permission.ACCESS_FINE_LOCATION, Manifest.permission.ACCESS_COARSE_LOCATION))
    }

    private suspend fun poll(api: MonitorApi) = coroutineScope {
        var after = 0L
        var staleMs = 3000L
        var syncStarted = 0L
        var capturedState = ""
        var sync = launch { }
        while (isActive) {
            val started = SystemClock.elapsedRealtime()
            try {
                if (token.isEmpty()) {
                    val config = withContext(Dispatchers.IO) { api.get("/api/config") }
                    fields = config.getJSONArray("fields").objects().map(::Field)
                    prefs.edit().putString("fields", config.getJSONArray("fields").toString()).apply()
                    staleMs = config.getLong("staleMs")
                    token = config.getString("token")
                    log.exclude("ESP32", token)
                }
                val json = withContext(Dispatchers.IO) { api.get("/api/live?boot=$boot&after=$after") }
                val nextBoot = json.getString("boot")
                if (boot != nextBoot) {
                    if (boot.isNotEmpty()) token = ""
                    boot = nextBoot
                    after = 0
                    history = emptyList()
                    latest = null
                }
                val samples = json.getJSONArray("samples").objects().map(::Sample)
                after = samples.lastOrNull()?.sequence ?: after
                val boardNow = json.getLong("now")
                history = (history + samples).filter { boardNow - it.at <= 600000 }.takeLast(620)
                val current = json.optJSONObject("latest")?.let(::Sample)
                if (current != null) {
                    latest = current
                    liveExpiry = started + (staleMs - (boardNow - current.at)).coerceIn(0, staleMs)
                }
                fresh = current != null && SystemClock.elapsedRealtime() < liveExpiry
                val next = Live(json)
                val old = live
                live = next
                val summary = "${next.ready}/${next.ecu}/${next.phase}/${next.attempt}/${next.reason}"
                if (capturedState != summary) {
                    log.record("INFO", "Vettura", "USB=${next.ready} ECU=${next.ecu} fase=${next.phase} tentativo=${next.attempt} motivo=${next.reason}")
                    capturedState = summary
                }
                next.storageError?.let { log.record("ERROR", "ESP32", "Scrittura del viaggio: $it") }
                if (next.fault != 0L && prefs.getLong("esp_fault", 0) != next.fault) {
                    val reason = when ((next.fault shr 8) and 255) {
                        1L -> "Guasto USB"
                        2L -> "Riavvio richiesto"
                    3L -> "Guasto FTDI"
                    4L -> "Errore di trasporto DS2 su USB"
                        else -> "Guasto monitor"
                    }
                    log.record("WARN", "ESP32", "$reason, riavvii automatici ${next.fault and 255}")
                    prefs.edit().putLong("esp_fault", next.fault).apply()
                }
                val closed = old?.recording in setOf("recording", "closing") && next.recording == "idle"
                if (!sync.isActive && token.isNotEmpty() &&
                    (old == null || closed || started - syncStarted >= 15000)) {
                    syncStarted = started
                    val catalog = fields
                    sync = launch { syncTrips(api, catalog) }
                }
                if (json.getBoolean("more")) continue
            } catch (error: CancellationException) {
                throw error
            } catch (error: Exception) {
                if (live != null || capturedState.isEmpty()) {
                    log.record("WARN", "Monitor", "Collegamento HTTP in attesa", error)
                    capturedState = "offline"
                }
                token = ""
                live = null
                fresh = false
                sync.cancel()
            }
            delay(850)
        }
    }

    private suspend fun syncTrips(api: MonitorApi, catalog: List<Field>) {
        try {
            withContext(Dispatchers.IO) { tripWrites.withLock { store.synchronize(api, catalog) } }
        } catch (error: CancellationException) {
            throw error
        } catch (error: Exception) {
            log.record("WARN", "Sincronizzazione", "Trasferimento interrotto", error)
        }
        trips = withContext(Dispatchers.IO) { store.list() }
        try {
            folder?.let { copyTrips(it) }
        } catch (error: CancellationException) {
            throw error
        } catch (error: Exception) {
            log.record("ERROR", "Scrittura", "Copia nella cartella selezionata fallita", error)
            notice = "Copia dei viaggi fallita. Controlla la cartella in Impostazioni."
        }
    }

    private suspend fun copyTrips(uri: Uri) {
        val expected = uri to trips
        if (copied == expected) return
        withContext(Dispatchers.IO) { tripWrites.withLock { store.copyVerified(uri) } }
        if (folder == uri) copied = expected
    }

    fun command(action: String) {
        val connected = network.network
        val key = token
        if (connected == null || key.isEmpty()) {
            if (action == "retry") requestWifi()
            return
        }
        perform("Recupero", "Conferma dal monitor non ricevuta") {
            val response = withContext(Dispatchers.IO) { MonitorApi(connected).command(action, key) }
            if (!response.optBoolean("accepted")) throw IOException("Comando in attesa")
            notice = if (action == "restart") "Riavvio richiesto" else "Collegamento in verifica"
            log.record("INFO", "Recupero", "Comando $action accettato dal monitor")
        }
    }

    fun selectPreset(index: Int) {
        presetIndex = Math.floorMod(index, presets.size)
        presetStore.select(presetIndex)
    }

    fun savePreset(index: Int, preset: Preset) {
        presets = presets.toMutableList().apply {
            if (index == size) add(preset) else set(index, preset)
        }
        presetStore.save(presets)
        selectPreset(index)
    }

    fun chooseFolder() = pickFolder.launch(folder)

    fun inspectTrip(trip: Trip) {
        selectedTrip = trip
        tripData = null
        perform("Viaggi", "Lettura del viaggio fallita") {
            val result = withContext(Dispatchers.IO) { store.read(trip) }
            if (selectedTrip == trip) tripData = result
        }
    }

    fun exportTrip(trip: Trip, html: Boolean) {
        pendingExport = Export(trip, html)
        val name = "e46-viaggio-${trip.id}." + if (html) "html" else "csv"
        if (html) htmlExport.launch(name) else csvExport.launch(name)
    }

    private fun export(uri: Uri?) {
        val request = pendingExport
        pendingExport = null
        if (request == null || uri == null) return
        perform("Scrittura", "Esportazione fallita") {
            withContext(Dispatchers.IO) {
                val output = contentResolver.openOutputStream(uri) ?: throw IOException("File non scrivibile")
                output.bufferedWriter(Charsets.UTF_8).use { store.export(request.trip, request.html, it) }
            }
            notice = "Viaggio esportato"
        }
    }

    fun listLogs() = perform("Diagnostica", "Lettura dei log fallita") {
        logs = withContext(Dispatchers.IO) { log.files() }
    }

    private var selectedLog: File? = null
    fun openLog(file: File) {
        selectedLog = file
        logText = ""
        perform("Diagnostica", "Lettura del log fallita") {
            val text = withContext(Dispatchers.IO) { file.readText(Charsets.UTF_8) }
            if (selectedLog == file) logText = text
        }
    }

    fun copyLog() {
        val manager = getSystemService(ClipboardManager::class.java) ?: return
        manager.setPrimaryClip(ClipData.newPlainText("Log E46", logText))
        notice = "Testo copiato"
    }

    fun shareLog(file: File) {
        val snapshot = logText
        perform("Diagnostica", "Condivisione del log fallita") {
            val copy = withContext(Dispatchers.IO) {
                val shared = File(cacheDir, "shared").apply { mkdirs() }
                File(shared, file.name).apply { writeText(snapshot, Charsets.UTF_8) }
            }
            val uri = FileProvider.getUriForFile(this, "$packageName.files", copy)
            val intent = Intent(Intent.ACTION_SEND).apply {
                type = "text/plain"
                putExtra(Intent.EXTRA_STREAM, uri)
                clipData = ClipData.newRawUri(file.name, uri)
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
            }
            startActivity(Intent.createChooser(intent, "Condividi log"))
        }
    }

    private fun perform(component: String, failure: String, block: suspend () -> Unit) {
        lifecycleScope.launch {
            try {
                block()
            } catch (error: CancellationException) {
                throw error
            } catch (error: Exception) {
                log.record("ERROR", component, failure, error)
                notice = failure
            }
        }
    }
}

internal data class Live(
    val ready: Boolean, val ecu: Boolean, val phase: String, val attempt: Int, val wait: Long,
    val fault: Long, val restartWait: Long, val reason: String, val recording: String, val storageError: String?
) {
    constructor(json: JSONObject) : this(
        json.getBoolean("ready"), json.optBoolean("ecuResponding", !json.isNull("latest")),
        json.optString("recovery"), json.optInt("recoveryAttempt"), json.optLong("recoveryWaitMs"),
        json.optLong("lastFault"), json.optLong("restartWaitMs"), json.optString("reason"), json.optString("recording"),
        if (json.isNull("storageError")) null else json.optString("storageError")
    )
}

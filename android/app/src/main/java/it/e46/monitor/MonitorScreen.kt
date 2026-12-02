package it.e46.monitor

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.detectHorizontalDragGestures
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.text.selection.SelectionContainer
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.Checkbox
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawWithCache
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.unit.dp
import java.io.File
import java.time.Instant
import java.time.ZoneId
import java.time.format.DateTimeFormatter
import kotlin.math.abs

private enum class View(val label: String) {
    Connecting("Connessione"), Live("Live"), Status("Stato"), Trips("Viaggi"), Settings("Impostazioni"),
    Diagnostics("Diagnostica"), Log("Log"), Edit("Modifica preset"), Trip("Viaggio")
}

private val theme = darkColorScheme(
    primary = Color(0xff87dece), onPrimary = Color(0xff003731),
    background = Color(0xff10161b), surface = Color(0xff172129)
)

@Composable
internal fun MonitorScreen(app: MainActivity) {
    var view by rememberSaveable { mutableStateOf(View.Connecting) }
    var diagnosticsFrom by rememberSaveable { mutableStateOf(View.Status) }
    var editIndex by rememberSaveable { mutableStateOf(0) }
    var selectedLog by remember { mutableStateOf<File?>(null) }
    val selectedTrip = app.selectedTrip
    var confirmRestart by rememberSaveable { mutableStateOf(false) }
    LaunchedEffect(app.fresh, view) {
        if (app.fresh && view == View.Connecting) view = View.Live
    }
    BackHandler(view in setOf(View.Diagnostics, View.Log, View.Edit, View.Trip)) {
        view = when (view) {
            View.Diagnostics -> diagnosticsFrom
            View.Log -> View.Diagnostics
            View.Edit -> View.Live
            else -> View.Trips
        }
    }
    LaunchedEffect(view) {
        if (view == View.Diagnostics) app.listLogs()
        if (view == View.Log && selectedLog == null) view = View.Diagnostics
        if (view == View.Trip && selectedTrip == null) view = View.Trips
    }

    MaterialTheme(colorScheme = theme) {
        Surface(Modifier.fillMaxSize(), color = MaterialTheme.colorScheme.background) {
            Column(
                Modifier.fillMaxSize().background(MaterialTheme.colorScheme.background)
                    .windowInsetsPadding(WindowInsets.safeDrawing).padding(horizontal = 16.dp)
            ) {
                Text("E46 Monitor", style = MaterialTheme.typography.headlineSmall,
                    color = MaterialTheme.colorScheme.onBackground, modifier = Modifier.padding(top = 12.dp))
                Row(Modifier.horizontalScroll(rememberScrollState())) {
                    listOf(View.Live, View.Status, View.Trips, View.Settings).forEach { tab ->
                        TextButton(onClick = { view = tab }) {
                            Text(tab.label, color = if (view == tab) MaterialTheme.colorScheme.primary
                                else MaterialTheme.colorScheme.onSurface)
                        }
                    }
                }
                if (app.notice.isNotEmpty()) Text(app.notice, color = MaterialTheme.colorScheme.primary)
                when (view) {
                    View.Connecting, View.Status -> ScrollContent {
                        ConnectionStatus(app, view == View.Connecting) { confirmRestart = true }
                        if (!app.wifiConfigured) Button(onClick = { view = View.Settings }) { Text("Configura Wi-Fi") }
                        OutlinedButton(onClick = {
                            diagnosticsFrom = View.Status
                            view = View.Diagnostics
                        }) { Text("Diagnostica") }
                    }
                    View.Live -> LivePreset(app, onEdit = { editIndex = app.presetIndex; view = View.Edit })
                    View.Settings -> ScrollContent {
                        Settings(app)
                        Button(onClick = { editIndex = app.presets.size; view = View.Edit }) { Text("Nuovo preset") }
                        Text("Cartella per la copia dei viaggi", style = MaterialTheme.typography.titleMedium)
                        Text(app.folder?.lastPathSegment ?: "Nessuna cartella selezionata")
                        OutlinedButton(onClick = app::chooseFolder) { Text("Scegli cartella") }
                        OutlinedButton(onClick = {
                            diagnosticsFrom = View.Settings
                            view = View.Diagnostics
                        }) { Text("Diagnostica") }
                    }
                    View.Diagnostics -> LazyColumn(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        item {
                            TextButton(onClick = { view = diagnosticsFrom }) { Text("Indietro") }
                            Text("Diagnostica", style = MaterialTheme.typography.headlineSmall)
                            if (app.logs.isEmpty()) Text("Nessun file disponibile")
                        }
                        items(app.logs, key = { it.name }) { file ->
                            OutlinedButton(modifier = Modifier.fillMaxWidth(), onClick = {
                                app.openLog(file)
                                selectedLog = file
                                view = View.Log
                            }) { Text(logDate(file)) }
                        }
                    }
                    View.Log -> selectedLog?.let { file ->
                        TextButton(onClick = { view = View.Diagnostics }) { Text("Tutti i log") }
                        Text(file.name, color = MaterialTheme.colorScheme.onBackground)
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            TextButton(onClick = app::copyLog, enabled = app.logText.isNotEmpty()) { Text("Copia testo") }
                            TextButton(onClick = { app.shareLog(file) }, enabled = app.logText.isNotEmpty()) {
                                Text("Condividi file .log")
                            }
                        }
                        SelectionContainer {
                            Text(app.logText, Modifier.verticalScroll(rememberScrollState()),
                                color = MaterialTheme.colorScheme.onBackground, fontFamily = FontFamily.Monospace)
                        }
                    }
                    View.Edit -> PresetEditor(app.presets.getOrNull(editIndex), app.fields,
                        onCancel = { view = View.Live },
                        onSave = { app.savePreset(editIndex, it); view = View.Live })
                    View.Trips -> LazyColumn(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        item {
                            Text("Viaggi", style = MaterialTheme.typography.headlineSmall,
                                color = MaterialTheme.colorScheme.onBackground)
                            OutlinedButton(onClick = app::refreshTrips, enabled = app.live != null && !app.syncRunning) {
                                Text("Sincronizza")
                            }
                            val status = when {
                                app.syncRunning -> "Sincronizzazione in corso…"
                                app.live == null -> "Archivio offline"
                                else -> app.syncMessage
                            }
                            if (status.isNotEmpty()) Text(status, style = MaterialTheme.typography.bodyMedium)
                            if (app.tripsLoaded && app.trips.isEmpty()) Text("Nessun viaggio scaricato")
                        }
                        items(app.trips, key = { it.id }) { trip ->
                            Card(onClick = {
                                app.inspectTrip(trip)
                                view = View.Trip
                            }, modifier = Modifier.fillMaxWidth()) {
                                Column(Modifier.padding(16.dp)) {
                                    Text("Viaggio ${trip.id}", style = MaterialTheme.typography.titleMedium)
                                    Text(tripSummary(trip))
                                }
                            }
                        }
                    }
                    View.Trip -> selectedTrip?.let { trip ->
                        TripDetail(
                            trip, app.tripData, app.tripReadFailed,
                            back = { view = View.Trips },
                            retry = { app.inspectTrip(trip) },
                            export = { html -> app.exportTrip(trip, html) }
                        )
                    }
                }
            }
        }
        if (confirmRestart) AlertDialog(
            onDismissRequest = { confirmRestart = false },
            title = { Text("Riavvia monitor") },
            text = { Text("Il monitor chiuderà il viaggio in corso e riavvierà la connessione.") },
            confirmButton = {
                TextButton(onClick = {
                    confirmRestart = false
                    app.command(MonitorAction.Restart)
                }, enabled = app.live != null && !app.commandBusy) { Text("Riavvia") }
            },
            dismissButton = { TextButton(onClick = { confirmRestart = false }) { Text("Annulla") } }
        )
    }
}

@Composable
private fun ScrollContent(content: @Composable () -> Unit) {
    Column(Modifier.fillMaxWidth().verticalScroll(rememberScrollState()).padding(bottom = 16.dp),
        verticalArrangement = Arrangement.spacedBy(10.dp)) { content() }
}

@Composable
private fun ConnectionStatus(app: MainActivity, connecting: Boolean, restart: () -> Unit) {
    val now = app.live
    Text(if (connecting) "Connessione alla vettura" else "Stato del monitor", style = MaterialTheme.typography.headlineSmall)
    Text(app.wifiStatus)
    val checks = listOf(
        "Monitor raggiunto" to (now != null), "Interfaccia vettura pronta" to (now?.ready == true),
        "Centralina in risposta" to (now?.ecu == true), "Dati in arrivo" to app.fresh
    )
    for ((label, complete) in checks) {
        Card(Modifier.fillMaxWidth()) {
            Row(Modifier.padding(14.dp), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                Text(if (complete) "✓" else "◷", color = MaterialTheme.colorScheme.primary)
                Text(label, Modifier.weight(1f))
                Text(if (complete) "Pronto" else "In attesa")
            }
        }
    }
    now?.let {
        val phase = when (it.phase) {
            "enumerating" -> "Ricerca del cavo USB"
            "ftdi" -> "Riconfigurazione FTDI"
            "usb_host" -> "Riavvio USB Host"
            "ecu_retry" -> "Nuova richiesta alla centralina"
            "waiting_ecu" -> "Attesa della centralina"
            "exhausted" -> "Riavvii automatici esauriti"
            "restarting" -> "Riavvio del monitor"
            "paused" -> "Acquisizione in pausa"
            else -> ""
        }
        if (phase.isNotEmpty()) Text(listOfNotNull(phase,
            it.attempt.takeIf { number -> number > 0 }?.let { number -> "Tentativo $number" },
            it.wait.takeIf { ms -> ms > 0 }?.let { ms -> "${(ms + 999) / 1000} s" }
        ).joinToString(" · "))
        if (it.restartWait > 0) Text("Riavvio automatico tra ${(it.restartWait + 999) / 1000} s")
        val acquisition = when {
            it.running -> "Acquisizione in corso"
            it.waiting -> "Attesa della fine della lettura"
            else -> "Acquisizione ferma"
        }
        Text(acquisition)
        val recording = when (it.recording) {
            "initializing" -> "Preparazione dell’archivio"
            "pending" -> "In attesa dei campioni da registrare"
            "recording" -> "Registrazione del viaggio in corso"
            "closing" -> "Salvataggio del viaggio"
            else -> ""
        }
        if (recording.isNotEmpty()) Text(recording)
        if (it.storageError != null) Text("Errore di scrittura: ${it.storageError}", color = MaterialTheme.colorScheme.error)
    }
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Button(onClick = { app.command(MonitorAction.Start) }, enabled = now?.canStart == true && !app.commandBusy) {
            Text("Avvia")
        }
        OutlinedButton(onClick = { app.command(MonitorAction.Stop) },
            enabled = now?.canStop == true && !app.commandBusy) { Text("Stop") }
    }
    OutlinedButton(onClick = { app.command(MonitorAction.Retry) },
        enabled = app.wifiConfigured && !app.commandBusy) { Text("Riprova collegamento") }
    OutlinedButton(onClick = restart, enabled = now != null && !app.commandBusy) { Text("Riavvia monitor") }
}

@Composable
private fun Settings(app: MainActivity) {
    var password by remember { mutableStateOf("") }
    Text("Impostazioni", style = MaterialTheme.typography.headlineSmall)
    OutlinedTextField(password, { password = it }, label = { Text("Password E46-Monitor") },
        visualTransformation = PasswordVisualTransformation(),
        keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Password), singleLine = true,
        modifier = Modifier.fillMaxWidth())
    Button(onClick = { app.configureWifi(password); if (password.length in 8..63) password = "" },
        enabled = password.isNotEmpty()) { Text("Salva e collega") }
}

@Composable
private fun LivePreset(app: MainActivity, onEdit: () -> Unit) {
    val preset = app.presets[app.presetIndex]
    val primary = MaterialTheme.colorScheme.primary
    val muted = MaterialTheme.colorScheme.outline
    val catalog = app.fields.withIndex().associateBy { it.value.key }
    Column(Modifier.fillMaxSize()) {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically) {
            Text(preset.name, style = MaterialTheme.typography.headlineSmall,
                color = MaterialTheme.colorScheme.onBackground)
            TextButton(onClick = onEdit) { Text("Modifica") }
        }
        if (!app.fresh) Text(if (app.latest == null) "Dati in attesa" else "Dati scaduti",
            color = MaterialTheme.colorScheme.error)
        LazyColumn(
            modifier = Modifier.weight(1f).fillMaxWidth().pointerInput(app.presetIndex, app.presets.size) {
                var drag = 0f
                detectHorizontalDragGestures(
                    onDragStart = { drag = 0f },
                    onDragEnd = { if (abs(drag) > 45.dp.toPx()) app.selectPreset(app.presetIndex + if (drag < 0) 1 else -1) },
                    onHorizontalDrag = { _, delta -> drag += delta },
                )
            },
            verticalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            items(preset.tiles, key = { it.key }) { tile ->
                val field = catalog[tile.key]
                val index = field?.index
                val value = index?.let { app.latest?.values?.getOrNull(it) }
                Card(Modifier.fillMaxWidth()) {
                    Column(Modifier.padding(16.dp)) {
                        Text(field?.value?.label ?: fallbackLabel(tile.key))
                        Text(if (value == null || field == null) "—" else "${field.value.format(value)} ${field.value.unit}",
                            style = MaterialTheme.typography.headlineMedium,
                            color = if (app.fresh) primary else muted)
                        field?.value?.note?.takeIf(String::isNotBlank)?.let { Text(it) }
                        if (tile.format == TileFormat.Gauge) Gauge(value, tile.min, tile.max, app.fresh)
                        if (tile.format == TileFormat.Chart && index != null) Series(app.history, index)
                    }
                }
            }
        }
        Row(Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()),
            horizontalArrangement = Arrangement.Center) {
            app.presets.forEachIndexed { index, entry ->
                TextButton(onClick = { app.selectPreset(index) }, modifier = Modifier.size(48.dp)) {
                    Box(Modifier.size(9.dp).background(if (index == app.presetIndex) primary else muted, CircleShape)
                        .presetDescription(entry.name, index == app.presetIndex))
                }
            }
        }
    }
}

@Composable
private fun Gauge(value: Double?, min: Double, max: Double, fresh: Boolean) {
    val track = MaterialTheme.colorScheme.outline
    val tint = if (fresh) MaterialTheme.colorScheme.primary else track
    Canvas(Modifier.height(89.dp).fillMaxWidth()) {
        val width = minOf(size.width - 20.dp.toPx(), size.height * 1.7f).coerceAtLeast(0f)
        val bounds = Size(width, width)
        val top = Offset((size.width - width) / 2f, 12.dp.toPx())
        val line = Stroke(width = 7.dp.toPx(), cap = StrokeCap.Round)
        drawArc(track, 180f, 180f, false, top, bounds, style = line)
        if (value != null)
            drawArc(tint, 180f, (((value - min) / (max - min)).coerceIn(0.0, 1.0) * 180).toFloat(),
                false, top, bounds, style = line)
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
        Text(min.toString())
        Text(max.toString())
    }
}

@Composable
private fun Series(samples: List<Sample>, index: Int) {
    val colors = MaterialTheme.colorScheme
    val valid = remember(samples, index) { samples.mapNotNull { it.values.getOrNull(index) } }
    val minimum = valid.minOrNull()
    val maximum = valid.maxOrNull()
    if (minimum == null || maximum == null) {
        Text("Nessun campione")
        return
    }
    Box(Modifier.fillMaxWidth().height(100.dp).padding(vertical = 5.dp).drawWithCache {
        val path = Path()
        var connected = false
        val start = samples.first().at
        val span = (samples.last().at - start).coerceAtLeast(1).toFloat()
        val range = (maximum - minimum).takeIf { it > 0 } ?: 1.0
        samples.forEachIndexed { position, sample ->
            val value = sample.values.getOrNull(index)
            if (value == null) connected = false
            else {
                val x = (sample.at - start).toFloat() / span * size.width
                val y = ((maximum - value) / range).toFloat() * size.height
                if (!connected || (position > 0 && sample.at - samples[position - 1].at > 3000)) path.moveTo(x, y)
                else path.lineTo(x, y)
                connected = true
            }
        }
        onDrawBehind {
            drawLine(colors.outline, Offset(0f, size.height), Offset(size.width, size.height))
            drawPath(path, colors.primary, style = Stroke(2.dp.toPx()))
        }
    })
    Text("Min $minimum · Max $maximum", style = MaterialTheme.typography.bodySmall)
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun TripDetail(
    trip: Trip, data: TripData?, readFailed: Boolean, back: () -> Unit, retry: () -> Unit, export: (Boolean) -> Unit
) {
    var visible by remember(trip) { mutableStateOf(setOf(0, 1)) }
    LazyColumn(verticalArrangement = Arrangement.spacedBy(8.dp)) {
        item {
            TextButton(onClick = back) { Text("Tutti i viaggi") }
            Text("Viaggio ${trip.id}", style = MaterialTheme.typography.titleLarge)
            Text(tripSummary(trip))
        }
        if (data?.trip == trip) {
            item {
                Row {
                    TextButton(onClick = { export(false) }) { Text("Esporta CSV") }
                    TextButton(onClick = { export(true) }) { Text("Esporta HTML") }
                }
                FlowRow {
                    data.fields.forEachIndexed { index, field ->
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Checkbox(checked = index in visible,
                                onCheckedChange = { show -> visible = if (show) visible + index else visible - index })
                            Text(field.label)
                        }
                    }
                }
            }
            items(visible.sorted().filter { it in data.fields.indices }) { index ->
                val field = data.fields[index]
                Card(Modifier.fillMaxWidth()) {
                    Column(Modifier.padding(12.dp)) {
                        Text("${field.label} ${field.unit}")
                        Series(data.samples, index)
                    }
                }
            }
        } else item {
            if (readFailed) {
                Text("Impossibile leggere il viaggio salvato", color = MaterialTheme.colorScheme.error)
                OutlinedButton(onClick = retry) { Text("Riprova") }
            } else {
                Text("Caricamento del viaggio…")
            }
        }
    }
}

private fun tripSummary(trip: Trip): String {
    val seconds = trip.duration / 1000
    val duration = "%d:%02d:%02d".format(seconds / 3600, seconds / 60 % 60, seconds % 60)
    val status = if (trip.complete) "Concluso" else "Recuperato"
    return "$duration · ${trip.count} campioni · $status"
}

private fun logDate(file: File): String {
    val millis = file.nameWithoutExtension.toLongOrNull() ?: return file.name
    val date = DateTimeFormatter.ofPattern("dd/MM/yyyy HH:mm:ss.SSS").withZone(ZoneId.systemDefault())
    return "${date.format(Instant.ofEpochMilli(millis))} · .log"
}

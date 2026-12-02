package it.e46.monitor

import android.content.Context
import android.net.Uri
import android.util.AtomicFile
import androidx.documentfile.provider.DocumentFile
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.ensureActive
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.io.IOException
import java.io.Writer
import java.security.MessageDigest

internal data class Trip(val id: String, val duration: Long, val count: Int, val complete: Boolean) {
    constructor(json: JSONObject) : this(
        json.getString("id"), json.getLong("duration"), json.getInt("count"), json.getBoolean("complete")
    )
    init {
        require(id.matches(Regex("[0-9]{1,20}")) && id.toULongOrNull() != null)
        require(count > 0 && duration >= 0)
    }

    fun json() = JSONObject().put("id", id).put("duration", duration).put("count", count).put("complete", complete)
}

internal data class TripData(val trip: Trip, val fields: List<Field>, val samples: List<Sample>)

internal class TripStore(private val context: Context, private val log: DiagnosticLog) {
    private val directory = File(context.filesDir, "trips")
    private fun archive(trip: Trip) = File(directory, "e46-viaggio-${trip.id}.jsonl")

    fun list(): List<Trip> = directory.listFiles { file -> file.extension == "jsonl" }.orEmpty()
        .mapNotNull { file ->
            try {
                file.bufferedReader().use { Trip(JSONObject(it.readLine()).getJSONObject("trip")) }
            } catch (error: Exception) {
                log.record("WARN", "Viaggi", "Indice locale illeggibile", error)
                null
            }
        }.sortedByDescending { it.id.toULong() }

    fun read(trip: Trip): TripData = archive(trip).bufferedReader().use { reader ->
        val header = JSONObject(reader.readLine())
        val fields = header.getJSONArray("fields").objects().map(::Field)
        check(Trip(header.getJSONObject("trip")) == trip) { "I metadati del viaggio sono cambiati" }
        val samples = reader.lineSequence().map { Sample(JSONObject(it)) }.toList()
        check(samples.size == trip.count && samples.all { it.values.size == fields.size }) {
            "Viaggio incompleto o illeggibile"
        }
        TripData(trip, fields, samples)
    }

    suspend fun synchronize(api: MonitorApi, fields: List<Field>): Int {
        check(directory.isDirectory || directory.mkdirs()) { "Cartella viaggi indisponibile" }
        var before = ""
        var downloaded = 0
        val currentIds = mutableSetOf<String>()
        val local = list().associateBy(Trip::id).toMutableMap()
        do {
            currentCoroutineContext().ensureActive()
            val page = api.get("/api/trips?before=$before")
            val trips = page.getJSONArray("trips").objects().mapNotNull { json ->
                if (json.getInt("count") == 0) null else Trip(json)
            }
            for (trip in trips) {
                currentIds += trip.id
                if (local[trip.id] == trip) continue
                try {
                    download(api, trip, fields)
                    local[trip.id] = trip
                    downloaded++
                } catch (error: MonitorHttpException) {
                    if (error.status != 404) throw error
                    // Firmware may evict a trip after listing it while it records a new one.
                    currentIds.remove(trip.id)
                    log.record("INFO", "Sincronizzazione", "Viaggio ${trip.id} rimosso dal monitor")
                }
            }
            val next = page.getJSONArray("trips").objects().lastOrNull()?.getString("id")
            if (page.getBoolean("more")) require(next != null && next != before)
            before = next.orEmpty()
        } while (page.getBoolean("more"))

        directory.listFiles { file -> file.isDirectory && file.name.endsWith(".part") }.orEmpty()
            .filter { it.name.removeSuffix(".part") !in currentIds }
            .forEach { it.deleteRecursively() }
        return downloaded
    }

    private suspend fun download(api: MonitorApi, trip: Trip, fields: List<Field>) {
        val header = JSONObject().put("trip", trip.json()).put("fields", JSONArray(fields.map(Field::json))).toString()
        val partial = File(directory, "${trip.id}.part")
        val manifest = File(partial, "header")
        if (partial.exists() && runCatching { manifest.readText() }.getOrNull() != header)
            check(partial.deleteRecursively()) { "Download parziale non eliminabile" }
        check(partial.isDirectory || partial.mkdir())
        if (!manifest.isFile) atomicWrite(manifest) { it.write(header) }

        var offset = 0
        var lastAt = -1L
        val pages = mutableListOf<File>()
        while (offset < trip.count) {
            currentCoroutineContext().ensureActive()
            val file = File(partial, "$offset.json")
            val cached = runCatching {
                JSONObject(file.readText()).also { verify(it, offset, trip, fields.size, lastAt) }
            }.getOrNull()
            val result = cached ?: api.get("/api/trip?id=${trip.id}&offset=$offset")
            lastAt = verify(result, offset, trip, fields.size, lastAt)
            if (cached == null) atomicWrite(file) { it.write(result.toString()) }
            offset += result.getJSONArray("samples").length()
            pages += file
        }
        atomicWrite(archive(trip)) { output ->
            output.appendLine(header)
            for (page in pages) {
                JSONObject(page.readText()).getJSONArray("samples").objects().forEach {
                    output.appendLine(it.toString())
                }
            }
        }
        partial.deleteRecursively()
        log.record("INFO", "Sincronizzazione", "Viaggio ${trip.id} verificato (${trip.count} campioni)")
    }

    private fun verify(page: JSONObject, offset: Int, trip: Trip, fields: Int, previousAt: Long): Long {
        val rows = page.getJSONArray("samples")
        require(page.getInt("offset") == offset && page.getInt("total") == trip.count &&
            rows.length() in 1..minOf(32, trip.count - offset)) { "Pagina viaggio incoerente" }
        var lastAt = previousAt
        for (row in rows.objects()) {
            val at = row.getLong("at")
            require(at >= lastAt && at <= trip.duration) { "Tempo campione incoerente" }
            lastAt = at
            require(row.getJSONArray("v").values().size == fields)
            val raw = row.getString("raw")
            require(raw.length == 76 && raw.startsWith("1226a0", ignoreCase = true))
            require(raw.chunked(2).fold(0) { checksum, byte -> checksum xor byte.toInt(16) } == 0) {
                "Checksum DS2 del campione errato"
            }
        }
        return lastAt
    }

    suspend fun copyVerified(tree: Uri) {
        val folder = DocumentFile.fromTreeUri(context, tree) ?: throw IOException("Cartella non disponibile")
        val resolver = context.contentResolver
        for (trip in list()) {
            currentCoroutineContext().ensureActive()
            val source = archive(trip)
            val expected = source.inputStream().use { it.sha256() }
            fun matches(document: DocumentFile?) = document?.let {
                resolver.openInputStream(it.uri)?.use { input -> input.sha256() }?.contentEquals(expected)
            } == true
            val previous = folder.findFile(source.name)
            if (matches(previous)) continue
            val name = if (previous == null) source.name else {
                val suffix = expected.take(6).joinToString("") { "%02x".format(it.toInt() and 255) }
                "${source.nameWithoutExtension}-$suffix.jsonl"
            }
            val destination = folder.findFile(name)
            if (matches(destination)) continue
            check(destination == null) { "Esiste già un file diverso con il nome della copia" }
            val pending = folder.createFile("application/octet-stream", "$name.partial")
                ?: throw IOException("Creazione copia locale fallita")
            try {
                val output = resolver.openOutputStream(pending.uri)
                    ?: throw IOException("Apertura copia locale fallita")
                output.use { source.inputStream().use { input -> input.copyTo(it) } }
                val verified = resolver.openInputStream(pending.uri)?.use { it.sha256() }
                check(verified?.contentEquals(expected) == true) { "Verifica copia locale fallita" }
                check(pending.renameTo(name)) { "Rinomina copia locale fallita" }
            } catch (error: Exception) {
                pending.delete()
                throw error
            }
        }
    }

    private fun java.io.InputStream.sha256(): ByteArray {
        val digest = MessageDigest.getInstance("SHA-256")
        val buffer = ByteArray(8192)
        while (true) {
            val count = read(buffer)
            if (count < 0) return digest.digest()
            digest.update(buffer, 0, count)
        }
    }

    private fun atomicWrite(file: File, write: (Writer) -> Unit) {
        val atomic = AtomicFile(file)
        val stream = atomic.startWrite()
        try {
            val writer = stream.bufferedWriter(Charsets.UTF_8)
            write(writer)
            writer.flush()
            atomic.finishWrite(stream)
        } catch (error: Throwable) {
            atomic.failWrite(stream)
            throw error
        }
    }

    fun export(trip: Trip, html: Boolean, writer: Writer) {
        archive(trip).bufferedReader().use { reader ->
            val fields = JSONObject(reader.readLine()).getJSONArray("fields").objects().map(::Field)
            if (html) {
                writer.appendLine("<!doctype html><html lang=\"it\"><meta charset=\"utf-8\"><title>Viaggio E46</title>")
                writer.appendLine("<style>body{font:16px system-ui;margin:2rem;background:#10161b;color:#f6f7f9} svg{width:100%;height:220px} label{margin-right:1rem}</style>")
                writer.appendLine("<h1>Viaggio E46 ${trip.id}</h1><p>${trip.count} campioni</p><div id=\"series\"></div><div id=\"plots\"></div>")
                writer.append("<script>const fields=")
                writer.append(JSONArray(fields.map { "${it.label} ${it.unit}".trim() }).toString().replace("<", "\\u003c"))
                writer.appendLine(";const rows=[")
                reader.lineSequence().forEach {
                    val row = JSONObject(it)
                    writer.appendLine("[${row.getLong("at")},${row.getJSONArray("v")}],")
                }
                writer.appendLine("""
                    ];const ns='http://www.w3.org/2000/svg';
                    const series=document.getElementById('series'),plots=document.getElementById('plots');
                    fields.forEach((name,i)=>{
                      const label=document.createElement('label'),box=document.createElement('input');
                      box.type='checkbox';label.append(box,name);series.append(label);
                      const panel=document.createElement('section');panel.hidden=true;plots.append(panel);
                      box.onchange=()=>{
                        panel.hidden=!box.checked;if(!box.checked||panel.firstChild)return;
                        const title=document.createElement('h2');title.textContent=name;panel.append(title);
                        let lo=Infinity,hi=-Infinity;for(const [,v] of rows){if(v[i]!=null){lo=Math.min(lo,v[i]);hi=Math.max(hi,v[i]);}}
                        if(!Number.isFinite(lo)){panel.append('Nessun campione');return;}
                        const svg=document.createElementNS(ns,'svg');svg.setAttribute('viewBox','0 0 1000 200');
                        const path=document.createElementNS(ns,'path');let d='',start=true;
                        const first=rows[0][0],span=rows.at(-1)[0]-first||1;
                        for(const [t,v] of rows){if(v[i]==null){start=true;continue;}
                          d+=(start?'M':'L')+((t-first)*1000/span).toFixed(1)+' '+(195-(v[i]-lo)*190/(hi-lo||1)).toFixed(1);start=false;}
                        path.setAttribute('d',d);path.setAttribute('fill','none');path.setAttribute('stroke','#66dfcb');
                        path.setAttribute('stroke-width','2');svg.append(path);panel.append(svg,'Min '+lo+' · Max '+hi);
                      };
                      if(i<2){box.checked=true;box.onchange();}
                    });
                    </script></html>
                """.trimIndent())
            } else {
                writer.appendLine((listOf("elapsed_ms", "trip_id", "trip_duration_ms", "trip_status") +
                    fields.map { "\"${it.key.replace("\"", "\"\"")}\"" } + "raw_hex").joinToString(","))
                reader.lineSequence().forEach {
                    val row = JSONObject(it)
                    val values = row.getJSONArray("v").values()
                    val status = if (trip.complete) "complete" else "interrupted"
                    writer.appendLine((listOf(row.getLong("at"), trip.id, trip.duration, status) +
                        values.map { it ?: "" } + row.getString("raw")).joinToString(","))
                }
            }
        }
    }
}

package it.e46.monitor

import java.io.File
import java.io.PrintWriter
import java.io.StringWriter
import java.time.Instant
import java.util.Locale

internal class DiagnosticLog(
    private val directory: File,
    private val onFailure: (Exception) -> Unit = {},
    private val clock: () -> Long = System::currentTimeMillis,
) {
    private val secret = Regex(
        """(?i)\b(password|passphrase|passwd|token|x-e46-token|authorization)\b["']?\s*[:=]\s*(?:bearer\s+)?(?:"[^"]*"|'[^']*'|[^\s,}]+)"""
    )
    private val hexSecret = Regex("""(?i)\b(?:[a-f0-9]{24}|[a-f0-9]{32})\b""")
    private var active: File? = null
    private var last: Entry? = null
    private var repeats = 0
    private val credentials = mutableMapOf<String, String>()

    private data class Entry(val level: String, val component: String, val text: String)

    @Synchronized
    fun exclude(key: String, value: String) {
        if (value.isNotEmpty()) credentials[key] = value
    }

    @Synchronized
    fun start() = protect {
        rotate()
        write(Entry("INFO", "App", "Processo avviato"))
    }

    @Synchronized
    fun record(level: String, component: String, text: String, error: Throwable? = null) = protect {
        val trace = error?.let {
            StringWriter().also { buffer -> it.printStackTrace(PrintWriter(buffer)) }.toString()
        }
        val sanitized = redact(text + if (trace == null) "" else "\n${trace.trimEnd()}")
        val entry = Entry(level, component, sanitized)
        if (entry == last && (level == "ERROR" || level == "WARN")) {
            repeats++
            if (repeats >= 60) summarize()
        } else {
            summarize()
            write(entry)
            last = entry
        }
    }

    @Synchronized
    fun files(): List<File> {
        protect { summarize() }
        return orderedFiles()
    }

    private fun redact(text: String): String {
        val scrubbed = credentials.values.fold(text) { result, value -> result.replace(value, "[omesso]") }
        return hexSecret.replace(secret.replace(scrubbed) { "${it.groupValues[1]}=[omesso]" }, "[omesso]")
    }

    private fun summarize() {
        val entry = last ?: return
        if (repeats <= 0) return
        write(entry.copy(text = "Evento precedente ripetuto $repeats volte"))
        repeats = 0
    }

    private fun orderedFiles() = directory.listFiles { file -> file.isFile && file.extension == "log" }
        ?.sortedByDescending { it.name }.orEmpty()

    private fun rotate() {
        check(directory.isDirectory || directory.mkdirs()) { "Cartella diagnostica indisponibile" }
        val previous = orderedFiles().firstOrNull()?.nameWithoutExtension?.toLongOrNull() ?: 0L
        val name = String.format(Locale.ROOT, "%019d.log", maxOf(clock(), previous + 1))
        val next = File(directory, name)
        check(next.createNewFile()) { "Creazione del log fallita" }
        active = next
        orderedFiles().drop(10).forEach {
            check(it.delete() || !it.exists()) { "Eliminazione del log precedente fallita" }
        }
    }

    private fun write(entry: Entry) {
        val prefix = "${Instant.ofEpochMilli(clock())} ${entry.level} [${entry.component}] "
        val full = "$prefix${entry.text}\n"
        var bytes = full.toByteArray(Charsets.UTF_8)
        if (bytes.size > limit) {
            var end = limit - 32
            while ((bytes[end].toInt() and 0xc0) == 0x80) end--
            bytes = bytes.copyOf(end) + "\n[traccia troncata]\n".toByteArray()
        }
        if (active == null || active!!.length() + bytes.size > limit) rotate()
        active!!.appendBytes(bytes)
    }

    private inline fun protect(block: () -> Unit) {
        try {
            block()
        } catch (error: Exception) {
            onFailure(error)
        }
    }

    companion object {
        const val limit = 128 * 1024
    }
}

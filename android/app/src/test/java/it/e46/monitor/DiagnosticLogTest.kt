package it.e46.monitor

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder

class DiagnosticLogTest {
    @get:Rule val temporary = TemporaryFolder()

    @Test
    fun eleventhProcessKeepsTenNewestEvenWhenClockMovesBack() {
        val folder = temporary.newFolder()
        var now = 2000L
        repeat(11) { i ->
            DiagnosticLog(folder, { throw it }) { now-- }.apply {
                start()
                record("INFO", "Test", "Avvio $i")
            }
        }
        val logs = DiagnosticLog(folder).files()
        assertEquals(10, logs.size)
        assertEquals((10 downTo 1).toList(), logs.map { it.readLines().last().substringAfter("Avvio ").toInt() })
    }

    @Test
    fun rotatesByUtf8BytesAndKeepsWholeCharacters() {
        val log = DiagnosticLog(temporary.newFolder(), { throw it })
        log.start()
        repeat(12) { log.record("INFO", "Test", "$it " + "à".repeat(74000)) }
        val files = log.files()
        assertEquals(10, files.size)
        for (file in files) {
            assertTrue(file.length() <= DiagnosticLog.limit)
            assertFalse(file.readText().contains('\uFFFD'))
        }
    }

    @Test
    fun groupsErrorsAndRedactsTextAndExceptionTraces() {
        val log = DiagnosticLog(temporary.newFolder(), { throw it })
        log.start()
        val error = IllegalStateException("password=\"sensitive password\"")
        repeat(3) { log.record("ERROR", "Wi-Fi", "token: abcdef errore", error) }
        val content = log.files().single().readText()
        assertTrue(content.contains("IllegalStateException"))
        assertTrue(content.contains("Evento precedente ripetuto 2 volte"))
        assertFalse(content.contains("sensitive password"))
        assertFalse(content.contains("abcdef"))
    }
}

package it.e46.monitor

import android.app.Application
import android.util.Log
import java.io.File

internal class MonitorApplication : Application() {
    lateinit var diagnostic: DiagnosticLog
        private set

    override fun onCreate() {
        super.onCreate()
        diagnostic = DiagnosticLog(File(filesDir, "diagnostic"), { error ->
            Log.e("E46Monitor", "Scrittura diagnostica fallita (${error.javaClass.simpleName})")
        })
        diagnostic.start()
        val previous = Thread.getDefaultUncaughtExceptionHandler()
        Thread.setDefaultUncaughtExceptionHandler { thread, error ->
            try {
                diagnostic.record("ERROR", "App", "Eccezione non gestita", error)
            } finally {
                previous?.uncaughtException(thread, error)
            }
        }
    }
}

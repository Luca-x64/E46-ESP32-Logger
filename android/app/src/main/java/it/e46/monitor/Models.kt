package it.e46.monitor

import android.content.SharedPreferences
import org.json.JSONArray
import org.json.JSONObject
import java.util.Locale

internal data class Field(val key: String, val label: String, val unit: String, val decimals: Int, val note: String) {
    constructor(json: JSONObject) : this(
        json.getString("key"), json.getString("label"), json.getString("unit"),
        json.getInt("decimals"), json.optString("note")
    )

    fun json() = JSONObject().put("key", key).put("label", label).put("unit", unit)
        .put("decimals", decimals).put("note", note)

    fun format(value: Double): String = String.format(Locale.ITALY, "%.${decimals}f", value)
}

internal fun JSONArray.objects() = List(length()) { getJSONObject(it) }
internal fun JSONArray.values() = List(length()) { index ->
    if (isNull(index)) null else getDouble(index).takeIf(Double::isFinite)
}

internal data class Sample(val at: Long, val sequence: Long, val values: List<Double?>) {
    constructor(json: JSONObject) : this(json.getLong("at"), json.optLong("seq"), json.getJSONArray("v").values())
}

internal enum class TileFormat(val title: String) {
    Number("Numero"), Gauge("Manometro"), Chart("Grafico")
}
internal data class Tile(val key: String, val format: TileFormat = TileFormat.Number, val min: Double = 0.0, val max: Double = 100.0) {
    constructor(json: JSONObject) : this(
        json.getString("key"), TileFormat.valueOf(json.getString("format")),
        json.getDouble("min"), json.getDouble("max")
    )
    fun json() = JSONObject().put("key", key).put("format", format.name).put("min", min).put("max", max)
}

internal data class Preset(val name: String, val tiles: List<Tile>) {
    constructor(json: JSONObject) : this(json.getString("name"), json.getJSONArray("tiles").objects().map(::Tile))
    fun json() = JSONObject().put("name", name).put("tiles", JSONArray(tiles.map(Tile::json)))

    companion object {
        val defaults = listOf(
            Preset("Guida", listOf(Tile("rpm", TileFormat.Gauge, 0.0, 7000.0), Tile("speed_kph"), Tile("gear"))),
            Preset("Temperature", listOf(Tile("coolant_c", TileFormat.Chart), Tile("oil_candidate_c"), Tile("radiator_candidate_c"), Tile("intake_c"))),
            Preset("Motore", listOf(Tile("rpm", TileFormat.Chart), Tile("maf_g_s"), Tile("battery_v"), Tile("throttle_pct")))
        )
    }
}

internal class PresetStore(private val prefs: SharedPreferences, private val log: DiagnosticLog) {
    fun load(): List<Preset> = try {
        prefs.getString("presets", null)?.let { JSONArray(it).objects().map(::Preset) }
            ?.takeIf { it.isNotEmpty() } ?: Preset.defaults
    } catch (error: Exception) {
        log.record("ERROR", "Preset", "Lettura dei preset fallita", error)
        Preset.defaults
    }

    fun save(presets: List<Preset>) =
        prefs.edit().putString("presets", JSONArray(presets.map(Preset::json)).toString()).apply()

    fun last(count: Int) = prefs.getInt("last_preset", 0).coerceIn(0, count - 1)
    fun select(index: Int) = prefs.edit().putInt("last_preset", index).apply()
}

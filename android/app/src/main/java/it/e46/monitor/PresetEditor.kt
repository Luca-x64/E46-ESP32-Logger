package it.e46.monitor

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.selected
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp

private val defaultLabels = mapOf(
    "rpm" to "Giri motore", "speed_kph" to "Velocità", "gear" to "Marcia",
    "coolant_c" to "Acqua motore", "oil_candidate_c" to "Olio motore",
    "radiator_candidate_c" to "Acqua uscita radiatore", "intake_c" to "Aria aspirata",
    "maf_g_s" to "Portata aria", "battery_v" to "Tensione batteria", "throttle_pct" to "Farfalla"
)

internal fun fallbackLabel(key: String) = defaultLabels[key] ?: key

internal fun Modifier.presetDescription(name: String, active: Boolean) = semantics {
    contentDescription = name
    selected = active
}

private data class Draft(val tile: Tile, val lower: String = tile.min.toString(), val upper: String = tile.max.toString()) {
    fun measurement(): Tile? {
        if (tile.format != TileFormat.Gauge) return tile
        val min = lower.trim().replace(',', '.').toDoubleOrNull()?.takeIf(Double::isFinite) ?: return null
        val max = upper.trim().replace(',', '.').toDoubleOrNull()?.takeIf(Double::isFinite) ?: return null
        if (min >= max || !(max - min).isFinite()) return null
        return tile.copy(min = min, max = max)
    }
}

@Composable
internal fun PresetEditor(
    initial: Preset?, fields: List<Field>, onCancel: () -> Unit, onSave: (Preset) -> Unit
) {
    var name by rememberSaveable(initial?.name) { mutableStateOf(initial?.name.orEmpty()) }
    var tiles by remember(initial) { mutableStateOf(initial?.tiles.orEmpty().map { Draft(it) }) }
    var showFields by remember { mutableStateOf(false) }
    val names = defaultLabels + fields.associate { it.key to it.label }
    val measurements = tiles.map(Draft::measurement)
    LazyColumn(Modifier.fillMaxWidth().padding(bottom = 8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
        item {
            Text(if (initial == null) "Nuovo preset" else "Modifica preset", style = MaterialTheme.typography.headlineSmall)
            OutlinedTextField(name, { name = it.take(40) }, label = { Text("Nome") }, singleLine = true,
                modifier = Modifier.fillMaxWidth())
            Row {
                TextButton(onClick = onCancel) { Text("Annulla") }
                Button(onClick = { onSave(Preset(name.trim(), measurements.filterNotNull())) },
                    enabled = name.isNotBlank() && tiles.isNotEmpty() && measurements.none { it == null }) { Text("Salva") }
            }
            Box {
                TextButton(onClick = { showFields = true }, enabled = names.keys.any { key -> tiles.none { it.tile.key == key } }) {
                    Text("Aggiungi misura")
                }
                DropdownMenu(expanded = showFields, onDismissRequest = { showFields = false }) {
                    names.entries.filter { (key, _) -> tiles.none { it.tile.key == key } }
                        .sortedBy { it.value }.forEach { (key, label) ->
                            DropdownMenuItem(text = { Text(label) }, onClick = {
                                tiles = tiles + Draft(Tile(key))
                                showFields = false
                            })
                        }
                }
            }
        }
        itemsIndexed(tiles, key = { _, draft -> draft.tile.key }) { index, draft ->
            fun change(next: Draft) { tiles = tiles.toMutableList().apply { set(index, next) } }
            fun move(destination: Int) {
                tiles = tiles.toMutableList().apply { add(destination, removeAt(index)) }
            }
            Card(Modifier.fillMaxWidth()) {
                Column(Modifier.padding(12.dp)) {
                    Text(names[draft.tile.key] ?: fallbackLabel(draft.tile.key), style = MaterialTheme.typography.titleMedium)
                    TileSelector(draft.tile.format) { change(draft.copy(tile = draft.tile.copy(format = it))) }
                    if (draft.tile.format == TileFormat.Gauge) {
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            OutlinedTextField(draft.lower, { change(draft.copy(lower = it)) },
                                modifier = Modifier.weight(1f), label = { Text("Minimo") }, singleLine = true,
                                keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Text))
                            OutlinedTextField(draft.upper, { change(draft.copy(upper = it)) },
                                modifier = Modifier.weight(1f), label = { Text("Massimo") }, singleLine = true,
                                keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Text))
                        }
                        if (measurements[index] == null)
                            Text("Inserisci un minimo inferiore al massimo", color = MaterialTheme.colorScheme.error)
                    }
                    Row {
                        TextButton(onClick = { move(index - 1) }, enabled = index > 0) { Text("Su") }
                        TextButton(onClick = { move(index + 1) }, enabled = index < tiles.lastIndex) { Text("Giù") }
                        TextButton(onClick = { tiles = tiles.filterIndexed { position, _ -> position != index } }) { Text("Rimuovi") }
                    }
                }
            }
        }
    }
}

@Composable
private fun TileSelector(format: TileFormat, select: (TileFormat) -> Unit) {
    var open by remember { mutableStateOf(false) }
    Box {
        TextButton(onClick = { open = true }) { Text(format.title + " ▾") }
        DropdownMenu(expanded = open, onDismissRequest = { open = false }) {
            TileFormat.entries.forEach { formatOption ->
                DropdownMenuItem(text = { Text(formatOption.title) }, onClick = { select(formatOption); open = false })
            }
        }
    }
}

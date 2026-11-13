"""Presentation adapters consume a page view, never serial or ECU commands."""
import json
from display_config import FIELDS


def page_view(page, index, count, values, fresh, gear):
    cells = []
    for key in page['fields']:
        label, unit, decimals, note = FIELDS[key]
        value = gear if key == 'gear' else values.get(key)
        # Unmapped LTFT must not become available through a coincidental field.
        if not fresh or key.startswith('ltft_'):
            value = None
        cells.append(dict(key=key, label=label, unit=unit, decimals=decimals,
                          note=note, value=value))
    return dict(id=page['id'], title=page['title'], layout=page['layout'],
                index=index + 1, count=count, fresh=fresh, cells=cells)


class ConsolePageRenderer:
    def render(self, view):
        lines = [view['title'] if view.get('overview') else f'Pagina {view["index"]}/{view["count"]} - {view["title"]}']
        def cell_text(cell, compact=False):
            number = cell['value']
            value = '--' if number is None else f'{number:.{cell["decimals"]}f}' + (f' {cell["unit"]}' if cell['unit'] else '')
            if compact:
                return f'{cell["label"]:<18} {value:>13}' + (' *' if cell['note'] else '  ')
            return f'  {cell["label"]:<17}{value:>20}' + (f'  {cell["note"]}' if cell['note'] else '')
        cells = [cell_text(cell, view['layout'] == 'grid') for cell in view['cells']]
        if view['layout'] == 'grid':
            for i in range(0, len(cells), 2):
                lines.append('  ' + ' | '.join(cells[i:i+2]))
            notes = {}
            for cell in view['cells']:
                if cell['note']:
                    notes.setdefault(cell['note'], []).append(cell['label'])
            for note, labels in notes.items():
                lines.append('  * ' + ', '.join(labels) + ': ' + note)
        else:
            lines.extend(cells)
        return '\n'.join(lines)


class JsonPageRenderer:
    def render(self, view):
        return json.dumps(view, ensure_ascii=False, allow_nan=False)

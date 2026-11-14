"""Create a self-contained, offline chart from a recorded MS42 CSV (no serial I/O)."""
import argparse
import csv
import hashlib
import json
import math
from pathlib import Path

from display_config import FIELDS
from ms42_recording import VALUE_FIELDS, decode_frame

ROOT = Path(__file__).resolve().parents[1]
GROUPS = [
    ('Giri motore', ['rpm']), ('Velocità', ['speed_kph']),
    ('Marcia stimata dal registratore PC · non validata', ['gear_estimated']),
    ('Temperature', ['coolant_c', 'intake_c', 'oil_candidate_c', 'radiator_candidate_c']),
    ('Tensione ECU', ['battery_v']), ('Portata aria', ['maf_g_s']),
    ('Correzioni carburazione STFT', ['stft_b1_pct', 'stft_b2_pct']),
    ('Pedale e farfalla', ['pedal_pct', 'throttle_pct']),
    ('Anticipo', ['ignition_deg']), ('Iniezione', ['injection_ms']),
    ('Carico', ['load_mg_stroke']), ('Minimo', ['idle_actuator_pct', 'idle_duty_pct']),
    ('Riscaldatori lambda', ['heater_pre_b1_pct', 'heater_pre_b2_pct', 'heater_post_b1_pct', 'heater_post_b2_pct']),
    ('Ventola · byte grezzo', ['fan_raw']),
]


def load_session(path):
    raw = (path / 'samples.csv').read_bytes()
    rows = list(csv.DictReader(raw.decode('utf-8-sig').splitlines()))
    if not rows:
        raise ValueError(f'Nessun campione in {path}')
    fields = []
    for key in (*VALUE_FIELDS, 'gear_estimated'):
        label, unit, decimals, note = FIELDS['gear' if key == 'gear_estimated' else key]
        if key == 'gear_estimated':
            note = 'stima PC non validata'
        fields.append(dict(key=key, label=label, unit={'C': '°C', 'deg': '°'}.get(unit, unit), decimals=decimals, note=note))
    start = float(rows[0]['elapsed_s'])
    samples = []
    for index, row in enumerate(rows):
        decoded = decode_frame(row['raw_hex'])
        values = {}
        for field in fields:
            key = field['key']
            value = float(row[key]) if row.get(key, '').strip() else None
            if value is not None and not math.isfinite(value):
                raise ValueError(f'Valore non finito: riga {index + 2}, {key}')
            if key in decoded and (value is None or not math.isclose(value, decoded[key], rel_tol=1e-8, abs_tol=1e-7)):
                raise ValueError(f'CSV diverso dal frame: riga {index + 2}, {key}')
            values[key] = value
        t = float(row['elapsed_s']) - start
        if not math.isfinite(t) or (samples and t <= samples[-1]['t']):
            raise ValueError('Timestamp PC non strettamente crescenti')
        samples.append(dict(t=t, utc=row['received_utc'], epoch=row['connection_epoch'], device=int(row['device_at_ms']), values=values,
                            elapsed_s=float(row['elapsed_s']), raw_hex=row['raw_hex'], gear_reason=row.get('gear_reason', '')))
    return dict(session=path.name, source=str(path / 'samples.csv'), sha256=hashlib.sha256(raw).hexdigest(), fields=fields,
                groups=GROUPS, samples=samples, metadata=json.loads((path / 'session.json').read_text(encoding='utf-8')))


def write_report(session, output=None):
    """Validate the recording, then atomically write an entirely offline HTML."""
    session = Path(session).resolve()
    data = load_session(session)
    output = Path(output) if output is not None else ROOT / 'logs/charts' / (session.name + '.html')
    template = Path(__file__).with_name('ms42_plot_template.html').read_text(encoding='utf-8')
    output.parent.mkdir(parents=True, exist_ok=True)
    temporary = output.with_suffix(output.suffix + '.tmp')
    try:
        temporary.write_text(template.replace('__DATA_JSON__', json.dumps(
            data, ensure_ascii=False, allow_nan=False).replace('<', '\\u003c')), encoding='utf-8')
        temporary.replace(output)
    finally:
        temporary.unlink(missing_ok=True)
    return dict(output=str(output.resolve()), samples=len(data['samples']), fields=len(data['fields']),
                duration_s=data['samples'][-1]['t'], sha256=data['sha256'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('session', nargs='?', type=Path, help='Cartella sessione; predefinita: ultima con campioni')
    parser.add_argument('--output', type=Path)
    parser.add_argument('--all', action='store_true', help='Genera un HTML per ogni sessione con campioni')
    args = parser.parse_args()
    if args.all:
        if args.output:
            parser.error('--output non si usa con --all')
        failed = False
        for csv_path in sorted((args.session or ROOT / 'logs/realtime').glob('*/samples.csv')):
            try:
                with csv_path.open(encoding='utf-8-sig') as stream:
                    if next(csv.DictReader(stream), None) is None:
                        continue
                print(json.dumps(write_report(csv_path.parent), ensure_ascii=False))
            except (OSError, ValueError, KeyError) as exc:
                print(f'Errore report {csv_path.parent}: {exc}')
                failed = True
        return 1 if failed else 0
    session = args.session
    if session is None:
        for candidate in sorted((ROOT / 'logs/realtime').glob('*/samples.csv'), reverse=True):
            with candidate.open(encoding='utf-8-sig') as stream:
                if next(csv.DictReader(stream), None):
                    session = candidate.parent
                    break
    if session is None:
        parser.error('Nessuna sessione con campioni disponibile')
    print(json.dumps(write_report(session, args.output), indent=2))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())

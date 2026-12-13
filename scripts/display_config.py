"""Single page/wiring configuration; also generates the MCU's immutable profile."""
import argparse
import hashlib
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_CONFIG = ROOT / 'config/display.json'
# key: label, unit, decimals, qualification. LTFT is deliberately unavailable.
FIELDS = {
    'rpm': ('Giri motore', 'rpm', 0, ''),
    'speed_kph': ('Velocita', 'km/h', 0, ''),
    'gear': ('Marcia stimata', '', 0, ''),
    'oil_candidate_c': ('Temperatura olio', 'C', 1, 'non validata'),
    'coolant_c': ('Acqua motore', 'C', 2, ''),
    'intake_c': ('Aria aspirata', 'C', 1, ''),
    'battery_v': ('Tensione ECU', 'V', 2, ''),
    'maf_g_s': ('Portata aria MAF', 'g/s', 3, ''),
    'stft_b1_pct': ('STFT B1', '%', 2, ''),
    'ltft_b1_pct': ('LTFT B1', '%', 2, 'non disponibile in MS42'),
    'stft_b2_pct': ('STFT B2', '%', 2, ''),
    'ltft_b2_pct': ('LTFT B2', '%', 2, 'non disponibile in MS42'),
    'radiator_candidate_c': ('Acqua uscita radiatore', 'C', 1, 'non validata'),
    'pedal_pct': ('Pedale', '%', 1, ''),
    'throttle_pct': ('Farfalla', '%', 1, ''),
    'ignition_deg': ('Anticipo', 'deg', 1, ''),
    'injection_ms': ('Iniezione', 'ms', 3, ''),
    'load_mg_stroke': ('Carico', 'mg/ciclo', 1, ''),
    'idle_actuator_pct': ('Attuatore minimo', '%', 2, ''),
    'idle_duty_pct': ('Duty minimo', '%', 2, ''),
    'heater_pre_b1_pct': ('Risc. pre B1', '%', 1, ''),
    'heater_pre_b2_pct': ('Risc. pre B2', '%', 1, ''),
    'heater_post_b1_pct': ('Risc. post B1', '%', 1, ''),
    'heater_post_b2_pct': ('Risc. post B2', '%', 1, ''),
    'fan_raw': ('Ventola richiesta', '', 0, 'stadio richiesto dal climatizzatore, valore grezzo'),
    'fan_request_pct': ('Ventola A/C', '%', 0, 'percentuale dello stadio richiesto dal climatizzatore (0-15)'),
}


def valid_pin(pin):
    # N16R8: exclude USB, strapping, memory, UART0 console and onboard RGB.
    return type(pin) is int and pin in {*range(1, 19), 21, *range(38, 43), 47} - {3}


def valid_segment_pin(segment, pin):
    # Owner wired segment e to GPIO3. S3 datasheet 3.4: JTAG selection only,
    # ignored with default EFUSE_STRAP_JTAG_SEL=0; not boot mode/flash voltage.
    # Explicit display-only exception; GPIO0/45/46 remain excluded.
    return valid_pin(pin) or (segment == 'e' and type(pin) is int and pin == 3)


def validate(config):
    def require(ok, message):
        if not ok:
            raise ValueError(message)
    required = {'schema', 'button', 'gear_digit', 'pages'}
    require(isinstance(config, dict) and required <= set(config) <= required | {'oled'},
            'Invalid display configuration keys')
    require(type(config['schema']) is int and config['schema'] == 1, 'Unsupported display schema')
    button, digit, pages = config['button'], config['gear_digit'], config['pages']
    button_keys = {'gpio', 'debounce_ms'}
    require(isinstance(button, dict) and button_keys <= set(button) <= button_keys | {'active_low'},
            'Invalid button configuration')
    require(type(button['gpio']) is int and (button['gpio'] == -1 or valid_pin(button['gpio'])),
            'button.gpio: use -1 or an available GPIO')
    require(type(button.get('active_low', True)) is bool, 'button.active_low: use true or false')
    require(type(button['debounce_ms']) is int and 10 <= button['debounce_ms'] <= 200,
            'button.debounce_ms: use 10..200')
    require(isinstance(digit, dict) and set(digit) == {'enabled', 'common', 'segments'}, 'Invalid digit configuration')
    require(type(digit['enabled']) is bool and digit['common'] in ('anode', 'cathode'), 'Invalid digit enable/polarity')
    require(isinstance(digit['segments'], dict) and set(digit['segments']) == set('abcdefg'), 'Specify segments a..g')
    pins = {}

    def reserve(key, pin):
        require(pin not in pins, f'{key}: GPIO{pin} already assigned to {pins.get(pin)}')
        pins[pin] = key

    if button['gpio'] >= 0:
        reserve('button.gpio', button['gpio'])
    if 'oled' in config:
        oled = config['oled']
        oled_keys = {'enabled', 'scl', 'sda'}
        require(isinstance(oled, dict) and oled_keys <= set(oled) <= oled_keys | {'address', 'rotate_ms'},
                'Invalid OLED configuration')
        require(type(oled['enabled']) is bool, 'oled.enabled: use true or false')
        address = oled.get('address', 0)
        require(type(address) is int and address in (0, 60, 61), 'oled.address: use 0 (auto), 60 or 61')
        rotate = oled.get('rotate_ms', 8000)
        require(type(rotate) is int and (rotate == 0 or 1000 <= rotate <= 600000),
                'oled.rotate_ms: use 0 or 1000..600000')
        for signal in ('scl', 'sda'):
            pin = oled[signal]
            # The verified N16R8 board has STRAP_JTAG_SEL=0. Allow GPIO3 for the wired SCL only.
            scl_jtag_pin = signal == 'scl' and type(pin) is int and pin == 3
            require(valid_pin(pin) or scl_jtag_pin or (not oled['enabled'] and type(pin) is int and pin == -1),
                    f'oled.{signal}: assign an available GPIO before enabling the OLED')
            if oled['enabled']:
                reserve(f'oled.{signal}', pin)
    for segment, pin in digit['segments'].items():
        key = f'gear_digit.segments.{segment}'
        require(type(pin) is int and (pin == -1 or valid_segment_pin(segment, pin)),
                f'{key}: use -1 or an available GPIO')
        if digit['enabled']:
            require(pin >= 0, f'{key}: assign a GPIO before enabling the digit')
            reserve(key, pin)
    require(isinstance(pages, list) and 1 <= len(pages) <= 16, 'Configure 1..16 pages')
    ids = set()
    for page in pages:
        require(isinstance(page, dict) and set(page) == {'id', 'title', 'layout', 'fields'}, 'Invalid page keys')
        require(isinstance(page['id'], str) and re.fullmatch(r'[a-z][a-z0-9_]{0,31}', page['id']) and page['id'] not in ids, 'Invalid/duplicate page id')
        ids.add(page['id'])
        require(isinstance(page['title'], str) and 1 <= len(page['title']) <= 60 and all(c.isprintable() for c in page['title']), 'Invalid page title')
        require(page['layout'] in ('rows', 'grid'), 'Layout must be rows or grid')
        require(isinstance(page['fields'], list) and 1 <= len(page['fields']) <= 8 and all(isinstance(key, str) and key in FIELDS for key in page['fields']), 'Unknown/empty page fields')
    return config


def load_config(path=DEFAULT_CONFIG):
    return validate(json.loads(Path(path).read_text(encoding='utf-8')))


def config_id(config):
    return hashlib.sha256(json.dumps(config, sort_keys=True, ensure_ascii=True).encode()).hexdigest()[:12]


def pages_id(config):
    return config_id(config['pages'])


def generate_header(config):
    # Reuse PC estimator constants, avoiding a second independent calibration.
    import ms42_gear as gear
    quote = lambda value: json.dumps(value, ensure_ascii=True)
    keys = list(FIELDS)
    pages = []
    for page in config['pages']:
        fields = ','.join(str(keys.index(key)) for key in page['fields'])
        pages.append('{' + f'{quote(page["id"])},{quote(page["title"])},{quote(page["layout"])},{{{fields}}},{len(page["fields"])}' + '}')
    metadata = ',\n'.join('{' + ','.join((quote(key), quote(label), quote(unit), str(decimals), quote(note))) + '}' for key, (label, unit, decimals, note) in FIELDS.items())
    digit = config['gear_digit']
    oled = config.get('oled', {'enabled': False, 'scl': -1, 'sda': -1})
    return '\n'.join([
        '// Generated by scripts/display_config.py; edit config/display.json instead.',
        '#pragma once', '#include <cstddef>', 'namespace DisplayConfig {',
        f'inline constexpr const char* id={quote(config_id(config))}, *pagesId={quote(pages_id(config))};',
        f'inline constexpr int buttonPin={config["button"]["gpio"]};',
        f'inline constexpr unsigned debounceMs={config["button"]["debounce_ms"]};',
        f'inline constexpr bool buttonActiveLow={str(config["button"].get("active_low", True)).lower()};',
        f'inline constexpr bool digitEnabled={str(digit["enabled"]).lower()}, commonAnode={str(digit["common"] == "anode").lower()};',
        'inline constexpr int segmentPins[]={' + ','.join(str(digit['segments'][s]) for s in 'abcdefg') + '};',
        f'inline constexpr bool oledEnabled={str(oled["enabled"]).lower()};',
        f'inline constexpr int oledScl={oled["scl"]}, oledSda={oled["sda"]};',
        f'inline constexpr unsigned oledAddress={oled.get("address", 0)}, oledRotateMs={oled.get("rotate_ms", 8000)};',
        'struct Field {const char *key,*label,*unit; unsigned decimals; const char* note;};',
        'enum class FieldId {' + ','.join(keys) + '};',
        'inline constexpr Field fields[]={' + metadata + '};',
        'struct Page {const char *id,*title,*layout; unsigned fields[8]; std::size_t count;};',
        'inline constexpr Page pages[]={' + ',\n'.join(pages) + '};',
        f'inline constexpr double circumferenceMm={gear.WHEEL_DIAMETERS_MM["17"] * gear.math.pi:.15g}, finalDrive={gear.DIFFERENTIAL_RATIO};',
        'inline constexpr double ratios[]={' + ','.join(map(str, gear.GEAR_RATIOS)) + '};',
        f'inline constexpr double tolerance={gear.RELATIVE_TOLERANCE};',
        f'inline constexpr double trackingTolerance={gear.TRACKING_TOLERANCE};',
        f'inline constexpr unsigned maxReacquireMs={round(gear.MAX_REACQUIRE_GAP_S * 1000)};',
        f'inline constexpr unsigned minRpm={gear.MIN_RPM}, minSpeed={gear.MIN_SPEED_KPH}, confirmations={gear.CONFIRM_SAMPLES};',
        f'inline constexpr double speedResolution={gear.SPEED_RESOLUTION_KPH}, maxAccelFraction={gear.MAX_ACCEL_RPM_FRACTION};',
        f'inline constexpr unsigned maxAccelHistoryMs={round(gear.MAX_ACCEL_HISTORY_S * 1000)};',
        f'inline constexpr double trackingMaxAccelFraction={gear.TRACKING_MAX_ACCEL_FRACTION};',
        f'inline constexpr double trackingMaxTotalAccelFraction={gear.TRACKING_MAX_TOTAL_ACCEL_FRACTION};',
        f'inline constexpr unsigned trackingMaxHistoryMs={round(gear.TRACKING_MAX_HISTORY_S * 1000)};',
        f'inline constexpr unsigned minSampleMs={int(gear.MIN_SAMPLE_STEP_S*1000)}, maxSampleMs={int(gear.MAX_SAMPLE_GAP_S*1000)};',
        '} // namespace DisplayConfig', '',
    ])


def write_header(config, path):
    path = Path(path)
    text = generate_header(config)
    if not path.exists() or path.read_text(encoding='utf-8') != text:
        path.write_text(text, encoding='utf-8')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--config', type=Path, default=DEFAULT_CONFIG)
    parser.add_argument('--header', type=Path)
    parser.add_argument('--move-page', nargs=2, metavar=('ID', 'POSITION'))
    args = parser.parse_args()
    try:
        config = load_config(args.config)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    if args.move_page:
        page_id, position = args.move_page
        position = int(position)
        if not 1 <= position <= len(config['pages']):
            parser.error('Position is one-based and must be within pages')
        page = next((p for p in config['pages'] if p['id'] == page_id), None)
        if page is None:
            parser.error('Unknown page ID')
        config['pages'].remove(page)
        config['pages'].insert(position - 1, page)
        args.config.write_text(json.dumps(config, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
    if args.header:
        write_header(config, args.header)
    print(f'Display config {config_id(config)}: ' + ', '.join(p['id'] for p in config['pages']))


if __name__ == '__main__':
    main()

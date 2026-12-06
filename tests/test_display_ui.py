import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from display_config import load_config, validate, generate_header, config_id, pages_id
from display_output import JsonPageRenderer
from ms42_dashboard import Dashboard


class DisplayTests(unittest.TestCase):
    def test_default_pages_and_forward_wrap(self):
        d = Dashboard()
        self.assertEqual([p['id'] for p in d.config['pages']], ['temperature', 'olio_marcia', 'carburazione', 'alimentazione'])
        for i in range(12):
            self.assertEqual(d.page_index, i % 4)
            d.next_page()

    def test_button_and_keyboard_share_mcu_page(self):
        d = Dashboard()
        class Port:
            def __init__(self): self.sent = []
            def write(self, data): self.sent.append(data); return len(data)
            def flush(self): pass
        port = Port()
        state = f'UI_STATE config={config_id(d.config)} page=carburazione index=3 count=4 gear=0'
        d.feed(state, 0)
        self.assertEqual(d.page_index, 2)
        d.next_page(port)
        self.assertEqual(port.sent, [b'n\n'])
        self.assertEqual(d.page_index, 2)  # Wait for authoritative MCU state.
        d.feed(state.replace('carburazione', 'alimentazione'), 0)
        self.assertEqual(d.page_index, 3)
        d.feed(state.replace('carburazione', 'temperature'), 0)
        self.assertEqual(d.page_index, 0)

    def test_mismatched_config_does_not_send_navigation(self):
        d = Dashboard()
        d.feed('UI_STATE config=old page=olio_marcia', 0)
        d.next_page(object())
        self.assertEqual(d.page_index, 0)
        self.assertIn('non sincronizzate', d.notice)

    def test_pc_mirrors_physical_digit_without_second_estimator(self):
        d = Dashboard()
        # Deliberately conflicting RPM/speed: current firmware is authoritative.
        for sample, gear in enumerate((0, 3, 0, 4), 1):
            d.feed(f'MS42_MONITOR state=running ready=yes samples={sample} data=fresh age_ms=0 gear={gear}', sample)
            d.feed('MS42_DATA rpm=2000 speed_kph=16', sample)
            self.assertEqual(d.gear_value, gear or None)
            self.assertIn('Marcia: ESP32', d.render(sample))
        self.assertNotRegex(d.render(7), r'Marcia stimata\s+4\b')
        for field in ('gear=6', 'gear=-1', 'gear=invalid', ''):
            d.feed(f'MS42_MONITOR state=running ready=yes samples=5 data=fresh age_ms=0 {field}', 8)
            d.feed('MS42_DATA rpm=2000 speed_kph=16', 8)
            self.assertIsNone(d.gear_value)
            self.assertTrue(d.gear_from_mcu)
        d.feed('USB_DISCONNECTED', 9)
        self.assertIsNone(d.gear_value)
        self.assertFalse(d.gear_from_mcu)

    def test_page_view_and_unavailable_ltft(self):
        d = Dashboard()
        d.feed('MS42_MONITOR state=running ready=yes samples=1 data=fresh age_ms=0', 0)
        d.feed('MS42_DATA stft_b1_pct=1.5 stft_b2_pct=-2 ltft_b1_pct=99 ltft_b2_pct=99', 0)
        d.page_index = 2
        view = d.view(0)
        self.assertEqual([c['value'] for c in view['cells']], [1.5, None, -2, None])
        self.assertIn('non disponibile', d.render(0))
        self.assertEqual(json.loads(JsonPageRenderer().render(view)), view)
        self.assertTrue(all(c['value'] is None for c in d.view(4)['cells']))

    def test_page_sync_matches_across_different_gpio_profiles(self):
        dashboard = Dashboard()
        wired = copy.deepcopy(dashboard.config)
        wired['button']['gpio'] = 1 if wired['button']['gpio'] != 1 else 2
        self.assertNotEqual(config_id(wired), config_id(dashboard.config))
        dashboard.feed(f'UI_STATE config={config_id(wired)} pages={pages_id(wired)} page=carburazione', 0)
        self.assertEqual(dashboard.page_index, 2)
        wired['pages'].reverse()
        dashboard.feed(f'UI_STATE config={config_id(wired)} pages={pages_id(wired)} page=temperature', 0)
        self.assertIn('diversa', dashboard.notice)
        self.assertEqual(dashboard.page_index, 2)

    @staticmethod
    def wired_config():
        config = load_config()
        config['button'] = dict(gpio=4, debounce_ms=35, active_low=True)
        config['oled'] = dict(enabled=True, scl=5, sda=6, address=60, rotate_ms=8000)
        config['gear_digit'] = dict(enabled=True, common='anode',
                                   segments=dict(a=13, b=14, c=10, d=9, e=8, f=12, g=11))
        return config

    def test_config_validation_rejects_bad_pins_and_pages(self):
        for group, key, value in [('button', 'gpio', 19), ('button', 'gpio', -1.0), ('button', 'debounce_ms', -1),
                                  ('button', 'active_low', 1), ('gear_digit', 'common', 'unknown'),
                                  ('oled', 'address', 62), ('oled', 'rotate_ms', 500)]:
            config = self.wired_config(); config[group][key] = value
            with self.assertRaises(ValueError): validate(config)
        for pin in (4, 13, 19, 43, 46, -1, 99):
            config = self.wired_config()
            config['gear_digit']['segments']['g'] = pin
            with self.assertRaises(ValueError): validate(config)
        for field, value in [('id', 'bad id'), ('layout', 'unknown'), ('fields', ['invented'])]:
            config = load_config(); config['pages'][0][field] = value
            with self.assertRaises(ValueError): validate(config)
        config = load_config(); config['pages'].append(copy.deepcopy(config['pages'][0]))
        with self.assertRaises(ValueError): validate(config)

    def test_unassigned_peripherals_and_optional_settings(self):
        config = self.wired_config()
        config['button']['gpio'] = -1
        config['oled'].update(enabled=False, sda=-1, scl=-1)
        config['gear_digit']['enabled'] = False
        config['gear_digit']['segments'] = dict.fromkeys('abcdefg', -1)
        validate(config)
        for peripheral in ('oled', 'gear_digit'):
            bad = copy.deepcopy(config)
            bad[peripheral]['enabled'] = True
            with self.assertRaisesRegex(ValueError, peripheral): validate(bad)
        del config['oled']
        del config['button']['active_low']
        validate(config)

    def test_all_peripherals_and_pin_conflicts(self):
        config = self.wired_config()
        config['button']['active_low'] = False
        config['oled']['rotate_ms'] = 0
        config['gear_digit']['common'] = 'cathode'
        validate(config)
        header = generate_header(config)
        for setting in ('buttonPin=4', 'buttonActiveLow=false', 'oledScl=5, oledSda=6',
                        'oledAddress=60, oledRotateMs=0', 'digitEnabled=true, commonAnode=false'):
            self.assertIn(setting, header)
        for conflict in ('button', 'digit', 'oled'):
            candidate = copy.deepcopy(config)
            if conflict == 'button':
                candidate['button']['gpio'] = 5
            elif conflict == 'digit':
                candidate['gear_digit']['enabled'] = True
                candidate['gear_digit']['segments']['e'] = 6
            else:
                candidate['oled']['sda'] = 5
            with self.assertRaisesRegex(ValueError, 'already assigned'): validate(candidate)

    def test_optional_digit_wiring(self):
        config = self.wired_config()
        for segment in 'abcdefg':
            candidate = copy.deepcopy(config)
            candidate['gear_digit']['segments'][segment] = 3
            if segment == 'e':
                validate(candidate)
            else:
                with self.assertRaises(ValueError): validate(candidate)
        config['gear_digit']['segments']['e'] = 46
        with self.assertRaises(ValueError): validate(config)

    def test_gpio3_oled_clock_is_allowed_and_exclusive(self):
        config = self.wired_config()
        config['oled']['scl'] = 3
        self.assertIn('oledScl=3, oledSda=6', generate_header(validate(config)))
        conflict = copy.deepcopy(config)
        conflict['gear_digit']['segments']['e'] = 3
        with self.assertRaisesRegex(ValueError, 'already assigned'):
            validate(conflict)
        config['oled'].update(scl=5, sda=3)
        with self.assertRaisesRegex(ValueError, r'oled\.sda'):
            validate(config)

    def test_generated_profile_is_current(self):
        self.assertEqual((ROOT / 'include/display_config_generated.h').read_text(), generate_header(load_config()))

    def test_overview_stays_fixed_while_button_changes_selected_page(self):
        d = Dashboard()
        d.feed('MS42_MONITOR state=running ready=yes samples=1 data=fresh age_ms=0 gear=3', 0)
        d.feed('MS42_DATA rpm=2000 speed_kph=42 battery_v=13.7 oil_candidate_c=65 intake_c=25 coolant_c=85', 0)
        d.feed('MS42_DATA pedal_pct=12.5 throttle_pct=15 injection_ms=2.4 heater_post_b2_pct=20 fan_raw=7', 0)
        original = d.overview(0)
        self.assertEqual(len(original['cells']), 25)  # 22 decoded values + gear + 2 unavailable LTFT.
        for i, page in enumerate(d.config['pages']):
            d.feed(f'UI_STATE config={config_id(d.config)} page={page["id"]}', 0)
            self.assertEqual(d.page_index, i)
            self.assertEqual(d.overview(0), original)
            screen = d.render(0)
            self.assertIn('RIEPILOGO GENERALE', screen)
            self.assertIn('PAGINA SELEZIONATA', screen)
            for text in ('2000 rpm', '13.70 V', '12.5 %', '2.400 ms'):
                self.assertIn(text, screen)
        d.feed('MS42_MONITOR state=running ready=yes samples=2 data=fresh age_ms=0 gear=0', 1)
        d.feed('MS42_DATA rpm=1800 speed_kph=40', 1)
        cells = {cell['key']: cell['value'] for cell in d.overview(1)['cells']}
        self.assertIsNone(cells['injection_ms'])  # Never reuse old fields in a new sample.
        self.assertIsNone(cells['gear'])
        self.assertTrue(all(c['value'] is None for c in d.overview(5)['cells']))

    def test_reorder_command_and_custom_layout(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'pages.json'
            path.write_text(json.dumps(load_config()))
            result = subprocess.run([sys.executable, str(ROOT / 'scripts/display_config.py'), '--config', str(path), '--move-page', 'alimentazione', '1'], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            config = load_config(path)
            self.assertEqual(config['pages'][0]['id'], 'alimentazione')
            config['pages'][0]['layout'] = 'grid'
            d = Dashboard(config)
            self.assertEqual(d.view(0)['layout'], 'grid')


if __name__ == '__main__':
    unittest.main()

import csv
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from ms42_gear import GearEstimator, WHEEL_DIAMETERS_MM, GEAR_RATIOS, DIFFERENTIAL_RATIO
from ms42_dashboard import Dashboard
from ms42_recording import RealtimeLog

# Nominal road speeds at 2000 rpm, rounded to the ECU's whole km/h.
SPEEDS = {1: 16, 2: 28, 3: 42, 4: 57, 5: 69}


def feed(dashboard, sample, speed, now, rpm=2000):
    dashboard.feed(f'MS42_MONITOR state=running ready=yes samples={sample} data=fresh age_ms=0', now)
    dashboard.feed(f'MS42_DATA rpm={rpm} speed_kph={speed}', now)


def frame(sample, speed):
    raw = bytearray(38)
    raw[:3] = bytes((0x12, 38, 0xa0))
    raw[3:5] = (2000).to_bytes(2, 'big')
    raw[5] = speed
    for value in raw[:-1]:
        raw[-1] ^= value
    return f'MS42_FRAME status=positive_frame_layout_unverified at={sample * 1000} raw={raw.hex()}\n'.encode()


class GearTests(unittest.TestCase):
    def test_all_forward_gears_with_speed_quantization_and_rpm_noise(self):
        for gear, speed in SPEEDS.items():
            estimator = GearEstimator()
            self.assertIsNone(estimator.update(1980, speed, 1, 0))
            self.assertEqual(estimator.update(2020, speed, 2, 1), gear)

    def test_repeated_sample_does_not_confirm(self):
        estimator = GearEstimator()
        for time in (0, 1, 2, 3):
            self.assertIsNone(estimator.update(2000, 41, 1, time))

    def test_shift_sequence_hides_previous_gear_until_confirmed(self):
        estimator = GearEstimator()
        sample = 0
        for gear in (1, 2, 3, 4, 5, 4, 3, 2, 1):
            sample += 1
            self.assertIsNone(estimator.update(2000, SPEEDS[gear], sample, sample))
            sample += 1
            self.assertEqual(estimator.update(2000, SPEEDS[gear], sample, sample), gear)

    def test_invalid_values_clear_a_confirmed_gear(self):
        for rpm, speed in ((0, 41), (500, 41), (2000, 0), (2000, 4),
                           (-2000, 41), (2000, -41),
                           (float('nan'), 41), (2000, float('inf')), (None, 41)):
            estimator = GearEstimator()
            estimator.update(2000, 41, 1, 0)
            self.assertEqual(estimator.update(2000, 41, 2, 1), 3)
            self.assertIsNone(estimator.update(rpm, speed, 3, 2))
            self.assertIsNone(estimator.update(2000, 41, 4, 3))

    def test_tracking_margin_cannot_acquire_a_gear(self):
        estimator = GearEstimator()
        for i in range(4):
            self.assertIsNone(estimator.update(2000, 38, i, i))
        self.assertIsNone(estimator.update(2000, 42, 4, 4))
        self.assertEqual(estimator.update(2000, 42, 5, 5), 3)
        self.assertEqual(estimator.update(2000, 38, 6, 6), 3)
        self.assertEqual(estimator.reason, 'tracking')
        self.assertIsNone(estimator.update(2000, 52, 7, 7))
        self.assertIsNone(estimator.update(2000, 52, 8, 8))  # Cannot acquire 4 via wider band.

    def test_one_blank_sample_is_recovered_without_filling_the_blank(self):
        estimator = GearEstimator()
        estimator.update(2000, 42, 1, 0)
        self.assertEqual(estimator.update(2000, 42, 2, 1), 3)
        self.assertIsNone(estimator.update(2000, 50, 3, 2))
        self.assertIsNone(estimator.update(2000, 50, 3, 2.5))  # Repetition is not another sample.
        self.assertEqual(estimator.update(2000, 42, 4, 3), 3)
        self.assertEqual(estimator.reason, 'reacquired')

    def test_two_blanks_or_expired_memory_require_two_new_confirmations(self):
        for two_blanks in (False, True):
            estimator = GearEstimator()
            estimator.update(2000, 42, 1, 0)
            estimator.update(2000, 42, 2, 1)
            self.assertIsNone(estimator.update(2000, 50, 3, 2))
            if two_blanks:
                self.assertIsNone(estimator.update(2000, 50, 4, 3))
            self.assertIsNone(estimator.update(2000, 42, 5, 4))
            self.assertEqual(estimator.update(2000, 42, 6, 5), 3)

    def test_tracking_never_resolves_ambiguous_fourth_fifth_from_memory(self):
        estimator = GearEstimator()
        estimator.update(2000, 57, 1, 0)
        self.assertEqual(estimator.update(2000, 57, 2, 1), 4)
        self.assertIsNone(estimator.update(2000, 63, 3, 2))
        self.assertEqual(estimator.reason, 'ambiguous')
        self.assertIsNone(estimator.update(2000, 57, 4, 3))
        self.assertEqual(estimator.update(2000, 57, 5, 4), 4)

    def test_independent_synthetic_acceleration_and_release_all_gears(self):
        # Known ground truth under a specified model, separate from road data.
        # 490 samples: all five gears, quantized speed, zero/one-sample delay.
        rpms = [1000]*3 + list(range(1100, 3001, 100)) + [3000]*3 + list(range(2900, 999, -100)) + [1000]*3
        for gear, ratio in enumerate(GEAR_RATIOS, 1):
            for delay in (0, 1):
                estimator = GearEstimator()
                shown = 0
                for i, rpm in enumerate(rpms):
                    speed = round(rpms[max(0, i-delay)] * 60 * estimator.circumference_mm /
                                  (ratio * DIFFERENTIAL_RATIO * 1e6))
                    actual = estimator.update(rpm, speed, i, i)
                    if actual is not None:
                        self.assertEqual(actual, gear, (gear, delay, i, rpm, speed))
                        shown += 1
                self.assertGreater(shown, len(rpms) * .8)

    def test_gap_wrap_or_too_fast_sample_requires_new_confirmation(self):
        for time in (10, -100, 1, 1.1):
            estimator = GearEstimator()
            estimator.update(2000, 41, 1, 0)
            estimator.update(2000, 41, 2, 1)
            self.assertIsNone(estimator.update(2000, 41, 3, time))
            self.assertEqual(estimator.update(2000, 41, 4, time + 1), 3)

    def test_tolerance_rejects_between_fourth_and_fifth(self):
        estimator = GearEstimator()
        for sample, speed in enumerate((62, 63, 64), 1):
            self.assertIsNone(estimator.update(2000, speed, sample, sample))
        self.assertEqual(estimator.reason, 'ratio_mismatch')

    def test_first_at_low_speed_and_real_quantized_cruise(self):
        for rpm, speed in ((735, 6), (2000, 15)):
            estimator = GearEstimator()
            self.assertIsNone(estimator.update(rpm, speed, 1, 0))
            self.assertEqual(estimator.update(rpm, speed, 2, 1), 1)
            self.assertIsNone(estimator.update(rpm, 4, 3, 2))

    def test_road_acceleration_excerpt_and_release(self):
        # Real 13-Nov frames 20:22:02..07 UTC. '2' is a software regression
        # expectation from the ratio, NOT an independently annotated road gear.
        estimator = GearEstimator()
        points = [(1381, 16), (1617, 17), (1846, 21),
                  (2073, 24), (2306, 27), (2525, 29)]
        actual = [estimator.update(rpm, speed, i, i) for i, (rpm, speed) in enumerate(points)]
        self.assertEqual(actual, [None, None, 2, 2, 2, 2])
        self.assertIsNone(estimator.update(1593, 33, 6, 6))
        self.assertEqual(estimator.update(1656, 33, 7, 7), 3)

    def test_acceleration_history_is_bounded_and_ambiguity_is_rejected(self):
        for next_time, rpm, speed in ((3, 2306, 27), (.1, 2306, 27),
                                      (1, 2600, 27), (1, 2306, 22)):
            estimator = GearEstimator()
            estimator.update(2073, 24, 1, 0)
            self.assertIsNone(estimator.update(rpm, speed, 2, next_time))
            self.assertEqual(estimator.reason, 'ratio_mismatch')
        estimator = GearEstimator()
        estimator.update(2000, 68, 1, 0)
        self.assertIsNone(estimator.update(2300, 68, 2, 1))
        self.assertEqual(estimator.reason, 'ambiguous')

    def test_invalid_data_and_reset_discard_acceleration_history(self):
        for invalid in ((0, 0), (float('nan'), 24)):
            estimator = GearEstimator()
            estimator.update(2073, 24, 1, 0)
            estimator.update(*invalid, 2, .5)
            self.assertIsNone(estimator.update(2306, 27, 3, 1))
            self.assertEqual(estimator.reason, 'ratio_mismatch')
        estimator.reset()
        self.assertIsNone(estimator.update(2306, 27, 4, 2))
        self.assertEqual(estimator.reason, 'ratio_mismatch')

    def test_fast_acceleration_retains_only_confirmed_gear(self):
        e = GearEstimator()
        self.assertIsNone(e.update(2000, 16, 0, 0))
        self.assertEqual(e.update(2000, 16, 1, 1), 1)
        self.assertEqual(e.update(2600, 17, 2, 2), 1)
        self.assertEqual(e.reason, 'tracking_acceleration')
        self.assertIsNone(e.update(1300, 18, 3, 3))  # Changed ratio still needs confirmation.
        self.assertEqual(e.update(1300, 18, 4, 4), 2)
        e.reset()
        self.assertIsNone(e.update(2000, 16, 0, 0))
        self.assertIsNone(e.update(2600, 17, 1, 1))  # No confirmed gear: cannot use wider history.

    def test_two_sample_history_recovers_road_second_without_inventing_new_gear(self):
        # Nov-14 ratio-based regression, not independently labelled ground truth.
        e = GearEstimator()
        for i, (rpm, speed, expected) in enumerate([(1200,16,None), (1266,16,2), (1433,16,2), (1680,17,2)]):
            self.assertEqual(e.update(rpm, speed, i, i), expected)
        self.assertEqual(e.reason, 'tracking_acceleration')

    def test_fast_tracking_rejects_flat_speed_rpm_jumps_and_invalid_history(self):
        for rpm, speed, when in [(2600,16,2), (2600,15,2), (2800,17,2), (2600,17,4), (2600,17,1.1)]:
            e = GearEstimator()
            e.update(2000,16,0,0)
            e.update(2000,16,1,1)
            self.assertIsNone(e.update(rpm,speed,2,when))
        e = GearEstimator()
        e.update(2000,16,0,0)
        e.update(2000,16,1,1)
        e.update(0,0,2,1.5)
        self.assertIsNone(e.update(2600,17,3,2))
        e.reset()
        self.assertIsNone(e.update(2600,17,4,3))

    def test_two_sample_history_requires_two_confirmed_points_and_time_bound(self):
        for times in [(0,1,2), (0,1.4,2.8)]:
            e = GearEstimator()
            if times == (0,1,2):
                points = [(1266,16), (1433,16), (1680,17)]  # Only last point confirmed.
            else:
                e.update(1200,16,99,-1)
                points = [(1266,16), (1433,16), (1680,17)]
            for i, ((rpm,speed),when) in enumerate(zip(points,times)):
                result=e.update(rpm,speed,i,when)
            self.assertIsNone(result)

    def test_fast_acceleration_history_repetition_does_not_extend_anchor(self):
        e = GearEstimator()
        e.update(1200,16,0,0)
        e.update(1266,16,1,1)
        e.update(1433,16,2,2)
        self.assertEqual(e.update(1433,16,2,2.8),2)
        self.assertEqual(e.update(1680,17,3,3),2)

    def test_rapid_acceleration_with_delay_never_claims_lower_gear_in_model(self):
        # Independent known-gear model, including ambiguous 4th/5th. Unknown is
        # allowed; correct availability is not a statement about road accuracy.
        for gear,ratio in enumerate(GEAR_RATIOS,1):
            for rate in (.10,.20,.30,.34):
                for lag in (0,.5,1):
                    e=GearEstimator()
                    rpms=[1500]*3+[1500*(1+rate)**i for i in range(1,4)]
                    rpms += [rpms[-1]]*3
                    for i,rpm in enumerate(rpms):
                        delayed=(1-lag)*rpm+lag*rpms[max(0,i-1)]
                        speed=round(delayed*60*e.circumference_mm/(ratio*DIFFERENTIAL_RATIO*1e6))
                        actual=e.update(rpm,speed,i,i)
                        self.assertIn(actual,(None,gear),(gear,rate,lag,i,rpm,speed))

    def test_both_wheel_diameters_are_preserved_and_seventeen_is_default(self):
        estimator = GearEstimator()
        self.assertEqual(estimator.wheel_diameter_mm, 634.3)
        self.assertAlmostEqual(estimator.circumference_mm, 1992.71222, places=4)
        alternative = GearEstimator(WHEEL_DIAMETERS_MM['16'])
        self.assertEqual(alternative.wheel_diameter_mm, 631.9)
        self.assertLess(alternative.circumference_mm, estimator.circumference_mm)

    def test_dashboard_requires_distinct_coherent_samples(self):
        dashboard = Dashboard()
        feed(dashboard, 1, 41, 0)
        feed(dashboard, 1, 41, 1)
        self.assertIsNone(dashboard.gear_value)
        feed(dashboard, 2, 41, 2)
        self.assertEqual(dashboard.gear_value, 3)
        dashboard.page_index = 1
        self.assertRegex(dashboard.render(2), r'Marcia stimata\s+3\b')
        dashboard.feed('MS42_MONITOR state=running ready=yes samples=3 data=fresh age_ms=0', 3)
        self.assertIsNone(dashboard.gear_value)
        dashboard.feed('MS42_DATA rpm=2000', 3)
        dashboard.feed('MS42_DATA speed_kph=41', 3)
        self.assertIsNone(dashboard.gear_value)

    def test_dashboard_hides_expired_gear_and_reconfirms_after_gap_or_disconnect(self):
        for event in ('USB_DISCONNECTED', 'USB_CONNECTED', 'FTDI_CONFIGURING',
                      'MS42_MONITOR state=fault ready=no samples=2 data=disconnected_or_error age_ms=0'):
            dashboard = Dashboard()
            dashboard.page_index = 1
            feed(dashboard, 1, 41, 0)
            feed(dashboard, 2, 41, 1)
            self.assertIsNone(next(c['value'] for c in dashboard.view(4)['cells'] if c['key'] == 'gear'))
            dashboard.feed(event, 4)
            feed(dashboard, 3, 41, 5)
            self.assertIsNone(dashboard.gear_value)
            feed(dashboard, 4, 41, 6)
            self.assertEqual(dashboard.gear_value, 3)
        dashboard = Dashboard()
        feed(dashboard, 1, 41, 0)
        feed(dashboard, 2, 41, 1)
        feed(dashboard, 3, 41, 10)
        self.assertIsNone(dashboard.gear_value)

    def test_csv_stores_estimate_reason_and_configuration(self):
        with tempfile.TemporaryDirectory() as directory:
            log = RealtimeLog(directory)
            try:
                log.receive(frame(1, 41) + frame(2, 41) + frame(2, 41))
                log.receive(frame(3, 58) + frame(4, 58))
                log.receive(b'USB_DISCONNECTED\nUSB_CONNECTED\n' + frame(1, 58))
            finally:
                log.close()
            with (log.directory / 'samples.csv').open(newline='') as stream:
                rows = list(csv.DictReader(stream))
            self.assertEqual([row['gear_estimated'] for row in rows], ['', '3', '', '4', ''])
            self.assertEqual(rows[0]['gear_reason'], 'stabilizing')
            metadata = json.loads((log.directory / 'session.json').read_text())
            self.assertEqual(metadata['schema'], 2)
            self.assertEqual(metadata['gear_estimation']['wheel_diameter_mm'], 634.3)
            self.assertEqual(metadata['gear_estimation']['gearbox'], 'Getrag S5D 250G')
            self.assertEqual(metadata['gear_estimation']['reverse_ratio_reference'], 4.04)

    def test_real_stationary_log_never_claims_a_gear(self):
        dashboard = Dashboard()
        now = 0
        fixture = Path(__file__).parent / 'fixtures/ms42-realtime-console.txt'
        for line in fixture.read_text().splitlines():
            if line.startswith('MS42_MONITOR '):
                now += 1
            dashboard.feed(line, now)
            self.assertIsNone(dashboard.gear_value)


if __name__ == '__main__':
    unittest.main()

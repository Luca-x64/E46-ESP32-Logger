"""Causal gear estimate from validated RPM/speed samples; no vehicle I/O."""
import math

# Wheels/final drive: Photo/e46-rapporti-cambio-differenziale-ruote-16-17.jpg.
# Gearbox identified by owner: Getrag S5D 250G, M52TUB20 / MS42, 150 PS.
# Nominal ratios: Bentley E46 manual, section 230-1; BRSCC Tech File p. 28.
# Source links and original rounded photo values: docs/APPUNTI_HARDWARE.md.
WHEEL_DIAMETERS_MM = {'17': 634.3, '16': 631.9}
DIFFERENTIAL_RATIO = 3.45
GEAR_RATIOS = (4.23, 2.52, 1.66, 1.22, 1.0)
REVERSE_RATIO_REFERENCE = 4.04  # Reference only: unsigned speed cannot identify R.
MIN_SPEED_KPH = 5
MIN_RPM = 600
RELATIVE_TOLERANCE = .06
CONFIRM_SAMPLES = 2
MIN_SAMPLE_STEP_S = .5
MAX_SAMPLE_GAP_S = 2.5
SPEED_RESOLUTION_KPH = 1.0
# Road replay suggests delayed speed during acceleration; this is an uncertainty
# window, not a calibrated ECU delay. Never extrapolate speed or change gearing.
MAX_ACCEL_HISTORY_S = 1.5
MAX_ACCEL_RPM_FRACTION = .20
# Hysteresis applies only to a previously confirmed gear. Never acquire a new
# gear with this wider band. One rejected sample may be bridged, but stays blank.
TRACKING_TOLERANCE = .10
MAX_REACQUIRE_GAP_S = 2.5
# Extra history is only a fallback for an already displayed gear while road
# speed increases. These are uncertainty bounds, not a measured ECU latency.
TRACKING_MAX_ACCEL_FRACTION = .35
TRACKING_MAX_TOTAL_ACCEL_FRACTION = .50
TRACKING_MAX_HISTORY_S = 2.5


class GearEstimator:
    def __init__(self, wheel_diameter_mm=WHEEL_DIAMETERS_MM['17']):
        if not math.isfinite(wheel_diameter_mm) or wheel_diameter_mm <= 0:
            raise ValueError('Wheel diameter must be positive and finite')
        self.wheel_diameter_mm = wheel_diameter_mm
        self.circumference_mm = math.pi * wheel_diameter_mm
        self.reset()

    def configuration(self):
        return dict(wheel_diameter_mm=self.wheel_diameter_mm,
                    gearbox='Getrag S5D 250G',
                    reverse_ratio_reference=REVERSE_RATIO_REFERENCE,
                    circumference_mm=self.circumference_mm,
                    differential_ratio=DIFFERENTIAL_RATIO, gear_ratios=GEAR_RATIOS,
                    min_speed_kph=MIN_SPEED_KPH, min_rpm=MIN_RPM,
                    relative_tolerance=RELATIVE_TOLERANCE,
                    confirm_samples=CONFIRM_SAMPLES,
                    min_sample_step_s=MIN_SAMPLE_STEP_S, max_sample_gap_s=MAX_SAMPLE_GAP_S,
                    algorithm='acceleration_tracking_v4',
                    speed_resolution_kph=SPEED_RESOLUTION_KPH,
                    max_accel_history_s=MAX_ACCEL_HISTORY_S,
                    max_accel_rpm_fraction=MAX_ACCEL_RPM_FRACTION,
                    tracking_tolerance=TRACKING_TOLERANCE,
                    max_reacquire_gap_s=MAX_REACQUIRE_GAP_S,
                    tracking_max_accel_fraction=TRACKING_MAX_ACCEL_FRACTION,
                    tracking_max_total_accel_fraction=TRACKING_MAX_TOTAL_ACCEL_FRACTION,
                    tracking_max_history_s=TRACKING_MAX_HISTORY_S,
                    interpretation='estimated_unvalidated; cannot identify neutral, clutch or reverse')

    def reset(self):
        self.last_id = self.last_time = None
        self.gear = self.candidate = None
        self.count = 0
        self.reason = 'unavailable'
        self.previous = self.older = None
        self._clear_tracking()

    def _clear_tracking(self):
        self.tracked = self.accepted_at = None
        self.misses = 0

    def update(self, rpm, speed_kph, sample_id, sample_time):
        # Repeated console output of a single sample is not confirmation.
        if sample_id == self.last_id:
            return self.gear
        previous_time = self.last_time
        previous = self.previous
        older = self.older
        previous_gear = self.gear
        self.older = (*previous, previous_gear) if previous is not None else None
        self.previous = None
        self.last_id, self.last_time = sample_id, sample_time
        self.gear = None
        if not all(isinstance(v, (int, float)) and math.isfinite(v)
                   for v in (rpm, speed_kph, sample_time)):
            self.candidate, self.count, self.reason = None, 0, 'invalid_data'
            self.last_time = None
            self._clear_tracking()
            return None
        if previous_time is not None and not MIN_SAMPLE_STEP_S <= sample_time - previous_time <= MAX_SAMPLE_GAP_S:
            self.candidate, self.count = None, 0
            self._clear_tracking()
        if self.accepted_at is not None and sample_time - self.accepted_at > MAX_REACQUIRE_GAP_S:
            self._clear_tracking()
        if speed_kph < MIN_SPEED_KPH or rpm < MIN_RPM:
            self.candidate, self.count, self.reason = None, 0, 'low_speed_or_rpm'
            self._clear_tracking()
            return None
        self.previous = (rpm, speed_kph, sample_time)
        low_rpm = rpm
        if previous is not None:
            old_rpm, old_speed, old_time = previous
            if (MIN_SAMPLE_STEP_S <= sample_time - old_time <= MAX_ACCEL_HISTORY_S
                    and old_rpm <= rpm <= old_rpm * (1 + MAX_ACCEL_RPM_FRACTION)
                    and speed_kph >= old_speed - SPEED_RESOLUTION_KPH):
                low_rpm = old_rpm
        # Whole-km/h speed needs an absolute error allowance at low road speed.
        # Match the entire possible RPM interval: ambiguity must stay unknown.
        speed_per_rpm = 60 * self.circumference_mm / (DIFFERENTIAL_RATIO * 1_000_000)
        allowance = RELATIVE_TOLERANCE * speed_kph + SPEED_RESOLUTION_KPH
        matches = [gear for gear, ratio in enumerate(GEAR_RATIOS, 1)
                   if low_rpm * speed_per_rpm / ratio <= speed_kph + allowance
                   and rpm * speed_per_rpm / ratio >= speed_kph - allowance]
        # A rapid RPM rise with delayed speed can mimic a lower gear. Use
        # the larger interval ONLY as an ambiguity veto, never for acquisition.
        if previous is not None:
            old_rpm, old_speed, old_time = previous
            if (MIN_SAMPLE_STEP_S <= sample_time - old_time <= MAX_ACCEL_HISTORY_S
                    and old_rpm * (1 + MAX_ACCEL_RPM_FRACTION) < rpm <= old_rpm * (1 + TRACKING_MAX_ACCEL_FRACTION)
                    and speed_kph >= old_speed):
                rapid_matches = [gear for gear, ratio in enumerate(GEAR_RATIOS, 1)
                                 if old_rpm * speed_per_rpm / ratio <= speed_kph + allowance
                                 and rpm * speed_per_rpm / ratio >= speed_kph - allowance]
                if len(rapid_matches) > 1:
                    matches = rapid_matches
        if len(matches) > 1 or (matches and matches[0] != self.tracked):
            self._clear_tracking()
        if self.tracked is not None:
            tracking_allowance = TRACKING_TOLERANCE * speed_kph + SPEED_RESOLUTION_KPH
            tracking_matches = [gear for gear, ratio in enumerate(GEAR_RATIOS, 1)
                                if low_rpm * speed_per_rpm / ratio <= speed_kph + tracking_allowance
                                and rpm * speed_per_rpm / ratio >= speed_kph - tracking_allowance]
            if len(tracking_matches) > 1:
                # Wider bands must never resolve an ambiguous 4th/5th using memory.
                self._clear_tracking()
                self.candidate, self.count, self.reason = None, 0, 'ambiguous'
                return None
            if tracking_matches == [self.tracked]:
                self.gear = self.candidate = self.tracked
                self.count = CONFIRM_SAMPLES
                self.reason = 'reacquired' if self.misses else ('estimated' if matches else 'tracking')
                self.accepted_at, self.misses = sample_time, 0
                return self.gear
            # Preserve the original acceptance/ambiguity rules above. Extend
            # history only if they cannot match ANY gear, never to choose among
            # ambiguous gears or acquire a different gear.
            tracking_low_rpm = low_rpm
            if previous is not None and previous_gear == self.tracked:
                old_rpm, old_speed, old_time = previous
                if (MIN_SAMPLE_STEP_S <= sample_time - old_time <= MAX_ACCEL_HISTORY_S
                        and old_rpm < rpm <= old_rpm * (1 + TRACKING_MAX_ACCEL_FRACTION)
                        and speed_kph > old_speed):
                    tracking_low_rpm = min(tracking_low_rpm, old_rpm)
                    if older is not None:
                        anchor_rpm, anchor_speed, anchor_time, anchor_gear = older
                        if (anchor_gear == self.tracked
                                and anchor_rpm < old_rpm <= anchor_rpm * (1 + TRACKING_MAX_ACCEL_FRACTION)
                                and anchor_speed <= old_speed
                                and MIN_SAMPLE_STEP_S <= old_time - anchor_time <= MAX_ACCEL_HISTORY_S
                                and sample_time - anchor_time <= TRACKING_MAX_HISTORY_S
                                and rpm <= anchor_rpm * (1 + TRACKING_MAX_TOTAL_ACCEL_FRACTION)):
                            tracking_low_rpm = min(tracking_low_rpm, anchor_rpm)
            if not tracking_matches and tracking_low_rpm < low_rpm:
                accel_matches = [gear for gear, ratio in enumerate(GEAR_RATIOS, 1)
                                 if tracking_low_rpm * speed_per_rpm / ratio <= speed_kph + tracking_allowance
                                 and rpm * speed_per_rpm / ratio >= speed_kph - tracking_allowance]
                if accel_matches == [self.tracked]:
                    self.gear = self.candidate = self.tracked
                    self.count, self.reason = CONFIRM_SAMPLES, 'tracking_acceleration'
                    self.accepted_at, self.misses = sample_time, 0
                    return self.gear
        if len(matches) != 1:
            self.candidate, self.count = None, 0
            self.reason = 'ambiguous' if matches else 'ratio_mismatch'
            self.misses += 1
            if self.misses > 1:
                self._clear_tracking()
            return None
        candidate = matches[0]
        self.count = min(CONFIRM_SAMPLES, self.count + 1) if candidate == self.candidate else 1
        self.candidate = candidate
        self.reason = 'stabilizing'
        if self.count >= CONFIRM_SAMPLES:
            self.gear, self.reason = candidate, 'estimated'
            self.tracked, self.accepted_at, self.misses = candidate, sample_time, 0
        return self.gear

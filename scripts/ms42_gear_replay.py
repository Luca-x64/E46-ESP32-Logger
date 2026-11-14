"""Offline audit of archived HTML: recorded data stays unchanged; no serial I/O.

The baseline is loaded from this repository's trusted Git history. Run after
host tests/build; --cpp points to display_ui_tests[.exe]. No dependencies beyond
Python and Git are required. Coverage is NOT gear accuracy on unlabelled logs.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import subprocess
import types

from ms42_gear import GearEstimator, GEAR_RATIOS, DIFFERENTIAL_RATIO
from ms42_recording import decode_frame

ROOT = Path(__file__).resolve().parents[1]


def python_replay(estimator_type, points):
    estimator = estimator_type()
    result = []
    for i, (at, rpm, speed) in enumerate(points):
        result.append(estimator.update(rpm, speed, i, at / 1000))
    return result


def cpp_replay(executable, points):
    data = ''.join(f'{i} {at} {rpm:.17g} {speed:.17g}\n' for i, (at,rpm,speed) in enumerate(points))
    result = subprocess.run([str(executable), '--replay-gear'], input=data, text=True,
                            capture_output=True, check=True)
    values = [int(line) or None for line in result.stdout.splitlines()]
    if len(values) != len(points):
        raise ValueError('Incomplete C++ replay')
    return values


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--baseline-ref', default='9cb9a42')
    parser.add_argument('--cpp', required=True, type=Path)
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    baseline_revision = subprocess.check_output(['git','rev-parse',args.baseline_ref], cwd=ROOT, text=True).strip()
    source = subprocess.check_output(['git','show',f'{baseline_revision}:scripts/ms42_gear.py'], cwd=ROOT)
    baseline = types.ModuleType('baseline')
    exec(compile(source, '<repository-baseline>', 'exec'), baseline.__dict__)
    report = dict(baseline_revision=baseline_revision,
                  baseline_source_sha256=hashlib.sha256(source).hexdigest(),
                  configuration=GearEstimator().configuration(), sessions=[],
                  limitations=['Road gears and clutch state are not independently labelled.',
                               'Counts measure availability, not accuracy.',
                               'Nov-14 logs guided this change; Nov-13 is a regression replay, not independent road validation.',
                               'Synthetic constant-gear models cannot certify real shifts or clutch slip.'])
    for path in sorted((ROOT / 'logs/charts').glob('*.html')):
        raw = path.read_bytes()
        payload = re.search(r'<script id="data" type="application/json">(.*?)</script>', raw.decode('utf-8'), re.S)
        if not payload:
            raise ValueError(f'Missing embedded data: {path}')
        data = json.loads(payload[1])
        rows = data['samples']
        for row in rows:
            # Older HTML may lack raw_hex; verify that session's CSV when available.
            if 'raw_hex' in row:
                decoded = decode_frame(row['raw_hex'])
                if not all(math.isclose(row['values'][k],v,rel_tol=1e-8,abs_tol=1e-7) for k,v in decoded.items()):
                    raise ValueError('HTML differs from raw frame')
        before, after, cpp = [], [], []
        chunks = []
        for row in rows:
            if not chunks or row['epoch'] != chunks[-1][-1]['epoch']:
                chunks.append([])
            chunks[-1].append(row)
        for chunk in chunks:
            points = [(r['device'],r['values']['rpm'],r['values']['speed_kph']) for r in chunk]
            before += python_replay(baseline.GearEstimator,points)
            after += python_replay(GearEstimator,points)
            cpp += cpp_replay(args.cpp.resolve(),points)
        if after != cpp:
            raise ValueError(f'C++/Python mismatch: {path.name}')
        def count(outputs,indices):
            return sum(outputs[i] is not None for i in indices)
        above = [i for i,r in enumerate(rows) if r['values']['rpm']>=600 and r['values']['speed_kph']>=5]
        pedal = [i for i,r in enumerate(rows) if r['values']['pedal_pct']>10]
        added = [i for i,(a,b) in enumerate(zip(before,after)) if a is None and b is not None]
        removed = [i for i,(a,b) in enumerate(zip(before,after)) if a is not None and b is None]
        changed = [i for i,(a,b) in enumerate(zip(before,after)) if a is not None and b is not None and a!=b]
        report['sessions'].append(dict(session=data['session'],html_sha256=hashlib.sha256(raw).hexdigest(),
            samples=len(rows),before=count(before,range(len(rows))),after=count(after,range(len(rows))),
            above_threshold=dict(samples=len(above),before=count(before,above),after=count(after,above)),
            pedal_over_10=dict(samples=len(pedal),before=count(before,pedal),after=count(after,pedal)),
            added=added,removed=removed,changed=changed,cpp_python_mismatches=0,
            examples=[dict(index=i,utc=rows[i]['utc'],previous=[dict(index=j,rpm=rows[j]['values']['rpm'],
                        speed=rows[j]['values']['speed_kph'],before=before[j],after=after[j])
                        for j in range(max(0,i-2),i+1)]) for i in added+removed+changed]))
    # Known constant gears, speed quantization, zero/half/one-sample speed delay.
    points=[];expected=[]
    for gear,ratio in enumerate(GEAR_RATIOS,1):
        for rate in (.10,.20,.30,.34):
            for lag in (0,.5,1):
                points.append((len(points)*1000,0,0));expected.append(None)
                rpms=[1500]*3+[1500*(1+rate)**i for i in range(1,4)]
                rpms += [rpms[-1]]*3
                for i,rpm in enumerate(rpms):
                    delayed=(1-lag)*rpm+lag*rpms[max(0,i-1)]
                    speed=round(delayed*60*GearEstimator().circumference_mm/(ratio*DIFFERENTIAL_RATIO*1e6))
                    points.append((len(points)*1000,rpm,speed));expected.append(gear)
    before=python_replay(baseline.GearEstimator,points)
    after=python_replay(GearEstimator,points)
    cpp=cpp_replay(args.cpp.resolve(),points)
    if cpp!=after:
        raise ValueError('Synthetic C++/Python mismatch')
    def mistakes(outputs):
        return [i for i,(gear,truth) in enumerate(zip(outputs,expected)) if gear is not None and gear!=truth]
    report['synthetic']=dict(samples=sum(g is not None for g in expected),reset_samples=expected.count(None),
        before_available=sum(g is not None for g in before),after_available=sum(g is not None for g in after),
        before_wrong=mistakes(before),after_wrong=mistakes(after),cpp_python_mismatches=0)
    if report['synthetic']['after_wrong']:
        raise ValueError('Wrong gear in independent synthetic model')
    serialized=json.dumps(report,indent=2,ensure_ascii=False)+'\n'
    if args.output:
        args.output.parent.mkdir(parents=True,exist_ok=True)
        args.output.write_text(serialized,encoding='utf-8')
    print(json.dumps({**report,'sessions':[{k:v for k,v in s.items() if k!='examples'} for s in report['sessions']]},indent=2))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())

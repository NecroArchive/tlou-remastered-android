"""Select the original #51 workload. Keep asynchronous recorder windows separate."""
import argparse
import re
from collections import defaultdict
from pathlib import Path


def fields(line):
    return {k: float(v) for k, v in re.findall(r'([\w-]+)=(-?[\d.]+)', line)}


def rows(lines):
    current = {'sites': [], 'split': []}
    for line in lines:
        if 'TLOU recorder wait site (5 s): ' in line:
            site = line.split('(5 s): ')[1].split()[0]
            current['sites'].append((site, fields(line)))
        elif 'TLOU final copy site ' in line:
            site = line.split('TLOU final copy site ')[1].split()[0]
            current['split'].append((site, fields(line)))
        elif 'TLOU CPU phases srt (' in line:
            current['srt'] = fields(line)['calls'] / float(re.search(r'srt \(([\d.]+) s', line)[1])
        elif 'TLOU CPU critical:' in line:
            current['cpu'] = fields(line)
        elif 'TLOU frame summary:' in line:
            current['frame'] = fields(line)
            current['fps'] = float(re.search(r'([\d.]+) flips/s', line)[1])
        elif 'TLOU transfers:' in line:
            current['transfers'] = fields(line)
            current['seconds'] = float(re.search(r'waits over ([\d.]+)s', line)[1])
            yield current
            current = {'sites': [], 'split': []}


def stable(r, scene):
    if not {'cpu', 'frame', 'fps'} <= r.keys():
        return False
    if any(r['frame'].get(k, 1) != 0 for k in
           ('compiles', 'main-compile', 'worker-compile', 'pending-draws')):
        return False
    fps, draw = r['fps'], r['cpu']['draw']
    return 20 < fps < 55 and draw == 0 if scene == 'heavy' else 50 < fps < 100 and draw > 0


def read(path):
    # Only accept the optional counter line attached to this specific transfer summary.
    lines = path.read_text(errors='replace').splitlines()
    snapshots = iter(rows(lines))
    for i, line in enumerate(lines):
        if 'TLOU transfers:' not in line:
            continue
        r = next(snapshots)
        if i + 1 < len(lines) and 'TLOU coverage:' in lines[i+1]:
            counters = fields(lines[i+1])
            frames = counters.get('frames', 0)
            if frames and 'fps' in r and abs(frames-r['fps']*r['seconds']) < 1:
                r['counts'] = counters
        yield r


def summarize(selected):
    total = sum(r['seconds'] for r in selected)
    frames = sum(r['fps']*r['seconds'] for r in selected)
    return 1000*total/frames


def report(path, scene):
    selected = [r for r in read(path) if stable(r, scene)][:2]
    if len(selected) != 2:
        raise ValueError('Need two stable windows in this scene')
    ms = summarize(selected)
    print('frame ms', round(ms, 6), 'target', round(ms-(1 if scene == 'heavy' else .59), 6))
    print('uploads MiB', *[r['transfers']['uploads'] for r in selected])
    if all('srt' in r for r in selected):
        frames = sum(r['fps']*r['seconds'] for r in selected)
        print('SRT calls/frame approx', sum(r['srt']*r['seconds'] for r in selected)/frames)
    for i, r in enumerate(selected):
        c = r.get('counts')
        if c:
            print('window', i+1, 'memo-requested', c['memo-requested'], 'per frame',
                  {k: v/c['frames'] for k,v in c.items() if k not in ('frames','memo-requested')})
        else:
            print('window', i+1, 'coverage unmeasured')
    for key in ('sites', 'split'):
        agg = defaultdict(lambda: defaultdict(float))
        for r in selected:
            for site, stats in r[key]:
                for k, v in stats.items():
                    agg[site][k] += v
        for site, stats in agg.items():
            print('nearby recorder windows', key, site, dict(stats))
        if key == 'split' and not agg:
            print('callback split unmeasured')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('scene', choices=['heavy', 'light'])
    parser.add_argument('log', type=Path)
    args = parser.parse_args()
    report(args.log, args.scene)

"""Compares benchmark runs saved by bench.sh.

usage: python scripts/perf/compare.py <name> [<name> ...]
Only race frames of the benchmark demo are counted. Compare runs on work per 100k
vertices: the AI kart takes slightly different paths, so vertex counts vary a few percent.
"""
import csv,sys,statistics as st
from pathlib import Path


def presentation_metrics(name, frames):
    path = Path('debug/perf') / name / 'present_times.csv'
    if not path.exists():
        return None
    indices = {r['frame_index'] for r in frames}
    with path.open(newline='') as stream:
        swaps = [r for r in csv.DictReader(stream) if r['frame_index'] in indices]
    if len(swaps) != sum(int(r['frame_presents']) for r in frames):
        raise ValueError(f'{name}: inconsistent swap count')
    if len(swaps) < 2:
        return None
    # The first swap's interval starts outside the race.
    intervals = sorted(float(r['interval_ms']) for r in swaps[1:])
    return {
        'presented FPS': 1000 / st.mean(intervals),
        'confirmed swaps': sum(int(r['phase']) == 0 for r in swaps),
        'intermediate swaps': sum(int(r['phase']) > 0 for r in swaps),
        'swap interval median ms': st.median(intervals),
        'swap interval p95 ms': intervals[int(len(intervals) * .95)],
        'swap interval p99 ms': intervals[int(len(intervals) * .99)],
    }


f=lambda r,k:float(r[k])
names=sys.argv[1:]
def load(n):
    with open(f'debug/perf/{n}/frame_times.csv', newline='') as stream:
        frames = [r for r in csv.DictReader(stream)
                  if r['bool_demo_mode'] == '1' and r['loading_stage'] == '-1' and r['level_id'] != '39']
    # Shutdown flushes a partial tick when the demo countdown expires.
    if frames and all(float(frames[-1][k]) == 0 for k in ('game_logic_ms', 'render_frame_ms', 'frame_presents')):
        frames.pop()
    if not frames:
        raise ValueError(f'{n}: no measured race ticks')
    return frames

D={n:load(n) for n in names}
rows=[('frames',lambda d:len(d)),
('work mean ms',lambda d:st.mean(f(r,'work_ms') for r in d)),
('work p90 ms',lambda d:sorted(f(r,'work_ms') for r in d)[int(len(d)*.9)]),
('work p99 ms',lambda d:sorted(f(r,'work_ms') for r in d)[int(len(d)*.99)]),
('% frames work>33.4',lambda d:100*sum(f(r,'work_ms')>33.4 for r in d)/len(d)),
('ticks/s',lambda d:1000/st.mean(f(r,'total_ms') for r in d)),
('confirmed geometry ms',lambda d:st.mean(f(r,'mainframe_level_geometry_ms') for r in d)),
('parse ms',lambda d:st.mean(f(r,'draw_otag_parse_ms') for r in d)),
('splits draw ms',lambda d:st.mean(f(r,'draw_all_splits_ms') for r in d)),
('upload ms',lambda d:st.mean(f(r,'renderer_vertex_upload_ms') for r in d)),
('vertices/frame',lambda d:st.mean(f(r,'frame_vertices') for r in d)),
('work ms/100k vertices',lambda d:100000*st.mean(f(r,'work_ms') for r in d)/st.mean(f(r,'frame_vertices') for r in d))]
for label, column in (
    ('sample geometry ms/tick', 'sample_level_geometry_ms'),
    ('1P visibility ms/tick', 'level_visibility_1p_ms'),
    ('1P level draw ms/tick', 'level_draw_1p_ms'),
    ('vertex formats ms/tick', 'vertex_formats_ms'),
    ('anisotropy ms/tick', 'anisotropy_ms'),
    ('split submission ms/tick', 'submit_splits_ms'),
):
    if all(column in d[0] for d in D.values()):
        rows.append((label, lambda d, key=column: st.mean(f(r, key) for r in d)))
print(f"{'':26s}"+''.join(f"{n[-13:]:>14s}" for n in names))
for lab,fn in rows:
    print(f"{lab:26s}"+''.join(f"{fn(D[n]):14.2f}" for n in names))
metrics = [presentation_metrics(n, D[n]) for n in names]
for label in next((m for m in metrics if m), {}):
    print(f"{label:26s}" + ''.join(f"{m[label]:14.2f}" if m else f"{'n/a':>14s}" for m in metrics))

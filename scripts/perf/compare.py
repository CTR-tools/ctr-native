"""Compares benchmark runs saved by bench.sh.

usage: python scripts/perf/compare.py <name> [<name> ...]
Only race frames of the benchmark demo are counted. Compare runs on work per 100k
vertices: the AI kart takes slightly different paths, so vertex counts vary a few percent.
"""
import csv,sys,statistics as st
f=lambda r,k:float(r[k])
names=sys.argv[1:]
def load(n): return [r for r in csv.DictReader(open(f'debug/perf/{n}/frame_times.csv')) if r['bool_demo_mode']=='1' and r['loading_stage']=='-1' and r['level_id']!='39']
D={n:load(n) for n in names}
rows=[('frames',lambda d:len(d)),
('work mean ms',lambda d:st.mean(f(r,'work_ms') for r in d)),
('work p90 ms',lambda d:sorted(f(r,'work_ms') for r in d)[int(len(d)*.9)]),
('work p99 ms',lambda d:sorted(f(r,'work_ms') for r in d)[int(len(d)*.99)]),
('% frames work>33.4',lambda d:100*sum(f(r,'work_ms')>33.4 for r in d)/len(d)),
('fps (1000/mean total)',lambda d:1000/st.mean(f(r,'total_ms') for r in d)),
('geometry ms',lambda d:st.mean(f(r,'mainframe_level_geometry_ms') for r in d)),
('parse ms',lambda d:st.mean(f(r,'draw_otag_parse_ms') for r in d)),
('splits draw ms',lambda d:st.mean(f(r,'draw_all_splits_ms') for r in d)),
('upload ms',lambda d:st.mean(f(r,'renderer_vertex_upload_ms') for r in d)),
('vertices/frame',lambda d:st.mean(f(r,'frame_vertices') for r in d)),
('work ms/100k vertices',lambda d:100000*st.mean(f(r,'work_ms') for r in d)/st.mean(f(r,'frame_vertices') for r in d))]
print(f"{'':26s}"+''.join(f"{n[-13:]:>14s}" for n in names))
for lab,fn in rows:
    print(f"{lab:26s}"+''.join(f"{fn(D[n]):14.2f}" for n in names))

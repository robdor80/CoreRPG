"""Recalculate the storage probe and the isolated diagnostics, independently of P42."""
import csv
from pathlib import Path
import sys
sys.path.insert(0, 'benchmarks/psychology')
from p42_report import storage

root = Path(sys.argv[1])
historical = Path('docs/evidence/ud-03-06-i7/i7-c/storage')
def rows(folder):
    with (folder/'10000.csv').open() as f:
        return list(csv.DictReader(f))

def logical(row):
    return [v for k,v in row.items() if k not in ('ns','cpu_ns','allocations','requested','retained',
                                                   'rss_kib','peak_kib','initial_kib')]

def peak(rows):
    return max(max(int(r['peak_kib']),int(r['rss_kib']))-int(r['initial_kib']) for r in rows)

reference = list(map(logical, rows(historical)))
assert len(reference)==7319
results = {}
with (root/'ordinary.csv').open('w') as f:
    writer = csv.writer(f,lineterminator='\n')
    writer.writerow(['run','phase','sample','initial_kib','rss_kib','hwm_kib','max_to_date_delta_kib',
                     'ns','cpu_ns','requested_B','glibc_in_use_B'])
    for name in ['before','before2','before3','after1','after2','after3']:
        folder = root/name
        slate = rows(folder)
        assert reference == list(map(logical, slate)),name
        assert (historical/'10000.log').read_bytes()==(folder/'10000.log').read_bytes()
        assert (folder/'10000.exit').read_text().strip()=='0'
        print(name, '7319 logical rows and complete log match REV-01')
        assert storage(folder)==name.startswith('after')
        for key,bound in [('agenda_charge',64),('origins',32),('root_charge',256),('archive',128)]:
            assert max(int(r[key]) for r in slate)<=bound*2**20
        assert max(sum(int(r[k]) for k in ('typed_core','block','reserved'))+8 for r in slate)<=64*2**20
        results[name] = peak(slate)
        for i in range(len(slate)-8,len(slate)):
            r=slate[i]
            writer.writerow([name,r['phase'],r['sample'],r['initial_kib'],r['rss_kib'],r['peak_kib'],
                             peak(slate[:i+1]),r['ns'],r['cpu_ns'],r['requested'],r['retained']])
worst=max(v for k,v in results.items() if k.startswith('after'))
base=results['before3']
print('KiB',results)
for label,initial in [('REV-01',peak(rows(historical))),('before3',base)]:
    print(label,'vs worst after, saving MiB, %, margin MiB', (initial-worst)/1024,
          100*(initial-worst)/initial,256-worst/1024)

def trace(folder,case):
    marks=[]
    for line in (folder/(case+'.log')).read_text().splitlines():
        if line.startswith('TRACE,'):
            r=line.split(',')
            marks.append([int(r[1]),r[2],*map(int,r[3:])])
    with (folder/(case+'.rss')).open() as f:
        rss=[tuple(map(int,r)) for r in list(csv.reader(f))[1:]]
    return marks,rss

def interval(name,case,begin,end,marks,rss,baseline):
    start,stop=marks[begin],marks[end]
    window=marks[begin:end+1]
    samples=[(t,x) for t,x in rss if start[0]<=t<=stop[0]]
    assert samples
    high=max(max(x for t,x in samples),max(m[2] for m in window))
    gap=max(b[0]-a[0] for a,b in zip([start]+samples,samples+[stop]))
    live=max(m[7] for m in window[1:])
    writer.writerow([name,case,start[1],baseline,start[2],high,high-baseline,high-start[2],stop[2],
                     stop[3],stop[5],live,stop[6],stop[8],stop[9],len(samples),gap])
with (root/'diagnostic.csv').open('w') as f:
    writer=csv.writer(f,lineterminator='\n')
    writer.writerow(['run','case','operation','base_kib','start_kib','sample_peak_kib','peak_minus_base_kib',
                     'peak_minus_start_kib','end_kib','process_hwm_kib','end_private_kib','live_peak_B',
                     'live_end_B','used_end_B','free_arena_end_B','samples','max_gap_ns'])
    for name in ['base_diag','after_diag']:
        folder=root/name
        marks,rss=trace(folder,'full')
        with (folder/'full.csv').open() as inp:
            values=list(csv.DictReader(inp))
        assert list(map(logical,values))==reference
        baseline=int(values[0]['initial_kib'])
        for i,m in enumerate(marks):
            if m[1].startswith('i7_probe_'):
                end=next(j for j in range(i+1,len(marks)) if marks[j][1]=='end')
                interval(name,'full',i,end,marks,rss,baseline)
        for case in ['enable18','enable19','fresh','prior','held','save']:
            marks,rss=trace(folder,case)
            assert marks[-1][1]=='stable'
            begin=next(i for i,m in enumerate(marks) if m[1]==case)
            interval(name,case,begin,len(marks)-1,marks,rss,marks[0][2])
            assert 'verified sha256' in (folder/(case+'.log')).read_text()

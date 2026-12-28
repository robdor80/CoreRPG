"""External sampler. The original C07 runs do not use this script."""
import os
import subprocess
import time
from pathlib import Path

for case in ('full','fresh','prior','held','save','enable18','enable19'):
    env = os.environ.copy()
    if case!='full':
        env['ISOLATE']=case
    with open(case+'.log','w') as err, open(case+'.csv','w') as out, open(case+'.rss','w') as rss:
        child=subprocess.Popen(['stdbuf','-oL','./diag','10000','i7-storage-probe'],env=env,stdout=out,stderr=err)
        path=Path(f'/proc/{child.pid}/statm')
        scale=os.sysconf('SC_PAGE_SIZE')//1024
        print("ns,rss_kib",file=rss)
        while child.poll() is None:
            try:
                value=path.read_text().split()
            except (FileNotFoundError,ProcessLookupError):
                break
            if len(value)>1 and int(value[1]):
                print(time.monotonic_ns(),int(value[1])*scale,sep=',',file=rss)
            time.sleep(.001)
        if child.wait():
            raise SystemExit('Failed '+case)
    if case!='full':
        Path(case+'.csv').unlink()

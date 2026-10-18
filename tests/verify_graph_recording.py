"""Check actual executor/legacy path use and pixel-identical rendered output."""
import re
import sys
from pathlib import Path
root=Path(sys.argv[1])
for mode in ('spot','overflow','sparse-64'):
    scenes=[]
    for enabled in (0,1):
        prefix=f'graph-{mode}-{enabled}'
        magic,size,maximum,data=(root/(prefix+'.ppm')).read_bytes().split(b'\n',3)
        assert (magic,size,maximum)==(b'P6',b'1920 1080',b'255')
        assert len(data)==1920*1080*3
        scenes.append(b''.join(data[(y*1920+820)*3:(y+1)*1920*3] for y in range(1080)))
        raw=(root/(prefix+'.log')).read_bytes()
        log=raw.decode('utf-16' if raw.startswith(b'\xff\xfe') else 'utf-8',errors='replace')
        assert 'Shared lighting memory allocated: 4 buffers, 470528 bytes' in log,prefix+' bypassed shared allocation'
        assert 'Shared lighting memory released: live=0, pending=0, native handles=0' in log,prefix+' did not retire all resources'
        frames=re.search(r'Shared graph executor: ([0-9]+) recorded frames',log)
        assert frames and bool(int(frames.group(1)))==bool(enabled),prefix+' did not use requested recording path'
        assert 'Clusters: 1,' in log,prefix+' did not enable clustering'
    assert scenes[0]==scenes[1],mode+' changed scene output'
    print(mode+': graph and legacy match 1,188,000 scene pixels exactly')
print('3 shared-executor/legacy GPU comparisons passed')

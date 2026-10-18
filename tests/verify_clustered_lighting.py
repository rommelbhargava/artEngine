"""Require pixel-identical scene output versus ascending full-list evaluation."""
import re
import sys
from pathlib import Path
root=Path(sys.argv[1] if len(sys.argv)>1 else 'out/captures')
for mode in ('off','point','spot','outside-range','outside-cone','near-plane','boundary','overflow','sparse-16','sparse-64'):
    scenes=[]
    for enabled in (0,1):
        prefix=f'cluster-{mode}-{enabled}'
        magic,size,maximum,data=(root/(prefix+'.ppm')).read_bytes().split(b'\n',3)
        assert (magic,size,maximum)==(b'P6',b'1920 1080',b'255'),prefix
        assert len(data)==1920*1080*3,prefix
        # The performance overlay is dynamic and covers the left-hand side.
        scenes.append(b''.join(data[(y*1920+820)*3:(y+1)*1920*3] for y in range(1080)))
        log_bytes=(root/(prefix+'.log')).read_bytes()
        log=log_bytes.decode('utf-16' if log_bytes.startswith(b'\xff\xfe') else 'utf-8',errors='replace')
        assert 'Shared lighting memory allocated: 4 buffers, 470528 bytes' in log,prefix+' bypassed shared allocation'
        assert 'Shared lighting memory released: live=0, pending=0, native handles=0' in log,prefix+' did not retire all resources'
        assert re.search(r'Shared graph executor: [1-9][0-9]* recorded frames',log),prefix+' bypassed shared executor'
        assert f'Clusters: {enabled},' in log,prefix+' did not use requested path'
        timing=re.search(r'Clusters: .*',log)
        print(mode,enabled,timing.group(0))
    assert scenes[0]==scenes[1],mode+' changed scene pixels'
print('10 clustered/baseline image pairs match exactly: 1,188,000 scene pixels each')

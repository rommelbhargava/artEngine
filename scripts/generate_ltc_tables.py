"""Regenerate the private float table header from the pinned author data."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
source=(root/'third_party/ltc/ltc.js').read_text()
text=['// Generated from selfshadow/ltc_code 31e5e96b54f98f33098f8503003119ba2231a1c6.','// Copyright 2017 Heitz, Dupuy, Hill and Neubelt. See LICENSE and THIRD_PARTY_NOTICES.md.','#pragma once','namespace art::renderer::ltc_data {']
for name in ('1','2'):
    body=re.search(r'var g_ltc_'+name+r' = \[(.*?)\];',source,re.S).group(1)
    values=[float(x.strip()) for x in body.split(',') if x.strip()]
    assert len(values)==64*64*4
    def number(v):
        s=format(v,'.9g');return s+('f' if '.' in s or 'e' in s else '.0f')
    text.append('inline constexpr float table'+name+'[] = {')
    for i in range(0,len(values),8):text.append(','.join(number(v) for v in values[i:i+8])+',')
    text.append('};')
text.append('}')
(root/'third_party/ltc/ltc_tables.hpp').write_bytes(('\n'.join(text)+'\n').encode())

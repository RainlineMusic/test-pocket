"""Bake authored Figma materials at 4x; leave all parameter/audio data dynamic. Requires resvg-py 0.5.0."""
from pathlib import Path
from copy import deepcopy
import xml.etree.ElementTree as E
import resvg_py
p=Path(__file__).resolve().parents[1]/'Assets/Designer'
ns='http://www.w3.org/2000/svg';E.register_namespace('',ns)
r=E.parse(p/'Reference.svg').getroot();n=list(r[0]);defs=r.find('{'+ns+'}defs')
def svg_for(indices,box):
    out=E.Element('{'+ns+'}svg',width=str(box[2]),height=str(box[3]),viewBox=' '.join(map(str,box)),fill='none')
    out.append(deepcopy(defs))
    for i in sorted(set(indices)):
        v=deepcopy(n[i])
        for e in v.iter():e.attrib.pop('shape-rendering',None)
        if i==73:
            path=next(e for e in v.iter() if e.tag.endswith('path'))
            path.set('d',path.attrib['d'].replace('328.4 317.527L469.452 317.009C471.007 317.004','328.4 318L469.452 318C471.007 318'))
        out.append(v)
    return E.tostring(out,encoding='unicode')
indices=[0,1,2,3,4,5,12,13,14,18,19,20,24,25,26,27,28,32,36,37,38,41,42,*range(46,51),*range(56,72),73,74,75,76,77,*range(82,94),115,116,119,120,121,*range(126,141),159,162,165,166]
for name,selection,box in [('Frame19Material',indices,(0,0,800,826)),('Frame19Thumb',[145,146],(242,737,24,26)),('Frame19Range',[142,143,144],(400,737,1,24))]:
    data=svg_for(selection,box)
    (p/(name+'.svg')).write_text(data)
    (p/(name+'.png')).write_bytes(resvg_py.svg_to_bytes(svg_string=data,zoom=4,skip_system_fonts=True))
    print(name,(p/(name+'.png')).stat().st_size)

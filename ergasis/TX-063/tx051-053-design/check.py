from pathlib import Path
from PIL import Image
import json,xml.etree.ElementTree as ET
root=Path(__file__).parent
states=json.loads((root/'states.json').read_text())
metrics=json.loads((root/'metrics.json').read_text())
bounds=json.loads((root/'neo-bounds.json').read_text())
assert len(states)==12 and len(bounds)==12 and len(metrics)==12
for name,w,h in states:
    m=metrics[name]; b=bounds[name]
    svg=(root/(name+'.svg')).read_text()
    xml=ET.fromstring(svg)
    assert tuple(b['canvas'])==(0,0,w,h)
    assert b['fonts']==['loaded','loaded'] and not b['sameGroupOverlaps']
    assert Image.open(root/(name+'.png')).size==(w,h)
    raw=Image.open(root/(name+'-neo@2x.png'))
    assert raw.width>=w*2 and raw.height>=h*2
    assert b['sortCount']==(0 if b['header'][0]=='Board' else 1)
    assert b['header'][1]==(f"Results: {m['rows']}" if m['query'] else f"{m['active']:,} active".replace(',',' '))
    if m['stage']>=52:
        assert '#83e6a9' not in svg
        assert b['changeColumn']==m['layout']['centers'][2]
        assert all(v[2]==46 and v[1]==m['divider']+46+46*i and (v[3] is None or v[3]==b['changeColumn']) for i,v in enumerate(b['rowGeometry']))
        assert b['rowGeometry'][1][0]=='TX-059' if m['layout']['visible']==196 else True
    if m['stage']==53:
        assert ('Mark all as read' in b['header'])==(not m['query'])
        if b['mark']:
            assert b['mark']['disabled']==str(m['project_unread']==0).lower()
            assert 'active tasks in this project' in b['mark']['scope'] and 'hidden by the Due filter' in b['mark']['scope']
            assert b['mark']['button'][2:]==[115,27] # stroke sits on centerline at half pixels
    print('PASS', name, w, h, b['header'][:2],m['rows'],m['project_unread'])
assert bounds['07-due-scope']['mark']['disabled']=='false'
assert all(r[3] is None for r in bounds['07-due-scope']['rowGeometry'])
assert all(r[3] is None for r in bounds['09-cleared']['rowGeometry'])
assert bounds['08-search-due']['mark'] is None
assert bounds['08-search-due']['rowGeometry'][-1][0]=='TX-030'
assert metrics['10-split-412']['completed_unread']==99999
assert metrics['11-split-228']['layout']['widths']==[65,131,84,112,84]
assert metrics['12-split-228-changes']['layout']['offset']==196
def lum(s):
    x=[int(s[i:i+2],16)/255. for i in (0,2,4)]
    x=[v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4 for v in x]
    return sum(x[i]*c for i,c in enumerate([.2126,.7152,.0722]))
for pair in [('101010','ff6363'),('b7b7b7','1e1e1e'),('7dd9d0','203230'),('858585','191919')]:
    a,b=map(lum,pair);ratio=(max(a,b)+.05)/(min(a,b)+.05)
    print(*pair,round(ratio,2))
    assert ratio>=4.5

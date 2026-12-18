"""Verify that the TX-059 tab component is shared and the board geometry is stable."""
import hashlib, json, sys
import xml.etree.ElementTree as ET
from pathlib import Path
HOME=Path(__file__).parent
SHARED=(HOME/'tx059') if 'before' in sys.argv else Path('/private/tmp/tx059-astradesign')
sys.path.insert(0,str(SHARED))
from geometry import Draw,tabs
sha=lambda b:hashlib.sha256(b).hexdigest()
node=lambda e:sha(ET.tostring(e))
hashes={}
for file in ('geometry.py','content.py','detail.py','assets/tab-board.svg','assets/tab-table.svg'):
    current=(HOME/'tx059'/file).read_bytes()
    assert (SHARED/file).read_bytes()==current,file
    hashes[file]=sha(current)
details={}
for f in sorted(HOME.glob('*.svg')):
    root=ET.parse(f).getroot();w,h=[int(root.get(a)) for a in ['width','height']]
    sw=248 if w>=1360 else 204
    expected=Draw(w,h);tabs(expected,sw,w,'Board');expected.end()
    header=root.find("*[@id='Workspace-tabs']")
    full='\n'.join(expected.a[:-1]+['</svg>'])
    official=ET.fromstring(full).find("*[@id='Workspace-tabs']")
    header.tail=official.tail=None
    assert node(header)==node(official),f
    root.remove(header)
    details[f.stem]={'chrome':node(header),'body':node(root)}
report={'assets':hashes,'frames':details}
ref=HOME/'before-tabs.json'
if 'before' in sys.argv:ref.write_text(json.dumps(report,indent=2))
else:
    prior=json.loads(ref.read_text())['frames']
    assert set(prior)==set(details)
    for name,frame in details.items():
        assert prior[name]['body']==frame['body'],name
        assert prior[name]['chrome']!=frame['chrome'],name
    (HOME/'tabs-integrity.json').write_text(json.dumps(report,indent=2))
print(len(details),'shared headers matched')


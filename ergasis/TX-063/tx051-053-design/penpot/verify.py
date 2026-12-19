"""Verify the Penpot handoff against the accepted sources, immutable readback and exports."""
import hashlib,json,struct,sys
from collections import Counter
from pathlib import Path
from xml.etree import ElementTree as et
D=Path(__file__).resolve().parent
A=Path(sys.argv[1]) if len(sys.argv)>1 else D.parent
get=lambda name:json.loads((D/name).read_text())
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
hashes=get('hashes.json')
for rel,h in hashes.items():
 assert sha(A/rel)==h,rel
meta=get('penpot.json')
assert meta['file']=='6dcac7ed-b707-8045-8009-1833612d329c'
assert meta['page'] not in [meta['kit'],meta['legacy'],meta['primary'],meta['states']]
for name,h in meta['files'].items():
 assert sha(D/name)==h,name
before=get('before.json');after=get('after.json')
assert before['file']==after['file']==meta['file']
assert after['pages'][meta['page']]['name']==meta['title']
assert set(after['pages'])==set(before['pages'])|{meta['page']}
for page in before['pages']:
 assert after['pages'][page]==before['pages'][page],page
assert before['shared']==after['shared']
assert sum(len(after['pages'][meta[k]]['ids']) for k in ['primary','states'])==42
assert len(meta['screens'])==len({q['id'] for q in meta['screens'].values()})==12
assert len(after['custom'])==12
assert len(set(c['container']for c in after['custom'].values()))==3
variants=get('masters.json')['meta']
for k,q in after['custom'].items():
 v=variants[k]
 assert not q.get('error') and q['props']==v['props'] and q['id']==v['id'] and q['board']==v['board'] and q['size']==[v['w'],v['h']],k
passed=0;all_links=0;total=0;shown=0
for key,screen in meta['screens'].items():
 q=get('readback/'+key+'.json')
 assert q['id']==screen['id'] and q['id'] in after['pages'][meta['page']]['ids']
 assert all(q['checks'].values()),(key,[k for k,v in q['checks'].items() if not v])
 passed+=len(q['checks'])
 assert not q['extra'] and not q['missing']
 target=A/(key+'.svg')
 doc=et.parse(target).getroot();size=(int(doc.get('width')),int(doc.get('height')))
 assert tuple(q['bounds'][2:])==size
 assert Counter(e.text for e in doc.iter() if e.tag.endswith('}text'))==Counter(q['native'])
 assert after['frames'][key]['texts']==q['allTexts']
 assert sorted(l['id'] for l in q['links'])==sorted(after['frames'][key]['links'])
 assert sum(l['component'] in meta['badgeIDs'] for l in q['links'])==3
 for l in q['links']:
  assert l['id']!=l['component']
  k=l.get('key')
  if k:assert l['component']==(after['custom'][k]['id'] if k in after['custom'] else after['shared'][k]),(key,k)
 total+=q['allTexts'];shown+=len(q['native']);all_links+=len(q['links'])
 png=D/'exports'/(key+'.png')
 assert sha(target)==screen['source_sha256']
 assert screen['url']==meta['url']+'&selection='+q['id']
 if not screen['export_sha256']:
  assert screen['comparison'] is None and not png.exists()
  continue
 assert png.read_bytes()[:8]==b'\x89PNG\r\n\x1a\n'
 assert struct.unpack('>II',png.read_bytes()[16:24])==size
 assert sha(png)==screen['export_sha256']
assert shown==928 and passed==264 and all_links==meta['links']
exports=sum(bool(t['export_sha256']) for t in meta['screens'].values())
assert exports>=6
print(f'PASS {passed} checks on 12 frames / {len(variants)} variant masters / {total} native texts ({shown} source labels) / {all_links} instances / {exports} PNGs / {len(before["pages"])} prior pages preserved')

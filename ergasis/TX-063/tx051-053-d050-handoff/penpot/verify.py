"""Verify D050 overlays and their links against the four accepted source states."""
from pathlib import Path
from collections import Counter
from xml.etree import ElementTree as ET
import json,hashlib,sys,struct
D=Path(__file__).resolve().parent
A=Path(sys.argv[1]) if len(sys.argv)>1 else D.parent
get=lambda p:json.loads(p.read_text())
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
meta=get(D/'penpot.json')
for k,v in meta['files'].items():assert sha(D/k)==v,k
for k,v in get(D/'hashes.json').items():assert sha(A/k)==v,k
base=get(A/'mapping.json')
pre=get(D/'before.json');post=get(D/'after.json')
assert pre['file']==post['file']==meta['file']=='6dcac7ed-b707-8045-8009-1833612d329c'
assert pre['shared']==post['shared'] and len(post['shared'])==28
assert post['page']==meta['page'] and post['page'] not in pre['pages']
assert set(pre['pages'])|{post['page']}==set(post['pages'])
for k,prior in pre['pages'].items():assert post['pages'][k]==prior,k
assert post['existing']==pre['existing']
assert len(base['unchanged'])==8 and len(base['replacement'])==4
assert len(post['pages'][base['basePage']]['ids'])==15
old=[v['board']for v in base['unchanged'].values()]+[v['previous']['board']for v in base['replacement'].values()]
assert len(set(old))==12 and set(old).issubset(post['pages'][base['basePage']]['ids'])
for group in ['modalRefs','tableRefs']:
 for key,v in base[group].items():assert post['shared'][key]==v['id']
assert set(meta['screens'])==set(base['replacement'])==set(post['frames'])
assert sorted(x['id']for x in meta['screens'].values())==post['pages'][meta['page']]['ids']
total=shown=links=checks=0
for k,q in meta['screens'].items():
 src=base['replacement'][k]
 r=get(D/'readback'/(k+'.json'))
 assert not r['extra'] and not r['missing'] and not r['missingPositions']
 assert r['id']==q['id']==post['frames'][k]['id']
 assert q['url']==meta['url']+'&selection='+r['id']
 assert q['previous']==src['previous']['board']
 assert r['backdrop']==src['backdrop'] and r['drawer']==src['modal']
 assert r['fill']['fillColor'].lower()=='#101010' and abs(r['fill']['fillOpacity']-.54)<.001
 assert r['crumb']==src['native']['drawerPath'] and r['arrowDown']==(k.startswith('08-'))
 assert all(r['checks'].values()) and len(r['checks'])==26
 assert sorted(l['id']for l in r['links'])==sorted(post['frames'][k]['links'])
 counts=Counter(l['component']for l in r['links'])
 assert counts[post['shared']['scrim']]==1 and counts[post['shared'][src['native']['drawerMaster']]]==1
 assert sum(counts[v]for v in meta['badgeIDs'])==3
 assert counts[base['modalRefs'][src['native']['drawerMaster']]['toolbar'][3]]==1
 for l in r['links']:
  assert l['component'] and l['id']!=l['component']
  if l.get('key'):assert post['shared'][l['key']]==l['component']
 assert sum(1 for l in r['links']if l.get('key','').startswith('changes'))==len(src['withChanges'])
 assert len(r['rows'])==len(src['drawnRows']) and [v['id'] for v in r['rows']]==src['drawnRows']
 assert post['frames'][k]['texts']==r['allTexts']
 actual=A/(k+'.svg')
 assert sha(actual)==src['sha256']
 xml=ET.parse(actual).getroot()
 assert Counter(n.text for n in xml.iter()if n.tag.endswith('}text'))==Counter(r['native'])
 png=D/'exports'/(k+'.png')
 assert sha(png)==q['png'] and tuple(src['viewport'])==struct.unpack('>II',png.read_bytes()[16:24])
 assert r['bounds'][2:]==src['viewport']
 total+=r['allTexts'];shown+=len(r['native']);links+=len(r['links']);checks+=len(r['checks'])
assert shown==468 and total==meta['total'] and links==meta['links'] and checks==104
print(f'PASS {checks} checks, {len(old)} prior screens preserved, {len(meta["screens"])} linked replacements, {total} editable texts including {shown} source labels, {links} instances, 4 Penpot PNGs.')

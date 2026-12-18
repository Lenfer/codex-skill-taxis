"""Check the accepted D050 reference against the saved Penpot readback."""

from pathlib import Path
import hashlib
import json
import struct
import xml.etree.ElementTree as xml
from collections import Counter
path = Path(__file__).resolve().parent



def read(n):
    return json.loads((path / n).read_text())



def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


data = read('readback.json')
inputs = read('input.json')
masters = read('masters.json')
rows = {row['key']: row for row in data['rows']}
checks = []
manifest = []
mismatches = {}
base = 'https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=' + data['file'] + '&page-id=' + data['page']



def verify(key, desc, ok):
    checks.append([key, desc, bool(ok)])
    if not ok:
        print(key, desc, 'FAIL')


verify('page', '24 unique screens', len(rows) == len(set((b['id'] for b in rows.values()))) == 24)
verify('page', '13 main components', len(masters) == 13 and len({b['id'] for b in masters.values()}) == 13)
verify('page', 'no detached roots', data['rootCount'] == len(rows) + len(masters))
verify('page', 'file', data['file'] == '6dcac7ed-b707-8045-8009-1833612d329c')
verify('page', 'page', data['page'] == 'aa4089db-8bf9-803a-8009-1e08c9d68f36')

for key, frame in inputs['frames'].items():
    a = rows[key]
    w = frame['w']
    h = frame['h']
    sw = 248 if w == 1360 else 204
    normal = 694 if w == 1360 else 204
    dx = (sw if w == 1360 else 0) if key.endswith('-expand') else normal
    closed = '__return' in key
    verify(key, 'frame', a['rect'] == [frame['x'], frame['y'], w, h] and (not a['hasLayout']))
    verify(key, 'native texts', a['native'] >= 40)
    verify(key, 'no raster', not a['images'])
    verify(key, 'linked', a['instances'] >= 12 and (not a['broken']))
    verify(key, 'tabs', sorted((q[1] for q in a['tabs'])) == [[sw + 14, 0, 108, 32], [sw + 126, 0, 108, 32]])
    verify(key, 'search', a['search'] == [14, 64, sw - 28, 36])
    verify(key, 'home', a['home'] == [(sw - 150) // 2, 6, 150, 50])
    if closed:
        verify(key, 'unobstructed', not a['modal'] and (not a['backdrop']) and (not a['toolbar']))
        verify(key, 'return focus', any((t[0] == 'Return focus' for t in a['extra'])))
    else:
        verify(key, 'modal', a['modal'] == [dx, 0, w - dx, h])
        verify(key, 'backdrop', a['backdrop'] == [0, 0, w, h] and a.get('color') == '#101010' and (a.get('alpha') == 0.54))
        verify(key, 'layer order', 0 < a['index'][0] < a['index'][1])
        verify(key, 'toolbar', a['toolbar'] == [0, 0, w - dx, 57])
        verify(key, 'close', a['close'] == [w - 43, 19, 24, 24])
        verify(key, 'pinned Hide', ('Hide' in a['names']) == ('pinned' in key))
        expected = frame['drawer']
        verify(key, 'linked card and backdrop', masters[expected]['id'] in a['masters'] and masters['scrim']['id'] in a['masters'])
        verify(key, 'crumb', a['crumb'] and a['crumb'][1][0] == dx + 20 and (a['crumb'][1][1] == 19))
        if '__guard' in key:
            verify(key, 'dialog', masters['dialog']['id'] in a['masters'] and 'Discard unsaved changes?' in a['names'])
        if '__menu' in key:
            verify(key, 'menu', 'Delete task' in a['names'])
        if key.endswith('-focus'):
            verify(key, 'close focus', any((t[0] == 'Keyboard focus' for t in a['extra'])))
        if key.endswith('-stress'):
            verify(key, 'stress', all((t in a['names'] for t in ('9999', '1199', '1999'))))
    source = 'screens/' + key + '.svg'
    src = path.parent / source
    verify(key, 'source hash', digest(src) == inputs['sources'][source])
    root = xml.parse(src).getroot()
    words = Counter((e.text for e in root.iter() if e.tag.endswith('}text')))
    real = Counter(a['names'])
    if real != words:
        mismatches[key] = {'missing': dict(words - real), 'extra': dict(real - words)}
    verify(key, 'text match', words == real)
    row = dict(
        key=key, id=a['id'], size=[w, h], url=base + '&board-id=' + a['id'],
        source=source, sourceSha256=digest(src),
        native=a['native'], instances=a['instances'])
    png = path / (key + '.png')
    if key in ('board-1360-ordinary', 'table-1024-pinned', 'table-810-pinned', 'table-810-pinned-expand'):
        with png.open('rb') as f:
            hdr = f.read(24)
        verify(key, 'direct export', hdr[:8] == b'\x89PNG\r\n\x1a\n' and struct.unpack('>II', hdr[16:24]) == (w, h))
        row.update(export=png.name, exportSha256=digest(png))
    manifest.append(row)

summary = dict(
    file=data['file'],
    page=data['page'], rev=data['rev'], url=base,
    total=len(checks), passCount=sum((int(c[2]) for c in checks)),
    exports=sum((int('export' in r) for r in manifest)), native=sum((r['native'] for r in manifest)),
    instances=sum((r['instances'] for r in manifest)),
    images=sum((r['images'] for r in rows.values())))
print(summary)
for name, payload in [('penpot.json', dict(**summary, screens=manifest)), ('checks.json', dict(summary=summary, checks=checks, differences=mismatches))]:
    if payload != read(name):
        raise SystemExit('Changed ' + name)
if mismatches:
    print(str(mismatches)[:1600])
raise SystemExit(0 if summary['passCount'] == summary['total'] else 1)

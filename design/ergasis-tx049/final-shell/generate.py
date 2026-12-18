"""TX-049 interaction study with the shared TX-059 components. Design-only."""
import sys, base64, json, hashlib
from pathlib import Path
from html import escape
import xml.etree.ElementTree as ET
HOME=Path(__file__).parent
sys.path.insert(0,str(HOME/'tx059'))
from detail import Draw, DATA, side, tabs, header, drawer, tile, UNREAD, ATTACHMENTS, COMMENTS, TONES, BG, P, T, M, A, E
DATA[1]=('TX-049','Plan card manually','Backlog','21.12.2026','UI')
UNREAD.clear()
UNREAD.update({'TX-059':3,'TX-058':1,'TX-040':2})
ATTACHMENTS['TX-049']=0
COMMENTS['TX-049']=1

def ring(d,x,y,w,bottom,hover):
    sw=2 if hover else 1
    d.add(f'<rect id="target-outline" x="{x-6+sw/2}" y="{y+sw/2}" width="{w+12-sw}" height="{bottom-y-sw}" rx="{10-sw/2}" fill="{"#161c1c" if hover else "none"}" stroke="{A if hover else "#4f847e"}" stroke-width="{sw}"/>')

def preview(d,x,y,invalid):
    gx=x+28 if x+28+184<=d.w-8 else x-212
    gy=y+16 if y+16+62<=d.h-8 else y-78
    d.add(f'<g id="drag-preview" transform="translate({gx} {gy})" pointer-events="none">')
    d.r(.5,.5,183,61,'#242424','#515151',7.5)
    d.t(12,23,'TX-049',11,M,400,True); d.t(12,45,'Plan card manually',13,T,500)
    d.end()
    kind,w,h,hx,hy=('forbidden',28,40,5,5) if invalid else ('move',32,32,15,16)
    img=base64.b64encode((HOME.parent/'assets'/f'{kind}.png').read_bytes()).decode()
    d.add(f'<image id="system-cursor-reference" x="{x-hx}" y="{y-hy}" width="{w}" height="{h}" xlink:href="data:image/png;base64,{img}" pointer-events="none"/>')

def lane(d,x,w,status,y,rows,selected,moving,hover):
    d.add(f'<g id="lane-{status.replace(" ","-")}">')
    target=status=='Planned' and moving
    d.t(x,y+28,status,13,A if target else TONES[status],550)
    d.a[-1]=d.a[-1].replace('<text ','<text data-role="column-name" ')
    d.t(x+w,y+28,str(len(rows)),12,A if target else M,500,False,'end')
    if target:ring(d,x,y+36,w,d.h-19,hover)
    yy=y+48
    d.clip('clip-'+status.replace(' ','-'),x-1,y+36,w+10,d.h-23-y-36)
    for n,row in enumerate(rows):
        if yy>=d.h-23:break
        if row[0]=='TX-049':d.add(f'<g id="tile-49" opacity="{0.69 if moving else 1}">')
        yy+=tile(d,x,yy,w,row,row[0]==selected,False,n)+16
        if row[0]=='TX-049':d.end()
    d.end()
    if yy-16>d.h-23:
        d.r(x+w+5,y+62,3,d.h-y-85,E,rx=1)
        d.r(x+w+5,y+62,3,58,'#555555',rx=1)
    d.end()

def generate(key,w,h,mode='idle',opened=False,filled=False):
    d=Draw(w,h)
    d.a[0]=d.a[0].replace('<svg ', '<svg xmlns:xlink="http://www.w3.org/1999/xlink" overflow="hidden" ')
    d.add(f'<title>Ergasis · {escape(key)}</title>')
    d.r(0,0,w,h,BG)
    sw=248 if w>=1360 else 204
    overlay=w==810 and opened
    split=opened and not overlay
    pane=(412 if w>=1360 else 228) if split else w-sw
    dx=190 if overlay else sw+pane
    selected='TX-059' if overlay else 'TX-051' if opened else ''
    moving=mode!='idle'
    assert not (overlay and moving)
    rows=[(k,title,'Blocked' if status=='Planned' and not filled else status,due,tag) for k,title,status,due,tag in DATA if status!='Completed']
    statuses=list(TONES)[:5]
    lanes={s:[t for t in rows if t[2]==s] for s in statuses}
    side(d,sw,h);tabs(d,sw,w,'Board')
    y=header(d,sw,pane,'Board',split=split,selected=selected)[0]
    if split and not filled:
        d.a[:]=[v.replace('>Planned 2<','>Planned 0<').replace('>Blocked 1<','>Blocked 3<') for v in d.a]
    total=1 if pane==228 else 2 if pane==412 else 3 if pane<760 else 4 if pane<940 else 5
    width=(pane-32-12*(total-1))//total
    left=sw+16; q=left+width+12
    d.add('<g id="Board">')
    shown=statuses[:total]
    if pane==412 and not moving and not filled:shown[1]='In Progress'
    for i,s in enumerate(shown):lane(d,left+i*(width+12),width,s,y,lanes[s],selected,moving,mode=='hover')
    if total<5 and not split:
        d.r(left,h-14,pane-32,4,E,rx=2);d.r(left,h-14,(pane-32)*total/5,4,'#555555',rx=2)
    d.end()
    if opened:
        if overlay:
            d.add(f'<rect id="disabled-backdrop" x="0" y="0" width="{dx}" height="{h}" fill="{BG}" opacity=".42"/>')
        d.add('<g id="open-editor">')
        drawer(d,dx,w-dx,h,overlay,False,False,selected)
        d.a[:]=[v.replace('Write a comment…','Keep the count correct after planning.') for v in d.a]
        d.end()
    if moving:
        if pane==228:
            d.add(f'<rect id="editor-dim" x="{dx}" y="89" width="{w-dx}" height="{h-89}" fill="{BG}" opacity=".57"/>')
            d.add(f'<rect id="floating-panel" x="{q-12}" y="{y}" width="{width+28}" height="{h-y}" fill="{BG}"/>')
            d.r(q+width+16,y,1,h-y,E)
            lane(d,q,width,'Planned',y,lanes['Planned'],selected,True,mode=='hover')
        if mode=='invalid':point=q+width+12+40,y+254
        elif mode=='eligible':point=left+73,y+109
        else:point=q+27,y+(411 if filled else 236 if split or w==810 else 134)
        preview(d,*point,mode=='invalid')
    d.add('</svg>')
    s='\n'.join(d.a)
    ET.fromstring(s)
    assert 'Drop to plan' not in s and 'Timeline' not in s
    assert s.count('id="Tab-icon-Board"')==1 and s.count('id="Tab-icon-Table"')==1
    assert s.count('id="target-outline"')==(1 if moving else 0)
    (HOME/f'{key}.svg').write_text(s)
    return [w,h,mode,None if overlay else [q,y+16,width,h-23-y-16],s]

frames={}
for name,w,h,opened,states in [
 ('wide',1440,900,False,['control','hover','invalid','occupied']),
 ('split',1360,850,True,['control','eligible','412','occupied']),
 ('narrow',1024,850,True,['control','eligible','228','occupied']),
 ('minimum',810,550,False,['control','hover','invalid'])]:
    for suffix in states:
        key=f'{name}-{suffix}'
        mode={'control':'idle','invalid':'invalid','eligible':'eligible'}.get(suffix,'hover')
        frames[key]=generate(key,w,h,mode,opened,suffix=='occupied')
frames['minimum-open']=generate('minimum-open',810,550,opened=True)
template=(HOME/'template.html').read_text().replace('/*SCENES*/',json.dumps(frames,ensure_ascii=False))
for family in ('GolosText','JetBrainsMono'):
    font=base64.b64encode((HOME.parent/'assets'/f'{family}.ttf').read_bytes()).decode()
    template=template.replace(f'url(assets/{family}.ttf)',f'url(data:font/ttf;base64,{font}) format("truetype")')
template=template.replace('<script src="demo.js"></script>','<script>'+(HOME/'demo.js').read_text()+'</script>')
(HOME/'index.html').write_text(template)
(HOME/'bounds.json').write_text(json.dumps({name:frame[:4] for name,frame in frames.items()},indent=2))
print(len(frames),'scenes')


from pathlib import Path
from html import escape
import xml.etree.ElementTree as ET

OUT = Path(__file__).resolve().parent / 'screens'
ASSETS = Path(__file__).resolve().parent.parent / 'assets'
TOP = 32
BG, P, S, E, T, M, A = '#101010','#191919','#1e1e1e','#2b2b2b','#fefefe','#b7b7b7','#7dd9d0'
TONES = {'Backlog':'#9ba7bb','Planned':'#9dc6ff','In Progress':'#f2c882','Blocked':'#ed9698','In Review':'#c3a9fa','Completed':'#a9e9cf'}
DATA = [
 ('TX-059','Workspace layout','In Progress','18.12.2026','UI'),
 ('TX-050','Board and Table navigation','Backlog','21.12.2026','UI'),
 ('TX-051','Workspace headers','Backlog','21.12.2026','UI'),
 ('TX-053','Mark all as read','Planned','23.12.2026','Ergasis'),
 ('TX-052','Table actions','Planned','—','Ergasis'),
 ('TX-040','Improve task editing','In Review','01.01.2027','UI'),
 ('TX-058','Keyboard focus restoration','Blocked','—','UX'),
 ('TX-030','Tags and counters','Completed','16.12.2026','UI')]
def asset(file):
    raw = file.read_text()
    return raw[raw.index('>')+1:raw.rfind('</svg>')]
def trunc(s,n): return s if len(s)<=n else s[:max(1,n-1)]+'…'
class Draw:
    def __init__(self,w,h):
        self.w,self.h=w,h; self.a=[f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">']
    def add(self,s): self.a.append(s)
    def r(self,x,y,w,h,fill=P,stroke=None,rx=0,sw=1):
        if w<=0 or h<=0: return
        self.add(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{rx}" fill="{fill}"'+(f' stroke="{stroke}" stroke-width="{sw}"' if stroke else '')+'/>')
    def l(self,x,y,x2,y2,color=E,sw=1):
        self.add(f'<path d="M{x} {y}L{x2} {y2}" stroke="{color}" stroke-width="{sw}" fill="none" stroke-linecap="round"/>')
    def t(self,x,y,label,size=13,color=T,weight=400,mono=False,anchor='start'):
        self.add(f'<text x="{x}" y="{y}" fill="{color}" font-size="{size}" font-weight="{weight}" text-anchor="{anchor}" font-family="{"JetBrains Mono, monospace" if mono else "Golos Text, system-ui, sans-serif"}">{escape(label)}</text>')
    def p(self,path,stroke=M,w=1.5,fill='none'):
        self.add(f'<path d="{path}" fill="{fill}" stroke="{stroke}" stroke-width="{w}" stroke-linecap="round" stroke-linejoin="round"/>')
    def circ(self,x,y,r,fill,stroke='none'):
        self.add(f'<circle cx="{x}" cy="{y}" r="{r}" fill="{fill}" stroke="{stroke}"/>')
    def icon(self,x,y,name,color=M):
        paths={'search':'M2 6a4 4 0 1 0 8 0a4 4 0 1 0 -8 0M9 9l4 4','close':'M3 3l10 10M13 3L3 13','plus':'M3 8h10M8 3v10','down':'M4 6l4 4l4 -4','left':'M10 3l-5 5l5 5','right':'M5 3l5 5l-5 5','up':'M8 13V3M4 7l4-4l4 4','sortdown':'M8 3v10M4 9l4 4l4-4','expand':'M3 7V3h4M9 3h4v4M13 9v4H9M7 13H3V9','pin':'M5 2h6l-1 2v4l3 3H3l3-3V4ZM8 11v4','undo':'M6 3L2 7l4 4M2 7h8q4 0 4 5','redo':'M10 3l4 4l-4 4M14 7H6q-4 0-4 5','clock':'M8 2a6 6 0 1 0 0 12a6 6 0 1 0 0 -12M8 4v4l3 2','diamond':'M8 2l6 6l-6 6l-6 -6Z','file':'M4 2h6l3 3v9H4ZM10 2v4h3','comment':'M2 3h12v9H7l-3 2v-2H2Z'}
        self.add(f'<g transform="translate({x} {y})">'); self.p(paths.get(name,'M3 8h10'),color); self.add('</g>')
    def btn(self,x,y,w,label,focus=False,accent=False,icon=None):
        self.r(x,y,w,28,'#203230' if accent else S,A if focus else ('#41625e' if accent else E),5,2 if focus else 1)
        self.t(x+w/2-(7 if icon else 0),y+18,label,12,A if accent else T,400,False,'middle')
        if icon:self.icon(x+w-19,y+6,icon,A if accent else M)
    def clip(self,id,x,y,w,h):
        self.add(f'<defs><clipPath id="{id}"><rect x="{x}" y="{y}" width="{w}" height="{h}"/></clipPath></defs><g clip-path="url(#{id})">')
    def end(self): self.add('</g>')
    def save(self,name):
        self.a.append('</svg>'); (OUT/(name+'.svg')).write_text('\n'.join(self.a))


from math import ceil
from functools import lru_cache
from PIL import ImageFont
import re
RED = '#ff6363'
@lru_cache(None)
def ff(size,wt,mono=False):
    face=ImageFont.truetype(str(ASSETS/'ergasis'/('JetBrainsMono.ttf' if mono else 'GolosText.ttf')),size*8)
    face.set_variation_by_axes([wt])
    return face

def measure(s,size=13,wt=400,mono=False):
    return ceil(ff(size,wt,mono).getlength(s)/8)

def fit(s,w,size=13,wt=400,mono=False):
    if measure(s,size,wt,mono)<=w:return s
    while s and measure(s+'…',size,wt,mono)>w:s=s[:-1]
    return s+'…'

def ico(d,name,x,y,size=16,color=None):
    raw=(ASSETS/'ergasis'/(name+'.svg')).read_text()
    vb=int(re.search('viewBox="0 0 ([0-9]+)',raw)[1])
    attrs=re.search('<svg[^>]*viewBox="[^"]+"([^>]*)>',raw)[1]
    attrs=' '.join(re.findall(r'(?:stroke|fill|stroke-linecap|stroke-linejoin|stroke-width)="[^"]+"',attrs))
    ico=f'<g transform="translate({x} {y}) scale({size/vb})" {attrs}>'+raw[raw.index('>')+1:raw.rindex('</svg>')]+'</g>'
    if color:ico=re.sub(r'stroke="#[0-9A-Fa-f]{6}"',f'stroke="{color}"',ico)
    d.add(ico)

def g(d,name):
    d.add(f'<g id="{name}">')

def button(d,x,y,w,label,menu=False,accent=False,inactive=False,focus=False):
    fill,edge,ink=('#203230','#41625e',A) if accent else (S,'#353535',T)
    if inactive:fill,edge,ink=P,E,'#858585'
    d.r(x+.5,y+.5,w-1,27,fill,A if focus else edge,5,2 if focus else 1)
    d.t(x+w/2-(9 if menu else 0),y+18,label,12,ink,500,False,'middle')
    if menu:ico(d,'review-down',x+w-23,y+6,16,A if accent else M)

def side(d,sw,h,query='',focus=False,stress=False,project='Taxis',empty=False):
    g(d,'Projects')
    d.r(0,0,sw,h,P)
    d.r(sw-1,0,1,h,E)
    d.add(f'<g transform="translate({(sw-138)//2} 12)">'+asset(ASSETS/'ergasis/ergasis-phalanx-v2.svg')+'</g>')
    d.r(14.5,64.5,sw-29,35,BG,A if focus else '#353535',6,2 if focus else 1)
    ico(d,'review-search',24,74)
    if query and focus:
        length=measure(query,12)
        offset=min(48,sw-47-length)
        d.clip('query-edit',48,68,sw-92,28)
        d.t(offset,86,query,12,T)
        d.r(offset+length+1,74,1,16,A)
        d.end()
    else:d.t(48,86,fit(query,sw-94,12) if query else 'Search project',12,T if query else M)
    if query:ico(d,'close-task',sw-39,74)
    else:
        d.add(f'<g transform="translate({sw-46} 76)">')
        d.p('M4 4H2.5a1.5 1.5 0 1 1 1.5-1.5V9.5a1.5 1.5 0 1 1-1.5-1.5H9.5a1.5 1.5 0 1 1-1.5 1.5V2.5a1.5 1.5 0 1 1 1.5 1.5H4',M,1.05)
        d.end()
        d.t(sw-30,86,'K',11,M,500)
    d.t(18,128,'Projects',14,T,600)
    rows=[('Taxis',1,1,6),('Oddssund',0,2,2),('FoodTrack',1,0,0)]
    if stress:rows[0]=('Taxis Navigation and Reliability',1999,1199,9999)
    if empty:rows[0]=('Taxis',0,0,0)
    if project!='Taxis':rows=[('Taxis',1,1,6),('Oddssund',1,1,2),('FoodTrack',1,0,0)]
    for i,(name,progress,review,unread) in enumerate(rows):
        y=140+i*48
        sel=name.startswith(project)
        reserve=[max(24,15+measure(str(value),11,400,True)) for value in (progress,review)]
        rx=sw-18-reserve[1]
        px=rx-(14 if sw>=240 else 10)-reserve[0]
        two_lines=px-58<48
        if two_lines:px=51;rx=px+reserve[0]+16
        if sel:d.r(10,y,sw-20,43,'#293746',rx=7)
        d.circ(31,y+21.5,12.5,'#15242c' if i==0 else '#32495c')
        if i==0:d.add(f'<g transform="translate(20 {y+10}) scale(.0859375)">'+asset(ASSETS/'taxis-phalanx-mark.svg')+'</g>')
        else:d.t(31,y+25,name[:2].upper(),10,T,600,False,'middle')
        if unread:
            b=str(unread); bw=max(16,measure(b,9,600,True)+6)
            bx=max(3,19-bw/2)
            d.r(bx,y+1,bw,16,RED,rx=8)
            d.t(bx+bw/2,y+12,b,9,BG,600,True,'middle')
        d.t(51,y+(17 if two_lines else 26),fit(name,sw-70 if two_lines else px-58,13,500 if sel else 400),13,T,500 if sel else 400)
        if two_lines:y+=8
        for ix,code,count,status in [(px,'project-progress',progress,'In Progress'),(rx,'project-review',review,'In Review')]:
            ico(d,code,ix,y+15.5,12)
            d.t(ix+15,y+26,str(count) if count else '–',11,TONES[status],400,True)
    ico(d,'add-project',20,h-65,14)
    d.t(44,h-53,'Add project',13,T,500)
    d.t(18,h-19,'Completed  '+('0/0' if empty else '1/10000' if stress else '0/2' if project!='Taxis' else '1/8'),12,M)
    d.end()

def tabs(d,sw,w,view,focus=False,hover=False):
    g(d,'Workspace-tabs')
    d.r(sw,0,w-sw,32,P)
    for i,name in enumerate(['Board','Table']):
        active=name==view; x=sw+14+112*i
        if active:
            d.r(x,0,108,32,BG)
            d.r(x,0,1,32,E)
            d.r(x+107,0,1,32,E)
        elif hover:d.r(x,0,108,32,'#242424')
        if focus and not active:d.r(x+3,3,102,26,'none',A,0,2)
        ink=T if active else M
        ix=x+23+i
        glyph=asset(ASSETS/'ergasis'/('tab-'+name.lower()+'.svg')).replace('#b7b7b7',ink)
        d.add(f'<g id="Tab-icon-{name}" transform="translate({ix} 8)">{glyph}</g>')
        d.t(ix+24,21,name,13,ink,600 if active else 500)
    ax=sw+14+(112 if view=='Table' else 0)
    d.r(sw,32,ax-sw,1,E)
    d.r(ax+108,32,w-ax-108,1,E)
    d.end()

def header(d,x,w,view,search=None,results=0,pinned=1,stress=False,empty=False,split=False,due='All',order='↑',selected='TX-059',project='Taxis'):
    g(d,'View-header')
    title='Search' if search is not None else view
    count=('Results: '+str(results)) if search is not None else ('9 999 active' if stress else '0 active' if empty else '2 active' if project!='Taxis' else '7 active')
    l=x+16;r=x+w-16
    d.t(l,68,title,20,T,650,True)
    end=l+measure(title,20,650,True)+9
    d.t(end,66,count,12,M,450)
    end+=measure(count,12,450)
    openw=120
    short=end+12>r-openw
    openx=l if short else r-openw
    openy=84 if short else 46
    button(d,openx,openy,openw,'Open tasks '+str(pinned),True,inactive=not pinned)
    remaining=end+12<=openx-124
    bx= openx-124 if remaining else l
    by= 46 if remaining else openy+36
    bottom=openy+28
    if view=='Table':
        button(d,bx,by,116,'Due: '+due,True,accent=due!='All')
        if w<412:
            d.r(bx+124.5,by+.5,33,27,S,'#353535',5)
            d.icon(bx+133,by+6,'up' if order=='↑' else 'sortdown',A)
        bottom=by+28
    if view=='Board' and search is None:
        button(d,bx,by,116,'Mark all as read',False,True,empty)
        bottom=by+28
        if split and not empty:
            status=list(TONES)[:5]
            vals=['3 210','2 410','1 999','1 181','1 199'] if stress else ['2','2','1','1','1']
            labels=[f'{a} {n}' for a,n in zip(status,vals)]
            current=next(row[2] for row in DATA if row[0]==selected)
            lengths=[measure(label,11,500) for label in labels]
            limit=r if not remaining else r-60
            y=bottom+8; ix=l
            if not remaining:
                arrowY=by+6
            else:arrowY=y+4
            for j,label in enumerate(labels):
                if ix+lengths[j]>limit:ix=l;y+=24
                d.t(ix,y+16,label,11,T if current==status[j] else M,500 if current==status[j] else 400)
                ix+=lengths[j]+8
            ico(d,'review-left',r-49,arrowY)
            ico(d,'review-right',r-21,arrowY)
            bottom=y+20
    divider=bottom+14
    d.r(l,divider,w-32,1,E)
    d.end()
    return divider, (openx,openy), (bx,by)

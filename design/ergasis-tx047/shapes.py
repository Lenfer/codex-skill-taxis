from pathlib import Path
from html import escape
import xml.etree.ElementTree as ET

OUT = Path(__file__).parent
ASSETS = Path(__file__).resolve().parent.parent / 'assets'
TOP = 64
BG, P, S, E, T, M, A = '#101010','#191919','#1e1e1e','#2b2b2b','#fefefe','#b7b7b7','#7dd9d0'
TONES = {'Backlog':'#9ba7bb','Planned':'#9dc6ff','In Progress':'#f2c882','Blocked':'#ed9698','In Review':'#c3a9fa','Completed':'#a9e9cf'}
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
    source=ASSETS.parent/'ergasis-tx046' if name in ('mark-as-read','warning-read') else ASSETS/'ergasis'
    raw=(source/(name+'.svg')).read_text()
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


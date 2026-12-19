
from shell import *
import base64,json

def menu(d,sw,current):
    g(d,'Project-context-menu')
    x=sw-160; y=110 if current else 158
    d.r(x+.5,y+.5,149,65,'#282828','#484848',7)
    d.add('<g id="Read-action" opacity="'+('1' if current else '.45')+'">')
    ico(d,'mark-as-read',x+12,y+11.5,13)
    d.t(x+34,y+22,'Mark as read',12,A)
    d.end()
    g(d,'Remove-action')
    if current:d.r(x+3.5,y+33.5,143,29,'#40302f',A,5)
    else:d.r(x+3,y+33,144,30,'#40302f',rx=5)
    ico(d,'delete-project',x+12,y+41.5,13)
    d.t(x+34,y+52,'Remove from list',12,'#ff8888')
    d.end();d.end()

def confirmation(d,duplicate):
    g(d,'Confirm-removal')
    d.add(f'<rect x="0" y="0" width="{d.w}" height="{d.h}" fill="#000000" opacity=".60"/>')
    width=472; height=184 if not duplicate else 256
    x=(d.w-width)//2;y=(d.h-height)//2
    l=x+24;r=x+width-24
    d.r(x+.5,y+.5,width-1,height-1,P,'#484848',8)
    name='Taxis' if not duplicate else DUPLICATE
    title='Remove “'+name+'” from list?'
    lines=['']
    for word in title.split():
        candidate=(lines[-1]+' '+word).strip()
        if measure(candidate,19,600)>width-48:lines.append(word)
        else:lines[-1]=candidate
    assert len(lines)==(2 if duplicate else 1)
    for i,line in enumerate(lines):d.t(l,y+42+i*25,line,19,T,600)
    if duplicate:
        parts=['/Volumes/Archive/Planning/2026/December/Operations/',DUPLICATE]
        assert ''.join(parts)==SAMPLE_PATH
        for j,part in enumerate(parts):
            assert measure(part,12,400,True)<=width-48
            d.t(l,y+95+19*j,part,12,M,400,True)
    q=y+height-107
    d.t(l,q,'The project files will stay on disk.',13,T)
    d.t(l,q+22,'Ergasis will clear this project’s local history of unread changes.',13,T)
    action(d,r-188,y+height-58,90,'Cancel','#203230',T,True)
    action(d,r-90,y+height-58,90,'Remove','#40302f','#ff8888')
    d.end()

def draft_confirmation(d,duplicate):
    project=DUPLICATE if duplicate else 'Taxis'
    entries=[('QA-001','Unsent comment')]
    if duplicate:entries.append(('QA-002','Unsent review note'))
    label=('Discard unsent drafts for ' if duplicate else 'Discard the unsent draft for ')+'“'+project+'”?'
    success=('These drafts will be discarded' if duplicate else 'This draft will be discarded')+' only if removal succeeds.'
    cta='Remove and discard '+('drafts' if duplicate else 'draft')
    description=' '.join(([SAMPLE_PATH] if duplicate else [])+[k+' '+kind+'.' for k,kind in entries]+[success])
    d.add(f'<g id="Confirm-drafts" role="alertdialog" aria-modal="true" aria-label="{escape(label)}" aria-description="{escape(description)}">')
    d.add(f'<rect x="0" y="0" width="{d.w}" height="{d.h}" fill="#000000" opacity=".60"/>')
    width=472;height=278 if duplicate else 184
    x=(d.w-width)//2;y=(d.h-height)//2
    l=x+24;r=x+width-24
    d.r(x+.5,y+.5,width-1,height-1,P,'#484848',8)
    lines=['']
    for word in label.split():
        candidate=(lines[-1]+' '+word).strip()
        if measure(candidate,19,600)>width-48:lines.append(word)
        else:lines[-1]=candidate
    assert len(lines)==(2 if duplicate else 1)
    for i,line in enumerate(lines):d.t(l,y+42+i*25,line,19,T,600)
    if duplicate:
        parts=[SAMPLE_PATH[:-len(DUPLICATE)],DUPLICATE]
        for j,part in enumerate(parts):
            assert measure(part,12,400,True)<=width-48
            d.t(l,y+95+19*j,part,12,M,400,True)
    q=y+height-85-22*len(entries)
    for i,(task,kind) in enumerate(entries):
        d.t(l,q+i*22,task,12,M,500,True)
        d.t(l+64,q+i*22,kind,13,T,550)
    d.t(l,y+height-85,success,13,T)
    assert measure(success,13)<424 and measure(cta,13,550)<=176
    d.add('<g id="Cancel-default" role="button" aria-label="Cancel">')
    action(d,r-298,y+height-58,90,'Cancel','#203230',T,True)
    d.end()
    d.add(f'<g id="Remove-and-discard" role="button" aria-label="{cta}">')
    action(d,r-200,y+height-58,200,cta,'#40302f','#ff8888')
    d.end()
    d.end()

def screen(name,w,h):
    d=Draw(w,h)
    d.r(0,0,w,h,BG)
    sw=204 if w==810 else 248
    duplicate='duplicate' in name; empty='last' in name
    draft='draft' in name
    header(d,empty,draft and duplicate)
    sidebar(d,sw,duplicate,empty,draft and duplicate)
    if empty:last(d,sw)
    else:card(d,sw,'failure' in name,'Please keep the route visible at the last stop.' if draft else '',draft and duplicate)
    if 'menu' in name:menu(d,sw,'active' in name)
    if 'confirm' in name:confirmation(d,duplicate)
    if draft:draft_confirmation(d,duplicate)
    d.save(name)
    src=OUT/(name+'.svg'); ET.parse(src)
    return src.read_text()

VIEWS=[
    ['01-menu-active',810,550],
    ['02-menu-background',1360,850],
    ['03-confirm-short',1360,850],
    ['04-confirm-duplicate',810,550],
    ['05-save-failure',810,550],
    ['06-last-project',810,550],
    ['07-draft-comment',1360,850],
    ['08-drafts-duplicate',810,550]]
def make():
    html='<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><title>Ergasis · TX-047</title><style>html,body{margin:0;background:#101010}section{display:none}section:target{display:block}svg{display:block;font-kerning:none}'
    for fname,fam in [('GolosText','Golos Text'),('JetBrainsMono','JetBrains Mono')]:
        raw=base64.b64encode((ASSETS/'ergasis'/(fname+'.ttf')).read_bytes()).decode()
        html+='@font-face{font-family:"'+fam+'";font-weight:400 900;src:url(data:font/ttf;base64,'+raw+') format("truetype")}'
    html+='</style></head><body>'
    for name,w,h in VIEWS:
        existing=OUT/(name+'.svg')
        svg=existing.read_text() if existing.is_file() and 'draft' not in name else screen(name,w,h)
        svg=re.sub(r'(?<=id=")([^"]+)',name+r'-\1',svg)
        svg=svg.replace('url(#','url(#'+name+'-')
        html+=f'<section id="{name}">{svg}</section>'
    (OUT/'index.html').write_text(html+'<script>if(!location.hash)location.hash="03-confirm-short"</script></body></html>')
    (OUT/'states.json').write_text(json.dumps(VIEWS,indent=2))
if __name__=='__main__':make()


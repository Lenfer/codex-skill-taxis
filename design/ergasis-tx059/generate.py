
from detail import *
import base64
def screen(w,h,view,opened,**s):
    d=Draw(w,h);d.r(0,0,w,h,BG)
    sw=248 if w==1360 else 204; overlay=w==810
    split=opened and not overlay
    dx=w if not opened else 190 if overlay else 660 if w==1360 else 432
    if s.get('expanded'):dx=sw
    pane=(w-sw if not split or s.get('expanded') else dx-sw)
    q=s.get('q');stress=s.get('stress',False)
    filt=s.get('due','All'); order=s.get('order','↑')
    rows=([row for row in DATA if q.casefold() in ' '.join((row[0],row[1],row[4])).casefold()] if q else DATA[:-1])
    empty=s.get('empty',False)
    if empty:rows=[]
    project=s.get('project','Taxis')
    if project!='Taxis':
        rows=[('TX-059','Refresh client settings','In Progress','20.12.2026','Client'),('TX-101','Review desktop build','In Review','—','Release')]
    if view=='Table':rows=sortrows(rows,filt,order)
    selected=s.get('task','TX-059') if opened else ''
    side(d,sw,h,q or '',s.get('searchfocus',False),stress,project,empty)
    tabs(d,sw,w,view,s.get('tabfocus',False),s.get('hover',False))
    if not s.get('expanded'):
        y,(ox,oy),(fx,fy)=header(d,sw,pane,view,q,len(rows),s.get('pins',1),stress,empty,split,filt,order,selected,project)
        if view=='Board':board(d,sw,y,pane,h,q,rows,selected,stress,empty)
        else:table(d,sw,y,pane,h,rows,selected,order,empty)
        if s.get('menu'):
            xx=max(sw+16,ox+120-242);yy=oy+32
            d.r(xx,yy,242,88,'#242424','#454545',6)
            d.t(xx+12,yy+22,'Pinned tasks',12,M,500)
            d.r(xx+5,yy+31,232,52,S,rx=4)
            d.icon(xx+14,yy+48,'pin',A)
            d.t(xx+41,yy+52,'TX-059',12,T,550,True)
            d.t(xx+40,yy+71,'Workspace layout',13,M)
            ico(d,'close-task',xx+212,yy+48)
        if s.get('filter'):
            yy=fy+33
            d.r(fx,yy,150,104,'#242424','#454545',6)
            for j,label in enumerate(['All','With due','No due']):
                d.t(fx+13,yy+26+j*31,label,13,A if label==filt else T)
                if label==filt:ico(d,'review-check',fx+120,yy+13+j*31,16,A)
    if opened:
        if overlay:d.add(f'<rect x="0" y="0" width="{dx}" height="{h}" fill="#101010" opacity=".42"/>')
        drawer(d,dx,w-dx,h,s.get('pinned',selected=='TX-059'),s.get('closefocus',False),s.get('expanded',False),selected,stress,s.get('actions'),s.get('scrolled'))
    name=s.get('name',f'{view.lower()}-{w}-'+('open' if opened else 'closed'))
    d.save(name)
    f=OUT/(name+'.svg'); ET.parse(f)
    return name

def make():
    names=[]
    for w,h in [(1360,850),(1024,850),(810,550)]:
        for view in ('Board','Table'):
            for o in (True,False):names.append(screen(w,h,view,o))
        names.append(screen(w,h,'Board',True,name='stress-'+str(w),stress=True))
        names.append(screen(w,h,'Table',False,name='query-'+str(w),q='Workspace Navigation and Reliability',searchfocus=True))
        names.append(screen(w,h,'Table',False,name='single-'+str(w),q='TX-059',searchfocus=True))
        names.append(screen(w,h,'Board',False,name='load-'+str(w),stress=True))
    for name,v,o,kw in [
        ('narrow-scroll','Table',True,{'scrolled':True}),
        ('pin-menu','Board',False,{'menu':True}),('ordinary-b','Board',True,{'task':'TX-050'}),('ordinary-c','Board',True,{'task':'TX-051'}),
        ('task-menu','Board',True,{'actions':True}),('expand','Board',True,{'expanded':True}),
        ('search-board','Board',False,{'q':'UI','searchfocus':True}),('search-table','Table',False,{'q':'UI','due':'With due'}),
        ('search-none','Table',False,{'q':'zzq','searchfocus':True}),('due-menu','Table',False,{'filter':True}),
        ('due-desc','Table',False,{'order':'↓'}),('due-none','Table',False,{'due':'No due'}),
        ('tab-focus','Board',False,{'tabfocus':True}),('tab-hover','Table',False,{'hover':True}),
        ('empty','Board',False,{'empty':True,'pins':0}),('project-reset','Table',False,{'project':'Oddssund','pins':0}),
        ('narrow-return','Table',False,{'searchfocus':True}),('narrow-overlay-focus','Board',True,{'closefocus':True})]:
        w=810 if name.startswith('narrow') else 1360
        names.append(screen(w,550 if w==810 else 850,v,o,name=name,**kw))
    body='<!DOCTYPE html><meta charset="utf-8"><title>Ergasis · TX-059</title><style>html,body{margin:0;background:#101010}section{display:none}section:target{display:block}svg{display:block;font-kerning:none}'
    for fname,fam in [('GolosText','Golos Text'),('JetBrainsMono','JetBrains Mono')]:
        raw=base64.b64encode((ASSETS/'ergasis'/(fname+'.ttf')).read_bytes()).decode()
        body+='@font-face{font-family:"'+fam+'";font-weight:400 900;src:url(data:font/ttf;base64,'+raw+') format("truetype")}'
    body+='</style>'
    for name in names:
        svg=(OUT/(name+'.svg')).read_text()
        svg=re.sub(r'(?<=id=")([^"]+)',name+r'-\1',svg)
        svg=svg.replace('url(#','url(#'+name+'-')
        body+=f'<section id="{name}">{svg}</section>'
    (OUT.parent/'index.html').write_text(body+'<script>if(!location.hash)location.hash="board-1360-open"</script>')
    print(len(names),'views')
if __name__=='__main__':make()

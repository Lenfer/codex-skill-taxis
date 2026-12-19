"""Design-only frames. Reuse the baseline drawing primitives, sidebar, Board and task editor."""
import sys
sys.path.insert(0,'/private/tmp/tx059-astradesign')
from detail import *
from sidebar import side as send_sidebar
import json,base64
ROOT=Path(__file__).parent
SCOPE='Applies to all active tasks in this project, including tasks hidden by the Due filter.'
DEFAULT=dict(UNREAD)
def control(d,key,label,note='',disabled=False):
    d.add(f'<g id="{key}" role="button" aria-label="{escape(label)}" aria-disabled="{str(disabled).lower()}"'+(f' aria-description="{escape(note)}"' if note else '')+'>')
    if note:d.add('<desc>'+escape(note)+'</desc>')

def heading(d,x,w,query,results,stress,unread,due,direction,hint):
    g(d,'View-header')
    title,number=('Search',f'Results: {results}') if query else ('Table','9 999 active' if stress else '7 active')
    left=x+16;right=x+w-16
    d.t(left,68,title,20,T,650,True)
    after=left+measure(title,20,650,True)+9
    d.t(after,66,number,12,M,450)
    narrow=w<412
    open_x=right-120
    same_line=after+measure(number,12,450)+12 <= right-(244 if query else 368) and not narrow
    due_y=46 if same_line else 84
    due_x=right-(244 if query else 368) if same_line else left
    if narrow:open_x=left
    open_y=due_y+((36 if query else 72) if narrow else 0)
    mark_x=due_x if narrow else due_x+(124 if same_line else 130)
    mark_y=due_y+(36 if narrow else 0)
    control(d,'Due-filter','Due: '+due)
    button(d,due_x,due_y,116,'Due: '+due,True,accent=due!='All')
    d.end()
    if narrow:
        control(d,'Due-sort','Sort by due date','Ascending' if direction=='↑' else 'Descending')
        d.r(due_x+124.5,due_y+.5,33,27,S,'#353535',5)
        d.icon(due_x+133,due_y+6,'up' if direction=='↑' else 'sortdown',A)
        d.end()
    if not query:
        control(d,'Mark','Mark all as read',SCOPE,not unread)
        button(d,mark_x,mark_y,116,'Mark all as read',False,True,not unread,hint)
        d.end()
    control(d,'Open','Open tasks 1')
    button(d,open_x,open_y,120,'Open tasks 1',True)
    d.end()
    divider=open_y+42
    d.r(left,divider,w-32,1,E)
    d.end()
    return divider,mark_x,mark_y

def hint_layer(d,x,y):
    g(d,'Project-scope')
    w=measure(SCOPE,12)+28
    l=min(x+58-w/2,d.w-16-w);t=y-38
    d.r(l+1,t+3,w,32,'#111111',rx=6)
    d.r(l+.5,t+.5,w-1,31,'#272727','#484848',6)
    d.t(l+12,t+20,SCOPE,12,T)
    d.end()

def numeric(d,cx,cy,value):
    if not value:return
    s=f'{value:,}'.replace(',',' ')
    width=max(18,measure(s,11,650,True)+10)
    d.r(cx-width/2,cy-9,width,18,RED,rx=9)
    d.t(cx,cy+4,s,11,BG,650,True,'middle')

def columns(w):
    if w==196:return [65,131,84,112,84]
    if w==380:return [65,93,63,79,80]
    idw=100 if w>=710 else 82
    cw=112 if w>=1000 else 96 if w>=710 else 80
    status=round(w*.20);due=round(w*.17)
    return [idw,w-idw-cw-status-due,cw,status,due]

def title_lines(s,w,wrap):
    if not wrap or measure(s,13,500)<=w:return [fit(s,w,13,500)]
    words=s.split()
    n=1
    if measure(words[0],13,500)>w:
        while n<len(s) and measure(s[:n+1],13,500)<=w:n+=1
        return [s[:n],fit(s[n:].strip(),w,13,500)]
    while n<len(words) and measure(' '.join(words[:n+1]),13,500)<=w:n+=1
    return [' '.join(words[:n]),fit(' '.join(words[n:]),w,13,500)]
    
def table_with_counts(d,x,divider,pane,h,rows,selected,direction,pan,stress):
    g(d,'Table')
    left=x+16;vis=pane-32
    cols=columns(vis)
    extent=sum(cols)
    top=divider+12
    sidepad=6 if vis<=380 else 12
    shift=0 if pan=='start' else extent-vis if pan=='end' else sum(cols[:2])
    ox=left-shift
    starts=[ox+sum(cols[:i]) for i in range(5)]
    xs=[a+sidepad for a in starts]
    xs[2]=starts[2]+cols[2]/2
    right=left+vis
    d.clip('visible-table',left,top,vis,h-top-23)
    g(d,'Labels')
    d.r(ox,top,extent,34,S)
    for i,label in enumerate(['ID','Task','Changes','Status','Due']):
        if label=='Due':
            if vis>=380:control(d,'Due-sort','Sort by due date','Ascending' if direction=='↑' else 'Descending')
            else:g(d,'Due-indicator')
        d.t(xs[i],top+22,label,12,T if i==4 else M,550,False,'middle' if i==2 else 'start')
        if i==4:
            d.icon(xs[4]+28,top+9,'up' if direction=='↑' else 'sortdown',A if vis>=380 else M)
            d.end()
    d.end()
    if not rows:d.t(left+vis/2,top+154,'No tasks found',18,M,550,False,'middle')
    for j,(task,name,status,date,tag) in enumerate(rows):
        ry=top+34+46*j
        if ry>h-23:break
        active=task==selected
        count=UNREAD.get(task,0)
        d.add(f'<g id="Row-{task}" aria-label="{escape(task+", "+name+", "+str(count)+" unread changes, "+status+", "+date)}">')
        d.add(f'<title>{escape(name)}</title>')
        d.r(ox,ry,extent,46,'#283344' if active else P)
        d.r(ox,ry+45,extent,1,E)
        d.t(xs[0],ry+28,task,12,T if active else M,500,True)
        lines=title_lines(name,cols[1]-sidepad*2,vis<=380)
        for i,line in enumerate(lines):
            d.t(xs[1],ry+(28 if len(lines)==1 else 19+16*i),line,13,T,500)
        numeric(d,xs[2],ry+23,count)
        d.t(xs[3],ry+28,status,12,TONES[status],500)
        d.t(xs[4],ry+28,date,12,T if date!='—' else M,450)
        d.end()
    d.end()
    if extent>vis:
        d.r(left,h-15,vis,5,E,rx=2)
        d.r(left+shift*vis/extent,h-15,vis*vis/extent,5,'#555555',rx=2)
    if stress:
        d.r(right+6,top+34,3,h-top-57,E,rx=1)
        d.r(right+6,top+34,3,42,'#555555',rx=1)
    d.end()
    return dict(widths=cols,visible=vis,offset=shift,centers=xs,top=top)

def fixtures(stress,empty,cleared):
    base=[] if empty else list(DATA)
    UNREAD.clear()
    if not (cleared or empty):UNREAD.update(DEFAULT)
    if stress:
        # Explicit large-project fixture, 9999 active and one completed.
        UNREAD.update({'TX-030':99999,'TX-050':9999,'TX-9999':1,'TX-10000':1})
        base+=[('TX-9999','Review keyboard shortcuts for all navigation commands','In Review','22.12.2026','UX')]
        counts={'Backlog':3210,'Planned':2410,'In Progress':1999,'Blocked':1181,'In Review':1199}
        titles=['Confirm the project name','Open a pinned task','Save the selected lane','Review project labels','Check search results','Keep the active task in view','Update the project list','Restore filters','Remember the last position','Use a keyboard shortcut','Show the due date','Review task comments','Test an empty project','Restore table focus']
        extra=100
        for status,wanted in counts.items():
            for i in range(wanted-sum(t[2]==status for t in base)):
                if extra==9999:extra+=1
                base.append((f'TX-{extra}',titles[i%len(titles)],status,'—','UI'))
                extra+=1
        assert len(base)==10000
    total=sum(UNREAD.get(t[0],0) for t in base if t[2]!='Completed')
    return base,total

def frame(name,stage,w=1360,view='Table',opened=False,empty=False,stress=False,
          query='',due='All',direction='↑',hint=False,pan='start',cleared=False):
    h=550 if w==810 else 850
    d=Draw(w,h);d.r(0,0,w,h,BG)
    sw=248 if w==1360 else 204
    dx=w if not opened else 660 if w==1360 else 432
    pane=dx-sw
    selected='TX-059' if opened else ''
    base,total=fixtures(stress,empty,cleared)
    rows=[t for t in base if query.lower() in ' '.join([t[0],t[1],t[4]]).lower()]
    rows=sortrows(rows,due,direction) if view=='Table' else [t for t in rows if query or t[2]!='Completed']
    live=sum(t[2]!='Completed' for t in base)
    assert live==(9999 if stress else 0 if empty else 7)
    send_sidebar(d,sw,h,query,False,stress,'Taxis',empty,total)
    tabs(d,sw,w,view)
    if stage==53:
        divider,mx,my=heading(d,sw,pane,query,len(rows),stress,total,due,direction,hint)
    else:
        divider,_,_=header(d,sw,pane,view,query or None,len(rows),0 if empty else 1,stress,empty,opened,due,direction,selected)
    layout=None
    if view=='Board':board(d,sw,divider,pane,h,query or None,rows,selected,stress,empty)
    elif stage==51:
        first=len(d.a)
        table(d,sw,divider,pane,h,rows,selected,direction,empty)
        # The existing TX-051 column heading already carries this single sort affordance.
        position=next(i for i in range(first,len(d.a)) if d.a[i].endswith('>Due</text>'))
        d.a[position]='<g id="Due-sort" role="button" aria-label="Sort by due date">'+d.a[position]+'</g>'
    else:layout=table_with_counts(d,sw,divider,pane,h,rows,selected,direction,pan,stress)
    if opened:drawer(d,dx,w-dx,h,True,task=selected,stress=stress)
    if hint:hint_layer(d,mx,my)
    d.add('</svg>')
    svg='\n'.join(d.a)
    ET.fromstring(svg)
    (ROOT/(name+'.svg')).write_text(svg)
    LOG[name]={'stage':stage,'width':w,'height':h,'pane':pane,'divider':divider,'active':live,'query':query,'due':due,'sort':direction,'rows':len(rows),'project_unread':total,'completed_unread':sum(UNREAD.get(t[0],0) for t in base if t[2]=='Completed'),'selected':selected,'layout':layout}
    return (name,w,h)

LOG={}
def main():
    entries=[
        frame('01-board-seven',51,view='Board'),
        frame('02-table-seven',51),
        frame('03-board-empty',51,w=810,view='Board',empty=True),
        frame('04-table-empty',51,w=810,empty=True),
        frame('05-changes',52),
        frame('06-mark-all',53),
        frame('07-due-scope',53,w=1024,due='No due',hint=True),
        frame('08-search-due',53,opened=True,query='TX-0',due='With due',direction='↓'),
        frame('09-cleared',53,w=810,cleared=True),
        frame('10-split-412',53,opened=True,stress=True),
        frame('11-split-228',53,w=1024,opened=True,stress=True),
        frame('12-split-228-changes',53,w=1024,opened=True,stress=True,pan='changes'),
    ]
    body='<!DOCTYPE html><html lang="en"><meta charset="utf-8"><title>Ergasis · TX-051–053 · design candidate</title><style>html,body{margin:0;background:#101010}section{display:none}section:target{display:block}svg{display:block;font-kerning:none}'
    for fname,fam in [('GolosText','Golos Text'),('JetBrainsMono','JetBrains Mono')]:
        raw=base64.b64encode((ASSETS/'ergasis'/(fname+'.ttf')).read_bytes()).decode()
        body+='@font-face{font-family:"'+fam+'";font-weight:400 900;src:url(data:font/ttf;base64,'+raw+') format("truetype")}'
    body+='</style>'
    for name,w,h in entries:
        svg=(ROOT/(name+'.svg')).read_text()
        svg=re.sub(r'(?<=id=")([^"]+)',name+r'-\1',svg)
        svg=svg.replace('url(#','url(#'+name+'-')
        body+=f'<section id="{name}">{svg}</section>'
    (ROOT/'index.html').write_text(body+'<script>if(!location.hash)location.hash="06-mark-all"</script></html>')
    (ROOT/'states.json').write_text(json.dumps(entries,indent=2))
    (ROOT/'metrics.json').write_text(json.dumps(LOG,indent=2,ensure_ascii=False))
    for n,s in LOG.items():print(n,s['active'],s['rows'],s['project_unread'],s['layout'] and s['layout']['widths'])
if __name__=='__main__':main()

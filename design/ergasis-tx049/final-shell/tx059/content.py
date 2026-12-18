
from geometry import *
UNREAD={'TX-059':3,'TX-050':1,'TX-053':2}
ATTACHMENTS={'TX-059':0,'TX-050':1,'TX-053':2,'TX-040':1}
COMMENTS={'TX-059':2,'TX-050':2,'TX-053':0,'TX-058':1}
PALETTE=[('#30291d','#eab658'),('#1e282f','#97c9f1'),('#332943','#e2d5f4'),('#311f2c','#f189bb'),('#1b2c24','#59d499')]
def colors(tag):
    hash=0
    for ch in tag:hash=(31*hash+ord(ch))&0xffffffff
    return PALETTE[hash%5]
def tagbox(d,x,y,tag,large=False):
    fill,ink=colors(tag)
    size=12 if large else 10
    width=measure(tag,size,550)+(24 if large else 16)
    height=28 if large else 22
    d.r(x,y,width,height,fill,rx=5)
    d.t(x+width/2,y+height//2+4,tag,size,ink,550,False,'middle')
    return width

def tile(d,x,y,w,t,active=False,stress=False,idx=0):
    id,title,state,date,tag=t
    g(d,'Tile-'+id)
    words=title.split();lines=['']
    for word in words:
        combo=(lines[-1]+' '+word).strip()
        if measure(combo,14,500)>w-24 and lines[-1]:lines.append(word)
        else:lines[-1]=combo
    if len(lines)>3:lines=lines[:2]+[fit(' '.join(lines[2:]),w-24,14,500)]
    h=max(154,130+len(lines)*19)
    if date=='—' and state!='Blocked':h-=20
    if date!='—' and state=='Blocked':h+=21
    d.r(x+.5,y+.5,w-1,h-1,'#211d1c' if active else P,'#b44e4d' if active else E,9)
    d.t(x+12,y+22,id,11,M,500,True)
    for n,line in enumerate(lines):d.t(x+12,y+48+n*19,fit(line,w-24,14,500),14,T,500)
    if date!='—':d.t(x+12,y+h-(99 if state=='Blocked' else 78),date,12,'#eab658' if active else M)
    if state=='Blocked':d.t(x+12,y+h-78,'Waiting for UI review',12,'#efbc72')
    tagbox(d,x+12,y+h-65,tag)
    ico(d,'review-file',x+12,y+h-29)
    d.t(x+32,y+h-17,str(ATTACHMENTS.get(id,0)),11,M)
    ico(d,'review-comments',x+63,y+h-29)
    d.t(x+84,y+h-17,str(COMMENTS.get(id,0)),11,M)
    count=UNREAD.get(id,0)
    if count:
        b=str(count);width=max(16,6+measure(b,9,600,True))
        d.r(x+w-width+7,y-7,width,16,RED,rx=8)
        d.t(x+w-width/2+7,y+4,b,10,BG,650,True,'middle')
    d.end()
    return h

def board(d,x,y,w,h,query=None,results=None,selected='',stress=False,empty=False):
    g(d,'Board')
    l=x+16; r=x+w-16
    if empty or query and not results:
        if empty:ico(d,'empty-board',x+w/2-24,h/2-52,48)
        d.t(x+w/2,h/2+26,'No tasks yet' if empty else 'No tasks found',18,M,550,False,'middle')
    elif query:
        for i,t in enumerate(results):
            yy=y+64*i
            d.t(l+4,yy+25,t[0]+' · '+t[2],12,TONES[t[2]],500)
            d.t(l+4,yy+47,fit(t[1],w-42,14),14,T)
            d.r(l,yy+63,w-32,1,E)
    else:
        states=list(TONES)[:5]
        total=1 if w<=228 else 2 if w<=412 else 3 if w<760 else 4 if w<940 else 5
        ix=states.index(next(t[2] for t in DATA if t[0]==selected)) if selected else 0
        start=min(ix,5-total)
        lanes=states[start:start+total]
        lane=(w-32-12*(total-1))//total
        vals=['3 210','2 410','1 999','1 181','1 199']
        d.clip('visible-board',l-1,y,w-22,h-y-23)
        for i,status in enumerate(lanes):
            xx=l+i*(lane+12)
            items=[t for t in DATA if t[2]==status]
            n=vals[start+i] if stress else str(len(items))
            d.t(xx,y+28,status,13,TONES[status],550)
            d.t(xx+lane,y+28,n,12,M,500,False,'end')
            if stress:
                titles=['Preserve focus when switching views','Check long project names','Verify grouped notifications','Restore the current scroll position'] if not i else ['Load the saved project settings','Update keyboard shortcuts','Check all muted projects','Review blocked tasks with the owner']
                for j,caption in enumerate(titles):
                    items.append((f'TX-{301+i*10+j}',caption,status,'23.12.2026','UX'))
            yy=y+48
            for j,t in enumerate(items):
                if yy>h-14:break
                yy+=tile(d,xx,yy,lane,t,t[0]==selected,stress,j)+16
            if yy>h:
                d.r(xx+lane+5,y+62,3,h-y-85,E,rx=1)
                d.r(xx+lane+5,y+62,3,58,'#555555',rx=1)
        d.end()
        if total<5 and not selected:
            d.r(l,h-14,w-32,4,E,rx=2)
            d.r(l,h-14,(w-32)*total/5,4,'#555555',rx=2)
    d.end()

def sortrows(items,due='All',order='↑'):
    with_date=[t for t in items if t[3]!='—']
    no_date=[t for t in items if t[3]=='—']
    dated=sorted(with_date,key=lambda t:tuple(reversed(t[3].split('.'))),reverse=order=='↓')
    return dated if due=='With due' else no_date if due=='No due' else dated+no_date

def table(d,x,y,w,h,rows,selected='',order='↑',empty=False):
    g(d,'Table')
    l=x+16; ww=w-32; extent=max(ww,380); y+=12
    inset=12 if ww>400 else 6
    status_w=round(extent*.2) if extent>540 else 86
    due_w=round(extent*.17) if extent>540 else 89
    status_x=l+extent-status_w-due_w; due_x=l+extent-due_w
    if ww<380:status_x=l+ww+4;due_x=status_x+100;extent=due_x+90-l
    idx=l+inset;tx=l+(100 if extent>710 else 82 if extent>400 else 65)
    d.clip('visible-table',l,y,ww,h-y-23)
    d.r(l,y,extent,34,S)
    for at,label in [(idx,'ID'),(tx,'Task'),(status_x,'Status'),(due_x,'Due')]:
        d.t(at,y+22,label,12,T if label=='Due' else M,550)
    d.icon(due_x+28,y+9,'up' if order=='↑' else 'sortdown',A)
    if not rows:
        d.t(l+ww/2,y+154,'No tasks yet' if empty else 'No tasks found',18,M,550,False,'middle')
    for j,t in enumerate(rows):
        if y+34+46*j>h:break
        ry=y+34+46*j
        active=t[0]==selected
        d.r(l,ry,extent,46,'#283344' if active else P)
        d.r(l,ry+45,extent,1,E)
        d.t(idx,ry+28,t[0],12,T if active else M,500,True)
        d.t(tx,ry+28,fit(t[1],status_x-tx-23,13,500),13,T,500)
        if UNREAD.get(t[0]):d.circ(status_x-15,ry+23,4,'#83e6a9')
        d.t(status_x,ry+28,t[2],12,TONES[t[2]],500)
        d.t(due_x,ry+28,t[3],12,T if t[3]!='—' else M,450)
    d.end()
    if ww<380:
        d.r(l,h-15,ww,5,E,rx=2)
        d.r(l,h-15,ww*ww/extent,5,'#555555',rx=2)
    d.end()


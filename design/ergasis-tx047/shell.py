
"""TX-046 desktop context for TX-047 concept states. Fixtures only."""
from shapes import *

DUPLICATE='North Terminal — Warehouse Receiving and Stock Control'
SAMPLE_PATH='/Volumes/Archive/Planning/2026/December/Operations/'+DUPLICATE

def header(d,empty,additional_tab=False):
    g(d,'App-header')
    d.r(0,0,d.w,64,P)
    d.r(0,63,d.w,1,E)
    d.add('<g transform="translate(19 13)">'+asset(ASSETS/'ergasis'/'ergasis-phalanx-v2.svg')+'</g>')
    if not empty:
        d.r(175,0,120,42,S,rx=5)
        d.t(199,26,'QA-001',13,T,600)
        ico(d,'close-tab',274,14,14)
        d.r(183,37,80,2,A)
        if additional_tab:
            d.t(323,26,'QA-002',13,M,500)
            ico(d,'close-tab',398,14,14)
    search_w=min(314,round(d.w*.31))
    x=d.w-search_w-23
    d.r(x+.5,14.5,search_w-1,35,BG,'#353535',5)
    ico(d,'review-search',x+11,24)
    d.t(x+34,37,'Search project',12,M)
    d.add(f'<g transform="translate({d.w-59} 26)">')
    d.p('M4 4H2.5a1.5 1.5 0 1 1 1.5-1.5V9.5a1.5 1.5 0 1 1-1.5-1.5H9.5a1.5 1.5 0 1 1-1.5 1.5V2.5a1.5 1.5 0 1 1 1.5 1.5H4',M,1.05)
    d.end()
    d.t(d.w-43,36,'K',11,M,500)
    d.end()

def sidebar(d,sw,duplicate,empty,duplicate_active=False):
    g(d,'Projects')
    d.r(0,64,sw,d.h-64,P)
    d.r(sw-1,64,1,d.h-64,E)
    rows=[('Taxis','TA',3),('SpaceTake','SP',0)]
    if duplicate:rows=[('Taxis','TA',3),(DUPLICATE,'NO',0),(DUPLICATE,'NO',2)]
    if empty:rows=[]
    for i,(name,abbr,unread) in enumerate(rows):
        y=74+i*48
        if i==(2 if duplicate_active else 0):d.r(10,y,sw-20,43,'#293746',rx=7)
        d.circ(34.5,y+21.5,12.5,'#32495c')
        d.t(34.5,y+25,abbr,10,T,650,False,'middle')
        if unread:
            d.circ(22,y+9,8,RED)
            d.t(22,y+12,str(unread),10,BG,600,True,'middle')
        px=sw-93
        d.t(54,y+26,fit(name,px-60,13),13,T)
        for ix,code,status in [(px,'project-progress','In Progress'),(px+39,'project-review','In Review')]:
            ico(d,code,ix,y+15.5,12)
            d.t(ix+15,y+26,'1' if duplicate_active and i==2 and status=='In Review' else '–',11,TONES[status],400,True)
    ico(d,'add-project',18,d.h-59,14)
    d.t(42,d.h-47,'Add project',13,T,500)
    d.t(17,d.h-13,'Completed  '+('0/0' if empty else '0/2' if duplicate_active else '1/2'),13,M)
    d.end()

def action(d,x,y,width,text,fill,ink,focus=False):
    d.r(x+1,y+1,width-2,32,fill,A if focus else fill,5,2)
    d.t(x+width/2,y+22,text,13,ink,550,False,'middle')

def card(d,sw,failed,comment='',duplicate_active=False):
    g(d,'Pinned-task')
    w=min(d.w-sw-24,864);x=sw+(d.w-sw-w)//2
    l=x+24;r=x+w-24; h=d.h-89
    d.r(x+.5,77.5,w-1,h-1,P,E,9)
    d.icon(l-4,96,'expand',M)
    d.t(l+21,109,fit(DUPLICATE,78,13) if duplicate_active else 'Taxis',13,M)
    extra=42 if duplicate_active else 0
    ico(d,'review-right',l+58+extra,96)
    d.t(l+76+extra,109,'task / QA-001',13,T)
    d.r(l+168+extra,93,69,22,'#283f39',rx=4)
    d.t(l+202+extra,108,'Planned',12,'#c3ecdb',500,False,'middle')
    if not failed:d.t(r-126,109,'Saved',13,A,450,False,'end')
    for i,name in enumerate(['undo','redo']):
        d.r(r-120+i*35,89,30,30,'#282828',rx=5)
        ico(d,name,r-114+i*35,95,18,T if failed and not i else '#777777')
    for i in range(3):d.circ(r-42+4*i,105,1,T)
    ico(d,'close-task',r-11,96)
    offset=0
    if failed:
        g(d,'Save-error')
        d.t(l,140,'Couldn’t save QA-001. Taxis is still in your list.',13,'#ff8888',550)
        action(d,l,154,66,'Retry',A,BG)
        action(d,l+75,154,99,'Copy draft','#303030',T)
        action(d,l+183,154,105,'Discard edit','#40302f','#ffaaa5')
        d.end()
        offset=72
    d.r(x,130+offset,w,1,E)
    d.clip('task-viewport',x+1,131+offset,w-2,d.h-145-offset-(15 if failed else 0))
    if failed:d.add('<g transform="translate(0 -108)">')
    yy=170+offset+(7 if w>800 else 0)
    d.t(l,yy,'Review the final stop on the route',27 if w>800 else 20,T,600)
    yy+=18
    d.r(l,yy,w-48,44,'#202020',rx=7)
    d.t(l+12,yy+27,'New changes · 2' if duplicate_active else 'New changes · 3',13,T,550)
    d.r(r-100,yy+8,88,28,'#282828',rx=5)
    d.t(r-56,yy+27,'Show',12,T,550,False,'middle')
    yy+=77
    for lab,val in [('Status','Planned'),('Due date','Choose date'),('Type','Task'),('Tags','Edit')]:
        d.t(l,yy,lab,13,M)
        d.t(l+132,yy,val,13,T,500)
        yy+=32
    yy-=9
    d.r(l,yy,w-48,1,E)
    d.t(l,yy+26,'Description',13,T,500)
    d.r(l+.5,yy+36.5,w-49,79,P,A if failed else '#353535',6,2 if failed else 1)
    d.t(l+12,yy+62,'Keep the final stop visible when the route map is resized.',13,T)
    d.t(l,yy+146,'Attachments',13,T,500)
    ico(d,'add-project',r-14,yy+135,13)
    yy+=188
    cx=l
    for i,title in enumerate(['Comments','Subtasks','Dependencies','Activity','Review']):
        tw=measure(title,13,550)
        d.t(cx,yy,title,13,T if i==0 else M,550 if i==0 else 450)
        if not i:d.r(cx,yy+11,tw,2,RED)
        cx+=tw+24
    d.r(l,yy+16,w-48,1,E)
    if yy+90<d.h:
        d.circ(l+17,yy+56,17,'#27514d')
        ico(d,'robot',l+7,yy+46,20)
        d.t(l+46,yy+49,'AI',13,'#a8e7dc',550)
        d.t(l+85,yy+49,'18.12.2026  ·  14:05',11,M)
        d.t(l+46,yy+71,'The route map is ready to review.',13,M)
        d.t(r,yy+49,'Reply',12,A,500,False,'end')
    if yy+152<d.h:
        d.r(l,d.h-86,w-136,36,S,'#353535',5)
        d.t(l+12,d.h-63,comment or 'Write a comment…',13,T if comment else M)
        d.r(r-76,d.h-86,76,36,A,rx=5)
        d.t(r-38,d.h-63,'Post',13,BG,550,False,'middle')
    if failed:d.end()
    d.end()
    if d.h<=550:
        d.r(x+w-7,141+offset,3,d.h-173-offset,'#373737',rx=1)
        d.r(x+w-7,141+offset+(48 if failed else 0),3,137,'#686868',rx=1)
    d.end()

def last(d,sw):
    g(d,'Empty-board')
    left=sw+14
    d.r(left,78,62,35,S,rx=5)
    d.r(left,111,62,2,A)
    for dx,title in [(11,'Board'),(82,'Table'),(148,'Timeline')]:
        d.t(left+dx,100,title,13,T if dx==11 else M,600 if dx==11 else 500)
    d.t(left,145,'Board',20,T,600,True)
    d.t(left+68,143,'0 active',11,M)
    d.r(left,162,d.w-left-14,1,E)
    cx=(sw+d.w)//2
    d.t(cx,331,'Connect a project',19,T,600,False,'middle')
    d.t(cx,366,'Connect folder…',13,M,500,False,'middle')
    d.end()


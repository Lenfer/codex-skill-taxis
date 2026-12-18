
from content import *
def drawer(d,x,w,h,pinned=False,focus=False,expanded=False,task='TX-059',stress=False,actions=False,scrolled=False):
    g(d,'Task-details')
    l=x+20;r=x+w-20
    d.r(x,32,w,h-32,S)
    d.r(x,32,1,h-32,E)
    data=next(t for t in DATA if t[0]==task)
    state=data[2]
    fg=TONES[state]; bg={'Backlog':'#28313b','In Progress':'#382e20','In Review':'#332c48'}.get(state,'#27394d')
    g(d,'Task-toolbar')
    right=r
    if pinned:
        d.t(right-53,65,'Hide',12,T,500,False,'middle')
    if focus:d.r(right-28,46,28,28,'none',A,4,2)
    ico(d,'close-task',right-23,51,18,T)
    right-=80 if pinned else 32
    if expanded:d.p(f'M{right-21} 58h5v-5 M{right-7} 58h-5v-5 M{right-21} 62h5v5 M{right-7} 62h-5v5',T)
    else:d.icon(right-22,52,'expand',T)
    right-=30
    if pinned:d.r(right-28,46,28,28,'#203230','#41625e',5)
    d.icon(right-22,52,'pin',A if pinned else T)
    right-=44
    d.r(right+6,51,1,18,'#414141')
    for j in range(3):d.circ(right-19+j*5.5,60,1.3,T)
    ico(d,'redo',right-53,51,18,'#777777')
    ico(d,'undo',right-83,51,18)
    right-=102
    d.t(right,65,'Saved',12,A,450,False,'end')
    cap=right-48
    status_x=min(l+196,cap-92)
    crumb=' / feature / '+task
    name=fit('Taxis Navigation and Reliability' if stress else 'Taxis',status_x-l-measure(crumb,13)-6,13)
    d.t(l,65,name+crumb,13,M)
    d.r(status_x,47,92,26,bg,rx=5)
    d.t(status_x+46,65,state,12,fg,500,False,'middle')
    d.r(l,88,w-40,1,'#393939')
    d.end()
    g(d,'Task-content')
    compact=h<=550
    d.clip('details-scroll',l-3,90,w-34,h-(120 if compact and not scrolled else 100))
    if scrolled:d.add('<g transform="translate(0 -174)">')
    d.t(l,126,data[1],23,T,600)
    count=UNREAD.get(task,0)
    yy=144
    if count:
        d.r(l,yy,w-40,40,'#252525',rx=5)
        d.circ(l+14,yy+20,4,RED)
        d.t(l+28,yy+25,'New changes · '+str(count),13,T,550)
        d.r(r-76,yy+6,70,28,'#323232',rx=5)
        d.t(r-41,yy+25,'Show',12,T,550,False,'middle')
        yy+=52
    field=x+150
    for label,value in [('Status',state),('Due date',data[3]),('Type','Feature'),('Tags',data[4])]:
        d.t(l,yy+19,label,13,M)
        if label=='Status':
            d.r(field,yy,118,28,bg,rx=5)
            d.t(field+12,yy+19,value,13,fg,500)
            ico(d,'review-down',field+94,yy+6,16,fg)
        if label=='Due date':
            d.r(field,yy,118,28,'#303030',rx=5)
            d.t(field+59,yy+19,value,13,T,450,False,'middle')
        if label=='Type':d.t(field+12,yy+19,value,13,T)
        if label=='Tags':
            tw=tagbox(d,field,yy,value,True)
            d.t(field+tw+14,yy+19,'Edit',13,A,500)
        yy+=36 if compact else 40
    yy+=4
    d.r(l,yy,w-40,1,'#393939')
    yy+=27
    d.t(l,yy,'Description',14,T,550)
    lines={'TX-059':['Move Board and Table to the top edge and keep project search on the left.','Keep the selected task in view when the details panel opens.'],
           'TX-050':['Switch between Board and Table without losing the selected task.','Sort and filter by due date, including tasks with no deadline.'],
           'TX-051':['Keep the active task count consistent across Board and Table.','Show the result count while a project search is active.']}
    yy+=24
    for line in lines.get(task,lines['TX-059']):
        d.t(l,yy,line,13,M); yy+=20
    yy+=13
    d.t(l,yy,'Attachments',14,T,550)
    ico(d,'add-project',r-21,yy-11,13)
    if ATTACHMENTS.get(task):
        yy+=26;ico(d,'review-file',l,yy-12);d.t(l+24,yy,'Navigation review.png',13,A)
    yy+=17
    d.r(l,yy,w-40,1,'#393939')
    yy+=29
    cx=l
    for i,title in enumerate(['Comments','Subtasks','Dependencies','Activity','Review']):
        width=measure(title,13,550)
        d.t(cx,yy,title,13,'#ff8181' if i==0 else M,550 if i==0 else 450)
        if not i:d.r(cx,yy+12,width,2,RED)
        cx+=width+30
    yy+=36
    if COMMENTS.get(task):
        for i,(name,stamp,message) in enumerate([('AI','14:05','The workspace layout is ready for review.'),('Owner','14:08','Keep the project list visible beside the selected task.')][:COMMENTS[task]]):
            d.circ(l+17,yy+16,17,'#27514d' if not i else '#303c56')
            ico(d,'robot' if not i else 'owner',l+7,yy+6,20)
            d.t(l+46,yy+12,name,13,'#a8e7dc' if not i else '#c6ddff',550)
            d.t(l+106,yy+12,'18.12.2026  ·  '+stamp,11,M)
            d.t(r-1,yy+12,'Reply',12,A,500,False,'end')
            if i:d.t(r-53,yy+12,'Edit',12,A,500,False,'end')
            d.t(l+46,yy+34,message,13,M)
            yy+=59
    yy=max(yy+16,h-56)
    d.r(l,yy,w-128,36,P,rx=5)
    d.t(l+12,yy+23,'Write a comment…',13,M)
    d.r(r-76,yy,76,36,A,rx=5)
    d.t(r-38,yy+23,'Post',13,BG,550,False,'middle')
    if scrolled:d.end()
    d.end()
    if compact:
        d.r(x+w-6,100,3,h-112,'#373737',rx=1)
        d.r(x+w-6,330 if scrolled else 100,3,208,'#686868',rx=1)
    if actions:
        d.r(right-36,80,138,40,'#282828','#454545',5)
        ico(d,'delete-project',right-25,92)
        d.t(right,105,'Delete task',13,'#ff8888')
    d.end();d.end()


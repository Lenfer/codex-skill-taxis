"""Generate editable review scenes. These are design examples only."""
from pathlib import Path
from html import escape
import xml.etree.ElementTree as ET
import base64, re, json
HOME=Path(__file__).parent
ART=Path('/Users/lenfer/.codex/worktrees/tx049/codex-skill-taxis/design/assets/ergasis')
BG='#101010'; PANEL='#191919'; EDGE='#2b2b2b'; TEXT='#fefefe'; DIM='#b7b7b7'; MINT='#7dd9d0'
BODY='Golos Text'; MONO='JetBrains Mono'; RED='#ff6363'
frags=[]
def add(s):frags.append(s)
def g(name,attrs=''):add(f'<g id="{name}" {attrs}>')
def eg():add('</g>')
def rect(x,y,w,h,fill=BG,r=0,stroke='none',sw=1,attr=''):
    s=0 if stroke=='none' else sw/2
    add(f'<rect x="{x+s:g}" y="{y+s:g}" width="{w-2*s:g}" height="{h-2*s:g}" rx="{max(0,r-s):g}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}" {attr}/>')
def t(x,y,string,size=13,c=TEXT,wt=400,font=BODY,anchor='start',attr=''):
    add(f'<text x="{x:g}" y="{y:g}" font-family="{font}" font-size="{size}" font-weight="{wt}" fill="{c}" text-anchor="{anchor}" {attr}>{escape(str(string))}</text>')
def icon(name,x,y,size=None,opacity=1):
    s=(ART/(name+'.svg')).read_text()
    s=re.sub(r'<title.*?</title>', '',s,flags=re.S)
    s=re.sub(r' (id|role|aria-labelledby)="[^"]*"', '',s)
    if size:
        s=re.sub(r'(width|height)="[^"]*"',fr'\1="{size}"',s,count=2)
    if name=='review-clock':s=re.sub(r'#[a-fA-F0-9]{6}',DIM,s)
    add(s.replace('<svg ',f'<svg x="{x}" y="{y}" opacity="{opacity}" ',1))
def cursor(kind,x,y):
    w,h,hx,hy=(28,40,5,5) if kind=='forbidden' else (32,32,15,16)
    img=base64.b64encode((HOME/'assets'/f'{kind}.png').read_bytes()).decode()
    add(f'<image id="system-cursor-reference" x="{x-hx}" y="{y-hy}" width="{w}" height="{h}" xlink:href="data:image/png;base64,{img}" pointer-events="none"/>')
def filecounts(x,y,files=0,comments=0):
    icon('review-file',x,y); t(x+21,y+12,files,11,DIM); icon('review-comments',x+45,y)
    t(x+66,y+12,comments,11,DIM)
def chip(x,y,txt):
    palette={'Planning':('#311f2c','#f189bb',56),'Documents':('#1e282f','#97c9f1',71),
             'Development':('#30291d','#eab658',78),'Onboarding':('#332943','#e2d5f4',73),
             'Design':('#332943','#e2d5f4',49),'Board':('#1b2c24','#59d499',45),'UI':('#30291d','#eab658',27)}
    bg,fg,w=palette[txt]
    rect(x,y,w,24,bg,6); t(x+8,y+16,txt,10,fg,600)
    return w+6
def tile(x,y,w,num,lines,tags=(),files=0,comments=0,badge=None,split=False,source=False,selected=False,block=False):
    bgw=w-(14 if badge and len(str(badge))>3 else 12); th=89+(len(lines)-1)*16+(36 if tags else 0)+(21 if block else 0)
    h=max(192 if split and selected else 154 if split else 0, th)
    g('tile-'+str(num),f'opacity="{0.69 if source else 1}"')
    rect(x,y,bgw,h,'#211d1c' if selected else PANEL,10 if split else 8,'#b44e4d' if selected else EDGE)
    if badge:
        d=26 if len(str(badge))>3 else 20 if len(str(badge))>2 else 16
        rect(x+bgw-d/2,y-d/2,d,d,RED,d/2);t(x+bgw,y+(3.5 if d==16 else 3),badge,10 if len(str(badge))==1 else 8,BG,600,MONO,'middle')
    tx=x+(14 if split and x==16 else 12); t(tx,y+22,f'TX-{num:03d}',11,DIM,400,MONO)
    ty=y+(51 if split else 46)
    for txt in lines:t(tx,ty,txt,13,TEXT,500);ty+=17 if split else 16
    if block:t(tx,ty+3,'Waiting for input',11,'#efbc72');ty+=21
    if tags:
        xx=tx
        for tag in tags:xx+=chip(xx,ty-1,tag)
        ty+=36
    filecounts(tx,ty+(6 if split else -1),files,comments);eg()
    return h+12
def preview(x,y,title='Plan card manually'):
    gx=x+28 if x+28+184<WIDTH-8 else x-28-184
    gy=y+16 if y+16+62<HEIGHT-8 else y-16-62
    g('drag-preview',f'transform="translate({gx} {gy})" pointer-events="none"')
    rect(0,0,184,62,'#242424',8,'#515151')
    t(12,23,'TX-049',11,DIM,400,MONO);t(12,45,title,13,TEXT,500);eg()
def target(x,y,w,bottom,hover):
    # Top edge is 8 below the visible bottom of the header. The card rows remain untouched.
    g('planned-area')
    rect(x-6,y,w+12,bottom-y,'#161c1c' if hover else 'none',10,MINT if hover else '#4f847e',2 if hover else 1,
         'id="target-outline"')
    eg()
def title(x,baseline,w,name,count,eligible=False):
    t(x,baseline,name,12,MINT if eligible else TEXT,500,attr='data-role="column-name"')
    t(x+w,baseline,count,11,MINT if eligible else DIM,400,anchor='end',attr='data-role="column-count"')
def topbar(w,h):
    rect(0,0,w,h);rect(0,0,w,63,PANEL);rect(0,63,w,1,EDGE)
    icon('ergasis-phalanx-v2',20,13)
    rect(w-337,14,314,36,BG,6,EDGE);icon('review-search',w-326,24);t(w-304,37,'Search project',12,DIM)
    t(w-32,37,'⌘ K',11,DIM,400,'-apple-system','end')
def mark(x,y,enabled=True):
    rect(x,y,116,28,'#203230' if enabled else PANEL,5,'#41625e' if enabled else EDGE)
    t(x+58,y+18,'Mark all as read',12,MINT if enabled else '#858585',anchor='middle')
def boardhead(x,y,count):
    t(x,y,'Board',20,TEXT,700,MONO);t(x+65,y-3,str(count)+' active',11,DIM)
def full(w,h,state,occupied=False):
    moving=state!='idle'
    first=262; last=w-14
    n=9+2*occupied
    rect(0,64,247,h-64,PANEL);rect(247,64,1,h-64,EDGE)
    rect(10,74,228,43,'#283946',7);rect(22,83,25,25,'#384d5e',13);t(34,100,'TX',10,TEXT,600,anchor='middle')
    t(54,101,'Taxis');icon('project-progress',155,90);t(171,100,2,11,'#f2c882',400,MONO)
    icon('project-review',194,90);t(210,100,1,11,'#c3a9fa',400,MONO)
    icon('add-project',18,h-59);t(42,h-46,'Add project');t(17,h-13,'Completed  0/'+str(n),13,DIM)
    rect(first,78,60,35,'#202020',5);rect(first,111,60,2,MINT)
    for i,(x,label) in enumerate([(274,'Board'),(339,'Table'),(399,'Timeline')]):t(x,100,label,13,DIM if i else TEXT,600)
    boardhead(first,144,n);mark(last-116,123);rect(first,161,last-first,1,EDGE)
    wlane=(last-first-48)/5; sx=[first+round((wlane+12)*i) for i in range(6)]
    data=[[(34,['Add keyboard shortcuts'],('Development',),1,2,None),(49,['Plan card manually'],('Board','UI'),0,1,None),(53,['Restore scroll position'],(),0,2,2),(61,['Import task links'],('Documents',),1,0,None),(62,['Check board search'],(),0,0,None)],
          [(24,['Review attachments'],('Design',),2,1,None),(30,['Add file counters'],(),1,4,None)] if occupied else [],
          [(91,['Verify task history'],('Development',),1,2,None),(46,['Open a task in a new tab'],(),0,2,None)],
          [(52,['Confirm release notes'],(),0,1,None)],
          [(29,['Align project badges'],('Design',),0,4,None)]]
    for i,(name,rows) in enumerate(zip(['Backlog','Planned','In Progress','Blocked','In Review'],data)):
        x=sx[i];lw=sx[i+1]-x-12
        g(name.replace(' ','-'));title(x,184,lw,name,len(rows),i==1 and moving)
        if moving and i==1:target(x,192,lw,h-10,state=='hover')
        y=206
        for num,lines,tags,f,c,b in rows:y+=tile(x,y,lw,num,lines,tags,f,c,b,source=num==49 and moving,block=i==3)
        eg()
    if moving:
        px,py={'hover':(sx[1]+23,376 if not occupied else 498),'invalid':(sx[2]+58,460),'eligible':(first+102,369)}[state]
        preview(px,py)
        cursor('move' if state!='invalid' else 'forbidden',px,py)
    return (sx[1],172,sx[2]-sx[1]-12,h-186)
def drawer(x,w,h):
    g('open-editor')
    rect(x,64,w-x,h-64,PANEL);rect(x-1,64,1,h-64,EDGE);rect(x,117,w-x,1,EDGE)
    add(f'<path d="M{x+34} 89v-3h3m4 0h3v3m0 4v3h-3m-4 0h-3v-3" stroke="{DIM}" fill="none"/>')
    icon('open-task-tab',x+64,79);t(x+98,96,'Taxis',13,DIM);icon('review-right',x+136,83,13)
    t(x+152,96,'TX-091');rect(x+208,80,90,22,'#283f39',5);t(x+217,95,'In Progress',12,'#c3ecdb',500)
    t(w-163,96,'Saved',13,MINT,anchor='end')
    for i,a in enumerate(('undo','redo')):
        xx=w-157+i*35;rect(xx,76,30,30,'#262626',6);icon(a,xx+6,82,18,.35)
    for i in range(3):rect(w-78+5*i,90,2,2,DIM,1)
    icon('close-task',w-46,83)
    dx=x+24;dw=w-dx-24;t(dx,163,'Verify task history',27,TEXT,700)
    for i,(l,v) in enumerate([('Status','In Progress'),('Due date','Choose date'),('Tags','Edit')]):
        yy=202+36*i
        if i==0:
            rect(dx,yy-10,10,10,'none',5,DIM);rect(dx+2,yy-8,6,6,DIM,3)
        elif i==1:icon('review-clock',dx,yy-10,11)
        else:add(f'<path d="M{dx} {yy-10}h5l6 6-5 5-6-6z" fill="none" stroke="{DIM}"/>')
        t(dx+18,yy,l,13,DIM);t(dx+142,yy,v,13,TEXT if i==0 else DIM,500 if not i else 400)
    rect(dx,296,dw,1,EDGE);t(dx,322,'Description',13,DIM,500);rect(dx,332,dw,80,PANEL,7,'#373737')
    t(dx+16,362,'Compare the latest status changes with the saved history.',13,TEXT)
    icon('review-file',dx,428,14);t(dx+22,441,'Attachments',13,DIM,500);icon('review-plus',w-53,427)
    for i,(off,s) in enumerate([(12,'Comments'),(101,'Subtasks'),(181,'Dependencies'),(294,'Activity'),(363,'Review')]):
        t(dx+off,490,s,13,DIM if i else TEXT,500)
    rect(dx,504,dw,1,EDGE);rect(dx,502,85,2,RED)
    rect(dx,517,dw,126,PANEL,7,'#373737')
    for i,(off,s) in enumerate([(16,'B'),(47,'I'),(77,'U'),(108,'S'),(134,'List'),(181,'Table')]):t(dx+off,543,s,13,TEXT,600)
    t(w-44,543,'Image',13,TEXT,600,anchor='end');rect(dx+8,555,dw-16,1,EDGE)
    t(dx+12,580,'Please check that the original comments and attachments are still visible.',13,TEXT)
    rect(w-84,603,52,32,RED,5);t(w-58,624,'Post',13,BG,600,anchor='middle')
    eg()
def split(w,h,state,occupied=False):
    wide=w>=1200;px=412 if wide else 228;moving=state!='idle'
    drawer(px,w,h)
    x=16 if wide else 21;tx=18 if wide else 21;right=397 if wide else 205
    boardhead(tx,106,4+occupied)
    mark(222 if wide else 20,86 if wide else 123,False)
    icon('review-left',px-57,93,16,.4);icon('review-right',px-32,93)
    yy=139 if wide else 176
    t(tx+3,yy,'Backlog  3',11,DIM)
    if occupied:t(tx+75,yy,'Planned  1',11,DIM)
    t(tx+(3 if occupied and not wide else 141 if occupied else 75),yy+(26 if occupied and not wide else 0),'In Progress  1',11,DIM)
    line=165 if wide else (222 if occupied else 196);rect(x,line,right-x,1,EDGE)
    baseline=line+22
    title(tx,baseline,184,'Backlog',3)
    y=line+(67 if wide else 66)
    g('backlog-items')
    for num,lines,tags in [(49,['Plan card','manually'],('Board','UI')),(53,['Restore scroll','position'],()),(61,['Import task links'],('Documents',))]:
        y+=tile(x,y,184,num,lines,tags,0,1,split=True,source=moving and num==49)
    eg()
    if h==550: rect(0,h-23,228,23,BG)
    if wide and not moving and not occupied:
        title(213,baseline,184,'In Progress',1)
        tile(213,line+67,184,91,['Verify task','history'],('Development',),1,2,split=True,selected=True)
    q=x+197
    if moving or (wide and occupied):
        g('planned-lane')
        if not wide:
            rect(px,118,w-px,h-118,BG,attr='opacity="0.57" id="editor-dim"')
            rect(q-12,line-12,212,h-line+12,BG,attr='id="floating-panel"')
            rect(q+200,line-12,1,h-line+12,EDGE)
        title(q,baseline,184,'Planned',int(occupied),moving)
        if moving:target(q,baseline+8,184,h-19,state=='hover')
        if occupied:tile(q,line+(67 if wide else 66),184,24,['Review','attachments'],('Design',),2,1,split=True)
        eg()
    if moving:
        hotspot=(q+31,baseline+113 if not occupied else baseline+217) if state=='hover' else (x+73,baseline+110)
        preview(*hotspot);cursor('move',*hotspot)
    return (q,baseline-12,184,h-baseline-11)
def generate(key,w,h,mode,occupied=False,compact=False):
    global WIDTH,HEIGHT
    WIDTH=w;HEIGHT=h
    frags.clear()
    add(f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="{w}" height="{h}" viewBox="0 0 {w} {h}" overflow="hidden">')
    add(f'<title>Ergasis · {key}</title>')
    topbar(w,h)
    targetbox=(split if compact else full)(w,h,mode,occupied)
    add('</svg>');svg=''.join(frags)
    ET.fromstring(svg)
    (HOME/f'{key}.svg').write_text(svg)
    return [w,h,mode,targetbox,svg]
scenes={
    'wide-control':generate('wide-control',1440,900,'idle'),
    'wide-hover':generate('wide-hover',1440,900,'hover'),
    'wide-invalid':generate('wide-invalid',1440,900,'invalid'),
    'wide-occupied':generate('wide-occupied',1440,900,'hover',True),
    'split-control':generate('split-control',1360,850,'idle',False,True),
    'split-eligible':generate('split-eligible',1360,850,'eligible',False,True),
    'split-412':generate('split-412',1360,850,'hover',False,True),
    'narrow-control':generate('narrow-control',1024,850,'idle',False,True),
    'narrow-eligible':generate('narrow-eligible',1024,850,'eligible',False,True),
    'narrow-228':generate('narrow-228',1024,850,'hover',False,True),
    'narrow-occupied':generate('narrow-occupied',1024,850,'hover',True,True),
    'minimum-control':generate('minimum-control',810,550,'idle',False,True),
    'minimum-228':generate('minimum-228',810,550,'hover',False,True)
}
(HOME/'index.html').write_text((HOME/'template.html').read_text().replace('/*SCENES*/',json.dumps(scenes,ensure_ascii=False)))


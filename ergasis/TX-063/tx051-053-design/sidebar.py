from geometry import *
def side(d,sw,h,query='',focus=False,stress=False,project='Taxis',empty=False,total=6):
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
    rows=[('Taxis',1,1,total),('Oddssund',0,2,2),('FoodTrack',1,0,0)]
    if stress:rows[0]=('Taxis Navigation and Reliability',1999,1199,total)
    if empty:rows[0]=('Taxis',0,0,0)
    if project!='Taxis':rows=[('Taxis',1,1,total),('Oddssund',1,1,2),('FoodTrack',1,0,0)]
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


// Review-only gesture. It returns to the chosen frame and never writes a task.
const active={'wide-control':'wide-hover','split-control':'split-412','narrow-control':'narrow-228','minimum-control':'minimum-hover'}
let held=null
scene.addEventListener('pointerdown', e=>{
  if(!data[scene.dataset.frame][3] || e.button!==0 || !e.target.closest('#tile-49'))return
  held={pointer:e.pointerId,base:scene.dataset.frame,x:e.clientX,y:e.clientY,moving:false}
  scene.setPointerCapture(e.pointerId)
  e.preventDefault()
})
function update(e){
  if(!held || e.pointerId!==held.pointer)return
  if(!held.moving){
    if(Math.hypot(e.clientX-held.x,e.clientY-held.y)<8)return
    held.moving=true
    held.frame=active[held.base]??held.base
    show(held.frame)
    scene.querySelector('#system-cursor-reference')?.remove()
    scene.classList.add('in-drag')
  }
  const [w,h,,[lx,ly,lw,lh]]=data[held.frame]
  const box=scene.getBoundingClientRect(),x=e.clientX-box.left,y=e.clientY-box.top
  const accepted=x>=lx-6 && x<lx+lw+6 && y>=ly && y<ly+lh+4
  const ghost=scene.querySelector('#drag-preview')
  ghost.setAttribute('transform','translate('+(x+28+184<=w-8?x+28:x-212)+' '+(y+16+62<=h-8?y+16:y-78)+')')
  const source=scene.querySelector('#tile-49').getBoundingClientRect()
  const onSource=e.clientX>=source.left && e.clientX<source.right && e.clientY>=source.top && e.clientY<source.bottom
  scene.style.cursor=accepted||onSource?'grabbing':'not-allowed'
  const ring=scene.querySelector('#target-outline'),prior=Number(ring.getAttribute('stroke-width'))
  const delta=(accepted?2:1)-prior
  if(delta){
    for(let prop of ['x','y'])ring.setAttribute(prop,Number(ring.getAttribute(prop))+delta/2)
    for(let prop of ['height','width'])ring.setAttribute(prop,Number(ring.getAttribute(prop))-delta)
    ring.setAttribute('stroke-width',accepted?2:1)
  }
  ring.setAttribute('stroke',accepted?'#7dd9d0':'#4f847e')
  ring.setAttribute('fill',accepted?'#161c1c':'none')
  held.accepted=accepted
}
function stop(status){
  if(!held)return
  const {pointer,base,moving,accepted}=held
  held=null
  if(scene.hasPointerCapture(pointer))scene.releasePointerCapture(pointer)
  scene.style.cursor='';scene.classList.remove('in-drag')
  if(!moving)return
  show(base)
  scene.dataset.previewResult=status==='release'&&accepted?'planned':'cancelled'
}
scene.addEventListener('pointermove',update)
scene.addEventListener('pointerup',e=>{update(e);stop('release')})
scene.addEventListener('pointercancel',()=>stop('cancel'))
scene.addEventListener('lostpointercapture',()=>stop('cancel'))
window.addEventListener('blur',()=>stop('cancel'))
window.addEventListener('keydown',e=>{if(e.key==='Escape')stop('cancel')})


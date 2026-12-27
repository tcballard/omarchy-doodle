'use strict';
const $=id=>document.getElementById(id), main=document.querySelector('main');
const W=1600,H=1000, palette={
 night:['#e2e8fa','#82b1ff','#bb9af7','#f58098','#ffc078','#9bd8a2'],
 day:['#273047','#295fc0','#7545be','#c02e54','#bd5a12','#247854']
};
const names=['Ink','Blue','Violet','Rose','Amber','Green'];
const sizes={fine:[1,2,4],pen:[4,6,10],marker:[14,24,38],eraser:[20,44,80]};
const settings={fine:[0,1],pen:[1,1],marker:[4,1],eraser:[0,1]};
let tool='pen', doc, role, connected=false, zoom=1, dx=0, dy=0, scale=1;
let current=null, gesture=null, frame=0, laserTimeout, blocked=false;
const live=new Map(), local=new Map(), touches=new Map();
const cache=document.createElement('canvas'), ink=$('ink');
cache.width=W;cache.height=H;
const ctx=ink.getContext('2d'), base=cache.getContext('2d');
const clamp=(v,a,b)=>Math.max(a,Math.min(b,v));
const id=()=>Array.from(crypto.getRandomValues(new Uint8Array(12)),x=>x.toString(16).padStart(2,'0')).join('');
const focus=()=>document.body.classList.contains('focus');
const editable=()=>connected && !focus();
function layout(){
 const w=main.clientWidth,h=main.clientHeight;
 scale=Math.min(w/W,h/H)*zoom;
 const x=Math.max(0,(W*scale-w)/2),y=Math.max(0,(H*scale-h)/2);
 dx=clamp(dx,-x,x);dy=clamp(dy,-y,y);
 const page=$('page');
 Object.assign(page.style,{width:W*scale+'px',height:H*scale+'px',
  left:((w-W*scale)/2+dx)+'px',top:((h-H*scale)/2+dy)+'px',
  backgroundSize:32*scale+'px '+32*scale+'px'});
 $('fit').firstChild.textContent=Math.round(zoom*100)+'%';
}
function fit(z=1){dx=dy=0;zoom=z;layout()}
new ResizeObserver(()=>{if(current) finish(true);fit()}).observe(main);
function geometry(p){
 let d='M'+p[0]+' '+p[1];
 for(let i=2;i<p.length-2;i+=2)
   d+='Q'+p[i]+' '+p[i+1]+' '+(p[i]+p[i+2])/2+' '+(p[i+1]+p[i+3])/2;
 return d+'L'+p.at(-2)+' '+p.at(-1);
}
function paint(g,s){
 if(s.tool==='clear'){g.clearRect(0,0,W,H);return}
 const p=s.p;
 g.globalCompositeOperation=s.tool==='eraser'?'destination-out':'source-over';
 g.globalAlpha=s.tool==='marker'?.38:1;
 g.fillStyle=g.strokeStyle=palette[doc.paper][s.color];
 g.lineWidth=s.width;g.lineJoin=g.lineCap='round';
 if(p.length===2){
  g.beginPath();g.arc(...p,s.width/2,0,Math.PI*2);g.fill();
 }else g.stroke(new Path2D(geometry(p)));
 g.globalCompositeOperation='source-over';g.globalAlpha=1;
}
function items(){
 let i=doc.index;
 while(i>0 && doc.items[i-1].tool!=='clear')i--;
 return doc.items.slice(i,doc.index);
}
function rebuild(){
 base.clearRect(0,0,W,H);
 for(const s of items())paint(base,s);
 render();
}
function render(){
 if(!frame)frame=requestAnimationFrame(()=>{
  frame=0;
  if(!doc)return;
  ctx.clearRect(0,0,W,H);ctx.drawImage(cache,0,0);
  for(const [k,s] of live)if(!local.has(k))paint(ctx,s);
  for(const s of local.values())paint(ctx,s);
 });
}
let tipTimer;
function follow(s){
 if(!s?.agent)return;
 const tip=$('agentTip'), x=s.p.at(-2)/W, y=s.p.at(-1)/H;
 tip.lastElementChild.textContent=s.offline?'Local':'Agent';
 tip.classList.toggle('flip',x>.91);tip.classList.toggle('above',y>.9);
 tip.style.left=x*100+'%';tip.style.top=y*100+'%';tip.hidden=false;
 clearTimeout(tipTimer);tipTimer=setTimeout(()=>tip.hidden=true,225);
}
function laser(p){
 const b=$('beam');
 b.style.left=p[0]/W*100+'%';b.style.top=p[1]/H*100+'%';b.hidden=false;
 clearTimeout(laserTimeout);laserTimeout=setTimeout(()=>b.hidden=true,650);
}
function resetLive(){
 live.clear();local.clear();touches.clear();gesture=current=null;blocked=false;
 $('agentTip').hidden=true;$('beam').hidden=true;
}
function point(e){
 const r=ink.getBoundingClientRect();
 return [clamp(Math.round((e.clientX-r.left)*W/r.width),0,W),
         clamp(Math.round((e.clientY-r.top)*H/r.height),0,H)];
}
function flush(s){
 if(s!==current)return;
 s.scheduled=false;
 if(!s.sent){
  const {id,tool,width,color}=s;
  send({op:'start',id,tool,width,color,p:s.p.slice(0,2)});s.sent=2;
 }
 while(s.sent<s.p.length){
  const p=s.p.slice(s.sent,s.sent+256);
  send({op:'move',id:s.id,at:s.sent,p});s.sent+=p.length;
 }
}
function finish(cancel=false){
 const s=current;if(!s)return;
 if(cancel){
  if(s.sent)send({op:'cancel',id:s.id,at:s.sent});
  local.delete(s.id);
 }else{
  flush(s);send({op:'end',id:s.id,at:s.sent});
 }
 current=null;render();
}
function pinch(){
 const [a,b]=[...touches.values()];
 return {x:(a[0]+b[0])/2-main.clientWidth/2,y:(a[1]+b[1])/2-main.offsetTop-main.clientHeight/2,
         dist:Math.max(8,Math.hypot(a[0]-b[0],a[1]-b[1]))};
}
// Chromium can swallow the next button click after a fast canvas drag.
// Keep drawing on Pointer Events, but preserve tap-to-exit in presentation mode.
main.addEventListener('touchstart',e=>{
 if(editable()&&e.cancelable)e.preventDefault();
},{passive:false});
main.onpointerdown=e=>{
 if(!connected||focus()||e.button!==0)return;
 main.setPointerCapture(e.pointerId);
 touches.set(e.pointerId,[e.clientX,e.clientY]);
 if(touches.size>1){
  if(current)finish(current.p.length<=6 || performance.now()-current.time<150);
  blocked=true;
  if(touches.size===2)gesture={...pinch(),zoom,dx,dy};
  return;
 }
 if(!editable()||e.target!==ink||blocked)return;
 const p=point(e);
 if(tool==='laser'){laser(p);send({op:'laser',p});return}
 const [color,n]=settings[tool];
 current={id:id(),tool,color,width:sizes[tool][n],p,time:performance.now(),sent:0};
 local.set(current.id,current);
 // Provisional ink is local until a move or lift distinguishes the first finger from a pinch.
 render();
};
function append(e){
 const s=current,p=point(e);
 if(s.p.at(-2)===p[0]&&s.p.at(-1)===p[1])return;
 s.p.push(...p);
 if(!s.sent)flush(s);
 else if(!s.scheduled){s.scheduled=true;requestAnimationFrame(()=>flush(s))}
 render();
 if(s.p.length>=39800)finish();
}
main.onpointermove=e=>{
 if(!touches.has(e.pointerId))return;
 touches.set(e.pointerId,[e.clientX,e.clientY]);
 if(gesture&&touches.size===2){
  const t=pinch(),g=gesture;
  zoom=clamp(g.zoom*t.dist/g.dist,1,5);
  dx=t.x-(g.x-g.dx)*zoom/g.zoom;dy=t.y-(g.y-g.dy)*zoom/g.zoom;
  layout();return;
 }
 if(!editable()||blocked)return;
 if(tool==='laser'){
  const p=point(e);laser(p);send({op:'laser',p});return;
 }
 if(current){
  for(const sample of e.getCoalescedEvents?.()||[])if(current)append(sample);
  if(current)append(e);
 }
};
main.onpointerup=main.onpointercancel=main.onlostpointercapture=e=>{
 if(!touches.delete(e.pointerId))return;
 if(current){
  if(e.type==='pointerup')append(e);
  finish(e.type!=='pointerup');
 }
 if(!touches.size){gesture=null;blocked=false}
};
main.oncontextmenu=e=>e.preventDefault();
main.onwheel=e=>{
 if(!e.ctrlKey||focus())return;
 e.preventDefault();zoom=clamp(zoom*Math.exp(-e.deltaY*.01),1,5);layout();
};
function paperColor(){return getComputedStyle(document.body).getPropertyValue('--paper').trim()}
function imageBox(im){
 const f=Math.min(W/im.naturalWidth,H/im.naturalHeight),w=f*im.naturalWidth,h=f*im.naturalHeight;
 return [(W-w)/2,(H-h)/2,w,h];
}
function svgExport(){
 // Mask the accumulated ink only, so an eraser reveals the original photograph.
 const rect='<rect width="1600" height="1000" fill="';
 let svg='<svg xmlns="http://www.w3.org/2000/svg" width="1600" height="1000" viewBox="0 0 1600 1000">'+rect+paperColor()+'"/>';
 if(doc.image)svg+='<image width="1600" height="1000" href="'+doc.image+'"/>';
 let stack='',defs='',mask=0;
 for(const s of items()){
  const erase=s.tool==='eraser',color=erase?'black':palette[doc.paper][s.color];
  const opacity=s.tool==='marker'?' opacity="0.38"':'';
  const shape=s.p.length===2?
    '<circle cx="'+s.p[0]+'" cy="'+s.p[1]+'" r="'+s.width/2+'" fill="'+color+'"'+opacity+'/>':
    '<path d="'+geometry(s.p)+'" fill="none" stroke="'+color+'" stroke-width="'+s.width+'" stroke-linecap="round" stroke-linejoin="round"'+opacity+'/>';
  if(erase){
   mask++;defs+='<mask id="m'+mask+'" maskUnits="userSpaceOnUse" x="0" y="0" width="1600" height="1000">'+rect+'white"/>'+shape+'</mask>';
   stack='<g mask="url(#m'+mask+')">'+stack+'</g>';
  }else stack+=shape;
 }
 return svg+'<defs>'+defs+'</defs>'+stack+'</svg>';
}
function download(kind){
 const name=doc.name.replace(/[^a-z0-9_-]/gi,'_');
 function save(blob){
  if(!blob){toast('Export failed');return}
  const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download=name+'.'+kind;
  a.click();setTimeout(()=>URL.revokeObjectURL(a.href),30000);
 }
 if(kind==='svg'){save(new Blob([svgExport()],{type:'image/svg+xml'}));return}
 const out=document.createElement('canvas');out.width=W;out.height=H;
 const g=out.getContext('2d');g.fillStyle=paperColor();g.fillRect(0,0,W,H);
 if(doc.image){
  const im=$('picture');
  if(!im.complete||!im.naturalWidth){toast('Wait for the image to load');return}
  g.drawImage(im,...imageBox(im));
 }
 g.drawImage(cache,0,0);out.toBlob(save);
}
$('file').onchange=async e=>{
 const file=e.target.files[0];e.target.value='';if(!file)return;
 try{
  if(file.size>20000000||!['image/png','image/jpeg','image/webp'].includes(file.type))throw Error();
  const im=await createImageBitmap(file);
  const out=document.createElement('canvas'),f=Math.min(1,W/im.width,H/im.height);
  out.width=Math.max(1,Math.round(im.width*f));out.height=Math.max(1,Math.round(im.height*f));
  out.getContext('2d').drawImage(im,0,0,out.width,out.height);im.close();
  let value=out.toDataURL();
  if(value.length>5000000)value=out.toDataURL('image/jpeg',.92);
  send({op:'image',value});
 }catch{toast('Choose a PNG, JPEG or WebP under 20 MB')}
};

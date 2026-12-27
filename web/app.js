'use strict';
const icons={
 undo:'M9 5 3 11l6 6M4 11h11a5 5 0 0 1 0 10h-3',
 redo:'M15 5l6 6-6 6m5-6H9a5 5 0 0 0 0 10h3',
 save:'M12 3v12m-5-5 5 5 5-5M4 15v5h16v-5',
 expand:'M4 9V4h5m6 0h5v5m0 6v5h-5m-6 0H4v-5',
 fit:'M3 8V4h4m10 0h4v4m0 8v4h-4M7 20H3v-4m5-7h8v6H8z',
 more:'M5 12h.1m6.9 0h.1m6.9 0h.1',
 image:'M3 4h18v16H3zM3 17l6-6 5 5 3-3 4 4M15 8h1',
 sun:'M16 12a4 4 0 1 1-8 0 4 4 0 0 1 8 0M12 2v2m0 16v2M2 12h2m16 0h2M5 5l1.5 1.5m11 11L19 19M5 19l1.5-1.5m11-11L19 5',
 moon:'M20 15A9 9 0 0 1 9 4a9 9 0 1 0 11 11Z',
 trash:'M4 6h16M9 6V3h6v3M6 6l1 15h10l1-15M10 10v7m4-7v7',
 close:'M6 6l12 12M6 18 18 6', check:'M4 12l5 5L20 6',
};
const icon=k=>'<svg viewBox="0 0 24 24" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="'+(k==='more'?3.5:1.8)+'" stroke-linecap="round" stroke-linejoin="round"><path d="'+icons[k]+'"/></svg>';
for(const b of document.querySelectorAll('[data-icon]')){
 b.insertAdjacentHTML('afterbegin',icon(b.dataset.icon));b.title=b.getAttribute('aria-label');
}
function button(label,fn,k,cls=''){
 const b=document.createElement('button');
 if(k)b.innerHTML=icon(k);
 b.append(label);b.className=cls;b.onclick=fn;return b;
}
function penShape(k){
 const metal='<linearGradient id="metal-'+k+'"><stop stop-color="var(--muted)"/><stop offset=".28" stop-color="var(--text)"/><stop offset=".62" stop-color="var(--metal)"/><stop offset="1" stop-color="var(--muted)"/></linearGradient>';
 const fill='fill="url(#metal-'+k+')"';
 const body={
  fine:'<path d="M16 18V4h4v14" fill="var(--accent)"/><path d="M14 10h8v7l4 10v44H10V27l4-10Z" '+fill+'/><path d="M10 31h16v6H10z" fill="var(--accent)"/>',
  pen:'<path d="M8 29 16 4q2-4 4 0l8 25v42H8Z" '+fill+'/><path d="M12.6 15 16 4q2-4 4 0l3.4 11Z M8 30h20v7H8z" fill="var(--accent)"/><path d="M8 28h20" stroke="var(--line)"/>',
  marker:'<path d="M9 22V10l18-6v18" fill="var(--accent)"/><path d="M7 17h22v9l3 5v40H4V31l3-5Z" '+fill+'/><path d="M4 32h28v11H4z" fill="var(--accent)"/><path d="M8 26h20" stroke="var(--line)"/>',
  eraser:'<rect x="5" y="5" width="26" height="54" rx="6" fill="var(--warn)"/><path d="M8 20V11q0-3 3-3h14" stroke="var(--text)" fill="none"/><path d="M4 25h28v46H4Z" '+fill+'/><path d="M4 26h28v4H4z" fill="var(--line)"/>',
  laser:'<path stroke="var(--warn)" stroke-width="3" stroke-linecap="round" d="M18 3v17M7 8l3 3m16 0 3-3"/><rect x="10" y="16" width="16" height="18" rx="4" fill="var(--muted)"/><rect x="8" y="22" width="20" height="54" rx="5" '+fill+'/><circle cx="18" cy="36" r="4.5" fill="var(--bg)"/><circle cx="18" cy="36" r="3" fill="var(--warn)"/>'
 };
 return '<svg viewBox="0 0 36 71" aria-hidden="true"><defs>'+metal+'</defs>'+body[k]+'</svg>';
}
const tools={pen:'Pen',fine:'Fineliner',marker:'Highlighter',eraser:'Eraser',laser:'Laser pointer'};
for(const [k,label] of Object.entries(tools)){
 const b=button('',()=>{tool=k;refresh()});
 b.id=k;b.title=label;b.setAttribute('aria-label',label);$('pens').append(b);
}
names.forEach((label,i)=>{
 const b=button('',()=>{
  if(tool==='laser'||tool==='eraser')tool='pen';
  settings[tool][0]=i;refresh();
 });
 b.title=label;b.setAttribute('aria-label',label);b.append(document.createElement('b'));$('colors').append(b);
});
function controls(){
 $('undo').disabled=!doc.index;$('redo').disabled=doc.index===doc.items.length;
}
function refresh(){
 if(!doc)return;
 document.body.classList.toggle('day',doc.paper==='day');
 $('name').textContent=doc.name;$('name').disabled=role!=='host';
 const colors=palette[doc.paper];
 for(const k of Object.keys(tools)){
  $(k).innerHTML=penShape(k);
  $(k).setAttribute('aria-pressed',k===tool);
 }
 [...$('colors').children].forEach((b,i)=>{
  b.style.setProperty('--ink',colors[i]);
  b.setAttribute('aria-pressed',tool!=='eraser'&&settings[tool]?.[0]===i);
 });
 $('width').disabled=tool==='laser';
 const n=sizes[tool]?.[settings[tool]?.[1]]||6;
 $('width').firstChild.style.width=$('width').firstChild.style.height=Math.min(24,4+Math.sqrt(n)*3)+'px';
 controls();
}
let timer;
function toast(msg,time=2500){
 clearTimeout(timer);$('notice').textContent=msg;$('notice').hidden=false;
 timer=setTimeout(()=>$('notice').hidden=true,time);
}
const menu=$('menu'),panel=$('panel'),gate=$('gate');
gate.oncancel=e=>e.preventDefault();
menu.onclick=e=>{if(e.target===menu)menu.close()};
function show(content,anchor){
 panel.replaceChildren(...content);
 menu.className=anchor?'pop':'';
 menu.style.left=menu.style.top='';
 if(!menu.open)menu.showModal();
 if(anchor){
  const r=anchor.getBoundingClientRect();
  menu.style.left=clamp(r.left+r.width/2-menu.offsetWidth/2,10,innerWidth-menu.offsetWidth-10)+'px';
  menu.style.top=clamp(r.top>innerHeight/2?r.top-menu.offsetHeight-14:r.bottom+8,8,innerHeight-menu.offsetHeight-8)+'px';
 }
}
function el(tag,text){const n=document.createElement(tag);n.textContent=text;return n}
function row(...children){const r=el('div','');r.className='row';r.append(...children);return r}
const option=(label,fn,k,cls)=>button(label,()=>{menu.close();fn()},k,cls);
const closeBtn=()=>option('Close',()=>{});
function widthMenu(){
 if(!settings[tool])return;
 show(sizes[tool].map((n,i)=>{
  const b=option(n+' px',()=>{settings[tool][1]=i;refresh()},null,settings[tool][1]===i?'selected':'');
  const bar=el('span','');bar.className='sample';bar.style.width='65%';bar.style.height=Math.min(n,23)+'px';
  b.prepend(bar);return b;
 }),$('width'));
}
$('width').onclick=widthMenu;
$('undo').onclick=()=>send({op:'undo'});
$('redo').onclick=()=>send({op:'redo'});
$('fit').onclick=()=>show([1,1.5,2,3].map(z=>option(z===1?'Fit board':z*100+'%',()=>fit(z),'fit')), $('fit'));
$('reset').onclick=()=>fit();
$('export').onclick=()=>show([option('PNG image',()=>download('png'),'image'),option('SVG drawing',()=>download('svg'),'save')],$('export'));
$('name').onclick=()=>{
 const input=el('input','');input.maxLength=40;input.value=doc.name;input.setAttribute('aria-label','Board name');
 function rename(){send({op:'name',value:input.value.trim()||'Untitled'});menu.close()}
 input.onkeydown=e=>{if(e.key==='Enter')rename()};
 show([el('h2','Board name'),input,row(closeBtn(),button('Rename',rename,null,'primary'))]);input.select();
};
function present(){
 const on=document.body.classList.toggle('focus');
 fit();
 if(on)toast('Tap or press Esc to leave presentation',1600);else $('notice').hidden=true;
}
$('present').onclick=present;
main.onclick=e=>{if(focus()&&e.detail<=1&&zoom===1)present()};
$('more').onclick=()=>{
 const a=[];
 const night=doc.paper==='night';
 a.push(option(night?'Light paper':'Tokyo Night',()=>send({op:'paper',value:night?'day':'night'}),night?'sun':'moon'));
 a.push(option('Choose image…',()=>$('file').click(),'image'));
 if(doc.image)a.push(option('Remove image',()=>send({op:'image',value:''}),'close'));
 a.push(option('Full screen',()=>document.fullscreenElement?document.exitFullscreen():document.documentElement.requestFullscreen().catch(()=>toast('Full screen unavailable')),'expand'));
 a.push(el('hr',''),option('Clear ink',()=>{
  show([el('h2','Clear all ink?'),el('p','Your background stays in place. Undo restores the drawing.'),
        row(closeBtn(),option('Clear ink',()=>send({op:'clear'}),'trash','danger'))]);
 },'trash','danger'));
 if(role==='host'&&$('more').dataset.app==='yes')a.push(option('Close Doodle',()=>{
  if(job||live.size||local.size){toast('Finish drawing first.');return}
  show([el('h2','Close Doodle?'),el('p','The local board reopens next time. Temporary stages are discarded.'),
        row(closeBtn(),option('Exit',()=>send({op:'close_app'}),'close','primary'))]);
 },'close'));
 show(a,$('more'));
};
document.onkeydown=e=>{
 if(menu.open||gate.open||$('askBox').open||!connected)return;
 if(e.key==='Escape'&&!$('busy').hidden){$('stop').click();return}
 if(e.key==='d'&&!$('ask').hidden&&!focus()&&!e.ctrlKey&&!e.metaKey){e.preventDefault();$('ask').click();return}
 if(focus()){if(e.key==='Escape')present();return}
 if(e.ctrlKey||e.metaKey){
  if(e.key.toLowerCase()==='z'&&editable()){e.preventDefault();send({op:e.shiftKey?'redo':'undo'})}
  return;
 }
 if(e.key==='0')fit();
 if(e.key==='p')present();
 if(editable()&&/^[1-5]$/.test(e.key)){tool=Object.keys(tools)[Number(e.key)-1];refresh()}
};
let failed=false;
function status(){
 $('status').textContent=failed?'Save failed':connected?'Local':'Reconnecting';
 document.body.classList.toggle('online',connected&&!failed);
}
const favicon=document.createElement('link');
favicon.rel='icon';
document.head.append(favicon);
function syncScribble(){
 const mark=document.querySelector('svg.brand');
 const color=getComputedStyle(mark).color;
 if(favicon.dataset.color===color)return;
 const svg=mark.cloneNode(true);
 svg.setAttribute('stroke',color);
 svg.setAttribute('viewBox','0 -3 36 36');
 favicon.href='data:image/svg+xml,'+encodeURIComponent(new XMLSerializer().serializeToString(svg));
 favicon.dataset.color=color;
}
syncScribble();
function deviceColors(value){
 if(!/^[0-9a-f]{30}$/i.test(value))return;
 const [bg,text,accent,green,warn]=value.match(/.{6}/g).map(rgb=>'#'+rgb);
 const body=document.body;
 const [r,g,b]=bg.slice(1).match(/../g).map(x=>parseInt(x,16));
 body.style.colorScheme=(r*299+g*587+b*114)>128000?'light':'dark';
 for(const [name,color] of Object.entries({bg,text,accent,green,warn}))
  body.style.setProperty('--'+name,color);
 document.querySelector('meta[name="theme-color"]').content=bg;
 syncScribble();
}
async function syncTheme(){
 if(document.hidden)return;
 try{
  const response=await fetch('/device-theme',{cache:'no-store'});
  if(response.ok)deviceColors((await response.text()).trim());
 }catch{} // Keep the last good palette while the host reconnects.
}
syncTheme();
window.addEventListener('focus',syncTheme);
setInterval(syncTheme,5000);
let token=location.hash.slice(1)||sessionStorage.whiteboard||'', socket, retry;
if(location.hash)history.replaceState(null,'','/');
if(token)sessionStorage.whiteboard=token;
function send(msg){
 if(socket?.readyState===1)socket.send(JSON.stringify(msg));
}
function gateMessage(message){
 if(menu.open)menu.close();
 $('help').textContent=message;
 if(!gate.open)gate.showModal();
}
function forget(){
 connected=false;token='';sessionStorage.removeItem('whiteboard');doc=null;resetLive();
 ctx.clearRect(0,0,W,H);base.clearRect(0,0,W,H);
 $('picture').removeAttribute('src');$('picture').hidden=true;$('name').textContent='Untitled';
 document.body.classList.remove('focus');status();
 gateMessage('Session ended. Reopen Doodle to continue.');
}
function connect(){
 clearTimeout(retry);
 const ws=socket=new WebSocket('ws://'+location.host+'/sync');
 ws.onopen=()=>send({op:'join',token});
 ws.onmessage=e=>receive(JSON.parse(e.data));
 ws.onclose=e=>{
  if(ws!==socket)return;
  connected=false;status();resetAsk();
  if(e.code===4003||!token){forget();return}
  const interrupted=local.size>0;resetLive();render();
  if(interrupted)toast('Connection lost. Check the last stroke after reconnecting.',6000);
  if(menu.open)menu.close();
  retry=setTimeout(()=>connect(),750);
 };
}
function picture(){
 const im=$('picture');im.hidden=!doc.image;
 if(doc.image)im.src=doc.image;else im.removeAttribute('src');
}
let boardRev=0;
function receive(m){
 if(m.rev!==undefined&&m.op!=='saved')boardRev=m.rev;
 switch(m.op){
 case 'assistant':assistantEvent(m);break;
 case 'ready':
  $('more').dataset.app=m.app?'yes':'no';
  $('picker').hidden=!m.agents;
  $('engine').value=m.agents?'agent':'offline';
  $('ask').dataset.tiny=m.tiny?'on':'off';
  $('ask').querySelector('span').textContent=m.mic?'Voice draw':'Quick draw';
  $('ask').hidden=!m.assistant;$('ask').dataset.voice=m.mic?'on':'off';
  resetLive();doc=m.doc;role=m.role;connected=true;failed=m.failed;
  for(const s of m.active)live.set(s.id,s);
  gate.close();picture();rebuild();refresh();status();layout();break;
 case 'start':live.set(m.s.id,m.s);follow(m.s);render();break;
 case 'move':live.get(m.id)?.p.push(...m.p);follow(live.get(m.id));render();break;
 case 'cancel':live.delete(m.id);local.delete(m.id);render();break;
 case 'clear':
 case 'end':{
  const s=m.op==='clear'?{id:m.id,tool:'clear'}:live.get(m.id);
  if(!s){socket.close();return}
  doc.items.splice(doc.index);doc.items.push(s);doc.index++;
  live.delete(m.id);local.delete(m.id);
  paint(base,s);render();controls();break;
 }
 case 'index':doc.index=m.value;rebuild();controls();break;
 case 'paper':doc.paper=m.value;rebuild();refresh();break;
 case 'image':doc.image=m.value;picture();break;
 case 'name':doc.name=m.value;refresh();break;
 case 'laser':laser(m.p);break;
 case 'saved':failed=false;status();break;
 case 'error':
  if(m.message.includes('save')){failed=true;status()}
  if(local.size){local.clear();current=null;render()}
  toast(m.message,5000);break;
 }
}
if(token){gateMessage('Opening board…');connect()}
else forget();

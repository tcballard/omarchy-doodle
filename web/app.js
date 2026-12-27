'use strict';
const icons={
 drop:'M21 3 3 10l8 3 3 8zM11 13 21 3',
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
 screen:'M3 4h18v13H3zM8 21h8m-4-4v4',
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
function penShape(k,color){
 const metal='<linearGradient id="metal-'+k+'"><stop stop-color="#8b96af"/><stop offset=".28" stop-color="#f5f7ff"/><stop offset=".62" stop-color="#d9dfef"/><stop offset="1" stop-color="#818aa2"/></linearGradient>';
 const fill='fill="url(#metal-'+k+')"';
 const body={
  fine:'<path d="M16 18V4h4v14" fill="'+color+'"/><path d="M14 10h8v7l4 10v44H10V27l4-10Z" '+fill+'/><path d="M10 31h16v6H10z" fill="'+color+'"/>',
  pen:'<path d="M8 29 16 4q2-4 4 0l8 25v42H8Z" '+fill+'/><path d="M12.6 15 16 4q2-4 4 0l3.4 11Z M8 30h20v7H8z" fill="'+color+'"/><path d="M8 28h20" stroke="#7986a3"/>',
  marker:'<path d="M9 22V10l18-6v18" fill="'+color+'"/><path d="M7 17h22v9l3 5v40H4V31l3-5Z" '+fill+'/><path d="M4 32h28v11H4z" fill="'+color+'"/><path d="M8 26h20" stroke="#8893ab"/>',
  eraser:'<rect x="5" y="5" width="26" height="54" rx="6" fill="#f7acb9"/><path d="M8 20V11q0-3 3-3h14" stroke="#ffdee5" fill="none"/><path d="M4 25h28v46H4Z" '+fill+'/><path d="M4 26h28v4H4z" fill="#a26f87"/>',
  laser:'<path stroke="#ff798e" stroke-width="3" stroke-linecap="round" d="M18 3v17M7 8l3 3m16 0 3-3"/><rect x="10" y="16" width="16" height="18" rx="4" fill="#8993ad"/><rect x="8" y="22" width="20" height="54" rx="5" '+fill+'/><circle cx="18" cy="36" r="4.5" fill="#634957"/><circle cx="18" cy="36" r="3" fill="#ff647e"/>'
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
 document.body.classList.toggle('view',role==='view');
 $('name').textContent=doc.name;$('name').disabled=role!=='host';
 $('link').disabled=role!=='host';$('export').hidden=role==='view';
 const colors=palette[doc.paper];
 for(const k of Object.keys(tools)){
  $(k).innerHTML=penShape(k,colors[settings[k]?.[0]]);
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
 if(role!=='view'){
  const night=doc.paper==='night';
  a.push(option(night?'Light paper':'Tokyo Night',()=>send({op:'paper',value:night?'day':'night'}),night?'sun':'moon'));
 }
 if(role==='host'){
  a.push(option('Choose image…',()=>$('file').click(),'image'));
  if(doc.image)a.push(option('Remove image',()=>send({op:'image',value:''}),'close'));
 }
 a.push(option('Full screen',()=>document.fullscreenElement?document.exitFullscreen():document.documentElement.requestFullscreen().catch(()=>toast('Full screen unavailable')),'expand'));
 if(role!=='view')a.push(el('hr',''),option('Clear ink',()=>{
  show([el('h2','Clear all ink?'),el('p','Your background stays in place. Undo restores the drawing.'),
        row(closeBtn(),option('Clear ink',()=>send({op:'clear'}),'trash','danger'))]);
 },'trash','danger'));
 if(role==='host'&&$('more').dataset.app==='yes')a.push(option('Close Whiteboard',()=>{
  if(job||live.size||local.size||dropState==='sending'){toast('Finish drawing or sending first.');return}
  show([el('h2','Close Whiteboard?'),el('p','This ends live sharing. The local board reopens next time. Temporary stages are discarded.'),
        row(closeBtn(),option('Exit',()=>send({op:'close_app'}),'close','primary'))]);
 },'close'));
 show(a,$('more'));
};
document.onkeydown=e=>{
 if(menu.open||gate.open||$('askBox').open||!connected)return;
 if(e.key==='Escape'&&!$('busy').hidden){$('stop').click();return}
 if(e.key==='d'&&!$('ask').hidden&&!focus()&&!e.ctrlKey&&!e.metaKey){$('ask').click();return}
 if(focus()){if(e.key==='Escape')present();return}
 if(e.ctrlKey||e.metaKey){
  if(e.key.toLowerCase()==='z'&&editable()){e.preventDefault();send({op:e.shiftKey?'redo':'undo'})}
  return;
 }
 if(e.key==='0')fit();
 if(e.key==='p')present();
 if(editable()&&/^[1-5]$/.test(e.key)){tool=Object.keys(tools)[Number(e.key)-1];refresh()}
};
let devices,sharing=false,failed=false;
function status(){
 let label='Reconnecting';
 if(connected){
  if(role==='host'){
   const n=devices?.devices.filter(d=>d.online).length||0;
   label=n?n+' connected':devices?.url?'Pair device':'Local';
  }else label=role==='view'?'View only':'Live';
  if(failed)label='Save failed';
 }
 $('status').textContent=label;document.body.classList.toggle('online',connected&&!failed);
}
function deviceMenu(){
 sharing=true;
 const a=[el('h2','Devices')];
 if(!devices?.url)a.push(el('p','Saved on this device. Send a picture without giving anyone access to your board.'),
    option('Send a picture',openDrop,'drop','selected'),
    button('Start live sharing…',()=>{send({op:'networks'})},'screen'));
 else{
  a.push(el('p',devices.url));
  if(devices.fingerprint){
   const details=el('details','');
   details.append(el('summary','Connect another screen'),el('p','Use the public host.pem on the second device. Compare its SHA-256 fingerprint before pairing.'),el('code',devices.fingerprint.match(/../g).join(':')));
   a.push(details);
  }
  if(devices.code){
   a.push(el('output',devices.code.slice(0,4)+' '+devices.code.slice(4)),el('p','Enter this one-use code on the other device within 90 seconds.'));
  }
  for(const id of devices.pending){
   a.push(el('p','Match request '+id+' on both screens.'),
    row(...['draw','view'].map(role=>button(role==='draw'?'Allow drawing':'View only',()=>send({op:'approve',role,id}),null,'selected'))),
    button('Reject',()=>send({op:'reject',id}),'close','danger'));
  }
  if(!devices.pending.length&&devices.devices.length<8)a.push(button('New pairing code',()=>send({op:'invite'}),'screen','selected'));
  for(const d of devices.devices)a.push(el('hr',''),el('p',d.id+' · '+(d.role==='draw'?'Drawing':'View only')+' · '+(d.online?'Online':'Offline')),
    button('Revoke '+d.id,()=>send({op:'revoke',id:d.id}),'close','danger'));
  a.push(el('hr',''),option('Stop sharing',()=>send({op:'stop'}),'close','danger'));
 }
 a.push(closeBtn());show(a);
}
menu.onclose=()=>{if(!menu.open)sharing=false};
$('link').onclick=deviceMenu;
const host=location.protocol==='http:';
let token=location.hash.slice(1)||sessionStorage.whiteboard||'', socket, retry;
if(location.hash)history.replaceState(null,'','/');
if(host&&token)sessionStorage.whiteboard=token;
function send(msg){
 if(socket?.readyState===1)socket.send(JSON.stringify(msg));
}
function gateMessage(message,form=false){
 if(menu.open)menu.close();
 $('help').textContent=message;$('key').hidden=!form;
 if(!gate.open)gate.showModal();
}
function forget(){
 connected=false;token='';sessionStorage.removeItem('whiteboard');doc=null;resetLive();
 ctx.clearRect(0,0,W,H);base.clearRect(0,0,W,H);
 $('picture').removeAttribute('src');$('picture').hidden=true;$('name').textContent='Untitled';
 document.body.classList.remove('focus');status();
 gateMessage(host?'Reopen the private link printed on the host.':'Access ended or code invalid. Get a new code on the host.',!host);
}
function connect(code){
 clearTimeout(retry);
 const ws=socket=new WebSocket((host?'ws':'wss')+'://'+location.host+'/sync');
 ws.onopen=()=>send({op:'join',token,code});
 ws.onmessage=e=>receive(JSON.parse(e.data));
 ws.onclose=e=>{
  if(ws!==socket)return;
  connected=false;dropState='';status();resetAsk();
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
 case 'networks':{
  if(!sharing||!menu.open)break;
  const entries=Object.entries(m.choices);
  const a=[el('h2','Share this board live'),el('p',m.error||(entries.length?'Choose a trusted network. Paired devices can see the background and ink history until you stop sharing.':'No private Wi-Fi address found.'))];
  for(const [ip,name] of entries){
   const b=button('Share on '+name+' · '+ip,()=>{
    b.disabled=true;b.textContent='Starting…';send({op:'start_share',ip});
   },'screen','selected');
   a.push(b);
  }
  show([...a,closeBtn()]);break
 }
 case 'taildrop':dropEvent(m);break;
 case 'assistant':assistantEvent(m);break;
 case 'pending':gateMessage('Match '+m.id+' on the host and approve access.');break;
 case 'ready':
  $('drop').hidden=m.role!=='host';$('more').dataset.app=m.app?'yes':'no';
  $('engine').hidden=!m.agents;
  $('engine').value=m.agents?'agent':'offline';
  $('ask').dataset.tiny=m.tiny?'on':'off';
  $('ask').querySelector('span').textContent=m.mic?'Voice draw':'Quick draw';
  $('ask').hidden=!m.assistant;$('ask').dataset.voice=m.mic?'on':'off';
  resetLive();doc=m.doc;role=m.role;connected=true;failed=m.failed;
  if(m.token)sessionStorage.whiteboard=token=m.token;
  for(const s of m.active)live.set(s.id,s);
  gate.close();picture();rebuild();refresh();status();layout();break;
 case 'devices':
  devices=m;status();
  if(sharing||devices.pending.length)deviceMenu();
  break;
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
$('connect').onsubmit=e=>{
 e.preventDefault();const code=$('code').value.replace(/ /g,'');$('code').value='';
 gateMessage('Requesting access…');connect(code);
};
if(token){gateMessage('Opening board…');connect()}
else if(host)forget();
else gateMessage('On the host, tap Pair device or the connected count, then New pairing code.',true);

// A snapshot is separate from the live board. Always confirm the actual recipient.
let dropState='',dropVersion=0;
function openDrop(){
 if(!connected||role!=='host')return;
 sharing=false;
 if(dropState==='sending'){toast('Already sending a picture.');return}
 dropState='listing';
 show([el('h2','Send a picture'),el('p','Checking Taildrop devices…'),closeBtn()]);
 send({op:'targets'});
}
$('drop').onclick=openDrop;
function confirmDrop(ip,name){
 const version=boardRev;
 if(live.size||local.size||job){toast('Finish drawing before sending.');return}
 const img=el('img','');img.className='preview';img.alt='Picture to send';
 const submit=button('Send PNG',()=>{
  if(!connected||boardRev!==version||live.size||local.size||job){menu.close();toast('Board changed. Review the picture again.');return}
  dropState='sending';
  send({op:'send_png',ip,png:img.src.split(',')[1],rev:version});
  menu.close();toast('Sending to '+name+'…',60000);
 },'drop','primary');
 submit.disabled=true;
 show([el('h2','Send to '+name+'?'),el('small',ip),img,el('p','PNG · 1600 × 1000 · Includes the background. No undo history or audio.'),row(closeBtn(),submit)]);
 download('png',blob=>{
  const reader=new FileReader();
  reader.onload=()=>{img.src=reader.result;submit.disabled=false};
  reader.readAsDataURL(blob);
 });
}
function dropEvent(m){
 const visible=dropState==='listing'&&menu.open&&!sharing;
 dropState='';
 if(m.sent){toast('Sent to '+m.sent+' · '+m.filename,5000);return}
 if(!visible){if(m.error)toast(m.error,6000);return}
 const list=Object.entries(m.peers||{});
 const a=[el('h2','Send a picture'),el('p',m.error||(list.length?'Choose your device on Tailscale.':'No online devices found. Check that Taildrop is enabled and both devices use your account.'))];
 for(const [ip,name] of list){
  const b=button(name,()=>confirmDrop(ip,name),'screen','peer');b.setAttribute('aria-label','Send to '+name);
  b.append(el('small',ip));a.push(b);
 }
 a.push(el('hr',''),row(closeBtn(),button('Refresh',openDrop,null,'selected')));
 show(a);
}

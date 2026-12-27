'use strict';
const askBox=$('askBox'),field=$('description'),mic=$('record'),busy=$('busy');
let backend='';
let recorder=null,transcribing=false,job=false,serial=0;
function privacy(){
 const sharing=!$('mode').hidden&&$('mode').value==='add';
 $('privacy').textContent=sharing?
  'Your agent receives your words and a preview of the ink. The background is excluded.':
  'Only your request goes to the agent. The board and audio stay local.';
}
function openAsk(message=''){
 if(!connected||role!=='host'||job||$('ask').hidden)return;
 backend='';
 mic.disabled=$('go').disabled=true;
 askBox.querySelector('h2').textContent='Checking agent…';
 send({op:'identify'});
 const enabled=$('ask').dataset.voice==='on';
 $('hands').hidden=!enabled;
 mic.hidden=!enabled;
 $('micStatus').textContent=message;
 $('mode').hidden=!items().length;
 privacy();
 if(!askBox.open)askBox.showModal();
 field.focus();
}
$('mode').onchange=privacy;
$('ask').onclick=()=>openAsk();
function releaseMic(){
 const r=recorder;recorder=null;
 serial++;
 if(r){
  clearTimeout(r.timeout);
  r.stream?.getTracks().forEach(track=>track.stop());
  r.node?.disconnect();r.context?.close().catch(()=>{});
 }
 mic.classList.remove('recording');mic.querySelector('span').textContent='Dictate';
 mic.disabled=$('go').disabled=false;
}
function resetAsk(){
 releaseMic();job=transcribing=false;askBox.close();busy.hidden=true;
 $('ask').disabled=false;
}
function dismiss(){
 if(transcribing)send({op:'interrupt'});
 transcribing=false;releaseMic();askBox.close();
}
$('dismiss').onclick=dismiss;
askBox.oncancel=e=>{e.preventDefault();dismiss()};
field.onkeydown=e=>{
 if(e.key==='Enter'&&!e.shiftKey&&!e.isComposing){
  e.preventDefault();if(!$('go').disabled)$('request').requestSubmit();
 }
};
function progress(text,drawing=false){
 job=true;$('ask').disabled=true;busy.hidden=false;busy.firstChild.textContent=text;
 busy.classList.toggle('inProgress',drawing);
}
$('stop').onclick=()=>send({op:'interrupt'});
$('request').onsubmit=e=>{
 e.preventDefault();
 if(!backend||job||transcribing||recorder||!field.value.trim()||!connected)return;
 const mode=$('mode').hidden?'new':$('mode').value;
 const req={op:'ask',backend,text:field.value.trim(),seconds:Number($('speed').value),mode,rev:boardRev};
 if(mode==='add'&&backend!=='codex'){
  // Describe only pixels still visible after erasing. Never attach the slide or undo history.
  const rgba=base.getImageData(0,0,W,H).data;
  const rows=Array.from({length:63},()=>Array(100).fill('.'));
  for(let y=0;y<H;y++)for(let x=0;x<W;x++){
   if(rgba[4*(y*W+x)+3])rows[y>>4][x>>4]='#';
  }
  req.thumbnail=rows.map(row=>row.join('')).join('\n');
 }else if(mode==='add'){
  const img=document.createElement('canvas');img.width=800;img.height=500;
  const g=img.getContext('2d');g.fillStyle=paperColor();g.fillRect(0,0,800,500);g.drawImage(cache,0,0,800,500);
  req.thumbnail=img.toDataURL().split(',')[1];
 }
 send(req);askBox.close();progress('Preparing drawing · '+backend+'…');
};
function assistantEvent(m){
 switch(m.state){
 case 'identity':
  if(!askBox.open)return;
  backend=m.backend;
  const label={claude:'Claude',codex:'Codex',grok:'Grok',pi:'Pi',local:'local model',opencode:'OpenCode'}[backend]||backend;
  askBox.querySelector('h2').textContent=backend?'Ask '+label:'Ask agent';
  mic.disabled=$('go').disabled=!backend;
  if(!backend)$('micStatus').textContent=m.message;
  break;
 case 'thinking':progress('Preparing drawing · '+backend+'…');break;
 case 'drawing':progress('Drawing · '+m.count+' strokes',true);break;
 case 'transcribing':$('micStatus').textContent='Transcribing on the XPS…';break;
 case 'transcript':
  if(!transcribing||!askBox.open)return;
  transcribing=false;mic.disabled=$('go').disabled=false;
  field.value=m.text;$('micStatus').textContent='';field.focus();
  if($('autoDraw').checked)$('request').requestSubmit();
  break;
 case 'failure':
  job=transcribing=false;busy.hidden=true;
  $('ask').disabled=mic.disabled=$('go').disabled=false;
  if(menu.open)menu.close();
  openAsk(m.message);break;
 case 'stopped':case 'done':
  job=transcribing=false;busy.hidden=true;$('ask').disabled=false;
  if(m.state==='done')field.value='';
  break;
 }
}
function finishSpeech(){
 const r=recorder;
 if(!r)return;
 releaseMic();
 if(!r.voice){$('micStatus').textContent='No speech detected. Try again or type your request.';return}
 let raw='';
 for(const block of r.blocks)raw+=String.fromCharCode(...new Uint8Array(block.buffer));
 transcribing=true;mic.disabled=$('go').disabled=true;
 send({op:'dictate',audio:btoa(raw)});
}
mic.onclick=async()=>{
 if(recorder){finishSpeech();return}
 const r=recorder={blocks:[],voice:false,quiet:0};
 const index=++serial;
 try{
  $('go').disabled=mic.disabled=true;
  $('micStatus').textContent='Waiting for microphone access…';
  r.context=new AudioContext({sampleRate:16000});
  await r.context.resume();
  const stream=await navigator.mediaDevices.getUserMedia({audio:{channelCount:1,noiseSuppression:true}});
  if(index!==serial){stream.getTracks().forEach(t=>t.stop());return}
  r.stream=stream;
  await r.context.audioWorklet.addModule('/mic.js');
  if(index!==serial)return;
  r.node=new AudioWorkletNode(r.context,'whiteboard-pcm');
  r.node.port.onmessage=e=>{
   if(recorder!==r)return;
   const samples=e.data;
   const level=Math.sqrt(samples.reduce((s,v)=>s+v*v,0)/samples.length);
   r.blocks.push(Int16Array.from(samples,x=>Math.round(Math.max(-1,Math.min(1,x))*32767)));
   if(level>.012){r.quiet=0;r.voice=true}else r.quiet++;
   if((r.voice&&r.quiet>=11)||r.blocks.length>=233)finishSpeech();
  };
  r.context.createMediaStreamSource(stream).connect(r.node);
  r.node.connect(r.context.destination);
  r.timeout=setTimeout(finishSpeech,30000);
  mic.disabled=false;mic.classList.add('recording');mic.querySelector('span').textContent='Finish';
  $('micStatus').textContent='Listening on the XPS · pause when finished';
 }catch{
  if(serial!==index)return;
  releaseMic();$('micStatus').textContent='Microphone unavailable. Check browser permissions or use dictation in the text box.';
 }
};
document.addEventListener('visibilitychange',()=>{if(document.hidden&&recorder){releaseMic();$('micStatus').textContent='Recording stopped.'}});
window.addEventListener('pagehide',releaseMic);

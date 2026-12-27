'use strict';
const askBox=$('askBox'),field=$('description'),mic=$('record'),busy=$('busy');
let backend='',speech=null,speechTimeout;
const offline=()=>$('engine').value==='offline';
const tiny=()=>$('ask').dataset.tiny==='on';
for(const text of ['Blue circle','Green arrow','Rocket','Omarchy logo']){
 const b=button(text,()=>{field.value='Draw '+(text==='Omarchy logo'?'the ':'a ')+text.toLowerCase();field.focus()});
 b.type='button';$('ideas').append(b);
}
function releaseWorker(){
 clearTimeout(speechTimeout);speech?.terminate();speech=null;
}
function speechError(){
 releaseWorker();
 if(!askBox.open)return;
 transcribing=false;releaseMic();
 $('micStatus').textContent='TinyASR could not read this recording. Check the voice files or type your request.';
}
function worker(){
 if(!speech){
  speech=new Worker('/speech.js');
  speech.onerror=speechError;
  speech.onmessage=({data})=>{
   clearTimeout(speechTimeout);
   if(data.error){speechError();return}
   if(!transcribing||!askBox.open)return;
   if(!data.text){
    transcribing=false;releaseMic();$('micStatus').textContent='No words recognised. Try again.';return
   }
   assistantEvent({state:'transcript',text:data.text,ms:data.ms});
  };
 }
 return speech;
}
let recorder=null,transcribing=false,job=false,serial=0;
function privacy(){
 if(offline()){
  $('privacy').textContent='Shapes, arrows, a rocket or the Omarchy wordmark. Voice and text stay on this device.';
  return
 }
 const sharing=!$('mode').hidden&&$('mode').value==='add';
 $('privacy').textContent=sharing?
  'Your agent receives your words and a preview of the ink. The background is excluded.':
  'Only your request goes to the agent. The board and audio stay local.';
}
function openAsk(message=''){
 if(!connected||role!=='host'||job||$('ask').hidden)return;
 backend='';
 mic.disabled=$('go').disabled=true;
 askBox.querySelector('h2').textContent=offline()?'Draw on this device':'Checking agent…';
 $('ideas').hidden=!offline();
 $('speed').querySelector('[value="1"]').disabled=!offline();
 if(!message)$('mode').value='add';
 if(!message&&$('speed').dataset.mode!==$('engine').value){$('speed').value=offline()?'1':'10';$('speed').dataset.mode=$('engine').value}
 $('engine').disabled=false;
 field.placeholder=offline()?'Draw a blue circle on the left and a green star on the right…':'Draw a sailboat crossing a moonlit bay…';
 send({op:'identify',offline:offline()});
 const enabled=$('ask').dataset.voice==='on';
 $('hands').hidden=!enabled;
 mic.hidden=!enabled;
 $('micStatus').textContent=message||(!enabled?'Run ./setup-voice once to enable offline dictation.':'');
 $('autoDraw').checked=false;
 $('mode').hidden=!items().length;
 privacy();
 if(!askBox.open)askBox.showModal();
 if(!enabled||matchMedia('(pointer:fine)').matches)field.focus();else mic.focus();
}
$('engine').onchange=()=>{if(!recorder&&!transcribing){$('autoDraw').checked=false;openAsk()}};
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
 $('engine').disabled=false;mic.classList.remove('recording');mic.querySelector('span').textContent='Dictate';
 mic.disabled=$('go').disabled=false;
}
function resetAsk(){
 releaseWorker();releaseMic();job=transcribing=false;askBox.close();busy.hidden=true;
 $('ask').disabled=false;
}
function dismiss(){
 if(transcribing){if(tiny())releaseWorker();else send({op:'interrupt'})}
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
 if(backend==='offline'){
  const command=req.text.toLowerCase().replace(/^(undo|redo) the last stroke/,'$1').replace(/[.!?]+$/,'').trim();
  if(['undo','redo'].includes(command)){send({op:command});askBox.close();field.value='';return}
  if(['clear','clear board','clear the board','clear ink'].includes(command)){
   askBox.close();
   show([el('h2','Clear all ink?'),el('p','Your background stays in place. Undo restores the drawing.'),
    row(closeBtn(),option('Clear ink',()=>{send({op:'clear'});field.value=''},'trash','danger'))]);return
  }
 }else if(mode==='add'&&backend!=='codex'){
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
  if((m.backend==='offline')!==offline())return;
  backend=m.backend;
  const label={claude:'Claude',codex:'Codex',grok:'Grok',pi:'Pi',local:'local model',opencode:'OpenCode'}[backend]||backend;
  askBox.querySelector('h2').textContent=offline()?'Draw on this device':backend?'Ask '+label:'Ask agent';
  mic.disabled=$('go').disabled=!backend;
  if(!backend)$('micStatus').textContent=m.message;
  break;
 case 'thinking':progress('Preparing drawing · '+backend+'…');break;
 case 'drawing':progress('Drawing · '+m.count+' strokes',true);break;
 case 'transcribing':$('micStatus').textContent='Transcribing on this device…';break;
 case 'transcript':
  if(!transcribing||!askBox.open)return;
  transcribing=false;mic.disabled=$('go').disabled=false;
  $('engine').disabled=false;
  field.value=m.text;$('micStatus').textContent=m.ms!==undefined?'TinyASR · '+m.ms+' ms · Check the words before drawing.':'';
  if(!matchMedia('(pointer:coarse)').matches)field.focus();
  if($('autoDraw').checked&&($('mode').hidden||$('mode').value!=='replace'))$('request').requestSubmit();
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
 if(tiny()){
  transcribing=true;$('engine').disabled=mic.disabled=$('go').disabled=true;
  $('micStatus').textContent='Transcribing with TinyASR…';
  const samples=new Float32Array(r.blocks.length*2048);
  r.blocks.forEach((b,i)=>samples.set(b,i*2048));
  speechTimeout=setTimeout(speechError,90000);
  worker().postMessage({samples},[samples.buffer]);return
 }
 let raw='';
 for(const block of r.blocks)raw+=String.fromCharCode(...new Uint8Array(block.buffer));
 transcribing=true;$('engine').disabled=mic.disabled=$('go').disabled=true;
 send({op:'dictate',audio:btoa(raw)});
}
mic.onclick=async()=>{
 if(recorder){finishSpeech();return}
 const r=recorder={blocks:[],voice:false,quiet:0};
 const index=++serial;
 try{
  $('engine').disabled=$('go').disabled=mic.disabled=true;
  $('micStatus').textContent='Waiting for microphone access…';
  r.context=new AudioContext({sampleRate:16000});
  await r.context.resume();
  const stream=await navigator.mediaDevices.getUserMedia({audio:{channelCount:1,noiseSuppression:true}});
  if(index!==serial){stream.getTracks().forEach(t=>t.stop());return}
  r.stream=stream;
  if(r.context.sampleRate!==16000)throw Error('Unsupported sampling rate');
  if(tiny())worker().postMessage({warm:true});
  await r.context.audioWorklet.addModule('/mic.js');
  if(index!==serial)return;
  r.node=new AudioWorkletNode(r.context,'whiteboard-pcm');
  r.node.port.onmessage=e=>{
   if(recorder!==r)return;
   const samples=e.data;
   const level=Math.sqrt(samples.reduce((s,v)=>s+v*v,0)/samples.length);
   r.blocks.push(tiny()?samples:Int16Array.from(samples,x=>Math.round(Math.max(-1,Math.min(1,x))*32767)));
   if(level>.012){r.quiet=0;r.voice=true}else r.quiet++;
   if((r.voice&&r.quiet>=11)||r.blocks.length>=233)finishSpeech();
  };
  r.context.createMediaStreamSource(stream).connect(r.node);
  r.node.connect(r.context.destination);
  r.timeout=setTimeout(finishSpeech,30000);
  mic.disabled=false;mic.classList.add('recording');mic.querySelector('span').textContent='Finish';
  $('micStatus').textContent='Listening · pause or tap Finish';
 }catch{
  if(serial!==index)return;
  releaseMic();$('micStatus').textContent='Microphone unavailable. Check browser permissions or use dictation in the text box.';
 }
};
document.addEventListener('visibilitychange',()=>{if(document.hidden&&recorder){releaseMic();$('micStatus').textContent='Recording stopped.'}});
window.addEventListener('pagehide',()=>{releaseWorker();releaseMic()});

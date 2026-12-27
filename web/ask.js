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
const engine=$('engine'),model=$('model'),filter=$('modelFilter');
const picked=new Map();
let identity={},available={},loaded=false;
const paid=()=>['deepseek','fluence'].includes(backend);
const agentName=()=>identity.choices?.[backend]||backend;
function canDraw(){
 return !!backend && (offline()||loaded) && !recorder && !transcribing && !job &&
  (!(paid()||filter.value.trim()||picked.get(backend))||!!model.value);
}
function updateButtons(){
 model.disabled=!loaded||!!recorder||transcribing;
 filter.disabled=model.disabled;
 $('go').disabled=!canDraw();
}
function showModels(){
 const query=filter.value.trim().toLowerCase();
 const rows=Object.entries(available).filter(([id,label])=>(id+' '+label).toLowerCase().includes(query));
 const missing=picked.get(backend)&&!Object.hasOwn(available,picked.get(backend));
 const prompt=!loaded?'Loading models…':query&&!rows.length?'No matches':paid()||query||missing?'Choose a model':'Agent default';
 model.replaceChildren(new Option(prompt,''),...rows.map(([id,label])=>new Option(label,id)));
 if(missing&&!paid()&&loaded&&!query){
  model.options[0].disabled=true;
  model.add(new Option('Agent default',''),1);
 }
 const previous=picked.get(backend);
 if(previous&&rows.some(([id])=>id===previous))model.value=previous;
 model.title=model.selectedOptions[0].text;
 updateButtons();
}
filter.onkeydown=e=>{if(e.key==='Enter')e.preventDefault()};
filter.oninput=()=>{ $('autoDraw').checked=false;showModels() };
model.onchange=()=>{
 picked.set(backend,model.value);
 $('autoDraw').checked=false;
 model.title=model.selectedOptions[0].text;
 updateButtons();
};
function chooseAgent(){
 backend=engine.value==='agent'?identity.backend:engine.value;
 loaded=false;available={};filter.value='';filter.hidden=true;
 $('modelNote').textContent='';
 $('modelLabel').hidden=offline()||!backend;
 $('ideas').hidden=!offline();
 $('speed').querySelector('[value="1"]').disabled=!offline();
 if($('speed').dataset.mode!==(offline()?'offline':'agent')){
  $('speed').value=offline()?'1':'10';
  $('speed').dataset.mode=offline()?'offline':'agent';
 }
 field.placeholder=offline()?'Draw a blue circle on the left and a green star on the right…':'Draw a sailboat crossing a moonlit bay…';
 askBox.querySelector('h2').textContent=offline()?'Draw on this device':'Draw with an agent';
 mic.disabled=!backend;
 if(!backend)$('micStatus').textContent=identity.message||'Choose an agent.';
 if(backend&&!offline()){
  if(identity.choices)send({op:'models',backend});
  else loaded=true; // A stage started before the picker only supports its default.
 }
 showModels();
 privacy();
}
function agentsReady(m){
 const selected=engine.value;
 identity=m;
 engine.replaceChildren(new Option('On this device','offline'));
 if(!$('picker').hidden){
  engine.add(new Option(m.backend?agentNameForDefault(m)+' · Default':'Omarchy default','agent'));
  for(const [id,label] of Object.entries(m.choices||{})){
   if(id!==m.backend)engine.add(new Option(label,id));
  }
  engine.value=selected;
  if(!engine.value){
   engine.value='agent';
   $('micStatus').textContent='Agent unavailable. Review the new selection before drawing.';
  }
 }
 engine.disabled=false;
 chooseAgent();
}
function agentNameForDefault(m){return m.choices?.[m.backend]||m.backend}
function privacy(){
 if(offline()){
  $('privacy').textContent='Shapes, arrows, a rocket or the Omarchy wordmark. Voice and text stay on this device.';
  return
 }
 const sharing=!$('mode').hidden&&$('mode').value==='add';
 $('privacy').textContent=backend?agentName()+(paid()?' via OpenCode (prepaid)':'')+
  ' receives your words'+(sharing?' and an ink preview.':'.')+' Audio stays local.':'';
}
function openAsk(message=''){
 if(!connected||role!=='host'||job||$('ask').hidden)return;
 backend='';loaded=false;available={};
 filter.hidden=true;filter.value='';$('modelNote').textContent=$('privacy').textContent='';
 showModels();
 engine.disabled=mic.disabled=$('go').disabled=model.disabled=true;
 askBox.querySelector('h2').textContent=offline()?'Draw on this device':'Draw with an agent';
 if(!message)$('mode').value='add';
 send({op:'identify'});
 const enabled=$('ask').dataset.voice==='on';
 $('hands').hidden=!enabled;
 mic.hidden=!enabled;
 $('micStatus').textContent=message||(!enabled?'Run ./setup-voice once to enable offline dictation.':'');
 $('autoDraw').checked=false;
 $('mode').hidden=!items().length;
 if(!askBox.open)askBox.showModal();
 if(!enabled||matchMedia('(pointer:fine)').matches)field.focus();else mic.focus();
}
engine.onchange=()=>{
 if(recorder||transcribing)return;
 $('autoDraw').checked=false;$('micStatus').textContent='';
 chooseAgent();
};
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
 mic.disabled=false;updateButtons();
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
 if(!canDraw()||!field.value.trim()||!connected)return;
 const mode=$('mode').hidden?'new':$('mode').value;
 const req={op:'ask',backend,pinned:engine.value!=='agent',model:offline()?'':model.value,text:field.value.trim(),seconds:Number($('speed').value),mode,rev:boardRev};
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
 send(req);askBox.close();progress('Preparing drawing · '+agentName()+'…');
};
function assistantEvent(m){
 switch(m.state){
 case 'identity':
  if(askBox.open)agentsReady(m);
  break;
 case 'models':
  if(!askBox.open||m.backend!==backend)return;
  available=m.models;loaded=true;
  filter.hidden=Object.keys(available).length<=25;
  $('modelNote').textContent=m.message||'';
  if(picked.get(backend)&&!Object.hasOwn(available,picked.get(backend))){
   $('autoDraw').checked=false;
   $('modelNote').textContent='Previous model unavailable. Review the model before drawing.';
  }
  showModels();
  break;
 case 'thinking':progress('Preparing drawing · '+agentName()+'…');break;
 case 'drawing':progress('Drawing · '+m.count+' strokes',true);break;
 case 'transcribing':$('micStatus').textContent='Transcribing on this device…';break;
 case 'transcript':
  if(!transcribing||!askBox.open)return;
  transcribing=false;mic.disabled=false;updateButtons();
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
  transcribing=true;updateButtons();$('engine').disabled=mic.disabled=$('go').disabled=true;
  $('micStatus').textContent='Transcribing with TinyASR…';
  const samples=new Float32Array(r.blocks.length*2048);
  r.blocks.forEach((b,i)=>samples.set(b,i*2048));
  speechTimeout=setTimeout(speechError,90000);
  worker().postMessage({samples},[samples.buffer]);return
 }
 let raw='';
 for(const block of r.blocks)raw+=String.fromCharCode(...new Uint8Array(block.buffer));
 transcribing=true;updateButtons();$('engine').disabled=mic.disabled=$('go').disabled=true;
 send({op:'dictate',audio:btoa(raw)});
}
mic.onclick=async()=>{
 if(recorder){finishSpeech();return}
 const r=recorder={blocks:[],voice:false,quiet:0};
 const index=++serial;
 try{
  $('engine').disabled=$('go').disabled=mic.disabled=true;
  $('micStatus').textContent='Waiting for microphone access…';
  updateButtons();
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

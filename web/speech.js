'use strict';
// Isolated worker. Keep one recogniser warm and release each recording after a pass.
let api, model;
const decoder = new TextDecoder();
function stringAt(ptr) {
  if (!ptr) return '';
  const bytes = new Uint8Array(api.memory.buffer);
  const end = bytes.indexOf(0, ptr);
  if (end < 0) throw Error('Invalid recognition result');
  return decoder.decode(bytes.subarray(ptr, end));
}
function region(length) {
  const ptr = api.tinyasr_alloc(length);
  if (!ptr) throw Error('Not enough memory');
  return {ptr, free: () => api.tinyasr_dealloc(ptr,length)};
}
function copy(bytes) {
  const area = region(bytes.length);
  new Uint8Array(api.memory.buffer,area.ptr,bytes.length).set(bytes);
  return area;
}
const cString = s => copy(new TextEncoder().encode(s+'\0'));
async function read(name) {
  const response=await fetch('/voice/'+name,{cache:'no-store'});
  if(!response.ok) throw Error('Voice files unavailable');
  return new Uint8Array(await response.arrayBuffer());
}
async function load() {
  if(model) return;
  const {instance}=await WebAssembly.instantiate(await read('tinyasr.wasm'),
    {env:{now:()=>performance.now()/1000}});
  api=instance.exports;
  if(api.tinyasr_version()!==10) throw Error('Incompatible TinyASR');
  const err=region(512);
  // The loopback server supplies gzip-encoded bytes. Chromium decompresses them.
  const data=await read('en-ru-uk.tzf.gz'), asr=copy(data);
  const vadData=await read('silero_vad.onnx.gz'), vad=copy(vadData);
  try {
    model=api.tinyasr_load(asr.ptr,data.length,vad.ptr,vadData.length,err.ptr,512);
    if(!model)throw Error(stringAt(err.ptr)||'Cannot load English model');
  } finally {err.free();asr.free();vad.free()}
}
function recognise(samples) {
  const lang=cString('en'),err=region(512);
  const f=api.tinyasr_file_new(model,lang.ptr,4,err.ptr,512);
  lang.free();
  if(!f)throw Error(stringAt(err.ptr)||'Invalid model');
  err.free();
  const context=cString('Omarchy');
  const audio=region(4096*4);
  const words=[];
  function drain(){
    for(let p;(p=api.tinyasr_file_next(f));){
      for(const word of JSON.parse(stringAt(p))) words.push((word.join?'':' ')+word.text);
    }
  }
  try{
    api.tinyasr_file_set_context(f,context.ptr,0,0,4.0);
    for(let i=0;i<samples.length;i+=4096){
      const block=samples.subarray(i,i+4096);
      new Float32Array(api.memory.buffer,audio.ptr,block.length).set(block);
      api.tinyasr_file_push(f,audio.ptr,block.length);
      drain();
    }
    api.tinyasr_file_finish(f);
    drain();
    return words.join('').trim();
  }finally{context.free();audio.free();api.tinyasr_file_free(f)}
}
let ready;
onmessage=async ({data})=>{
  try{
    ready ||= load();
    await ready;
    if(data.warm)return;
    if(!(data.samples instanceof Float32Array)||data.samples.length>480000)throw Error('Invalid input');
    const start=performance.now();
    const text=recognise(data.samples);
    postMessage({text,ms:Math.round(performance.now()-start),heap:api.memory.buffer.byteLength});
  }catch(error){
    postMessage({error:error.message});
  }
};

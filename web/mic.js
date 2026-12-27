// Mono, 16 kHz, signed PCM. The host discards the temporary WAV after recognition.
class SampleCollector extends AudioWorkletProcessor {
 constructor(){super();this.data=new Float32Array(2048);this.n=0}
 process(inputs){
  const input=inputs[0][0];
  if(input)for(const sample of input){
   this.data[this.n++]=sample;
   if(this.n===this.data.length){
    this.port.postMessage(this.data);
    this.n=0;
   }
  }
  return true;
 }
}
registerProcessor('whiteboard-pcm',SampleCollector);

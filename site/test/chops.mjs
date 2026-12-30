// SPDX-License-Identifier: GPL-3.0-only
// Every sample the firmware makes is given a number; a recorder on the audio thread counts where the numbers don't follow on (a chop).
// It passes when the last 4 s have none.   node test/chops.mjs dist 0,40,100,150 [cpu slowdown]
import { createRequire } from "node:module"; const { chromium, devices } = createRequire(import.meta.url)("playwright");
import http from "node:http"; import { readFileSync } from "node:fs";
const root=process.argv[2], rate=+(process.argv[4]??1), T={html:"text/html",css:"text/css",js:"text/javascript",svg:"image/svg+xml",wasm:"application/wasm",json:"application/json"};
const s=http.createServer((q,r)=>{let f=q.url.split("?")[0]; if(f.endsWith("/"))f+="index.html"; try{const b=readFileSync(root+f);r.writeHead(200,{"content-type":T[f.split(".").pop()]??"application/octet-stream"}).end(b)}catch{r.writeHead(404).end()}}).listen(0);
let bad=0; const at="http://localhost:"+s.address().port;
{ // as published, with the page's own rules for scripts: the sound does go to the audio thread
 const b=await chromium.launch({args:["--autoplay-policy=no-user-gesture-required"]}), p=await (await b.newContext({...devices["Pixel 7"]})).newPage();
 await p.addInitScript(()=>{const C=AudioNode.prototype.connect;AudioNode.prototype.connect=function(...a){window.__kind??=this.constructor.name;return C.apply(this,a)};const A=AudioWorkletNode;window.AudioWorkletNode=class extends A{constructor(...a){super(...a);window.__on=a[1]}}});
 await p.goto(at+"/play/"); await p.waitForTimeout(1500); await p.locator("#play").click(); await p.waitForTimeout(1500);
 const on=await p.evaluate(()=>window.__on); if(on!=="pour")bad++; console.log("sound on the audio thread:",on==="pour"); await b.close();
}
for(const stall of process.argv[3].split(",").map(Number)){
 const b=await chromium.launch({args:["--autoplay-policy=no-user-gesture-required"]});
 const c=await b.newContext({...devices["Pixel 7"], bypassCSP: true}), p=await c.newPage(); p.on("pageerror",e=>console.log("ERR",e.message));
 await p.addInitScript(()=>{
  const I=WebAssembly.instantiate; let no=0;
  WebAssembly.instantiate=async(...a)=>{const r=await I(...a),i=r.instance||r,x=i.exports;const ex={...x,web_render:(n)=>{x.web_render(n);const l=new Float32Array(x.memory.buffer,x.web_out_l(),n);for(let k=0;k<n;k++)l[k]=(++no%8388608+1)/16777216;}};return r.instance?{instance:{exports:ex},module:r.module}:{exports:ex}};
  const C=AudioNode.prototype.connect; window.__r=null;
  AudioNode.prototype.connect=function(d,...a){
   if((this instanceof ScriptProcessorNode||this instanceof AudioWorkletNode)&&!window.__w&&!this.__rec){const ac=this.context,me=this;window.__w=1;window.__node=me;
    const src=`registerProcessor("rec",class extends AudioWorkletProcessor{constructor(){super();this.p=0;this.c=0;this.q=1e9;this.n=0;this.port.onmessage=()=>{this.c=0;this.n=0}}process([i]){const x=i[0];for(let k=0;k<128;k++){const v=x?Math.round(x[k]*16777216):0;this.q++;if(v!==this.p+1){if(this.q>1500)this.c++;this.q=0}this.p=v}this.n+=128;if(this.n%12800<128)this.port.postMessage({c:this.c,s:this.n/44100});return true}})`;
    ac.audioWorklet.addModule(URL.createObjectURL(new Blob([src],{type:"text/javascript"}))).then(()=>{const w=new AudioWorkletNode(ac,"rec");w.__rec=1;w.port.onmessage=e=>window.__r=e.data;window.__w=w;C.call(me,w);C.call(w,ac.destination)})}
   return C.call(this,d,...a)}});
 await p.goto(at+"/play/"); await p.waitForTimeout(1500); await p.locator("#play").click(); await p.waitForTimeout(1500);
 if(rate>1){const cdp=await c.newCDPSession(p);await cdp.send("Emulation.setCPUThrottlingRate",{rate});}
 await p.evaluate((ms)=>{window.__w.port.postMessage(0);if(ms)setInterval(()=>{const t=performance.now();while(performance.now()-t<ms);},250)},stall);
 const got=[];for(let i=0;i<3;i++){await p.waitForTimeout(4000);got.push(await p.evaluate(()=>{const v=window.__r;window.__w.port.postMessage(0);return v.c}))}
 const w=await p.evaluate(()=>window.__node.want?Math.round(window.__node.want/44.1)+" ms reserve":"");
 console.log(`${root.split("/").pop()} cpu/${rate} page held ${stall} ms four times a second: chops in 3 x 4 s: ${got} ${w}`); if (got.at(-1) > 0) bad++; await b.close();
}
console.log(bad ? "it still chops" : "all ok"); process.exit(bad ? 1 : 0);

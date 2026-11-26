// Settings page served at http://ballclock.local/
#pragma once
#include <pgmspace.h>

static const char kPage[] PROGMEM = R"HTML(<!doctype html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>BallClock</title>
<style>
:root{color-scheme:light dark;--a:#e8a24a}
body{font:16px system-ui,sans-serif;margin:0 auto;max-width:28rem;padding:1rem}
h1{font-size:1.4rem;margin:.2rem 0 1rem}
fieldset{border:1px solid #8884;border-radius:.6rem;margin:0 0 1rem;padding:.6rem .9rem}
legend{padding:0 .3rem;opacity:.7}
label{display:flex;align-items:center;justify-content:space-between;gap:1rem;margin:.5rem 0}
input[type=range]{flex:1;accent-color:var(--a)}
select,input[type=text],input[type=number]{font:inherit;padding:.3rem}
input[type=number]{width:4rem}
.modes{display:grid;grid-template-columns:1fr 1fr;gap:.4rem}
.modes button{font:inherit;padding:.6rem;border-radius:.5rem;border:1px solid #8886;background:none;color:inherit}
.modes button.on{background:var(--a);color:#000;border-color:var(--a)}
small{opacity:.6}
</style></head><body>
<h1>BallClock <small id="time"></small></h1>
<fieldset><legend>Mode</legend><div class="modes" id="modes"></div></fieldset>
<fieldset><legend>Colour and brightness</legend>
<label>Digit colour <input type="color" id="color"></label>
<label>Auto brightness <input type="checkbox" id="autoBright"></label>
<label>Brightness <input type="range" id="bright" min="1" max="255"></label>
<label>Auto: min <input type="range" id="brightMin" min="1" max="255"></label>
<label>Auto: max <input type="range" id="brightMax" min="1" max="255"></label>
</fieldset>
<fieldset><legend>Night</legend>
<label>Night mode by schedule <input type="checkbox" id="nightOn"></label>
<label>From <input type="number" id="nightFrom" min="0" max="23"> to <input type="number" id="nightTo" min="0" max="23"></label>
<label>Night brightness <input type="range" id="nightBright" min="1" max="60"></label>
</fieldset>
<fieldset><legend>Time</legend>
<label>Time zone <input type="text" id="tz" size="12"></label>
<small>POSIX format: MSK-3 is Moscow, UTC+3.</small>
</fieldset>
<small>Firmware update: <a href="/update">/update</a></small>
<script>
const $=id=>document.getElementById(id);
let names=[];
function hex(r,g,b){return'#'+[r,g,b].map(v=>v.toString(16).padStart(2,'0')).join('')}
function show(s){
  names=s.modes;
  $('modes').innerHTML=names.map((n,i)=>`<button data-m="${i}" class="${i==s.mode?'on':''}">${n}</button>`).join('');
  $('color').value=hex(s.r,s.g,s.b);
  for(const k of['bright','brightMin','brightMax','nightFrom','nightTo','nightBright','tz'])$(k).value=s[k];
  for(const k of['autoBright','nightOn'])$(k).checked=!!s[k];
  $('time').textContent=s.time||'';
}
async function send(params){
  const r=await fetch('/api/set',{method:'POST',body:new URLSearchParams(params)});
  show(await r.json());
}
$('modes').onclick=e=>{const m=e.target.dataset.m;if(m!==undefined)send({mode:m})};
$('color').oninput=e=>{const v=e.target.value;send({r:parseInt(v.slice(1,3),16),g:parseInt(v.slice(3,5),16),b:parseInt(v.slice(5,7),16)})};
for(const k of['bright','brightMin','brightMax','nightBright'])$(k).onchange=e=>send({[k]:e.target.value});
for(const k of['nightFrom','nightTo','tz'])$(k).onchange=e=>send({[k]:e.target.value});
for(const k of['autoBright','nightOn'])$(k).onchange=e=>send({[k]:e.target.checked?1:0});
fetch('/api/state').then(r=>r.json()).then(show);
setInterval(()=>fetch('/api/state').then(r=>r.json()).then(s=>$('time').textContent=s.time||''),10000);
</script></body></html>)HTML";

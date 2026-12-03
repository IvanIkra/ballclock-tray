// Settings page served at http://ballclock.local/
#pragma once
#include <pgmspace.h>

static const char kPage[] PROGMEM = R"HTML(<!doctype html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>BallClock</title>
<style>
:root{color-scheme:light dark;--a:#e8a24a}
body{font:16px system-ui,sans-serif;margin:0 auto;max-width:30rem;padding:1rem}
h1{font-size:1.4rem;margin:.2rem 0 1rem}
fieldset{border:1px solid #8884;border-radius:.6rem;margin:0 0 1rem;padding:.6rem .9rem}
legend{padding:0 .3rem;opacity:.7}
label{display:flex;align-items:center;justify-content:space-between;gap:1rem;margin:.5rem 0}
input[type=range]{flex:1;accent-color:var(--a);max-width:15rem}
select,input[type=text],input[type=number],button{font:inherit;padding:.3rem}
input[type=number]{width:5rem}
button{border-radius:.5rem;border:1px solid #8886;background:none;color:inherit;cursor:pointer}
.grid{display:grid;grid-template-columns:repeat(4,1fr);gap:.4rem;margin:.4rem 0}
.grid button{padding:.6rem}
.grid button.on{background:var(--a);color:#000;border-color:var(--a)}
.grid button.empty{opacity:.4}
.row{display:flex;gap:.5rem;flex-wrap:wrap;align-items:center}
small{opacity:.6}
</style></head><body>
<h1>BallClock <small id="time"></small></h1>

<fieldset><legend>Background</legend>
<label>Effect <select data-k="back" data-list="backs"></select></label>
<label>Palette <select data-k="pal" data-list="pals"></select></label>
<label>Brightness <input type="range" data-k="backBright" min="0" max="255"></label>
<label>Speed <input type="range" data-k="speed" min="0" max="100"></label>
<label>Scale <input type="range" data-k="scale" min="0" max="100"></label>
<label>Angle <small id="angleDeg"></small><input type="range" data-k="angle" min="0" max="255"></label>
<small>Angle is for Gradient. Sky and Weather use the location below.</small>
</fieldset>

<fieldset><legend>Digits</legend>
<label>Font <select data-k="font" data-list="fonts"></select></label>
<label>Style <select data-k="style" data-list="styles"></select></label>
<label>Colour <input type="color" id="color"></label>
<label>Minute change <select data-k="trans" data-list="trans"></select></label>
</fieldset>

<fieldset><legend>Scenes</legend>
<div class="grid" id="scenes"></div>
<div class="row"><button id="save">Save current to slot</button><select id="slot"></select><button id="clear">Clear slot</button></div>
<label>Change scene every, min (0 = off) <input type="number" data-k="playlist" min="0" max="120"></label>
<small>Tap a saved slot to show it. The button on the clock also steps through the saved scenes.</small>
</fieldset>

<fieldset><legend>Extras</legend>
<label>Seconds dot around the edge <input type="checkbox" data-k="ring"></label>
<label>Every hour <select data-k="chime" data-list="chimes"></select></label>
<div class="row"><button id="chime">Play the hourly animation</button></div>
<label>Show temperature every, min (0 = off) <input type="number" data-k="tempEvery" min="0" max="60"></label>
</fieldset>

<fieldset><legend>Weather and location</legend>
<label>Fetch weather (open-meteo.com) <input type="checkbox" data-k="weatherOn"></label>
<label>Latitude <input type="number" id="lat" step="0.01" min="-90" max="90"></label>
<label>Longitude <input type="number" id="lon" step="0.01" min="-180" max="180"></label>
<small id="weather"></small>
</fieldset>

<fieldset><legend>Brightness</legend>
<label>Auto brightness <input type="checkbox" data-k="autoBright"></label>
<label>Brightness <input type="range" data-k="bright" min="1" max="255"></label>
<label>Auto: min <input type="range" data-k="brightMin" min="1" max="255"></label>
<label>Auto: max <input type="range" data-k="brightMax" min="1" max="255"></label>
<small>Light sensor: <span id="light"></span> of 1023</small>
</fieldset>

<fieldset><legend>Night</legend>
<label>Night mode <select data-k="nightSrc" data-list="nights"></select></label>
<label>From <input type="number" data-k="nightFrom" min="0" max="23"> to <input type="number" data-k="nightTo" min="0" max="23"></label>
<label>Light threshold <input type="range" data-k="nightLight" min="0" max="255"></label>
<label>Colour <input type="color" id="ncolor"></label>
<label>Brightness <input type="range" data-k="nightBright" min="1" max="60"></label>
</fieldset>

<fieldset><legend>Time</legend>
<label>Time zone <input type="text" id="tz" size="12"></label>
<small>POSIX format: MSK-3 is Moscow, UTC+3.</small>
</fieldset>
<fieldset><legend>Reset</legend>
<div class="row"><button id="resetSettings">Reset settings</button><button id="resetAll">Full reset</button></div>
<small id="resetNote">Reset settings: looks, scenes, night, weather and time zone go back to the defaults, Wi-Fi stays.
Full reset: the same, and the clock forgets Wi-Fi and opens BallClock-Setup again.</small>
</fieldset>
<small>Firmware update: <a href="/update">/update</a></small>
<script>
const $=id=>document.getElementById(id);
const all=s=>[...document.querySelectorAll(s)];
const codes={0:'clear',1:'mainly clear',2:'partly cloudy',3:'overcast',45:'fog',48:'fog',51:'drizzle',53:'drizzle',55:'drizzle',
61:'rain',63:'rain',65:'heavy rain',71:'snow',73:'snow',75:'heavy snow',77:'snow grains',80:'showers',81:'showers',82:'showers',
85:'snow showers',86:'snow showers',95:'thunderstorm',96:'thunderstorm',99:'thunderstorm'};
let st={};
const hex=(r,g,b)=>'#'+[r,g,b].map(v=>v.toString(16).padStart(2,'0')).join('');
const rgb=v=>[1,3,5].map(i=>parseInt(v.slice(i,i+2),16));
function show(s){
  st=s;
  for(const e of all('[data-k]')){const v=s[e.dataset.k];if(e.type=='checkbox')e.checked=!!v;else if(document.activeElement!==e)e.value=v}
  $('angleDeg').textContent=Math.round(s.angle*360/256)+'°';
  $('color').value=hex(s.r,s.g,s.b);
  $('ncolor').value=hex(s.nr,s.ng,s.nb);
  for(const k of['lat','lon','tz'])if(document.activeElement!==$(k))$(k).value=s[k];
  $('time').textContent=s.time||'';
  $('light').textContent=s.light;
  const w=s.weather;
  $('weather').textContent=w?`Now ${w.temp} °C, ${codes[w.code]||'code '+w.code}, ${w.age} min ago`:(s.weatherOn?'No weather yet.':'');
  $('scenes').innerHTML=[...Array(8)].map((_,i)=>`<button data-s="${i}" class="${s.scenes>>i&1?'':'empty'}">${i+1}</button>`).join('');
}
async function post(url,params){
  const r=await fetch(url,{method:'POST',body:new URLSearchParams(params)});
  if(r.status==200)show(await r.json());
}
const send=p=>post('/api/set',p);
for(const e of all('[data-k]')){
  e.addEventListener(e.type=='range'?'input':'change',()=>{
    const v=e.type=='checkbox'?(e.checked?1:0):e.value;
    if(e.dataset.k=='angle')$('angleDeg').textContent=Math.round(v*360/256)+'°';
    if(e.type!='range')send({[e.dataset.k]:v});
  });
  if(e.type=='range')e.addEventListener('change',()=>send({[e.dataset.k]:e.value}));
}
$('color').oninput=e=>{const[r,g,b]=rgb(e.target.value);send({r,g,b})};
$('ncolor').oninput=e=>{const[nr,ng,nb]=rgb(e.target.value);send({nr,ng,nb})};
for(const k of['lat','lon','tz'])$(k).onchange=e=>send({[k]:e.target.value});
$('slot').innerHTML=[...Array(8)].map((_,i)=>`<option value="${i}">${i+1}</option>`).join('');
$('scenes').onclick=e=>{const s=e.target.dataset.s;if(s!==undefined&&st.scenes>>s&1)post('/api/scene',{op:'load',slot:s})};
$('save').onclick=()=>post('/api/scene',{op:'save',slot:$('slot').value});
$('clear').onclick=()=>post('/api/scene',{op:'clear',slot:$('slot').value});
$('chime').onclick=()=>fetch('/api/chime',{method:'POST'});
async function reset(wifi){
  if(!confirm(wifi?'Reset everything and forget Wi-Fi? The clock will need setting up again from the BallClock-Setup network.':'Reset all settings and saved scenes to the defaults? Wi-Fi stays.'))return;
  await fetch('/api/reset',{method:'POST',body:new URLSearchParams({wifi:wifi?1:0})}).catch(()=>{});
  $('resetNote').textContent=wifi?'Done. Join the BallClock-Setup network to set up Wi-Fi again.':'Done. The clock restarts; this page reloads in a few seconds.';
  if(!wifi)setTimeout(()=>location.reload(),8000);
}
$('resetSettings').onclick=()=>reset(false);
$('resetAll').onclick=()=>reset(true);
fetch('/api/meta').then(r=>r.json()).then(m=>{
  for(const e of all('[data-list]'))e.innerHTML=m[e.dataset.list].map((n,i)=>`<option value="${i}">${n}</option>`).join('');
  return fetch('/api/state');
}).then(r=>r.json()).then(show);
setInterval(()=>fetch('/api/state').then(r=>r.json()).then(s=>{$('time').textContent=s.time||'';$('light').textContent=s.light}),10000);
</script></body></html>)HTML";

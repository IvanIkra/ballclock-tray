// Settings page: served by the clock (http://ballclock.local/ on Wi-Fi,
// http://192.168.4.1/ on its backup network) and bundled in the Android app,
// which carries its requests over Bluetooth (window.BallClockApp). Plain HTML,
// CSS and JS with no external files: there may be no internet.
// Work on it without the clock: `make mock` (firmware/clock/mock/clock_mock.py).
#pragma once
#include <pgmspace.h>

static const char kPage[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#16130f" media="(prefers-color-scheme:dark)">
<meta name="theme-color" content="#f4f1ec" media="(prefers-color-scheme:light)">
<title>BallClock</title>
<style>
:root{color-scheme:dark light;--bg:#16130f;--card:#211d18;--line:#ffffff1a;--text:#f3ede4;--dim:#f3ede4a6;
--a:#f0a848;--ok:#5bc27a;--warn:#e9b44c;--bad:#e5604f;--r:14px}
@media (prefers-color-scheme:light){:root{--bg:#f4f1ec;--card:#fff;--line:#0000001a;--text:#211d18;--dim:#211d18b3;--a:#c97a16}
.colors button[data-c="#ffffff"]{border-color:#0003}}
*{box-sizing:border-box}
html{-webkit-text-size-adjust:100%}
body{margin:0;background:var(--bg);color:var(--text);font:16px/1.4 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
main{max-width:34rem;margin:0 auto;padding:0 .9rem 3rem}
header{position:sticky;top:0;z-index:5;background:var(--bg);display:flex;align-items:center;gap:.6rem;
padding:max(.7rem,env(safe-area-inset-top)) .9rem .7rem;max-width:34rem;margin:0 auto}
header h1{font-size:1.25rem;margin:0;font-weight:700;letter-spacing:.02em}
#clock{font-variant-numeric:tabular-nums;color:var(--dim);font-size:1.05rem}
#status{margin-left:auto;display:flex;align-items:center;gap:.4rem;font-size:.85rem;color:var(--dim)}
#status i{width:.6rem;height:.6rem;border-radius:50%;background:var(--ok)}
#status.saving i,#status.wait i{background:var(--warn)}
#status.off i{background:var(--bad)}
#offline{display:none;margin:.2rem 0 .8rem;padding:.7rem .9rem;border-radius:var(--r);background:#e5604f22;border:1px solid #e5604f66;font-size:.92rem}
#offline.on{display:block}
section{background:var(--card);border:1px solid var(--line);border-radius:var(--r);padding:.9rem;margin:0 0 .9rem}
h2{font-size:1.02rem;margin:0 0 .7rem;display:flex;align-items:center;justify-content:space-between;gap:.5rem}
h3{font-size:.8rem;text-transform:uppercase;letter-spacing:.06em;color:var(--dim);margin:1rem 0 .45rem;font-weight:600}
.hint{font-size:.85rem;color:var(--dim);margin:.4rem 0 0}
.note{font-size:.88rem;margin:.5rem 0 0;padding:.55rem .7rem;border-radius:10px;background:#f0a84822;border:1px solid #f0a84855}
button,select,input{font:inherit;color:inherit}
button{cursor:pointer;background:none;border:1px solid var(--line);border-radius:10px;padding:.5rem .8rem;min-height:2.6rem}
button:active{transform:scale(.97)}
button.primary{background:var(--a);border-color:var(--a);color:#1b1408;font-weight:600}
button.danger{border-color:#e5604f88;color:var(--bad)}
button.small,a.btn{min-height:2.1rem;padding:.3rem .7rem;font-size:.88rem}
a.btn,label.btn{display:inline-flex;align-items:center;border:1px solid var(--line);border-radius:10px;color:inherit;text-decoration:none}
select,input[type=text],input[type=search],input[type=password]{background:var(--bg);border:1px solid var(--line);border-radius:10px;padding:.5rem .6rem;min-height:2.6rem;width:100%}
.chips{display:flex;flex-wrap:wrap;gap:.4rem}
.chips button{min-height:2.3rem;padding:.35rem .75rem;border-radius:999px;font-size:.92rem}
.chips button.on,.seg button.on{background:var(--a);border-color:var(--a);color:#1b1408;font-weight:600}
.seg{display:flex;border:1px solid var(--line);border-radius:10px;overflow:hidden}
.seg button{flex:1;border:0;border-radius:0;min-height:2.4rem;font-size:.92rem}
.seg button+button{border-left:1px solid var(--line)}
.row{display:flex;align-items:center;justify-content:space-between;gap:.8rem;min-height:2.6rem}
.row+.row{border-top:1px solid var(--line)}
.row label{flex:1}
.slider{display:grid;grid-template-columns:1fr auto;gap:.15rem .6rem;margin:.55rem 0}
.slider output{font-variant-numeric:tabular-nums;color:var(--dim);font-size:.9rem;text-align:right;min-width:3rem}
input[type=range]{grid-column:1/-1;width:100%;accent-color:var(--a);height:1.6rem;margin:0}
.switch{appearance:none;-webkit-appearance:none;width:3rem;height:1.75rem;border-radius:1rem;background:#8885;position:relative;cursor:pointer;flex:none;margin:0}
.switch::after{content:"";position:absolute;top:.2rem;left:.2rem;width:1.35rem;height:1.35rem;border-radius:50%;background:#fff;transition:left .15s}
.switch:checked{background:var(--a)}
.dur{display:flex;align-items:center;gap:.35rem;color:var(--dim)}
.dur input{width:4.2rem;text-align:center;background:var(--bg);border:1px solid var(--line);border-radius:10px;padding:.45rem .3rem;min-height:2.5rem;color:var(--text)}
.switch:checked::after{left:1.45rem}
.scenes{display:grid;grid-template-columns:repeat(2,1fr);gap:.5rem}
.clockview svg{display:block;width:100%;height:auto}
#hero{margin:.2rem 0 .9rem;padding:.7rem .6rem;border-radius:var(--r);background:#0b0a09;border:1px solid var(--line)}
#hero p{margin:.45rem .2rem 0;font-size:.8rem;color:#f3ede48c;display:flex;justify-content:space-between;gap:.5rem}
.scene{position:relative;border-radius:12px;border:2px solid var(--line);padding:.25rem .3rem .2rem;overflow:hidden;min-height:0;
display:flex;flex-direction:column;align-items:stretch;gap:.15rem;text-align:left;background:var(--bg)}
.scene.empty{border-style:dashed;color:var(--dim);font-weight:400;font-size:1.4rem;align-items:center;justify-content:center;min-height:4.6rem}
.scene .cap{display:flex;gap:.35rem;align-items:baseline;font-size:.8rem;font-weight:600;white-space:nowrap;overflow:hidden}
.scene .cap span{overflow:hidden;text-overflow:ellipsis}.scene .cap small{color:var(--dim);font-weight:400;flex:none}
#sceneEdit{margin-top:.6rem;padding:.6rem .7rem;border:1px solid var(--a);border-radius:12px}
#sceneEdit .row{padding-top:0}#sceneEdit input{flex:1;min-width:0}
.scene.on{border-color:var(--a);box-shadow:0 0 0 2px var(--a)}

.scene:not(.empty){background:#0b0a09}.scene .clockview{width:100%}
.scene .x{position:absolute;right:.3rem;top:.25rem;display:none;background:#000b;color:#fff;font-size:.68rem;font-weight:600;padding:.05rem .35rem;border-radius:6px}
.editing .scene:not(.empty) .x{display:flex}
.clockview canvas{display:block;width:100%;height:auto}
.gallery{display:grid;grid-template-columns:repeat(auto-fill,minmax(8.2rem,1fr));gap:.45rem}
.strip{grid-auto-flow:column;grid-template-columns:none;grid-auto-columns:8.2rem;overflow-x:auto;scroll-snap-type:x proximity;padding-bottom:.35rem;scrollbar-width:thin}
.strip>*{scroll-snap-align:start}
#effBox{margin-top:.4rem;border-top:1px solid var(--line)}
.gtile{min-height:0;padding:.3rem .3rem .2rem;border-radius:10px;background:#0b0a09;border:2px solid var(--line);display:flex;flex-direction:column;gap:.2rem;text-align:left}
.gtile canvas{display:block;width:100%;height:auto}
.gtile small{font-size:.76rem;color:#f3ede4d9;padding-left:.1rem}
.gtile.on{border-color:var(--a);box-shadow:0 0 0 2px var(--a)}
.gtile.new{align-items:center;justify-content:center;border-style:dashed;background:none;aspect-ratio:auto;min-height:4.4rem}
.gtile.new b{font-size:1.4rem;font-weight:400;color:var(--dim)}
#studio,#service{position:fixed;inset:0;z-index:20;background:var(--bg);overflow-y:auto;-webkit-overflow-scrolling:touch}
#studio header,#service header{position:sticky;top:0;max-width:40rem}
#studio article,#service article{max-width:40rem;margin:0 auto;padding:0 .9rem 3rem}
#svcModes button{font-size:.85rem;padding:.3rem .2rem}#svcInfo{margin-top:.3rem}
#studio article>div>p:first-child{margin-top:.2rem}
#studioView{position:sticky;top:3.4rem;z-index:2;background:var(--bg);padding:.1rem 0 .5rem}
#mixView canvas{background:#0b0a09;border-radius:10px;padding:.4rem;box-sizing:border-box}
.gtile:disabled{opacity:.4;cursor:default}
.layer{border:1px solid var(--line);border-radius:12px;margin:.55rem 0;background:var(--card)}
.layer.open{border-color:var(--a)}
.layer.off .lview,.layer.off .ltext{opacity:.45}
.lhead{display:flex;align-items:center;gap:.6rem;padding:.45rem .55rem;cursor:pointer}
.lview{width:5.6rem;flex:none;background:#0b0a09;border-radius:7px;padding:.15rem}
.lview canvas{display:block;width:100%;height:auto}
.ltext{flex:1;min-width:0;display:flex;flex-direction:column}
.ltext small{color:var(--dim);font-size:.8rem}
.lhead .eye{min-width:3.6rem}
.chev{color:var(--dim);width:1rem;text-align:center}
.lbody{padding:0 .7rem .6rem;border-top:1px solid var(--line)}
.addlayer{width:100%;border-style:dashed;color:var(--dim);margin-top:.2rem}
.pcanvas{display:block;width:100%;height:auto;margin:.5rem 0;background:#0b0a09;border-radius:10px;touch-action:none;cursor:crosshair}
.pcolors{display:grid;grid-template-columns:repeat(8,1fr);gap:.35rem;margin:.4rem 0}
.pcolors button{min-height:0;aspect-ratio:1;padding:0;border-radius:50%;border:2px solid var(--line)}
.pcolors button.on{border-color:var(--text);box-shadow:0 0 0 2px var(--a)}
.pcolors button.erase{background:repeating-linear-gradient(45deg,#1d1b19 0 4px,#3a3631 4px 7px)}
input[type=color]{width:3rem;height:2.2rem;padding:0;border:1px solid var(--line);border-radius:8px;background:none}
.frames{display:grid;grid-template-columns:repeat(auto-fill,minmax(5.2rem,1fr));gap:.35rem}
.frame{min-height:0;padding:.2rem;border-radius:8px;background:#0b0a09;border:2px solid var(--line);display:flex;flex-direction:column;align-items:center;gap:.1rem}
.frame canvas{width:100%;height:auto;display:block}.frame small{font-size:.7rem;color:var(--dim)}
.frame.on{border-color:var(--a)}.frame.add{border-style:dashed;background:none;font-size:1.3rem;color:var(--dim);justify-content:center}
.layer select{width:auto;max-width:60%}
.layer .sw{flex:1;height:1.1rem;border-radius:6px;max-width:7rem}
.blend{margin:.5rem 0 .2rem}.blend label{display:block;margin-bottom:.3rem;font-size:.92rem}.blend .seg button{min-height:2.1rem;font-size:.85rem}.blend .hint{margin-top:.25rem}
.pals{display:grid;grid-template-columns:repeat(auto-fill,minmax(6.6rem,1fr));gap:.4rem;padding:.1rem}
.pals:not(.all) .pal:nth-child(n+9):not(.on){display:none}
.pal{min-height:0;padding:0;border-radius:9px;overflow:hidden;border:2px solid transparent;text-align:left}
.pal span{display:block;height:1.5rem}
.pal small{display:block;font-size:.75rem;padding:.15rem .35rem;background:var(--bg)}
.pal.on{border-color:var(--a)}
.pal.new{border:2px dashed var(--line);background:none}.pal.new span{height:1.5rem;display:flex;align-items:center;justify-content:center;color:var(--dim);font-size:1.1rem}.pal.new small{background:none}
#palEd{margin:.6rem 0 .2rem;padding:.6rem .7rem;border:1px solid var(--a);border-radius:12px}
#palEd .row{padding-top:0}#palEd input[type=text]{flex:1;min-width:0}
.palstrip{height:1.6rem;border-radius:8px;margin:.4rem 0}
.stops{display:flex;flex-wrap:wrap;gap:.45rem;align-items:center;margin:.3rem 0 .6rem}
.stop{display:flex;align-items:center;gap:.15rem}.stop button{min-height:1.9rem;padding:.1rem .45rem}
.colors{display:flex;flex-wrap:wrap;gap:.45rem;align-items:center}
.colors button{width:2.3rem;height:2.3rem;min-height:0;border-radius:50%;padding:0;border:2px solid var(--line)}
.colors button.on{border-color:var(--text);box-shadow:0 0 0 2px var(--a)}
.colors label{position:relative;width:2.3rem;height:2.3rem;border-radius:50%;border:2px dashed var(--dim);display:flex;align-items:center;justify-content:center;font-size:1.1rem;color:var(--dim);overflow:hidden}
.colors label input{position:absolute;inset:0;opacity:0;width:100%;height:100%;cursor:pointer}
.colors label.on{border-style:solid;border-color:var(--text);box-shadow:0 0 0 2px var(--a)}
.results{display:grid;gap:.35rem;margin-top:.5rem}
.results button{text-align:left}
.kv{display:grid;grid-template-columns:auto 1fr;gap:.35rem .9rem;font-size:.92rem}
.kv dt{color:var(--dim)}.kv dd{margin:0;text-align:right;font-variant-numeric:tabular-nums}
.actions{display:flex;flex-wrap:wrap;gap:.5rem;margin-top:.7rem}
.results .net{display:flex;justify-content:space-between;gap:.6rem}.net span:last-child{color:var(--dim);white-space:nowrap}
#wifiForm{margin-top:.7rem}#wifiForm input[type=password],#wifiForm input[type=text]{margin:.3rem 0}
.phones{list-style:none;margin:0;padding:0}.phones li{display:flex;align-items:center;justify-content:space-between;gap:.6rem;min-height:2.6rem}
.gtile.nowifi small::after{content:" · needs Wi-Fi";color:var(--warn)}
details summary{cursor:pointer;color:var(--dim);font-size:.9rem;margin-top:.7rem}
[hidden]{display:none!important}
body.loading main section,body.loading #hero{display:none}
#loading{text-align:center;color:var(--dim);margin:3rem 0}
body:not(.loading) #loading{display:none}
#toast{position:fixed;left:50%;bottom:max(1rem,env(safe-area-inset-bottom));transform:translate(-50%,1rem);opacity:0;pointer-events:none;transition:transform .2s,opacity .2s;
background:var(--text);color:var(--bg);padding:.6rem 1rem;border-radius:999px;font-size:.92rem;z-index:9;max-width:90vw}
#toast.on{transform:translate(-50%,0);opacity:1}
#helpPage{position:fixed;inset:0;z-index:20;background:var(--bg);overflow-y:auto;-webkit-overflow-scrolling:touch}
#helpPage header{position:sticky;top:0}
#helpPage article{max-width:34rem;margin:0 auto;padding:0 .9rem 3rem;line-height:1.5}
#helpPage h2{font-size:1.1rem;margin:1.6rem 0 .4rem;display:block}#helpPage h3{margin:1rem 0 .3rem}
#helpPage p,#helpPage li{color:var(--text);font-size:.95rem}#helpPage ul{padding-left:1.1rem;margin:.3rem 0}#helpPage li{margin:.25rem 0}
#helpPage dl{display:grid;grid-template-columns:auto 1fr;gap:.35rem .8rem;margin:.4rem 0;font-size:.95rem}#helpPage dt{font-weight:600}#helpPage dd{margin:0}
#helpPage nav{display:flex;flex-wrap:wrap;gap:.35rem;margin:.6rem 0 0}#helpPage nav a{font-size:.85rem;padding:.25rem .6rem;border:1px solid var(--line);border-radius:999px;color:inherit;text-decoration:none}
body.helping{overflow:hidden}
#help{width:2rem;height:2rem;min-height:0;padding:0;border-radius:50%;font-weight:700;color:var(--dim)}
#tourShade{position:fixed;inset:0;z-index:10}
body.touring main{padding-bottom:70vh}
#tourHole{position:fixed;z-index:11;border-radius:var(--r);box-shadow:0 0 0 2px var(--a),0 0 0 100vmax #000a;pointer-events:none;transition:top .3s,left .3s,width .3s,height .3s}
#tourCard{position:fixed;z-index:12;left:50%;transform:translateX(-50%);bottom:max(.9rem,env(safe-area-inset-bottom));width:min(32rem,calc(100% - 1.8rem));
background:var(--card);border:1px solid var(--line);border-radius:var(--r);padding:.9rem;box-shadow:0 8px 30px #0008}
#tourCard b{font-size:1.05rem}#tourCard p{margin:.35rem 0 .8rem;font-size:.95rem}
.tourNav{display:flex;align-items:center;gap:.4rem}.tourNav #tourStep{margin-right:auto;color:var(--dim);font-size:.85rem;padding-left:.2rem}
.tourNav #tourSkip{border:0;color:var(--dim);padding-left:0}
label.btn{position:relative;cursor:pointer;min-height:2.6rem;padding:.4rem .9rem;font-size:.95rem}
.bar{height:.55rem;border-radius:1rem;background:var(--line);overflow:hidden;margin-top:.7rem}
.bar i{display:block;height:100%;width:0;background:var(--ok);transition:width .2s}
code{font:.85em ui-monospace,Menlo,monospace}
/* Tablet and landscape: the look on the left, the rest of the settings on the right */
@media (min-width:760px){
main,header{max-width:62rem;padding-left:1.2rem;padding-right:1.2rem}
.strip{grid-auto-flow:row;grid-template-columns:repeat(auto-fill,minmax(8.2rem,1fr));overflow:visible}
.cols{display:flex;gap:1rem;align-items:flex-start}
.colL,.colC{flex:1;min-width:0}
#helpPage article{max-width:44rem}
#helpPage dl{grid-template-columns:11rem 1fr}
}
/* Computer: what the clock shows, how it looks, and the rest, side by side */
@media (min-width:1180px){
main,header{max-width:92rem}
.colL{display:contents}
.colA{flex:1.05;min-width:0}.colB,.colC{flex:1;min-width:0}
.scenes{gap:.6rem}
}
@media (min-width:1180px) and (min-height:820px){
.colA{position:sticky;top:4.2rem}
}
/* a wide screen gets more room around the help */
@media (min-width:1180px){#helpPage article{max-width:48rem;font-size:1.02rem}}
.sr{position:absolute;opacity:0;width:1px;height:1px;pointer-events:none}
</style></head><body class="loading">
<header><h1>BallClock</h1><span id="clock"></span><span id="status" class="wait"><i></i><span id="statusText">Connecting…</span></span><button type="button" id="help" aria-label="Help: how the clock works" hidden>?</button></header>
<main>
<p id="loading">Connecting to the clock…</p>
<div id="offline">The clock does not answer. Check that it is plugged in and that this phone or computer is on the same network as it. Changes you make are kept and sent when it is back.</div>
<div class="cols"><div class="colL"><div class="colA">
<div id="hero" class="clockview" hidden><div id="heroClock"></div><p><span id="heroScene"></span><span id="heroNote"></span></p></div>

<section id="secScenes">
<h2>Scenes <button class="small" id="editScenes">Edit</button></h2>
<div class="scenes" id="scenes"></div>
<div id="sceneEdit" hidden></div>
<p class="hint" id="sceneHint"></p>
<div class="actions" id="sceneSave" hidden></div>
<div class="row" style="margin-top:.4rem"><label for="autoScene">Switch scenes by itself<br><small class="hint" id="autoHint"></small></label><input type="checkbox" class="switch" id="autoScene"></div>
<div class="row" id="playlistBox"><label for="playlist">Next scene</label><select id="playlist" style="width:auto"></select></div>
<div class="row" id="customBox" hidden><label for="plH">Every</label><span class="dur"><input type="number" id="plH" min="0" max="24" inputmode="numeric"> h <input type="number" id="plM" min="0" max="59" inputmode="numeric"> min</span></div>
</section>

</div><div class="colB">
<section id="secLook">
<h2>Look</h2>
<div class="row" style="padding-top:0"><label for="showTime">Show the time<br><small class="hint" id="timeHint"></small></label><input type="checkbox" class="switch" id="showTime"></div>
<div id="looks"></div>
<h3>Your own</h3>
<div class="gallery strip" id="ownList"></div>
<div class="actions" style="margin-top:.5rem"><button type="button" class="small primary" id="ownEdit" hidden></button></div>
<div id="effBox">
<h3 id="effTitle"></h3>
<p class="hint" id="backHint"></p>
<div id="palBox"><h3>Colours</h3><div class="pals" id="pals"></div>
<div id="palEd" hidden></div>
<div class="actions"><button class="small" id="morePals">More colours</button></div></div>
<div id="solidBox"><h3>Colour</h3><div class="colors" id="solids"></div></div>
<div id="backSliders"></div>
</div>
</section>

<section id="secDigits">
<h2>Digits</h2>
<h3 style="margin-top:0">Style</h3>
<div class="chips" id="styles"></div>
<div id="colorBox"><h3>Colour</h3><div class="colors" id="colors"></div></div>
<div id="contrastBox"></div>
<div id="shapeBox"><h3>Font</h3>
<div class="seg" id="fonts"></div>
<h3>When the minute changes</h3>
<div class="chips" id="trans"></div>
<div class="actions"><button type="button" class="small" id="transNow">Play the minute change now</button></div></div>
</section>

<section id="secBright">
<h2>Brightness</h2>
<p class="hint" style="margin:0 0 .4rem">How bright the whole clock is, digits and background together. The background's own level, next to the digits, is under Look.</p>
<div class="row"><label for="autoBright">Follow the room light<br><small class="hint">dim in a dark room, bright by day</small></label><input type="checkbox" class="switch" id="autoBright"></div>
<div id="brightSliders"></div>
<p class="note" id="lightNow"></p>
</section>

</div></div><div class="colC">
<section id="secNight">
<h2>Night</h2>
<div class="seg" id="nights"></div>
<div id="nightTime" class="row" style="margin-top:.5rem">
<label>From <select id="nightFrom" style="width:auto"></select></label>
<label style="text-align:right">to <select id="nightTo" style="width:auto"></select></label></div>
<div id="nightLightBox"></div>
<div id="nightLook">
<p class="hint">At night only the digits stay on, in this colour.</p>
<h3>Night colour</h3><div class="colors" id="ncolors"></div>
<div id="nightSliders"></div>
</div>
</section>

<section>
<h2>Extras</h2>
<div class="row"><label for="leadZero">Leading zero<br><small class="hint">07:30 instead of 7:30</small></label><input type="checkbox" class="switch" id="leadZero"></div>
<div class="row"><label for="colonBlink">Blinking colon<br><small class="hint">off: the colon stays lit</small></label><input type="checkbox" class="switch" id="colonBlink"></div>
<div class="row"><label for="ring">Seconds dot running round the edge</label><input type="checkbox" class="switch" id="ring"></div>
<div class="row"><label for="chime">Hourly animation</label><select id="chime" style="width:auto"></select></div>
<div class="actions"><button class="small" id="chimeNow">Play the hourly animation now</button></div>
</section>

<section id="secWeather">
<h2>Weather</h2>
<div class="row"><label for="weatherOn">Get the weather<br><small class="hint">for your town, every 15 minutes from open-meteo.com; needs Wi-Fi with internet</small></label><input type="checkbox" class="switch" id="weatherOn"></div>
<p class="note" id="weather"></p>
<h3>What uses it</h3>
<div class="row"><label for="tempEvery">Outside temperature on the clock</label><select id="tempEvery" style="width:auto"></select></div>
<p class="hint" id="tempHint"></p>
<div class="row" style="border-top:1px solid var(--line);margin-top:.3rem"><label>Weather background<br><small class="hint">sky, clouds, rain, snow or a storm, as outside</small></label><button type="button" class="small" id="weatherBack"></button></div>
</section>

<section id="secPlace">
<h2>Time and place</h2>
<label for="city" class="hint" style="display:block;margin:0 0 .35rem">Find your town: it sets the time zone, and the place for the sky and the weather</label>
<form id="cityForm" style="display:flex;gap:.4rem"><input type="search" id="city" placeholder="Town" autocomplete="off" enterkeyhint="search"><button class="primary">Find</button></form>
<div class="results" id="cityResults"></div>
<p class="hint" id="place"></p>
<h3>Time zone</h3>
<select id="tz"></select>
<div class="actions" id="phoneTzBox" hidden><button class="small" id="phoneTz"></button></div>
<details><summary>Exact values</summary>
<div class="row"><label for="lat">Latitude</label><input type="text" inputmode="decimal" id="lat" style="width:7rem"></div>
<div class="row"><label for="lon">Longitude</label><input type="text" inputmode="decimal" id="lon" style="width:7rem"></div>
<div class="row"><label for="tzRaw">Time zone, POSIX</label><input type="text" id="tzRaw" style="width:9rem" autocapitalize="off" spellcheck="false"></div>
</details>
</section>

<section id="secWifi">
<h2>Wi-Fi</h2>
<p class="hint">Wi-Fi is optional. With it the clock keeps time on its own and can show the weather.</p>
<p class="note" id="wifiState"></p>
<div class="actions"><button type="button" class="small" id="wifiScan">Choose a network</button><button type="button" class="small danger" id="wifiForget">Forget network</button></div>
<div class="results" id="wifiList"></div>
<form id="wifiForm" hidden>
<label for="wifiPass" id="wifiName"></label>
<input type="password" id="wifiPass" autocomplete="off" autocapitalize="off" spellcheck="false">
<div class="row"><label for="wifiShow">Show the password</label><input type="checkbox" class="switch" id="wifiShow"></div>
<div class="actions"><button class="primary">Join</button><button type="button" id="wifiCancel">Cancel</button></div>
</form>
<p class="hint">Only 2.4 GHz networks are listed: the clock cannot use 5 GHz.</p>
<div class="row"><label for="webHome">This page on the home network<br><small class="hint">at ballclock.local, with no password: anyone on the network can use it</small></label><input type="checkbox" class="switch" id="webHome"></div>
</section>

<section id="secDevice">
<h2>Device</h2>
<dl class="kv" id="device"></dl>
<div class="actions"><button type="button" class="small" id="timeSet"></button></div>
<p class="hint">The button on the clock: tap for the next scene, double tap for the next background. Hold 2 s and let go to open the backup network, or to see this page's address when it is on the home network. To forget Wi-Fi and the phones without this page, keep holding until the ring is full, let go, then hold again until the clock fills red.</p>
<div id="phonesBox" hidden><h3>Phones</h3><ul class="phones" id="phones"></ul></div>
<h3>Backup network</h3>
<p class="hint" id="apText"></p>
<div class="actions"><button type="button" class="small" id="apToggle"></button></div>
<div class="actions"><button type="button" class="small" id="serviceOpen">Service mode…</button></div>
<details id="update"><summary>Update and reset</summary>
<h3>Firmware</h3>
<div class="actions"><label class="btn" id="fwPick"><input type="file" id="fwFile" accept=".bin,application/octet-stream" class="sr">Update firmware…</label><button type="button" class="small" id="fwApp" hidden>Update the clock</button></div>
<div id="fwBox" hidden><div class="bar"><i id="fwBar"></i></div><p class="hint" id="fwText"></p></div>
<p class="hint" id="fwHint">Upload <code>firmware.bin</code> from the clock's project. The clock shows the progress as a green ring and restarts when it is done; settings stay.</p>
<h3>Reset</h3>
<div class="actions"><button class="small danger" id="resetSettings">Reset settings</button><button class="small danger" id="resetAll">Reset everything</button></div>
<p class="hint">Reset settings: looks, scenes, night and place go back to how the clock came, Wi-Fi stays. Reset everything also forgets Wi-Fi and the phones: the clock is then as it came.</p>
</details>
</section>
</div></div>
</main>
<div id="studio" class="overlay" hidden role="dialog" aria-label="Your own animation">
<header><button type="button" class="small" id="studioBack">‹ Done</button><h1 id="studioTitle" style="font-size:1.1rem;margin-left:.3rem;flex:1"></h1></header>
<article>
<div id="studioNew" hidden>
<p>Make an animation of your own. The clock keeps four layered and four painted ones; they show like the other animations and can be saved in scenes.</p>
<h3>Layered: mix ready-made motions</h3>
<p class="hint">Waves, sparkles, comets, rain and more, up to three over each other. Pick a start; you can change everything in it.</p>
<p class="note" id="tplFull" hidden>All four layered places are taken: delete one to make another.</p>
<div class="gallery" id="tplList"></div>
<h3>Painted: draw it ball by ball</h3>
<p class="hint">Paint the balls frame by frame, like a cartoon.</p>
<p class="note" id="paintFull" hidden>All four painted places are taken: delete one to make another.</p>
<div class="gallery" id="paintStart"></div>
</div>
<div id="studioEdit" hidden>
<div id="studioView"><div id="mixView" class="clockview"></div><div id="pCanvasBox"></div></div>
<div class="row"><input type="text" id="ownName" maxlength="31" aria-label="Name" autocomplete="off" style="flex:1">
<button type="button" class="small" id="ownCopy">Copy</button><button type="button" class="small danger" id="ownDelete">Delete</button></div>
<div id="mixEd" hidden>
<p class="hint">An animation of up to three layers. Each layer shows one kind of motion in its own colours. Layer 1 is the background; each next one is drawn over the layers before it, and you choose how. Tap a layer to change it, Hide to see the rest without it. The clock follows every change at once.</p>
<div id="layers"></div>
</div>
<div id="painter" hidden>
<p class="hint">Tap or drag over the balls above to paint in the colour picked here; tap a ball of that colour again to rub it out. Up to 32 frames, played in a loop; the clock shows them as soon as you let go.</p>
<div class="pcolors" id="pColors"></div>
<div class="row"><label for="pColor">This colour</label><input type="color" id="pColor"></div>
<div class="actions" id="pTools"></div>
<h3>Frames <small id="pCount" style="text-transform:none;letter-spacing:0;font-weight:400"></small></h3>
<div class="frames" id="pFrames"></div>
<div class="actions" id="pFrameTools"></div>
<div id="pSpeed"></div>
<div class="row"><label for="pFade">Fade from frame to frame</label><input type="checkbox" class="switch" id="pFade"></div>
<div class="row"><label for="pOnion">Show the frame before, faint</label><input type="checkbox" class="switch" id="pOnion"></div>
<div class="actions"><button type="button" class="small" id="pPlay"></button></div>
</div>
</div>
</div>
</article>
</div>
<div id="service" class="overlay" hidden role="dialog" aria-label="Service mode">
<header><button type="button" class="small" id="serviceBack">‹ Done</button><h1 style="font-size:1.1rem;margin-left:.3rem;flex:1">Service mode</h1></header>
<article>
<p class="hint">Tests for the balls and the strip. While this screen is open the clock shows the test instead of the time; leaving it brings the clock back.</p>
<div class="seg" id="svcModes"></div>
<p class="hint" id="svcHint"></p>
<div id="svcColour"><h3>Colour</h3><div class="colors" id="svcColours"></div></div>
<div id="svcBalls"><div id="svcCanvas"></div><div class="row"><button type="button" class="small" id="svcPrev" aria-label="Previous ball">←</button><span id="svcBall" style="flex:1;text-align:center;font-size:.9rem"></span><button type="button" class="small" id="svcNext" aria-label="Next ball">→</button></div></div>
<div id="svcSliders"></div>
<h3>The clock</h3>
<dl class="kv" id="svcInfo"></dl>
</article>
</div>
<div id="helpPage" hidden role="dialog" aria-label="How the clock works">
<header><button type="button" class="small" id="helpBack">‹ Settings</button><h1 style="font-size:1.1rem;margin-left:.3rem;flex:1">Help</h1><button type="button" class="small" id="helpTourTop">Take the tour</button></header>
<article>
<nav><a href="#h-face">On the clock</a><a href="#h-wifi">Phone and Wi-Fi</a><a href="#h-button">Button</a><a href="#h-scenes">Scenes</a><a href="#h-look">Look</a><a href="#h-bright">Brightness</a><a href="#h-night">Night</a><a href="#h-weather">Weather</a><a href="#h-place">Time and place</a><a href="#h-trouble">If something is wrong</a><a href="#h-device">Updates and resets</a></nav>

<h2 id="h-face">What the clock shows</h2>
<dl>
<dt>Rainbow ring</dt><dd>Right after plugging in: every ball lights once.</dd>
<dt>Blue dashes</dt><dd>No time yet and no Wi-Fi: open the BallClock app near the clock, which gives it the time.</dd>
<dt>White dashes</dt><dd>On Wi-Fi and fetching the time; usually under a minute.</dd>
<dt>Blinking BT</dt><dd>A new phone asks for access: touch the ring within 30 s to let it in.</dd>
<dt>The time</dt><dd>Hours and minutes; the colon breathes once a second (or stays lit, under Extras, where the leading zero is too). The clock sets itself from the internet when it is on Wi-Fi, else from your phone, and keeps going without either; after a power cut it needs one of the two again.</dd>
<dt>Temperature</dt><dd>If turned on under Weather: for 6 seconds in place of the time, blue when cold, red when hot.</dd>
<dt>Hourly animation</dt><dd>A rainbow wave or fireworks on the hour (Extras), not at night.</dd>
</dl>

<h2 id="h-wifi">Phone and Wi-Fi</h2>
<p>The <b>BallClock</b> app on an Android phone talks to the clock over Bluetooth, so no network is needed. A phone is let in once, with a touch of the ring. While the app knows the clock, the phone sets its time whenever it is near.</p>
<p><b>Wi-Fi is optional.</b> With it the clock keeps time on its own and shows the weather. This page can then open at <b>ballclock.local</b> too, from any device on the same network: switch that on under Wi-Fi. It is off at first, because the page has no password.</p>
<p><b>Backup network.</b> The clock opens its own Wi-Fi, <b>BallClock-</b> and four characters, when it has neither a phone nor a network, or when you ask (hold the ring until <b>AP</b>). It scrolls its address, 192.168.4.1, and the password. Join it and open that address: the whole page is there.</p>

<h2 id="h-button">The button</h2>
<p>The ring on the top edge is a touch button.</p>
<dl>
<dt>Tap</dt><dd>Next saved scene. Dots on the bottom row show which of them is on.</dd>
<dt>Double tap</dt><dd>Next background, keeping the digits as they are.</dd>
<dt>Hold 2 s</dt><dd>The clock goes dark, a blue ring runs round the edge and a label lights up. It is <b>AP</b>: let go to open the backup network for 15 minutes. With this page switched on for the home network it is <b>IP</b> instead: let go and the clock scrolls the page's address twice (a tap stops it).</dd>
<dt>Hold on</dt><dd>The label turns red, <b>RST</b>. Letting go before the ring closes cancels.</dd>
<dt>Hold twice</dt><dd>To forget Wi-Fi and the phones: hold until the ring closes, let go, then within 5 s hold again until the whole clock fills red. It restarts as it came.</dd>
</dl>
<p class="hint">Do not touch the ring while plugging the clock in: the button sets itself up in that moment.</p>

<h2 id="h-scenes">Scenes</h2>
<p>A scene is a whole look: background, colours, digits and how they change. The clock comes with ten and has room for two more: six with the time and four animations without it (a heart, fireflies, a swirl and a snake).</p>
<ul>
<li>Tap a scene to show it on the clock. The tile with the orange frame is on now.</li>
<li>To keep a look of your own, set it up below and tap <b>+</b>.</li>
<li>A new scene asks for a name: Morning, Party, whatever you like. Without one it is called after what it shows.</li>
<li>Changed a scene? <b>Save changes</b> keeps them in it; <b>Edit</b> lets you rename, replace or delete any scene.</li>
<li><b>Switch scenes by itself</b> steps through the saved scenes with the time, leaving out those without it; <b>Next scene</b> sets how often: from every minute to once a day, or your own hours and minutes. The button on the clock reaches every scene.</li>
<li>Scenes without the time say <b>no time</b> under the picture.</li>
<li>The pictures move about as the clock does; fire, the snake, Life and a few others are only imitated.</li>
</ul>

<h2 id="h-look">The look</h2>
<p>Everything the clock can show is in one gallery under <b>Look</b>, grouped by feel: <b>Calm</b> backgrounds, <b>Lively</b> animations, <b>Sky and weather</b> from outside, and <b>Your own</b>. On a phone each group is a row: swipe it sideways for more. The pictures move about as the clock does.</p>
<p><b>Show the time</b> puts the digits over whatever is chosen; turned off, the clock shows the look alone. <b>Dark</b> without the time leaves every ball off: the clock looks switched off, and with Night on it still shows the time at night.</p>
<p>Under the gallery are the settings of the chosen look: its <b>Colours</b>, <b>Background level</b> (or <b>Brightness</b> without the time), <b>Speed</b>, <b>Size</b> and <b>Direction</b>, where it has them.</p>
<p><b>Your own</b>: <b>Make your own</b> at the end of the Your own row opens the studio, a screen of its own with the animation pinned at the top while you change it; <b>Done</b> or the phone's Back returns. Start from a ready-made layered animation (Sea, Storm, Fireplace…) or a painting, empty or with a heart. Later, <b>Edit</b> under the row, or a second tap on the chosen tile, opens it again. The clock keeps four of each kind; <b>Copy</b> starts a new one from the one in the studio.</p>
<p><b>Layered</b>: up to three layers, each one kind of motion (a colour wash, a gradient, waves, clouds, sparkles, comets, rings, orbits, rain, a scanner, a pulse, a spiral or bouncing dots) in its own colours, brightness, speed and size. Layer 1 is the background; each next layer goes over the ones before it: <b>Add</b> adds its light, <b>Lighten</b> keeps the brighter, <b>Over</b> covers what is behind, <b>Mask</b> shows the layers behind only where it is lit. Every layer shows its own small preview; tap it to change it, <b>Hide</b> takes it away for a while, on the clock too, until <b>Show</b>.</p>
<p><b>Painted</b>: tap or drag over the big clock to paint in the colour picked below it, tap a ball of that colour again to rub it out; the striped circle rubs out too. Up to 32 frames: add a copy or an empty one, move them, show the frame before faintly, set how long each shows and whether they fade into each other; Fill, Clear, the arrows (move the picture) and Mirror work on the frame on screen, Undo takes back the last ones.</p>
<h3>Backgrounds and animations</h3>
<dl>
<dt>Dark</dt><dd>No background: only the digits light up, or, without the time, nothing at all.</dd>
<dt>Gradient</dt><dd>Colours flowing across the clock; Direction turns the flow.</dd>
<dt>Noise</dt><dd>Slow clouds of colour.</dd>
<dt>Fire</dt><dd>Flames rising from the bottom.</dd>
<dt>Plasma</dt><dd>Waves of colour.</dd>
<dt>Ripples</dt><dd>Drops spreading in rings.</dd>
<dt>Stars</dt><dd>Balls light up and fade one by one.</dd>
<dt>Rain</dt><dd>Drops running down.</dd>
<dt>Lava lamp</dt><dd>Slow blobs that merge.</dd>
<dt>Sky</dt><dd>The colour of the sky outside, from the sun at your town: blue by day, orange at sunset, stars at night.</dd>
<dt>Life</dt><dd>The Game of Life played on the balls.</dd>
<dt>Hourglass</dt><dd>Sand fills the clock over each hour.</dd>
<dt>Weather</dt><dd>Sky, clouds, rain, snow or a storm, as outside (needs Weather).</dd>
<dt>Heart</dt><dd>A heart beating in the middle; every beat sends out a ring.</dd>
<dt>Fireflies</dt><dd>Soft lights drifting and blinking.</dd>
<dt>Swirl</dt><dd>Spiral arms turning around the middle; Size sets how many.</dd>
<dt>Snake</dt><dd>A snake that finds its way to the food, grows with every bite and starts again when it is stuck or long; Size sets how long it may grow.</dd>
<dt>Bounce</dt><dd>Balls of light bouncing off the edges, with trails; Size sets how many.</dd>
<dt>Equalizer</dt><dd>Bars jumping as to music, with a peak ball that falls slowly.</dd>
<dt>Mood light</dt><dd>The whole clock in one slowly changing colour: a soft lamp for the evening.</dd>
<dt>Code rain</dt><dd>Columns of falling code, a bright head on each; Size sets how long the trails are.</dd>
<dt>Meteors</dt><dd>Shooting stars crossing the clock; Size sets how many.</dd>
<dt>Kaleidoscope</dt><dd>Waves folded into six mirrored slices, slowly turning.</dd>
<dt>Radar</dt><dd>A beam sweeping round the middle and lighting up blips; Size sets how long its trail glows.</dd>
<dt>Pendulums</dt><dd>A row of pendulums, each a little faster than the one before: they fall out of step into waves and snakes and line up again.</dd>
<dt>Bubbles</dt><dd>Bubbles rising and wobbling, brighter at the rim.</dd>
<dt>Aurora</dt><dd>Northern lights: curtains of colour waving along the top.</dd>
<dt>Warp</dt><dd>Stars rushing out of the middle towards you.</dd>
<dt>DNA</dt><dd>Two strands twisting round each other.</dd>
<dt>Solid colour</dt><dd>The whole clock in one colour, as a backlight: tap a colour or + for any; Colour and Saturation fine-tune it.</dd>
</dl>
<p><b>Colours</b> are the palette the background takes its colours from. <b>Your own colours</b> makes one of up to six colours you pick, smooth or in stripes, with a name; the clock keeps four, and they work everywhere a palette does, own animations included. <b>Background level</b> dims the background only, so the digits stand out. <b>Speed</b> and <b>Size</b> change how fast it moves and how big its shapes are.</p>
<p><b>Digits stand out</b> dims the background where it comes close to the digits in colour and brightness: the balls touch, and a ball as bright as a digit and of its colour merges with it. Other colours keep more of their light. It is one setting for every scene; turn it down for brighter backgrounds, or up if the digits still get lost.</p>
<p><b>Digit styles</b>: Solid colour; Palette (the background's colours); Rainbow; Cut out (dark digits cut out of the background); Glow (a soft halo). <b>Fonts</b>: plain, slanted, wide. <b>When the minute changes</b>: the new digits fade, roll, fall in as balls, dissolve, or a random one of these; <b>Play the minute change now</b> shows it on the clock right away.</p>

<h2 id="h-bright">Brightness</h2>
<ul>
<li><b>Brightness</b> is for the whole clock. With <b>Follow the room light</b> on, the light sensor on the top edge sets it between <b>In a dark room</b> and <b>In daylight</b>; the line below the sliders says where it is now.</li>
<li><b>Background level</b> (under Background) is separate: how bright the background is next to the digits.</li>
<li>Very bright looks may be held back a little: the clock keeps its power draw within what the adapter gives.</li>
</ul>

<h2 id="h-night">Night</h2>
<p>At night only the digits stay on, dim and in the night colour; the hourly animation and the temperature wait for the morning. <b>Schedule</b> uses the hours you set (23:00 to 7:00 at first); <b>When dark</b> starts the night when the room light falls below the level you set; <b>Off</b> keeps the day look always.</p>

<h2 id="h-weather">Weather</h2>
<p>With <b>Get the weather</b> on, the clock asks open-meteo.com for the weather at your town every 15 minutes. It sends only the town's coordinates; no account or key is needed. It needs Wi-Fi with internet: the phone does not pass it on. The weather is used by the outside temperature and the Weather background; if it cannot be fetched for three hours, they wait.</p>

<h2 id="h-place">Time and place</h2>
<ul>
<li><b>Find your town</b> sets the time zone and the place for the sky and the weather in one go. The search runs on this phone or computer and needs its internet.</li>
<li>The <b>time zone</b> list covers summer time where it applies; <b>Use this device's time zone</b> copies the one this phone or computer is set to.</li>
<li><b>Exact values</b>: latitude, longitude and the time zone as a POSIX rule, for places the search does not find.</li>
</ul>

<h2 id="h-trouble">If something is wrong</h2>
<dl>
<dt>This page does not open</dt><dd>On the home network it opens only when switched on in the app, under Wi-Fi; then the phone or computer must be on the same Wi-Fi as the clock. Some devices do not open <b>ballclock.local</b>: hold the ring 2 s until IP lights up, let go, and type the address the clock scrolls. Bookmark it. Otherwise use the app or the backup network.</dd>
<dt>The app does not find the clock</dt><dd>Turn Bluetooth on and stand near the clock. Unplug the clock and plug it in again.</dd>
<dt>White dashes for long</dt><dd>The clock is on Wi-Fi but cannot reach the internet. Check the router, or set the time from your phone under Device.</dd>
<dt>New router or password</dt><dd>Choose the network again under <b>Wi-Fi</b>.</dd>
<dt>The time is off by hours</dt><dd>Set the time zone under Time and place.</dd>
<dt>Too bright at night</dt><dd>Lower Night brightness, or In a dark room under Brightness.</dd>
<dt>Weird colours or flicker</dt><dd>Use only the 5 V adapter that came with the clock.</dd>
</dl>

<h2 id="h-device">Updates and resets</h2>
<p><b>Service mode…</b> under Device opens tests for the balls: <b>Fill</b> lights them all in one colour, <b>One ball</b> lights the ball you tap on the picture (or step with the arrows), <b>Running</b> sends a ball along the strip in wiring order, <b>R G B W</b> shows every channel in turn. Below are figures about the clock: memory, current, the light sensor, the signal and why it last started (a power dip there points to the power supply). The test ends when you leave the screen.</p>
<p>Under Device → Update and reset: the app has <b>Update the clock</b>, a browser has <b>Update firmware</b> for a new firmware file. Either way the clock shows a green ring and restarts, settings stay. <b>Reset settings</b> brings back the looks, scenes, night and place the clock came with; Wi-Fi stays. <b>Reset everything</b> also forgets Wi-Fi and the phones.</p>

<div class="actions" style="margin-top:1.5rem"><button type="button" class="small" id="helpTour">Show the short tour of the page</button></div>
</article></div>
<div id="toast"></div>
<div id="tour" hidden><div id="tourShade"></div><div id="tourHole"></div>
<div id="tourCard" role="dialog" aria-modal="true" aria-labelledby="tourTitle"><b id="tourTitle"></b><p id="tourText"></p>
<div class="tourNav"><button type="button" id="tourSkip">Skip</button><span id="tourStep"></span><button type="button" id="tourBack">Back</button><button type="button" class="primary" id="tourNext">Next</button></div></div></div>
<script>
'use strict';
const $=id=>document.getElementById(id);
const h=(tag,attrs={},...kids)=>{const e=document.createElement(tag);for(const[k,v]of Object.entries(attrs)){if(k=='on')for(const[ev,f]of Object.entries(v))e.addEventListener(ev,f);else if(k in e&&typeof v!='string')e[k]=v;else e.setAttribute(k,v)}e.append(...kids);return e};

// Labels for the firmware's lists, by index (settings.h, palettes.h, font.h).
// What each background uses: p palette, b brightness, s speed, z size, a angle, place: location.
const BACKS=[['Off','',''],['Gradient','pbsza'],['Noise','pbsz'],['Fire','pbsz'],['Plasma','pbsz'],['Ripples','pbsz'],
['Stars','pbsz'],['Rain','pbsz'],['Lava lamp','pbsz'],['Sky','b','place'],['Life','pbsz'],['Hourglass','pbsz'],['Weather','b','weather'],
['Heart','pbsz'],['Fireflies','pbsz'],['Swirl','pbsz'],['Snake','pbsz'],['Bounce','pbsz'],['Equalizer','pbsz'],['Mood light','pbsz'],
['Code rain','pbsz'],['Meteors','pbsz'],['Kaleidoscope','pbsz'],['Radar','pbsz'],['Pendulums','pbsz'],['Bubbles','pbsz'],['Aurora','pbsz'],['Warp','pbsz'],['DNA','pbsz'],
['Solid colour','bza']];
const BACK_HINT=['Only the digits light up.','Colours flowing across the clock.','Slow clouds of colour.','Flames rising from the bottom.','Waves of colour.',
'Drops spreading in rings.','Balls light up and fade.','Drops running down.','Slow blobs that merge.',
'The colour of the sky outside, from the sun at your place.','Game of Life on the balls.','Sand fills the clock over the hour.',
'Clouds, rain, snow or a storm, from the forecast for your place.',
'A heart beating in the middle and sending out rings.','Soft lights drifting and blinking, like fireflies.','Spiral arms turning around the middle.',
'A snake hunting for food; it grows with every bite.','Balls of light bouncing off the edges.','Bars jumping as to music.',
'The whole clock in one slowly changing colour: a lamp more than a show.',
'Columns of falling code, a bright head on each; Size sets the trail.','Shooting stars crossing the clock; Size sets how many.',
'Waves folded into six mirrored slices, as in a kaleidoscope.','A beam sweeping round the middle and lighting up blips.',
'A row of pendulums falling out of step into waves and meeting again.','Bubbles rising and wobbling; Size sets how many.',
'Northern lights: curtains of colour waving along the top.','Stars rushing out of the middle towards you.',
'Two strands twisting round each other.',
'The whole clock in one colour, as a backlight: pick it below.'];
// The owner's palettes after the built-in ones (settings.h: kPalBuiltIn, kUserPals, kPalStops)
const PAL_USER=31,USER_PALS=4,PAL_STOPS=6;
const UPALS=[null,null,null,null];
const palName=i=>i>=PAL_USER?(UPALS[i-PAL_USER]||{name:'Own colours'}).name||'Own colours':PALS[i]||PALS[0];
// every palette there is, own ones first, as [index, name]
const allPals=()=>[...UPALS.map((u,k)=>u&&[PAL_USER+k,palName(PAL_USER+k)]).filter(Boolean),...PALS.map((n,i)=>[i,n])];
const PALS=['Heat','Fire','Wood fire','Red fire','Lithium','Sodium','Copper','Alcohol','Lava','Party','Rainbow','Rainbow stripes',
'Clouds','Ocean','Forest','Sunset','Blue and red','Optimus','Warm','Cold','Hot','Pink','Comfy','Cyberpunk','Girl','Christmas',
'Acid','Blue smoke','Gummy','Leo','Aurora'];
// The look gallery: every background and animation, by feel; each with the
// colours it looks best in (palette index). Your own come after them.
const GROUPS=[['Calm',[0,29,19,1,2,8,4,26,6,14,5,11]],['Lively',[3,7,13,15,16,17,18,20,21,22,23,24,25,27,28,10]],['Sky and weather',[9,12]]];
const BEST={1:10,2:30,3:1,4:9,5:10,6:12,7:7,8:15,10:10,11:15,13:21,14:6,15:9,16:10,17:9,18:0,19:30,20:14,21:9,22:10,23:14,24:10,25:13,26:30,27:19,28:9};
const BACK_MIX=100,MIX_SLOTS=4;  // settings.h: kBackMix, kMixSlots
const backName=b=>{const o=ownOf(b);return o?(o.list[b-o.base]||{name:'Own animation'}).name||'Untitled':b?(BACKS[b]||BACKS[0])[0]:'Dark'};
// a scene's name: the owner's, or what it shows
const sceneName=i=>(st.names||[])[i]||(st.looks[i]?backName(st.looks[i][0]):'');
const fitSceneName=n=>fitBytes(n.replace(/["\\]/g,'').trim(),23);
const MIX_KINDS=['Off','Colour wash','Gradient','Waves','Clouds','Sparkles','Comets','Rings','Orbits','Rain','Scanner','Pulse','Spiral','Bouncing dots'];
const BLENDS=['Add','Lighten','Over','Mask'];
const BLEND_HINT=['Adds its light to the layers below.','Keeps the brighter of this layer and the ones below.',
'Covers the layers below where it is lit.','Shows the layers below only where this one is lit; it is not drawn itself.'];
const STYLES=['Solid colour','Palette','Rainbow','Cut out','Glow','No digits'];
const FONTS=['Plain','Slanted','Wide'];
const TRANS=['None','Fade','Roll','Fall','Dissolve','Random'];
const CHIMES=['Nothing','Rainbow wave','Fireworks','Wave or fireworks'];
const NIGHTS=['Off','Schedule','When dark'];
const COLORS=['#ffbe78','#ffffff','#ff2000','#ff7000','#ffc800','#30ff40','#00e0ff','#2050ff','#a020ff','#ff3090'];
const SOLIDS=['#ff2000','#ff7000','#ffc800','#30ff40','#00e0ff','#2050ff','#a020ff','#ff3090','#ffffff','#ffbe78'];
// a colour as Solid colour keeps it: hue in angle, saturation in size, value in the level
function pickSolid(c){
  const[r,g,b]=rgb(c),mx=Math.max(r,g,b),mn=Math.min(r,g,b),d=mx-mn;
  let hh=0;if(d)hh=mx==r?((g-b)/d+6)%6:mx==g?(b-r)/d+2:(r-g)/d+4;
  set({angle:Math.round(hh*256/6)%256,scale:mx?Math.round(d/mx*100):0,backBright:Math.max(mx,8)});
}
const NCOLORS=['#ff1400','#ff5000','#ffa040','#ffffff','#2050ff','#a020ff'];

// Time zones: POSIX rule for the clock, the IANA names a phone reports.
const ZONES=[
['UTC+2 · Kaliningrad','EET-2','Europe/Kaliningrad'],
['UTC+2, +3 in summer · Kyiv, Helsinki, Riga, Athens','EET-2EEST,M3.5.0/3,M10.5.0/4','Europe/Kyiv Europe/Kiev Europe/Helsinki Europe/Riga Europe/Vilnius Europe/Tallinn Europe/Sofia Europe/Athens Europe/Bucharest'],
['UTC+3 · Moscow, St Petersburg, Volgograd','MSK-3','Europe/Moscow Europe/Simferopol Europe/Kirov Europe/Volgograd'],
['UTC+3 · Minsk, Istanbul','<+03>-3','Europe/Minsk Europe/Istanbul Asia/Istanbul'],
['UTC+4 · Samara, Saratov, Tbilisi, Yerevan, Baku, Dubai','<+04>-4','Europe/Samara Europe/Saratov Europe/Ulyanovsk Europe/Astrakhan Asia/Tbilisi Asia/Yerevan Asia/Baku Asia/Dubai'],
['UTC+5 · Yekaterinburg, Almaty, Tashkent','<+05>-5','Asia/Yekaterinburg Asia/Almaty Asia/Qostanay Asia/Tashkent Asia/Samarkand'],
['UTC+5:30 · India','IST-5:30','Asia/Kolkata Asia/Calcutta'],
['UTC+6 · Omsk, Bishkek','<+06>-6','Asia/Omsk Asia/Bishkek'],
['UTC+7 · Novosibirsk, Krasnoyarsk, Tomsk','<+07>-7','Asia/Novosibirsk Asia/Krasnoyarsk Asia/Tomsk Asia/Barnaul Asia/Novokuznetsk'],
['UTC+8 · Irkutsk, China','<+08>-8','Asia/Irkutsk Asia/Shanghai Asia/Singapore'],
['UTC+9 · Yakutsk, Chita, Tokyo, Seoul','<+09>-9','Asia/Yakutsk Asia/Chita Asia/Khandyga Asia/Tokyo Asia/Seoul'],
['UTC+10 · Vladivostok','<+10>-10','Asia/Vladivostok Asia/Ust-Nera'],
['UTC+11 · Magadan, Sakhalin','<+11>-11','Asia/Magadan Asia/Sakhalin Asia/Srednekolymsk'],
['UTC+12 · Kamchatka, Chukotka','<+12>-12','Asia/Kamchatka Asia/Anadyr'],
['UTC+0, +1 in summer · London','GMT0BST,M3.5.0/1,M10.5.0','Europe/London'],
['UTC+1, +2 in summer · Berlin, Paris, Warsaw, Prague, Rome','CET-1CEST,M3.5.0,M10.5.0/3','Europe/Berlin Europe/Paris Europe/Warsaw Europe/Prague Europe/Rome Europe/Madrid Europe/Vienna Europe/Amsterdam Europe/Brussels Europe/Stockholm Europe/Oslo Europe/Copenhagen Europe/Budapest Europe/Belgrade Europe/Zurich'],
['UTC+2, +3 in summer · Israel','IST-2IDT,M3.4.4/26,M10.5.0','Asia/Jerusalem Asia/Tel_Aviv'],
['UTC−5, −4 in summer · New York, Toronto','EST5EDT,M3.2.0,M11.1.0','America/New_York America/Toronto America/Detroit'],
['UTC−6, −5 in summer · Chicago','CST6CDT,M3.2.0,M11.1.0','America/Chicago'],
['UTC−7, −6 in summer · Denver','MST7MDT,M3.2.0,M11.1.0','America/Denver'],
['UTC−8, −7 in summer · Los Angeles, Vancouver','PST8PDT,M3.2.0,M11.1.0','America/Los_Angeles America/Vancouver'],
['UTC','UTC0','UTC Etc/UTC'],
];
const zoneOf=iana=>ZONES.find(z=>z[2].split(' ').includes(iana));
// A zone missing from the list: its rule worked out from the browser's own
// zone data. Europe and North America change on known Sundays; elsewhere the
// clock keeps the standard offset all year and the label says so.
const two=n=>String(n).padStart(2,'0');
const utc=m=>{const a=Math.abs(m);return(m<0?'−':'+')+Math.floor(a/60)+(a%60?':'+two(a%60):'')};
const pname=m=>{const a=Math.abs(m);return'<'+(m<0?'-':'+')+two(Math.floor(a/60))+(a%60?two(a%60):'')+'>'};
const poff=m=>{const a=Math.abs(m);return(m>0?'-':'')+Math.floor(a/60)+(a%60?':'+two(a%60):'')};
function offsetAt(iana,d){
  const p={};
  for(const x of new Intl.DateTimeFormat('en-US',{timeZone:iana,hourCycle:'h23',year:'numeric',month:'numeric',day:'numeric',hour:'numeric',minute:'numeric'}).formatToParts(d))p[x.type]=+x.value;
  return Math.round((Date.UTC(p.year,p.month-1,p.day,p.hour%24,p.minute)-d.getTime())/60000);
}
function zoneFor(iana){
  const z=zoneOf(iana);if(z)return[z[0],z[1]];
  let jan,jul;
  try{const y=new Date().getFullYear();jan=offsetAt(iana,new Date(Date.UTC(y,0,15)));jul=offsetAt(iana,new Date(Date.UTC(y,6,15)))}catch(e){return null}
  if(isNaN(jan)||isNaN(jul))return null;
  const city=iana.split('/').pop().replace(/_/g,' '),std=Math.min(jan,jul),dst=Math.max(jan,jul);
  let rule=pname(std)+poff(std),label='UTC'+utc(std);
  if(dst!=std){
    const dname=pname(dst)+(dst-std==60?'':poff(dst));
    if(/^Europe\//.test(iana)&&jul>jan&&std%60==0){rule+=dname+',M3.5.0/'+(1+std/60)+',M10.5.0/'+(1+dst/60);label+=', '+utc(dst)+' in summer'}
    else if(/^America\//.test(iana)&&jul>jan){rule+=dname+',M3.2.0,M11.1.0';label+=', '+utc(dst)+' in summer'}
    else label+=' all year: summer time is not followed';
  }
  return[label+' · '+city,rule];
}
function ruleLabel(tz){const m=/^(?:<[^>]*>|[A-Za-z]+)([+-]?)(\d{1,2})(?::(\d\d))?/.exec(tz);if(!m)return'Custom: '+tz;
  const off=(m[1]=='-'?1:-1)*(m[2]*60+(+m[3]||0));return'UTC'+utc(off)+(/,/.test(tz)?', with summer time':'')}
const tzLabel=tz=>{const z=ZONES.find(z=>z[1]==tz);return z?z[0]:localStorage.getItem('tz@'+tz)||ruleLabel(tz)};
const zoneName=tz=>tzLabel(tz).replace(/^Custom: /,'');
const TZ_RULE=/^(<[+-]?\w{1,6}>|[A-Za-z]{3,6})[+-]?\d{1,2}(:\d\d){0,2}((<[+-]?\w{1,6}>|[A-Za-z]{3,6})([+-]?\d{1,2}(:\d\d){0,2})?(,(M\d{1,2}\.\d\.\d|J?\d{1,3})(\/[+-]?\d{1,3}(:\d\d){0,2})?){2})?$/;
function setZone(z){localStorage.setItem('tz@'+z[1],z[0]);set({tz:z[1]})}

let st=null,meta=null,editing=false,lastScene=-1;

// --- the transport: in the app, requests go over Bluetooth through a bridge -------
const APP=!!window.BallClockApp;
if(APP)document.getElementById('offline').textContent='The clock does not answer. Check that it is plugged in, that Bluetooth is on and that you are near it. Changes you make are kept and sent when it is back.';
const waiting=new Map();let reqId=0;
window.__clockReply=(id,status,type,body)=>{const w=waiting.get(id);if(w){waiting.delete(id);w({status,type,body})}};
function bridge(url,params,ms){
  return new Promise((ok,fail)=>{
    const id=++reqId,t=setTimeout(()=>{waiting.delete(id);fail(new Error('timeout'))},ms);
    waiting.set(id,r=>{clearTimeout(t);ok(r)});
    BallClockApp.request(id,params?'POST':'GET',url,params?new URLSearchParams(params).toString():'');
  });
}
// a last word as the page goes away
function farewell(url,params){
  if(APP)BallClockApp.request(++reqId,'POST',url,new URLSearchParams(params).toString());
  else navigator.sendBeacon(url,new URLSearchParams(params));
}

// --- talking to the clock --------------------------------------------------------
// One request at a time; changes made meanwhile merge into the next one, so a
// slow link never gets a pile of requests. Failed requests stay queued.
const queue=[];let busy=false,offline=false,retryAt=0,uploading=false;
function status(){
  const s=$('status');
  $('offline').classList.toggle('on',offline);
  if(!st)return;
  s.className=offline?'off':(busy||queue.length?'saving':'');
  $('statusText').textContent=offline?'Offline':(busy||queue.length?'Saving…':'Connected');
  $('offline').classList.toggle('on',offline);
}
async function req(url,params){
  if(APP){
    const r=await bridge(url,params,10000);
    if(r.status<200||r.status>=300)throw new Error(r.status);
    return r.status==200&&r.type.includes('json')?JSON.parse(r.body):null;
  }
  const ctl=new AbortController(),t=setTimeout(()=>ctl.abort(),7000);
  try{
    const r=await fetch(url,params?{method:'POST',body:new URLSearchParams(params),signal:ctl.signal}:{signal:ctl.signal,cache:'no-store'});
    if(!r.ok&&r.status!=204)throw new Error(r.status);
    return r.status==200&&(r.headers.get('content-type')||'').includes('json')?await r.json():null;
  }finally{clearTimeout(t)}
}
function send(url,params,merge){
  const last=queue[queue.length-1];
  if(merge&&last&&last.url==url&&!last.sent)Object.assign(last.params,params);
  else queue.push({url,params:{...params}});
  pump();
}
const set=p=>{Object.assign(st,p);render();send('/api/set',p,true)};
async function pump(){
  status();
  if(busy||!queue.length||uploading)return;  // the clock serves one request at a time
  busy=true;const job=queue[0];job.sent=true;status();
  try{
    const s=await req(job.url,job.params);
    queue.shift();offline=false;
    if(s&&!queue.length)apply(s);
  }catch(e){
    job.sent=false;offline=true;retryAt=Date.now()+3000;
  }
  busy=false;status();
  if(!offline)pump();
}
setInterval(async()=>{
  if(document.hidden||uploading)return;
  if(offline&&Date.now()>=retryAt){
    if(queue.length)return pump();
    try{apply(await req('/api/state'));offline=false}catch(e){retryAt=Date.now()+3000}
    return status();
  }
  if(!offline&&!busy&&!queue.length&&Date.now()-lastPoll>(APP?30000:5000)){
    lastPoll=Date.now();
    try{const s=await req('/api/state');if(!busy&&!queue.length)apply(s)}catch(e){offline=true;retryAt=Date.now()+3000;status()}
  }
},1000);
let lastPoll=Date.now();
window.onClockEvent=code=>{if(code=='s')lastPoll=0;else if(code=='u')toast('The clock is getting an update')};
let firstVersion='';
function apply(s){
  // a page left open over a firmware update reloads, so it knows the new lists
  if(s.version&&firstVersion&&s.version!=firstVersion&&!uploading)return location.reload();
  firstVersion=firstVersion||s.version||'';
  st=s;lastPoll=Date.now();
  if(s.animRev!==undefined&&s.animRev!=animRevKnown)setTimeout(syncAnims,50);
  render();
}
function toast(text){const t=$('toast');t.textContent=text;t.classList.add('on');clearTimeout(t.timer);t.timer=setTimeout(()=>t.classList.remove('on'),2200)}

// --- building blocks -----------------------------------------------------------------
const hex=(r,g,b)=>'#'+[r,g,b].map(v=>v.toString(16).padStart(2,'0')).join('');
const rgb=v=>[1,3,5].map(i=>parseInt(v.slice(i,i+2),16));
const pct=v=>Math.round(v*100/255)+'%';
function chips(box,labels,key,extra){
  box.replaceChildren(...labels.map((l,i)=>h('button',{type:'button','aria-pressed':'false',on:{click:()=>set({[key]:i,...(extra?extra(i):{})})}},l)));
}
function mark(box,i){[...box.children].forEach((b,k)=>{b.classList.toggle('on',k==i);b.setAttribute('aria-pressed',k==i)})}
function slider(box,key,label,min,max,fmt){
  const out=h('output');
  const input=h('input',{type:'range',min,max,id:'s_'+key,'aria-label':label,on:{
    input:e=>{const v=+e.target.value,p={[key]:v};out.textContent=fmt(v);
    if(key=='brightMin'&&v>st.brightMax)p.brightMax=v;
    if(key=='brightMax'&&v<st.brightMin)p.brightMin=v;
    set(p)}}});
  box.append(h('div',{class:'slider'},h('label',{for:'s_'+key},label),out,input));
  sliders.push([input,out,key,fmt]);
}
const sliders=[];
function colors(box,list,keys){
  const pick=h('input',{type:'color','aria-label':'Any colour',on:{input:e=>{const[r,g,b]=rgb(e.target.value);set({[keys[0]]:r,[keys[1]]:g,[keys[2]]:b})}}});
  box.replaceChildren(...list.map(c=>h('button',{type:'button',style:'background:'+c,'aria-label':c,'data-c':c,on:{click:()=>{const[r,g,b]=rgb(c);set({[keys[0]]:r,[keys[1]]:g,[keys[2]]:b})}}})),
    h('label',{title:'Any colour'},'+',pick));
}
function markColor(box,c){
  let found=false;
  for(const b of box.querySelectorAll('button')){const on=b.dataset.c==c;b.classList.toggle('on',on);found=found||on}
  const l=box.querySelector('label');l.classList.toggle('on',!found);
  if(!found){l.style.background=c;l.style.color='transparent'}else{l.style.background='';l.style.color=''}
  if(document.activeElement!==l.firstElementChild)l.querySelector('input').value=c;
}
function palCss(i){
  const P=PV.pal&&PV.pal[i];if(!P)return'#888';
  return'linear-gradient(90deg,'+P.map(c=>hex(...c.map(Math.round))).join(',')+')';
}
function options(sel,list){sel.replaceChildren(...list.map(([v,l])=>h('option',{value:String(v)},l)))}
function choose(sel,v,label){
  v=String(v);
  if(![...sel.options].some(o=>o.value==v))sel.append(h('option',{value:v},label||v));
  if(document.activeElement!==sel)sel.value=v;
}

// --- previews: the clock drawn from its own layout, fonts and palettes --------------
// Close to what the clock shows: the same balls, digits and palettes, and the
// backgrounds moving. The animations from Code rain on are the clock's own
// formulas (backgrounds.cpp); fire, the snake, Life and the others that keep
// state on the clock are imitated.
const PV={};
function pvInit(){
  const b=meta.balls||[];PV.n=b.length/2;PV.gx=[];PV.row=[];PV.at={};
  for(let i=0;i<PV.n;i++){PV.gx.push(b[2*i]);PV.row.push(b[2*i+1]);PV.at[b[2*i]+','+b[2*i+1]]=i}
  PV.pal=(meta.palettes||[]).map(p=>[...Array(16)].map((_,k)=>rgb('#'+p.slice(k*6,k*6+6))));
  PV.sand=[...Array(PV.n).keys()].sort((a,c)=>((6-PV.row[a])*100+Math.abs(PV.gx[a]-19))-((6-PV.row[c])*100+Math.abs(PV.gx[c]-19)));
  PV.cov=new Map();
}
// The heart: half-widths of its rows from gx 19 (the top row has two lobes).
const HEART=[4,5,4,3,2,1,0];
const W=4864,H=1332,TAU=Math.PI*2,K=[0,0,0],s16=t=>Math.sin(t*Math.PI/32768)*32767;
const hsh=(a,b)=>{let x=Math.imul(a,0x9E3779B1)^Math.imul(b+0x7F4A7C15,0x85EBCA77);x^=x>>>15;x=Math.imul(x,0xC2B2AE3D);return x>>>24};
function palAt(p,idx){idx=((Math.round(idx)%65536)+65536)%65536;const P=PV.pal[p]||PV.pal[0],i=idx>>12,f=(idx>>4&255)/256,a=P[i],c=P[(i+1)&15];return a.map((v,k)=>v+(c[k]-v)*f)}
const mul=(c,k)=>c.map(v=>v*k),mix=(a,c,t)=>a.map((v,k)=>v+(c[k]-v)*t),add=(a,c)=>a.map((v,k)=>Math.min(255,v+c[k]));
const clamp=v=>v<0?0:v>1?1:v,frac=v=>v-Math.floor(v),pv=(p,idx,v)=>mul(palAt(p,idx),clamp(v));
const bump=(t,at,len)=>t<at||t>=at+len?0:Math.sin(Math.PI*(t-at)/len);
const tri=z=>{z=frac(z);return z<.5?z*2:2-z*2};
// fx.cpp's hsv8, integer for integer
function hsv8(h,s,v){const r=Math.floor(h/43),rem=(h-r*43)*6,p=(v*(255-s))>>8,q=(v*(255-((s*rem)>>8)))>>8,t=(v*(255-((s*(255-rem))>>8)))>>8;
  return[[v,t,p],[q,v,p],[p,v,t],[p,q,v],[t,p,v],[v,p,q]][Math.min(r,5)]}
function hue(x){const h=(x%256+256)%256/256*6,i=Math.floor(h),f=h-i,q=255*(1-f),t=255*f;return[[255,t,0],[q,255,0],[0,255,t],[0,q,255],[t,0,255],[255,0,q]][i%6]}
// ball i of a look's background at T ms, at full background level
function backAt(L,i,T){
  const x=PV.gx[i]*128,y=PV.row[i]*222,g=PV.gx[i],row=PV.row[i],p=L.pal,s=L.scale,sp=L.speed,cnt=Math.floor(T*sp/64);
  switch(L.back){
    case 1:{const a=L.angle*TAU/256,ca=Math.cos(a),sa=Math.sin(a),cs=[0,W*ca,-H*sa,W*ca-H*sa],lo=Math.min(...cs),hi=Math.max(...cs);
      return palAt(p,(x*ca-y*sa-lo)/Math.max(hi-lo,1)*1023*s+cnt*2)}
    case 2:case 12:{const fx=(L.back==12?30:s)*Math.PI/60000,fy=fx*1.15,a=L.back==12?T*.0004:cnt*.0016;
      const v=Math.sin(x*fx+1.7+a)+Math.sin(y*fy*2.2+.3-a*.8)+Math.sin((x+y)*fx*.7+2.1+a*.6)+Math.sin((x-y)*fx*1.3+.5-a*.5);
      const c=palAt(L.back==12?12:p,32768+v*3600);return L.back==12?mul(c,160/255):c}
    case 3:{const h=Math.max(0,Math.min(255,255*Math.pow(row/6,1.6)*.95+(hsh(i,3+Math.floor(T/(120-sp*.8)))-128)*.6));return palAt(p,h*240)}
    case 4:{const k=2+Math.floor(s/5),t=cnt,cx=W/2+s16(t*3)*(W/2)/32768,cy=H/2+s16(t*5+10000)*H/32768;
      const v=s16(x*k+t*8)+s16(y*k*2+t*5)+s16((x+y)*k/2-t*6)+s16(Math.hypot(x-cx,y-cy)*k+t*7);return palAt(p,v/6+t)}
    case 5:{const w=150+s*4;let c=K;for(let k=0;k<3;k++){const a=(T+k*900)/2400,e=Math.floor(a),age=(a-e)*2400,j=hsh(k*7+e,5)%PV.n,
      d=Math.abs(Math.hypot(x-PV.gx[j]*128,y-PV.row[j]*222)-age*(1000+sp*25)/1000);if(d<w)c=add(c,mul(palAt(p,hsh(k*7+e,6)<<8),(1-d/w)*(1-age/2400)))}return c}
    case 6:{const P=1400+hsh(i,5)*10,a=T*(1+sp/25)/P+hsh(i,6)/255,e=Math.floor(a),f=a-e;
      return hsh(i*3+e,7)<25+s/2?mul(palAt(p,hsh(i,8)<<8),f<.1?f*10:(1-(f-.1)/.9)**2):K}
    case 7:{if(hsh(g,5)>=170)return K;const hd=(T*(2+sp*.08)/1000+hsh(g,7)/255*9)%9,d=hd-row;return d>=0&&d<3?mul(palAt(p,hsh(g,9)<<8),1-d/3):K}
    case 8:{const fx=[7,11,5,13,9],fy=[13,7,11,5,17],ph=[0,20000,41000,9000,52000],tt=Math.floor(cnt/4),r=200+s*4;let f=0;
      for(let b=0;b<5;b++){const bx=W/2+s16((tt*fx[b]+ph[b])&65535)*(W/2)/32768,by=H/2+s16((tt*fy[b]+ph[b]*3)&65535)*(H/2+150)/32768;
        f+=r*r/(((x-bx)**2+(y-by)**2)/64+1)}
      return palAt(p,(f<40?0:f>125?255:(f-40)*3)*240)}
    case 9:{const c=mix(rgb('#1e5aff'),rgb('#78b4ff'),row/6),d=Math.hypot(x-.72*W,y-.25*H);return d<650?c.map((v,k)=>Math.min(255,v+[255,190,90][k]*(1-d/650))):c}
    case 10:return hsh(i,10+Math.floor(T/700))<85?palAt(p,(hsh(i,11)%6)*3000+s*600):K;
    case 11:{const k=PV.sand.indexOf(i);return k<PV.n*.45?palAt(p,k*512*(s+10)/60):K}
    case 13:{const P=1700-sp*10,ph=T%P,beat=Math.min(1,bump(ph,0,170)+.55*bump(ph,230,200)),gg=g-19,
      inH=(a,b)=>b>=0&&b<7&&Math.abs(a)<=HEART[b]&&!(b==0&&a==0);
      if(inH(gg,row))return mul(palAt(p,row*1500+2000),(150+105*beat)/255);
      let c=K;const dd=Math.hypot(x-19*128,(y-3*222)*2),wd=160+s*3;
      for(let k=0;k<3;k++){const age=ph+k*P;if(age>=2400)continue;const df=Math.abs(dd-(700+age*1.2));if(df<wd)c=add(c,mul(palAt(p,4000),(1-df/wd)*(1-age/2400)*120/255))}
      if([[2,0],[1,-1],[-1,-1],[-2,0],[-1,1],[1,1]].some(([a,b])=>inH(gg+a,row+b)))c=add(c,mul(palAt(p,4000),(15+80*beat)/255));
      return c}
    case 14:{const n=5+Math.floor(s/9);let c=K;for(let k=0;k<n;k++){
      const fx=.5+.42*Math.sin(cnt*.0004*(1+hsh(k,3)/255)+k*2.1),fy=.5+.45*Math.sin(cnt*.00055*(1+hsh(k,4)/255)+k*1.3),d=Math.hypot(x-fx*W,y-fy*H);
      if(d>=340)continue;const P=2600+hsh(k,1)*12,sv=Math.sin(((T+hsh(k,2)*40)%P)/P*TAU),lv=sv>0?(30+sv*sv*225)/255:30/255;
      c=add(c,mul(palAt(p,30000+k*30000/n),lv*(1-d*d/340/340)))}return c}
    case 15:{const arms=1+Math.floor(s/34),dx=x-W/2,dy=(y-H/2)*2,r=Math.hypot(dx,dy)*.0016,w=Math.atan2(dy,dx)*arms+r-cnt*.0025,arm=.5+.5*Math.sin(w);
      return mul(palAt(p,w*65536/TAU/arms+r*4000),(25+230*arm*arm)/255)}
    case 16:{const u=T*(.0004+sp*.00003),len=8+Math.floor(s/10);
      for(let k=0;k<len;k++){const v=u-k*.09,a=19+16*Math.sin(v),b=3+3*Math.sin(v*2.3+1);
        if(Math.abs(g-a)<1.1&&Math.abs(row-b)<.6)return k?mul(palAt(p,(k-1)*2200+cnt*3),1-k*.6/len):[255,250,235]}
      return i==hsh(Math.floor(u/3),1)%PV.n?[200,190,180]:K}
    case 17:{const n=2+Math.floor(s/25),v=(.35+sp*.012)/W;let c=K;
      for(let k=0;k<n;k++)for(let tr=0;tr<4;tr++){const tt=T-tr*60,bx=tri(tt*v*.71+hsh(k,1)/255)*W,by=tri(tt*v*2.3+hsh(k,2)/255)*H,d=Math.hypot(x-bx,y-by);
        if(d<300)c=c.map((q,j)=>Math.max(q,palAt(p,k*65536/n)[j]*(1-d*d/90000)*(1-tr*.25)))}
      return c}
    case 18:{const c2=g>>1,hh=6-row,P=800-sp*4,kick=Math.exp(-(T%P)/140),bass=c2<8?(8-c2)/8:0,
      lv=Math.max(.3,Math.min(7,1.8+(Math.sin(T*.0021*(1+c2%4*.3)+c2*1.7)+Math.sin(T*.0013+c2))*(1.5+s/50)+kick*bass*3.5+(c2%3==1?kick:0)));
      return hh<lv?mul(palAt(p,hh*7000+14000),Math.min(1,lv-hh)):K}
    case 19:{const dx=Math.abs(x-W/2),br=(225+30*(.5+.5*Math.sin(T*5*TAU/65536)))/255;return mul(palAt(p,cnt*3+dx*s/40),(1-dx*60/255/(W/2))*br)}
    case 20:{const k=g>>1,len=3+Math.floor(s/20),v=(2+sp*.1)*(.6+hsh(k,1)/320),d=(T/1000*v+hsh(k,3))%(7+len+hsh(k,2)%6)-1-row;
      if(d<-.5||d>=len)return K;if(d<.5)return mix(palAt(p,30000),[255,255,255],150/256);return pv(p,18000+d*3000,(1-d/len)**2)}
    case 21:{const n=2+Math.floor(s/25),P=3200-sp*22,dx=-.8,dy=.6,tr=900+s*10;let c=K;
      for(let m=0;m<n;m++){const a=(T+m*P/n+hsh(m,9)*7)/P,e=Math.floor(a),f=a-e,hx=1200+hsh(m*31+e,1)*16+dx*f*5200,hy=-300+dy*f*5200,idx=hsh(m*17+e,2)*256;
        const px=x-hx,py=y-hy,al=-(px*dx+py*dy),ac=Math.abs(px*dy-py*dx);if(al<-150||al>tr||ac>170)continue;
        const v=Math.sqrt((1-Math.max(al,0)/tr)*(1-ac/170));c=add(c,al<120?mix(pv(p,idx,v),[255,255,255].map(q=>q*v),120/256):pv(p,idx,v*v))}
      return c}
    case 22:{const t=cnt*.004,k=.0006+s*.000012,sl=TAU/6,dx=x-W/2,dy=(y-H/2)*2,r=Math.hypot(dx,dy);let a=(Math.atan2(dy,dx)+2*TAU+t*.15)%sl;if(a>sl/2)a=sl-a;
      const u=r*Math.cos(a)*k,w=r*Math.sin(a)*k,v=Math.sin(u*3+t)+Math.sin(w*5-t*.7)+Math.sin((u+w)*2+t*1.3),lit=.5+v/6;return pv(p,v*9000+t*3000+r*3,.15+.85*lit*lit)}
    case 23:{const turn=T*(.15+sp*.006)/1000,beam=frac(turn)*TAU,bh=((beam-Math.atan2(y-H/2,x-W/2))%TAU+2*TAU)%TAU,pass=Math.floor(turn)-(bh>beam?1:0);
      let c=pv(p,20000,.08+.92*Math.exp(-bh*(2.5-s*.02)));
      for(let b=0;b<4;b++)if(i==hsh(b*13+pass,5)%PV.n)c=add(c,pv(p,52000,Math.exp(-bh*.6)));return c}
    case 24:{const k=g>>1,yy=3+3.2*Math.sin(frac(T/1000*(10+k)/(60-sp*.45))*TAU),v=1-Math.abs(row-yy)/(.55+s*.012);return v>0?pv(p,k*3200,v):K}
    case 25:{const n=4+Math.floor(s/12);let c=K;for(let b=0;b<n;b++){const P=(3500+hsh(b,1)*14)*60/(20+sp),a=(T+hsh(b,2)*P/255)/P,e=Math.floor(a),f=a-e,
      r=170+hsh(b*7+e,3)*.7,bx=300+hsh(b*7+e,4)*(W-600)/255+Math.sin(f*9+b)*180,by=H+r-f*(H+2*r),d=Math.hypot(x-bx,y-by);if(d>=r+60)continue;
      const q=clamp(d/r);c=add(c,pv(p,hsh(b*7+e,6)*256,(.2+.8*q**3)*(d>r?(r+60-d)/60:1)))}return c}
    case 26:{const t=cnt*.003,xx=x*(.0009+s*.00002),w=.5+.5*Math.sin(xx*2.3+t*.6+1.3*Math.sin(xx*.9-t*.3)),fo=.5+.5*Math.sin(xx*5.1-t*1.1),
      top=1.6+1.2*Math.sin(xx*1.7+t*.4),dn=clamp(1-(row-top)/3.5)*clamp(row+1.5-top*.2);return pv(p,row*4500+w*14000+t*600,dn*(.25+.75*w)*(.6+.4*fo))}
    case 27:{const n=14+Math.floor(s/4),P=2400-sp*16,dx=x-W/2,dy=(y-H/2)*2.2;let c=K;
      for(let k=0;k<n;k++){const a0=(T+hsh(k,1)*P/255)/P,e=Math.floor(a0),f=a0-e,a=hsh(k*11+e,2)*TAU/256,ca=Math.cos(a),sa=Math.sin(a),
        hd=150+f*f*3000,ln=80+f*f*900,al=dx*ca+dy*sa,ac=Math.abs(dy*ca-dx*sa);if(ac>190||al>hd+100||al<hd-ln)continue;
        const v=(.3+.7*f)*(1-ac/190)*(al>hd?(hd+100-al)/100:1);c=add(c,mix(pv(p,hsh(k*11+e,3)*256,v),[255,255,255].map(q=>q*v),110/256))}
      return c}
    case 28:{const t=cnt*.006,ph=x*(.0011+s*.00002)-t,y1=3+2.6*Math.sin(ph),y2=3-2.6*Math.sin(ph),fr=Math.cos(ph),d1=Math.abs(row-y1),d2=Math.abs(row-y2);let c=K;
      if(d1<.7)c=add(c,pv(p,9000,(1-d1/.7)*(.6+.4*fr)));if(d2<.7)c=add(c,pv(p,42000,(1-d2/.7)*(.6-.4*fr)));
      if((g>>1)%4==0&&row>Math.min(y1,y2)+.6&&row<Math.max(y1,y2)-.6)c=add(c,pv(p,26000,.18));return c}
    case 29:return hsv8(L.angle,Math.floor(s*255/100),255);
    default:return K;
  }
}
// The clock's engineGiveWay (face.cpp): the background dims where it could be
// taken for a digit, as much as `amt` (0..255) asks.
function giveWay(b,c,amt){
  const mb=Math.max(...b),mi=Math.max(...c);if(!amt||mb<4||mi<4)return b;
  const d=Math.max(...b.map((v,k)=>Math.abs(v*255/mb-c[k]*255/mi))),same=d<=40?1:d>=150?0:(150-d)/110;
  const target=1-(1-(.35-.15*same))*amt/255,lum=x=>(Math.max(...x)+(5*x[0]+8*x[1]+3*x[2])/16)/2;
  const ratio=lum(b)/Math.max(lum(c),1),limit=target**2.2;
  return ratio<=limit?b:mul(b,limit/ratio);
}
// which balls the digits of `time` in font f cover, 1 or 0
function coverage(f,time){
  const lead=!!(st&&st.leadZero),key=f+' '+time+' '+lead;if(PV.cov.has(key))return PV.cov.get(key);
  const F=(meta.glyphs||[])[f]||(meta.glyphs||[])[0],cov=new Array(PV.n).fill(0),diag=(x,y)=>x<0||y<0||x>=20||y>=7?-1:meta.diag[y*20+x]-1;
  const m=/^(\d\d?):(\d\d)$/.exec(time||'')||[0,'12','34'],hh=+m[1],d=[hh>=10||lead?Math.floor(hh/10):-1,hh%10,+m[2][0],+m[2][1]];
  if(F)[1,5,11,15].forEach((sx,k)=>{if(d[k]<0)return;for(let c=0;c<F.w;c++){const col=F.g[d[k]*4+c];for(let r=0;r<5;r++)if(col>>r&1){const j=diag(sx+c,1+r);if(j>=0)cov[j]=1}}});
  for(const[cx,cy]of[[9,2],[F?F.colon:9,4]]){const j=diag(cx,cy);if(j>=0)cov[j]=1}
  if(PV.cov.size>40)PV.cov.clear();
  PV.cov.set(key,cov);return cov;
}
// The owner's layered animations: the clock's drawLayer and drawMix
// (backgrounds.cpp), ball by ball. MIXES holds them as the page edits them.
const MIXES=[null,null,null,null];
const isMix=b=>b>=BACK_MIX&&b<BACK_MIX+MIX_SLOTS;
function layerColors(l,ms){
  const n=PV.n,out=new Array(n).fill(K),sp=l.speed/50,T=ms/1000*sp,msp=ms*sp,a=l.angle*TAU/256,dx=Math.cos(a),dy=Math.sin(a);
  const col=(idx,v)=>mul(palAt(l.pal,idx),clamp(v)*l.bright/255),X=i=>PV.gx[i]*128,Y=i=>PV.row[i]*222;
  const max3=(c,s)=>c.map((v,k)=>Math.max(v,s[k]));
  switch(l.kind){
    case 1:for(let i=0;i<n;i++)out[i]=col(T*4000+X(i)*l.amount*.15,1);break;
    case 2:{const reps=.25+l.size/50;for(let i=0;i<n;i++)out[i]=col((X(i)*dx+Y(i)*dy)/W*65536*reps+T*8000,1);break}
    case 3:{const k=.0005+(100-l.size)*.00003;for(let i=0;i<n;i++){const x=X(i),y=Y(i),v=Math.sin(x*k+T*2)+Math.sin(y*k*2.2-T*1.6)+Math.sin((x+y)*k*.7+T*1.2);
      out[i]=col(v*9000+T*3000,1-l.amount/100*(.5-v/6))}break}
    case 4:{const k=.0004+(100-l.size)*.00002,gap=l.amount/200;for(let i=0;i<n;i++){const x=X(i)*k,y=Y(i)*k,v=Math.sin(x*1.3+T*.7+Math.sin(y*3+T*.4))+Math.sin(y*2.6-T*.5+Math.sin(x*.8));
      out[i]=col(v*12000+T*1500,(.5+v/4-gap)/(1-gap))}break}
    case 5:{const P=600+l.size*30;for(let i=0;i<n;i++){const at=msp/P+hsh(i,1)/255,e=Math.floor(at);if(hsh(i*3+e,2)>=2+l.amount*1.3)continue;
      const f=at-e;out[i]=col(hsh(i*5+e,3)*256,f<.15?f/.15:(1-(f-.15)/.85)**2)}break}
    case 6:{const m=1+Math.floor(l.amount/15),tr=300+l.size*15,sa=W*Math.abs(dx)+H*Math.abs(dy)+2*tr+400,sx=H*Math.abs(dx)+W*Math.abs(dy);
      for(let k=0;k<m;k++){const at=(msp+k*3000/m+hsh(k,9)*13)/3000,e=Math.floor(at),f=at-e,lane=(hsh(k*7+e,1)/255-.5)*sx,
        hx=W/2+dx*(f-.5)*sa-dy*lane,hy=H/2+dy*(f-.5)*sa+dx*lane,idx=hsh(k*7+e,2)*256;
        for(let i=0;i<n;i++){const px=X(i)-hx,py=Y(i)-hy,al=-(px*dx+py*dy),ac=Math.abs(px*dy-py*dx);if(ac>=150||al<=-150||al>=tr)continue;
          out[i]=add(out[i],col(idx+Math.max(al,0)*8,(al<0?1+al/150:(1-al/tr)**1.5)*(1-ac/150)))}}
      break}
    case 7:{const m=1+Math.floor(l.amount/25),w=120+l.size*4;for(let k=0;k<m;k++){const at=msp/2400+k/m,e=Math.floor(at),f=at-e,c=hsh(k*7+e,4)%n,idx=hsh(k*7+e,3)*256;
      for(let i=0;i<n;i++){const d=Math.abs(Math.hypot(X(i)-X(c),Y(i)-Y(c))-f*2600);if(d<w)out[i]=add(out[i],col(idx,(1-d/w)*(1-f)))}}break}
    case 8:{const m=1+Math.floor(l.amount/15),rx=(.15+l.size*.0075)*W/2,ry=rx*.27;for(let k=0;k<m;k++){const dir=k%2?-1:1,th=dir*((T*1.5*(1+(k%3)*.3))%TAU)+k*TAU/m;
      for(let j=0;j<4;j++){const t=th-dir*j*.15,bx=W/2+rx*Math.cos(t),by=H/2+ry*Math.sin(t);
        for(let i=0;i<n;i++){const d2=(X(i)-bx)**2+(Y(i)-by)**2;if(d2<67600)out[i]=max3(out[i],col(k*65536/m,(1-d2/67600)*(1-j*.25)))}}}break}
    case 9:{const len=1+Math.floor(l.size/25),cyc=10+len+(100-l.amount)/10;for(let i=0;i<n;i++){const k=PV.gx[i]>>1,at=ms/1000*(4+hsh(k,1)/64)*sp+hsh(k,3),e=Math.floor(at/cyc);
      if(hsh(k*3+e,4)>60+l.amount*2)continue;const d=at-e*cyc-1-PV.row[i];if(d<-.5||d>=len)continue;out[i]=col(hsh(k*5+e,2)*256,d<.5?1:(1-d/len)**2)}break}
    case 10:{const nb=1+Math.floor(l.amount/34),w=.03+l.size*.003,span=W*Math.abs(dx)+H*Math.abs(dy);for(let i=0;i<n;i++){const pr=((X(i)-W/2)*dx+(Y(i)-H/2)*dy)/span+.5;
      let best=0,bj=0;for(let j=0;j<nb;j++){const v=1-Math.abs(pr-tri(T*.25+j/nb))/w;if(v>best){best=v;bj=j}}if(best>0)out[i]=col(bj*16384+pr*20000,best)}break}
    case 11:{const s=(.5-.5*Math.cos(frac(T*.5)*TAU))**(1+l.size/20),lo=l.amount/100,c=col(T*2000,lo+(1-lo)*s);out.fill(c);break}
    case 12:{const arms=1+Math.floor(l.amount/25),k=.0008+l.size*.00003;for(let i=0;i<n;i++){const x=X(i)-W/2,y=(Y(i)-H/2)*2,r=Math.hypot(x,y),w=Math.atan2(y,x)*arms+r*k-(T*2)%TAU,
      arm=.5+.5*Math.sin(w);out[i]=col(w*65536/TAU/arms+r*3,arm*arm)}break}
    case 13:{const m=1+Math.floor(l.amount/15),r=180+l.size*4;for(let k=0;k<m;k++){const bx=tri(T*.11*(1+hsh(k,1)/255)+hsh(k,2)/255)*W,by=tri(T*.37*(1+hsh(k,3)/255)+hsh(k,4)/255)*H;
      for(let i=0;i<n;i++){const d2=(X(i)-bx)**2+(Y(i)-by)**2;if(d2<r*r)out[i]=max3(out[i],col(k*65536/m,1-d2/r/r))}}break}
  }
  return out;
}
function mixColors(m,ms){
  let fb=new Array(PV.n).fill(K);if(!m)return fb;
  for(const l of m.layers){
    if(!l.kind||l.off)continue;
    const s=layerColors(l,ms);
    fb=fb.map((c,i)=>{const x=s[i],top=Math.max(...x);
      return l.blend==1?c.map((v,k)=>Math.max(v,x[k])):l.blend==2?add(mul(c,1-top/255),x):l.blend==3?mul(c,top/255):add(c,x)});
  }
  return fb;
}
// a Mix as the clock keeps it: the name in 32 bytes, then 8 bytes a layer;
// a hidden layer has the top bit of its blend set (kLayerHidden)
const MIX_FIELDS=['kind','pal','bright','speed','size','amount','angle','blend'];
function fitBytes(n,max){n=n.replace(/[\x00-\x1f]/g,'');const e=new TextEncoder();while(e.encode(n).length>max)n=n.slice(0,-1);return n}
function mixHex(m){
  const b=new Uint8Array(32+8*3);b.set(new TextEncoder().encode(fitBytes(m.name||'',31)));
  m.layers.forEach((l,j)=>{MIX_FIELDS.forEach((f,k)=>b[32+j*8+k]=l[f]);if(l.off)b[32+j*8+7]|=128});
  return[...b].map(v=>v.toString(16).padStart(2,'0')).join('');
}
function mixFromHex(x){
  const b=new Uint8Array(x.match(/../g).map(v=>parseInt(v,16))),end=b.indexOf(0);
  return{name:new TextDecoder().decode(b.slice(0,end<0||end>31?31:end)),
    layers:[0,1,2].map(j=>{const l=Object.fromEntries(MIX_FIELDS.map((f,k)=>[f,b[32+j*8+k]]));l.off=l.blend>127;l.blend&=127;return l})};
}
// An own palette: the colours picked, spread round the 16 the clock uses;
// smooth ones wrap back to the first, so a moving pattern has no seam.
function palColours(u){
  const n=u.stops.length;
  return[...Array(16)].map((_,k)=>{if(u.stripes)return u.stops[Math.floor(k*n/16)].slice();
    const t=k*n/16,a=Math.floor(t);return mix(u.stops[a],u.stops[(a+1)%n],t-a).map(Math.round)});
}
// as the clock keeps it (UserPal): name 16, stops, stripes, 6 stops, 16 colours
function palHex(u){
  const b=new Uint8Array(84);b.set(new TextEncoder().encode(fitBytes(u.name||'',15)));
  b[16]=u.stops.length;b[17]=u.stripes?1:0;
  u.stops.forEach((c,k)=>b.set(c,18+k*3));palColours(u).forEach((c,k)=>b.set(c,36+k*3));
  return toHex(b);
}
function palFromHex(x){
  const b=fromHex(x),end=b.indexOf(0),n=Math.max(2,Math.min(PAL_STOPS,b[16]));
  return{name:new TextDecoder().decode(b.slice(0,end<0||end>15?15:end)),stripes:!!b[17],stops:[...Array(n)].map((_,k)=>[...b.slice(18+k*3,21+k*3)])};
}
// the previews draw own palettes from PV.pal like the built-in ones
function usePals(){if(PV.pal)UPALS.forEach((u,k)=>PV.pal[PAL_USER+k]=u?palColours(u):null)}
// The owner's painted animations: the clock's drawPaint (backgrounds.cpp).
// A painting: 16 colours (0 is dark) and up to 32 frames of a colour per ball.
const BACK_PAINT=110,PAINT_SLOTS=4,PAINT_FRAMES=32;  // settings.h: kBackPaint, kPaintSlots, kPaintFrames
const PAINTS=[null,null,null,null];
const isPaint=b=>b>=BACK_PAINT&&b<BACK_PAINT+PAINT_SLOTS;
const PAINT_COLOURS=['#000000','#ff2000','#ff7000','#ffc800','#30ff40','#00e0ff','#2050ff','#a020ff','#ff3090','#ffffff','#ffbe78','#701400','#005018','#001070','#505050','#804018'];
function paintColors(p,ms){
  const n=p.frames.length,f=Math.floor(ms/p.ms)%n,next=(f+1)%n,t=p.fade&&n>1?(ms%p.ms)/p.ms:0;
  return[...p.frames[f]].map((c,i)=>t?mix(p.colours[c],p.colours[p.frames[next][i]],t):p.colours[c]);
}
const toHex=b=>[...b].map(v=>v.toString(16).padStart(2,'0')).join(''),fromHex=x=>new Uint8Array(x.match(/../g).map(v=>parseInt(v,16)));
// as the clock keeps it: name 32, frames, fade, frame ms (2, little-endian), 16 colours, 32 frames of 64
function paintHex(p){
  const b=new Uint8Array(2132);b.set(new TextEncoder().encode(fitBytes(p.name||'',31)));
  b[32]=p.frames.length;b[33]=p.fade?1:0;b[34]=p.ms&255;b[35]=p.ms>>8;
  p.colours.forEach((c,k)=>b.set(k?c.map(v=>Math.round(v)):[0,0,0],36+k*3));
  p.frames.forEach((fr,f)=>fr.forEach((c,i)=>b[84+f*64+(i>>1)]|=c<<(i%2*4)));
  return toHex(b);
}
function paintFromHex(x){
  const b=fromHex(x),end=b.indexOf(0),n=Math.max(1,Math.min(PAINT_FRAMES,b[32]));
  return{name:new TextDecoder().decode(b.slice(0,end<0||end>31?31:end)),fade:!!b[33],ms:Math.max(40,b[34]|b[35]<<8),
    colours:[...Array(16)].map((_,k)=>[...b.slice(36+k*3,39+k*3)]),
    frames:[...Array(n)].map((_,f)=>Uint8Array.from({length:128},(_,i)=>b[84+f*64+(i>>1)]>>(i%2*4)&15))};
}
// the colour of every ball of look L at T ms
function lookColors(L,time,T){
  const hidden=L.style==5,cov=hidden?null:coverage(L.font,time),ink=[L.r,L.g,L.b],bb=L.backBright/255,out=[];
  const own=L.mix?mixColors(L.mix,T):L.paint?paintColors(L.paint,T):isMix(L.back)?mixColors(MIXES[L.back-BACK_MIX],T):isPaint(L.back)?(PAINTS[L.back-BACK_PAINT]?paintColors(PAINTS[L.back-BACK_PAINT],T):new Array(PV.n).fill(K)):null;
  for(let i=0;i<PV.n;i++){
    const bg=mul(own?own[i]:backAt(L,i,T),bb);
    if(hidden){out.push(bg);continue}
    const col=L.style==1?palAt(L.pal,PV.gx[i]*128*13+32768):L.style==2?hue(PV.gx[i]*128/20):ink;
    if(L.style==3){out.push(cov[i]?K:L.back==0?mul(ink,110/255):bg);continue}
    let halo=cov[i];for(const[dx,dy]of[[2,0],[1,-1],[-1,-1],[-2,0],[-1,1],[1,1]]){const j=PV.at[(PV.gx[i]+dx)+','+(PV.row[i]+dy)];if(j!==undefined)halo=Math.max(halo,cov[j])}
    const back=giveWay(bg,col,(st.contrast||0)*(128+halo*127)/255);
    out.push(L.style==4?mix(back,col,Math.max(cov[i],halo*50/255)):mix(back,col,cov[i]));
  }
  return out;
}
// A canvas showing a look; `look` is the look or a function giving it. The
// ones on screen move (tick below); the rest wait until they are scrolled to.
const LIVE=new Set();
function clockCanvas(look,big){
  const cv=h('canvas',{width:big?1024:512,height:big?318:159,'aria-hidden':'true'});
  cv.look=look;LIVE.add(cv);paintCanvas(cv,performance.now());
  return cv;
}
function paintCanvas(cv,T){
  const L=typeof cv.look=='function'?cv.look():cv.look;if(!L||!PV.n)return;
  const out=lookColors(L,st.time,T),g=cv.getContext('2d'),k=cv.width/5120,r=116*k;
  g.clearRect(0,0,cv.width,cv.height);
  // dim colours lifted as on the simulator's sheets, so a dark ball still reads
  const lift=v=>v<1?0:Math.round(30+v*225/255);
  for(let i=0;i<PV.n;i++){const c=out[i];
    g.fillStyle=c.some(v=>v>=1)?hex(...c.map(lift)):'#1d1b19';
    g.beginPath();g.arc((PV.gx[i]*128+128)*k,(PV.row[i]*222+128)*k,r,0,TAU);g.fill()}
}
let tickAt=0;
function tick(now){
  requestAnimationFrame(tick);
  if(document.hidden||now-tickAt<70||!st)return;
  tickAt=now;
  if(pt.play)drawEditor(now);
  const top=['studio','service','helpPage'].map($).find(e=>!e.hidden);
  for(const cv of LIVE){
    if(!cv.isConnected){LIVE.delete(cv);continue}
    if(top&&!top.contains(cv))continue;
    const r=cv.getBoundingClientRect();
    if(r.width&&r.bottom>0&&r.top<innerHeight)paintCanvas(cv,now);
  }
}
const lookOf=a=>Object.fromEntries(LOOK.map((k,j)=>[k,a[j]]));
const curLook=()=>lookOf(LOOK.map(k=>st[k]));
function renderHero(){
  if(!PV.n)return;
  $('hero').hidden=false;
  if(!$('heroClock').firstChild)$('heroClock').append(clockCanvas(curLook,true));
  $('heroScene').textContent=st.scene>=0?(st.scene+1)+' \u00B7 '+sceneName(st.scene):'Not saved as a scene';
  $('heroNote').textContent=st.style==5?'without the time':'about as the clock shows it';
}

// --- sections ----------------------------------------------------------------------------
const LOOK=['back','pal','backBright','speed','scale','angle','font','style','trans','r','g','b'];
function renderScenes(){
  const box=$('scenes');box.classList.toggle('editing',editing);
  box.replaceChildren(...st.looks.map((lk,i)=>{
    if(!lk)return h('button',{type:'button',class:'scene empty','aria-label':'Save the current look as scene '+(i+1),on:{click:()=>saveScene(i)}},'+');
    const name=sceneName(i),time=lk[7]!=5;
    return h('button',{type:'button',class:'scene'+(i==(editing?editSlot:st.scene)?' on':''),'aria-label':'Scene '+(i+1)+': '+name+(time?'':', without the time'),on:{click:()=>sceneTap(i)}},
      h('span',{class:'clockview'},clockCanvas(lookOf(lk))),
      h('span',{class:'cap'},h('small',{},String(i+1)),h('span',{},name),time?'':h('small',{},'no time')),h('span',{class:'x'},'Edit'));
  }));
  const saved=st.looks.filter(Boolean).length;
  $('sceneHint').textContent=editing?'Tap a scene to rename it, replace it with the current look or delete it. Tap + to add one.':
    !saved?'Set up a look below, then tap + to keep it. The button on the clock steps through saved scenes.':
    st.scene<0?'The current look is not saved. Tap + to keep it.':'Tap a scene to show it. The button on the clock steps through them.';
  if(!saved)editing=false;
  if(st.scene>=0)lastScene=st.scene;
  const ch=!editing&&st.scene<0&&lastScene>=0&&st.looks[lastScene];
  $('sceneSave').hidden=!ch;
  if(ch)$('sceneSave').replaceChildren(h('button',{type:'button',class:'small primary',on:{click:()=>saveScene(lastScene)}},'Save changes to scene '+(lastScene+1)));
  if(ch)$('sceneHint').textContent='You changed scene '+(lastScene+1)+'. Keep the changes, or tap + to save them as a new scene.';
  $('editScenes').hidden=!saved;$('editScenes').textContent=editing?'Done':'Edit';
  renderSceneEdit();
  const auto=st.playlist>0;
  const timed=st.looks.filter(l=>l&&l[7]!=5).length;  // the looks without the time are left out
  $('autoScene').checked=auto;$('autoScene').disabled=timed<2&&!auto;
  $('autoHint').textContent=timed<2?'needs two saved scenes with the time':'goes through the saved scenes with the time in turn';
  $('playlistBox').hidden=!auto;
  const preset=PLAYLIST.some(([v])=>v==st.playlist),custom=auto&&(customOpen||!preset);
  if(auto&&document.activeElement!==$('playlist'))$('playlist').value=custom?'custom':String(st.playlist);
  $('customBox').hidden=!custom;
  if(custom)for(const[id,v]of[['plH',Math.floor(st.playlist/60)],['plM',st.playlist%60]])if(document.activeElement!==$(id))$(id).value=v;
}
const PLAYLIST=[[1,'every minute'],[5,'every 5 min'],[10,'every 10 min'],[15,'every 15 min'],[30,'every 30 min'],[60,'every hour'],[120,'every 2 hours'],[1440,'once a day']];
let customOpen=false;
let editSlot=-1,naming=-1,editBuilt='';
function saveScene(i){
  const fresh=!st.looks[i];
  send('/api/scene',{op:'save',slot:i});st.looks[i]=LOOK.map(k=>st[k]);st.scene=i;
  if(fresh){(st.names=st.names||[])[i]='';naming=i}  // a new scene: offer to name it
  render();toast('Saved as scene '+(i+1));
}
function nameScene(i,name){
  name=fitSceneName(name);
  if(name==((st.names||[])[i]||''))return;
  (st.names=st.names||[])[i]=name;send('/api/scene',{op:'name',slot:i,name});render();
}
function sceneTap(i){
  naming=-1;
  if(!editing){send('/api/scene',{op:'load',slot:i});st.scene=i;LOOK.forEach((k,j)=>st[k]=st.looks[i][j]);render();return}
  editSlot=i;render();
}
// under the tiles: the name of a scene just saved, or all that can be done to
// the one tapped while editing
function renderSceneEdit(){
  const box=$('sceneEdit'),i=editing?editSlot:naming;
  box.hidden=i<0||!st.looks[i];
  if(box.hidden){editBuilt='';return}
  const key=i+(editing?'e':'n');
  if(key==editBuilt)return;
  editBuilt=key;
  const input=h('input',{type:'text',maxlength:'23',autocomplete:'off','aria-label':'Name of scene '+(i+1),placeholder:backName(st.looks[i][0]),
    on:{change:e=>nameScene(i,e.target.value),keydown:e=>{if(e.key=='Enter'){e.target.blur();if(!editing){naming=-1;render()}}}}});
  input.value=(st.names||[])[i]||'';
  const row=h('div',{class:'row'},h('label',{},'Name'),input);
  if(!editing){
    box.replaceChildren(h('p',{class:'hint',style:'margin:0 0 .4rem'},'Saved as scene '+(i+1)+'. A name of its own, if you like; without one it is called after what it shows.'),row,
      h('div',{class:'actions'},h('button',{type:'button',class:'small primary',on:{click:()=>{nameScene(i,input.value);naming=-1;render()}}},'Done')));
    return;
  }
  box.replaceChildren(h('b',{},'Scene '+(i+1)),row,h('div',{class:'actions'},
    h('button',{type:'button',class:'small',on:{click:()=>{editSlot=-1;saveScene(i)}}},'Replace with the current look'),
    h('button',{type:'button',class:'small danger',on:{click:()=>{send('/api/scene',{op:'clear',slot:i});st.looks[i]=null;(st.names||[])[i]='';editSlot=-1;render();toast('Scene '+(i+1)+' deleted')}}},'Delete')));
}
// --- palettes: own ones first, then the built-in; the chosen own one opens its editor
let palsBuilt='',palEdFor=-1;
function renderPals(){
  const key=UPALS.map(u=>u?palHex(u):'').join('|');
  if(key!=palsBuilt){
    palsBuilt=key;
    const tile=(i,n)=>h('button',{type:'button',class:'pal','data-p':i,'aria-label':n,on:{click:()=>set({pal:i})}},h('span',{style:'background:'+palCss(i)}),h('small',{},n));
    const own=UPALS.map((u,k)=>u&&tile(PAL_USER+k,palName(PAL_USER+k))).filter(Boolean);
    if(UPALS.some(u=>!u))own.push(h('button',{type:'button',class:'pal new',on:{click:newPal}},h('span',{},'+'),h('small',{},'Your own colours')));
    $('pals').replaceChildren(...own,...PALS.map((n,i)=>tile(i,n)));
  }
  for(const b of $('pals').children){const on=b.dataset.p!==undefined&&+b.dataset.p==st.pal;b.classList.toggle('on',on);b.setAttribute('aria-pressed',on)}
  const k=st.pal-PAL_USER,show=k>=0&&k<USER_PALS&&!!UPALS[k];
  $('palEd').hidden=!show;
  if(!show){palEdFor=-1;return}
  if(palEdFor!=k)buildPalEd(k);
}
const savePal=k=>{usePals();sendOwn(PAL_OWN,k,{op:'',data:palHex(UPALS[k])})};
// a new one starts from three colours of the palette on screen
function newPal(){
  const k=UPALS.findIndex(u=>!u);if(k<0)return toast('All four places are taken: delete one first');
  const from=st.pal;
  UPALS[k]={name:'My colours '+(k+1),stripes:false,stops:[0,21845,43690].map(t=>palAt(from,t).map(Math.round))};
  savePal(k);palsBuilt='';palEdFor=-1;set({pal:PAL_USER+k});
}
function deletePal(k){
  if(!confirm('Delete the colours "'+palName(PAL_USER+k)+'"? Whatever uses them takes the first palette.'))return;
  sendOwn(PAL_OWN,k,{op:'clear',data:''});UPALS[k]=null;usePals();palsBuilt='';
  const pal=PAL_USER+k;  // as handlePal does on the clock
  if(st.pal==pal)st.pal=0;
  st.looks.forEach(lk=>{if(lk&&lk[1]==pal)lk[1]=0});
  MIXES.forEach(m=>m&&m.layers.forEach(l=>{if(l.pal==pal)l.pal=0}));
  render();toast('Deleted');
}
function buildPalEd(k){
  palEdFor=k;
  const u=UPALS[k],box=$('palEd'),changed=()=>{savePal(k);for(const t of document.querySelectorAll('.pal[data-p="'+(PAL_USER+k)+'"] span'))t.style.background=palCss(PAL_USER+k);strip.style.background=palCss(PAL_USER+k)},again=()=>buildPalEd(k);
  const strip=h('div',{class:'palstrip'});strip.style.background=palCss(PAL_USER+k);
  const name=h('input',{type:'text',maxlength:'15',autocomplete:'off','aria-label':'Name of these colours',on:{change:e=>{u.name=fitBytes(e.target.value.trim()||'My colours',15);e.target.value=u.name;changed();palsBuilt='';render()}}});
  name.value=u.name;
  const stops=u.stops.map((c,j)=>h('span',{class:'stop'},
    h('input',{type:'color','aria-label':'Colour '+(j+1),value:hex(...c),on:{input:e=>{u.stops[j]=rgb(e.target.value);changed()}}}),
    u.stops.length>2?h('button',{type:'button',class:'small','aria-label':'Remove colour '+(j+1),on:{click:()=>{u.stops.splice(j,1);changed();again()}}},'\u00D7'):''));
  if(u.stops.length<PAL_STOPS)stops.push(h('button',{type:'button',class:'small',on:{click:()=>{u.stops.push(u.stops[u.stops.length-1].slice());changed();again()}}},'+ Colour'));
  const seg=h('div',{class:'seg'},...['Smooth','Stripes'].map((n,i)=>h('button',{type:'button',class:(i?u.stripes:!u.stripes)?'on':'',on:{click:()=>{u.stripes=!!i;changed();again()}}},n)));
  box.replaceChildren(h('div',{class:'row'},name,h('button',{type:'button',class:'small danger',on:{click:()=>deletePal(k)}},'Delete')),
    strip,h('p',{class:'hint'},'Up to six colours of your own. Smooth runs from one to the next and back to the first; Stripes gives each a band.'),
    h('div',{class:'stops'},...stops),seg);
}

// --- the look: one gallery of every background and animation, with or without the time
function lookTile(b){
  return h('button',{type:'button',class:'gtile','data-b':b,'aria-pressed':'false','aria-label':backName(b),on:{click:()=>pick(b)}},
    clockCanvas(()=>({...curLook(),back:b,pal:b==st.back?st.pal:BEST[b]??st.pal})),h('small',{},backName(b)));
}
function pick(b){
  if(b==st.back)return;
  const p={back:b,pal:BEST[b]??st.pal};
  if(BACKS[b]&&BACKS[b][2]=='weather'&&!st.weatherOn&&!st.weatherNeedsWifi){p.weatherOn=1;toast('Weather forecast turned on')}
  set(p);
}
// the time off keeps the digits' style on this phone, so it comes back as it was
function showTime(on){
  if(on==(st.style!=5))return;
  if(!on){try{localStorage.setItem('digitStyle',st.style)}catch(e){}set({style:5});return}
  let was=0;try{was=+localStorage.getItem('digitStyle')||0}catch(e){}
  set({style:was>=0&&was<5?was:0});
}
let lookShown=false;
function renderLook(){
  const time=st.style!=5,own=!!ownOf(st.back),b=BACKS[st.back]||BACKS[0],uses=own?'b':b[1];
  $('showTime').checked=time;
  $('timeHint').textContent=time?'the digits over the look below':'the look alone'+(st.nightSrc?'; at night the time comes back':'');
  $('secDigits').hidden=!time;
  for(const t of $('secLook').querySelectorAll('.gtile[data-b]')){const on=+t.dataset.b==st.back;t.classList.toggle('on',on);t.setAttribute('aria-pressed',on)}
  if(!lookShown){
    // the chosen tile in sight in its row
    lookShown=true;
    const t=$('secLook').querySelector('.gtile.on'),row=t&&t.parentElement;
    if(row&&row.scrollWidth>row.clientWidth)row.scrollLeft=t.offsetLeft-row.offsetLeft-8;
  }
  $('effTitle').textContent=backName(st.back);
  let hint=own?'Your own animation: Edit above opens it in the studio.':st.back?BACK_HINT[st.back]||'':
    time?'No background: only the digits light up.':'Nothing lights up: the clock looks switched off'+(st.nightSrc?', and at night it shows the time.':'.');
  if(b[2]=='place')hint+=' Place: '+placeText()+'.';
  if(b[2]=='weather'&&st.weatherOn)hint+=' Place: '+placeText()+'.';
  $('backHint').textContent=hint;$('backHint').hidden=!hint;
  const needWeather=!own&&b[2]=='weather'&&(!st.weatherOn||st.weatherNeedsWifi);
  let n=$('needWeather');
  if(n&&n.dataset.wifi!=String(!!st.weatherNeedsWifi)){n.remove();n=null}
  if(needWeather&&!n){$('backHint').after(h('p',{class:'note',id:'needWeather','data-wifi':String(!!st.weatherNeedsWifi)},
    ...(st.weatherNeedsWifi?['This one needs the weather, and the weather needs Wi-Fi.']:['This one needs the weather. ',h('button',{type:'button',class:'small',on:{click:()=>set({weatherOn:1})}},'Turn on weather')])))}
  if(!needWeather&&n)n.remove();
  $('palBox').hidden=own||!(uses.includes('p')||(time&&st.style==1));
  renderPals();
  for(const[input,,key]of sliders){
    const want={backBright:'b',speed:'s',scale:'z',angle:'a'}[key];
    if(want)input.parentElement.hidden=!st.back||!uses.includes(want);
  }
  $('s_backBright').parentElement.querySelector('label').textContent=time?'Background level':'Brightness';
  const solid=st.back==29;$('solidBox').hidden=!solid;
  $('s_scale').parentElement.querySelector('label').textContent=solid?'Saturation':'Size';
  $('s_angle').parentElement.querySelector('label').textContent=solid?'Colour':'Direction';
  $('levelHint').hidden=!time;
}
// --- own animations: the gallery's "Your own" row and the studio -------------------
// Both kinds go the same way: kept in MIXES and PAINTS as the page edits them,
// sent to the clock as hex, one request per slot in the queue. The studio is a
// screen of its own over the settings, at #new (pick a start) and #edit.
const OWN=[
  {key:'mix',url:'/api/mix',list:MIXES,base:BACK_MIX,hex:m=>mixHex(m),from:x=>mixFromHex(x)},
  {key:'paint',url:'/api/paint',list:PAINTS,base:BACK_PAINT,hex:p=>paintHex(p),from:x=>paintFromHex(x)},
];
const ownOf=b=>OWN.find(o=>b>=o.base&&b<o.base+o.list.length);
let animRevKnown=0,animFetching=false,ownBuilt='',builtFor='';
function sendOwn(o,k,params){
  const last=queue[queue.length-1];
  if(last&&last.url==o.url&&!last.sent&&last.params.slot==k)Object.assign(last.params,params);
  else queue.push({url:o.url,params:{slot:k,...params}});
  pump();
}
const saveOwn=(o,k)=>sendOwn(o,k,{op:'',data:o.hex(o.list[k])});
// another phone or computer changed them: fetch them again, keeping what is
// edited here if it is the same
const PAL_OWN={key:'pal',url:'/api/pal',list:UPALS,hex:palHex,from:palFromHex};
function takeAnims(a){
  animRevKnown=a.rev;
  (a.pal||[]).forEach((x,k)=>{if(x!==(UPALS[k]?palHex(UPALS[k]):null)){UPALS[k]=x?palFromHex(x):null;palsBuilt=''}});
  usePals();
  for(const o of OWN)(a[o.key]||[]).forEach((x,k)=>{if(x!==(o.list[k]?o.hex(o.list[k]):null)){o.list[k]=x?o.from(x):null;builtFor=''}});
}
async function syncAnims(){
  if(animFetching||busy||queue.length)return;
  animFetching=true;
  try{takeAnims(await req('/api/anims'));render()}catch(e){}finally{animFetching=false}
}
// ready-made starts: kind, colours, brightness, speed, size, amount, direction, blend
const LAYER0=[0,0,255,50,50,50,0,0];
const mixOf=(name,ls)=>({name,layers:[0,1,2].map(j=>({...Object.fromEntries(MIX_FIELDS.map((f,q)=>[f,(ls[j]||LAYER0)[q]])),off:false}))});
const TEMPLATES=[
  ['Sea',[[3,13,200,40,60,60,0,0],[5,19,255,50,40,40,0,1]]],
  ['Storm',[[1,27,90,30,0,40,0,0],[9,19,255,50,50,60,0,2]]],
  ['Fireplace',[[4,1,255,40,40,20,0,0],[5,0,255,60,30,50,0,1]]],
  ['Starry night',[[1,13,70,20,0,50,0,0],[5,19,255,30,30,30,0,1],[6,19,200,30,60,10,32,0]]],
  ['Night drive',[[4,23,120,30,50,30,0,0],[6,9,255,60,40,45,0,0],[7,10,200,50,50,30,0,0]]],
  ['Disco',[[12,9,200,50,40,50,0,0],[8,11,255,50,50,60,0,1],[11,19,255,40,30,30,0,3]]],
  ['Scanner',[[2,10,255,40,30,0,0,0],[10,0,255,50,60,50,0,3]]],
  ['Play',[[13,10,255,50,40,60,0,0],[6,25,200,40,60,20,64,1]]],
  ['Simple',[[1,10,200,40,50,50,0,0]]],
];
function paintStart(heart){
  const blank=new Uint8Array(PV.n),fr=heart?Uint8Array.from({length:PV.n},(_,i)=>{const g=PV.gx[i]-19,r=PV.row[i];return Math.abs(g)<=HEART[r]&&!(r==0&&g==0)?1:0}):blank;
  return{name:heart?'Blinking heart':'My painting',fade:heart,ms:500,colours:PAINT_COLOURS.map(rgb),frames:heart?[fr,blank.slice()]:[blank]};
}
// --- getting to the studio and back
let studioFrom=false;
function studioGo(where,replace){
  if(replace){history.replaceState(null,'','#'+where);helpRoute()}
  else{studioFrom=true;location.hash=where}
}
function studioClose(){
  if(studioFrom){studioFrom=false;history.back()}
  else{history.replaceState(null,'',location.pathname);helpRoute()}
}
function newOwn(o,m){
  const k=o.list.findIndex(x=>!x);
  if(k<0)return toast('All four places are taken: delete one first');
  m.name=fitBytes(m.name,31);o.list[k]=m;builtFor='';openLayer=0;
  saveOwn(o,k);set({back:o.base+k});studioGo('edit',true);
  $('studio').scrollTop=0;
}
function deleteOwn(o,k){
  if(!confirm('Delete "'+o.list[k].name+'"? Scenes with it show the plain time instead.'))return;
  sendOwn(o,k,{op:'clear',data:''});o.list[k]=null;builtFor='';
  // the clock turns looks with it into the plain time (forgetBack in main.cpp)
  const b=o.base+k;
  st.looks.forEach(lk=>{if(lk&&lk[0]==b){lk[0]=0;if(lk[7]==5)lk[7]=0}});
  if(st.back==b){st.back=0;if(st.style==5)st.style=0}
  if(!$('studio').hidden)studioClose();
  render();toast('Deleted');
}
// --- the "Your own" row in the gallery
function renderOwn(){
  const key=OWN.map(o=>o.list.map(m=>m?m.name:'').join('|')).join('/');
  if(key!=ownBuilt){
    ownBuilt=key;
    const tiles=OWN.flatMap(o=>o.list.map((m,k)=>m&&h('button',{type:'button',class:'gtile','data-b':o.base+k,'aria-pressed':'false','aria-label':m.name,
      on:{click:()=>st.back==o.base+k?studioGo('edit'):pick(o.base+k)}},
      clockCanvas(()=>({...curLook(),back:o.base+k})),h('small',{},m.name||'Untitled'))).filter(Boolean));
    tiles.push(h('button',{type:'button',class:'gtile new',on:{click:()=>studioGo('new')}},h('b',{},'+'),h('small',{},'Make your own')));
    $('ownList').replaceChildren(...tiles);
  }
  const o=ownOf(st.back),m=o&&o.list[st.back-o.base];
  $('ownEdit').hidden=!m;
  if(m)$('ownEdit').textContent='✎ Edit “'+(m.name||'Untitled')+'”';
}
// --- the studio
function renderStudio(){
  if($('studio').hidden||!st){builtFor='';pt.play=false;return}
  const o=ownOf(st.back),k=o?st.back-o.base:-1,edit=location.hash=='#edit'&&o&&!!o.list[k];
  $('studioNew').hidden=edit;$('studioEdit').hidden=!edit;
  if(!edit){
    $('studioTitle').textContent='Make your own';
    if(builtFor!='new'){builtFor='new';pt.play=false;buildStart()}
    return;
  }
  $('studioTitle').textContent=o.key=='mix'?'Layered animation':'Painted animation';
  const id=o.key+k;
  if(builtFor==id)return;
  if(!builtFor.startsWith(o.key))openLayer=0;
  builtFor=id;
  $('ownName').value=o.list[k].name;
  for(const[el,on]of[['mixEd',o.key=='mix'],['mixView',o.key=='mix'],['painter',o.key=='paint'],['pCanvasBox',o.key=='paint']])$(el).hidden=!on;
  if(!$('mixView').firstChild)$('mixView').append(clockCanvas(()=>({...curLook(),backBright:255}),true));
  if(o.key=='mix')buildMix(k);else buildPainter(k);
}
function buildStart(){
  const L={...curLook(),style:5,backBright:255},full=o=>o.list.every(Boolean);
  const tile=(name,look,go,off)=>h('button',{type:'button',class:'gtile',disabled:off,'aria-label':name,on:{click:go}},clockCanvas(look),h('small',{},name));
  $('tplList').replaceChildren(...TEMPLATES.map(([name,ls])=>tile(name,{...L,back:BACK_MIX,mix:mixOf(name,ls)},()=>newOwn(OWN[0],mixOf(name,ls)),full(OWN[0]))));
  $('paintStart').replaceChildren(...[false,true].map(heart=>tile(heart?'Blinking heart':'Empty',{...L,back:BACK_PAINT,paint:paintStart(heart)},()=>newOwn(OWN[1],paintStart(heart)),full(OWN[1]))));
  $('tplFull').hidden=!full(OWN[0]);$('paintFull').hidden=!full(OWN[1]);
}
// what each layer kind uses: z size, n amount, a direction, with their names
const MIX_SLIDERS=[null,{n:'Spread'},{z:'Repeats',a:1},{z:'Wave length',n:'Contrast'},{z:'Cloud size',n:'Gaps'},{z:'Fade',n:'How many'},
{z:'Trail',n:'How many',a:1},{z:'Width',n:'How often'},{z:'Orbit',n:'How many'},{z:'Drop length',n:'How many'},{z:'Width',n:'Bars',a:1},
{z:'Sharpness',n:'Lowest'},{z:'Twist',n:'Arms'},{z:'Dot size',n:'How many'}];
const LAYER_ROLE=['Background','Over layer 1','Over layers 1 and 2'];
function mslider(box,label,val,min,max,fmt,on){
  const out=h('output',{},fmt(val));
  const input=h('input',{type:'range','aria-label':label,on:{input:e=>{out.textContent=fmt(+e.target.value);on(+e.target.value)}}});
  input.min=min;input.max=max;input.value=val;
  box.append(h('div',{class:'slider'},h('label',{},label),out,input));
  return input;
}
let openLayer=0;
function buildMix(k){
  const o=OWN[0],m=MIXES[k],changed=()=>saveOwn(o,k),again=()=>buildMix(k);
  // no gaps: the layers in use first, in their order
  const before=mixHex(m);m.layers=[...m.layers.filter(l=>l.kind),...m.layers.filter(l=>!l.kind)];
  if(mixHex(m)!=before)changed();
  const used=m.layers.filter(l=>l.kind).length;
  const cards=m.layers.slice(0,used).map((l,j)=>{
    const open=j==openLayer,card=h('div',{class:'layer'+(open?' open':'')+(l.off?' off':'')});
    const eye=h('button',{type:'button',class:'small eye','aria-pressed':String(!l.off),title:l.off?'Show this layer again':'Hide this layer for now',
      on:{click:e=>{e.stopPropagation();l.off=!l.off;changed();again()}}},l.off?'Show':'Hide');
    const view=clockCanvas(()=>({...curLook(),back:BACK_MIX,style:5,backBright:255,mix:{layers:[{...l,blend:0,off:false}]}}));
    card.append(h('div',{class:'lhead',role:'button',tabindex:'0','aria-expanded':String(open),on:{click:()=>{openLayer=open?-1:j;again()}}},
      h('span',{class:'lview'},view),
      h('span',{class:'ltext'},h('b',{},(j+1)+' · '+MIX_KINDS[l.kind]),h('small',{},LAYER_ROLE[j]+(j?', '+BLENDS[l.blend].toLowerCase():'')+(l.off?' · hidden':''))),
      eye,h('span',{class:'chev'},open?'▴':'▾')));
    if(!open)return card;
    const body=h('div',{class:'lbody'});
    const kind=h('select',{'aria-label':'What layer '+(j+1)+' shows',on:{change:e=>{l.kind=+e.target.value;changed();again()}}});
    options(kind,MIX_KINDS.map((n,i)=>[i,n]).slice(1));kind.value=String(l.kind);
    body.append(h('div',{class:'row'},h('label',{},'What it shows'),kind));
    if(j){
      const seg=h('div',{class:'seg'},...BLENDS.map((n,i)=>h('button',{type:'button',class:i==l.blend?'on':'',on:{click:()=>{l.blend=i;changed();again()}}},n)));
      body.append(h('div',{class:'blend'},h('label',{},'How it goes over the layers behind'),seg,h('p',{class:'hint'},BLEND_HINT[l.blend])));
    }else body.append(h('p',{class:'hint'},'The first layer is the background: the others are drawn over it.'));
    const sw=h('span',{class:'sw'}),pal=h('select',{'aria-label':'Colours',on:{change:e=>{l.pal=+e.target.value;sw.style.background=palCss(l.pal);changed()}}});
    options(pal,allPals());pal.value=String(l.pal);sw.style.background=palCss(l.pal);
    body.append(h('div',{class:'row'},h('label',{},'Colours'),sw,pal));
    const u=MIX_SLIDERS[l.kind]||{};
    mslider(body,'Brightness',l.bright,0,255,pct,v=>{l.bright=v;changed()});
    mslider(body,'Speed',l.speed,0,100,v=>v+'%',v=>{l.speed=v;changed()});
    if(u.z)mslider(body,u.z,l.size,0,100,v=>v+'%',v=>{l.size=v;changed()});
    if(u.n)mslider(body,u.n,l.amount,0,100,v=>v+'%',v=>{l.amount=v;changed()});
    if(u.a)mslider(body,'Direction',l.angle,0,255,v=>Math.round(v*360/256)+'°',v=>{l.angle=v;changed()});
    body.append(h('div',{class:'actions'},h('button',{type:'button',class:'small danger',on:{click:()=>{l.kind=0;l.off=false;openLayer=Math.max(0,j-1);changed();again()}}},'Remove this layer')));
    card.append(body);
    return card;
  });
  if(used<3)cards.push(h('button',{type:'button',class:'addlayer',on:{click:()=>{
    Object.assign(m.layers[used],{kind:used?5:1,pal:used?19:13,bright:255,speed:50,size:50,amount:50,angle:0,blend:used?1:0,off:false});
    openLayer=used;changed();again()}}},used?'+ Add a layer over them':'+ Add a layer'));
  $('layers').replaceChildren(...cards);
}
// --- the painter: the clock drawn big, ball by ball ----------------------------------
const pt={k:-1,frame:0,colour:1,onion:true,play:false,undo:[],zig:0};
const curPaint=()=>PAINTS[pt.k];
function drawBalls(cv,cols,dim){
  const g=cv.getContext('2d'),k=cv.width/5120,r=116*k,lift=v=>v<1?0:Math.round(30+v*225/255);
  g.clearRect(0,0,cv.width,cv.height);
  for(let i=0;i<PV.n;i++){const c=cols[i];
    g.fillStyle=c.some(v=>v>=1)?hex(...c.map(lift)):dim&&dim[i]?dim[i]:'#1d1b19';
    g.beginPath();g.arc((PV.gx[i]*128+128)*k,(PV.row[i]*222+128)*k,r,0,TAU);g.fill()}
}
function drawEditor(T){
  const p=curPaint();if(!p||!pt.cv)return;
  if(pt.play)return drawBalls(pt.cv,paintColors(p,T||performance.now()));
  const fr=p.frames[pt.frame],prev=pt.onion&&p.frames.length>1?p.frames[(pt.frame+p.frames.length-1)%p.frames.length]:null;
  // the frame before, faint, where this one is dark
  const dim=prev&&[...prev].map(c=>c?hex(...mix([29,27,25],p.colours[c],.28).map(Math.round)):null);
  drawBalls(pt.cv,[...fr].map(c=>p.colours[c]),dim);
}
function drawThumbs(){
  const p=curPaint();if(!p)return;
  const box=$('pFrames');
  box.replaceChildren(...p.frames.map((fr,f)=>{const cv=h('canvas',{width:256,height:80});drawBalls(cv,[...fr].map(c=>p.colours[c]));
    return h('button',{type:'button',class:'frame'+(f==pt.frame?' on':''),'aria-label':'Frame '+(f+1),on:{click:()=>{pt.frame=f;pt.play=false;drawEditor();drawThumbs();markPlay()}}},cv,h('small',{},String(f+1)))}),
    p.frames.length<PAINT_FRAMES?h('button',{type:'button',class:'frame add','aria-label':'Add a frame',on:{click:()=>frameOp('add')}},'+'):'');
  $('pCount').textContent=p.frames.length+(p.frames.length==1?' frame':' frames')+' of '+PAINT_FRAMES;
}
function markPlay(){$('pPlay').textContent=pt.play?'■ Stop':'▶ Play'}
const savePaint=()=>saveOwn(OWN[1],pt.k);
function remember(){const p=curPaint();pt.undo.push([pt.frame,p.frames[pt.frame].slice()]);if(pt.undo.length>40)pt.undo.shift()}
// moves the frame's balls: dx, dy in balls; -1 flips it left to right
function shifted(fr,dx,dy,flip){
  const out=new Uint8Array(PV.n);pt.zig^=1;
  for(let i=0;i<PV.n;i++){
    const g=PV.gx[i],r=PV.row[i];let j;
    if(flip)j=PV.at[(38-g)+','+r];
    else if(dy){const z=pt.zig?1:-1;j=PV.at[(g+z)+','+(r+dy)];if(j===undefined)j=PV.at[(g-z)+','+(r+dy)]}
    else j=PV.at[(g+2*dx)+','+r];
    out[i]=j===undefined?0:fr[j];
  }
  return out;
}
function tool(op){
  const p=curPaint(),f=pt.frame;remember();
  const fr=p.frames[f];
  if(op=='fill')fr.fill(pt.colour);
  else if(op=='clear')fr.fill(0);
  else p.frames[f]={left:()=>shifted(fr,1,0),right:()=>shifted(fr,-1,0),up:()=>shifted(fr,0,1),down:()=>shifted(fr,0,-1),flip:()=>shifted(fr,0,0,true)}[op]();
  drawEditor();drawThumbs();savePaint();
}
function frameOp(op){
  const p=curPaint(),f=pt.frame,n=p.frames.length;
  if(op=='add'&&n<PAINT_FRAMES){p.frames.splice(f+1,0,p.frames[f].slice());pt.frame=f+1}
  else if(op=='blank'&&n<PAINT_FRAMES){p.frames.splice(f+1,0,new Uint8Array(PV.n));pt.frame=f+1}
  else if(op=='del'&&n>1){p.frames.splice(f,1);pt.frame=Math.min(f,n-2);pt.undo=[]}
  else if(op=='back'&&f>0){[p.frames[f-1],p.frames[f]]=[p.frames[f],p.frames[f-1]];pt.frame=f-1}
  else if(op=='fwd'&&f<n-1){[p.frames[f+1],p.frames[f]]=[p.frames[f],p.frames[f+1]];pt.frame=f+1}
  else return;
  pt.play=false;markPlay();drawEditor();drawThumbs();savePaint();
}
function pickColour(c){
  pt.colour=c;const p=curPaint();
  [...$('pColors').children].forEach((b,j)=>{b.classList.toggle('on',j==c);if(j)b.style.background=hex(...p.colours[j])});
  $('pColor').disabled=!c;if(c)$('pColor').value=hex(...p.colours[c]);
}
function buildPainter(k){
  if(pt.k!=k){pt.k=k;pt.frame=0;pt.undo=[];pt.play=false}
  const p=curPaint();pt.frame=Math.min(pt.frame,p.frames.length-1);
  if(!pt.cv){
    const cv=pt.cv=h('canvas',{width:1024,height:318,class:'pcanvas','aria-label':'The clock: paint the balls'});
    let stroke=-1;
    const at=e=>{const r=cv.getBoundingClientRect(),x=(e.clientX-r.left)/r.width*5120,y=(e.clientY-r.top)/r.height*1588;
      let best=-1,bd=180*180;for(let i=0;i<PV.n;i++){const d=(PV.gx[i]*128+128-x)**2+(PV.row[i]*222+128-y)**2;if(d<bd){bd=d;best=i}}return best};
    cv.onpointerdown=e=>{const i=at(e),fr=curPaint().frames[pt.frame];if(i<0)return;e.preventDefault();cv.setPointerCapture(e.pointerId);
      pt.play=false;markPlay();remember();stroke=fr[i]==pt.colour?0:pt.colour;fr[i]=stroke;drawEditor()};
    cv.onpointermove=e=>{if(stroke<0)return;const i=at(e),fr=curPaint().frames[pt.frame];if(i>=0&&fr[i]!=stroke){fr[i]=stroke;drawEditor()}};
    cv.onpointerup=cv.onpointercancel=()=>{if(stroke<0)return;stroke=-1;drawThumbs();savePaint()};
    $('pCanvasBox').append(cv);
    $('pColor').oninput=e=>{if(!pt.colour)return;curPaint().colours[pt.colour]=rgb(e.target.value);pickColour(pt.colour);drawEditor();drawThumbs();savePaint()};
    const tb=(label,title,f)=>h('button',{type:'button',class:'small',title,'aria-label':title,on:{click:f}},label);
    $('pTools').replaceChildren(
      tb('Undo','Undo',()=>{const u=pt.undo.pop(),p=curPaint();if(!u)return toast('Nothing to undo');if(u[0]<p.frames.length){p.frames[u[0]]=u[1];pt.frame=u[0]}drawEditor();drawThumbs();savePaint()}),
      tb('Fill','Fill the frame with the colour',()=>tool('fill')),tb('Clear','Clear the frame',()=>tool('clear')),
      tb('←','Move left',()=>tool('left')),tb('→','Move right',()=>tool('right')),tb('↑','Move up',()=>tool('up')),tb('↓','Move down',()=>tool('down')),
      tb('⇄','Mirror',()=>tool('flip')));
    $('pFrameTools').replaceChildren(tb('+ Copy','Add a copy of this frame after it',()=>frameOp('add')),tb('+ Empty','Add an empty frame after it',()=>frameOp('blank')),
      tb('◀','Move the frame earlier',()=>frameOp('back')),tb('▶','Move the frame later',()=>frameOp('fwd')),
      h('button',{type:'button',class:'small danger',on:{click:()=>frameOp('del')}},'Delete frame'));
    $('pPlay').onclick=()=>{pt.play=!pt.play;markPlay();drawEditor()};
    $('pOnion').onchange=e=>{pt.onion=e.target.checked;drawEditor()};
    $('pFade').onchange=e=>{curPaint().fade=e.target.checked;savePaint()};
  }
  $('pColors').replaceChildren(...p.colours.map((c,j)=>h('button',{type:'button','aria-label':j?'Colour '+j:'Rub out',class:j?'':'erase',on:{click:()=>pickColour(j)}})));
  pickColour(Math.min(pt.colour,15));
  const sl=$('pSpeed');sl.replaceChildren();
  mslider(sl,'Each frame',p.ms,40,2000,v=>v<1000?v+' ms':(v/1000).toFixed(1)+' s',v=>{curPaint().ms=v;savePaint()});
  $('pFade').checked=!!p.fade;$('pOnion').checked=pt.onion;
  markPlay();drawEditor();drawThumbs();
}
function renderDigits(){
  mark($('styles'),st.style);mark($('fonts'),st.font);mark($('trans'),st.trans);
  $('transNow').disabled=st.trans==0;
  const none=st.style==5;
  $('colorBox').hidden=none||st.style==1||st.style==2||(st.style==3&&st.back!=0);
  $('shapeBox').hidden=none;
  // nothing to give way on a dark background, and cut-out digits need the light around them
  $('contrastBox').hidden=none||st.style==3||st.back==0;
  markColor($('colors'),hex(st.r,st.g,st.b));
}
function renderBright(){
  $('autoBright').checked=!!st.autoBright;
  $('s_bright').parentElement.hidden=!!st.autoBright;
  $('s_brightMin').parentElement.hidden=$('s_brightMax').parentElement.hidden=!st.autoBright;
  // the clock's own formula (face.cpp): the square of the light reading between the two limits
  const k=Math.min(st.light,1023)/1023,now=st.autoBright?st.brightMin+(st.brightMax-st.brightMin)*k*k:st.bright;
  $('lightNow').textContent=(st.autoBright?'Room light now '+Math.round(k*100)+'%, so the clock is at ':'The clock is at ')+pct(now)+'.';
}
function renderNight(){
  mark($('nights'),st.nightSrc);
  $('nightTime').hidden=st.nightSrc!=1;$('nightLightBox').hidden=st.nightSrc!=2;$('nightLook').hidden=st.nightSrc==0;
  choose($('nightFrom'),st.nightFrom);choose($('nightTo'),st.nightTo);
  markColor($('ncolors'),hex(st.nr,st.ng,st.nb));
  let w=$('nightSame');
  if(st.nightSrc==1&&st.nightFrom==st.nightTo){if(!w)$('nightTime').after(h('p',{class:'note',id:'nightSame'},'From and to are the same hour, so the night never starts.'))}else if(w)w.remove();
  $('nightNow').textContent='Room light now: '+Math.round(st.light*100/1023)+'%, night below '+Math.round(st.nightLight*400/1023)+'%';
}
function placeText(){return st.place||st.lat.toFixed(2)+', '+st.lon.toFixed(2)}
// The clock keeps the name in 48 bytes and sends it back in JSON as is.
function fitName(n){n=n.replace(/["\\\x00-\x1f]/g,'').trim();const e=new TextEncoder();while(e.encode(n).length>47)n=n.slice(0,-1);return n}
const WCODES={0:'clear',1:'mainly clear',2:'partly cloudy',3:'overcast',45:'fog',48:'fog',51:'drizzle',53:'drizzle',55:'drizzle',
56:'freezing drizzle',57:'freezing drizzle',61:'rain',63:'rain',65:'heavy rain',66:'freezing rain',67:'freezing rain',71:'snow',73:'snow',
75:'heavy snow',77:'snow grains',80:'showers',81:'showers',82:'heavy showers',85:'snow showers',86:'snow showers',95:'thunderstorm',96:'thunderstorm',99:'thunderstorm'};
function renderPlace(){
  $('place').textContent='Place: '+placeText();
  for(const o of[...$('tz').options])if(o.dataset.x&&o.value!=st.tz)o.remove();
  if(![...$('tz').options].some(o=>o.value==st.tz))$('tz').append(h('option',{value:st.tz,'data-x':'1'},tzLabel(st.tz)));
  if(document.activeElement!==$('tz'))$('tz').value=st.tz;
  const pz=zoneFor(Intl.DateTimeFormat().resolvedOptions().timeZone);
  $('phoneTzBox').hidden=!pz||pz[1]==st.tz;
  if(pz){$('phoneTz').textContent='Use this device\'s time zone: '+pz[0];$('phoneTz').onclick=()=>{setZone(pz);toast('Time zone: '+pz[0])}}
  for(const k of['lat','lon'])if(document.activeElement!==$(k))$(k).value=st[k];
  if(document.activeElement!==$('tzRaw'))$('tzRaw').value=st.tz;
}
function renderExtras(){
  $('ring').checked=!!st.ring;
  $('leadZero').checked=!!st.leadZero;
  $('colonBlink').checked=!!st.colonBlink;
  choose($('chime'),st.chime);
}
function renderWeather(){
  const off=!!st.weatherNeedsWifi;
  $('weatherOn').checked=!!st.weatherOn;
  $('weatherOn').disabled=$('tempEvery').disabled=off;
  for(const b of document.querySelectorAll('.gtile[data-b="12"]'))b.classList.toggle('nowifi',off);
  const w=st.weather;
  $('weather').textContent=off?'Needs Wi-Fi: the clock fetches the weather itself. Join a network under Wi-Fi below.':
    !st.weatherOn?'Off. Nothing is fetched; the temperature and the weather background below need it.':
    w?`${placeText()}: ${w.temp} °C, ${WCODES[w.code]||'code '+w.code}. Updated ${w.age} min ago.`:'On. Waiting for the first forecast for '+placeText()+'…';
  choose($('tempEvery'),st.tempEvery,'every '+st.tempEvery+' min');
  const hint=$('tempHint');
  hint.textContent=st.tempEvery?'In place of the time for 6 seconds, from blue when cold to red when hot.':'';
  hint.hidden=!st.tempEvery;
  const on=st.back==12;
  $('weatherBack').textContent=off?'Needs Wi-Fi':on?'On':'Show it';$('weatherBack').disabled=on||off;
}
function ago(s){return s<90?s+' s':s<5400?Math.round(s/60)+' min':s<172800?Math.round(s/3600)+' h':Math.round(s/86400)+' days'}
function timeText(){
  if(st.timeSource=='phone')return'from a phone, '+ago(st.timeSetAgo)+' ago';
  if(st.timeSource=='ntp')return'from the internet';
  return st.time?'kept from before the restart':'not set yet';
}
function renderDevice(){
  const q=st.rssi>=-60?'good':st.rssi>=-70?'fair':'weak: move the clock or the router closer';
  const link=u=>h('a',{href:u,style:'color:inherit'},u.replace(/^http:\/\/|\/$/g,''));
  const online=!st.wifi||st.wifi.status=='online';
  const rows=[...(online?[['Wi-Fi signal',q+' ('+st.rssi+' dBm)']]:[]),
    ...(online&&st.webHome?[['Address',APP?st.ip:link('http://'+(st.ip||location.host)+'/')],['Or',APP?'ballclock.local':link('http://ballclock.local/')]]:[]),
    ['Time',timeText()],['Running for',ago(st.uptime)],['Firmware',st.version||'']];
  $('device').replaceChildren(...rows.flatMap(([k,v])=>[h('dt',{},k),h('dd',{},v)]));
  $('timeSet').textContent='Set the time from this '+(APP?'phone':'device');
  const ap=st.ap||{};
  $('apText').textContent=ap.on?'Open: join '+ap.ssid+' with the password '+ap.password+', then visit 192.168.4.1.':
    'The clock\'s own Wi-Fi with this page on it, for when there is no network and no app.';
  $('apToggle').textContent=ap.on?'Close it':'Open it for 15 minutes';
  renderApp();
}
// the app's own parts: the phones let in, and its firmware
let phoneCount=-1;
function renderApp(){
  $('fwPick').hidden=APP||uploading;$('fwApp').hidden=!APP;
  if(!APP)return;
  const mine=BallClockApp.firmwareVersionInApp();
  $('fwApp').disabled=!mine;
  $('fwHint').textContent='Clock: '+st.version+'. In the app: '+(mine||'none')+'. Settings stay.';
  if(st.ble&&st.ble.phones!=phoneCount){phoneCount=st.ble.phones;loadPhones()}
}
async function loadPhones(params){
  let r;
  try{r=await req('/api/phones',params)}catch(e){phoneCount=-1;return}
  $('phonesBox').hidden=!r.phones.length;
  $('phones').replaceChildren(...r.phones.map(p=>h('li',{},
    h('span',{},(p.name||'Phone')+(p.current?' (this one)':'')),
    h('button',{type:'button',class:'small danger',on:{click:()=>{
      if(confirm(p.current?'Forget this phone? The app then has to be let in again with a touch of the ring.':'Forget '+(p.name||'this phone')+'?'))loadPhones({op:'forget',id:p.id})}}},'Forget'))));
}
async function setTime(){
  const now=Date.now();
  try{const r=await req('/api/time',{t:Math.floor(now/1000),ms:now%1000});toast(r&&r.ignored?'The clock has the time from the internet':'Time set');lastPoll=0}
  catch(e){toast('The clock did not answer')}
}

// --- Wi-Fi ---------------------------------------------------------------------
const WIFI_WHY={password:'the password did not fit',notfound:'the network is out of reach',noanswer:'the network did not answer'};
let scanning=false,wifiPick=null;
function renderWifi(){
  const w=st.wifi;$('secWifi').hidden=!w;
  if(!w)return;
  $('wifiState').textContent=w.status=='online'?'Joined '+w.ssid+'.':
    w.status=='connecting'?'Joining '+w.ssid+'…':
    w.status=='failed'?'Could not join '+w.ssid+': '+(WIFI_WHY[w.reason]||WIFI_WHY.noanswer)+'. The clock keeps trying.':
    'No network. The clock gets the time from your phone.';
  $('wifiForget').hidden=!w.saved;
  $('webHome').checked=!!st.webHome;
}
async function wifiScan(){
  if(scanning)return;
  scanning=true;$('wifiForm').hidden=true;
  const box=$('wifiList'),say=t=>box.replaceChildren(h('p',{class:'hint'},t));
  say('Searching…');
  try{
    let found=null;
    for(let i=0;i<20&&!found;i++){
      const r=await req('/api/wifi/scan');
      if(Array.isArray(r))found=r;else await new Promise(done=>setTimeout(done,1000));
    }
    if(!found||!found.length)say('No networks found.');
    else box.replaceChildren(...found.map(n=>h('button',{type:'button',class:'net',on:{click:()=>pickNet(n)}},
      h('span',{},n.ssid),h('span',{},(n.secure?'🔒 ':'')+(n.rssi>=-60?'▂▄▆':n.rssi>=-72?'▂▄':'▂')))));
  }catch(e){say('The clock did not answer.')}
  scanning=false;
}
function pickNet(n){
  wifiPick=n;$('wifiList').replaceChildren();
  if(!n.secure)return joinNet('');
  $('wifiForm').hidden=false;$('wifiName').textContent='Password for '+n.ssid;$('wifiPass').value='';$('wifiPass').focus();
}
// changing the network from a page that came over it cuts the page off
const cutOff=()=>!APP&&st.wifi.status=='online'&&location.hostname!='192.168.4.1';
async function joinNet(pass){
  if(cutOff()&&!confirm('The clock leaves this network, and this page with it. Join '+wifiPick.ssid+'?'))return;
  try{await req('/api/wifi',{ssid:wifiPick.ssid,pass})}catch(e){return toast('The clock did not take it')}
  $('wifiForm').hidden=true;toast('Joining '+wifiPick.ssid);lastPoll=0;
}
function wifiBuild(){
  $('wifiScan').onclick=wifiScan;
  $('webHome').onchange=async e=>{
    const on=e.target.checked;
    if(!on&&cutOff()&&!confirm('Switch the page off on this network? It closes right here.')){e.target.checked=true;return}
    try{await req('/api/web',{on:on?1:0});st.webHome=on;lastPoll=0}catch(err){e.target.checked=!on;toast('The clock did not answer')}
  };
  $('wifiForm').onsubmit=e=>{e.preventDefault();const p=$('wifiPass').value;
    if(p.length<8)return toast('A Wi-Fi password has at least 8 characters');joinNet(p)};
  $('wifiCancel').onclick=()=>{$('wifiForm').hidden=true};
  $('wifiShow').onchange=e=>{$('wifiPass').type=e.target.checked?'text':'password'};
  $('wifiForget').onclick=async()=>{
    if(!confirm('Forget '+st.wifi.ssid+'?'+(cutOff()?' This page goes with it.':' The weather stops.')))return;
    try{await req('/api/wifi',{forget:1});lastPoll=0}catch(e){toast('The clock did not answer')}
  };
  $('timeSet').onclick=setTime;
  $('apToggle').onclick=async()=>{
    const on=st.ap&&st.ap.on;
    if(on&&location.hostname=='192.168.4.1'&&!confirm('Close the network this page came over?'))return;
    try{await req('/api/ap',{on:on?0:1});lastPoll=0}catch(e){toast('The clock did not answer')}
  };
  $('fwApp').onclick=()=>BallClockApp.updateFirmware();
}

function render(){
  if(!st||!meta)return;
  $('clock').textContent=st.time||'';
  for(const[input,out,key,fmt]of sliders){if(document.activeElement!==input)input.value=st[key];out.textContent=fmt(st[key])}
  renderOwn();renderHero();renderScenes();renderLook();renderStudio();renderDigits();renderBright();renderNight();renderPlace();renderExtras();renderWeather();renderWifi();renderDevice();
}

// --- static parts and events ---------------------------------------------------------
function build(){
  $('looks').replaceChildren(...GROUPS.flatMap(([name,list])=>[h('h3',{},name),h('div',{class:'gallery strip'},...list.map(lookTile))]));
  $('showTime').onchange=e=>showTime(e.target.checked);
  $('solids').replaceChildren(...SOLIDS.map(c=>h('button',{type:'button','aria-label':c,style:'background:'+c,on:{click:()=>pickSolid(c)}})),
    h('label',{title:'Any colour','aria-label':'Any colour'},'+',h('input',{type:'color',on:{input:e=>pickSolid(e.target.value)}})));
  $('morePals').onclick=()=>{const a=$('pals').classList.toggle('all');$('morePals').textContent=a?'Fewer colours':'More colours'};

  const bs=$('backSliders');
  slider(bs,'backBright','Background level',0,255,v=>!v?'off':st.style==5?pct(v):pct(v)+' of the digits');
  $('s_backBright').parentElement.append(h('p',{class:'hint',id:'levelHint',style:'grid-column:1/-1;margin:0'},'Dims the background only; the digits stay as bright as they are. Lower it to make the digits stand out.'));
  slider(bs,'speed','Speed',0,100,v=>v+'%');
  slider(bs,'scale','Size',0,100,v=>v+'%');
  slider(bs,'angle','Direction',0,255,v=>Math.round(v*360/256)+'°');
  chips($('styles'),STYLES,'style');
  $('styles').lastChild.hidden=true;  // No digits: Show the time, above
  const cur=()=>{const o=ownOf(st.back),k=o?st.back-o.base:-1;return o&&o.list[k]?[o,k]:[]};
  $('ownName').onchange=e=>{const[o,k]=cur();if(!o)return;o.list[k].name=fitBytes(e.target.value.trim()||'Untitled',31);e.target.value=o.list[k].name;saveOwn(o,k);render()};
  $('ownDelete').onclick=()=>{const[o,k]=cur();if(o)deleteOwn(o,k)};
  $('ownCopy').onclick=()=>{const[o,k]=cur();if(o)newOwn(o,{...o.from(o.hex(o.list[k])),name:o.list[k].name+' 2'})};
  $('ownEdit').onclick=()=>studioGo('edit');
  $('studioBack').onclick=studioClose;
  $('serviceOpen').onclick=()=>{studioFrom=true;location.hash='service'};
  $('serviceBack').onclick=studioClose;
  // a closed tab ends the test at once, not two minutes later
  addEventListener('pagehide',()=>{if(svc.timer)farewell('/api/service',{mode:'off'})});
  colors($('colors'),COLORS,['r','g','b']);
  slider($('contrastBox'),'contrast','Digits stand out',0,255,v=>v?pct(v):'off');
  $('s_contrast').parentElement.append(h('p',{class:'hint',style:'grid-column:1/-1;margin:0'},'Dims the background where it comes close to the digits in colour and brightness, so they read from across the room. For every scene.'));
  $('fonts').replaceChildren(...FONTS.map((l,i)=>h('button',{type:'button',on:{click:()=>set({font:i})}},l)));
  chips($('trans'),TRANS,'trans');
  const br=$('brightSliders');
  slider(br,'bright','Brightness',1,255,pct);
  slider(br,'brightMin','In a dark room',1,255,pct);
  slider(br,'brightMax','In daylight',1,255,pct);
  $('autoBright').onchange=e=>set({autoBright:e.target.checked?1:0});
  $('nights').replaceChildren(...NIGHTS.map((l,i)=>h('button',{type:'button',on:{click:()=>set({nightSrc:i})}},l)));
  const hours=[...Array(24)].map((_,i)=>[i,String(i).padStart(2,'0')+':00']);
  options($('nightFrom'),hours);options($('nightTo'),hours);
  $('nightFrom').onchange=e=>set({nightFrom:+e.target.value});
  $('nightTo').onchange=e=>set({nightTo:+e.target.value});
  const nl=$('nightLightBox');
  slider(nl,'nightLight','Night starts below',0,64,v=>Math.round(v*400/1023)+'%');
  nl.append(h('p',{class:'hint',id:'nightNow'}));
  colors($('ncolors'),NCOLORS,['nr','ng','nb']);
  slider($('nightSliders'),'nightBright','Night brightness',1,60,pct);
  $('ring').onchange=e=>set({ring:e.target.checked?1:0});
  $('leadZero').onchange=e=>set({leadZero:e.target.checked?1:0});
  $('colonBlink').onchange=e=>set({colonBlink:e.target.checked?1:0});
  options($('chime'),CHIMES.map((l,i)=>[i,l]));
  $('chime').onchange=e=>set({chime:+e.target.value});
  options($('tempEvery'),[[0,'Off'],[1,'every minute'],[2,'every 2 min'],[5,'every 5 min'],[10,'every 10 min'],[15,'every 15 min'],[30,'every 30 min'],[60,'every hour']]);
  $('tempEvery').onchange=e=>{const v=+e.target.value;if(v&&!st.weatherOn){set({tempEvery:v,weatherOn:1});toast('Weather forecast turned on')}else set({tempEvery:v})};
  options($('playlist'),[...PLAYLIST,['custom','your own…']]);
  // the interval is kept on the phone while switching is off, so turning it back on restores it
  const keep=v=>{set({playlist:v});localStorage.setItem('playlist',v)};
  $('playlist').onchange=e=>{customOpen=e.target.value=='custom';if(customOpen){render();$('plM').focus()}else keep(+e.target.value)};
  // hours and minutes of your own, from a minute to a day
  const dur=()=>{const m=Math.min(1440,Math.max(1,(+$('plH').value||0)*60+(+$('plM').value||0)));keep(m)};
  $('plH').onchange=$('plM').onchange=()=>{dur();render()};
  $('autoScene').onchange=e=>set({playlist:e.target.checked?+(localStorage.getItem('playlist')||10):0});
  $('transNow').onclick=()=>{if(offline)return toast('The clock is offline');send('/api/trans',{});toast('Playing on the clock')};
  $('chimeNow').onclick=()=>{if(offline)return toast('The clock is offline');send('/api/chime',{});toast('Playing on the clock')};
  $('editScenes').onclick=()=>{editing=!editing;editSlot=-1;render()};
  $('weatherOn').onchange=e=>set({weatherOn:e.target.checked?1:0});
  $('weatherBack').onclick=()=>{const was=st.weatherOn;set(was?{back:12}:{back:12,weatherOn:1});toast(was?'Weather background on':'Weather on, and as the background')};
  options($('tz'),ZONES.map(z=>[z[1],z[0]]));
  $('tz').onchange=e=>{set({tz:e.target.value});toast('Time zone: '+zoneName(e.target.value))};
  $('tzRaw').onkeydown=e=>{if(e.key=='Enter')e.target.blur()};
  $('tzRaw').onchange=e=>{const v=e.target.value.trim();
    if(v.length<40&&TZ_RULE.test(v)){set({tz:v});toast('Time zone: '+zoneName(v))}
    else{e.target.value=st.tz;toast('Not a POSIX rule. Example: <+07>-7')}};
  for(const k of['lat','lon'])$(k).onchange=e=>{const v=parseFloat(e.target.value.replace(',','.')),lim=k=='lat'?90:180;
    if(isFinite(v)&&Math.abs(v)<=lim)set({[k]:+v.toFixed(3),place:''});else{e.target.value=st[k];toast((k=='lat'?'Latitude':'Longitude')+' is a number from −'+lim+' to '+lim)}};
  $('cityForm').onsubmit=findCity;
  $('fwFile').onchange=e=>{const f=e.target.files[0];e.target.value='';if(f)upload(f)};
  $('resetSettings').onclick=()=>reset(false);
  $('resetAll').onclick=()=>reset(true);
}
// --- service mode: a screen of its own at #service, for checking the balls -------
// While it is open the clock shows the test picked here instead of the time;
// leaving it, or two minutes without a word from it, ends the test.
const SVC_MODES=[['off','Clock'],['fill','Fill'],['ball','One ball'],['chase','Running'],['cycle','R G B W']];
const SVC_HINT={off:'The clock as usual. Pick a test to check the balls.',fill:'Every ball in one colour: for spotting a dead ball, a wrong colour or the power limit.',
  ball:'One ball at a time: tap a ball below, or step with the arrows, and check that the same ball lights on the clock.',
  chase:'A ball running along the strip in wiring order: a jump shows where the order is wrong.',cycle:'All balls red, green, blue, then white, a second each: a missing colour shows a bad channel.'};
const RESETS={1:'power on',3:'restart',4:'crash',5:'watchdog',6:'watchdog',7:'watchdog',8:'deep sleep',9:'power dip (brownout)',10:'SDIO'};
const SVC_COLOURS=['#ffffff','#ff0000','#00ff00','#0000ff','#ffbe78','#ff7000','#a020ff'];
const svc={mode:'off',c:'ffffff',i:0,level:80,step:300,info:null,timer:0,built:false,lit:-1,busy:false,next:null};
// one request at a time; a newer one waits and replaces any waiting
async function svcSend(params){
  if(svc.busy){svc.next=Object.assign(svc.next||{},params);return}
  svc.busy=true;
  try{svc.info=await req('/api/service',params);renderService()}catch(e){}
  svc.busy=false;
  if(svc.next){const p=svc.next;svc.next=null;svcSend(p)}
}
function svcSet(p){Object.assign(svc,p);svcSend(Object.fromEntries(Object.entries(p).map(([k,v])=>[k,String(v)])));renderService()}
function svcRoute(on){
  if(on&&!svc.timer){
    if(!svc.built)buildService();
    svcSend({mode:svc.mode,c:svc.c,i:String(svc.i),level:String(svc.level),step:String(svc.step)});
    svc.timer=setInterval(()=>{if(!document.hidden)svcSend()},2000);
  }else if(!on&&svc.timer){
    clearInterval(svc.timer);svc.timer=0;svc.mode='off';svcSend({mode:'off'});
  }
}
function buildService(){
  svc.built=true;
  $('svcModes').replaceChildren(...SVC_MODES.map(([m,l])=>h('button',{type:'button','data-m':m,on:{click:()=>svcSet({mode:m})}},l)));
  $('svcColours').replaceChildren(...SVC_COLOURS.map(c=>h('button',{type:'button','aria-label':c,style:'background:'+c,on:{click:()=>svcSet({c:c.slice(1)})}})),
    h('label',{title:'Any colour','aria-label':'Any colour'},'+',h('input',{type:'color',on:{input:e=>svcSet({c:e.target.value.slice(1)})}})));
  const cv=h('canvas',{width:1024,height:318,class:'pcanvas','aria-label':'The balls: tap one to light it'});
  cv.onclick=e=>{const r=cv.getBoundingClientRect(),x=(e.clientX-r.left)/r.width*5120,y=(e.clientY-r.top)/r.height*1588;
    let best=-1,bd=200*200;for(let i=0;i<PV.n;i++){const d=(PV.gx[i]*128+128-x)**2+(PV.row[i]*222+128-y)**2;if(d<bd){bd=d;best=i}}
    if(best>=0)svcSet({mode:'ball',i:best})};
  $('svcCanvas').replaceChildren(cv);svc.cv=cv;
  const step=d=>svcSet({mode:'ball',i:(svc.i+d+PV.n)%PV.n});
  $('svcPrev').onclick=()=>step(-1);$('svcNext').onclick=()=>step(1);
  const sl=$('svcSliders');
  mslider(sl,'Brightness',svc.level,1,255,pct,v=>svcSet({level:v}));
  svc.stepInput=mslider(sl,'Each ball',svc.step,40,1000,v=>v+' ms',v=>svcSet({step:v}));
}
function renderService(){
  if(!svc.built||$('service').hidden)return;
  const info=svc.info,m=svc.mode;
  for(const b of $('svcModes').children)b.classList.toggle('on',b.dataset.m==m);
  $('svcHint').textContent=SVC_HINT[m];
  $('svcColour').hidden=m=='off'||m=='cycle';
  $('svcBalls').hidden=m!='ball'&&m!='chase';
  $('svcSliders').hidden=m=='off';svc.stepInput.parentElement.hidden=m!='chase';
  markColor($('svcColours'),'#'+svc.c);
  const lit=m=='chase'&&info?info.ball:svc.i;
  if(m=='ball'||m=='chase'){
    const c=rgb('#'+svc.c);drawBalls(svc.cv,[...Array(PV.n)].map((_,i)=>i==lit?c:K));
    $('svcBall').textContent='Ball '+(lit+1)+' of '+PV.n+' on the strip · column '+PV.gx[lit]+', row '+(PV.row[lit]+1);
  }
  if(!info)return;
  const kb=v=>Math.round(v/1024)+' KB',up=s=>s<3600?Math.floor(s/60)+' min':s<172800?Math.floor(s/3600)+' h '+Math.floor(s%3600/60)+' min':Math.floor(s/86400)+' days';
  const rows=[['Firmware',info.version],['Running for',up(info.uptime)],['Last start',RESETS[info.reset]||'other ('+info.reset+')'],
    ['Wi-Fi signal',info.rssi?info.rssi+' dBm, channel '+info.channel:'not connected'],['Frame rate',(info.fps??'?')+' per second'],['Current now','about '+info.ma+' mA of '+info.maxMa],['Light sensor',info.light+' of 1023'],
    ['Free memory',kb(info.heap)+' (lowest '+kb(info.minHeap)+')'],['Processor',info.cpu+' MHz'],
    ['Firmware size',kb(info.sketch)+', room for '+kb(info.sketchFree)],['Own files',kb(info.fsUsed)+' of '+kb(info.fsTotal)],['Balls',String(info.leds)]];
  $('svcInfo').replaceChildren(...rows.flatMap(([k,v])=>[h('dt',{},k),h('dd',{},v)]));
}

// --- help: a page of its own over the settings, at #help ---------------------------
let helpFrom=false;
function helpRoute(){
  const on=location.hash=='#help'||location.hash.startsWith('#h-');
  const studio=location.hash=='#new'||location.hash=='#edit',service=location.hash=='#service';
  $('helpPage').hidden=!on;$('studio').hidden=!studio;$('service').hidden=!service;document.body.classList.toggle('helping',on||studio||service);
  renderStudio();svcRoute(service);renderService();
  if(on&&location.hash.startsWith('#h-')){const t=$(location.hash.slice(1));if(t)t.scrollIntoView()}
  else if(on)$('helpPage').scrollTop=0;
}
function helpInit(){
  $('help').onclick=()=>{helpFrom=true;location.hash='help'};
  $('helpBack').onclick=()=>{if(helpFrom)history.back();else{history.replaceState(null,'',location.pathname);helpRoute()}};
  $('helpTour').onclick=$('helpTourTop').onclick=()=>{$('helpBack').click();setTimeout(()=>tourShow(1),120)};
  for(const a of $('helpPage').querySelectorAll('nav a'))a.onclick=e=>{e.preventDefault();$(a.getAttribute('href').slice(1)).scrollIntoView({behavior:'smooth'})};
  addEventListener('hashchange',helpRoute);helpRoute();
}

// --- the tour: on the first visit, a few steps over the page; "?" in the
// header shows it again, Skip or Esc leaves it --------------------------------------
const TOUR=[
  [null,'Welcome to your clock','This page sets it up. Wi-Fi is optional: the app gives the clock its time over Bluetooth. A short tour of what is where?'],
  ['secScenes','Scenes','Finished looks. Tap one to show it on the clock. On the clock itself, tap the ring on the top edge for the next scene, double tap for the next background.'],
  ['secLook','The look','Everything the clock can show, in one gallery: calm, lively, the sky and weather, and your own. Show the time puts the digits over it, or leaves the look alone. The clock follows at once; tap + under Scenes to keep it.'],
  ['secBright','Brightness','The clock follows the room light. Set how dim it gets in the dark and how bright in daylight.'],
  ['secNight','Night','From 23:00 to 7:00 only dim digits stay on. Change the hours and the colour here, or turn it off.'],
  ['secPlace','Your town','Find it here: it sets the time zone, the colour of the sky and the weather.'],
  ['secDevice','If the page does not open','Hold the ring on the clock for 2 s until "IP" lights up and let go: the clock scrolls its address. Bookmark this page. Everything else is under ? at the top.'],
];
let tourAt=-1;
function tourPlace(){
  if(tourAt<0)return;
  const id=TOUR[tourAt][0],hole=$('tourHole');
  if(!id){hole.style.cssText='top:50%;left:50%;width:0;height:0;box-shadow:0 0 0 100vmax #000a';return}
  const r=$(id).getBoundingClientRect(),pad=6;
  hole.style.cssText=`top:${r.top-pad}px;left:${r.left-pad}px;width:${r.width+2*pad}px;height:${r.height+2*pad}px`;
}
function tourShow(i){
  tourAt=i;const[id,title,text]=TOUR[i];
  $('tour').hidden=false;document.body.classList.add('touring');$('tourTitle').textContent=title;$('tourText').textContent=text;
  $('tourStep').textContent=i?i+' / '+(TOUR.length-1):'';
  $('tourBack').hidden=i<2;$('tourSkip').textContent=i?'Close':'Not now';
  $('tourNext').textContent=!i?'Show me':i==TOUR.length-1?'Done':'Next';
  if(id){const el=$(id),top=el.getBoundingClientRect().top+scrollY-$('help').closest('header').offsetHeight-12;
    scrollTo({top:Math.max(0,top),behavior:'smooth'})}
  tourPlace();$('tourNext').focus({preventScroll:true});
}
function tourEnd(){tourAt=-1;$('tour').hidden=true;document.body.classList.remove('touring');try{localStorage.setItem('tourDone','1')}catch(e){}}
function tourInit(){
  $('help').hidden=false;
  $('tourNext').onclick=()=>tourAt<TOUR.length-1?tourShow(tourAt+1):tourEnd();
  $('tourBack').onclick=()=>tourShow(Math.max(1,tourAt-1));
  $('tourSkip').onclick=tourEnd;
  document.addEventListener('keydown',e=>{if(tourAt<0)return;if(e.key=='Escape')tourEnd();else if(e.key=='ArrowRight')$('tourNext').click();else if(e.key=='ArrowLeft'&&tourAt>1)$('tourBack').click()});
  addEventListener('scroll',()=>requestAnimationFrame(tourPlace),{passive:true});
  addEventListener('resize',tourPlace);
  // a section that grows or shrinks while the tour is on (a reply from the clock) moves the hole
  setInterval(tourPlace,500);
  let seen=false;try{seen=!!localStorage.getItem('tourDone')}catch(e){}
  if(!seen&&!location.hash)tourShow(0);
}
async function findCity(e){
  e.preventDefault();
  const q=$('city').value.trim(),box=$('cityResults');
  if(!q)return;
  box.replaceChildren(h('p',{class:'hint'},'Searching…'));
  try{
    const r=await fetch('https://geocoding-api.open-meteo.com/v1/search?count=6&format=json&language='+encodeURIComponent((navigator.language||'en').slice(0,2))+'&name='+encodeURIComponent(q)).then(r=>r.json());
    const list=r.results||[];
    if(!list.length)return box.replaceChildren(h('p',{class:'hint'},'Nothing found. Try another spelling.'));
    box.replaceChildren(...list.map(c=>{
      const label=[c.name,c.admin1,c.country].filter(Boolean).join(', ');
      return h('button',{type:'button',on:{click:()=>pickCity(c,c.name)}},label);
    }));
  }catch(err){
    box.replaceChildren(h('p',{class:'hint'},'The search needs internet on this device. You can type the place under Exact values.'));
  }
}
function pickCity(c,name){
  const lat=+c.latitude.toFixed(3),lon=+c.longitude.toFixed(3),p={lat,lon,place:fitName(name)};
  const z=c.timezone&&zoneFor(c.timezone);
  if(z&&z[1]!=st.tz){p.tz=z[1];localStorage.setItem('tz@'+z[1],z[0])}
  set(p);$('cityResults').replaceChildren();$('city').value='';
  toast(p.tz?name+', time zone: '+z[0]:'Place: '+name);
}
// Firmware upload: the bytes go up with a progress bar, then the page
// waits for the clock to come back and reloads.
function upload(f){
  if(uploading)return;
  if(!/\.bin$/i.test(f.name)||f.size<100000)return toast('Pick the firmware.bin file');
  if(!confirm('Update the clock with '+f.name+' ('+Math.round(f.size/1024)+' KB)?'))return;
  uploading=true;$('fwBox').hidden=false;$('fwPick').hidden=true;
  const bar=$('fwBar'),text=$('fwText'),done=(msg,ok)=>{text.textContent=msg;bar.style.background=ok?'':'var(--bad)';if(!ok){uploading=false;$('fwPick').hidden=false;pump()}};
  bar.style.background='';bar.style.width='0';text.textContent='Sending…';
  const x=new XMLHttpRequest(),fd=new FormData();fd.append('firmware',f,f.name);
  x.upload.onprogress=e=>{if(e.lengthComputable){const p=Math.round(e.loaded*100/e.total);bar.style.width=p+'%';text.textContent='Sending… '+p+'%'}};
  x.onload=()=>{
    if(x.status!=200)return done('Not updated: '+(x.responseText||'error '+x.status)+'. The clock keeps the old firmware.',false);
    bar.style.width='100%';text.textContent='Updated. The clock restarts…';
    const t0=Date.now();
    (async function wait(){
      await new Promise(r=>setTimeout(r,4000));
      for(;Date.now()-t0<90000;await new Promise(r=>setTimeout(r,2000))){
        try{await req('/api/state');location.reload();return}catch(e){}
      }
      done('The clock has not come back yet. Reload this page in a minute.',true);
    })();
  };
  x.onerror=x.ontimeout=()=>done('The upload broke off. The clock keeps the old firmware; try again closer to it.',false);
  x.open('POST','/update');x.timeout=180000;x.send(fd);
}
async function reset(wifi){
  if(!confirm(wifi?'Reset everything? The clock forgets its settings, scenes, Wi-Fi and phones, as it came.':
    'Reset all settings and scenes? Wi-Fi and phones stay.'))return;
  try{await req('/api/reset',{wifi:wifi?1:0})}catch(e){return toast('The clock did not answer. Nothing was reset.')}
  queue.length=0;
  toast(wifi?'Done. The clock restarts as it came.':'Done. The clock restarts.');
  if(!wifi)setTimeout(()=>location.reload(),8000);
}
(async function start(){
  for(;;){
    try{meta=await req('/api/meta');st=await req('/api/state');break}
    catch(e){offline=true;status();await new Promise(r=>setTimeout(r,3000))}
  }
  firstVersion=st.version||'';
  pvInit();try{takeAnims(await req('/api/anims'))}catch(e){}
  offline=false;document.body.classList.remove('loading');build();render();status();requestAnimationFrame(tick);
  document.addEventListener('visibilitychange',()=>{if(!document.hidden)lastPoll=0});
  wifiBuild();helpInit();tourInit();
  if(location.hash=='#update'){$('update').open=true;$('update').scrollIntoView({block:'center'})}
})();
</script></body></html>)HTML";

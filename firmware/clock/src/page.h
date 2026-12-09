// Settings page served at http://ballclock.local/. Plain HTML, CSS and JS
// with no external files: the clock may be on a network without internet.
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
select,input[type=text],input[type=search]{background:var(--bg);border:1px solid var(--line);border-radius:10px;padding:.5rem .6rem;min-height:2.6rem;width:100%}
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
.scene{position:relative;aspect-ratio:3.3;border-radius:12px;border:2px solid var(--line);padding:.2rem .3rem;overflow:hidden;min-height:0;
display:flex;align-items:center;justify-content:center;font-weight:700;font-size:1.05rem;background:var(--bg)}
.scene.empty{border-style:dashed;color:var(--dim);font-weight:400;font-size:1.4rem}
.scene.on{border-color:var(--a);box-shadow:0 0 0 2px var(--a)}
.scene .n{position:absolute;left:.35rem;top:.15rem;font-size:.7rem;color:#fff;text-shadow:0 0 3px #000;font-weight:600}
.scene:not(.empty){background:#0b0a09}.scene .clockview{width:100%}
.scene .x{position:absolute;right:.3rem;top:.25rem;display:none;background:#000b;color:#fff;font-size:.68rem;font-weight:600;padding:.05rem .35rem;border-radius:6px}
.editing .scene:not(.empty) .x{display:flex}
.pals{display:grid;grid-template-columns:repeat(auto-fill,minmax(6.6rem,1fr));gap:.4rem;padding:.1rem}
.pals:not(.all) .pal:nth-child(n+9):not(.on){display:none}
.pal{min-height:0;padding:0;border-radius:9px;overflow:hidden;border:2px solid transparent;text-align:left}
.pal span{display:block;height:1.5rem}
.pal small{display:block;font-size:.75rem;padding:.15rem .35rem;background:var(--bg)}
.pal.on{border-color:var(--a)}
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
<div id="offline">The clock does not answer. Check that it is plugged in and that this phone or computer is on the same Wi-Fi. Changes you make are kept and sent when it is back.</div>
<div class="cols"><div class="colL"><div class="colA">
<div id="hero" class="clockview" hidden><div id="heroClock"></div><p><span id="heroNote">Your look, about as the clock shows it</span><span id="heroScene"></span></p></div>

<section id="secScenes">
<h2>Scenes <button class="small" id="editScenes">Edit</button></h2>
<div class="scenes" id="scenes"></div>
<div class="actions" id="sceneEdit" hidden></div>
<p class="hint" id="sceneHint"></p>
<div class="actions" id="sceneSave" hidden></div>
<div class="row" style="margin-top:.4rem"><label for="autoScene">Switch scenes by itself<br><small class="hint" id="autoHint"></small></label><input type="checkbox" class="switch" id="autoScene"></div>
<div class="row" id="playlistBox"><label for="playlist">Next scene</label><select id="playlist" style="width:auto"></select></div>
<div class="row" id="customBox" hidden><label for="plH">Every</label><span class="dur"><input type="number" id="plH" min="0" max="24" inputmode="numeric"> h <input type="number" id="plM" min="0" max="59" inputmode="numeric"> min</span></div>
</section>

</div><div class="colB">
<section id="secBack">
<h2>Background</h2>
<div class="chips" id="backs"></div>
<p class="hint" id="backHint"></p>
<div id="palBox"><h3>Colours</h3><div class="pals" id="pals"></div>
<div class="actions"><button class="small" id="morePals">More colours</button></div></div>
<div id="backSliders"></div>
</section>

<section id="secDigits">
<h2>Digits</h2>
<h3 style="margin-top:0">Style</h3>
<div class="chips" id="styles"></div>
<p class="hint" id="noDigitsHint" hidden>The clock shows the background alone, as an animation. At night the time comes back.</p>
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
<p class="hint" style="margin:0 0 .4rem">How bright the whole clock is, digits and background together. The background's own level, next to the digits, is under Background.</p>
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
<div class="row"><label for="ring">Seconds dot running round the edge</label><input type="checkbox" class="switch" id="ring"></div>
<div class="row"><label for="chime">Hourly animation</label><select id="chime" style="width:auto"></select></div>
<div class="actions"><button class="small" id="chimeNow">Play the hourly animation now</button></div>
</section>

<section id="secWeather">
<h2>Weather</h2>
<div class="row"><label for="weatherOn">Get the weather<br><small class="hint">for your town, every 15 minutes from open-meteo.com; needs internet on the Wi-Fi</small></label><input type="checkbox" class="switch" id="weatherOn"></div>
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

<section id="secDevice">
<h2>Device</h2>
<dl class="kv" id="device"></dl>
<p class="hint">The button on the clock: tap for the next scene, double tap for the next background. Hold 2 s and let go to see this page's address. To forget Wi-Fi without this page, keep holding until the ring is full, let go, then hold again until the clock fills red.</p>
<details id="update"><summary>Update and reset</summary>
<h3>Firmware</h3>
<div class="actions"><label class="btn" id="fwPick"><input type="file" id="fwFile" accept=".bin,application/octet-stream" class="sr">Update firmware…</label></div>
<div id="fwBox" hidden><div class="bar"><i id="fwBar"></i></div><p class="hint" id="fwText"></p></div>
<p class="hint">Upload <code>firmware.bin</code> from the clock's project. The clock shows the progress as a green ring and restarts when it is done; settings stay.</p>
<h3>Reset</h3>
<div class="actions"><button class="small danger" id="resetSettings">Reset settings</button><button class="small danger" id="resetAll">Reset everything</button></div>
<p class="hint">Reset settings: looks, scenes, night and place go back to how the clock came, Wi-Fi stays. Reset everything also forgets Wi-Fi: the clock then opens the BallClock-Setup network again.</p>
</details>
</section>
</div></div>
</main>
<div id="helpPage" hidden role="dialog" aria-label="How the clock works">
<header><button type="button" class="small" id="helpBack">‹ Settings</button><h1 style="font-size:1.1rem;margin-left:.3rem;flex:1">Help</h1><button type="button" class="small" id="helpTourTop">Take the tour</button></header>
<article>
<nav><a href="#h-face">On the clock</a><a href="#h-button">Button</a><a href="#h-scenes">Scenes</a><a href="#h-look">Look</a><a href="#h-bright">Brightness</a><a href="#h-night">Night</a><a href="#h-weather">Weather</a><a href="#h-place">Time and place</a><a href="#h-trouble">If something is wrong</a><a href="#h-device">Updates and resets</a></nav>

<h2 id="h-face">What the clock shows</h2>
<dl>
<dt>Rainbow ring</dt><dd>Right after plugging in: every ball lights once.</dd>
<dt>Blue dashes</dt><dd>Waiting for Wi-Fi to be set up: join the <b>BallClock-Setup</b> network on a phone and pick your home Wi-Fi.</dd>
<dt>White dashes</dt><dd>Joining Wi-Fi and fetching the time; usually under a minute.</dd>
<dt>The time</dt><dd>Hours and minutes; the colon breathes once a second. The clock sets itself from the internet and keeps going if Wi-Fi drops; after a power cut it needs Wi-Fi again to get the time.</dd>
<dt>Temperature</dt><dd>If turned on under Weather: for 6 seconds in place of the time, blue when cold, red when hot.</dd>
<dt>Hourly animation</dt><dd>A rainbow wave or fireworks on the hour (Extras), not at night.</dd>
</dl>

<h2 id="h-button">The button</h2>
<p>The ring on the top edge is a touch button.</p>
<dl>
<dt>Tap</dt><dd>Next saved scene. Dots on the bottom row show which of them is on.</dd>
<dt>Double tap</dt><dd>Next background, keeping the digits as they are.</dd>
<dt>Hold 2 s</dt><dd>The clock goes dark, a blue ring runs round the edge and <b>IP</b> lights up. Let go now and the clock scrolls this page's address twice (a tap stops it).</dd>
<dt>Hold on</dt><dd>The label turns red, <b>RST</b>. Letting go before the ring closes cancels.</dd>
<dt>Hold twice</dt><dd>To forget Wi-Fi: hold until the ring closes, let go, then within 5 s hold again until the whole clock fills red. It restarts in setup mode with blue dashes.</dd>
</dl>
<p class="hint">Do not touch the ring while plugging the clock in: the button sets itself up in that moment.</p>

<h2 id="h-scenes">Scenes</h2>
<p>A scene is a whole look: background, colours, digits and how they change. The clock comes with ten and has room for two more: six with the time and four animations without it (a heart, fireflies, a swirl and a snake).</p>
<ul>
<li>Tap a scene to show it on the clock. The tile with the orange frame is on now.</li>
<li>To keep a look of your own, set it up below and tap <b>+</b>.</li>
<li>Changed a scene? <b>Save changes</b> keeps them in it; <b>Edit</b> lets you replace or delete any scene.</li>
<li><b>Switch scenes by itself</b> steps through the saved scenes with the time, leaving out the animations; <b>Next scene</b> sets how often: from every minute to once a day, or your own hours and minutes. The button on the clock reaches every scene.</li>
<li>The pictures are close to the clock but still: on the clock most backgrounds move.</li>
</ul>

<h2 id="h-look">Background and digits</h2>
<dl>
<dt>Off</dt><dd>Only the digits light up.</dd>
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
</dl>
<p>With the digit style <b>No digits</b> any background becomes an animation without the time. Night mode still shows the time.</p>
<p><b>Colours</b> are the palette the background takes its colours from. <b>Background level</b> dims the background only, so the digits stand out. <b>Speed</b> and <b>Size</b> change how fast it moves and how big its shapes are.</p>
<p><b>Digits stand out</b> dims the background where it comes close to the digits in colour and brightness: the balls touch, and a ball as bright as a digit and of its colour merges with it. Other colours keep more of their light. It is one setting for every scene; turn it down for brighter backgrounds, or up if the digits still get lost.</p>
<p><b>Digit styles</b>: Solid colour; Palette (the background's colours); Rainbow; Cut out (dark digits cut out of the background); Glow (a soft halo); No digits (the background alone). <b>Fonts</b>: plain, slanted, wide. <b>When the minute changes</b>: the new digits fade, roll, fall in as balls, dissolve, or a random one of these; <b>Play the minute change now</b> shows it on the clock right away.</p>

<h2 id="h-bright">Brightness</h2>
<ul>
<li><b>Brightness</b> is for the whole clock. With <b>Follow the room light</b> on, the light sensor on the top edge sets it between <b>In a dark room</b> and <b>In daylight</b>; the line below the sliders says where it is now.</li>
<li><b>Background level</b> (under Background) is separate: how bright the background is next to the digits.</li>
<li>Very bright looks may be held back a little: the clock keeps its power draw within what the adapter gives.</li>
</ul>

<h2 id="h-night">Night</h2>
<p>At night only the digits stay on, dim and in the night colour; the hourly animation and the temperature wait for the morning. <b>Schedule</b> uses the hours you set (23:00 to 7:00 at first); <b>When dark</b> starts the night when the room light falls below the level you set; <b>Off</b> keeps the day look always.</p>

<h2 id="h-weather">Weather</h2>
<p>With <b>Get the weather</b> on, the clock asks open-meteo.com for the weather at your town every 15 minutes. It sends only the town's coordinates; no account or key is needed. It needs internet on the Wi-Fi. The weather is used by the outside temperature and the Weather background; if it cannot be fetched for three hours, they wait.</p>

<h2 id="h-place">Time and place</h2>
<ul>
<li><b>Find your town</b> sets the time zone and the place for the sky and the weather in one go. The search runs on this phone or computer and needs its internet.</li>
<li>The <b>time zone</b> list covers summer time where it applies; <b>Use this device's time zone</b> copies the one this phone or computer is set to.</li>
<li><b>Exact values</b>: latitude, longitude and the time zone as a POSIX rule, for places the search does not find.</li>
</ul>

<h2 id="h-trouble">If something is wrong</h2>
<dl>
<dt>This page does not open</dt><dd>The phone or computer must be on the same Wi-Fi as the clock. Some devices do not open <b>ballclock.local</b>: hold the ring 2 s until IP lights up, let go, and type the address the clock scrolls. Bookmark it.</dd>
<dt>White dashes for long</dt><dd>The clock cannot reach the router or the internet. Check the router; the clock keeps trying by itself.</dd>
<dt>New router or password</dt><dd>Forget Wi-Fi with two holds of the ring (or Reset everything below), then set it up again from BallClock-Setup.</dd>
<dt>The time is off by hours</dt><dd>Set the time zone under Time and place.</dd>
<dt>Too bright at night</dt><dd>Lower Night brightness, or In a dark room under Brightness.</dd>
<dt>Weird colours or flicker</dt><dd>Use only the 5 V adapter that came with the clock.</dd>
</dl>

<h2 id="h-device">Updates and resets</h2>
<p>Under Device → Update and reset: <b>Update firmware</b> uploads a new firmware file; the clock shows a green ring and restarts, settings stay. <b>Reset settings</b> brings back the looks, scenes, night and place the clock came with; Wi-Fi stays. <b>Reset everything</b> also forgets Wi-Fi.</p>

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
['Heart','pbsz'],['Fireflies','pbsz'],['Swirl','pbsz'],['Snake','pbsz'],['Bounce','pbsz'],['Equalizer','pbsz'],['Mood light','pbsz']];
const BACK_HINT=['Only the digits light up.','Colours flowing across the clock.','Slow clouds of colour.','Flames rising from the bottom.','Waves of colour.',
'Drops spreading in rings.','Balls light up and fade.','Drops running down.','Slow blobs that merge.',
'The colour of the sky outside, from the sun at your place.','Game of Life on the balls.','Sand fills the clock over the hour.',
'Clouds, rain, snow or a storm, from the forecast for your place.',
'A heart beating in the middle and sending out rings.','Soft lights drifting and blinking, like fireflies.','Spiral arms turning around the middle.',
'A snake hunting for food; it grows with every bite.','Balls of light bouncing off the edges.','Bars jumping as to music.',
'The whole clock in one slowly changing colour: a lamp more than a show.'];
const PALS=['Heat','Fire','Wood fire','Red fire','Lithium','Sodium','Copper','Alcohol','Lava','Party','Rainbow','Rainbow stripes',
'Clouds','Ocean','Forest','Sunset','Blue and red','Optimus','Warm','Cold','Hot','Pink','Comfy','Cyberpunk','Girl','Christmas',
'Acid','Blue smoke','Gummy','Leo','Aurora'];
const STYLES=['Solid colour','Palette','Rainbow','Cut out','Glow','No digits'];
const FONTS=['Plain','Slanted','Wide'];
const TRANS=['None','Fade','Roll','Fall','Dissolve','Random'];
const CHIMES=['Nothing','Rainbow wave','Fireworks','Wave or fireworks'];
const NIGHTS=['Off','Schedule','When dark'];
const COLORS=['#ffbe78','#ffffff','#ff2000','#ff7000','#ffc800','#30ff40','#00e0ff','#2050ff','#a020ff','#ff3090'];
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
  if(!offline&&!busy&&!queue.length&&Date.now()-lastPoll>5000){
    lastPoll=Date.now();
    try{const s=await req('/api/state');if(!busy&&!queue.length)apply(s)}catch(e){offline=true;retryAt=Date.now()+3000;status()}
  }
},1000);
let lastPoll=Date.now();
function apply(s){st=s;lastPoll=Date.now();render()}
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
  const p=meta&&meta.palettes&&meta.palettes[i];if(!p)return'#888';
  const stops=[];for(let k=0;k<16;k++)stops.push('#'+p.slice(k*6,k*6+6));
  return'linear-gradient(90deg,'+stops.join(',')+')';
}
function options(sel,list){sel.replaceChildren(...list.map(([v,l])=>h('option',{value:String(v)},l)))}
function choose(sel,v,label){
  v=String(v);
  if(![...sel.options].some(o=>o.value==v))sel.append(h('option',{value:v},label||v));
  if(document.activeElement!==sel)sel.value=v;
}

// --- previews: the clock drawn from its own layout, fonts and palettes --------------
// A still frame of a look, close to what the clock shows: the same balls, the
// same digits and the same palettes; moving backgrounds are caught at one moment.
const PV={};
function pvInit(){
  const b=meta.balls||[];PV.n=b.length/2;PV.gx=[];PV.row=[];PV.at={};
  for(let i=0;i<PV.n;i++){PV.gx.push(b[2*i]);PV.row.push(b[2*i+1]);PV.at[b[2*i]+','+b[2*i+1]]=i}
  PV.pal=(meta.palettes||[]).map(p=>[...Array(16)].map((_,k)=>rgb('#'+p.slice(k*6,k*6+6))));
  PV.sand=[...Array(PV.n).keys()].sort((a,c)=>((6-PV.row[a])*100+Math.abs(PV.gx[a]-19))-((6-PV.row[c])*100+Math.abs(PV.gx[c]-19)));
  PV.cache=new Map();
}
// The heart: half-widths of its rows from gx 19 (the top row has two lobes), and
// a snake's body from the head with the food in front of it, for the stills.
const HEART=[4,5,4,3,2,1,0];
const SNAKE=['30,1','24,3','22,3','20,3','18,3','16,3','14,3','13,4','12,5','11,6','9,6','7,6'];
const W=4864,H=1332,s16=t=>Math.sin(t*Math.PI/32768)*32767;
const hsh=(a,b)=>{let x=Math.imul(a,0x9E3779B1)^Math.imul(b+0x7F4A7C15,0x85EBCA77);x^=x>>>15;x=Math.imul(x,0xC2B2AE3D);return x>>>24};
function palAt(p,idx){idx=((Math.round(idx)%65536)+65536)%65536;const P=PV.pal[p]||PV.pal[0],i=idx>>12,f=(idx>>4&255)/256,a=P[i],c=P[(i+1)&15];return a.map((v,k)=>v+(c[k]-v)*f)}
const mul=(c,k)=>c.map(v=>v*k),mix=(a,c,t)=>a.map((v,k)=>v+(c[k]-v)*t);
function hue(x){const h=(x%256+256)%256/256*6,i=Math.floor(h),f=h-i,q=255*(1-f),t=255*f;return[[255,t,0],[q,255,0],[0,255,t],[0,q,255],[t,0,255],[255,0,q]][i%6]}
function backAt(L,i){
  const x=PV.gx[i]*128,y=PV.row[i]*222,p=L.pal,s=L.scale,t=1500;
  switch(L.back){
    case 1:{const a=L.angle*Math.PI/128,ca=Math.cos(a),sa=Math.sin(a),cs=[0,W*ca,-H*sa,W*ca-H*sa],lo=Math.min(...cs),hi=Math.max(...cs);
      return palAt(p,(x*ca-y*sa-lo)/Math.max(hi-lo,1)*1023*s)}
    case 2:case 12:{const fx=(L.back==12?30:s)*Math.PI/60000,fy=fx*1.15;
      const v=Math.sin(x*fx+1.7)+Math.sin(y*fy*2.2+.3)+Math.sin((x+y)*fx*.7+2.1)+Math.sin((x-y)*fx*1.3+.5);
      const c=palAt(L.back==12?12:p,32768+v*3600);return L.back==12?mul(c,160/255):c}
    case 3:{const h=Math.max(0,Math.min(255,255*Math.pow(PV.row[i]/6,1.6)*.95+(hsh(i,3)-128)*.5));return palAt(p,h*240)}
    case 4:{const k=2+Math.floor(s/5),cx=W/2+s16(t*3)*(W/2)/32768,cy=H/2+s16(t*5+10000)*H/32768;
      const v=s16(x*k+t*8)+s16(y*k*2+t*5)+s16((x+y)*k/2-t*6)+s16(Math.hypot(x-cx,y-cy)*k+t*7);return palAt(p,v/6+t)}
    case 5:{const w=150+s*4;let c=[0,0,0];for(const[rx,ry,r,col]of[[.3,.5,900,9000],[.76,.35,450,40000]]){const d=Math.abs(Math.hypot(x-rx*W,y-ry*H)-r);if(d<w)c=c.map((v,k)=>Math.min(255,v+palAt(p,col)[k]*(1-d/w)))}return c}
    case 6:return hsh(i,6)<40?mul(palAt(p,hsh(i,7)<<8),hsh(i,8)/255):[0,0,0];
    case 7:{const head=hsh(PV.gx[i],7)%9,d=head-PV.row[i];return hsh(PV.gx[i],5)<90&&d>=0&&d<3?mul(palAt(p,hsh(PV.gx[i],9)<<8),1-d/3):[0,0,0]}
    case 8:{const fx=[7,11,5,13,9],fy=[13,7,11,5,17],ph=[0,20000,41000,9000,52000],tt=900,r=200+s*4;let f=0;
      for(let b=0;b<5;b++){const bx=W/2+s16((tt*fx[b]+ph[b])&65535)*(W/2)/32768,by=H/2+s16((tt*fy[b]+ph[b]*3)&65535)*(H/2+150)/32768;
        f+=r*r/(((x-bx)**2+(y-by)**2)/64+1)}
      return palAt(p,(f<40?0:f>125?255:(f-40)*3)*240)}
    case 9:{const c=mix(rgb('#1e5aff'),rgb('#78b4ff'),PV.row[i]/6),d=Math.hypot(x-.72*W,y-.25*H);return d<650?c.map((v,k)=>Math.min(255,v+[255,190,90][k]*(1-d/650))):c}
    case 10:return hsh(i,10)<85?palAt(p,(hsh(i,11)%6)*3000+s*600):[0,0,0];
    case 11:{const k=PV.sand.indexOf(i);return k<PV.n*.45?palAt(p,k*512*(s+10)/60):[0,0,0]}
    case 13:{const g=PV.gx[i]-19,r=PV.row[i],inH=(g,r)=>r>=0&&r<7&&Math.abs(g)<=HEART[r]&&!(r==0&&g==0);
      if(inH(g,r))return palAt(p,r*1500+2000);
      return[[2,0],[1,-1],[-1,-1],[-2,0],[-1,1],[1,1]].some(([a,b])=>inH(g+a,r+b))?mul(palAt(p,4000),.35):[0,0,0]}
    case 14:{let c=[0,0,0];[[.22,.45],[.5,.7],[.78,.3],[.4,.15],[.9,.8]].forEach(([fx,fy],k)=>{const d=Math.hypot(x-fx*W,y-fy*H);
      if(d<340)c=c.map((v,j)=>Math.min(255,v+palAt(p,30000+k*6000)[j]*(1-d*d/340/340)*(k%2?1:.5)))});return c}
    case 15:{const arms=1+Math.floor(s/34),dx=x-W/2,dy=(y-H/2)*2,r=Math.hypot(dx,dy)*.0016,w=Math.atan2(dy,dx)*arms+r-3,arm=.5+.5*Math.sin(w);
      return mul(palAt(p,w*65536/6.2831853/arms+r*4000),(25+230*arm*arm)/255)}
    case 16:{const k=SNAKE.indexOf(PV.gx[i]+','+PV.row[i]);if(k==0)return[255,250,235];return k>0?mul(palAt(p,(k-1)*2200),1-(k-1)*.6/SNAKE.length):[0,0,0]}
    case 17:{let c=[0,0,0];[[.2,.3],[.55,.75],[.8,.4]].forEach(([fx,fy],k)=>{for(let t=0;t<4;t++){const d=Math.hypot(x-(fx-t*.03)*W,y-(fy+t*.06)*H);
      if(d<300)c=c.map((v,j)=>Math.max(v,palAt(p,k*21845)[j]*(1-d*d/90000)*(1-t*.25)))}});return c}
    case 18:{const c=Math.floor(PV.gx[i]/2),hh=6-PV.row[i],top=1+hsh(c,18)%5+(c<6?1:0);return hh<top?palAt(p,hh*7000+14000):hh==top+1&&hsh(c,19)<120?[200,190,180]:[0,0,0]}
    case 19:{const dx=Math.abs(x-W/2);return mul(palAt(p,dx*s/40),1-dx*60/255/(W/2))}
    default:return[0,0,0];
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
function lookSvg(L,time){
  const key=JSON.stringify(L)+time+st.contrast;if(PV.cache.has(key))return PV.cache.get(key);
  const F=(meta.glyphs||[])[L.font]||(meta.glyphs||[])[0],cov=new Array(PV.n).fill(0),diag=(x,y)=>x<0||y<0||x>=20||y>=7?-1:meta.diag[y*20+x]-1;
  const m=/^(\d\d?):(\d\d)$/.exec(time||'')||[0,'12','34'],hh=+m[1],d=[hh>=10?Math.floor(hh/10):-1,hh%10,+m[2][0],+m[2][1]];
  if(F)[1,5,11,15].forEach((sx,k)=>{if(d[k]<0)return;for(let c=0;c<F.w;c++){const col=F.g[d[k]*4+c];for(let r=0;r<5;r++)if(col>>r&1){const j=diag(sx+c,1+r);if(j>=0)cov[j]=1}}});
  for(const[cx,cy]of[[9,2],[F?F.colon:9,4]]){const j=diag(cx,cy);if(j>=0)cov[j]=1}
  const ink=[L.r,L.g,L.b],bb=L.backBright/255,out=[];
  for(let i=0;i<PV.n;i++){
    const bg=mul(backAt(L,i),bb);
    let col=L.style==1?palAt(L.pal,PV.gx[i]*128*13+32768):L.style==2?hue(PV.gx[i]*128/20):ink,c;
    if(L.style==5)c=bg;
    else if(L.style==3)c=cov[i]?[0,0,0]:L.back==0?mul(ink,110/255):bg;
    else{let halo=cov[i];for(const[dx,dy]of[[2,0],[1,-1],[-1,-1],[-2,0],[-1,1],[1,1]]){const j=PV.at[(PV.gx[i]+dx)+','+(PV.row[i]+dy)];if(j!==undefined)halo=Math.max(halo,cov[j])}
      const back=giveWay(bg,col,(st.contrast||0)*(128+halo*127)/255);
      c=L.style==4?mix(back,col,Math.max(cov[i],halo*50/255)):mix(back,col,cov[i])}
    out.push(c);
  }
  // dim colours lifted as on the simulator's sheets, so a dark ball still reads
  const lift=v=>v<1?0:Math.round(30+v*225/255);
  let svg='<svg viewBox="0 0 5120 1588" aria-hidden="true">';
  for(let i=0;i<PV.n;i++){const c=out[i],lit=c.some(v=>v>=1);
    svg+=`<circle cx="${PV.gx[i]*128+128}" cy="${PV.row[i]*222+128}" r="116" fill="${lit?hex(...c.map(lift)):'#1d1b19'}"/>`}
  svg+='</svg>';
  if(PV.cache.size>60)PV.cache.clear();
  PV.cache.set(key,svg);return svg;
}
const lookOf=a=>Object.fromEntries(LOOK.map((k,j)=>[k,a[j]]));
function renderHero(){
  if(!PV.n)return;
  $('hero').hidden=false;
  $('heroClock').innerHTML=lookSvg(lookOf(LOOK.map(k=>st[k])),st.time);
  $('heroScene').textContent=st.scene>=0?'Scene '+(st.scene+1):'not saved';
}

// --- sections ----------------------------------------------------------------------------
const LOOK=['back','pal','backBright','speed','scale','angle','font','style','trans','r','g','b'];
function renderScenes(){
  const box=$('scenes');box.classList.toggle('editing',editing);
  box.replaceChildren(...st.looks.map((lk,i)=>{
    if(!lk)return h('button',{type:'button',class:'scene empty','aria-label':'Save the current look as scene '+(i+1),on:{click:()=>saveScene(i)}},'+');
    const v=h('span',{class:'clockview'});v.innerHTML=lookSvg(lookOf(lk),st.time);
    return h('button',{type:'button',class:'scene'+(i==(editing?editSlot:st.scene)?' on':''),'aria-label':'Scene '+(i+1)+': '+(BACKS[lk[0]]||BACKS[0])[0],on:{click:()=>sceneTap(i)}},
      v,h('span',{class:'n'},String(i+1)),h('span',{class:'x'},'Edit'));
  }));
  const saved=st.looks.filter(Boolean).length;
  $('sceneHint').textContent=editing?'Tap a scene to replace it with the current look or to delete it. Tap + to add one.':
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
  const timed=st.looks.filter(l=>l&&l[7]!=5).length;  // the animations without the time are left out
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
function saveScene(i){send('/api/scene',{op:'save',slot:i});st.looks[i]=LOOK.map(k=>st[k]);st.scene=i;render();toast('Saved as scene '+(i+1))}
let editSlot=-1;
function sceneTap(i){
  if(!editing){send('/api/scene',{op:'load',slot:i});st.scene=i;LOOK.forEach((k,j)=>st[k]=st.looks[i][j]);render();return}
  editSlot=i;render();
}
function renderSceneEdit(){
  const box=$('sceneEdit'),i=editSlot;
  box.hidden=!editing||i<0||!st.looks[i];
  if(box.hidden)return;
  box.replaceChildren(h('span',{style:'align-self:center;font-weight:600'},'Scene '+(i+1)+':'),
    h('button',{type:'button',class:'small',on:{click:()=>{editSlot=-1;saveScene(i)}}},'Replace with the current look'),
    h('button',{type:'button',class:'small danger',on:{click:()=>{send('/api/scene',{op:'clear',slot:i});st.looks[i]=null;editSlot=-1;render();toast('Scene '+(i+1)+' deleted')}}},'Delete'));
}
function renderBack(){
  const b=BACKS[st.back]||BACKS[0],uses=b[1];
  mark($('backs'),st.back);
  let hint=BACK_HINT[st.back]||'';
  if(b[2]=='place')hint+=' Place: '+placeText()+'.';
  if(b[2]=='weather')hint+=st.weatherOn?' Place: '+placeText()+'.':'';
  $('backHint').textContent=hint;
  $('backHint').hidden=!hint;
  const needWeather=b[2]=='weather'&&!st.weatherOn;
  let n=$('needWeather');
  if(needWeather&&!n){$('backHint').after(h('p',{class:'note',id:'needWeather'},'This background needs the weather. ',h('button',{type:'button',class:'small',on:{click:()=>set({weatherOn:1})}},'Turn on weather')))}
  if(!needWeather&&n)n.remove();
  $('palBox').hidden=!(uses.includes('p')||st.style==1);
  mark($('pals'),st.pal);
  for(const[input,,key]of sliders){
    const want={backBright:'b',speed:'s',scale:'z',angle:'a'}[key];
    if(want)input.parentElement.hidden=!uses.includes(want);
  }
}
function renderDigits(){
  mark($('styles'),st.style);mark($('fonts'),st.font);mark($('trans'),st.trans);
  $('transNow').disabled=st.trans==0;
  const none=st.style==5;
  $('colorBox').hidden=none||st.style==1||st.style==2||(st.style==3&&st.back!=0);
  $('shapeBox').hidden=none;$('noDigitsHint').hidden=!none;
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
  choose($('chime'),st.chime);
}
function renderWeather(){
  $('weatherOn').checked=!!st.weatherOn;
  const w=st.weather;
  $('weather').textContent=!st.weatherOn?'Off. Nothing is fetched; the temperature and the weather background below need it.':
    w?`${placeText()}: ${w.temp} °C, ${WCODES[w.code]||'code '+w.code}. Updated ${w.age} min ago.`:'On. Waiting for the first forecast for '+placeText()+'…';
  choose($('tempEvery'),st.tempEvery,'every '+st.tempEvery+' min');
  const hint=$('tempHint');
  hint.textContent=st.tempEvery?'In place of the time for 6 seconds, from blue when cold to red when hot.':'';
  hint.hidden=!st.tempEvery;
  const on=st.back==12;
  $('weatherBack').textContent=on?'On':'Show it';$('weatherBack').disabled=on;
}
function ago(s){return s<90?s+' s':s<5400?Math.round(s/60)+' min':s<172800?Math.round(s/3600)+' h':Math.round(s/86400)+' days'}
function renderDevice(){
  const q=st.rssi>=-60?'good':st.rssi>=-70?'fair':'weak: move the clock or the router closer';
  const link=u=>h('a',{href:u,style:'color:inherit'},u.replace(/^http:\/\/|\/$/g,''));
  const rows=[['Wi-Fi signal',q+' ('+st.rssi+' dBm)'],['Address',link('http://'+(st.ip||location.host)+'/')],['Or',link('http://ballclock.local/')],['Running for',ago(st.uptime)],['Firmware',st.version||'']];
  $('device').replaceChildren(...rows.flatMap(([k,v])=>[h('dt',{},k),h('dd',{},v)]));
}
function render(){
  if(!st||!meta)return;
  $('clock').textContent=st.time||'';
  for(const[input,out,key,fmt]of sliders){if(document.activeElement!==input)input.value=st[key];out.textContent=fmt(st[key])}
  renderHero();renderScenes();renderBack();renderDigits();renderBright();renderNight();renderPlace();renderExtras();renderWeather();renderDevice();
}

// --- static parts and events ---------------------------------------------------------
function build(){
  chips($('backs'),BACKS.map(b=>b[0]),'back',i=>BACKS[i][2]=='weather'&&!st.weatherOn?(toast('Weather forecast turned on'),{weatherOn:1}):{});
  $('morePals').onclick=()=>{const a=$('pals').classList.toggle('all');$('morePals').textContent=a?'Fewer colours':'More colours'};
  $('pals').replaceChildren(...PALS.map((n,i)=>h('button',{type:'button',class:'pal','aria-label':n,on:{click:()=>set({pal:i})}},h('span',{style:'background:'+palCss(i)}),h('small',{},n))));
  const bs=$('backSliders');
  slider(bs,'backBright','Background level',0,255,v=>v?pct(v)+' of the digits':'off');
  $('s_backBright').parentElement.append(h('p',{class:'hint',style:'grid-column:1/-1;margin:0'},'Dims the background only; the digits stay as bright as they are. Lower it to make the digits stand out.'));
  slider(bs,'speed','Speed',0,100,v=>v+'%');
  slider(bs,'scale','Size',0,100,v=>v+'%');
  slider(bs,'angle','Direction',0,255,v=>Math.round(v*360/256)+'°');
  chips($('styles'),STYLES,'style');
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
// --- help: a page of its own over the settings, at #help ---------------------------
let helpFrom=false;
function helpRoute(){
  const on=location.hash=='#help'||location.hash.startsWith('#h-');
  $('helpPage').hidden=!on;document.body.classList.toggle('helping',on);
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
  [null,'Welcome to your clock','This page sets it up from any phone or computer on the same Wi-Fi. A short tour of what is where?'],
  ['secScenes','Scenes','Finished looks. Tap one to show it on the clock. On the clock itself, tap the ring on the top edge for the next scene, double tap for the next background.'],
  ['secBack','Your own look','Pick a background, its colours and the digits here and below; the clock follows at once. Then tap + under Scenes to keep the look.'],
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
  if(!confirm(wifi?'Reset everything? The clock forgets its settings, scenes and Wi-Fi, and has to be set up again from the BallClock-Setup network.':
    'Reset all settings and scenes? Wi-Fi stays.'))return;
  try{await req('/api/reset',{wifi:wifi?1:0})}catch(e){return toast('The clock did not answer. Nothing was reset.')}
  queue.length=0;
  toast(wifi?'Done. Join BallClock-Setup to set up Wi-Fi again.':'Done. The clock restarts.');
  if(!wifi)setTimeout(()=>location.reload(),8000);
}
(async function start(){
  for(;;){
    try{meta=await req('/api/meta');st=await req('/api/state');break}
    catch(e){offline=true;status();await new Promise(r=>setTimeout(r,3000))}
  }
  offline=false;document.body.classList.remove('loading');pvInit();build();render();status();
  document.addEventListener('visibilitychange',()=>{if(!document.hidden)lastPoll=0});
  helpInit();tourInit();
  if(location.hash=='#update'){$('update').open=true;$('update').scrollIntoView({block:'center'})}
})();
</script></body></html>)HTML";

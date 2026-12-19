#pragma once
const char WEBSITE[] = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>TeachRoute</title>
<link rel="icon" href="data:,">
<style>
*{box-sizing:border-box}
[hidden]{display:none!important}
body{margin:0;background:#0b1424;color:#e9f4ff;font:16px "Segoe UI",system-ui,sans-serif;color-scheme:dark}
main{max-width:740px;margin:auto;padding:0 16px 28px}
header{position:sticky;top:0;z-index:1;display:flex;justify-content:space-between;align-items:center;padding:12px 0;background:#0b1424}
h1{font-size:1.55rem;margin:0}h2{font-size:1.12rem;margin:0 0 8px}
p{margin:8px 0}section,.summary{background:#142238;padding:16px;margin:12px 0;border:1px solid #334965;border-radius:12px}
button,select{font:inherit;min-height:44px;padding:9px 12px;background:#20344f;border:1px solid #506886;border-radius:8px;color:inherit}
button{cursor:pointer}button:disabled{opacity:.5;cursor:default}button:active{background:#314f70}
.stop{background:#a22c36;color:white;font-weight:700}.go{background:#73efd4;color:#082b2b;font-weight:700}
.stop:active{background:#881f28}.go:active{background:#a0f9e4}
nav,.toolbar,.controls,.readings{display:flex;flex-wrap:wrap;align-items:end;gap:8px}
nav button{flex:1}nav button[aria-pressed="true"]{border-color:#73efd4;background:#1c3a49;color:#9df6e3;font-weight:700}
.readings span{background:#20344f;border-radius:6px;padding:4px 8px;font-size:.85rem}
.pad{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:8px;max-width:395px;margin:14px auto 0}
.pad button{touch-action:none;user-select:none;min-height:68px;padding:6px;background:#20344f;box-shadow:inset 0 -4px #101b30}
.pad button:active,.pad button[data-held="true"]{background:#73efd4;color:#082b2b}.pad button:first-child,.pad button:last-child{grid-column:2}
.pad button:nth-child(2){grid-column:1;grid-row:2}.pad button:nth-child(3){grid-column:3;grid-row:2}
.pad button:last-child{grid-row:3}.symbol{display:block;font-size:1.2rem;line-height:1.1}
label{display:grid;gap:4px;margin:6px 0;font-size:.9rem}.controls select,.controls button{margin-bottom:6px}
canvas{width:100%;display:block;background:#0d192d;border-radius:8px}
.hint,#error{font-size:.9rem}.hint{color:#bbcee6}#error{color:#ff9ca5}#error:empty{display:none}
.throttle{max-width:395px;margin:14px auto}.throttle span{display:flex;justify-content:space-between}
.throttle input{width:100%;accent-color:#73efd4;margin:0;min-height:32px}.throttle output{font-variant-numeric:tabular-nums;color:#9df6e3}
details{margin-top:14px}summary{cursor:pointer}
fieldset{margin:12px 0;padding:12px;border:1px solid #c1d2cc;border-radius:8px}
legend{font-weight:600}input[type="number"]{width:9em;font:inherit;padding:8px;border:1px solid #77958d;border-radius:6px}
.check{display:flex;align-items:center;gap:6px;padding:7px 0}
</style>
<main>
<header><h1>TeachRoute</h1><button id="stop" class="stop">Stop</button></header>
<div class="summary"><div class="readings"><span id="connection">Connecting</span><span id="front">Front sonar</span></div>
<p id="status" role="status">Waiting for the Uno</p><p id="error" role="alert"></p><button id="arm" class="go" disabled>Enable drive</button></div>
<nav aria-label="Driving mode"><button id="manualTab" aria-pressed="true">Manual drive</button><button id="autoTab" aria-pressed="false">Automatic route</button></nav>
<section id="manualPanel"><h2>Manual drive</h2>
<p class="hint">Hold a direction to drive. Release to stop. Keyboard: arrows or WASD.</p>
<label class="throttle"><span>Speed <output id="speedValue">100%</output></span>
  <input id="speed" type="range" min="0" max="100" value="100" aria-label="Manual speed">
</label>
<div class="pad"><button data-dir="f" disabled><span class="symbol" aria-hidden="true">&#8593;</span>Forward</button><button data-dir="l" disabled><span class="symbol" aria-hidden="true">&#8592;</span>Left</button><button data-dir="r" disabled><span class="symbol" aria-hidden="true">&#8594;</span>Right</button><button data-dir="b" disabled><span class="symbol" aria-hidden="true">&#8595;</span>Reverse</button></div>
</section>
<section id="autoPanel" hidden>
  <h2>Automatic route</h2>
  <p class="hint">Drive cap 5 cm/s · Turn target 30°/s</p>
  <canvas id="map" width="540" height="330" aria-label="Built-in road map"></canvas>
  <p class="hint">Blue is your position estimate. Mint is the active road. Red is blocked.</p>
  <p class="hint">Place the car at a point and face the direction shown on the map. Set the start before choosing a destination.</p>
  <div class="controls">
    <label>Start point <select id="start"></select></label>
    <label>Front bumper points <select id="heading"><option>Right &#8594;</option><option>Down &#8595;</option><option>Left &#8592;</option><option>Up &#8593;</option></select></label>
    <button id="set" disabled>Set start</button>
  </div>
  <div class="controls"><label>Destination <select id="goal"></select></label><button id="go" class="go" disabled>Go to destination</button></div>
  <details><summary>Obstacle recovery</summary><p class="hint">The car takes an open detour at a junction. If it is waiting, keep the page open and the car in place. It resumes when the sensor reports clearance. Tap Stop to cancel. Use Reopen blocked roads after clearing a road the car routed around.</p><button id="clear" disabled>Reopen blocked roads</button></details>
</section>
<section>
<details>
  <summary>Calibrate car</summary>
  <p class="hint">Driving targets 10 cm/s and turning targets 10°/s on average. Save the motor power first, then run each one-second test on clear floor. Enter the measured results and save again.</p>
  <form id="calibrate">
    <fieldset><legend>Motor power and direction</legend>
      <div class="controls">
        <label>Left power (0–255)<input id="leftPwm" type="number" min="0" max="255" required></label>
        <label>Right power (0–255)<input id="rightPwm" type="number" min="0" max="255" required></label>
      </div>
      <label class="check"><input id="invertLeft" type="checkbox">Reverse left motor polarity</label>
      <label class="check"><input id="invertRight" type="checkbox">Reverse right motor polarity</label>
    </fieldset>
    <fieldset><legend>Distance and turns</legend>
      <div class="controls">
        <label>Forward (cm/s)<input id="forward" type="number" min="0" max="100" required></label>
        <label>Reverse (cm/s)<input id="reverse" type="number" min="0" max="100" required></label>
        <label>Left turn (°/s)<input id="left" type="number" min="0" max="250" required></label>
        <label>Right turn (°/s)<input id="right" type="number" min="0" max="250" required></label>
      </div>
      <div class="toolbar">
        <button type="button" data-test="f" disabled>Test forward 1 s</button>
        <button type="button" data-test="b" disabled>Test reverse 1 s</button>
        <button type="button" data-test="l" disabled>Test left 1 s</button>
        <button type="button" data-test="r" disabled>Test right 1 s</button>
      </div>
      <p class="hint">Check the space behind the car before the reverse test. Each test uses the saved power and stops automatically.</p>
    </fieldset>
    <fieldset><legend>Ultrasonic stopping distances</legend>
      <p class="hint" id="rearReading"></p>
      <div class="controls">
        <label>Front stop (cm)<input id="frontStop" type="number" min="0" max="80" required></label>
        <label id="rearSetting">Rear stop (cm)<input id="rearStop" type="number" min="0" max="80" required></label>
        <label>Turn clearance (cm)<input id="turnStop" type="number" min="0" max="50" required></label>
      </div>
      <p class="hint">Check the live reading with a flat box and a ruler. A reading at or below the set distance cuts motor power. Zero disables that cutoff.</p>
    </fieldset>
    <button type="submit" id="saveCalibration" disabled>Save calibration</button>
    <p class="hint" id="calibrationStatus"></p>
  </form>
</details>
</section>
</main>
<script>
const el=id=>document.getElementById(id);
const names=['K','J','B','D','S'];
const points=[[25,75],[76,75],[76,25],[155,25],[155,75]];
const roads=[[0,1],[1,4],[1,2],[2,3],[3,4]];
for(const id of ['start','goal'])names.forEach((name,i)=>el(id).add(new Option(name,i)));
el('goal').value='4';
let enabled=false,held=null,drive=null,keyHeld='',connection=Promise.resolve(),busy=0;
el('speed').oninput=()=>{el('speedValue').textContent=el('speed').value+'%';};
let automatic=false;
function showMode(auto){
  release();
  automatic=auto;
  el('manualPanel').hidden=auto;el('autoPanel').hidden=!auto;
  el('manualTab').setAttribute('aria-pressed',String(!auto));
  el('autoTab').setAttribute('aria-pressed',String(auto));
}
el('manualTab').onclick=()=>showMode(false);
el('autoTab').onclick=()=>showMode(true);
function exchange(path,method='GET',stillNeeded=()=>true){
  ++busy;
  const result=connection.then(async()=>{
    if(!stillNeeded())return false;
    const abort=new AbortController();
    const timer=setTimeout(()=>abort.abort(),1800);
    try{
      const response=await fetch(path,{method,cache:'no-store',headers:method==='POST'?{'X-TeachRoute':'1'}:{},signal:abort.signal});
      if(!response.ok)throw Error(await response.text());
      render(await response.json());
      return true;
    }finally{clearTimeout(timer);}
  });
  connection=result.catch(()=>{}).finally(()=>--busy);
  return result;
}
async function command(path,stillNeeded){
  try {
    if(await exchange(path,'POST',stillNeeded))el('error').textContent='';
    return true;
  } catch(e){
    el('error').textContent=e.name==='AbortError'?'The Uno did not answer. Check TeachRoute Wi-Fi and try again.':e.message;
    return false;
  }
}
function release(){
  if(!held)return;
  document.querySelector('[data-dir="'+held.dir+'"]').removeAttribute('data-held');
  held=null;
  if(drive)clearInterval(drive);
  drive=null;
  command('/drive/0');
}
function hold(dir){
  if(!enabled||held)return;
  const press={dir};
  held=press;
  document.querySelector('[data-dir="'+dir+'"]').setAttribute('data-held','true');
  const send=async()=>{
    if(held!==press)return;
    if(!await command('/drive/'+dir+'/'+el('speed').value,()=>held===press)) {
      if(held===press)release();
      return;
    }
    if(held===press)drive=setTimeout(send,140);
  };
  send();
}
document.querySelectorAll('[data-dir]').forEach(button=>{
  button.onpointerdown=e=>{button.setPointerCapture(e.pointerId);hold(button.dataset.dir)};
  button.onpointerup=button.onpointercancel=button.onlostpointercapture=release;
});
const keys={ArrowUp:'f',ArrowLeft:'l',ArrowRight:'r',ArrowDown:'b',w:'f',a:'l',d:'r',s:'b'};
document.addEventListener('keydown',e=>{
  if(e.key==='Escape'){el('stop').click();return;}
  if(automatic||!keys[e.key]||['SELECT','INPUT'].includes(e.target.tagName))return;
  e.preventDefault();if(!e.repeat&&!held){keyHeld=e.key;hold(keys[e.key]);}
});
document.addEventListener('keyup',e=>{if(e.key===keyHeld){keyHeld='';release();}});
window.addEventListener('blur',release);
el('stop').onclick=()=>{release();command('/stop');};
el('arm').onclick=()=>{if(enabled)el('stop').click();else command('/arm');};
el('set').onclick=()=>command('/start/'+el('start').value+'/'+el('heading').selectedIndex);
el('go').onclick=()=>command('/go/'+el('goal').value);
el('clear').onclick=()=>command('/clear');
const calibrationFields=['forward','reverse','left','right','frontStop','rearStop','turnStop','leftPwm','rightPwm'];
const testButtons=document.querySelectorAll('[data-test]');
testButtons.forEach(button=>button.onclick=()=>command('/test/'+button.dataset.test));
el('calibrate').onsubmit=e=>{
  e.preventDefault();
  const polarity=Number(el('invertLeft').checked)+2*Number(el('invertRight').checked);
  command('/cal/'+[...calibrationFields.map(id=>el(id).valueAsNumber),polarity].join('/'));
};
function draw(state){
  const canvas=el('map'),ctx=canvas.getContext('2d');
  ctx.clearRect(0,0,540,330);ctx.save();ctx.scale(3,3);
  roads.forEach(([a,b],i)=>{
    ctx.beginPath();ctx.moveTo(...points[a]);ctx.lineTo(...points[b]);
    ctx.strokeStyle=state.blocked&(1<<i)?'#ff6377':state.road===i?'#73efd4':'#60799c';
    ctx.lineWidth=3;ctx.stroke();
  });
  points.forEach(([x,y],i)=>{
    ctx.fillStyle=state.point===i?'#65aaff':'#e9f4ff';
    ctx.beginPath();ctx.arc(x,y,2.8,0,Math.PI*2);ctx.fill();
    ctx.font='bold 6px system-ui';ctx.fillText(names[i],x+4,y-4);
  });
  ctx.restore();
}
let failedPolls=0,lastCalibration='';
function render(s){
    failedPolls=0;
    enabled=s.armed;el('arm').disabled=false;
    if(!enabled&&held)release();
    el('arm').textContent=enabled?'Disable drive':'Enable drive';
    el('connection').textContent=enabled?'Connected · Drive enabled':'Connected · Drive off';
    el('front').textContent='Front sonar · '+(s.front<0?'No echo':s.front+' cm');
    el('status').textContent=s.message;
    document.querySelectorAll('[data-dir]').forEach(button=>button.disabled=!enabled||s.testing);
    el('go').disabled=!enabled||s.point<0||s.road>=0||s.testing;
    el('set').disabled=s.road>=0||!!held||s.testing;
    el('clear').disabled=s.road>=0||!s.blocked||s.testing;
    testButtons.forEach(button=>button.disabled=!enabled||!!held||s.road>=0||s.testing);
    el('saveCalibration').disabled=enabled||s.testing;
    el('rearReading').textContent=s.rear===-2?'Rear sonar is disabled':s.rear<0?'Rear sonar · No echo':'Rear sonar · '+s.rear+' cm';
    el('rearSetting').hidden=s.rear===-2;
    const key=[...calibrationFields.map(id=>s[id]),s.polarity].join('/');
    if(key!==lastCalibration){
      for(const id of calibrationFields)el(id).value=s[id];
      el('invertLeft').checked=Boolean(s.polarity&1);
      el('invertRight').checked=Boolean(s.polarity&2);
      lastCalibration=key;
    }
    const turnTime=rate=>rate>0?(90/Math.min(rate,30)).toFixed(1)+' s':'needs measurement';
    el('calibrationStatus').textContent=(s.calibrated?'Saved on the Uno':'Using sample settings')+
      '. 90° left · '+turnTime(s.left)+'. 90° right · '+turnTime(s.right)+'.';
    draw(s);
}
async function status(){
  if(!held&&!busy){
    try{await exchange('/status');}
    catch{
      ++failedPolls;
      el('connection').textContent='Checking connection';
      if(failedPolls>=2){
        enabled=false;el('connection').textContent='Disconnected';el('front').textContent='Front sonar unavailable';
        el('status').textContent='Reconnect to TeachRoute Wi-Fi';
        for(const id of ['arm','go','set','clear','saveCalibration'])el(id).disabled=true;
        testButtons.forEach(button=>button.disabled=true);
        document.querySelectorAll('[data-dir]').forEach(button=>button.disabled=true);
      }
    }
  }
  setTimeout(status,260);
}
status();
</script>
</html>)PAGE";

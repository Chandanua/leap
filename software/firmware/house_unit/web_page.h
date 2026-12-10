// AUTO-GENERATED from web/index.html by tools/embed_web.py - do not edit by hand.
#pragma once
#include <pgmspace.h>
const char WEB_PAGE[] PROGMEM = R"PONDHTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#0b1220">
<link rel="icon" href="data:,">
<title>Pond oxygen monitor</title>
<style>
:root{--bg:#0b1220;--card:#131c2e;--card2:#18233a;--line:#243150;--ink:#e8eef9;--mute:#93a3bf;--green:#22c55e;--yellow:#f5b70a;--red:#ef4444;--blue:#38bdf8;--violet:#a78bfa;--r:14px}
*{box-sizing:border-box}html,body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.4 system-ui,-apple-system,Segoe UI,Roboto,"Noto Sans Kannada",sans-serif}
button{font:inherit;color:inherit;cursor:pointer}
header{position:sticky;top:0;z-index:5;background:rgba(11,18,32,.92);backdrop-filter:blur(8px);border-bottom:1px solid var(--line);padding:10px 14px;display:flex;align-items:center;gap:10px;flex-wrap:wrap}
header h1{font-size:16px;margin:0;font-weight:650;letter-spacing:.2px}
.src{font-size:12px;padding:3px 8px;border-radius:99px;background:var(--card2);border:1px solid var(--line);color:var(--mute)}
.src b{color:var(--ink)}.dot{display:inline-block;width:8px;height:8px;border-radius:50%;margin-right:5px;background:var(--mute)}
.spacer{flex:1}.hbtn{background:var(--card2);border:1px solid var(--line);border-radius:10px;padding:5px 10px;font-size:13px}
nav{display:flex;gap:4px;padding:8px 10px;overflow-x:auto;border-bottom:1px solid var(--line);position:sticky;top:49px;z-index:4;background:var(--bg)}
nav button{background:none;border:0;padding:7px 12px;border-radius:10px;color:var(--mute);white-space:nowrap;font-weight:550}
nav button.on{background:var(--card2);color:var(--ink)}
main{max-width:1100px;margin:0 auto;padding:14px}
.page{display:none}.page.on{display:block}
.grid{display:grid;gap:12px}.g2{grid-template-columns:repeat(auto-fit,minmax(300px,1fr))}.g3{grid-template-columns:repeat(auto-fit,minmax(150px,1fr))}
.card{background:var(--card);border:1px solid var(--line);border-radius:var(--r);padding:14px}
.card h2{font-size:13px;margin:0 0 10px;color:var(--mute);font-weight:600;text-transform:uppercase;letter-spacing:.6px}
.hero{display:flex;gap:16px;align-items:center}
.gauge{width:150px;height:150px;flex:none}
.lvl{font-size:28px;font-weight:750;margin:0}.sub{color:var(--mute);font-size:13px}
.chips{display:flex;flex-wrap:wrap;gap:6px;margin-top:8px}.chip{font-size:12px;padding:3px 8px;border-radius:99px;background:var(--card2);border:1px solid var(--line)}
.tile{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:10px 12px;position:relative}
.tile .k{font-size:12px;color:var(--mute)}.tile .v{font-size:22px;font-weight:650;margin-top:2px}.tile .u{font-size:13px;color:var(--mute);font-weight:500}
.tile .h{position:absolute;top:10px;right:10px;width:8px;height:8px;border-radius:50%;background:var(--green)}.tile .h.bad{background:var(--red)}.tile .h.na{background:#475569}
.pumps{display:flex;gap:10px}.pump{flex:1;border-radius:12px;padding:10px;background:var(--card2);border:1px solid var(--line);text-align:center}
.pump .s{font-weight:700;font-size:18px}.on-g{color:var(--green)}.on-r{color:var(--red)}.off{color:var(--mute)}
.pred{display:flex;align-items:center;gap:12px}.pred .n{font-size:34px;font-weight:750}
.bar{height:8px;border-radius:9px;background:var(--card2);overflow:hidden}.bar i{display:block;height:100%}
canvas{width:100%;display:block}
.btn{background:var(--card2);border:1px solid var(--line);border-radius:10px;padding:10px 12px;font-weight:600}
.btn.p{background:#1d4ed8;border-color:#1d4ed8}.btn.g{background:#15803d;border-color:#15803d}.btn.r{background:#b91c1c;border-color:#b91c1c}.btn.y{background:#a16207;border-color:#a16207}
.btn:disabled{opacity:.45;cursor:not-allowed}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
input,select{background:var(--card2);border:1px solid var(--line);color:var(--ink);border-radius:10px;padding:8px 10px;font:inherit;width:100%}
label{font-size:12px;color:var(--mute)}label.btn{font-size:15px;font-weight:600;color:var(--ink)}
.ev{display:flex;gap:10px;padding:8px 0;border-bottom:1px solid var(--line);font-size:14px}.ev:last-child{border:0}
.ev .t{color:var(--mute);width:48px;flex:none;font-variant-numeric:tabular-nums}.ev .m{flex:1}
.sev0{border-left:3px solid var(--blue);padding-left:8px}.sev1{border-left:3px solid var(--yellow);padding-left:8px}.sev2{border-left:3px solid var(--red);padding-left:8px}
table{width:100%;border-collapse:collapse;font-size:13px}th,td{padding:7px 6px;border-bottom:1px solid var(--line);text-align:left}th{color:var(--mute);font-weight:600}
.note{font-size:12px;color:var(--mute)}
.farmer{border-radius:24px;padding:28px;text-align:center;min-height:60vh;display:flex;flex-direction:column;justify-content:center;gap:14px}
.farmer .big{font-size:56px;font-weight:800}.farmer .say{font-size:24px;font-weight:600}
.pondcard{border-radius:12px;padding:12px;border:1px solid var(--line);background:var(--card)}
.pondcard .nm{font-weight:650}.badge{display:inline-block;font-size:12px;font-weight:700;padding:2px 8px;border-radius:99px;color:#0b1220}
#alarm{position:fixed;inset:0;z-index:50;display:none;flex-direction:column;align-items:center;justify-content:center;gap:16px;text-align:center;padding:20px;background:rgba(127,29,29,.96)}
#alarm.show{display:flex;animation:fl 1s infinite}@keyframes fl{50%{background:rgba(185,28,28,.96)}}
#alarm h2{font-size:36px;margin:0}#alarm p{font-size:20px;margin:0;max-width:560px}
#toast{position:fixed;bottom:16px;left:50%;transform:translateX(-50%);background:#1e293b;border:1px solid var(--line);padding:10px 14px;border-radius:12px;display:none;z-index:60}
.kv{display:grid;grid-template-columns:1fr auto;gap:4px 12px;font-size:14px}.kv span:nth-child(odd){color:var(--mute)}
.legend{display:flex;gap:14px;flex-wrap:wrap;font-size:12px;color:var(--mute);margin-top:6px}.legend i{display:inline-block;width:14px;height:3px;margin-right:5px;vertical-align:middle}
@media(max-width:520px){.hero{flex-direction:column;text-align:center}.chips{justify-content:center}.gauge{width:170px;height:170px}}
@media print{header,nav,#alarm,.noprint{display:none!important}body{background:#fff;color:#000}.card{border-color:#ccc;background:#fff}}
</style>
</head>
<body>
<header>
  <h1>Pond oxygen monitor</h1>
  <span class="src" id="srcBadge"><span class="dot" id="srcDot"></span><b id="srcName">…</b> <span id="srcInfo"></span></span>
  <span class="spacer"></span>
  <button class="hbtn" id="soundBtn" title="Phone alarm sound">🔇 Sound off</button>
  <button class="hbtn" id="srcBtn">Data source</button>
</header>
<nav id="tabs">
  <button data-p="dash" class="on">Dashboard</button><button data-p="alerts">Alerts</button><button data-p="control">Control</button>
  <button data-p="analytics">Analytics</button><button data-p="farmer">ರೈತ / Farmer</button><button data-p="ponds">Many ponds</button>
</nav>
<main>
<!-- ============ DASHBOARD ============ -->
<section class="page on" id="p-dash">
  <div class="grid g2">
    <div class="card"><h2>Oxygen danger score (now)</h2>
      <div class="hero"><svg class="gauge" viewBox="0 0 120 120" id="gauge"></svg>
        <div><p class="lvl" id="lvlText">–</p><div class="sub" id="lvlSub">waiting for data…</div><div class="chips" id="why"></div></div></div>
    </div>
    <div class="card"><h2>Early warning: next hour</h2>
      <div class="pred"><div class="n" id="predN">–</div><div><b id="predText">–</b><div class="sub" id="predSub"></div></div></div>
      <div style="margin-top:12px" class="bar"><i id="predBar" style="width:0"></i></div>
      <div class="note" style="margin-top:8px">Trend of water temperature + pH over the last 30 min, pushed 1 hour ahead, scored with the same rules. If red is coming, pump 1 starts early.</div>
    </div>
  </div>
  <div class="grid g2" style="margin-top:12px">
    <div class="card"><h2>Aerators</h2>
      <div class="pumps"><div class="pump"><div class="sub">Pump 1</div><div class="s" id="p1s">–</div></div>
        <div class="pump"><div class="sub">Pump 2 (backup)</div><div class="s" id="p2s">–</div></div>
        <div class="pump"><div class="sub">Water flow</div><div class="s" id="flowS">–</div></div></div>
      <div class="sub" style="margin-top:8px" id="pumpNote"></div>
    </div>
    <div class="card"><h2>Score, last hours</h2><canvas id="spark" height="110"></canvas></div>
  </div>
  <div class="grid g3" style="margin-top:12px" id="tiles"></div>
</section>

<!-- ============ ALERTS ============ -->
<section class="page" id="p-alerts">
  <div class="grid g2">
    <div class="card"><h2>Tonight's advice</h2><div id="advice"></div>
      <div class="row noprint" style="margin-top:10px"><button class="btn" id="wxBtn">Get internet forecast (optional)</button></div>
      <div id="wx" class="note" style="margin-top:8px"></div></div>
    <div class="card"><h2>Thresholds (your limits)</h2>
      <div class="grid" style="grid-template-columns:1fr 1fr;gap:8px">
        <div><label>Water max °C</label><input id="lWaterMax" type="number" step="0.1"></div>
        <div><label>Water min °C</label><input id="lWaterMin" type="number" step="0.1"></div>
        <div><label>pH min</label><input id="lPhMin" type="number" step="0.1"></div>
        <div><label>pH max</label><input id="lPhMax" type="number" step="0.1"></div>
        <div><label>Air max °C</label><input id="lAirMax" type="number" step="0.1"></div>
        <div style="display:flex;align-items:end"><button class="btn p" id="limSave" style="width:100%">Save to pond</button></div>
      </div>
      <div class="chips" id="limNow"></div>
      <div class="note" style="margin-top:6px">Limits are stored on the pond unit itself, so it alerts even with no phone open.</div></div>
  </div>
  <div class="card" style="margin-top:12px"><h2>Alert log</h2><div id="events" class="note">No alerts yet.</div></div>
</section>

<!-- ============ CONTROL ============ -->
<section class="page" id="p-control">
  <div class="grid g2">
    <div class="card"><h2>Aerator control</h2>
      <div class="row" style="margin-bottom:10px"><div style="flex:1"><label>Control PIN</label><input id="pin" type="password" inputmode="numeric" placeholder="4-digit PIN"></div>
        <div style="width:130px"><label>Manual for</label><select id="dur"><option value="15">15 min</option><option value="30" selected>30 min</option><option value="60">60 min</option></select></div></div>
      <div class="grid" style="grid-template-columns:1fr 1fr;gap:8px">
        <button class="btn g" data-cmd="P1,ON">Pump 1 ON</button><button class="btn" data-cmd="P1,OFF">Pump 1 OFF</button>
        <button class="btn g" data-cmd="P2,ON">Pump 2 ON</button><button class="btn" data-cmd="P2,OFF">Pump 2 OFF</button>
      </div>
      <button class="btn p" data-cmd="AUTO" style="width:100%;margin-top:8px">Back to AUTO (algorithm decides)</button>
      <div class="kv" style="margin-top:12px"><span>Mode</span><b id="cMode">–</b><span>Last command</span><b id="cLast">–</b></div>
      <div class="note" style="margin-top:6px">Manual always ends by itself and returns to AUTO. Commands go phone → house unit → LoRa → pond, and show ✓ only when the pond confirms.</div>
    </div>
    <div class="card"><h2>Demo &amp; test tools</h2>
      <div class="grid" style="grid-template-columns:1fr 1fr;gap:8px">
        <button class="btn y" data-cmd="DEMO">▶ Start 5-min demo night</button><button class="btn" data-cmd="MODE,0">Live mode (real clock)</button>
        <button class="btn" data-cmd="MODE,1">Fast clock + real sensors</button><button class="btn" data-cmd="HOUR,1">Jump clock to 1 am</button>
        <button class="btn r" data-cmd="FAIL">Fake pump failure (on/off)</button><button class="btn r" data-cmd="TEST">Test alarm 30 s</button>
        <button class="btn" data-cmd="CLOUDY,1">Cloudy day: YES</button><button class="btn" data-cmd="CLOUDY,0">Cloudy day: NO</button>
        <button class="btn" data-cmd="CLOUDY,A">Cloudy day: AUTO</button><button class="btn" data-cmd="RESET">Reset alarms</button>
        <button class="btn p" data-cmd="TESTSMS">Send test SMS</button><button class="btn p" data-cmd="TESTCALL">Test phone call</button>
      </div>
      <div class="note" style="margin-top:10px">Farmer can also text the pond's SIM: <b>STATUS</b>, <b>OK</b> (stop calls), <b>P1 ON</b>, <b>P1 OFF</b>, <b>P2 ON</b>, <b>AUTO</b>. A missed call from the farmer's phone also means "I'm awake".</div>
    </div>
  </div>
</section>

<!-- ============ ANALYTICS ============ -->
<section class="page" id="p-analytics">
  <div class="card"><h2>Night graph</h2><canvas id="night" height="320"></canvas>
    <div class="legend"><span><i style="background:#e8eef9"></i>Danger score</span><span><i style="background:var(--violet)"></i>Predicted (1 h)</span><span><i style="background:var(--blue)"></i>Water top °C</span><span><i style="background:#334155;height:8px"></i>Dark</span><span><i style="background:var(--green);height:6px"></i>Pump on</span><span><i style="background:var(--red);height:6px"></i>Pump failed</span></div>
    <div class="row noprint" style="margin-top:10px"><button class="btn" id="dlCsv">Download CSV</button><label class="btn" style="color:var(--ink)">Load CSV file<input type="file" id="loadCsv" accept=".csv" style="display:none"></label><button class="btn" id="printBtn">Print / save PDF</button><span class="note" id="replayNote"></span></div>
  </div>
  <div class="grid g3" style="margin-top:12px" id="stats"></div>
  <div class="card" style="margin-top:12px"><h2>Night reports (stored in the house unit's flash)</h2><div id="nights" class="note">No finished nights yet.</div></div>
</section>

<!-- ============ FARMER (KANNADA) ============ -->
<section class="page" id="p-farmer">
  <div class="farmer" id="farmerBox"><div class="big" id="fBig">–</div><div class="say" id="fSay"></div><div class="sub" id="fSub" style="color:#0b1220aa"></div>
    <div><button class="btn" id="fSilence" style="background:#0b1220;color:#fff;font-size:20px;padding:14px 22px;display:none">ಅಲಾರಂ ನಿಲ್ಲಿಸಿ / Silence</button></div></div>
</section>

<!-- ============ MANY PONDS ============ -->
<section class="page" id="p-ponds">
  <div class="card"><h2>Fisheries department / insurer view</h2>
    <div class="row" id="pondSummary"></div>
    <div class="note" style="margin-top:6px">Pond 1 is the live pond. The others are <b>simulated demo data</b> to show how one screen watches a whole district.</div></div>
  <div class="grid g3" style="margin-top:12px" id="pondGrid"></div>
</section>
</main>

<div id="alarm"><h2 id="aTitle">OXYGEN DANGER</h2><p id="aText"></p><p id="aKn" style="font-size:22px"></p>
  <button class="btn" id="aSilence" style="background:#fff;color:#7f1d1d;font-size:22px;padding:14px 26px">Silence / ಅಲಾರಂ ನಿಲ್ಲಿಸಿ</button>
  <button class="btn" id="aHide" style="background:none;border-color:#fff8">Hide on this phone</button></div>
<div id="toast"></div>

<!-- =====================================================================
     ALGORITHM (same rules as firmware/pond_unit/danger_score.h + predictor.h)
     Tested by tools/test_web_algo.js
     ===================================================================== -->
<script id="algo">
const R = {DARK:1,PREDAWN:2,HOT:4,WARM:8,CLOUDY:16,LAYERS:32,LOWLVL:64,PHFALL:128,FAULT:256};
const isPredawn = m => m >= 120 && m < 360;
const isNight = m => m >= 18*60+30 || m < 360;
function computeScore(i){
  let s=0, r=0;
  if(i.dark){s+=2;r|=R.DARK}
  if(isPredawn(i.minuteOfDay)){s+=2;r|=R.PREDAWN}
  const have=i.topOk||i.bottomOk; let t=-100;
  if(i.topOk) t=i.waterTop; if(i.bottomOk && i.waterBottom>t) t=i.waterBottom;
  if(have){ if(t>30){s+=2;r|=R.HOT} else if(t>=28){s+=1;r|=R.WARM} }
  if(i.cloudyDay){s+=1;r|=R.CLOUDY}
  if(i.topOk&&i.bottomOk&&Math.abs(i.waterTop-i.waterBottom)>2){s+=1;r|=R.LAYERS}
  if(i.lowLevel){s+=1;r|=R.LOWLVL}
  if(i.phFalling){s+=1;r|=R.PHFALL}
  if(i.faultAtNight){s+=1;r|=R.FAULT}
  return {score:Math.min(s,10), reasons:r};
}
const levelFor = s => s>=7?2:s>=4?1:0;
class Trend{ constructor(n){this.n=n;this.v=[]} add(x){this.v.push(x);if(this.v.length>this.n)this.v.shift()} clear(){this.v=[]}
  last(){return this.v.length?this.v[this.v.length-1]:NaN}
  slope(){const p=this.v.map((y,x)=>[x,y]).filter(a=>!isNaN(a[1])); if(p.length<5)return NaN;
    let sx=0,sy=0,sxx=0,sxy=0;for(const[x,y]of p){sx+=x;sy+=y;sxx+=x*x;sxy+=x*y} const n=p.length,d=n*sxx-sx*sx; return d?(n*sxy-sx*sy)/d:NaN}
  project(ahead,limit){const now=this.last(),s=this.slope(); if(isNaN(now))return NaN; if(isNaN(s))return now; let d=s*ahead; d=Math.max(-limit,Math.min(limit,d)); return now+d}}
function predictIn60(p){
  const f=Object.assign({},p.now); f.minuteOfDay=(p.now.minuteOfDay+60)%1440;
  const day=f.minuteOfDay>=360&&f.minuteOfDay<1080;
  f.dark=isNight(f.minuteOfDay)||(p.now.dark&&!day);
  if(!isNaN(p.topIn60))f.waterTop=p.topIn60; if(!isNaN(p.botIn60))f.waterBottom=p.botIn60;
  if(!isNaN(p.phIn60)&&!isNaN(p.phEvening))f.phFalling=p.phIn60<p.phEvening-0.3;
  f.faultAtNight=p.now.faultAtNight&&isNight(f.minuteOfDay);
  return computeScore(f);
}
</script>

<script>
// ===================================================================
//  Labels
// ===================================================================
const REASONS=[[R.DARK,'Dark','ಕತ್ತಲು'],[R.PREDAWN,'2–6 am','ಬೆಳಗಿನ ಜಾವ'],[R.HOT,'Water >30°C','ಬಿಸಿ ನೀರು'],[R.WARM,'Water 28–30°C','ಬೆಚ್ಚಗಿನ ನೀರು'],
  [R.CLOUDY,'Cloudy day','ಮೋಡ ಕವಿದ ದಿನ'],[R.LAYERS,'Top–bottom gap >2°C','ಮೇಲೆ-ಕೆಳಗೆ ತಾಪ ವ್ಯತ್ಯಾಸ'],[R.LOWLVL,'Low water','ಕಡಿಮೆ ನೀರು'],[R.PHFALL,'pH falling','pH ಇಳಿಕೆ'],[R.FAULT,'Sensor broken at night','ಸೆನ್ಸರ್ ದೋಷ']];
const FAULTS={1:'Top probe',2:'Bottom probe',4:'BME280',8:'pH',16:'Water level',32:'Clock',64:'LoRa'};
const GSM=['Off','No reply','No SIM','Searching','Ready'];
const FL={PREAER:1,ACK:2,TEST:4,WEATHER:8,MANUAL:16,CLOUDY:32,FAKEFAIL:64,BOOTSAFE:128};
const LIMS={1:'Water too hot',2:'Water too cold',4:'pH too low',8:'pH too high',16:'Air too hot'};
const LV=[{en:'SAFE',kn:'ಸುರಕ್ಷಿತ',c:'#22c55e'},{en:'CAUTION',kn:'ಎಚ್ಚರಿಕೆ',c:'#f5b70a'},{en:'DANGER',kn:'ಅಪಾಯ',c:'#ef4444'}];
const $=id=>document.getElementById(id);
const hhmm=m=>String(Math.floor(m/60)%24).padStart(2,'0')+':'+String(m%60).padStart(2,'0');
const fmt=(v,d=1)=>v==null||isNaN(v)?'–':Number(v).toFixed(d);
function toast(t){const e=$('toast');e.textContent=t;e.style.display='block';clearTimeout(e._t);e._t=setTimeout(()=>e.style.display='none',2600)}

// ===================================================================
//  SIMULATOR - the same pond + house logic in JavaScript.
//  Used when no device is reachable, and for the "many ponds" view.
// ===================================================================
class Sim{
  constructor(o={}){this.o=Object.assign({hot:0,startMin:18*60,cloudy:true,lowAt:-1,failAt:-1,seed:1},o);this.limits={waterMax:32,waterMin:20,phMin:6.5,phMax:9,airMax:38};this.events=[];this.nights=[];this.night=1;this.reset(2,true)}
  rnd(){this.o.seed=(this.o.seed*16807)%2147483647;return(this.o.seed%1000)/1000-0.5}
  reset(mode=2,quiet){this.mode=mode;this.minute=this.o.startMin;this.total=0;this.level=0;this.lastChange=-1e9;this.pre=false;this.preSince=-1e9;
    this.tT=new Trend(30);this.tB=new Trend(30);this.tP=new Trend(30);this.press=[];this.m1=-1;this.m2=-1;this.mUntil=0;this.fake=false;this.testUntil=0;
    this.cf=-1;this.noFlow=0;this.fail=false;this.p1=false;this.p2=false;this.p1Ticks=0;this.phEve=NaN;this.limitBits=0;this.ack=false;this.seq=this.seq||0;
    this.hist=[];this.alarm=false;this.silenced=false;this.silencedAt=0;this.alarmSince=0;this.stats={points:0,max:0,maxPred:0,red:0,yellow:0,pump:0,fails:0,alarms:0,start:this.minute};
    this.lastCmd='';this.prev=null;if(!quiet)this.ev(0,'Demo night started (simulator)')}
  ev(sev,msg){this.events.unshift({t:hhmm(this.minute),sev,msg,at:Date.now()});if(this.events.length>60)this.events.pop();if(sev===2)this.stats.alarms++}
  values(m){const t=(m-18*60+1440)%1440,night=t<720,f=night?t/720:1,n=()=>this.rnd()*0.15,h=this.o.hot;
    let light=t<40?60-t*55/40:night?3:Math.min(80,3+(t-720)*2);
    const tTop=(night?32-2.3*f:29.5)+h+n(),tBot=night?tTop-(1+1.8*f):tTop-0.8;
    return{light:Math.round(light),tTop,tBot:tBot+n(),air:(night?29-4*f:27)+h,hum:80,pres:night?1009-3*f:1006,ph:(night?8.3-0.8*f:8.1)+n()/3,
      low:this.o.lowAt>=0&&t>=this.o.lowAt&&night}}
  tick(){
    this.minute=(this.minute+5)%1440;this.total+=5;const m=this.minute,v=this.values(m);this.v=v;this.seq++;
    if(m>=7*60+30&&m<7*60+35){this.finishNight();this.reset(this.mode);return}
    const cloudy=this.cf>=0?!!this.cf:this.o.cloudy;
    if(m>=18*60&&m<18*60+30)this.phEve=v.ph;
    this.tT.add(v.tTop);this.tB.add(v.tBot);this.tP.add(v.ph);
    const inp={dark:v.light<15,minuteOfDay:m,topOk:true,waterTop:v.tTop,bottomOk:true,waterBottom:v.tBot,cloudyDay:cloudy,lowLevel:v.low,phFalling:!isNaN(this.phEve)&&v.ph<this.phEve-0.3,faultAtNight:false};
    const sc=computeScore(inp),ahead=12,pr=predictIn60({now:inp,topIn60:this.tT.project(ahead,3),botIn60:this.tB.project(ahead,3),phIn60:this.tP.project(ahead,1),phEvening:this.phEve});
    this.sc=sc;this.pr=pr;const want=levelFor(sc.score),now=this.total;
    if(want>this.level){this.level=want;this.lastChange=now;this.ev(want===2?2:1,(want===2?'RED':'YELLOW')+' - score '+sc.score+' at '+hhmm(m))}
    else if(want<this.level&&now-this.lastChange>=20){this.level--;this.lastChange=now;this.ev(0,'Back to '+(this.level===1?'YELLOW':'GREEN')+' at '+hhmm(m))}
    if(levelFor(pr.score)===2&&this.level<2){if(!this.pre){this.ev(1,'Danger expected within 1 hour (predicted '+pr.score+') - pump 1 started early');this.ev(0,'Warning SMS sent to farmer')}this.pre=true;this.preSince=now}
    else if(this.pre&&(this.level===2||now-this.preSince>=20))this.pre=false;
    const autoFail=this.o.failAt>=0&&((m-18*60+1440)%1440)>=this.o.failAt&&((m-18*60+1440)%1440)<this.o.failAt+60;
    const flowOk=!(this.fake||autoFail);
    if(this.p1&&this.p1Ticks>=3){this.noFlow=flowOk?0:this.noFlow+1}else this.noFlow=0;
    const f=this.noFlow>=2;if(f&&!this.fail){this.ev(2,'AERATOR FAILED at '+hhmm(m));this.stats.fails++}if(!f&&this.fail)this.ev(0,'Aerator flow back');this.fail=f;
    if((this.m1>=0||this.m2>=0)&&now>=this.mUntil){this.m1=this.m2=-1;this.ev(0,'Manual time over - back to AUTO')}
    const a1=this.level>=1||this.pre||this.fail,a2=this.level===2||this.fail;
    this.p1=this.m1>=0?this.m1===1:a1;this.p2=this.m2>=0?this.m2===1:a2;this.p1Ticks=this.p1?this.p1Ticks+1:0;
    this.flow=this.p1&&flowOk?1.4+this.rnd()*0.2:0;
    const old=this.limitBits;const hi=(v_,mx,b,bit)=>{if(v_>mx)this.limitBits|=bit;else if(v_<mx-b)this.limitBits&=~bit},lo=(v_,mn,b,bit)=>{if(v_<mn)this.limitBits|=bit;else if(v_>mn+b)this.limitBits&=~bit};
    hi(v.tTop,this.limits.waterMax,.3,1);lo(v.tTop,this.limits.waterMin,.3,2);lo(v.ph,this.limits.phMin,.1,4);hi(v.ph,this.limits.phMax,.1,8);hi(v.air,this.limits.airMax,.5,16);
    if(this.limitBits&~old)this.ev(1,'Threshold crossed: '+Object.entries(LIMS).filter(([b])=>this.limitBits&b&~old).map(x=>x[1]).join(', '));
    const al=this.level===2||this.fail||Date.now()<this.testUntil;
    if(al&&!this.alarm){this.alarmSince=Date.now();this.ack=false;this.callAt=this.seq+12;this.ev(1,this.fail?'SMS sent: aerator failed':'SMS sent: oxygen danger '+sc.score+'/10')}
    if(al&&!this.ack&&!this.silenced&&this.callAt&&this.seq>=this.callAt){this.ev(1,'Calling farmer (no response yet)');this.callAt=this.seq+150}
    if(this.silenced&&(!al||Date.now()-this.silencedAt>600000))this.silenced=false;
    this.alarm=al;
    const bits=(this.p1?1:0)|(this.p2?2:0)|(this.fail?4:0)|(this.pre?8:0);
    this.hist.push([m,sc.score,pr.score,this.level,bits,+v.tTop.toFixed(1),+v.tBot.toFixed(1),v.light,+v.ph.toFixed(2),+v.air.toFixed(1)]);if(this.hist.length>720)this.hist.shift();
    const s=this.stats;s.points++;s.max=Math.max(s.max,sc.score);s.maxPred=Math.max(s.maxPred,pr.score);if(this.level===2)s.red+=5;else if(this.level===1)s.yellow+=5;if(this.p1||this.p2)s.pump+=5;s.end=m}
  finishNight(){const s=this.stats;if(s.points<3)return;this.nights.push({night:this.night++,start:hhmm(s.start),end:hhmm(s.end||s.start),points:s.points,maxScore:s.max,maxPred:s.maxPred,redMin:s.red,yellowMin:s.yellow,pumpMin:s.pump,fails:s.fails,alarms:s.alarms})}
  live(){if(!this.v)this.tick();const v=this.v,cloudy=this.cf>=0?!!this.cf:this.o.cloudy;
    const flags=(this.pre?1:0)|(this.ack?2:0)|(Date.now()<this.testUntil?4:0)|((this.m1>=0||this.m2>=0)?16:0)|(cloudy?32:0)|(this.fake?64:0);
    return{ok:1,have:1,age:400,noSignal:0,link:100,rssi:-62,snr:9.5,seq:this.seq,min:this.minute,score:this.sc.score,pred:this.pr.score,level:this.level,reasons:this.sc.reasons,faults:0,
      tTop:+v.tTop.toFixed(1),tBot:+v.tBot.toFixed(1),air:+v.air.toFixed(1),hum:v.hum,pres:+v.pres.toFixed(1),light:v.light,ph:+v.ph.toFixed(2),low:v.low?1:0,flow:+this.flow.toFixed(1),
      p1:this.p1?1:0,p2:this.p2?1:0,fail:this.fail?1:0,mode:this.mode,flags,limits:this.limitBits,gsm:4,csq:21,alarm:this.alarm?1:0,silenced:this.silenced?1:0,
      escalated:this.alarm&&!this.silenced&&Date.now()-this.alarmSince>300000?1:0,cmdPending:0,lastCmd:this.lastCmd,lastCmdOk:1,night:this.night,events:this.events.length}}
  cmd(c){c=c.toUpperCase();const[v,a,b]=c.split(',');this.lastCmd=c;
    if(v==='SILENCE'){if(this.alarm&&!this.silenced){this.silenced=true;this.silencedAt=Date.now();this.ack=true;this.ev(0,'Alarm silenced - farmer is awake')}return}
    if(v==='P1'||v==='P2'){const val=a==='ON'?1:a==='OFF'?0:-1;if(v==='P1')this.m1=val;else this.m2=val;this.mUntil=this.total+(+b||30);this.ev(0,v+' '+a+' for '+(+b||30)+' min (manual)')}
    else if(v==='AUTO'){this.m1=this.m2=-1;this.ev(0,'Pumps back to AUTO')}
    else if(v==='DEMO'||v==='MODE'){this.finishNight();this.reset(v==='DEMO'?2:(+a||0))}
    else if(v==='FAIL'){this.fake=!this.fake;this.ev(1,this.fake?'Fake pump failure ON':'Fake pump failure OFF')}
    else if(v==='TEST'){this.testUntil=Date.now()+30000;this.ev(1,'Test alarm for 30 s')}
    else if(v==='TESTSMS'){this.ev(0,'Test SMS sent (simulator)')}else if(v==='TESTCALL'){this.ev(0,'Test call (simulator)')}
    else if(v==='RESET'){this.fake=false;this.testUntil=0;this.silenced=false;this.ev(0,'Alarms reset')}
    else if(v==='CLOUDY'){this.cf=a==='1'?1:a==='0'?0:-1;this.ev(0,'Cloudy day: '+(a==='1'?'YES':a==='0'?'NO':'AUTO'))}
    else if(v==='HOUR'){this.minute=((+a||0)%24)*60;this.ev(0,'Clock -> '+hhmm(this.minute))}
    else if(v==='LIM'){const k={WATERMAX:'waterMax',WATERMIN:'waterMin',PHMIN:'phMin',PHMAX:'phMax',AIRMAX:'airMax'}[a];if(k){this.limits[k]=+b;this.ev(0,'Limit '+k+' = '+b)}}
    this.ev(0,'Pond confirmed: '+c)}
}

// ===================================================================
//  DATA SOURCES: device (house unit web server), USB (Web Serial), simulator
// ===================================================================
const S={kind:'sim',base:'',live:null,hist:[],events:[],nights:[],config:null,sim:new Sim(),usb:null,replay:null,lastLiveAt:0};
const qs=new URLSearchParams(location.search);
async function getJson(path,timeout=2500){const c=new AbortController();const t=setTimeout(()=>c.abort(),timeout);
  try{const r=await fetch(S.base+path,{signal:c.signal,cache:'no-store'});if(!r.ok)throw new Error(r.status);return path.endsWith('.csv')||path.includes('nights')?await r.text():await r.json()}finally{clearTimeout(t)}}
async function detect(){
  if(qs.get('sim')!==null)return useSim();
  const dev=qs.get('device');if(dev)S.base='http://'+dev;
  if(location.protocol.startsWith('http')||dev){try{await getJson('/api/live');S.kind='device';setSrc();loadDeviceExtras();return}catch(e){}}
  useSim();
}
function useSim(){S.kind='sim';S.base='';S.sim.tick();setSrc();toast('Simulator running a hot, cloudy night')}
function setSrc(){const n={device:'Pond device',usb:'USB',sim:'Simulator'}[S.kind];$('srcName').textContent=n;$('srcDot').style.background=S.kind==='sim'?'#a78bfa':'#22c55e'}
async function loadDeviceExtras(){try{S.hist=await getJson('/api/history',5000)}catch(e){}try{S.config=await getJson('/api/config');fillLimits(S.config.limits)}catch(e){}
  try{S.nights=parseCsv(await getJson('/api/nights'))}catch(e){}}

async function tick(){
  try{
    if(S.kind==='sim'){S.sim.tick();S.live=S.sim.live();S.hist=S.sim.hist;S.events=S.sim.events;S.nights=S.sim.nights}
    else if(S.kind==='device'){const l=await getJson('/api/live');pushPoint(l);S.live=l;
      if(!S._evAt||Date.now()-S._evAt>4000||l.events!==S._evN){S._evAt=Date.now();S._evN=l.events;getJson('/api/events').then(e=>{S.events=e;renderEvents()}).catch(()=>{})}
      if(!S._nAt||Date.now()-S._nAt>30000){S._nAt=Date.now();getJson('/api/nights').then(t=>{S.nights=parseCsv(t)}).catch(()=>{})}}
    S.lastLiveAt=Date.now();
  }catch(e){}
  render();
}
function pushPoint(l){if(!l.have)return;const last=S.hist[S.hist.length-1];if(last&&last[0]===l.min)return;
  S.hist.push([l.min,l.score,l.pred,l.level,(l.p1?1:0)|(l.p2?2:0)|(l.fail?4:0)|((l.flags&1)?8:0),l.tTop,l.tBot,l.light,l.ph,l.air]);if(S.hist.length>720)S.hist.shift()}

// ---- USB (Web Serial: Chrome / Edge on a laptop) ----
async function connectUsb(){
  if(!('serial'in navigator)){toast('USB needs Chrome or Edge on a laptop');return}
  try{const port=await navigator.serial.requestPort();await port.open({baudRate:115200});S.usb={port,writer:port.writable.getWriter()};S.kind='usb';S.hist=[];S.events=[];setSrc();
    const dec=new TextDecoderStream();port.readable.pipeTo(dec.writable);const rd=dec.readable.getReader();let buf='';
    while(true){const{value,done}=await rd.read();if(done)break;buf+=value;let i;while((i=buf.indexOf('\n'))>=0){const line=buf.slice(0,i).trim();buf=buf.slice(i+1);
      if(!line.startsWith('{'))continue;try{const j=JSON.parse(line);if(j.event){S.events.unshift({t:S.live?hhmm(S.live.min):'--:--',sev:/FAIL|RED|NO SIGNAL|danger/i.test(j.event)?2:/YELLOW|expected|Threshold|fault|turning/i.test(j.event)?1:0,msg:j.event});renderEvents()}
        else if(j.ok){pushPoint(j);S.live=j;S.lastLiveAt=Date.now();render()}}catch(e){}}}
  }catch(e){toast('USB: '+e.message)}
}
async function send(cmd){
  if(S.kind==='sim'){S.sim.cmd(cmd);tick();toast('Done (simulator): '+cmd);return true}
  if(S.kind==='usb'){const line=(cmd==='SILENCE'?'SILENCE':'CMD,'+cmd)+'\n';await S.usb.writer.write(new TextEncoder().encode(line));toast('Sent over USB: '+cmd);return true}
  const pin=$('pin').value||sessionStorage.getItem('pin')||'';
  const body=new URLSearchParams({c:cmd,pin});
  try{const r=await fetch(S.base+'/api/cmd',{method:'POST',body});const j=await r.json();if(!j.ok){toast(j.err||'Refused');return false}
    if(pin)sessionStorage.setItem('pin',pin);toast(cmd==='SILENCE'?'Silenced':'Sent to pond: '+cmd+' (waiting for ✓)');return true}catch(e){toast('House unit not reachable');return false}
}

// ===================================================================
//  RENDER
// ===================================================================
function gauge(score,level){const c=LV[level].c,a=Math.PI*1.5,start=Math.PI*0.75,end=start+a*score/10,R_=50,cx=60,cy=62;
  const pt=t=>[cx+R_*Math.cos(t),cy+R_*Math.sin(t)],[x0,y0]=pt(start),[x1,y1]=pt(start+a),[xe,ye]=pt(end);
  const arc=(x,y,big)=>`A${R_} ${R_} 0 ${big} 1 ${x} ${y}`;
  $('gauge').innerHTML=`<path d="M${x0} ${y0}${arc(x1,y1,1)}" stroke="#243150" stroke-width="12" fill="none" stroke-linecap="round"/>`+
   (score>0?`<path d="M${x0} ${y0}${arc(xe,ye,(end-start)>Math.PI?1:0)}" stroke="${c}" stroke-width="12" fill="none" stroke-linecap="round"/>`:'')+
   `<text x="60" y="66" text-anchor="middle" font-size="34" font-weight="800" fill="#e8eef9">${score}</text><text x="60" y="86" text-anchor="middle" font-size="11" fill="#93a3bf">out of 10</text>`}
function tile(k,v,u,h){return`<div class="tile"><span class="h ${h}"></span><div class="k">${k}</div><div class="v">${v} <span class="u">${u}</span></div></div>`}
function render(){
  const l=S.live;if(!l)return;
  const age=S.kind==='device'||S.kind==='usb'?Math.round((l.age||0)/1000):0;
  $('srcInfo').textContent=l.noSignal?'· NO SIGNAL from pond':(l.have?`· ${hhmm(l.min)} · link ${l.link}%`:'· waiting for pond…');
  if(!l.have){$('lvlText').textContent='Waiting';$('lvlSub').textContent='No data from the pond unit yet.';return}
  const lv=LV[l.level];gauge(l.score,l.level);
  $('lvlText').textContent=(l.fail?'PUMP FAILED':lv.en);$('lvlText').style.color=l.fail?'#ef4444':lv.c;
  $('lvlSub').textContent=`Pond time ${hhmm(l.min)} · ${['Live','Fast clock','Demo night'][l.mode]} mode`+(l.noSignal?' · NO SIGNAL':'');
  $('why').innerHTML=REASONS.filter(r=>l.reasons&r[0]).map(r=>`<span class="chip">${r[1]}</span>`).join('')||'<span class="chip">No risk factors</span>';
  const pl=levelFor(l.pred);$('predN').textContent=l.pred;$('predN').style.color=LV[pl].c;
  $('predText').textContent=pl===2?'RED expected in 1 hour':pl===1?'Yellow expected in 1 hour':'Safe for the next hour';
  $('predSub').textContent=(l.flags&FL.PREAER)?'Pump 1 started early (pre-aeration)':(pl>l.level?'Getting worse':'');
  $('predBar').style.width=l.pred*10+'%';$('predBar').style.background=LV[pl].c;
  const ps=(on,el,fail)=>{el.textContent=fail?'FAILED':on?'ON':'OFF';el.className='s '+(fail?'on-r':on?'on-g':'off')};
  ps(l.p1,$('p1s'),l.fail);ps(l.p2,$('p2s'),false);$('flowS').textContent=fmt(l.flow)+' L/m';
  $('pumpNote').textContent=(l.flags&FL.MANUAL?'MANUAL control active (returns to auto by itself). ':'Automatic. ')+(l.fail?'No water flow while pump 1 is ON → backup pump 2 started.':'');
  const F=b=>l.faults&b?'bad':'',isNum=v=>v!=null&&!isNaN(v);
  $('tiles').innerHTML=tile('Water top',fmt(l.tTop),'°C',F(1))+tile('Water bottom',fmt(l.tBot),'°C',F(2))+tile('Top–bottom gap',isNum(l.tTop)&&isNum(l.tBot)?fmt(Math.abs(l.tTop-l.tBot)):'–','°C','')+
    tile('Air temp',fmt(l.air),'°C',F(4))+tile('Humidity',l.hum??'–','%',F(4))+tile('Pressure',fmt(l.pres,0),'hPa',F(4))+tile('Light',l.light,'%','')+tile('pH',fmt(l.ph,2),'',F(8))+
    tile('Water level',l.low?'LOW':'OK','',l.low?'bad':'')+tile('Radio link',l.link+'%',`${l.rssi} dBm`,l.noSignal?'bad':'')+
    tile('SMS / calls',GSM[l.gsm??0],(l.gsm===4&&l.csq<99)?`signal ${l.csq}/31`:'',l.gsm===4?'':l.gsm>0?'bad':'na');
  drawSpark();renderControl();renderAlertsPage();renderFarmer();renderAlarm();
  if($('p-alerts').classList.contains('on'))renderEvents();
  if($('p-analytics').classList.contains('on'))renderAnalytics();
}
function renderControl(){const l=S.live;$('cMode').textContent=(l.flags&FL.MANUAL)?'MANUAL (timed)':'AUTO';
  $('cLast').textContent=l.lastCmd?(l.lastCmd+(l.cmdPending?' … waiting':l.lastCmdOk?' ✓ confirmed':' ✗ not confirmed')):'–'}

// ---- Alerts page ----
function fillLimits(L){if(!L)return;$('lWaterMax').value=L.waterMax;$('lWaterMin').value=L.waterMin;$('lPhMin').value=L.phMin;$('lPhMax').value=L.phMax;$('lAirMax').value=L.airMax}
function renderAlertsPage(){const l=S.live;$('limNow').innerHTML=Object.entries(LIMS).filter(([b])=>l.limits&b).map(x=>`<span class="chip" style="border-color:#ef4444">⚠ ${x[1]}</span>`).join('');
  const items=[];let risk=0;
  if(l.flags&FL.WEATHER){risk+=2;items.push('Air pressure is falling fast: clouds or rain likely. Expect less oxygen tonight.')}
  if(l.flags&FL.CLOUDY){risk+=1;items.push('Today was cloudy: algae made less oxygen. Night will be harder.')}
  if(l.tTop>30){risk+=1;items.push('Water is hot (>30°C): it holds less oxygen.')}
  if(levelFor(l.pred)===2){risk+=2;items.push('The trend says danger within the next hour.')}
  if(l.fail)items.push('An aerator has failed. Fix or replace it now.');
  const lvl=risk>=4?2:risk>=2?1:0,steps=[['Check both aerators work before 8 pm','Keep a spare pump and cable ready','Reduce or skip evening feeding','Keep your phone/house alarm on tonight'],
    ['Check aerators before night','Feed less in the evening'],['Normal night expected. No extra steps.']][2-lvl];
  $('advice').innerHTML=`<div style="font-size:20px;font-weight:700;color:${LV[lvl].c}">Tonight's risk: ${['LOW','MEDIUM','HIGH'][lvl]}</div>`+
    (items.length?'<ul style="margin:8px 0;padding-left:18px">'+items.map(i=>`<li>${i}</li>`).join('')+'</ul>':'')+'<b>What to do</b><ul style="margin:6px 0;padding-left:18px">'+steps.map(s=>`<li>${s}</li>`).join('')+'</ul>'+
    '<div class="note">Works offline: uses the pond\'s own light, pressure and temperature trends.</div>'}
function renderEvents(){const e=S.events||[];$('events').innerHTML=e.length?e.slice(0,40).map(x=>`<div class="ev sev${x.sev}"><span class="t">${x.t}</span><span class="m">${x.msg}</span></div>`).join(''):'No alerts yet.'}
async function internetForecast(){
  $('wx').textContent='Fetching forecast…';
  try{const lat=localStorage.getItem('lat')||'12.30',lon=localStorage.getItem('lon')||'76.64';
    const r=await fetch(`https://api.open-meteo.com/v1/forecast?latitude=${lat}&longitude=${lon}&hourly=temperature_2m,cloud_cover,wind_speed_10m,precipitation_probability&forecast_days=2&timezone=auto`);
    const j=await r.json(),h=j.hourly,now=new Date(),day=now.toISOString().slice(0,10);
    const pick=(from,to)=>h.time.map((t,i)=>[t,i]).filter(([t])=>t>=from&&t<to).map(x=>x[1]);
    const dayI=pick(day+'T06',day+'T18'),nightI=pick(day+'T18',new Date(now.getTime()+864e5).toISOString().slice(0,10)+'T06');
    const avg=(a,k)=>a.length?a.reduce((s,i)=>s+h[k][i],0)/a.length:NaN,max=(a,k)=>Math.max(...a.map(i=>h[k][i]));
    const cloud=avg(dayI,'cloud_cover'),tmax=max(dayI,'temperature_2m'),wind=avg(nightI,'wind_speed_10m'),rain=max(nightI.concat(dayI),'precipitation_probability');
    let pts=0;const why=[];if(cloud>70){pts+=2;why.push(`cloudy day (${cloud.toFixed(0)}% cloud)`)}if(tmax>33){pts+=1;why.push(`hot (${tmax.toFixed(0)}°C)`)}if(wind<5){pts+=1;why.push(`still night air (${wind.toFixed(1)} km/h)`)}if(rain>60){pts+=1;why.push(`rain likely (${rain}%)`)}
    const lv=pts>=4?'HIGH':pts>=2?'MEDIUM':'LOW';$('wx').innerHTML=`<b>Internet forecast (Open-Meteo):</b> tonight's risk <b>${lv}</b>${why.length?' — '+why.join(', '):''}.`+
      (pts>=2?` <button class="btn" id="wxCloudy" style="padding:4px 8px">Tell pond: cloudy day</button>`:'');
    if(pts>=2)$('wxCloudy').onclick=()=>send('CLOUDY,1');
  }catch(e){$('wx').textContent='No internet right now. That is fine: the offline forecast from air pressure and light is already active.'}
}

// ---- Charts ----
function setupCanvas(cv){const r=window.devicePixelRatio||1,w=cv.clientWidth,h=+cv.getAttribute('height');cv.width=w*r;cv.height=h*r;cv.style.height=h+'px';const c=cv.getContext('2d');c.scale(r,r);return[c,w,h]}
function unwrap(hist){let off=0,prev=null;return hist.map(p=>{let m=p[0]+off;if(prev!=null&&m<prev-600){off+=1440;m+=1440}prev=m;return m})}
function drawSpark(){const cv=$('spark');const[c,w,h]=setupCanvas(cv);const d=S.hist.slice(-60);if(d.length<2){c.fillStyle='#93a3bf';c.fillText('Collecting data…',10,20);return}
  const X=i=>8+i*(w-16)/(d.length-1),Y=v=>h-8-v*(h-16)/10;
  [[0,3,'#22c55e14'],[3,6,'#f5b70a14'],[6,10,'#ef444418']].forEach(([a,b,col])=>{c.fillStyle=col;c.fillRect(0,Y(b),w,Y(a)-Y(b))});
  c.strokeStyle='#a78bfa';c.setLineDash([4,4]);c.beginPath();d.forEach((p,i)=>i?c.lineTo(X(i),Y(p[2])):c.moveTo(X(i),Y(p[2])));c.stroke();c.setLineDash([]);
  c.strokeStyle='#e8eef9';c.lineWidth=2;c.beginPath();d.forEach((p,i)=>i?c.lineTo(X(i),Y(p[1])):c.moveTo(X(i),Y(p[1])));c.stroke()}
function drawNight(hist){
  const cv=$('night');const[c,w,h]=setupCanvas(cv);c.font='11px system-ui';
  if(hist.length<2){c.fillStyle='#93a3bf';c.fillText('Not enough data yet. Start the demo night from the Control page.',12,24);return}
  const xs=unwrap(hist),x0=xs[0],x1=Math.max(xs[xs.length-1],x0+60),L=34,Rr=40,T=12,B=40,pw=w-L-Rr,ph=h-T-B;
  const X=m=>L+(m-x0)/(x1-x0)*pw,Y=v=>T+ph-v/10*ph;
  const temps=hist.map(p=>p[5]).filter(v=>v!=null&&!isNaN(v));const tmin=Math.floor(Math.min(...temps,26)-1),tmax=Math.ceil(Math.max(...temps,30)+1),YT=v=>T+ph-(v-tmin)/(tmax-tmin)*ph;
  hist.forEach((p,i)=>{if(p[7]<15&&i<hist.length-1){c.fillStyle='#1e293b';c.fillRect(X(xs[i]),T,X(xs[i+1])-X(xs[i])+0.5,ph)}});
  [[0,3,'#22c55e16'],[3,6,'#f5b70a16'],[6,10,'#ef444420']].forEach(([a,b,col])=>{c.fillStyle=col;c.fillRect(L,Y(b),pw,Y(a)-Y(b))});
  c.strokeStyle='#243150';c.fillStyle='#93a3bf';c.lineWidth=1;
  for(let v=0;v<=10;v+=2){c.beginPath();c.moveTo(L,Y(v));c.lineTo(L+pw,Y(v));c.stroke();c.fillText(v,L-18,Y(v)+4)}
  c.textAlign='left';for(let t=tmin;t<=tmax;t+=Math.max(1,Math.round((tmax-tmin)/5)))c.fillText(t+'°',L+pw+6,YT(t)+4);
  c.textAlign='center';const step=(x1-x0)>360?120:60;for(let m=Math.ceil(x0/step)*step;m<=x1;m+=step)c.fillText(hhmm(m%1440),X(m),T+ph+14);c.textAlign='left';
  hist.forEach((p,i)=>{if(i===hist.length-1)return;const xa=X(xs[i]),xb=X(xs[i+1]);if(p[4]&3){c.fillStyle='#22c55e';c.fillRect(xa,T+ph+22,xb-xa+0.5,6)}if(p[4]&4){c.fillStyle='#ef4444';c.fillRect(xa,T+ph+30,xb-xa+0.5,6)}});
  const line=(k,col,yf,dash,wd)=>{c.strokeStyle=col;c.lineWidth=wd;c.setLineDash(dash);c.beginPath();let st=false;hist.forEach((p,i)=>{const v=p[k];if(v==null||isNaN(v)){st=false;return}st?c.lineTo(X(xs[i]),yf(v)):c.moveTo(X(xs[i]),yf(v));st=true});c.stroke();c.setLineDash([])};
  line(5,'#38bdf8',YT,[],1.5);line(2,'#a78bfa',Y,[5,4],1.5);line(1,'#e8eef9',Y,[],2.5);
}
function renderAnalytics(){
  const hist=S.replay||S.hist;drawNight(hist);
  const xs=unwrap(hist),dm=i=>i?Math.min(30,xs[i]-xs[i-1]):0;let red=0,pump=0,yel=0;hist.forEach((p,i)=>{const d=dm(i);if(p[3]===2)red+=d;else if(p[3]===1)yel+=d;if(p[4]&3)pump+=d});
  const mx=Math.max(0,...hist.map(p=>p[1])),fails=hist.filter((p,i)=>(p[4]&4)&&!(i&&hist[i-1][4]&4)).length;
  const st=(k,v,u)=>`<div class="tile"><div class="k">${k}</div><div class="v">${v} <span class="u">${u}</span></div></div>`;
  $('stats').innerHTML=st('Highest score',mx,'/10')+st('Minutes in RED',red,'min')+st('Minutes in YELLOW',yel,'min')+st('Pump running',pump,'min')+st('Pump failures',fails,'')+st('Data points',hist.length,'');
  const n=S.nights||[];$('nights').innerHTML=n.length?'<table><tr><th>Night</th><th>From</th><th>To</th><th>Max score</th><th>Red min</th><th>Yellow min</th><th>Pump min</th><th>Fails</th><th>Alarms</th>'+(S.kind==='device'?'<th></th>':'')+'</tr>'+
    n.slice().reverse().map(r=>`<tr><td>${r.night}</td><td>${r.start}</td><td>${r.end}</td><td>${r.maxScore}</td><td>${r.redMin}</td><td>${r.yellowMin}</td><td>${r.pumpMin}</td><td>${r.fails}</td><td>${r.alarms}</td>`+(S.kind==='device'?`<td><a style="color:#38bdf8" href="${S.base}/log.csv?n=${r.night}">CSV</a></td>`:'')+'</tr>').join('')+'</table>':'No finished nights yet.';
  $('replayNote').textContent=S.replay?'Showing a loaded CSV file. ':'';
}
function parseCsv(t){const rows=t.trim().split(/\r?\n/);if(rows.length<2)return[];const hd=rows[0].split(',');return rows.slice(1).filter(Boolean).map(r=>{const v=r.split(',');const o={};hd.forEach((k,i)=>o[k]=isNaN(+v[i])||v[i]===''?v[i]:+v[i]);return o})}
function histToCsv(hist){return'time,score,pred,level,tTop,tBot,air,light,ph,p1,p2,fail,preaer\n'+hist.map(p=>[hhmm(p[0]),p[1],p[2],p[3],p[5],p[6],p[9],p[7],p[8],p[4]&1?1:0,p[4]&2?1:0,p[4]&4?1:0,p[4]&8?1:0].join(',')).join('\n')}
function csvToHist(t){return parseCsv(t).map(o=>{const[h,m]=String(o.time).split(':').map(Number);return[h*60+m,+o.score,+(o.pred??o.score),+o.level,(o.p1?1:0)|(o.p2?2:0)|(o.fail?4:0)|(o.preaer?8:0),o.tTop===''?null:+o.tTop,o.tBot===''?null:+o.tBot,+o.light,o.ph===''?null:+o.ph,o.air===''?null:+o.air]})}

// ---- Farmer (Kannada) ----
function renderFarmer(){const l=S.live,b=$('farmerBox');let col,big,say,sub;
  if(l.noSignal){col='#64748b';big='ಸಿಗ್ನಲ್ ಇಲ್ಲ';say='ಕೊಳದಿಂದ ಸಿಗ್ನಲ್ ಬರುತ್ತಿಲ್ಲ. ಕೊಳವನ್ನು ಪರಿಶೀಲಿಸಿ.';sub='No signal from the pond. Check the pond unit.'}
  else if(l.fail){col='#ef4444';big='ಏರೇಟರ್ ಕೆಟ್ಟಿದೆ!';say='ತಕ್ಷಣ ಕೊಳಕ್ಕೆ ಹೋಗಿ. ಬ್ಯಾಕಪ್ ಪಂಪ್ ಆನ್ ಆಗಿದೆ.';sub='Aerator failed! Go to the pond now. Backup pump is ON.'}
  else if(l.level===2){col='#ef4444';big='ಅಪಾಯ!';say='ಆಮ್ಲಜನಕ ಕಡಿಮೆ. ಎರಡೂ ಏರೇಟರ್ ಆನ್. ತಕ್ಷಣ ಕೊಳಕ್ಕೆ ಹೋಗಿ.';sub='Oxygen danger. Both aerators ON. Go to the pond now.'}
  else if(l.level===1){col='#f5b70a';big='ಎಚ್ಚರಿಕೆ';say='ಆಮ್ಲಜನಕ ಕಡಿಮೆಯಾಗುತ್ತಿದೆ. ಏರೇಟರ್ 1 ಆನ್ ಆಗಿದೆ.';sub='Oxygen is dropping. Aerator 1 is ON.'}
  else{col='#22c55e';big='ಸುರಕ್ಷಿತ';say='ಕೊಳ ಸುರಕ್ಷಿತವಾಗಿದೆ. ಏನೂ ಮಾಡಬೇಕಿಲ್ಲ.';sub='Pond is safe. Nothing to do.'}
  if(levelFor(l.pred)===2&&l.level<2&&!l.fail&&!l.noSignal)say+=' 1 ಗಂಟೆಯಲ್ಲಿ ಅಪಾಯ ಬರಬಹುದು.';
  b.style.background=col;b.style.color='#0b1220';$('fBig').textContent=big;$('fSay').textContent=say;$('fSub').textContent=sub+' · '+hhmm(l.min);
  $('fSilence').style.display=l.alarm&&!l.silenced?'inline-block':'none'}

// ---- Alarm overlay + phone siren ----
let audio=null,sirenOn=false,hiddenUntil=0;
function siren(on){if(!audio)return;if(on&&!sirenOn){sirenOn=true;const o=audio.createOscillator(),g=audio.createGain(),lfo=audio.createOscillator(),lg=audio.createGain();
  o.type='sawtooth';o.frequency.value=800;lfo.frequency.value=2;lg.gain.value=350;lfo.connect(lg);lg.connect(o.frequency);g.gain.value=0.25;o.connect(g);g.connect(audio.destination);o.start();lfo.start();siren.nodes=[o,lfo]}
  if(!on&&sirenOn){sirenOn=false;siren.nodes.forEach(n=>n.stop())}}
function renderAlarm(){const l=S.live,show=l.alarm&&!l.silenced&&Date.now()>hiddenUntil;$('alarm').classList.toggle('show',!!show);
  if(show){$('aTitle').textContent=l.fail?'AERATOR FAILED':(l.flags&FL.TEST)?'TEST ALARM':'OXYGEN DANGER';
    $('aText').textContent=l.fail?'Pump is ON but no water is flowing. Backup pump started. Go to the pond now.':`Danger score ${l.score}/10 at ${hhmm(l.min)}. Both aerators are ON.`+(l.gsm===4?' SMS sent; the farmer gets a call if nobody silences.':'')+(l.escalated?' Nobody has responded for 5 minutes!':'');
    $('aKn').textContent=l.fail?'ಏರೇಟರ್ ಕೆಟ್ಟಿದೆ! ತಕ್ಷಣ ಕೊಳಕ್ಕೆ ಹೋಗಿ.':'ಆಮ್ಲಜನಕ ಅಪಾಯ! ತಕ್ಷಣ ಕೊಳಕ್ಕೆ ಹೋಗಿ.';if(navigator.vibrate)navigator.vibrate([400,200,400])}
  siren(!!show&&!!audio)}

// ---- Many ponds (simulated district) ----
const district=[['Pond 1 · live',null],['Mandya-02',new Sim({hot:-1.5,startMin:18*60,cloudy:false,seed:3})],['Mysuru-07',new Sim({hot:.5,startMin:19*60,seed:5})],
  ['Hassan-04',new Sim({hot:-3,cloudy:false,seed:7})],['Udupi-11',new Sim({hot:1,startMin:20*60,failAt:500,seed:11})],['Tumakuru-03',new Sim({hot:-2,seed:13})],
  ['Shivamogga-09',new Sim({hot:0,startMin:21*60,lowAt:300,seed:17})],['Raichur-05',new Sim({hot:1.5,startMin:22*60,seed:19})]];
district.forEach(([n,s],i)=>{if(s)for(let k=0;k<50+i*9;k++)s.tick()});
function renderPonds(){let cnt=[0,0,0],fails=0;const cards=district.map(([name,sim])=>{let l;if(sim){sim.tick();l=sim.live()}else l=S.live;if(!l||!l.have)return'';
  cnt[l.level]++;if(l.fail)fails++;const lv=LV[l.level],last=(sim?sim.events:S.events)[0];
  return`<div class="pondcard" style="border-color:${l.fail||l.level===2?'#ef4444':'#243150'}"><div class="row" style="justify-content:space-between"><span class="nm">${name}</span><span class="badge" style="background:${l.fail?'#ef4444':lv.c}">${l.fail?'PUMP FAIL':lv.en}</span></div>
    <div class="sub" style="margin-top:6px">Score <b>${l.score}</b> · next hour <b>${l.pred}</b> · water ${fmt(l.tTop)}°C</div><div class="sub">Pumps ${l.p1?'1':'–'}${l.p2?'2':'–'} · ${hhmm(l.min)}</div>
    <div class="note" style="margin-top:4px">${last?last.msg:''}</div></div>`}).join('');
  $('pondGrid').innerHTML=cards;$('pondSummary').innerHTML=`<span class="chip">Ponds: <b>${district.length}</b></span><span class="chip" style="color:#22c55e">Safe ${cnt[0]}</span><span class="chip" style="color:#f5b70a">Caution ${cnt[1]}</span><span class="chip" style="color:#ef4444">Danger ${cnt[2]}</span><span class="chip" style="color:#ef4444">Pump failures ${fails}</span>`}

// ===================================================================
//  WIRING UP
// ===================================================================
document.querySelectorAll('#tabs button').forEach(b=>b.onclick=()=>{document.querySelectorAll('#tabs button').forEach(x=>x.classList.toggle('on',x===b));
  document.querySelectorAll('.page').forEach(p=>p.classList.toggle('on',p.id==='p-'+b.dataset.p));if(b.dataset.p==='analytics')renderAnalytics();if(b.dataset.p==='ponds')renderPonds();if(b.dataset.p==='alerts')renderEvents()});
document.querySelectorAll('[data-cmd]').forEach(b=>b.onclick=async()=>{let c=b.dataset.cmd;
  if(/^P[12],/.test(c)){if(c.endsWith('OFF')&&S.live&&S.live.level===2&&!confirm('The pond is in DANGER. Really switch this pump OFF?'))return;c+=','+$('dur').value}
  await send(c)});
$('limSave').onclick=async()=>{const m={WATERMAX:'lWaterMax',WATERMIN:'lWaterMin',PHMIN:'lPhMin',PHMAX:'lPhMax',AIRMAX:'lAirMax'};
  for(const[k,id]of Object.entries(m)){const v=$(id).value;if(v!=='')await send(`LIM,${k},${v}`)}};
$('wxBtn').onclick=internetForecast;
$('aSilence').onclick=$('fSilence').onclick=()=>send('SILENCE');
$('aHide').onclick=()=>{hiddenUntil=Date.now()+60000;renderAlarm()};
$('soundBtn').onclick=()=>{if(!audio){audio=new(window.AudioContext||window.webkitAudioContext)();$('soundBtn').textContent='🔔 Sound on';toast('Phone will sound the siren on alarm')}
  else{siren(false);audio.close();audio=null;$('soundBtn').textContent='🔇 Sound off'}};
$('srcBtn').onclick=()=>{const c=prompt('Data source:\n1 = Pond device (house unit WiFi)\n2 = USB cable (Chrome/Edge)\n3 = Simulator','1');
  if(c==='2')connectUsb();else if(c==='3'){S.kind='sim';S.hist=S.sim.hist;setSrc();tick()}else if(c==='1'){const ip=prompt('House unit address','192.168.4.1');S.base=location.host===ip?'':'http://'+ip;S.kind='device';S.hist=[];setSrc();loadDeviceExtras();tick()}};
$('dlCsv').onclick=()=>{if(S.kind==='device'&&!S.replay){location.href=S.base+'/log.csv';return}const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([histToCsv(S.replay||S.hist)],{type:'text/csv'}));a.download='pond_night.csv';a.click()};
$('loadCsv').onchange=e=>{const f=e.target.files[0];if(!f)return;f.text().then(t=>{S.replay=csvToHist(t);renderAnalytics();toast('Loaded '+S.replay.length+' points')})};
$('printBtn').onclick=()=>{document.querySelector('[data-p=analytics]').click();setTimeout(()=>print(),300)};
fillLimits(S.sim.limits);
detect().then(()=>{tick();setInterval(tick,2000);setInterval(()=>{if($('p-ponds').classList.contains('on'))renderPonds()},2000);
  setInterval(()=>{if(S.kind==='device')getJson('/api/history',5000).then(h=>{if(Array.isArray(h)&&h.length)S.hist=h}).catch(()=>{})},60000)});
window.addEventListener('resize',()=>render());
</script>
</body>
</html>
)PONDHTML";

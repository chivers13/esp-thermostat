#pragma once

// Три страницы: у основного блока — основная, у блока реле — статус,
// у дополнительного датчика — температура, коррекция и Wi-Fi.

#if ROLE == ROLE_SENSOR

static const char INDEX_HTML[] PROGMEM = R"=====(
<!doctype html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<meta name="theme-color" content="#0e1116">
<title>Термостат</title>
<style>
:root{--bg:#0e1116;--card:#171d25;--line:#252e3a;--txt:#e8eef6;--mut:#8795a6;
--acc:#ff8a3d;--ok:#3ad39a;--err:#ff5f5f;--blue:#5aa9ff}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;min-height:100%}
body{background:radial-gradient(130% 70% at 50% 0,#1d2836 0,#0e1116 62%);color:var(--txt);
font:16px/1.45 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Arial,sans-serif;
display:flex;justify-content:center;align-items:flex-start;padding:14px}
.card{width:100%;max-width:430px;background:linear-gradient(180deg,#1a212b,#151a21);
border:1px solid var(--line);border-radius:22px;padding:16px 18px 12px;
box-shadow:0 24px 50px rgba(0,0,0,.45)}
header{display:flex;justify-content:space-between;align-items:center;margin-bottom:6px}
.title{font-size:13px;letter-spacing:.14em;text-transform:uppercase;color:var(--mut)}
.pill{font-size:12px;font-weight:600;letter-spacing:.06em;padding:5px 11px;border-radius:99px;
background:#243040;color:#9fb0c4}
body.s-hot .pill{background:rgba(255,138,61,.16);color:var(--acc)}
body.s-idle .pill{background:rgba(90,169,255,.14);color:var(--blue)}
body.s-off .pill{background:#243040;color:#8795a6}
body.s-err .pill{background:rgba(255,95,95,.16);color:var(--err)}
.now{font-size:66px;line-height:1.02;font-weight:600;letter-spacing:-.03em;margin-top:10px}
.now span{font-size:24px;font-weight:400;color:var(--mut);margin-left:4px}
.hint{color:var(--mut);font-size:13px;margin-bottom:16px}
.setter{display:flex;align-items:center;justify-content:space-between;gap:10px;
background:#12171e;border:1px solid var(--line);border-radius:16px;padding:10px 12px}
.round{width:52px;height:52px;border-radius:50%;border:1px solid var(--line);background:#1e2732;
color:var(--txt);font-size:26px;line-height:1;cursor:pointer;transition:.15s}
.round:active{background:#2b3746;transform:scale(.95)}
.target{text-align:center;flex:1}
.target b{font-size:30px;font-weight:600}
.target span{color:var(--mut);font-size:16px;margin-left:2px}
.target em{display:block;font-style:normal;font-size:11px;letter-spacing:.14em;
text-transform:uppercase;color:var(--mut);margin-top:-2px}
input[type=range]{-webkit-appearance:none;appearance:none;width:100%;height:34px;background:transparent;margin:6px 0 2px}
input[type=range]::-webkit-slider-runnable-track{height:8px;border-radius:99px;background:#2a3442}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:26px;height:26px;border-radius:50%;
background:var(--acc);margin-top:-9px;box-shadow:0 2px 10px rgba(255,138,61,.45);border:0}
input[type=range]::-moz-range-track{height:8px;border-radius:99px;background:#2a3442}
input[type=range]::-moz-range-thumb{width:26px;height:26px;border:0;border-radius:50%;background:var(--acc)}
.modes{display:flex;gap:8px;margin:6px 0 4px}
.tab{flex:1;padding:11px 8px;border-radius:12px;border:1px solid var(--line);background:#1a222c;
color:var(--mut);font-size:14px;font-weight:500;cursor:pointer}
.tab.active{background:rgba(255,138,61,.15);border-color:rgba(255,138,61,.5);color:var(--acc)}
.ovrsel{display:none;gap:6px;margin:8px 0 2px}
.ovrsel.show{display:flex}
.chip{flex:1;padding:8px 4px;border-radius:10px;border:1px solid var(--line);background:#1a222c;
color:var(--mut);font-size:12.5px;cursor:pointer;white-space:nowrap;font-family:inherit}
.chip.active{background:rgba(90,169,255,.15);border-color:rgba(90,169,255,.5);color:var(--blue)}
.ovrbar{display:none;align-items:center;justify-content:space-between;gap:8px;margin:8px 0 0;
background:rgba(90,169,255,.1);border:1px solid rgba(90,169,255,.3);border-radius:12px;
padding:8px 10px;font-size:12.5px;color:#9fc7ff}
.ovrbar.show{display:flex}
.ovrbar span{flex:1}
.ovrbar button{background:none;border:0;color:#9fc7ff;text-decoration:underline;
font-size:12.5px;cursor:pointer;padding:0;font-family:inherit}
.winbar{display:none;align-items:center;justify-content:space-between;gap:8px;margin:8px 0 0;
background:rgba(255,138,61,.12);border:1px solid rgba(255,138,61,.35);border-radius:12px;
padding:8px 10px;font-size:12.5px;color:#ffb27a}
.winbar.show{display:flex}
.winbar span{flex:1}
.winbar button{background:none;border:0;color:#ffb27a;text-decoration:underline;
font-size:12.5px;cursor:pointer;padding:0;font-family:inherit}
canvas{width:100%;height:170px;display:block;margin-top:6px;touch-action:none;cursor:crosshair}
.loglist{max-height:260px;overflow:auto;margin-top:4px}
.logrow{display:flex;gap:8px;font-size:12.5px;padding:5px 2px;border-bottom:1px solid var(--line)}
.logrow:last-child{border-bottom:0}
.logrow .lt{flex:0 0 78px;color:var(--mut);white-space:nowrap;font-variant-numeric:tabular-nums}
.logrow .lc{flex:1}
.note{min-height:18px;font-size:12.5px;color:var(--mut);text-align:center;margin:6px 0 0}
.link{min-height:18px;font-size:12.5px;color:var(--mut);text-align:center;margin:0 0 2px}
.link.bad{color:var(--err)}
.sen{display:grid;grid-template-columns:18px minmax(0,1fr) 62px 70px 30px;gap:8px;
align-items:center;padding:7px 8px;border:1px solid var(--line);
border-radius:10px;margin-bottom:6px;background:#12171e}
.sen.cur{border-color:rgba(90,169,255,.5);background:rgba(90,169,255,.08)}
.sen.bad{opacity:.55}
.sen input[type=radio]{width:18px;height:18px;accent-color:var(--blue);margin:0}
.sen .sname{width:100%;min-width:0;margin:0;padding:6px 8px;font-size:13.5px;background:#0f141a}
.sen .stemp{font-size:14px;font-weight:600;white-space:nowrap;text-align:right}
.sen .sage{font-size:11px;color:var(--mut);white-space:nowrap;text-align:right;
overflow:hidden;text-overflow:ellipsis}
.sen .del2{width:30px;height:30px;border-radius:8px;border:1px solid var(--line);
background:#241a1c;color:#ff8f8f;font-size:16px;line-height:1;cursor:pointer;padding:0}
details{margin-top:12px;border-top:1px solid var(--line);padding-top:6px}
summary{cursor:pointer;list-style:none;color:var(--mut);font-size:13.5px;padding:8px 0;user-select:none}
summary::-webkit-details-marker{display:none}
summary:after{content:"›";float:right;font-size:20px;line-height:14px;transition:.2s;color:#5d6c7d}
details[open] summary:after{transform:rotate(90deg)}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin:4px 0 10px}
label{display:block;font-size:12px;color:var(--mut);line-height:1.3}
input[type=number],input[type=text],input[type=password],input[type=time],select{width:100%;margin-top:5px;
background:#11161d;border:1px solid var(--line);border-radius:10px;color:var(--txt);
padding:10px;font-size:15px;font-family:inherit;color-scheme:dark}
select{appearance:none}
input:focus,select:focus{outline:none;border-color:#3d5a7a}
.save{width:100%;padding:12px;border-radius:12px;border:0;background:#2b3949;color:var(--txt);
font-size:14.5px;font-weight:600;cursor:pointer;margin-top:4px}
.save:active{background:#35475b}
.ok{font-size:12.5px;color:var(--ok);text-align:center;min-height:16px;margin-top:6px;padding-bottom:2px;opacity:0;transition:.25s}
.ok.show{opacity:1}
.mini{display:block;width:100%;padding:10px;border-radius:10px;border:1px solid var(--line);background:#1a222c;
color:var(--txt);font-size:13px;cursor:pointer;margin-bottom:8px}
.days{display:flex;gap:4px;margin:8px 0}
.day{flex:1;padding:8px 0;font-size:12px;border-radius:9px;border:1px solid var(--line);background:#1a222c;
color:var(--mut);cursor:pointer}
.day.on{background:rgba(90,169,255,.15);border-color:rgba(90,169,255,.5);color:var(--blue)}
.srow{display:flex;gap:6px;align-items:center;margin-bottom:6px}
.srow input[type=time]{flex:1;min-width:0}
.srow input[type=number]{width:70px;flex:none}
.srow input[type=number]:disabled{opacity:.35}
.offtog{width:48px;height:38px;border-radius:9px;border:1px solid var(--line);background:#1a222c;
color:var(--mut);font-size:11.5px;cursor:pointer;flex:none;line-height:1;font-family:inherit;padding:0}
.offtog.on{background:rgba(255,95,95,.16);border-color:rgba(255,95,95,.5);color:#ff8f8f}
.del{width:36px;height:38px;border-radius:9px;border:1px solid var(--line);background:#241a1c;
color:#ff8f8f;font-size:18px;cursor:pointer;flex:none;line-height:1}
.clk{font-size:12.5px;color:var(--mut);margin:2px 0 4px}
.clk b{color:var(--txt);font-weight:600}
.chk{display:flex;align-items:center;gap:9px;font-size:14px;color:var(--txt);margin:6px 0 10px}
.chk input{width:20px;height:20px;accent-color:var(--acc);margin:0}
.foot{margin-top:14px;padding-top:10px;border-top:1px solid var(--line);
font-size:11.5px;color:#6c7a8b;text-align:center;line-height:1.7}
.warn{background:rgba(255,138,61,.1);border:1px solid rgba(255,138,61,.3);color:#ffb27a;
border-radius:12px;padding:10px 12px;font-size:12.5px;margin-top:10px;display:none}
.warn.show{display:block}
</style>
</head>
<body>
<div class="card">
  <header>
    <div class="title">Термостат · комната</div>
    <div class="pill" id="pill">связь…</div>
  </header>

  <div class="now" id="tnow">--.-<span>°C</span></div>
  <div class="hint" id="hint">сейчас в комнате</div>

  <div class="setter">
    <button class="round" id="minus" aria-label="минус">−</button>
    <div class="target"><b id="tset">--.-</b><span>°C</span><em id="tlabel">цель</em></div>
    <button class="round" id="plus" aria-label="плюс">+</button>
  </div>

  <input type="range" id="slider" min="5" max="30" step="0.1" value="21">

  <div class="ovrsel" id="ovrsel">
    <button class="chip" data-m="event">до события</button>
    <button class="chip" data-m="60">1 ч</button>
    <button class="chip" data-m="120">2 ч</button>
    <button class="chip" data-m="240">4 ч</button>
    <button class="chip" data-m="indef">∞</button>
  </div>
  <div class="ovrbar" id="ovrbar">
    <span id="ovrtxt"></span>
    <button id="ovrclear">вернуть</button>
  </div>
  <div class="winbar" id="winbar">
    <span id="wintxt"></span>
    <button id="winclear">возобновить</button>
  </div>

  <div class="modes">
    <button class="tab" id="bHeat">Обогрев</button>
    <button class="tab" id="bOff">Выключено</button>
  </div>

  <div class="note" id="note"></div>
  <div class="link" id="link">реле: —</div>
  <div class="warn" id="warn"></div>

  <details id="sensorsBox" open>
    <summary>Датчики температуры</summary>
    <div id="sensors"></div>
    <div class="link" id="srcHint"></div>
  </details>

  <details id="histBox">
    <summary>График за сутки</summary>
    <canvas id="chart"></canvas>
    <div class="link" id="chartInfo"></div>
  </details>

  <details id="logBox">
    <summary>Журнал событий</summary>
    <div class="loglist" id="logList"></div>
  </details>

  <details id="sett">
    <summary>Настройки</summary>
    <div class="grid">
      <label>Гистерезис, °C<input id="hyst" type="number" step="0.1" min="0.1" max="3"></label>
      <label>Мин. работа, мин<input id="minon" type="number" step="1" min="0" max="30"></label>
      <label>Мин. пауза, мин<input id="minoff" type="number" step="1" min="0" max="60"></label>
      <label>Коррекция, °C<input id="offset" type="number" step="0.1" min="-10" max="10"></label>
    </div>
    <div class="clk" id="unsaved" style="color:#ffb27a;min-height:14px;margin:0 0 6px"></div>
    <button class="save" id="save">Сохранить настройки</button>
    <div class="ok" id="ok1">Сохранено</div>
  </details>

  <details id="sched">
    <summary>Расписание</summary>
    <label class="chk"><input type="checkbox" id="schOn"> Расписание включено</label>
    <div class="clk" id="clk">время не синхронизировано</div>
    <div class="days" id="days"></div>
    <div id="rows"></div>
    <button class="mini" id="addRow">+ Добавить время</button>
    <button class="mini" id="copyDay">Скопировать день на всю неделю</button>
    <div class="ok" id="ok4">Сохранено</div>
  </details>

  <details id="wifi">
    <summary>Wi-Fi</summary>
    <button class="mini" id="scan">Найти сети</button>
    <select id="nets"><option value="">— выберите сеть —</option></select>
    <div style="height:8px"></div>
    <input id="ssid" type="text" placeholder="Имя сети (SSID)" maxlength="32">
    <div style="height:8px"></div>
    <input id="pass" type="password" placeholder="Пароль" maxlength="63">
    <div style="height:10px"></div>
    <button class="save" id="wset">Сохранить и подключиться</button>
    <div class="ok" id="ok2">Подключаюсь…</div>

    <div style="border-top:1px solid var(--line);margin:10px 0 6px"></div>
    <button class="mini" id="apmode">Включить точку доступа</button>
    <button class="mini" id="forget" style="color:#ff8f8f">Забыть сеть и перезагрузить</button>
    <div class="ok" id="ok3"></div>
  </details>

  <div class="foot">
    <div id="fl1">—</div>
    <div id="fl2">—</div>
  </div>
</div>

<script>
var $=function(i){return document.getElementById(i)};
var st=null, lock=0, timer=0;
var dirtyFields={};                      // какие поля настроек правит пользователь
var schedDirty=false;
var ovrMode='event';                     // длительность оверрайда, выбранная на странице
var sensorSig='', nameDirty={}, nameTimers={};
var histData=[], histStep=300, histSel=-1, histDrag=false, histStart=0, histCount=0;

function setPill(){
  if(!st) return;
  var c='off', t='ВЫКЛЮЧЕН';
  if(!st.srcok){ c='err'; t='НЕТ ДАТЧИКА'; }
  else if(st.relay){ c='hot'; t='ГРЕЕТ'; }
  else if(st.mode===0){ c='off'; t='ВЫКЛЮЧЕН'; }
  else if(schedOffNow()){ c='off'; t='ВЫКЛЮЧЕН'; }
  else { c='idle'; t='ЖДЁТ'; }
  document.body.className='s-'+c;
  $('pill').textContent=t;
}

function fmtUp(s){
  var d=Math.floor(s/86400), h=Math.floor(s%86400/3600), m=Math.floor(s%3600/60);
  var r='';
  if(d) r+=d+' д ';
  if(h||d) r+=h+' ч ';
  return r+m+' мин';
}

function schedOffNow(){
  return !!(st && st.sched && st.tsync && !st.ovr && st.schedoff);
}
function curT(){
  if(!st) return 21;
  if(st.ovr) return st.etarget;
  if(st.sched && st.tsync) return st.schedoff ? st.target : st.etarget;
  return st.target;
}

function render(){
  if(!st) return;
  setPill();
  $('tnow').innerHTML = ((st.srcok && st.t !== null && st.t !== undefined)
      ? Number(st.t).toFixed(1) : '--.-') + '<span>°C</span>';
  var tgt = curT();
  if(Date.now()>lock){
    $('tset').textContent = tgt.toFixed(1);
    $('slider').value = tgt;
  }
  $('tlabel').textContent = st.ovr
    ? (st.tsync ? 'оверрайд' : 'оверрайд (нет времени)')
    : ((st.sched && st.tsync)
        ? (st.schedoff ? 'выкл по расписанию' : 'по расписанию')
        : 'цель');

  // выбор длительности нужен только когда расписание работает
  $('ovrsel').className = 'ovrsel' + ((st.sched && st.tsync) ? ' show' : '');
  var chips = document.querySelectorAll('.chip');
  for (var ci = 0; ci < chips.length; ci++)
    chips[ci].className = 'chip' + (chips[ci].getAttribute('data-m') === ovrMode ? ' active' : '');

  if (st.ovr) {
    var otxt = 'оверрайд ' + Number(st.ovrt).toFixed(1) + ' °C';
    if (!st.tsync) {
      otxt += ' · приостановлен: нет времени';
    } else {
      if (st.ovruntil) {
        var od = new Date(st.ovruntil * 1000);
        otxt += ' · до ' + ('0' + od.getHours()).slice(-2) + ':' + ('0' + od.getMinutes()).slice(-2);
      } else {
        otxt += ' · бессрочно';
      }
      if (st.sched) otxt += st.schedoff ? ' · по расписанию выкл'
                                        : ' · по расписанию ' + Number(st.schedt).toFixed(1);
    }
    $('ovrtxt').textContent = otxt;
    $('ovrbar').className = 'ovrbar show';
  } else {
    $('ovrbar').className = 'ovrbar';
  }
  if (st.win && st.winleft > 0) {
    var wd = new Date(Date.now() + st.winleft * 1000);
    $('wintxt').textContent = 'окно открыто · пауза до ' +
      ('0' + wd.getHours()).slice(-2) + ':' + ('0' + wd.getMinutes()).slice(-2);
    $('winbar').className = 'winbar show';
  } else {
    $('winbar').className = 'winbar';
  }
  if($('clk')) $('clk').innerHTML = st.tsync
    ? 'сейчас <b>'+st.clock+'</b> · '+['Пн','Вт','Ср','Чт','Пт','Сб','Вс'][st.wd]
    : 'время не синхронизировано (нет интернета) — расписание не работает';
  $('bHeat').className = 'tab' + (st.mode===1?' active':'');
  $('bOff').className  = 'tab' + (st.mode===0?' active':'');

  var n='';
  if(!st.srcok) n='Нет данных от источника температуры';
  else if(st.mode===0) n='Обогрев отключён';
  else if(schedOffNow()) n='Отопление выключено по расписанию';
  else if(st.relay) n='Горелка работает';
  else if(st.fallback) n='Нет данных от «'+st.srcname+'», работаю по локальному';
  else if(st.min_off_left>0 && st.mode===1) n='Пауза перед включением: '+fd(st.min_off_left);
  else n='Температура в норме';
  $('note').textContent=n;

  if(st.remote){
    $('link').textContent='реле: на связи · '+(st.relay?'включено':'выключено')+' · '+st.age+' с назад';
    $('link').className='link';
  } else {
    $('link').textContent='реле: НЕТ ОТВЕТА';
    $('link').className='link bad';
  }

  var w='';
  if(st.ap && st.ip.indexOf('192.168.4.')===0){
    w='Точка доступа «'+(st.apssid||'Termostat')+'», пароль '+(st.appass||'12345678')+', адрес '+st.ip+'. Домашнюю сеть найти не удалось.';
  } else if(st.ap){
    w='Точка доступа включена. Адрес в домашней сети: '+st.ip;
  }
  $('warn').textContent=w;
  $('warn').className='warn'+(w?' show':'');

  $('hint').textContent = 'сейчас · ' + (st.srcname || 'комната');
  renderSensors();

  $('fl1').textContent = st.ssid + (st.rssi? ' · '+st.rssi+' dBm':'') + ' · '+st.ip;
  $('fl2').textContent = 'работает '+fmtUp(st.up)+' · v'+st.ver;

  // поля настроек: не перетираем то, что пользователь сейчас правит
  [['hyst',   st.hyst.toFixed(1),      'hyst'],
   ['minon',  Math.round(st.minon/60),  'minon'],
   ['minoff', Math.round(st.minoff/60), 'minoff'],
   ['offset', st.offset.toFixed(1),     'offset']
  ].forEach(function(row){
    var el=$(row[0]);
    if(el && !dirtyFields[row[2]] && document.activeElement!==el) el.value = row[1];
  });
}

function fd(s){ var m=Math.floor(s/60), r=s%60; return m+':'+(r<10?'0':'')+r; }

// ------------------------- список датчиков и выбор источника -----------------
function fmtAge(s){
  if(s===null || s===undefined) return '';
  if(s<5) return 'только что';
  if(s<60) return s+' с';
  return Math.floor(s/60)+' мин';
}

function saveName(id, val){
  fetch('/api/name?id='+id+'&n='+encodeURIComponent(val),{cache:'no-store'})
    .then(function(r){return r.json()})
    .then(function(j){ delete nameDirty[id]; st=j; render(); })
    .catch(function(){});
}

function buildSensors(list){
  var box=$('sensors'); box.innerHTML='';
  list.forEach(function(s){
    var row=document.createElement('div'); row.className='sen';
    var r=document.createElement('input'); r.type='radio'; r.name='src';
    r.checked=!!s.cur;
    r.onchange=function(){
      fetch('/api/source?id='+s.id,{cache:'no-store'}).then(function(x){return x.json()})
        .then(function(j){ st=j; render(); });
    };
    var n=document.createElement('input'); n.type='text'; n.className='sname';
    n.value=s.name; n.maxLength=24;
    n.oninput=function(){
      nameDirty[s.id]=1;
      clearTimeout(nameTimers[s.id]);
      nameTimers[s.id]=setTimeout(function(){ saveName(s.id, n.value); },900);
    };
    var t=document.createElement('span'); t.className='stemp';
    var a=document.createElement('span'); a.className='sage';
    row.appendChild(r); row.appendChild(n); row.appendChild(t); row.appendChild(a);
    var x=document.createElement('button'); x.className='del2'; x.textContent='×';
    x.title='Забыть датчик';
    if(s.id===0){
      x.disabled=true;
      x.style.visibility='hidden';     // держим колонку, чтобы строки были ровные
    } else {
      x.onclick=function(){
        if(!confirm('Забыть датчик «'+s.name+'»? Если он включён, появится снова.')) return;
        fetch('/api/drop?id='+s.id,{cache:'no-store'}).then(function(r){return r.json()})
          .then(function(j){ st=j; render(); });
      };
    }
    row.appendChild(x);
    box.appendChild(row);
  });
}

function renderSensors(){
  if(!st) return;
  var list=st.sensors||[];
  var sig=list.map(function(s){return s.id;}).join(',');
  if(sig!==sensorSig){ sensorSig=sig; buildSensors(list); }
  var rows=$('sensors').children;
  for(var i=0;i<list.length && i<rows.length;i++){
    var s=list[i], row=rows[i];
    row.className='sen'+(s.cur?' cur':'')+(s.ok?'':' bad');
    var inp=row.querySelector('.sname');
    if(inp && document.activeElement!==inp && !nameDirty[s.id]) inp.value=s.name;
    row.querySelector('.stemp').textContent=(s.t===null||s.t===undefined)?'—':Number(s.t).toFixed(1)+' °C';
    var a=row.querySelector('.sage');
    if(!s.ok) a.textContent='нет данных';
    else if(s.id===0) a.textContent='';
    else a.textContent='· '+fmtAge(s.age);
    var radio=row.querySelector('input[type=radio]');
    if(radio && document.activeElement!==radio) radio.checked=!!s.cur;
  }
  var hint='';
  var bad=false;
  if(st.fallback){
    hint='нет данных от «'+st.srcname+'», работаю по локальному';
    bad=true;
  } else {
    hint=st.srcname?('источник: '+st.srcname):'';
  }
  if(st.full) hint += (hint?' · ':'')+'таблица заполнена ('+(st.max||6)+'), новые не добавляются';
  $('srcHint').textContent=hint;
  $('srcHint').className='link'+(bad?' bad':'');
}

function anyDirty(){ for(var k in dirtyFields) if(dirtyFields[k]) return true; return false; }
function updateUnsaved(){
  var el=$('unsaved'); if(!el) return;
  el.textContent = anyDirty() ? 'есть несохранённые изменения' : '';
}
function clearDirty(){ dirtyFields={}; updateUnsaved(); }

// ------------------------- график за сутки и журнал событий -----------------
var EVN={1:'старт',2:'реле включено',3:'реле выключено',4:'датчик потерян',
  5:'датчик найден',6:'новый датчик',7:'смена источника',8:'окно открыто',
  9:'пауза окончена',10:'Wi-Fi подключён',11:'Wi-Fi потерян'};

function p2(n){ return (n<10?'0':'')+n; }
function clockHM(d){ return p2(d.getHours())+':'+p2(d.getMinutes()); }
function clockHMS(d){
  return p2(d.getHours())+':'+p2(d.getMinutes())+':'+p2(d.getSeconds());
}
function logTime(e){
  // точное время события из API; для старых записей без at — по возрасту
  if(e.at && e.at > 1600000000) return clockHMS(new Date(e.at*1000));
  return clockHMS(new Date(Date.now()-e.age*1000));
}

function loadLog(){
  fetch('/api/log',{cache:'no-store'}).then(function(r){return r.json()}).then(function(list){
    var box=$('logList'); if(!box) return;
    box.innerHTML='';
    if(!list || !list.length){ box.textContent='пока пусто'; return; }
    list.forEach(function(e){
      var row=document.createElement('div'); row.className='logrow';
      var t=document.createElement('span'); t.className='lt';
      t.textContent=logTime(e);
      var c=document.createElement('span'); c.className='lc';
      var s=EVN[e.code]||('событие '+e.code);
      if(e.name) s+=' «'+e.name+'»';
      if(e.t!==null && e.t!==undefined) s+=' · '+Number(e.t).toFixed(1)+' °C';
      c.textContent=s;
      row.appendChild(t); row.appendChild(c); box.appendChild(row);
    });
  }).catch(function(){});
}

function loadHist(){
  fetch('/api/history',{cache:'no-store'}).then(function(r){return r.json()})
    .then(function(j){
      histData=(j&&j.data)||[];
      histStep=(j&&j.step)||300;
      histStart=(j&&j.start)||0;
      histCount=(j&&j.count!==undefined) ? j.count : 0;
      drawHist();
    }).catch(function(){});
}

function rrect(ctx,x,y,w,h,r){
  ctx.beginPath();
  ctx.moveTo(x+r,y); ctx.lineTo(x+w-r,y); ctx.quadraticCurveTo(x+w,y,x+w,y+r);
  ctx.lineTo(x+w,y+h-r); ctx.quadraticCurveTo(x+w,y+h,x+w-r,y+h);
  ctx.lineTo(x+r,y+h); ctx.quadraticCurveTo(x,y+h,x,y+h-r);
  ctx.lineTo(x,y+r); ctx.quadraticCurveTo(x,y,x+r,y); ctx.closePath();
}

function drawHist(){
  var c=$('chart'); if(!c || !c.clientWidth) return;
  var dpr=window.devicePixelRatio||1, w=c.clientWidth, h=170;
  c.width=w*dpr; c.height=h*dpr;
  var ctx=c.getContext('2d'); ctx.setTransform(dpr,0,0,dpr,0,0);
  ctx.clearRect(0,0,w,h);
  var d=histData, n=d.length, vals=[], first=-1, last=-1;
  for(var i=0;i<n;i++){
    if(d[i]!==null && d[i]!==undefined){
      if(first<0) first=i;
      last=i;
      vals.push(d[i]);
    }
  }
  if(!vals.length){ $('chartInfo').textContent='данных пока нет'; return; }
  if(histSel>=0 && (histSel<first || histSel>last)) histSel=-1;
  var realMn=Math.min.apply(null,vals), realMx=Math.max.apply(null,vals);
  var mn=realMn, mx=realMx;
  if(mx-mn<2){ var mid=(mn+mx)/2; mn=mid-1; mx=mid+1; }
  var L=36,R=6,T=8,B=16;
  var onePoint=(first===last);
  function X(i){
    if(onePoint) return w-R-8;   // единственная точка — у правого края, но не обрезана
    return L+(w-L-R)*(i-first)/(last-first);
  }
  function Y(v){ return T+(h-T-B)*(1-(v-mn)/(mx-mn)); }
  ctx.strokeStyle='#252e3a'; ctx.lineWidth=1; ctx.font='10px sans-serif';
  for(var k=0;k<=3;k++){
    var yy=T+(h-T-B)*k/3;
    ctx.beginPath(); ctx.moveTo(L,yy); ctx.lineTo(w-R,yy); ctx.stroke();
    ctx.fillStyle='#8795a6'; ctx.textAlign='right';
    ctx.fillText((mx-(mx-mn)*k/3).toFixed(1),L-4,yy+3);
  }
  ctx.strokeStyle='#ff8a3d'; ctx.lineWidth=2; ctx.beginPath();
  var started=false;
  for(var i2=first;i2<=last;i2++){
    var v=d[i2];
    if(v===null||v===undefined){ started=false; continue; }
    if(!started){ ctx.moveTo(X(i2),Y(v)); started=true; }
    else ctx.lineTo(X(i2),Y(v));
  }
  ctx.stroke();
  if(onePoint){                       // одиночную точку линией не видно
    ctx.fillStyle='#ff8a3d';
    ctx.beginPath(); ctx.arc(X(first),Y(d[first]),4,0,Math.PI*2); ctx.fill();
  }
  var leftDt=histStart ? new Date(histStart*1000)
                       : new Date(Date.now()-(n-1-first)*histStep*1000);
  ctx.fillStyle='#8795a6'; ctx.textAlign='left'; ctx.font='10px sans-serif';
  ctx.fillText(clockHM(leftDt),L,h-4);
  ctx.textAlign='right'; ctx.fillText('сейчас',w-R,h-4);
  var available=histCount || vals.length;
  var info='мин '+realMn.toFixed(1)+' °C · макс '+realMx.toFixed(1)+' °C';
  if(available<n) info+=' · накоплено '+available+' из '+n;
  $('chartInfo').textContent=info;

  if(histSel>=0 && histSel>=first && histSel<=last){
    var sx=X(histSel), sv=d[histSel];
    ctx.strokeStyle='rgba(232,238,246,.45)'; ctx.lineWidth=1;
    ctx.setLineDash([3,3]);
    ctx.beginPath(); ctx.moveTo(sx,T); ctx.lineTo(sx,h-B); ctx.stroke();
    ctx.setLineDash([]);
    var dt=histStart ? new Date((histStart + histSel*histStep)*1000)
                     : new Date(Date.now()-(n-1-histSel)*histStep*1000);
    var txt=clockHM(dt)+' · '+(sv===null||sv===undefined?'нет данных':Number(sv).toFixed(1)+' °C');
    if(sv!==null && sv!==undefined){
      ctx.fillStyle='#ff8a3d'; ctx.beginPath(); ctx.arc(sx,Y(sv),4.5,0,Math.PI*2); ctx.fill();
      ctx.strokeStyle='#0e1116'; ctx.lineWidth=1.5; ctx.stroke();
    }
    ctx.font='600 12px -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Arial,sans-serif';
    var tw=ctx.measureText(txt).width;
    var bx=Math.max(L,Math.min(w-R-tw-16,sx-tw/2-8));
    var by=(sv!==null&&sv!==undefined&&Y(sv)<T+34)?Y(sv)+12:T+6;
    ctx.fillStyle='rgba(14,17,22,.92)'; ctx.strokeStyle='rgba(90,169,255,.5)'; ctx.lineWidth=1;
    rrect(ctx,bx,by,tw+16,22,6); ctx.fill(); ctx.stroke();
    ctx.fillStyle='#e8eef6'; ctx.textAlign='left';
    ctx.fillText(txt,bx+8,by+15);
  }
}

function histPick(e){
  var c=$('chart'); if(!c || histData.length<2) return;
  var r=c.getBoundingClientRect(); if(!r.width) return;
  var first=-1, last=-1;
  for(var i=0;i<histData.length;i++)
    if(histData[i]!==null && histData[i]!==undefined){
      if(first<0) first=i;
      last=i;
    }
  if(first<0) return;
  var L=36,R=6;
  var f=Math.max(0,Math.min(1,(e.clientX-r.left-L)/(r.width-L-R)));
  var idx=Math.round(first + f*Math.max(0,last-first));
  if(idx!==histSel){ histSel=idx; drawHist(); }
}

(function(){
  var c=$('chart'); if(!c) return;
  c.addEventListener('pointerdown',function(e){
    histDrag=true;
    try{ c.setPointerCapture(e.pointerId); }catch(x){}
    histPick(e);
  });
  c.addEventListener('pointermove',function(e){
    if(histDrag || e.pointerType==='mouse') histPick(e);
  });
  c.addEventListener('pointerup',function(){ histDrag=false; });
  c.addEventListener('pointercancel',function(){ histDrag=false; });
  c.addEventListener('pointerleave',function(e){
    if(e.pointerType==='mouse' && !histDrag){ histSel=-1; drawHist(); }
  });
  window.addEventListener('resize',drawHist);
})();

function poll(){
  fetch('/api/state',{cache:'no-store'}).then(function(r){return r.json()})
    .then(function(j){ st=j; render(); })
    .catch(function(){ document.body.className='s-err'; $('pill').textContent='НЕТ СВЯЗИ'; });
}

function send(q){
  return fetch('/api/set?'+q,{cache:'no-store'}).then(function(r){return r.json()})
    .then(function(j){ st=j; render(); });
}

function setTarget(v){
  v=Math.max(5,Math.min(30,Math.round(v*10)/10));
  lock=Date.now()+1600;
  $('tset').textContent=v.toFixed(1);
  $('slider').value=v;
  // при включённом расписании правим временный оверрайд, а не само расписание
  if(st && st.sched && st.tsync) sendOvr(v, st.ovr ? 'keep' : ovrMode);
  else send('target='+v);
}

function sendOvr(v, mode){
  var q='target='+v+'&mode='+mode;
  if(/^[0-9]+$/.test(mode)) q='target='+v+'&mode=minutes&min='+mode;
  fetch('/api/override?'+q,{cache:'no-store'}).then(function(r){return r.json()})
    .then(function(j){
      if(j && j.t!==undefined){ st=j; render(); }
      else {
        alert('Нужно синхронизированное время: без часов оверрайд не истечёт. Расписание тоже не работает.');
        poll();
      }
    }).catch(function(){});
}

$('ovrsel').onclick=function(e){
  var b=e.target;
  if(!b || !b.getAttribute) return;
  var m=b.getAttribute('data-m');
  if(!m) return;
  ovrMode=m;
  if(st && st.ovr) sendOvr(st.ovrt, m);   // оверрайд уже есть — меняем срок
  render();
};

$('ovrclear').onclick=function(){
  fetch('/api/override?clear=1',{cache:'no-store'}).then(function(r){return r.json()})
    .then(function(j){ st=j; render(); });
};

$('winclear').onclick=function(){
  fetch('/api/window?clear=1',{cache:'no-store'}).then(function(r){return r.json()})
    .then(function(j){ st=j; render(); loadLog(); });
};

$('minus').onclick=function(){ setTarget(curT()-0.1); };
$('plus').onclick =function(){ setTarget(curT()+0.1); };
$('slider').oninput=function(){ lock=Date.now()+1600; $('tset').textContent=parseFloat(this.value).toFixed(1); };
$('slider').onchange=function(){ setTarget(parseFloat(this.value)); };
$('bHeat').onclick=function(){ send('mode=1'); };
$('bOff').onclick =function(){
  if(!st || st.mode===0 || confirm('Отключить обогрев? Котёл перестанет получать команду на нагрев.'))
    send('mode=0');
};

$('save').onclick=function(){
  var q='hyst='+parseFloat($('hyst').value)
    +'&minon='+Math.round(parseFloat($('minon').value)*60)
    +'&minoff='+Math.round(parseFloat($('minoff').value)*60)
    +'&offset='+parseFloat($('offset').value);
  send(q).then(function(){
    clearDirty();
    render();                       // показать то, что реально принял сервер (с зажимом в границы)
    $('ok1').className='ok show';
    setTimeout(function(){ $('ok1').className='ok'; },1500);
  });
};

// любая правка в поле настроек помечает его — опрос его больше не трогает
['hyst','minon','minoff','offset'].forEach(function(id){
  var el=$(id); if(!el) return;
  el.addEventListener('input', function(){ dirtyFields[id]=1; updateUnsaved(); });
});

$('scan').onclick=function(){
  $('scan').textContent='Сканирую…';
  fetch('/api/scan').then(function(r){return r.json()}).then(function(list){
    var sel=$('nets'); sel.innerHTML='<option value="">— выберите сеть —</option>';
    list.forEach(function(n){
      var o=document.createElement('option');
      o.value=n.n; o.textContent=n.n+' ('+n.r+' dBm)'+(n.e?' *':'');
      sel.appendChild(o);
    });
    $('scan').textContent='Найти сети';
  }).catch(function(){ $('scan').textContent='Ошибка, повторите'; });
};

$('nets').onchange=function(){ if(this.value) $('ssid').value=this.value; };

function wifiPoll(n){
  if(n>22){
    $('ok2').textContent='Не удалось подключиться — проверьте пароль и диапазон 2.4 ГГц';
    $('ok2').className='ok show';
    return;
  }
  fetch('/api/state',{cache:'no-store'}).then(function(r){return r.json()}).then(function(j){
    if(j.ip && j.ip.indexOf('192.168.4.')!==0){
      $('ok2').textContent='Готово: '+j.ip+' — теперь переключите телефон в домашнюю сеть';
      $('ok2').className='ok show';
      return;
    }
    $('ok2').textContent='Подключаюсь к сети…';
    $('ok2').className='ok show';
    setTimeout(function(){ wifiPoll(n+1); },2000);
  }).catch(function(){ setTimeout(function(){ wifiPoll(n+1); },2000); });
}

$('wset').onclick=function(){
  var s=$('ssid').value.trim();
  if(!s){ alert('Укажите имя сети'); return; }
  if($('pass').value.length>0 && $('pass').value.length<8){ alert('Пароль короче 8 символов'); return; }
  $('ok2').textContent='Подключаюсь…';
  $('ok2').className='ok show';
  fetch('/api/wifi?ssid='+encodeURIComponent(s)+'&pass='+encodeURIComponent($('pass').value))
    .then(function(){ wifiPoll(0); });
};

$('apmode').onclick=function(){
  fetch('/api/apmode',{cache:'no-store'}).then(function(r){return r.json()}).then(function(j){
    $('ok3').textContent='Точка доступа «'+j.apssid+'», пароль '+j.appass+' → '+j.apip;
    $('ok3').className='ok show';
  }).catch(function(){ $('ok3').textContent='Не получилось'; $('ok3').className='ok show'; });
};

$('forget').onclick=function(){
  if(!confirm('Удалить сохранённую сеть? После перезагрузки устройство поднимет точку доступа, и Wi-Fi нужно будет указать заново.')) return;
  $('ok3').textContent='Стираю настройки и перезагружаю…';
  $('ok3').className='ok show';
  fetch('/api/forget',{cache:'no-store'}).then(function(){ setTimeout(poll,4000); });
};

// ---------------- расписание ----------------
var sched=null, curDay=0;
var dirtyDays={}, dayRev={}, dayTimer={};

function hm(m){ return ('0'+Math.floor(m/60)).slice(-2)+':'+('0'+(m%60)).slice(-2); }
function toMin(s){ var p=(s||'0:0').split(':'); return (parseInt(p[0],10)||0)*60+(parseInt(p[1],10)||0); }
function flashOk(){ var o=$('ok4'); o.className='ok show'; setTimeout(function(){ o.className='ok'; },1200); }

function dirtyAny(){ for(var k in dirtyDays) return true; return false; }

function markDirty(day){
  dayRev[day]=(dayRev[day]||0)+1;
  dirtyDays[day]=1;
  schedDirty=true;
}

function clearDirtyDay(day){
  delete dirtyDays[day];
  schedDirty=dirtyAny();
}

function loadSched(keepDay){
  return fetch('/api/sched',{cache:'no-store'}).then(function(r){return r.json()}).then(function(j){
    sched=j;
    if(!keepDay && st && st.wd>=0) curDay=st.wd;
    renderSched();
  }).catch(function(){});
}

function dayList(d){
  var e=sched.days[d].e.slice().sort(function(a,b){return a[0]-b[0];});
  return e.map(function(x){
    return x[0]+':'+((x[1]===null||x[1]===undefined) ? 'off' : Number(x[1]).toFixed(1));
  }).join(',');
}

function pushDay(day){
  var rev=dayRev[day]||0;
  return fetch('/api/sched?day='+day+'&list='+encodeURIComponent(dayList(day)))
    .then(function(r){return r.json()})
    .then(function(j){
      if((dayRev[day]||0)===rev) clearDirtyDay(day);
      return j;
    });
}

function saveDay(rerender, day){
  day=(day===undefined)?curDay:day;
  if(dayTimer[day]){ clearTimeout(dayTimer[day]); dayTimer[day]=0; }
  markDirty(day);
  return pushDay(day).then(function(j){
    if(rerender && sched){
      if(j && j.days) sched.days[day]=j.days[day];
      renderSched(); flashOk();
    }
    poll();
  }).catch(function(){});
}

function flushDay(day){
  if(dayTimer[day]){ clearTimeout(dayTimer[day]); dayTimer[day]=0; }
  return pushDay(day).catch(function(){});
}

function flushSched(){
  var days=Object.keys(dirtyDays);
  if(!days.length) return Promise.resolve();
  var chain=Promise.resolve();
  days.forEach(function(d){
    chain=chain.then(function(){ return flushDay(d); });
  });
  return chain;
}

// автосохранение с паузой: печатаешь — не дёргаем сервер на каждый символ
function scheduleSaveDay(day){
  markDirty(day);
  if(dayTimer[day]) clearTimeout(dayTimer[day]);
  dayTimer[day]=setTimeout(function(){ flushDay(day); }, 900);
}

function renderSched(){
  if(!sched) return;
  $('schOn').checked = !!sched.enabled;
  var D=['Пн','Вт','Ср','Чт','Пт','Сб','Вс'];
  var box=$('days'); box.innerHTML='';
  for(var i=0;i<7;i++){
    var b=document.createElement('button');
    b.className='day'+(i===curDay?' on':'');
    b.textContent=D[i];
    b.onclick=(function(k){ return function(){ curDay=k; renderSched(); }; })(i);
    box.appendChild(b);
  }
  var rows=$('rows'); rows.innerHTML='';
  var e=sched.days[curDay].e;
  if(!e.length){
    var p=document.createElement('div'); p.className='clk';
    p.textContent='Событий нет — действует уставка';
    rows.appendChild(p);
  }
  e.forEach(function(ev,i){
    var row=document.createElement('div'); row.className='srow';
    var off=(ev[1]===null || ev[1]===undefined);
    var t=document.createElement('input'); t.type='time'; t.value=hm(ev[0]);
    var v=document.createElement('input'); v.type='number'; v.step='0.1'; v.min='5'; v.max='30';
    v.value=off ? '' : Number(ev[1]).toFixed(1);
    v.disabled=off;
    var ob=document.createElement('button'); ob.type='button';
    ob.className='offtog'+(off?' on':''); ob.textContent='выкл';
    ob.title='Котёл выключен в этот период';
    var x=document.createElement('button'); x.className='del'; x.textContent='×';
    t.oninput=(function(k){ return function(){ if(!this.value) return; sched.days[curDay].e[k][0]=toMin(this.value); scheduleSaveDay(curDay); }; })(i);
    v.oninput=(function(k){ return function(){ if(!this.value) return; sched.days[curDay].e[k][1]=parseFloat(this.value); scheduleSaveDay(curDay); }; })(i);
    ob.onclick=(function(k){ return function(){
      var arr=sched.days[curDay].e;
      var wasOff=(arr[k][1]===null || arr[k][1]===undefined);
      arr[k][1]=wasOff ? 21.0 : null;
      renderSched();
      saveDay(true, curDay);
    }; })(i);
    x.onclick=(function(k){ return function(){ sched.days[curDay].e.splice(k,1); saveDay(true, curDay); }; })(i);
    row.appendChild(t); row.appendChild(v); row.appendChild(ob); row.appendChild(x);
    rows.appendChild(row);
  });
}

$('schOn').onchange=function(){
  var enabled=this.checked?1:0;
  var box=this;
  // сначала сохраняем всё, что уже поправили в расписании
  flushSched().then(function(){
    return fetch('/api/sched?enabled='+enabled).then(function(r){return r.json()});
  }).then(function(j){
    if(!dirtyAny()){
      sched=j;
      if(st && st.wd>=0) curDay=st.wd;
      renderSched();
    } else {
      sched.enabled=j.enabled;   // несохранённые дни не перетираем
      renderSched();
    }
    poll();
  }).catch(function(){ box.checked=!enabled; poll(); });
};

$('addRow').onclick=function(){
  var e=sched.days[curDay].e;
  if(e.length>=6){ alert('Максимум 6 событий в день'); return; }
  var last=e.length? e[e.length-1][0] : -60;
  e.push([Math.min(1439,Math.max(0,last+60)),21.0]);
  saveDay(true, curDay);
};

$('copyDay').onclick=function(){
  if(!confirm('Скопировать этот день на всю неделю?')) return;
  var src=curDay;
  // сохраняем накопленные правки, чтобы копирование не перетёрло их ответом
  flushSched().then(function(){
    var list=encodeURIComponent(dayList(src));
    var chain=Promise.resolve();
    for(var d=0; d<7; d++){
      chain=chain.then((function(dd){ return function(){
        return fetch('/api/sched?day='+dd+'&list='+list).then(function(r){return r.json()});
      };})(d));
    }
    return chain;
  }).then(function(){
    dirtyDays={}; schedDirty=false;   // все дни только что перезаписаны
    return loadSched(true);
  }).then(function(){ flashOk(); poll(); }).catch(function(){ poll(); });
};

$('sched').addEventListener('toggle', function(){ if(this.open && !schedDirty) loadSched(); });

$('histBox').addEventListener('toggle', function(){ if(this.open) loadHist(); });
$('logBox').addEventListener('toggle', function(){ if(this.open) loadLog(); });
setInterval(function(){
  if($('histBox').open) loadHist();
  if($('logBox').open) loadLog();
}, 30000);

setTimeout(loadSched, 1200);
poll(); timer=setInterval(poll,3000);
</script>
</body>
</html>
)=====";

#elif ROLE == ROLE_RELAY

static const char INDEX_HTML[] PROGMEM = R"=====(
<!doctype html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<meta name="theme-color" content="#0e1116">
<title>Блок реле</title>
<style>
:root{--bg:#0e1116;--card:#171d25;--line:#252e3a;--txt:#e8eef6;--mut:#8795a6;
--acc:#ff8a3d;--ok:#3ad39a;--err:#ff5f5f;--blue:#5aa9ff}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;min-height:100%}
body{background:radial-gradient(130% 70% at 50% 0,#1d2836 0,#0e1116 62%);color:var(--txt);
font:16px/1.45 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Arial,sans-serif;
display:flex;justify-content:center;align-items:flex-start;padding:14px}
.card{width:100%;max-width:430px;background:linear-gradient(180deg,#1a212b,#151a21);
border:1px solid var(--line);border-radius:22px;padding:16px 18px 12px;
box-shadow:0 24px 50px rgba(0,0,0,.45)}
header{display:flex;justify-content:space-between;align-items:center;margin-bottom:6px}
.title{font-size:13px;letter-spacing:.14em;text-transform:uppercase;color:var(--mut)}
.pill{font-size:12px;font-weight:600;letter-spacing:.06em;padding:5px 11px;border-radius:99px;
background:#243040;color:#9fb0c4}
body.s-on .pill{background:rgba(255,138,61,.16);color:var(--acc)}
body.s-off .pill{background:#243040;color:#8795a6}
body.s-err .pill{background:rgba(255,95,95,.16);color:var(--err)}
.now{font-size:58px;line-height:1.05;font-weight:600;letter-spacing:-.02em;margin-top:10px}
.hint{color:var(--mut);font-size:13px;margin-bottom:16px}
.boxes{display:flex;gap:10px;margin-bottom:6px}
.box{flex:1;background:#12171e;border:1px solid var(--line);border-radius:14px;padding:12px;text-align:center}
.box b{display:block;font-size:22px;font-weight:600}
.box span{font-size:11px;color:var(--mut);letter-spacing:.06em}
details{margin-top:12px;border-top:1px solid var(--line);padding-top:6px}
summary{cursor:pointer;list-style:none;color:var(--mut);font-size:13.5px;padding:8px 0;user-select:none}
summary::-webkit-details-marker{display:none}
summary:after{content:"›";float:right;font-size:20px;line-height:14px;transition:.2s;color:#5d6c7d}
details[open] summary:after{transform:rotate(90deg)}
label{display:block;font-size:12px;color:var(--mut);line-height:1.3}
input[type=text],input[type=password],select{width:100%;margin-top:5px;
background:#11161d;border:1px solid var(--line);border-radius:10px;color:var(--txt);
padding:10px;font-size:15px;font-family:inherit}
select{appearance:none}
input:focus,select:focus{outline:none;border-color:#3d5a7a}
.save{width:100%;padding:12px;border-radius:12px;border:0;background:#2b3949;color:var(--txt);
font-size:14.5px;font-weight:600;cursor:pointer;margin-top:4px}
.ok{font-size:12.5px;color:var(--ok);text-align:center;min-height:16px;margin-top:6px;padding-bottom:2px;opacity:0;transition:.25s}
.ok.show{opacity:1}
.mini{display:block;width:100%;padding:10px;border-radius:10px;border:1px solid var(--line);background:#1a222c;
color:var(--txt);font-size:13px;cursor:pointer;margin-bottom:8px}
.foot{margin-top:14px;padding-top:10px;border-top:1px solid var(--line);
font-size:11.5px;color:#6c7a8b;text-align:center;line-height:1.7}
.warn{background:rgba(255,138,61,.1);border:1px solid rgba(255,138,61,.3);color:#ffb27a;
border-radius:12px;padding:10px 12px;font-size:12.5px;margin-top:10px;display:none}
.warn.show{display:block}
.note{font-size:12.5px;color:var(--mut);text-align:center;margin:4px 0}
.note.bad{color:var(--err)}
</style>
</head>
<body>
<div class="card">
  <header>
    <div class="title">Блок реле · котёл</div>
    <div class="pill" id="pill">связь…</div>
  </header>

  <div class="now" id="state">—</div>
  <div class="hint" id="note">—</div>

  <div class="boxes">
    <div class="box"><b id="troom">--.-</b><span>°C В КОМНАТЕ</span></div>
    <div class="box"><b id="age">—</b><span>КОМАНДА НАЗАД</span></div>
  </div>

  <div class="warn" id="warn"></div>

  <details id="wifi">
    <summary>Wi-Fi</summary>
    <button class="mini" id="scan">Найти сети</button>
    <select id="nets"><option value="">— выберите сеть —</option></select>
    <div style="height:8px"></div>
    <input id="ssid" type="text" placeholder="Имя сети (SSID)" maxlength="32">
    <div style="height:8px"></div>
    <input id="pass" type="password" placeholder="Пароль" maxlength="63">
    <div style="height:10px"></div>
    <button class="save" id="wset">Сохранить и подключиться</button>
    <div class="ok" id="ok2">Подключаюсь…</div>

    <div style="border-top:1px solid var(--line);margin:10px 0 6px"></div>
    <button class="mini" id="apmode">Включить точку доступа</button>
    <button class="mini" id="forget" style="color:#ff8f8f">Забыть сеть и перезагрузить</button>
    <div class="ok" id="ok3"></div>
  </details>

  <div class="foot">
    <div id="fl1">—</div>
    <div id="fl2">—</div>
  </div>
</div>

<script>
var $=function(i){return document.getElementById(i)};
var st=null;

function fd(s){
  if(s<0) return '—';
  if(s<60) return s+' с';
  var m=Math.floor(s/60), r=s%60;
  return m+' мин '+(r<10?'0':'')+r;
}
function fmtUp(s){
  var d=Math.floor(s/86400), h=Math.floor(s%86400/3600), m=Math.floor(s%3600/60);
  var r='';
  if(d) r+=d+' д ';
  if(h||d) r+=h+' ч ';
  return r+m+' мин';
}

function render(){
  if(!st) return;
  var cls='off', txt='ВЫКЛЮЧЕНО', pill='ВЫКЛ';
  if(st.relay){ cls='on'; txt='ВКЛЮЧЕНО'; pill='ГРЕЕТ'; }
  if(!st.remote){ cls='err'; pill='НЕТ СВЯЗИ'; }

  document.body.className='s-'+cls;
  $('pill').textContent=pill;
  $('state').textContent=(st.remote? txt : (st.relay? 'ВКЛЮЧЕНО':'ВЫКЛЮЧЕНО'));

  $('troom').textContent=(st.t!==null && st.t!==undefined)? st.t.toFixed(1) : '--.-';
  $('age').textContent = st.remote? fd(st.age) : fd(st.age)+' !';

  if(!st.remote){
    $('note').textContent='Нет команд от датчика';
    $('note').className='note bad';
  } else if(st.relay){
    $('note').textContent='Команда '+st.cmd+' · '+fd(st.age)+' назад · котёл греет';
    $('note').className='note';
  } else {
    $('note').textContent='Команда '+st.cmd+' · '+fd(st.age)+' назад · котёл не греет';
    $('note').className='note';
  }

  var w='';
  if(st.ap && st.ip.indexOf('192.168.4.')===0){
    w='Точка доступа «'+(st.apssid||'Termostat')+'», пароль '+(st.appass||'12345678')+', адрес '+st.ip;
  } else if(st.ap){
    w='Точка доступа включена. Адрес в домашней сети: '+st.ip;
  }
  $('warn').textContent=w;
  $('warn').className='warn'+(w?' show':'');

  $('fl1').textContent = st.ssid + (st.rssi? ' · '+st.rssi+' dBm':'') + ' · '+st.ip;
  $('fl2').textContent = 'работает '+fmtUp(st.up)+' · v'+st.ver;
}

function poll(){
  fetch('/api/state',{cache:'no-store'}).then(function(r){return r.json()})
    .then(function(j){ st=j; render(); })
    .catch(function(){ document.body.className='s-err'; $('pill').textContent='НЕТ СВЯЗИ'; });
}

$('scan').onclick=function(){
  $('scan').textContent='Сканирую…';
  fetch('/api/scan').then(function(r){return r.json()}).then(function(list){
    var sel=$('nets'); sel.innerHTML='<option value="">— выберите сеть —</option>';
    list.forEach(function(n){
      var o=document.createElement('option');
      o.value=n.n; o.textContent=n.n+' ('+n.r+' dBm)'+(n.e?' *':'');
      sel.appendChild(o);
    });
    $('scan').textContent='Найти сети';
  }).catch(function(){ $('scan').textContent='Ошибка, повторите'; });
};

$('nets').onchange=function(){ if(this.value) $('ssid').value=this.value; };

function wifiPoll(n){
  if(n>22){
    $('ok2').textContent='Не удалось подключиться — проверьте пароль и диапазон 2.4 ГГц';
    $('ok2').className='ok show';
    return;
  }
  fetch('/api/state',{cache:'no-store'}).then(function(r){return r.json()}).then(function(j){
    if(j.ip && j.ip.indexOf('192.168.4.')!==0){
      $('ok2').textContent='Готово: '+j.ip+' — теперь переключите телефон в домашнюю сеть';
      $('ok2').className='ok show';
      return;
    }
    $('ok2').textContent='Подключаюсь к сети…';
    $('ok2').className='ok show';
    setTimeout(function(){ wifiPoll(n+1); },2000);
  }).catch(function(){ setTimeout(function(){ wifiPoll(n+1); },2000); });
}

$('wset').onclick=function(){
  var s=$('ssid').value.trim();
  if(!s){ alert('Укажите имя сети'); return; }
  if($('pass').value.length>0 && $('pass').value.length<8){ alert('Пароль короче 8 символов'); return; }
  $('ok2').textContent='Подключаюсь…';
  $('ok2').className='ok show';
  fetch('/api/wifi?ssid='+encodeURIComponent(s)+'&pass='+encodeURIComponent($('pass').value))
    .then(function(){ wifiPoll(0); });
};

$('apmode').onclick=function(){
  fetch('/api/apmode',{cache:'no-store'}).then(function(r){return r.json()}).then(function(j){
    $('ok3').textContent='Точка доступа «'+j.apssid+'», пароль '+j.appass+' → '+j.apip;
    $('ok3').className='ok show';
  }).catch(function(){ $('ok3').textContent='Не получилось'; $('ok3').className='ok show'; });
};

$('forget').onclick=function(){
  if(!confirm('Удалить сохранённую сеть? После перезагрузки устройство поднимет точку доступа, и Wi-Fi нужно будет указать заново.')) return;
  $('ok3').textContent='Стираю настройки и перезагружаю…';
  $('ok3').className='ok show';
  fetch('/api/forget',{cache:'no-store'}).then(function(){ setTimeout(poll,4000); });
};

poll(); setInterval(poll,3000);
</script>
</body>
</html>
)=====";

#else

// Дополнительный датчик: температура, коррекция, Wi-Fi
static const char INDEX_HTML[] PROGMEM = R"=====(
<!doctype html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<meta name="theme-color" content="#0e1116">
<title>Датчик</title>
<style>
:root{--bg:#0e1116;--card:#171d25;--line:#252e3a;--txt:#e8eef6;--mut:#8795a6;
--acc:#ff8a3d;--ok:#3ad39a;--err:#ff5f5f;--blue:#5aa9ff}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;min-height:100%}
body{background:radial-gradient(130% 70% at 50% 0,#1d2836 0,#0e1116 62%);color:var(--txt);
font:16px/1.45 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Arial,sans-serif;
display:flex;justify-content:center;align-items:flex-start;padding:14px}
.card{width:100%;max-width:430px;background:linear-gradient(180deg,#1a212b,#151a21);
border:1px solid var(--line);border-radius:22px;padding:16px 18px 12px;
box-shadow:0 24px 50px rgba(0,0,0,.45)}
header{display:flex;justify-content:space-between;align-items:center;margin-bottom:6px}
.title{font-size:13px;letter-spacing:.14em;text-transform:uppercase;color:var(--mut)}
.pill{font-size:12px;font-weight:600;letter-spacing:.06em;padding:5px 11px;border-radius:99px;
background:#243040;color:#9fb0c4}
body.s-on .pill{background:rgba(255,138,61,.16);color:var(--acc)}
body.s-err .pill{background:rgba(255,95,95,.16);color:var(--err)}
.now{font-size:58px;line-height:1.05;font-weight:600;letter-spacing:-.02em;margin-top:10px}
.now span{font-size:24px;font-weight:400;color:var(--mut);margin-left:4px}
.hint{color:var(--mut);font-size:13px;margin-bottom:4px}
.hint.bad{color:var(--err)}
.id{font-size:11.5px;color:#6c7a8b;letter-spacing:.08em;margin-bottom:14px}
details{margin-top:12px;border-top:1px solid var(--line);padding-top:6px}
summary{cursor:pointer;list-style:none;color:var(--mut);font-size:13.5px;padding:8px 0;user-select:none}
summary::-webkit-details-marker{display:none}
summary:after{content:"›";float:right;font-size:20px;line-height:14px;transition:.2s;color:#5d6c7d}
details[open] summary:after{transform:rotate(90deg)}
label{display:block;font-size:12px;color:var(--mut);line-height:1.3;margin-bottom:8px}
input[type=text],input[type=password],input[type=number],select{width:100%;margin-top:5px;
background:#11161d;border:1px solid var(--line);border-radius:10px;color:var(--txt);
padding:10px;font-size:15px;font-family:inherit;color-scheme:dark}
select{appearance:none}
input:focus,select:focus{outline:none;border-color:#3d5a7a}
.save{width:100%;padding:12px;border-radius:12px;border:0;background:#2b3949;color:var(--txt);
font-size:14.5px;font-weight:600;cursor:pointer;margin-top:4px}
.ok{font-size:12.5px;color:var(--ok);text-align:center;min-height:16px;margin-top:6px;opacity:0;transition:.25s}
.ok.show{opacity:1}
.mini{display:block;width:100%;padding:10px;border-radius:10px;border:1px solid var(--line);background:#1a222c;
color:var(--txt);font-size:13px;cursor:pointer;margin-bottom:8px}
.foot{margin-top:14px;padding-top:10px;border-top:1px solid var(--line);
font-size:11.5px;color:#6c7a8b;text-align:center;line-height:1.7}
.warn{background:rgba(255,138,61,.1);border:1px solid rgba(255,138,61,.3);color:#ffb27a;
border-radius:12px;padding:10px 12px;font-size:12.5px;margin-top:10px;display:none}
.warn.show{display:block}
.note{font-size:12px;color:#6c7a8b;margin-top:8px}
</style>
</head>
<body>
<div class="card">
  <header>
    <div class="title">Датчик · комната</div>
    <div class="pill" id="pill">связь…</div>
  </header>

  <div class="now" id="tnow">--.-<span>°C</span></div>
  <div class="hint" id="note">дополнительный датчик</div>
  <div class="id" id="idline">ID —</div>

  <div class="warn" id="warn"></div>

  <details id="sett">
    <summary>Настройки</summary>
    <label>Коррекция, °C<input id="offset" type="number" step="0.1" min="-10" max="10"></label>
    <button class="save" id="save">Сохранить</button>
    <div class="ok" id="ok1">Сохранено</div>
    <div class="note">Имя этого датчика задаётся на основном блоке.</div>
  </details>

  <details id="wifi">
    <summary>Wi-Fi</summary>
    <button class="mini" id="scan">Найти сети</button>
    <select id="nets"><option value="">— выберите сеть —</option></select>
    <div style="height:8px"></div>
    <input id="ssid" type="text" placeholder="Имя сети (SSID)" maxlength="32">
    <div style="height:8px"></div>
    <input id="pass" type="password" placeholder="Пароль" maxlength="63">
    <div style="height:10px"></div>
    <button class="save" id="wset">Сохранить и подключиться</button>
    <div class="ok" id="ok2">Подключаюсь…</div>

    <div style="border-top:1px solid var(--line);margin:10px 0 6px"></div>
    <button class="mini" id="apmode">Включить точку доступа</button>
    <button class="mini" id="forget" style="color:#ff8f8f">Забыть сеть и перезагрузить</button>
    <div class="ok" id="ok3"></div>
  </details>

  <div class="foot">
    <div id="fl1">—</div>
    <div id="fl2">—</div>
  </div>
</div>

<script>
var $=function(i){return document.getElementById(i)};
var st=null;

function fmtUp(s){
  var d=Math.floor(s/86400), h=Math.floor(s%86400/3600), m=Math.floor(s%3600/60);
  var r='';
  if(d) r+=d+' д ';
  if(h||d) r+=h+' ч ';
  return r+m+' мин';
}

function render(){
  if(!st) return;
  var ok=!!st.sensor;
  document.body.className='s-'+(ok?'on':'err');
  $('pill').textContent=ok?'НОРМА':'НЕТ ДАТЧИКА';
  $('tnow').innerHTML=(ok && st.t!==null && st.t!==undefined ? Number(st.t).toFixed(1) : '--.-')+'<span>°C</span>';
  $('note').textContent=ok?'дополнительный датчик':'датчик DS18B20 не отвечает';
  $('note').className='hint'+(ok?'':' bad');
  $('idline').textContent='ID '+(st.id||'—');
  if(document.activeElement!==$('offset')) $('offset').value=Number(st.offset).toFixed(1);

  var w='';
  if(st.ap && st.ip.indexOf('192.168.4.')===0){
    w='Точка доступа «'+(st.apssid||'Termostat')+'», пароль '+(st.appass||'12345678')+', адрес '+st.ip;
  } else if(st.ap){
    w='Точка доступа включена. Адрес в домашней сети: '+st.ip;
  }
  $('warn').textContent=w;
  $('warn').className='warn'+(w?' show':'');

  $('fl1').textContent = st.ssid + (st.rssi? ' · '+st.rssi+' dBm':'') + ' · '+st.ip;
  $('fl2').textContent = 'работает '+fmtUp(st.up)+' · v'+st.ver;
}

function poll(){
  fetch('/api/state',{cache:'no-store'}).then(function(r){return r.json()})
    .then(function(j){ st=j; render(); })
    .catch(function(){ document.body.className='s-err'; $('pill').textContent='НЕТ СВЯЗИ'; });
}

$('save').onclick=function(){
  var v=parseFloat($('offset').value);
  if(isNaN(v)) return;
  fetch('/api/set?offset='+v,{cache:'no-store'}).then(function(r){return r.json()})
    .then(function(j){
      st=j; render();
      $('ok1').className='ok show';
      setTimeout(function(){ $('ok1').className='ok'; },1500);
    });
};

$('scan').onclick=function(){
  $('scan').textContent='Сканирую…';
  fetch('/api/scan').then(function(r){return r.json()}).then(function(list){
    var sel=$('nets'); sel.innerHTML='<option value="">— выберите сеть —</option>';
    list.forEach(function(n){
      var o=document.createElement('option');
      o.value=n.n; o.textContent=n.n+' ('+n.r+' dBm)'+(n.e?' *':'');
      sel.appendChild(o);
    });
    $('scan').textContent='Найти сети';
  }).catch(function(){ $('scan').textContent='Ошибка, повторите'; });
};

$('nets').onchange=function(){ if(this.value) $('ssid').value=this.value; };

function wifiPoll(n){
  if(n>22){
    $('ok2').textContent='Не удалось подключиться — проверьте пароль и диапазон 2.4 ГГц';
    $('ok2').className='ok show';
    return;
  }
  fetch('/api/state',{cache:'no-store'}).then(function(r){return r.json()}).then(function(j){
    if(j.ip && j.ip.indexOf('192.168.4.')!==0){
      $('ok2').textContent='Готово: '+j.ip+' — теперь переключите телефон в домашнюю сеть';
      $('ok2').className='ok show';
      return;
    }
    $('ok2').textContent='Подключаюсь к сети…';
    $('ok2').className='ok show';
    setTimeout(function(){ wifiPoll(n+1); },2000);
  }).catch(function(){ setTimeout(function(){ wifiPoll(n+1); },2000); });
}

$('wset').onclick=function(){
  var s=$('ssid').value.trim();
  if(!s){ alert('Укажите имя сети'); return; }
  if($('pass').value.length>0 && $('pass').value.length<8){ alert('Пароль короче 8 символов'); return; }
  $('ok2').textContent='Подключаюсь…';
  $('ok2').className='ok show';
  fetch('/api/wifi?ssid='+encodeURIComponent(s)+'&pass='+encodeURIComponent($('pass').value))
    .then(function(){ wifiPoll(0); });
};

$('apmode').onclick=function(){
  fetch('/api/apmode',{cache:'no-store'}).then(function(r){return r.json()}).then(function(j){
    $('ok3').textContent='Точка доступа «'+j.apssid+'», пароль '+j.appass+' → '+j.apip;
    $('ok3').className='ok show';
  }).catch(function(){ $('ok3').textContent='Не получилось'; $('ok3').className='ok show'; });
};

$('forget').onclick=function(){
  if(!confirm('Удалить сохранённую сеть? После перезагрузки устройство поднимет точку доступа, и Wi-Fi нужно будет указать заново.')) return;
  $('ok3').textContent='Стираю настройки и перезагружаю…';
  $('ok3').className='ok show';
  fetch('/api/forget',{cache:'no-store'}).then(function(){ setTimeout(poll,4000); });
};

poll(); setInterval(poll,3000);
</script>
</body>
</html>
)=====";

#endif

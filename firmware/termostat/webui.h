#pragma once

// Страница устройства. Лежит в flash (PROGMEM), отдаётся по GET /
// Вся логика — в termostat.ino, страница только читает /api/state
// и пишет в /api/set и /api/wifi.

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
.note{min-height:18px;font-size:12.5px;color:var(--mut);text-align:center;margin:6px 0 2px}
details{margin-top:12px;border-top:1px solid var(--line);padding-top:6px}
summary{cursor:pointer;list-style:none;color:var(--mut);font-size:13.5px;padding:8px 0;user-select:none}
summary::-webkit-details-marker{display:none}
summary:after{content:"›";float:right;font-size:20px;line-height:14px;transition:.2s;color:#5d6c7d}
details[open] summary:after{transform:rotate(90deg)}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin:4px 0 10px}
label{display:block;font-size:12px;color:var(--mut);line-height:1.3}
input[type=number],input[type=text],input[type=password],select{width:100%;margin-top:5px;
background:#11161d;border:1px solid var(--line);border-radius:10px;color:var(--txt);
padding:10px;font-size:15px;font-family:inherit}
select{appearance:none}
input:focus,select:focus{outline:none;border-color:#3d5a7a}
.chk{display:flex;align-items:center;gap:9px;font-size:14px;color:var(--txt);margin:6px 0 10px}
.chk input{width:20px;height:20px;accent-color:var(--acc);margin:0}
.save{width:100%;padding:12px;border-radius:12px;border:0;background:#2b3949;color:var(--txt);
font-size:14.5px;font-weight:600;cursor:pointer;margin-top:4px}
.save:active{background:#35475b}
.ok{font-size:12.5px;color:var(--ok);text-align:center;min-height:16px;margin-top:6px;padding-bottom:2px;opacity:0;transition:.25s}
.ok.show{opacity:1}
.mini{display:block;width:100%;padding:10px;border-radius:10px;border:1px solid var(--line);background:#1a222c;
color:var(--txt);font-size:13px;cursor:pointer;margin-bottom:8px}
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
    <div class="title">Термостат</div>
    <div class="pill" id="pill">связь…</div>
  </header>

  <div class="now" id="tnow">--.-<span>°C</span></div>
  <div class="hint">сейчас в комнате</div>

  <div class="setter">
    <button class="round" id="minus" aria-label="минус">−</button>
    <div class="target"><b id="tset">--.-</b><span>°C</span><em>цель</em></div>
    <button class="round" id="plus" aria-label="плюс">+</button>
  </div>

  <input type="range" id="slider" min="5" max="30" step="0.5" value="21">

  <div class="modes">
    <button class="tab" id="bHeat">Обогрев</button>
    <button class="tab" id="bOff">Выключено</button>
  </div>

  <div class="note" id="note"></div>
  <div class="warn" id="warn"></div>

  <details id="sett">
    <summary>Настройки</summary>
    <div class="grid">
      <label>Гистерезис, °C<input id="hyst" type="number" step="0.1" min="0.1" max="3"></label>
      <label>Мин. работа, мин<input id="minon" type="number" step="1" min="0" max="30"></label>
      <label>Мин. пауза, мин<input id="minoff" type="number" step="1" min="0" max="60"></label>
      <label>Коррекция, °C<input id="offset" type="number" step="0.1" min="-3" max="3"></label>
    </div>
    <button class="save" id="save">Сохранить настройки</button>
    <div class="ok" id="ok1">Сохранено</div>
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

function setPill(){
  if(!st) return;
  var c='off', t='ВЫКЛЮЧЕН';
  if(!st.sensor){ c='err'; t='НЕТ ДАТЧИКА'; }
  else if(st.relay){ c='hot'; t='ГРЕЕТ'; }
  else if(st.mode===0){ c='off'; t='ВЫКЛЮЧЕН'; }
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

function render(){
  if(!st) return;
  setPill();
  $('tnow').innerHTML = (st.sensor? st.t.toFixed(1) : '--.-') + '<span>°C</span>';
  if(Date.now()>lock){
    $('tset').textContent = st.target.toFixed(1);
    $('slider').value = st.target;
  }
  $('bHeat').className = 'tab' + (st.mode===1?' active':'');
  $('bOff').className  = 'tab' + (st.mode===0?' active':'');

  var n='';
  if(!st.sensor) n='Датчик DS18B20 не отвечает';
  else if(st.relay) n='Горелка работает';
  else if(st.min_off_left>0 && st.mode===1) n='Пауза перед включением: '+fd(st.min_off_left);
  else if(st.mode===0) n='Обогрев отключён';
  else n='Температура в норме';
  $('note').textContent=n;

  var w='';
  if(st.ap && st.ip.indexOf('192.168.4.')===0){
    w='Точка доступа «'+(st.apssid||'Termostat')+'», пароль '+(st.appass||'12345678')+', адрес '+st.ip+'. Домашнюю сеть найти не удалось.';
  } else if(st.ap){
    w='Точка доступа включена. Адрес в домашней сети: '+st.ip;
  }
  $('warn').textContent=w;
  $('warn').className='warn'+(w?' show':'');

  $('fl1').textContent = st.ssid + (st.rssi? ' · '+st.rssi+' dBm':'') + ' · '+st.ip;
  $('fl2').textContent = 'работает '+fmtUp(st.up)+' · v'+st.ver;

  if(document.activeElement!==$('hyst')){
    $('hyst').value = st.hyst.toFixed(1);
    $('minon').value = Math.round(st.minon/60);
    $('minoff').value = Math.round(st.minoff/60);
    $('offset').value = st.offset.toFixed(1);
  }
}

function fd(s){ var m=Math.floor(s/60), r=s%60; return m+':'+(r<10?'0':'')+r; }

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
  v=Math.max(5,Math.min(30,Math.round(v*2)/2));
  lock=Date.now()+1600;
  $('tset').textContent=v.toFixed(1);
  $('slider').value=v;
  send('target='+v);
}

$('minus').onclick=function(){ setTarget((st?st.target:21)-0.5); };
$('plus').onclick =function(){ setTarget((st?st.target:21)+0.5); };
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
  send(q).then(function(){ $('ok1').className='ok show';
    setTimeout(function(){ $('ok1').className='ok'; },1500); });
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

poll(); timer=setInterval(poll,3000);
</script>
</body>
</html>
)=====";

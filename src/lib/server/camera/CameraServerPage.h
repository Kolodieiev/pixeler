#pragma once

static constexpr char CAMERA_SERVER_PAGE[] = R"CAMERA(<!doctype html>
<html lang="uk">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Камера</title>
<style>
:root{color-scheme:dark;font-family:system-ui,sans-serif;background:#101522;color:#ecf0f9}
*{box-sizing:border-box}
body{margin:0;height:100vh;height:100dvh;display:flex;flex-direction:column}
header{background:#192236;padding:.7rem 1rem;display:flex;align-items:center;gap:1rem;flex:none}
h1{font-size:1.1rem;margin:0 auto 0 0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-width:0}
nav{display:flex;gap:.4rem;overflow-x:auto;scrollbar-width:thin}
button,select,input{font:inherit}
button,select{background:#273650;color:inherit;border:1px solid #465777;border-radius:.5rem;padding:.55rem .7rem}
button{cursor:pointer;touch-action:manipulation}
button:hover,button.active{background:#3e5c91}
nav button{white-space:nowrap}
main{width:100%;max-width:1600px;min-height:0;flex:1;margin:auto;padding:.75rem}
.panel{display:none;height:100%;min-height:0;overflow-y:auto}
.panel.active{display:block}
#live.active{display:grid;grid-template-columns:minmax(185px,230px) minmax(0,1fr) minmax(150px,190px);grid-template-rows:minmax(0,1fr);gap:.75rem;overflow:hidden}
.video{grid-column:2;grid-row:1;min-width:0;min-height:0;background:#000;display:grid;place-items:center;overflow:hidden;border-radius:.8rem}
.video img{width:100%;height:100%;object-fit:contain;grid-area:1/1}
.video span{grid-area:1/1;color:#aaa;text-align:center}
.card{background:#192236;border:1px solid #293751;border-radius:.8rem;padding:.9rem;min-width:0}
.quick-card{grid-column:1;grid-row:1;overflow-y:auto}
.move-card{grid-column:3;grid-row:1}
.grid{display:flex;gap:.75rem;flex-wrap:wrap;align-items:flex-start}
.grid .card{flex:1 1 280px}
.card h2{font-size:1rem;margin:0 0 .8rem}
.field{display:flex;align-items:center;justify-content:space-between;gap:.5rem;margin:.65rem 0}
.field select,.field input[type=range]{max-width:55%;min-width:0}
.field-resolution{align-items:stretch;flex-direction:column;gap:.3rem}
#quick .field-resolution select{width:100%;max-width:none}
.field input[type=checkbox]{width:1.3rem;height:1.3rem;accent-color:#7da9ff;flex:none}
.capture{display:flex;flex-wrap:wrap;gap:.4rem;margin-top:.8rem}
.capture button:disabled{opacity:.5;cursor:not-allowed}
#record-status{display:block;margin-top:.4rem}
.pad{display:grid;grid-template-columns:repeat(3,minmax(0,2.8rem));gap:.25rem;justify-content:center}
.pad button{min-width:0;min-height:2.8rem;padding:.35rem}
#message:not(:empty){position:fixed;z-index:2;bottom:1rem;left:50%;transform:translateX(-50%);max-width:calc(100% - 2rem);padding:.65rem 1rem;border:1px solid #a74d4d;border-radius:.6rem;background:#502b32;color:#ffe1dc;box-shadow:0 4px 20px #0008}
small{color:#9baac2}
@media(max-width:760px){
 header{padding:.5rem .65rem;gap:.4rem;flex-direction:column;align-items:stretch}
 h1{font-size:1rem;margin:0}
 nav{flex:none}
 nav button{padding:.45rem .6rem;font-size:.85rem}
 main{padding:.5rem}
 #live.active{grid-template-columns:minmax(0,1fr) minmax(120px,150px);grid-template-rows:minmax(0,1fr) auto;gap:.5rem}
 .video{grid-column:1 / -1;grid-row:1}
 .quick-card{grid-column:1;grid-row:2;overflow:visible}
 .move-card{grid-column:2;grid-row:2}
 .card{padding:.6rem}
 .card h2{font-size:.9rem;margin:0 0 .4rem}
 #quick .field{margin:.25rem 0;min-height:2rem;font-size:.85rem}
 #quick select{padding:.3rem;max-width:55%}
 .move-card p{display:none}
 .pad{grid-template-columns:repeat(3,minmax(0,2.5rem))}
 .pad button{min-height:2.5rem}
}
@media(max-width:350px){
 #live.active{grid-template-columns:minmax(0,1fr) 108px}
 .pad{grid-template-columns:repeat(3,minmax(0,2rem))}
 .pad button{min-height:2.3rem}
}
@media(max-height:420px){
 #live.active{overflow-y:auto;grid-template-rows:minmax(180px,1fr) auto}
}
</style>
</head>
<body>
<header><h1>◉ <span id="camera-name">Камера</span></h1><nav>
<button class="active" data-tab="live">Трансляція</button><button data-tab="image">Зображення</button>
<button data-tab="sensor">Сенсор</button><button data-tab="other">Додатково</button>
</nav></header>
<main><div id="message" role="status"></div>
<section id="live" class="panel active">
<div class="video"><span id="missing">Зображення відсутнє</span><img id="frame" alt="" hidden></div>
<div class="card quick-card"><h2>Основні налаштування</h2><div id="quick"></div>
<div class="capture"><button id="photo" disabled>Зберегти фото</button><button id="record" disabled>Записати відео</button></div>
<small id="record-status" role="status"></small></div>
<div class="card move-card"><h2>Поворот</h2><div class="pad">
<span></span><button data-move="tilt" data-value="1" aria-label="Вгору">▲</button><span></span>
<button data-move="pan" data-value="-1" aria-label="Ліворуч">◀</button><span></span><button data-move="pan" data-value="1" aria-label="Праворуч">▶</button>
<span></span><button data-move="tilt" data-value="-1" aria-label="Вниз">▼</button><span></span>
</div><p><small>Кожне натискання — окрема команда руху.</small></p></div>
</section>
<section id="image" class="panel"><div class="grid"><div class="card"><h2>Зображення</h2><div id="image-controls"></div></div><div class="card"><h2>Баланс білого</h2><div id="white-controls"></div></div></div></section>
<section id="sensor" class="panel"><div class="grid"><div class="card"><h2>Експозиція</h2><div id="exposure-controls"></div></div><div class="card"><h2>Підсилення</h2><div id="gain-controls"></div></div></div></section>
<section id="other" class="panel"><div class="grid"><div class="card"><h2>Обробка та орієнтація</h2><div id="other-controls"></div></div></div></section>
</main>
<script>
'use strict';
const controls=[
['quick','resolution','Роздільна здатність','select',[]],
['quick','zoom','Зум','select',[[1,'1×'],[2,'2×'],[3,'3×'],[4,'4×']]],
['quick','light','Підсвітка','check'],['quick','ir_light','ІЧ-підсвітка','check'],
['image-controls','quality','Якість JPEG (менше — краще)','range',4,63],
['image-controls','brightness','Яскравість','range',-2,2],['image-controls','contrast','Контраст','range',-2,2],
['image-controls','saturation','Насиченість','range',-2,2],['image-controls','sharpness','Різкість','range',-2,2],
['image-controls','special_effect','Ефект','select',[[0,'Немає'],[1,'Негатив'],[2,'Відтінки сірого'],[3,'Червоний'],[4,'Зелений'],[5,'Синій'],[6,'Сепія']]],
['white-controls','white_balance','Автобаланс білого','check'],['white-controls','awb_gain','Корекція балансу білого','check'],
['white-controls','wb_mode','Режим балансу білого','select',[[0,'Авто'],[1,'Сонце'],[2,'Хмарно'],[3,'Офіс'],[4,'Лампа']]],
['exposure-controls','exposure','Автоекспозиція','check'],['exposure-controls','aec2','AEC DSP','check'],
['exposure-controls','ae_level','Рівень експозиції','range',-2,2],['exposure-controls','aec_value','Експозиція','range',0,1200],
['gain-controls','gain','Автопідсилення','check'],['gain-controls','agc_gain','Підсилення','range',0,30],
['gain-controls','gain_ceiling','Межа підсилення','select',[[0,'2×'],[1,'4×'],[2,'8×'],[3,'16×'],[4,'32×'],[5,'64×'],[6,'128×']]],
['other-controls','bpc','Корекція чорних пікселів','check'],['other-controls','wpc','Корекція білих пікселів','check'],
['other-controls','raw_gma','Гамма','check'],['other-controls','lenc','Корекція об’єктива','check'],
['other-controls','h_mirror','Дзеркально по горизонталі','check'],['other-controls','v_flip','Перевернути','check'],
['other-controls','dcw','Масштабування DCW','check'],['other-controls','colorbar','Тестові смуги','check']];
const fields={}; let state={}; let busy=false; let objectUrl=null; let currentFrame=null; let messageTimer;
let recorder=null; let recordStream=null; let recordCanvas=null; let recordChunks=[]; let recordFailed=false;
const photoButton=document.getElementById('photo'), recordButton=document.getElementById('record'), recordStatus=document.getElementById('record-status');
const recordingSupported=typeof MediaRecorder!=='undefined'&&typeof HTMLCanvasElement.prototype.captureStream==='function';
function message(text){const el=document.getElementById('message');el.textContent=text;clearTimeout(messageTimer);messageTimer=setTimeout(()=>el.textContent='',5000)}
function download(blob,extension){
 const url=URL.createObjectURL(blob), link=document.createElement('a');
 link.href=url;link.download=`camera-${new Date().toISOString().replace(/[:.]/g,'-')}.${extension}`;
 document.body.append(link);link.click();link.remove();setTimeout(()=>URL.revokeObjectURL(url),60000);
}
photoButton.onclick=()=>{
 if(!currentFrame)return;
 const extensions={'image/jpeg':'jpg','image/png':'png','image/webp':'webp','image/gif':'gif','image/svg+xml':'svg'};
 download(currentFrame,extensions[currentFrame.type.split(';')[0].toLowerCase()]||'bin');
};
function drawRecordingFrame(image){
 if(!recordCanvas)return;
 const context=recordCanvas.getContext('2d');
 const scale=Math.min(recordCanvas.width/image.naturalWidth,recordCanvas.height/image.naturalHeight);
 const width=image.naturalWidth*scale, height=image.naturalHeight*scale;
 context.fillStyle='black';context.fillRect(0,0,recordCanvas.width,recordCanvas.height);
 context.drawImage(image,(recordCanvas.width-width)/2,(recordCanvas.height-height)/2,width,height);
}
recordButton.onclick=()=>{
 if(recorder){
  if(recorder.state!=='inactive'){recordButton.disabled=true;recordStatus.textContent='Збереження відео…';recorder.stop()}
  return;
 }
 const image=document.getElementById('frame');
 if(!recordingSupported||!currentFrame||!image.complete||!image.naturalWidth){message('Запис відео недоступний');return}
 try{
  recordCanvas=document.createElement('canvas');recordCanvas.width=image.naturalWidth;recordCanvas.height=image.naturalHeight;
  drawRecordingFrame(image);recordStream=recordCanvas.captureStream(10);
  const formats=['video/webm;codecs=vp8','video/webm','video/mp4'];
  const mime=typeof MediaRecorder.isTypeSupported==='function'?formats.find(type=>MediaRecorder.isTypeSupported(type)):null;
  recorder=mime?new MediaRecorder(recordStream,{mimeType:mime}):new MediaRecorder(recordStream);
  recordChunks=[];recordFailed=false;
  recorder.ondataavailable=event=>{if(event.data.size)recordChunks.push(event.data)};
  recorder.onerror=()=>{
   recordFailed=true;message('Помилка запису відео');
   if(recorder&&recorder.state!=='inactive')recorder.stop();
  };
  recorder.onstop=()=>{
   const type=recorder.mimeType||recordChunks[0]?.type||'video/webm';
   if(!recordFailed&&recordChunks.length)download(new Blob(recordChunks,{type}),type.toLowerCase().includes('mp4')?'mp4':type.toLowerCase().includes('webm')?'webm':'bin');
   else if(!recordFailed)message('Відео не містить даних');
   recordStream.getTracks().forEach(track=>track.stop());recordStream=null;recordCanvas=null;recorder=null;recordChunks=[];
   recordButton.textContent='Записати відео';recordButton.disabled=!currentFrame;recordStatus.textContent='';
  };
  recorder.start(1000);recordButton.textContent='Стоп';recordStatus.textContent='● Запис триває';
 }catch(e){
  if(recordStream)recordStream.getTracks().forEach(track=>track.stop());
  recordStream=null;recordCanvas=null;recorder=null;recordChunks=[];message('Не вдалося розпочати запис відео');
 }
};
async function command(name,value){
 try{const body=new URLSearchParams({name,value:String(value)});const response=await fetch('/api/control',{method:'POST',body,cache:'no-store'});
 if(!response.ok)throw Error();if(state[name])state[name].value=value;return true}
 catch(e){message('Помилка операції');return false}
}
for(const [group,name,title,type,a,b] of controls){
 const label=document.createElement('label');label.className=name==='resolution'?'field field-resolution':'field';const text=document.createElement('span');text.textContent=title;label.append(text);
 const input=document.createElement(type==='select'?'select':'input');input.dataset.name=name;
 if(type==='select'){for(const [v,t] of a){const option=document.createElement('option');option.value=v;option.textContent=t;input.append(option)}}
 else{input.type=type==='check'?'checkbox':'range';if(type==='range'){input.min=a;input.max=b;input.step=1}}
 if(name==='resolution')input.disabled=true;
 label.append(input);document.getElementById(group).append(label);fields[name]=input;
 input.addEventListener('change',async()=>{const value=type==='check'?Number(input.checked):Number(input.value);input.disabled=true;
 if(!await command(name,value))render(name);input.disabled=false});
}
function render(name){const el=fields[name], entry=state[name];if(!el||!entry)return;
 if(el.type==='checkbox')el.checked=!!entry.value;else el.value=String(entry.value);
 el.title=entry.available?'':'Функція не підтримується';}
async function loadName(){try{const response=await fetch('/api/name',{cache:'no-store'});if(!response.ok)throw Error();const name=await response.text();document.getElementById('camera-name').textContent=name;document.title=name}
 catch(e){message('Не вдалося отримати назву камери')}}
async function loadState(){try{const response=await fetch('/api/state',{cache:'no-store'});if(!response.ok)throw Error();state=await response.json();
 const select=fields.resolution;select.replaceChildren();state.resolutions.forEach(([width,height],index)=>{const option=document.createElement('option');option.value=index;option.textContent=`${width}×${height}`;select.append(option)});select.disabled=false;Object.keys(fields).forEach(render)}
 catch(e){message('Не вдалося отримати налаштування')}}
document.querySelectorAll('[data-tab]').forEach(button=>button.onclick=()=>{
 document.querySelectorAll('[data-tab],.panel').forEach(el=>el.classList.remove('active'));
 button.classList.add('active');document.getElementById(button.dataset.tab).classList.add('active')});
document.querySelectorAll('[data-move]').forEach(button=>button.onclick=()=>command(button.dataset.move,Number(button.dataset.value)));
async function updateFrame(){
 if(busy)return;busy=true;
 try{const response=await fetch('/api/frame',{cache:'no-store'});if(!response.ok)throw Error();const blob=await response.blob();
 const next=URL.createObjectURL(blob);const image=document.getElementById('frame');
 await new Promise((resolve,reject)=>{image.onload=resolve;image.onerror=reject;image.src=next}).catch(e=>{URL.revokeObjectURL(next);throw e});
  if(objectUrl)URL.revokeObjectURL(objectUrl);objectUrl=next;currentFrame=blob;image.hidden=false;document.getElementById('missing').hidden=true;
  photoButton.disabled=false;if(!recorder)recordButton.disabled=!recordingSupported;else{
   try{drawRecordingFrame(image)}catch(e){recordFailed=true;message('Помилка запису відео');if(recorder.state!=='inactive')recorder.stop()}
  }}
  catch(e){document.getElementById('frame').hidden=true;document.getElementById('missing').hidden=false;currentFrame=null;photoButton.disabled=true;if(!recorder)recordButton.disabled=true}
 finally{busy=false;setTimeout(updateFrame,150)}
}
loadName();loadState();updateFrame();
</script></body></html>)CAMERA";

#pragma once

// The first-time setup page, served at "/" while the TV's own network (RETROTV-XXXX) is open: pick the
// home Wi-Fi, type its password, done. One file, no external resources. It uses the settings API
// (wifi/scan, wifi/add, info), which needs no pairing in this mode. Network names come from the air and
// are only ever set as text.

constexpr char SETUP_PAGE[] = R"PAGE(<!doctype html>
<html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#1d1c1a">
<title>RETROTV · Wi-Fi</title>
<style>
:root{--bg:#1d1c1a;--card:#2c2a26;--ink:#ece6da;--dim:#b5ada1;--acc:#f0a92e;--ok:#b3c6a0;--bad:#e3593d;--line:#ffffff26}
*{box-sizing:border-box}
body{margin:0;min-height:100vh;background:var(--bg);color:var(--ink);font:16px/1.35 system-ui,-apple-system,sans-serif;
padding:24px 16px calc(24px + env(safe-area-inset-bottom));display:flex;justify-content:center}
main{width:100%;max-width:380px}
h1{font-size:13px;letter-spacing:.34em;color:var(--dim);margin:0 0 6px}
h2{font-size:22px;margin:0 0 18px}
p{color:var(--dim);margin:0 0 14px}
ul{list-style:none;margin:0 0 14px;padding:0}
li button{width:100%;display:flex;justify-content:space-between;gap:12px;text-align:left;margin-bottom:8px;padding:14px;
border:1px solid var(--line);border-radius:12px;background:var(--card);color:inherit;font:inherit}
li button[aria-pressed=true]{border-color:var(--acc);outline:2px solid var(--acc)}
li small{color:var(--dim);white-space:nowrap}
input{width:100%;margin:0 0 12px;padding:14px;border:1px solid var(--line);border-radius:12px;background:#141312;color:inherit;font:inherit}
.go{width:100%;padding:16px;border:0;border-radius:12px;background:var(--acc);color:#2a1a05;font:inherit;font-weight:700}
.go:disabled{opacity:.5}
button:focus-visible,input:focus-visible{outline:3px solid var(--acc);outline-offset:2px}
#msg{min-height:3em;margin-top:14px;color:var(--dim)}
#msg.ok{color:var(--ok)}#msg.bad{color:var(--bad)}
</style></head><body><main>
<h1>RETROTV</h1>
<h2>Conecta la tele a tu Wi-Fi</h2>
<p id="hint">Buscando redes&hellip;</p>
<ul id="nets"></ul>
<form id="f" autocomplete="off">
<input id="ssid" aria-label="Nombre de la red" placeholder="Nombre de la red" maxlength="32" autocapitalize="none" spellcheck="false" required>
<input id="pass" type="password" aria-label="Contrase&ntilde;a" placeholder="Contrase&ntilde;a (8 a 63 caracteres)" maxlength="63" autocomplete="off">
<button class="go" id="go">Conectar</button>
</form>
<div id="msg" role="status" aria-live="polite"></div>
</main>
<script>
const $=id=>document.getElementById(id);
const wait=ms=>new Promise(r=>setTimeout(r,ms));
function msg(t,c){const m=$('msg');m.textContent=t;m.className=c||''}
async function api(p,body){
const r=await fetch('/api/config/'+p,body===undefined?{}:{method:'POST',headers:{'X-RETROTV':'1','Content-Type':'application/json'},body:JSON.stringify(body)});
const d=await r.json().catch(()=>({}));if(!r.ok)throw new Error(d.error||String(r.status));return d}
function show(list){const ul=$('nets');ul.textContent='';
$('hint').textContent=list.length?'Elige tu red (solo 2,4 GHz) o escribe su nombre:':'No veo redes de 2,4 GHz. Escribe el nombre de la tuya:';
for(const n of list){const li=document.createElement('li'),b=document.createElement('button'),a=document.createElement('span'),s=document.createElement('small');
b.type='button';a.textContent=n.ssid;s.textContent=(n.secure?'🔒 ':'')+n.rssi+' dBm';b.append(a,s);
b.onclick=()=>{$('ssid').value=n.ssid;for(const x of ul.querySelectorAll('button'))x.setAttribute('aria-pressed',x===b);$('pass').focus()};
li.append(b);ul.append(li)}}
async function scan(){
for(let t=0;t<4;t++){try{await api('wifi/scan',{});break}catch(e){if(t==3)return show([]);await wait(2000)}}
for(let i=0;i<15;i++){await wait(1000);try{const d=await api('wifi/scan');if(d.done)return show(d.networks)}catch(e){}}
show([])}
function done(d){const u='http://'+d.ip+'/';
msg('¡Listo! La tele está en '+d.ssid+'. En cuanto tu móvil vuelva a tu Wi-Fi se abre el mando; si no, pulsa el botón.','ok');
$('f').hidden=true;$('nets').hidden=true;$('hint').hidden=true;
const a=document.createElement('a');a.href=u;a.className='go';a.textContent='Abrir el mando';
a.style.cssText='display:block;text-align:center;text-decoration:none;margin-top:14px';$('msg').after(a);
// the phone is still on the TV's own network: try the new address until it answers, then go there
(async()=>{for(;;){await wait(2000);try{await fetch(u+'api/state',{mode:'no-cors',cache:'no-store'});location.href=u;return}catch(e){}}})()}
$('f').onsubmit=async e=>{e.preventDefault();const go=$('go');go.disabled=true;msg('Guardando…');
try{await api('wifi/add',{ssid:$('ssid').value,password:$('pass').value})}
catch(x){go.disabled=false;return msg(x.message=='invalid values'?'Revisa el nombre y la contraseña (8 a 63 caracteres).':'La tele no responde: '+x.message,'bad')}
msg('Conectando la tele a '+$('ssid').value+'…');
for(let i=0;i<20;i++){await wait(1500);let d;
try{d=await api('info')}catch(x){return msg('La tele ha cambiado de red. Si en su pantalla pone WI-FI OK, ya está: vuelve a tu Wi-Fi y abre http://retrotv.local','ok')}
if(d.wifi=='OK')return done(d);
if(d.wifi=='OFFLINE'){go.disabled=false;return msg('No ha podido conectar. Revisa la contraseña y que sea una red de 2,4 GHz.','bad')}}
go.disabled=false;msg('Tarda demasiado. Mira la pantalla de la tele o prueba otra vez.','bad')};
scan();
</script></body></html>
)PAGE";

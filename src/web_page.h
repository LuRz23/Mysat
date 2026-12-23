// Page servie sur http://cupola.local : état, réglages, journal, actions.
#pragma once
#include <pgmspace.h>

static const char kWebPage[] PROGMEM = R"HTML(<!doctype html>
<html lang="fr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Cupola</title>
<style>
:root{color-scheme:dark}
body{font-family:system-ui,sans-serif;background:#0e0f12;color:#e8eaed;margin:0;padding:16px;max-width:640px;margin:auto}
h1{font-size:1.4rem}h2{font-size:1rem;color:#ffa000;margin-top:28px}
table{width:100%;border-collapse:collapse}td{padding:4px 0;vertical-align:top}td:first-child{color:#9aa4b2;width:45%}
label{display:flex;justify-content:space-between;align-items:center;gap:12px;padding:6px 0}
input[type=number]{width:110px;padding:6px;background:#1c1e24;color:inherit;border:1px solid #333;border-radius:6px}
button{padding:10px 14px;margin:6px 6px 0 0;border:0;border-radius:8px;background:#ffa000;color:#111;font-weight:600}
button.quiet{background:#2a2d35;color:#e8eaed}
pre{background:#1c1e24;padding:10px;border-radius:8px;overflow:auto;font-size:.8rem;white-space:pre-wrap}
#msg{min-height:1.4em;color:#9aa4b2}
</style></head><body>
<h1>Cupola</h1>
<h2>État</h2><table id="status"></table>
<h2>Réglages</h2>
<form id="form">
<label>Latitude (°)<input type="number" step="0.0001" name="lat"></label>
<label>Longitude (°)<input type="number" step="0.0001" name="lon"></label>
<label>Altitude (m)<input type="number" step="1" name="altM"></label>
<label>Longitude de MTG-I2 (° Est)<input type="number" step="0.01" name="mtgI2Lon"></label>
<label>Direction de la LED 0 (°, 0 = nord)<input type="number" step="1" min="0" max="360" name="ringNorthOffset"></label>
<label>Anneau numéroté dans le sens horaire<input type="checkbox" name="ringClockwise"></label>
<label>Luminosité de l'anneau (0 à 76)<input type="number" step="1" min="0" max="76" name="ringBrightness"></label>
<label>Luminosité de l'écran (10 à 255)<input type="number" step="1" min="10" max="255" name="screenBrightness"></label>
<label>Suivre la lumière de la pièce (capteur VEML7700)<input type="checkbox" name="autoLight"></label>
<label>Veille nuit : début (heure)<input type="number" step="1" min="0" max="23" name="nightStart"></label>
<label>Veille nuit : fin (heure)<input type="number" step="1" min="0" max="23" name="nightEnd"></label>
<label>Écran la nuit (0 = éteint)<input type="number" step="1" min="0" max="255" name="nightScreenBrightness"></label>
<label>Retour au mode par défaut (s)<input type="number" step="10" min="30" max="3600" name="inactivityS"></label>
<label>Durée de la veilleuse (min)<input type="number" step="5" min="5" max="180" name="nightlightMinutes"></label>
<label>ISS : seulement les passages visibles<input type="checkbox" name="issVisibleOnly"></label>
<button type="submit">Enregistrer</button>
</form>
<p id="msg"></p>
<p style="color:#9aa4b2;font-size:.85rem">Pour enregistrer ou lancer une action, le navigateur demande un identifiant (<b>cupola</b>) et un mot de passe : il est affiché sur l'objet, appui long sur la couronne puis « Réseau ».</p>
<h2>Actions</h2>
<button class="quiet" onclick="act('update','Recherche lancée, voir le journal.')">Chercher une mise à jour</button>
<button class="quiet" onclick="confirm('Redémarrer ?')&&act('restart','Redémarrage…')">Redémarrer</button>
<button class="quiet" onclick="confirm('Oublier le Wi-Fi ? Il faudra le reconfigurer avec le QR code.')&&act('wifi-reset','Wi-Fi oublié, redémarrage…')">Oublier le Wi-Fi</button>
<h2>Journal</h2><pre id="log"></pre>
<script>
const $=id=>document.getElementById(id),msg=t=>$('msg').textContent=t;
const post=(path,body)=>fetch('/api/'+path,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body||{})});
const when=s=>s>1700000000?new Date(s*1000).toLocaleString('fr-FR'):'—';
async function refresh(){
  const s=await (await fetch('/api/status')).json();
  const rows=[['Version',s.version+(s.pendingVerify?' (en cours de validation)':'')],['Démarré depuis',Math.round(s.uptimeS/60)+' min'],
    ['Heure',when(s.time)],['Wi-Fi',s.ssid+' ('+s.rssi+' dBm)'],['Adresse',s.ip],['Mémoire libre',Math.round(s.heap/1024)+' Ko, PSRAM '+Math.round(s.psram/1024)+' Ko'],
    ['Lumière ambiante',s.lux<0?'pas de capteur':Math.round(s.lux)+' lx'],['Dernière image',when(s.imageTime)],['Prochain passage ISS',when(s.issRise)+(s.issRise?(s.issVisible?' (visible)':' (non visible)'):'')],
    ['Mises à jour',s.otaUrl||'désactivées (aucune adresse configurée)']];
  $('status').innerHTML=rows.map(r=>'<tr><td>'+r[0]+'</td><td>'+r[1]+'</td></tr>').join('');
  const log=await (await fetch('/api/log')).text();
  $('log').textContent=log.trim().split('\n').map(l=>{const[t,...x]=l.split('\t');return when(+t)+'  '+x.join(' ')}).join('\n');
}
async function loadConfig(){
  const c=await (await fetch('/api/config')).json();
  for(const el of $('form').elements){if(!el.name)continue;if(el.type=='checkbox')el.checked=c[el.name];else el.value=c[el.name];}
}
$('form').onsubmit=async e=>{e.preventDefault();const body={};
  for(const el of $('form').elements){if(!el.name)continue;body[el.name]=el.type=='checkbox'?el.checked:+el.value;}
  const r=await post('config',body);msg(r.ok?'Enregistré.':r.status==401?'Mot de passe refusé.':'Refusé : une valeur est hors limites.');};
async function act(path,text){const r=await post(path);msg(r.ok?text:r.status==401?'Mot de passe refusé.':'Échec.');setTimeout(refresh,3000);}
loadConfig();refresh();setInterval(refresh,10000);
</script></body></html>)HTML";

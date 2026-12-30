(()=>{
'use strict';
const $=s=>document.querySelector(s), root=$('#root'), dlg=$('#dialog');
const esc=x=>String(x??'').replace(/[<>"'&]/g,k=>({'<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;','&':'&amp;'}[k]));
const sleep=n=>new Promise(r=>setTimeout(r,n)), enc=new TextEncoder(), size=s=>enc.encode(s).length;
const paths={
 home:'M4 22V3m0 1q4-3 8 0t8 0v10q-4 3-8 0t-8 0',devices:'M3 3h7v7H3z M14 3h7v7h-7z M3 14h7v7H3z M14 14h7v7h-7z',
 import:'M12 16V3m-5 5 5-5 5 5M3 14v6h18v-6',wifi:'M2 8q10-9 20 0M5 12q7-6 14 0M8 16q4-3 8 0M12 20h.01',
 help:'M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0M9 9c0-4 6-4 6 0 0 3-3 2-3 5M12 17v.2',
 power:'M12 2v10 M6.5 5a9 9 0 1 0 11 0',add:'M12 5v14M5 12h14',refresh:'M20 5v6h-6M4 19v-6h6M20 11a8 8 0 0 0-15-3M4 13a8 8 0 0 0 15 3',
 edit:'m4 15-1 6 6-1L21 8l-5-5zM13 6l5 5',close:'m6 6 12 12M18 6 6 18',light:'M9 18c0-4-4-4-4-9a7 7 0 0 1 14 0c0 5-4 5-4 9zM10 21h4',
 strip:'M4 17h12a5 5 0 0 0 0-10H7a3 3 0 0 0 0 6h9M4 14v6', plug:'M8 2v5m8-5v5M5 7h14v4a7 7 0 0 1-14 0zM12 18v4',
 star:'m12 2 3 6.4 7 1-5 4.9 1.2 7L12 18l-6.2 3.3L7 14.3 2 9.4l7-1z',sun:'M17 12a5 5 0 1 1-10 0 5 5 0 0 1 10 0M12 2v2m0 16v2M2 12h2m16 0h2M5 5l1 1m12 12 1 1M5 19l1-1M18 6l1-1',
 chip:'M5 5h14v14H5z M9 9h6v6H9z M9 2v3m6-3v3M2 9h3m-3 6h3m14-6h3m-3 6h3M9 19v3m6-3v3',
 mark:'M3 11 12 3l9 8v9h-5v-6h-3v6H3z M7 11h2'
};
const ico=(k,fill=false)=>`<svg width="20" height="20" viewBox="0 0 24 24" fill="${fill?'currentColor':'none'}" stroke="currentColor" stroke-width="1.85" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="${paths[k]}"/></svg>`;
const brand=`<div class="brand"><svg viewBox="0 0 24 24" fill="currentColor" aria-hidden="true"><path d="M1 3h7v6H1zm14 0h7v6h-7zM8 9h7v6H8zM1 15h7v6H1zm14 0h7v6h-7z"/></svg> C5 Ampel</div>`;
const btn=(a,t,i='',cls='')=>`<button type="button" class="${cls}" data-act="${a}">${i?ico(i):''}${t}</button>`;
const ib=(a,i,t,cls='')=>`<button type="button" class="icon ${cls}" title="${t}" aria-label="${t}" data-act="${a}">${ico(i)}</button>`;
const pages={home:'Strecke',devices:'Leuchten',import:'Import',wifi:'WLAN',help:'Hilfe'};
const roles=['Reserve','Startampel','Sektor 1','Sektor 2','Sektor 3'];
const roleField=d=>`<label>Funktion an der Strecke<select name="role">${options(roles,d.role??(filter?+filter:1))}</select></label>`;
const types=['','LSC / Tuya 3.5','Tuya 3.4','TP-Link Tapo','WLED','Shelly Gen 2+'], kinds=['Schalter / Steckdose','Farbbeleuchtung','Dimmbare Lampe'];
const icon=d=>d.kind===0?'plug':d.kind===1?'strip':'light';
const badge=d=>`<span class="badge ${d.on===1?'on':''}">${ico(icon(d))}</span>`;
const state=d=>d.on===1?'An':d.on===0?'Aus':'Ungeprüft';
let data, page='home', pick=0, filter='', room='', busy=false, paint,toastID,preview=[];
function toast(msg,bad=false){
 clearTimeout(toastID);let t=$('#toast');t.hidden=false;t.className=bad?'bad':'';t.textContent=msg;toastID=setTimeout(()=>t.hidden=true,bad?7000:3300);
}
function fail(e){
 const p=dlg.open?dlg.querySelector('.error'):null;
 if(p)p.textContent=e.message;else toast(e.message,true);
}
async function run(fn){
 if(busy)return;busy=true;$('#progress').className='busy';root.setAttribute('aria-busy','true');
 try{await fn()}catch(e){fail(e)}finally{busy=false;$('#progress').className='';root.removeAttribute('aria-busy')}
}
async function api(op,args={}){
 let response;
 try{response=await fetch('/api',{method:'POST',headers:{'X-C5':'1','Content-Type':'application/json'},cache:'no-store',body:JSON.stringify({...args,op,time:Math.floor(Date.now()/1000)}),signal:AbortSignal.timeout(op.startsWith('lsc')?60000:26000)})}
 catch{throw Error('C5 nicht erreichbar. WLAN prüfen und Seite neu laden.')}
 const obj=await response.json();
 if(!response.ok){
   let err=Error(obj.error||'C5 hat die Anfrage abgelehnt.');err.code=response.status;throw err;
 }
 return obj;
}
const liste=()=>data.devices.filter(d=>!filter||d.role===+filter);
const akt=()=>liste().find(d=>d.id===pick)||liste()[0];
const online=()=>`<span class="chip ${data.online?'green':''}"><span class="dot"></span>${data.online?'Verbunden':'Einrichtung'}</span>`;
function render(){
 if(!data)return;
 const subs={home:'C-Host · Startampeln und Sektoren',devices:'Startampel und Sektoren zuordnen',import:'Leuchten für die Strecke einrichten',wifi:'Verbindung und Zugriff einrichten',help:'Einrichten, verbinden und steuern'};
 root.innerHTML=`<aside>${brand}<nav>${Object.keys(pages).map(k=>btn('page:'+k,pages[k],k,k===page?'selected':'')).join('')}</nav>
 <footer><div class="row"><i class="dot live"></i> ESP32-C5</div><small>${data.online?'Im Heimnetz':'Einrichtungsmodus'}</small><small class="device-id">${esc(data.online?data.address:'192.168.247.1')}</small></footer></aside>
 <main><div id="inner"><div class="mobile between">${brand}${online()}</div>
 <header class="between"><div><h1>${page==='home'?'Streckensignale':pages[page]}</h1><p>${subs[page]}</p></div><div class="row">${page==='home'||page==='devices'?ib('refresh','refresh','Aktualisieren')+btn('add','<span class="hideSmall">Leuchte hinzufügen</span>','add','primary').replace('<button','<button aria-label="Leuchte hinzufügen"'):`<div class="hideSmall">${online()}</div>`}</div></header>
 ${!data.listOk?'<p class="hint warn">Gerätespeicher nicht lesbar. Änderungen sind gesperrt.</p>':''}
 ${!data.online&&page==='home'?`<section class="card stack"><h2>WLAN einrichten</h2><p>Verbinde deinen C5 mit dem Heimnetz deiner Geräte.</p>${btn('page:wifi','Zum WLAN','wifi','primary')}</section>`:({home,devices,import:imports,wifi,help})[page]()}</div></main>`;
 if(page==='home'&&data.online&&akt())showPanel();
}
function home(){
 const tabs=[['','Alle'],...[1,2,3,4,0].map(i=>[String(i),roles[i]])];
 return `${steuerung()}<div class="chips top">${tabs.map(([v,k])=>{
   const n=data.devices.filter(d=>!v||d.role===+v).length;
   return `<button data-act="filter" data-role="${v}" class="${filter===v?'current':''}" aria-pressed="${filter===v}">${k}<span>${n||'+'}</span></button>`;
 }).join('')}</div>
 ${liste().length?`<section class="tiles"><div class="stack"><div class="deviceList">${liste().map(d=>`<button data-act="pick:${d.id}" class="device ${d.id===akt().id?'active':''}">${badge(d)}<div class="grow"><h3>${esc(d.name)}</h3><small>${roles[d.role]||roles[0]}</small></div><span class="state ${d.on===1?'on':''}">${state(d)}</span></button>`).join('')}</div>
 ${lscButton()}${lscWeg()}<small class="note">Der Test schaltet die ausgewählte Leuchte. Unter WLAN kannst du den C-Host für Rennsignale einrichten.</small></div>
 <div id="panel" class="card panel"></div></section>`:`<div class="card empty"><div class="badge">${ico('home')}</div><h2>${filter?roles[+filter]:'Erste Leuchte einrichten'}</h2><p>${filter?'Hier ist noch keine Leuchte zugeordnet.':'Installiere LSC Smart Connect auf deinem Handy und füge dort die Lampe hinzu. Anschließend kannst du sie mit dem QR-Code übernehmen.'}</p><div class="actions">${lscButton()+lscWeg()+btn('manual','Manuell hinzufügen','add')+(data.devices.length?btn('page:devices','Zuordnung ändern','edit'):'')}</div></div>`}`;
}
const presets=[[0,100,'Rot'],[29,100,'Orange'],[53,100,'Gelb'],[130,100,'Grün'],[180,100,'Türkis'],[240,100,'Blau'],[275,100,'Violett'],[323,90,'Pink'],[0,0,'Weiß']];
const color=(h,s)=>'hsl('+h+' '+s+'% '+(s?55:96)+'%)';
function art(d){
 if(!d.kind)return `<div class="art row" style="justify-content:center;transform:scale(3)">${ico('plug')}</div>`;
 return `<div class="lamps ${d.role>1?'sector':''} ${d.on===1?'lit':''}" aria-hidden="true">${'<i></i>'.repeat(d.role>1?12:5)}</div>`;
}
function signals(d){
 return `<div class="stack signaltest"><div class="between"><h3>Signal testen</h3><small>${roles[d.role]}</small></div>
 <div class="signals">${[[0,'Rot','#ff4348'],[2,'Gelb','#ffd024'],[3,'Grün','#17bf6b'],[5,'Blau','#3685ff']].map(([i,name,c])=>btn('preset:'+i,`<i style="background:${c}"></i>${name}`)).join('')}${btn('off','Aus','power')}</div></div>`;
}
// Je eine Zahl pro sichtbarem Abschnitt. 0 markiert eine freie Stelle.
const startEnden=['Rot → Gelb → Grün','Rot → Grün','Rot → Aus','Rot → Gelb → Aus'];
function verteilen(n){
 const k=Math.min(n,5);
 return Array.from({length:n},(_,i)=>1+Math.floor(i*k/n));
}
function teileText(map,k,first=1){
 const aus=[];
 for(let i=0;i<map.length;i++){
   if(map[i]!==k)continue;
   const start=i+first;
   while(map[i+1]===k)i++;
   aus.push(start===i+first?String(start):start+'–'+(i+first));
 }
 return aus.join(', ')||'noch leer';
}
function mass(mm){
 return (mm/1000).toLocaleString('de-DE',{maximumFractionDigits:3})+' m';
}
function breiten(mm,anzahl){
 return Array.from({length:anzahl},(_,i)=>Math.round((i+1)*mm/anzahl)-Math.round(i*mm/anzahl));
}
function nachLaenge(werte,offset=0,gesamt=0){
 const laenge=werte.reduce((a,b)=>a+b,0);
 const n=gesamt?5:Math.min(5,werte.length);
 let position=offset;
 return werte.map(w=>{
   const feld=1+Math.floor(n*(position+w/2)/(gesamt||laenge));
   position+=w;
   return Math.min(n,feld);
 });
}
function farbenWahl(h,aus=false){
 const farben=[...(aus?[[-1,'Aus']]:[]),...presets.slice(0,8).map(([v,s,n])=>[v,n])];
 const frei=!farben.some(([v])=>v===h);
 return farben.map(([v,n])=>`<option value="${v}" ${v===h?'selected':''}>${n}</option>`).join('')+
   `<option data-hue value="${frei?h:0}" ${frei?'selected':''}>Eigener Farbton</option>`;
}
function farbEingabe(feld){
 const option=feld.querySelector('[data-hue]');
 let box=feld.nextElementSibling;
 if(!box){
   box=document.createElement('span');box.className='hueEdit';
   box.innerHTML='<i></i><input aria-label="Farbton in Grad" type="number" inputmode="numeric" min="0" max="359" required>°';
   feld.after(box);
   const zahl=box.querySelector('input');
   zahl.value=option.value;
   zahl.oninput=()=>{
     if(zahl.validity.valid)option.value=zahl.value;
     box.firstChild.style.background=color(+option.value,100);
   };
   zahl.oninput();
 }
 box.hidden=!option.selected;box.querySelector('input').disabled=box.hidden;
}
const bereiche=['Alle','Bis Feld 1','Bis Feld 2','Bis Feld 3','Bis Feld 4','Bis Feld 5','Nur Feld 1','Nur Feld 2','Nur Feld 3','Nur Feld 4','Nur Feld 5'];
function schrittHTML(s,i){
 return `<div class="cue" data-index="${i}">
 <div class="between"><b>Schritt ${i+1}</b><div class="row">
 <button type="button" data-move="-1" aria-label="Schritt nach oben" ${i===0?'disabled':''}>↑</button>
 <button type="button" data-move="1" aria-label="Schritt nach unten">↓</button>
 <button type="button" data-move="0" aria-label="Schritt löschen">Entfernen</button></div></div>
 <div class="cueFields"><label>Farbe<select data-attr="h">${farbenWahl(s.h,true)}</select></label>
 <label>Abschnitte<select data-attr="target">${options(bereiche,s.target)}</select></label>
 <label>Dauer (ms)<input data-attr="ms" type="number" min="100" max="5000" value="${s.ms}" required></label>
 <label>Licht (%)<input data-attr="level" type="number" min="1" max="100" value="${s.level}" required></label></div></div>`;
}
async function startDialog(d=akt(),entwurf=null){
 const id=d.id,rev=data.rev,sektor=d.role>=2;
 const quelle=await api(d.capacity?'stripStored':'stripInfo',{id,rev,action:0});
 let groups=quelle.groups;
 if(entwurf){
   if(entwurf.groups!==groups)throw Error('Das Profil benötigt '+entwurf.groups+' Abschnitte. Das Ziel hat '+groups+'. Wähle eine passende Leiste.');
   await api('stripPreview',{...entwurf.plan,geometry:entwurf.geometry,program:entwurf.program,groups,id,rev,action:0});
 }
 const info=entwurf||quelle;
 if(!Number.isInteger(groups)||groups<1||groups>64)throw Error('Diese Leuchte meldet keine geeigneten Abschnitte.');
 const alt=info.plan,tapo=!!d.black,geo=info.geometry||{},programm=info.program||{};
 const mm=geo.lengthMm||(info.cm>0?info.cm*10:0);
 let map=alt?alt.map.slice():verteilen(groups),stift=1,aktiv=false;
 const feldname=i=>i?'Feld '+i:'Frei';
 modal(sektor?roles[d.role]+' einrichten':'Startampel einrichten',`<form id="startPlan" class="stack">
  <div class="startBoard">
    <div class="between"><strong>${esc(d.name)}</strong><span id="planCount"></span></div>
    <div id="startBar" aria-hidden="true"></div>
    <div id="startNote" role="status"></div>
  </div>
  ${entwurf?`<p class="hint">Entwurf aus der Datei für <b>${esc(d.name)}</b>. Erst „Auf C5 speichern“ ersetzt den Ablauf. Gerätezugang und Funktion bleiben erhalten.</p>`:''}
  <fieldset class="stack">
    <label class="autoPlan"><input type="checkbox" name="enabled" ${(alt?alt.enabled:true)?'checked':''}> Für Signale vom C-Host verwenden</label>
    <div class="startOptions">
     <label>Ablauf<select name="finish">${options(startEnden,alt?.finish??0)}</select></label>
     <label>Rote Felder<select name="interval">${[...new Set([400,350,300,250,200,150,100,0,alt?.interval??400])].map(t=>`<option value="${t}" ${(alt?.interval??400)===t?'selected':''}>${t?'Alle '+t+' ms':'Alle zugleich'}</option>`).join('')}</select></label>
     <label>Umfang für Gelb und Grün<select name="scope"><option value="all">Ganze Leiste</option><option value="mapped" ${alt?.mappedOnly?'selected':''}>Nur belegte Felder</option></select></label>
     <label>Helligkeit in %<input type="number" min="1" max="100" required name="level" value="${alt?.level??50}"></label>
    </div>
    <div class="planRule"></div>
   <section class="dimensions">
    ${!entwurf&&quelle.stored?`<small>Gespeichertes Profil vom C5. Bearbeiten, Vorschau und Speichern funktionieren auch bei ausgeschalteter Leiste.</small>`:''}
    <div class="between"><h3>Leiste und Länge</h3><span id="sizeTag"></span></div>
    <p id="capacityNote" role="status">${quelle.stored?"Gespeichert":"Controller"} mit ${groups} ${groups===1?'Bereich':'Abschnitten'}${info.cm>0?' · '+mass(info.cm*10):''}. Gib die tatsächlich verbaute Länge und die nutzbaren Abschnitte an.</p>
    ${quelle.stored&&d.zones?'<button type="button" id="readCapacity">Abschnitte neu auslesen</button>':''}
    ${info.changed?'<p class="hint warn">Die Kapazität hat sich geändert. Prüfe die neue Aufteilung vor dem Speichern.</p>':''}
    <div class="sizes">
      <label>Länge (cm)<input type="number" step="0.1" name="cm" min="0.1" max="100000" value="${mm?mm/10:''}" placeholder="Optional"></label>
      <label>Erste Nr.<input name="first" type="number" min="1" max="${groups}" value="${geo.first||1}" required></label>
      <label>Anzahl<input id="usedCount" type="number" min="1" max="${groups}" name="visible" value="${map.length}" required></label>
    </div>
    <small id="spanInfo"></small>
    <details class="fine" ${geo.widths?.length||geo.totalMm?'open':''}><summary>Randstücke und Verlängerungen</summary>
      <p>Bei unterschiedlich langen Zonen gib die Breiten in Millimetern in Kabelrichtung ein. Leer lassen für gleich große Zonen.</p>
      <label>Breiten (mm)<textarea name="widths" rows="2" placeholder="z. B. 50 100 100 50">${(geo.widths||[]).join(' ')}</textarea></label>
      <div class="actions"><button type="button" data-layout="generate">Breiten eintragen</button><button type="button" data-layout="sum">Summe als Länge</button></div>
      <p>Für mehrere Controller entlang einer Strecke gib überall die gleiche Gesamtlänge und je Leiste den Abstand ihres Anfangs vom Streckenbeginn an. Dann „Nach Länge“ wählen. Für eine einzelne Leiste beide Felder leer lassen.</p>
      <div class="formgrid"><label>Anfang (cm)<input name="offset" type="number" min="0" max="100000" step="0.1" value="${geo.offsetMm?geo.offsetMm/10:''}" placeholder="0"></label>
      <label>Gesamt (cm)<input name="total" type="number" min="0.1" max="100000" step="0.1" value="${geo.totalMm?geo.totalMm/10:''}" placeholder="Optional"></label></div>
    </details>
   </section>
   <div class="planRule"></div>
    <div><h3>Rote Felder zuordnen</h3><p class="planIntro">Wähle ein Feld und tippe unten auf seine Abschnitte. Pro Schritt kommt ein Feld hinzu. Mit „Frei“ lässt du Lücken. ${groups===1?'Dieser Ausgang schaltet als Ganzes.':tapo?'Wartende und freie Zonen erhalten 0 % Helligkeit.':'Der Hintergrund bleibt schwach blau (1 %).'}</p></div>
    <div id="brushes">${[1,2,3,4,5,0].map(i=>`<button type="button" class="b${i}" data-brush="${i}" aria-label="${feldname(i)}">${i||'Frei'}</button>`).join('')}</div>
    <div id="gridPlan" aria-label="Abschnitte in Kabelrichtung"></div>
    <div class="planTools"><button type="button" data-layout="equal">Gleichmäßig</button><button type="button" data-layout="length">Nach Länge</button><button type="button" data-layout="reverse">Spiegeln</button><button type="button" data-layout="clear">Leeren</button></div>
    <details class="fine" ${programm.steps?.length||sektor?'open':''}><summary>${sektor?'Sektorsignale':'Eigene Farben und Schrittfolge'}</summary>
     <div class="formgrid">
      <label>Bei Gelb<select name="yellow">${farbenWahl(programm.yellow??53)}</select></label>
      <label>Bei Grün<select name="green">${farbenWahl(programm.green??130)}</select></label>
     </div>
     ${sektor?`<label>Automatik<select name="sector">${options(['Nur manuell','Sektor und allgemeine Flaggen','Nur Signale für diesen Sektor'],programm.sector??0)}</select></label><small>Allgemeine Flaggen greifen nach der Startfreigabe. Der aktuelle C-Host sendet noch keine einzelnen Sektornummern.</small>`:''}
     <p>Die eigene Folge ersetzt den roten Aufbau. Das letzte Bild bleibt bis zum nächsten Signal des C-Hosts stehen. Eine Probe läuft selbstständig bis zum Ende.</p>
     <div id="cues"></div>
     <div class="actions"><button type="button" data-layout="addCue">+ Schritt</button><button type="button" data-layout="presetCue">Felder übernehmen</button><button type="button" data-layout="resetCue">Standard</button></div>
     <small id="cueSummary"></small>
    </details>
    <details class="planHelp"><summary>So funktioniert der Start</summary>
     <p>Abschnitt 1 beginnt am Kabel. Mehrere Abschnitte können ein Feld bilden, auch mit Abstand oder um eine Ecke. Nutze die Felder ab 1 lückenlos. Die Zahlen in den Kacheln zeigen oben den Abschnitt und unten das Feld. Oben siehst du, wie weit Rot im gewählten Schritt reicht.</p>
     <p>Beim Start bleiben die vorherigen Felder rot. Bei „Rot → Aus“ und „Rot → Grün“ hält der C5 Rot bis zur Freigabe. Bei „Rot → Aus“ schaltet dann die ganze Leiste aus. Die gelbe Flagge im laufenden Rennen bleibt sichtbar. Der C-Host bestimmt die Freigabe.</p>
     <p>Die Probe schaltet die echte Leiste und endet in der gewählten Schlussfarbe oder mit Aus. Sie speichert nichts. Bei den beiden getesteten Startleisten bedeutet ein entferntes Häkchen einfarbige Startsignale. Für eine vollständige Pause die Funktion Reserve auswählen.</p>
    </details>
  </fieldset>
  <div class="planFoot"><div class="planMsg" role="status"></div><div class="planButtons">
   <button id="previewPlan" type="button">Vorschau</button>
   <button id="tryPlan" type="button">Leiste testen</button>
   <button id="savePlan" class="primary">Auf C5 speichern</button>
  </div></div></form>`);
 const f=$('#startPlan'),v=f.elements,bar=$('#startBar'),grid=$('#gridPlan'),msg=f.querySelector('.planMsg'),probe=$('#tryPlan');
 const error=dlg.querySelector('.error');
 f.querySelector('.planFoot').prepend(error);
 const lesen=$('#readCapacity');
 if(lesen)lesen.onclick=()=>run(async()=>{
   error.textContent='';
   const ergebnis=await api('stripInfo',{id,rev,action:0});
   if(!dlg.open||!f.isConnected)return;
   const n=ergebnis.groups;
   if(!Number.isInteger(n)||n<1||n>64)throw Error('Die gemeldete Abschnittszahl wird nicht unterstützt. Der Entwurf bleibt erhalten.');
   groups=n;v.first.max=v.visible.max=String(n);
   $('#capacityNote').textContent='Controller meldet '+n+(n===1?' Bereich':' Abschnitte')+(ergebnis.cm>0?' · '+mass(ergebnis.cm*10):'')+
     (n===quelle.groups?'. Die Kapazität ist unverändert.':'. Bisher gespeichert waren '+quelle.groups+'. Länge und Anzahl im Entwurf prüfen und anpassen.');
   zeigeBereich();
 });
 farbEingabe(v.yellow);farbEingabe(v.green);
 function leseBreiten(){
   const text=v.widths.value.trim();
   if(!text)return [];
   const w=text.split(/[\s,;]+/).map(Number);
   if(w.length!==map.length||w.some(x=>!Number.isInteger(x)||x<=0||x>65535))throw Error('Für jeden der '+map.length+' Abschnitte eine Breite zwischen 1 und 65535 mm eintragen.');
   return w;
 }
 function maße(){
   const first=+v.first.value, lengthMm=Math.round(10*v.cm.value),offsetMm=Math.round(10*v.offset.value),totalMm=Math.round(10*v.total.value);
   if(first<1||first+map.length-1>groups)throw Error('Erste Nummer und Anzahl überschreiten die '+groups+' Abschnitte des Controllers.');
   const widths=leseBreiten();
   if(widths.length&&widths.reduce((a,b)=>a+b,0)!==lengthMm)throw Error('Die Breiten passen nicht zur Länge. Mit „Summe als Länge“ übernehmen.');
   if((lengthMm&&lengthMm<map.length)||(offsetMm&&!totalMm)||(totalMm&&(!lengthMm||offsetMm+lengthMm>totalMm)))throw Error('Länge und Anfang der Leiste müssen zur Gesamtstrecke passen.');
   return {first,lengthMm,offsetMm,totalMm,widths};
 }
 function zeigeBereich(){
   const first=+v.first.value,n=map.length;
   $('#sizeTag').textContent=v.cm.value?mass(Math.round(10*v.cm.value)):'';
   $('#spanInfo').textContent=first+n-1>groups?'Zu viele Abschnitte ausgewählt.':'Aktiv · Nr. '+first+'–'+(first+n-1)+' von '+groups+(v.cm.value?' · Ø '+Math.round(10*v.cm.value/n)+' mm':'');
 }
 function lesenSchritte(){
   return [...$('#cues').children].map(el=>Object.fromEntries([...el.querySelectorAll('[data-attr]')].map(e=>[e.dataset.attr,+e.value])));
 }
 function zeigeSchritte(){
   const steps=lesenSchritte(),summe=steps.reduce((n,x)=>n+x.ms,0);
   $('#cueSummary').textContent=steps.length?steps.length+' von 12 Schritten · '+summe+' ms bis zur Zwischenphase der Probe':'Standard · rote Felder nacheinander';
   v.interval.disabled=!!steps.length;
   f.querySelector('[data-layout=addCue]').disabled=steps.length>=12;
 }
 function schreibenSchritte(steps){
   $('#cues').innerHTML=steps.map(schrittHTML).join('');
   $('#cues').querySelectorAll('select[data-attr=h]').forEach(farbEingabe);
   const last=$('#cues').lastElementChild;
   if(last)last.querySelector('[data-move="1"]').disabled=true;
   zeigeSchritte();
 }
 schreibenSchritte(programm.steps||[]);
 function draw(phase=1,step=stift||5){
   const scope=v.scope.value==='mapped',s=aktiv&&phase===1?lesenSchritte()[step-1]:null;
   const h=s?s.h:phase===1?0:phase===2?+v.yellow.value:phase===3?+v.green.value:-1;
   const grund=tapo||h<0?'#080b10':'#25458a',ziel=s?s.target:phase===1?step:0;
   let w=[];try{w=leseBreiten()}catch{}
   bar.innerHTML=map.map((k,i)=>{
     const an=ziel>5?k===ziel-5:ziel?k&&k<=ziel:k||!scope;
     return `<i style="flex:${w[i]||1};background:${an&&h>=0?color(h,100):grund}"></i>`;
   }).join('');
   $('#planCount').textContent=map.length===1?'1 Abschnitt':map.length+' Abschnitte';
   const lichte=presets.find(x=>x[0]===h)?.[2]||(h<0?'Aus':'Farbton '+h+'°');
   const first=+v.first.value;
   $('#startNote').textContent=aktiv?(phase===0?'Probe wird vorbereitet':(phase===1?'Schritt '+step+' · ':'')+lichte):
     (stift?'Feld '+stift+' · '+teileText(map,stift,first):'Frei · '+teileText(map,0,first));
   zeigeBereich();
 }
 function refresh(){
   const first=+v.first.value;
   grid.innerHTML=map.map((k,i)=>`<button type="button" data-pos="${i}" class="b${k}" aria-label="Abschnitt ${i+first}, ${feldname(k)}">${i+first}<small>${k||'–'}</small></button>`).join('');
   f.querySelectorAll('[data-brush]').forEach(x=>x.setAttribute('aria-pressed',String(+x.dataset.brush===stift)));
   draw();msg.textContent='';error.textContent='';
 }
 f.onchange=e=>{
   if(e.target===v.visible&&v.visible.validity.valid){
     const n=+v.visible.value;
     map=String(map)===String(verteilen(map.length))?verteilen(n):Array.from({length:n},(_,i)=>map[i]||0);
   }
   if(e.target.matches('select')&&e.target.querySelector('[data-hue]'))farbEingabe(e.target);
   if(e.target.closest('#cues'))zeigeSchritte();
   refresh();
 };
 f.oninput=e=>{if(e.target===v.cm||e.target===v.first)zeigeBereich()};
 f.onclick=e=>{
   const b=e.target.closest('button');
   if(!b||aktiv)return;
   try{
    const op=b.dataset.layout;
    if(b.hasAttribute('data-brush'))stift=+b.dataset.brush;
    else if(b.hasAttribute('data-pos'))map[+b.dataset.pos]=stift;
    else if(op==='equal')map=verteilen(map.length);
    else if(op==='reverse')map.reverse();
    else if(op==='clear')map.fill(0);
    else if(op==='sum')v.cm.value=leseBreiten().reduce((a,b)=>a+b,0)/10||'';
    else if(op==='generate'){
      const mm=Math.round(10*v.cm.value);
      if(mm<map.length)throw Error('Trage zuerst die Länge ein.');
      v.widths.value=breiten(mm,map.length).join(' ');
    }else if(op==='length'){
      const g=maße();
      if(!g.lengthMm)throw Error('Trage zuerst die Länge ein.');
      map=nachLaenge(g.widths.length?g.widths:breiten(g.lengthMm,map.length),g.offsetMm,g.totalMm);
      if(!g.totalMm){
        const ids=[...new Set(map)];map=map.map(k=>ids.indexOf(k)+1);
      }
    }else if(op==='addCue'){
      const steps=lesenSchritte();
      if(steps.length<12)schreibenSchritte([...steps,{target:Math.min(5,steps.length+1),level:+v.level.value,h:0,ms:+v.interval.value||400}]);
    }else if(op==='presetCue')schreibenSchritte(Array.from({length:Math.max(...map)},(_,i)=>({target:i+1,level:+v.level.value,h:0,ms:+v.interval.value||400})));
    else if(op==='resetCue')schreibenSchritte([]);
    else if(b.hasAttribute('data-move')){
      const s=lesenSchritte(),i=+b.closest('.cue').dataset.index,j=i+(+b.dataset.move);
      if(i===j)s.splice(i,1);else if(j>=0&&j<s.length)[s[i],s[j]]=[s[j],s[i]];
      schreibenSchritte(s);
    }else return;
    refresh();
    if(b.hasAttribute('data-pos'))grid.children[+b.dataset.pos].focus({preventScroll:true});
   }catch(e){fail(e)}
 };
 function werte(){
   if(+v.visible.value!==map.length)throw Error('Sichtbare Abschnitte prüfen.');
   const geometry=maße(),max=Math.max(...map);
   if(!max)throw Error('Ordne mindestens einen Abschnitt einem Feld zu.');
   if(!geometry.totalMm)for(let i=1;i<=max;i++)if(!map.includes(i))throw Error('Feld '+i+' fehlt. Vergib die Felder ab 1 ohne Lücke.');
   const program={yellow:+v.yellow.value,green:+v.green.value,sector:sektor?+v.sector.value:programm.sector||0,steps:lesenSchritte()};
   return {id,rev,groups,map,enabled:v.enabled.checked,level:+v.level.value,interval:+v.interval.value,finish:+v.finish.value,mappedOnly:v.scope.value==='mapped',geometry,program};
 }
 function laufen(an){
   aktiv=an;f.querySelector('fieldset').disabled=an;
   $('#previewPlan').disabled=an;$('#savePlan').disabled=an;probe.textContent=an?'Stopp':'Leiste testen';
 }
 let durchgang=0;
 const aktuell=n=>dlg.open&&f.isConnected&&n===durchgang;
 async function status(n){
   try{
     if(!aktuell(n))return;
     const s=await api('stripState',{id,rev,action:0});
     if(!aktuell(n))return;
     if(s.error)throw Error('Probe unterbrochen. Bitte die Verbindung prüfen.');
     draw(s.phase,s.step);
     if(s.running){setTimeout(()=>status(n),160);return;}
     laufen(false);
     if(s.ack&&s.phase){
       d.on=s.phase===4?0:1;d.lastStart=s.phase;d.lastHue=s.hue;d.startLevel=+v.level.value;
       if(akt()===d)showPanel();
     }
     msg.textContent=s.ack?'Probe quittiert. Prüfe das Ergebnis an der Leiste.':'Probe beendet. Prüfe die Leiste.';
   }catch(e){if(aktuell(n)){laufen(false);fail(e)}}
 }
 const preview=$('#previewPlan');
 preview.onclick=()=>run(async()=>{
   if(aktiv){
     ++durchgang;laufen(false);probe.disabled=false;preview.textContent='Vorschau';draw();msg.textContent='';return;
   }
   if(!f.reportValidity())return;
   const n=++durchgang;
   const {frames}=await api('stripPreview',{...werte(),action:0});
   if(!aktuell(n))return;
   laufen(true);preview.disabled=false;preview.textContent='Stopp';probe.disabled=true;probe.textContent='Leiste testen';
   f.querySelector('.startBoard').scrollIntoView({block:'start'});
   const start=performance.now();
   function frame(i){
     if(!aktuell(n))return;
     const x=frames[i];draw(x.phase,x.step);
     const first=+v.first.value-1;
     const on=Array.from(bar.children).filter((el,k)=>{
       const lit=x.zones[first+k]==='1';
       el.style.background=lit?color(x.h,100):x.h>=0&&!tapo?'#25458a':'#080b10';
       return lit;
     }).length;
     $('#startNote').textContent=`Vorschau · ${i+1}/${frames.length} · ${on} von ${map.length} aktiv · ${x.level} %`;
     msg.textContent='Nur Vorschau auf dem Bildschirm. Die Leiste bleibt unverändert.';
     if(i+1<frames.length)setTimeout(()=>frame(i+1),Math.max(0,frames[i+1].ms-(performance.now()-start)));
     else{laufen(false);probe.disabled=false;preview.textContent='Vorschau';msg.textContent='Vorschau beendet. Keine Lichtbefehle gesendet.'}
   }
   frame(0);
 });
 probe.onclick=()=>run(async()=>{
   if(!aktiv&&!f.reportValidity())return;
   const n=++durchgang;
   error.textContent='';
   if(aktiv){
     try{await api('stripStop',{id,rev,action:1});msg.textContent='Probe gestoppt.'}
     finally{if(aktuell(n)){laufen(false);draw()}}
     return;
   }
   const werteJetzt=werte();laufen(true);draw(0);msg.textContent='Probe läuft auf der Leiste …';
   try{await api('stripTry',{...werteJetzt,action:3});if(aktuell(n))setTimeout(()=>status(n),80)}
   catch(e){if(aktuell(n)){laufen(false);msg.textContent='';throw e}}
 });
 f.uebernehmen=async()=>{
   if(aktiv)return;
   const payload=werte();
   const result=await api('stripSave',{...payload,action:0,stored:!!quelle.stored&&quelle.groups===groups});
   data.rev=result.rev;d.startPlan=payload.enabled;
   dlg.close();toast('Streckenprofil auf dem C5 gespeichert');await reload(false);
 };
 refresh();
}
async function stripDialog(){
 const d=akt(),rev=data.rev;
 const info=await api('stripInfo',{id:d.id,rev,action:0}),n=info.groups;
 if(!Number.isInteger(n)||n<2||n>64)throw Error('Diese Leiste meldet keine unterstützte Abschnittszahl.');
 if(!d.black&&(info.on!==1||!info.colour))throw Error('Wähle zuerst eine Grundfarbe für die ganze Leiste.');
 const sichtbar=info.plan?.map?.length||n,a=Math.max(1,Math.floor(sichtbar/3)),b=Math.floor(sichtbar*2/3);
 modal('Abschnitte testen',`<form id="stripPaint" class="stack">
 <p><b>${esc(d.name)}</b> · ${n} ${d.tapoBound?'Zonen':'Gruppen'}${info.cm>0?' auf '+info.cm+' cm':''}. ${sichtbar!==n?"Im Ampelprofil sind "+sichtbar+" sichtbar. ":""}Wähle Start und Ende. Für eine einzelne Gruppe trägst du zweimal dieselbe Nummer ein.</p>
 ${d.black&&info.count===50?`<small>Die Tapo meldet gerade ${info.dark} von 50 Zonen mit 0 % Helligkeit.</small>`:''}
 <div id="stripPreview" aria-hidden="true" style="display:flex;gap:2px;height:24px"></div>
 ${sichtbar>=3?`<div class="actions">${[[1,a],[a+1,b],[b+1,sichtbar]].map(([x,y])=>btn('range:'+x+':'+y,x+' – '+y)).join('')}</div>`:''}
 <div class="formgrid"><label>Von<input type="number" min="1" max="${n}" required name="first" value="1"></label>
 <label>Bis<input type="number" min="1" max="${n}" required name="last" value="${Math.max(1,a)}"></label></div>
 <label>Farbe<select name="shade">${presets.map((x,i)=>`<option value="${i}">${x[2]}</option>`).join('')}<option value="-1">${d.tapoBound?'Ganze Leiste aus':'Radierer (modellabhängig)'}</option></select></label>
 <label>Helligkeit in %<input type="number" name="level" required min="1" max="100" value="${d.v>0?d.v:50}"></label>
 <small>${d.tapoBound?'Die ausgewählten Zonen leuchten in einer Farbe. Alle anderen setzt der C5 bei jedem Test auf 0 %.':'Der Radierer kann je nach Leiste Weiß erzeugen. Einzelne Farben werden nicht immer zurückgemeldet.'} Für eine einheitliche Farbe schließe den Dialog und tippe auf eine Signalfarbe.</small>
 <button class="primary">Abschnitt schalten</button><div id="stripHint" role="status"></div></form>`);
 const f=$('#stripPaint'),v=f.elements;
 f.dataset.tapo=d.tapoBound?1:0;f.dataset.groups=n;f.dataset.id=d.id;f.dataset.rev=rev;
 f.oninput=()=>{
   const p=presets[+v.shade.value];
   v.level.disabled=!p;
   $('#stripPreview').innerHTML=Array.from({length:n},(_,i)=>`<i style="flex:1;background:${d.tapoBound&&!p?'#080b10':i+1>=+v.first.value&&i+1<=+v.last.value?(p?color(p[0],p[1]):'#22302d'):d.tapoBound?'#080b10':'#d5deda'}"></i>`).join('');
 };
 f.oninput();
}
async function stripPaint(f){
 const v=f.elements,from=+v.first.value,to=+v.last.value;
 if(from>to)throw Error('Der Anfang muss vor dem Ende liegen oder gleich sein.');
 const p=presets[+v.shade.value],hint=$('#stripHint');
 hint.textContent='Abschnitt wird geschaltet …';
 try{
  const result=await api('stripPaint',{id:+f.dataset.id,rev:+f.dataset.rev,action:3,groups:+f.dataset.groups,from,to,h:p?p[0]:0,s:p?p[1]:0,v:p?+v.level.value:0});
  hint.textContent=result.echo?(+f.dataset.tapo?(p?`${to-from+1} Zonen ausgewählt, ${50-(to-from+1)} auf 0 % gesetzt. Von der Tapo bestätigt.`:'Tapo ausgeschaltet.'):'Abschnittsdaten von der Leiste bestätigt.'):'Befehl quittiert. Prüfe an der Leiste, welche Gruppen leuchten.';
  if($('#feedback'))$('#feedback').textContent='Abschnittstest · Sichtprüfung';
 }catch(e){hint.textContent='';throw e}
}
function showPanel(){
 const d=akt();pick=d.id;
 const last=d.on===1&&[1,2,3].includes(d.lastStart)?d.lastStart:0;
 const label=last?'Zuletzt gesendet · '+['','Rot','Gelb','Grün'][last]:d.on<0?'Status prüfen':d.tapoBound&&d.on===1&&d.h<0?'Zonen aktiv · Details unter Abschnitte testen':d.startPlan&&d.on===1?'Grundfarbe · Abschnitte separat':'Zustand bestätigt';
 paint=last?{h:d.lastHue??[0,0,53,130][last],s:100,v:d.startLevel,white:false}:
   {h:d.h>=0?d.h:240,s:d.s>=0?d.s:100,v:d.v>0?d.v:50,white:d.white||false};
 $('#panel').innerHTML=`<div class="hero"><div class="between"><div class="grow"><div class="chipsmall">${roles[d.role]} · ${types[d.type]}</div><h2>${esc(d.name)}</h2></div>
 <div class="row">${ib('edit:'+d.id,'edit','Profil bearbeiten')}${ib('power','power',d.on===1?'Ausschalten':'Einschalten',d.on===1?'power on':'power')}</div></div>${art(d)}
 <div class="between"><span class="chip"><i class="dot"></i>${state(d)}</span><span class="chipsmall" id="summary">${d.on<0?'Status ausstehend':d.v>0?d.v+' %':''}</span></div></div>
 <section class="stack controls">${d.kind===1?`${signals(d)}${d.raceCapable&&d.role?btn("plan",roles[d.role]+(d.startPlan?" bearbeiten":" einrichten"),"strip","primary"):""}${d.zones?btn("strip","Abschnitte testen"):""}<details id="mix"><summary>Eigene Signalfarbe</summary><div class="stack" style="margin-top:16px"><div class="between"><h3>Lichtfarbe</h3><label title="Eigene Farbe"><input type="color" aria-label="Eigene Farbe" id="custom"></label></div>
 <div class="swatches">${presets.map(([h,s,name],i)=>`<button class="swatch" aria-label="${name}" title="${name}" style="--c:${color(h,s)}" data-act="preset:${i}"></button>`).join('')}</div>
 <label class="slider"><span class="between">Farbton <output id="deg"></output></span><input id="hue" type="range" class="hue" min="0" max="359" value="${paint.h}"></label></div></details>`:''}
 ${d.kind?`<label class="slider"><span class="between"><span class="row">${ico('sun')} Helligkeit</span><output id="pct"></output></span><input id="bri" type="range" min="1" max="100" value="${paint.v}"></label>
 ${btn('apply','Farbe und Helligkeit übernehmen','','primary')}`:btn('power',d.on===1?'Ausschalten':'Einschalten','power','primary')}
 <div class="between"><small id="feedback">${label}</small><div class="row">${ib('favorite:'+d.id,'star',d.favorite?'Favorit entfernen':'Als Favorit markieren',d.favorite?'green':'ghost')+ib('read','refresh','Zustand lesen','ghost')}</div></div></section>`;
 updatePaint();
}
function updatePaint(){
 const {h,s,v,white}=paint, c=white?'#fff5de':color(h,s);
 $('.hero').style.setProperty('--glow',akt().on!==1?'#687b80':c);
 if($('#bri')){$('#bri').value=v;$('#pct').textContent=v+' %'}
 if(!$('#hue'))return;
 $('#hue').value=h;$('#deg').textContent=white?'Weiß':h+'°';
 $('#custom').value=white?'#ffffff':rgbHex(h,s);
 document.querySelectorAll('.swatch').forEach((el,k)=>el.classList.toggle('chosen',white?k===8:h===presets[k][0]&&s===presets[k][1]));
}
function rgbHex(h,s){
 const f=n=>{let k=(n+h/60)%6;return Math.round(255*(1-s/100*Math.max(0,Math.min(k,4-k,1)))).toString(16).padStart(2,'0')};
 return '#'+[5,3,1].map(f).join('');
}
function fromHex(val){
 let [r,g,b]=val.slice(1).match(/../g).map(x=>parseInt(x,16)),m=Math.max(r,g,b),delta=m-Math.min(r,g,b);
 paint.h=delta?Math.round(60*(r===m?(g-b)/delta:g===m?2+(b-r)/delta:4+(r-g)/delta)+360)%360:0;
 paint.s=m?Math.round(100*delta/m):0;paint.white=!delta;paint.v=Math.max(1,Math.round(m*100/255));
}
// Bei schnellen Klicks nur den letzten noch ungesendeten Wunsch vormerken.
// Alle Aufrufe in einem Durchlauf gehören zur selben Leuchte und Revision.
let switching=false, nextSignal=null;
function signal(op,v){
 let action;
 if(op==='off')action=1;
 else if(op==='preset'){
   const [h,s]=presets[+v];paint={...paint,h,s,white:!s};action=s?3:4;
 }else action=akt().kind===2?5:paint.white?4:3;
 return {action,...paint};
}
let signalVersion=0, signalTimer;
function nachsehen(d,rev,ticket,version,versuch=0){
 const aktuell=()=>version===signalVersion && data.rev===rev && page==='home' && akt()===d;
 signalTimer=setTimeout(async()=>{
   if(!aktuell())return;
   try{
     const z=await api('signalStatus',{id:d.id,rev,ticket});
     if(!aktuell())return;
     if(!z.confirmed){
       if(versuch>=24)throw Error('Keine Bestätigung. Zustand prüfen.');
       return nachsehen(d,rev,ticket,version,versuch+1);
     }
     if(z.ticket!==ticket)throw Error('Signal wurde abgelöst. Zustand prüfen.');
     Object.assign(d,{on:z.on,h:z.h,s:z.s,v:z.v,white:z.white,lastStart:0});
     render();
   }catch(e){
     if(!aktuell())return;
     d.on=-1;render();$('#feedback').textContent='Keine Bestätigung';fail(e);
   }
 },versuch<3?90:160);
}
function versandt(request){
 const lamps=$('.lamps');
 if(lamps && request.action!==2){
   lamps.classList.toggle('lit',request.action!==1);
   $('.hero').style.setProperty('--glow',request.action===1?'#687b80':request.white?'#fff5de':color(request.h,request.s));
 }
 const chip=$('.hero .chip');
 if(chip)chip.textContent='Gesendet';
 if($('#feedback'))$('#feedback').textContent='Gesendet · Bestätigung steht aus';
}
async function control(action,show=true){
 const d=akt();if(!d||!data.online)return;
 const rev=data.rev,version=++signalVersion,fast=(d.type===1||d.type===3)&&d.kind===1;
 clearTimeout(signalTimer);
 let request={action,...paint};
 switching=true;
 try{
   do{
     nextSignal=null;
     if($('#feedback'))$('#feedback').textContent=request.action?'Signal wird gesendet …':'Zustand wird gelesen …';
     const z=await api(request.action?'set':'read',{id:d.id,rev,fast,...request});
     if(z.sent){
       if(!nextSignal){
         versandt(request);
         nachsehen(d,rev,z.ticket,version);
         return;
       }
     }else if(d.type===3&&z.ack&&z.confirmed===false){
       // Eine Gerätequittung ist keine Rücklesung. Den letzten Auftrag
       // sofort anzeigen, ohne die nächste Taste für eine Abfrage zu sperren.
       Object.assign(d,{lastStart:0,on:request.action===1?0:1});
       if(request.action!==1)Object.assign(d,{h:request.h,s:request.s,v:request.v,white:request.action===4});
       if(!nextSignal){
         render();
         if($('#feedback'))$('#feedback').textContent='Tapo quittiert · '+(z.connectMs+z.ackMs)+' ms';
         return;
       }
     }else Object.assign(d,{lastStart:0},z);
     if(nextSignal){request=nextSignal;show=true}
   }while(nextSignal);
   render();if(show)toast(request.action?'Vom Gerät bestätigt':'Zustand aktualisiert');
 }catch(e){
  d.on=-1;
  if(!request.action&&e.code===502&&d.type<=2&&!data.viaAP)return await findStored(d,true);
  if(!request.action&&e.code===502&&d.tapoBound&&!data.viaAP){
    try{await api('tapoLocate',{id:d.id,rev});await reload(false);toast('Tapo im WLAN wiedergefunden.');return}
    catch(fehler){render();throw fehler}
  }
  render();if($('#feedback'))$('#feedback').textContent='Keine Bestätigung';throw e
 }
 finally{switching=false;nextSignal=null}
}
function steuerung(){
 const idListe=data.devices.filter(d=>d.role===1&&d.startPlan&&d.raceCapable);
 const sektoren=[2,3,4].filter(r=>data.devices.some(d=>d.role===r&&d.sectorMode&&d.startPlan));
 if(!idListe.length&&!sektoren.length)return '';
 return `<section class="trackGroup">
 ${idListe.length?`<div class="between wrap"><div class="grow"><h3>${idListe.length===1?'Eine aktive Startampel':idListe.length+' aktive Startampeln'}</h3>
 <small>${idListe.map(d=>esc(d.name)).join(' · ')}</small></div>${btn('testAll','Gemeinsam testen','strip')}</div>`:''}
 ${sektoren.map(n=>`<div class="between wrap sectorLine"><b>${roles[n]}</b><div class="actions">${['yellow','green','off'].map((c,i)=>btn('sector:'+n+':'+c,['Gelb','Grün','Aus'][i])).join('')}</div></div>`).join('')}
 </section>`;
}
async function gesamtprobe(){
 const rev=data.rev,leuchten=data.devices.filter(d=>d.role===1&&d.startPlan&&d.raceCapable);
 modal('Gemeinsame Probe',`<section class="stack" id="raceDemo">
 <p>Alle aktiven Startampeln laufen mit ihren gespeicherten Profilen. Jedes Bild bleibt bis zum nächsten Schritt oder Rennsignal stehen.</p>
 ${leuchten.map(d=>`<div class="raceLine"><b>${esc(d.name)}</b><small id="race${d.id}">Wartet</small></div>`).join('')}
 <button type="button" class="primary" data-act="demoStart">Probe starten</button></section>`);
 const box=$('#raceDemo'),button=box.querySelector('button');
 let token=0;
 box.lauf=async stop=>{
   const n=++token;
   const update=j=>{
     if(!box.isConnected||n!==token)return;
     let aktiv=false;
     for(const d of leuchten){
       const x=j.lights.find(x=>x.id===d.id),line=$('#race'+d.id);
       if(!x||x.error){line.textContent='Verbindung prüfen';continue}
       if(x.phase===0){line.textContent='Verbindung wird vorbereitet …';aktiv=aktiv||x.busy;continue}
       const name=x.hue<0?'Aus':presets.find(p=>p[0]===x.hue)?.[2]||x.hue+'°';
       line.textContent=(x.phase===1?'Schritt '+x.step+' · ':'')+name+(x.ack?' · bestätigt':' · gesendet');
       line.parentElement.style.borderColor=x.hue<0?'#344247':color(x.hue,100);
       if(x.running||x.busy)aktiv=true;
     }
     button.dataset.act=aktiv?'demoStop':'demoStart';
     button.textContent=aktiv?'Stopp':stop?'Probe starten':'Noch einmal testen';
     if(aktiv)setTimeout(async()=>{
       if(!box.isConnected||n!==token)return;
       try{update(await api('raceState',{rev}))}catch(e){if(box.isConnected)fail(e)}
     },160);
   };
   update(await api(stop?'raceStop':'raceTest',{rev}));
 };
}
async function sucheAlle(){
 const namen=['Nicht geprüft','Sucht …','Im WLAN erkannt','Verbindung bestätigt','Neue Adresse gespeichert','Keine Meldung','Zuordnung nicht eindeutig','Verbindung nicht bestätigt'];
 modal('Leuchten im WLAN finden',`<section class="stack" id="discovery">
 <p>Der C5 vergleicht die Gerätekennungen und prüft den Zugang. Nur bestätigte Adressen werden gespeichert. Die Lichtfarbe bleibt unverändert.</p>
 ${data.devices.filter(d=>d.tapoBound||d.type===1||d.type===2).map(d=>`<div class="raceLine"><b>${esc(d.name)}</b><small data-found="${d.id}">Wartet</small></div>`).join('')}
 <small id="discoveryStatus">Suche läuft …</small></section>`);
 const host=$('#discovery');
 let j=await api('locateAll',{rev:data.rev});
 for(let r=0;r<230&&j.running&&host.isConnected;r++){
   await sleep(600);j=await api('locateState');
   host.querySelectorAll('[data-found]').forEach(x=>x.textContent=namen[j.states[+x.dataset.found]]||namen[0]);
 }
 if(host.isConnected)$('#discoveryStatus').textContent=j.running?'Suche läuft auf dem C5 weiter.':'Suche beendet. Nicht erreichbare Leuchten behalten ihre Zuordnung.';
 await reload(false);
}
function devices(){
 return `<section class="card stack"><div class="between wrap"><h2>Leuchten an der Strecke</h2><small>${data.free} freie Plätze</small></div>
 ${data.devices.some(d=>d.tapoBound||d.type===1||d.type===2)?`<div class="addressHelp"><div><h3>Automatische Adresssuche</h3><small>Bei einem IP-Wechsel findet der C5 bekannte Leisten selbst wieder. Die Suche läuft auch ohne Browser.</small></div>${btn('locateAll','Jetzt prüfen','refresh')}</div>`:''}
 <label><input id="search" type="search" placeholder="Name, Sektor oder Hersteller suchen" aria-label="Gerät suchen"></label>
 <div id="items">${data.devices.map(d=>{
   const info=[types[d.type],d.room].filter(Boolean).map(esc);
   const aktiv=d.raceCapable&&d.role>0;
   const stand=d.role===0?'Reserve':!d.raceCapable?'Manuell':d.role===1?d.startPlan?'Startprofil aktiv':d.zones?'Einfarbig':'Manuell':d.startPlan&&d.sectorMode?d.sectorMode===1?'Sektor und Flaggen':'Sektorsignale':'Manuell';
   return `<article class="deviceEntry" data-query="${esc((d.name+' '+roles[d.role]+' '+d.room+' '+d.ip+' '+types[d.type]).toLowerCase())}">
    <div class="row">${badge(d)}<div class="grow text"><h3>${esc(d.name)}</h3><small>${info.join(' · ')}</small></div>
    ${ib('favorite:'+d.id,'star','Favorit',d.favorite?'green':'ghost')+ib('edit:'+d.id,'edit','Bearbeiten')}</div>
    <div class="deviceMeta">${d.role?`<b>${roles[d.role]}</b>`:''}<span>${stand}</span>${d.lengthMm?`<span>${mass(d.lengthMm)}</span>`:''}
    ${d.capacity>1?`<span>${d.visible} von ${d.capacity} Abschnitten</span>`:''}
    ${d.role===1&&d.steps&&d.startPlan?`<span>${d.steps} Schritte</span>`:''}</div>
    <div class="actions">${aktiv?btn('plan:'+d.id,d.role===1?'Länge und Startablauf':'Länge und Sektorsignale','strip'):''}
    ${btn('edit:'+d.id,'Zuordnung ändern')}</div>
   </article>`;
 }).join('')||'<p>Noch keine Geräte eingerichtet.</p>'}</div>
 <div class="actions">${btn('add','Hinzufügen','add','primary')+btn('page:import','Importieren','import')}</div></section>`;
}
function modal(title,body){
 dlg.innerHTML=`<div class="between"><h2>${title}</h2>${ib('close','close','Schließen')}</div>${body}<p class="error" role="alert"></p>`;
 if(!dlg.open)dlg.showModal();
 dlg.scrollTop=0;
}
const options=(a,s)=>a.map((v,i)=>v?`<option value="${i}" ${+s===i?'selected':''}>${v}</option>`:'').join('');
function editor(d={}){
 const fixed=d.id===0||d.tapoBound;
 modal(d.name?'Leuchte bearbeiten':'Leuchte hinzufügen',`<form class="stack" id="editor" autocomplete="off" data-id="${d.id??-1}">
 ${!d.name?'<p>Für eine LSC-Lampe zuerst <b>LSC Smart Connect</b> auf dem Handy installieren und die Lampe dort hinzufügen. Der QR-Import erklärt dir die Schritte.</p>'+lscButton()+'<div class="caps">Oder manuell einrichten</div>':''}
 <label>Name<input name="name" required maxlength="44" placeholder="Startgerade" value="${esc(d.name)}"></label>
 ${roleField(d)}<label>Standort (optional)<input name="room" list="rooms" maxlength="32" placeholder="Boxengasse" value="${esc(d.room)}"></label>
 <datalist id="rooms">${[...new Set(data.devices.map(x=>x.room))].map(x=>'<option>'+esc(x)+'</option>').join('')}</datalist>
 <div class="formgrid"><label>Anbindung<select name="type" ${fixed||(d.name&&d.type<=2)?'disabled':''}>${options(types,d.type||1)}</select></label>
 <label>Geräteart<select name="kind" ${fixed?'disabled':''}>${options(kinds,d.kind??1)}</select></label></div>
 ${d.tapoBound?btn('tapoLocate:'+d.id,'Im WLAN neu finden','refresh'):d.name&&d.type<=2?btn('locate:'+d.id,'Im WLAN neu finden','refresh'):`<label>Lokale IPv4-Adresse<input name="ip" required inputmode="decimal" placeholder="192.168.1.50" value="${esc(d.ip)}"></label>`}<div id="extra" class="stack"></div><label class="check"><input type="checkbox" name="favorite" ${d.favorite?'checked':''}>Als Favorit anzeigen</label>
 <div class="actions">${d.name?btn('delete:'+d.id,'Entfernen','','danger'):''}<button class="primary grow">Auf C5 speichern</button></div></form>`);
 const f=$('#editor'), field=f.elements;
 function extra(){
   const type=+field.type.value,hold=d.type===type;
   if(type===4)field.kind.value='1';if(type===5)field.kind.value='0';
   field.kind.disabled=fixed||type>=4;
   if(d.tapoBound){$('#extra').innerHTML='<small>Tapo L920-5 · Zugang auf dem C5 gespeichert. Die Leiste wird beim Adresswechsel an ihrer Gerätekennung erkannt. Die Signaltasten steuern die ganze Leiste. Wähle die Funktion Startampel, um unter Strecke alle 50 Zonen auf die roten Felder zu verteilen.</small>';return;}
   if(fixed){$('#extra').innerHTML='<small>Der C5 merkt sich die Leuchte. Nach einem Routerwechsel kannst du sie im WLAN neu finden.</small>';return;}
   const opt=hold?' · leer lassen zum Behalten':'';
   let s='';
   if(type<=2)s=`<label>Lokaler Schlüssel${opt}<input type="text" spellcheck="false" autocapitalize="off" name="secret" autocomplete="off" ${hold?'':'required'}></label><small>Bei einer neuen LSC-Lampe kannst du oben den QR-Import wählen. Für die manuelle Einrichtung werden 16 Byte benötigt.</small>`;
   if(type===3)s=`<label>TP-Link-E-Mail${opt}<input name="user" type="email" autocomplete="off" ${hold?'':'required'}></label><label>TP-Link-Passwort<input name="pw" autocomplete="off" type="text" spellcheck="false" autocapitalize="off" ${hold?'':'required'}></label><small>Für KLAP v2. Der Browser berechnet den Anmeldeschlüssel, den der C5 dauerhaft speichert.</small>`;
   if(type===4)s='<small>WLED mit lokaler JSON-Schnittstelle. Farben gelten für Segment 0.</small>';
   if(type===5)s='<small>Shelly Switch ab Generation 2 mit frei zugänglicher lokaler Schnittstelle.</small>';
   if(+field.kind.value===0 && type!==3)s+=`<label>${type===5?'Schaltkanal':'Datenpunkt (DP)'}<input name="channel" type="number" required min="${type===5?0:1}" max="${type===5?15:255}" value="${hold&&d.kind===0?d.channel:type===5?0:1}"></label>`;
   $('#extra').innerHTML=s;
 }
 field.type.onchange=field.kind.onchange=extra;extra();
}
function tapo(user,pw){
 if(!user||!pw)throw Error('TP-Link-E-Mail und Passwort zusammen eingeben.');
 const sha=sjcl.hash.sha1.hash;
 return sjcl.codec.hex.fromBits(sjcl.hash.sha256.hash(sjcl.bitArray.concat(sha(user.trim()),sha(pw))));
}
function validate(d,secret=true){
 const ip=d.ip.split('.').map(Number);
 if(ip.length!==4||ip.join('.')!==d.ip||ip.some(x=>x<0||x>255)||!(ip[0]===10||ip[0]===192&&ip[1]===168||ip[0]===172&&ip[1]>=16&&ip[1]<=31))throw Error('Private IPv4-Adresse prüfen.');
 if(!d.name||size(d.name)>44||size(d.room)>32)throw Error('Name oder Raum fehlt oder ist zu lang.');
 if(!types[d.type]||!kinds[d.kind])throw Error('Unbekannter Gerätetyp.');
 if(d.type<=2&&secret&&size(d.secret)!==16)throw Error('Lokaler Schlüssel muss 16 Byte lang sein.');
 if(d.type===3&&secret&&!/^[\da-f]{64}$/i.test(d.secret))throw Error('Tapo-Anmeldedaten fehlen.');
 if(!Number.isInteger(d.channel)||d.channel<0||d.channel>255||(d.type===5&&d.channel>15)||(d.type<3&&d.kind===0&&!d.channel))throw Error('Kanal prüfen.');
}
async function save(rows){
 await api('save',{rev:data.rev,devices:rows});dlg.close();await reload(false);toast('Auf dem C5 gespeichert');
}
async function saveEditor(f){
 const v=f.elements, id=+f.dataset.id,type=+v.type.value,kind=+v.kind.value;
 const d={id,role:+v.role.value,name:v.name.value.trim(),room:v.room.value.trim(),ip:v.ip?v.ip.value.trim():data.devices.find(x=>x.id===id).ip,type,kind,channel:+(v.channel?.value??(type<=2&&kind?20:0)),favorite:v.favorite.checked,secret:v.secret?.value||''};
 if(type===3&&v.user&&(v.user.value||v.pw.value))d.secret=tapo(v.user.value,v.pw.value);
 validate(d,!!d.secret||data.devices.find(x=>x.id===id)?.type!==type);
 await save([d]);
}

// Kurzlebige Zuordnung für genau einen begonnenen App-Import.
let lsc=null;
const qrSymbol='<svg width="22" height="22" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" aria-hidden="true"><path d="M3 3h7v7H3zM14 3h7v7h-7zM3 14h7v7H3zM14 13v4h3v4m4-8v4h-1m1 4h-1m-6 0h-1M6.5 6v1m11-1v1m-11 10v1"/></svg>';
const tapoHinzufuegen=()=>btn('tapoNew','Neue Tapo L920-5 einrichten','strip','primary');
const tapoHinweise={
 busy:'Eine andere Aktion läuft. Warte, bis sie abgeschlossen ist.',
 multiple:'Mehrere neue Lichtstreifen gefunden. Lass nur den gewünschten Streifen im Einrichtungsmodus.',
 absent:'Kein Einrichtungsnetz gefunden. Prüfe, ob die neue Leiste Strom hat und noch nicht eingerichtet wurde.',
 protected:'Das Einrichtungsnetz lässt sich nicht öffnen.',
 connect:'Das Einrichtungsnetz war nicht erreichbar. Leiste eingeschaltet lassen und erneut suchen.',
 home:'Das Heimnetz ist auf dem C5 noch nicht eingerichtet.',
 unknown:'Die Leiste hat sich nicht als Tapo L920-5 gemeldet.',
 different:'Das gefundene Gerät hat sich geändert. Es wurden keine Zugangsdaten übertragen.',
 unsupported:'Diese Leiste meldet keine unterstützte Werkseinrichtung mit KLAP v2.',
 session:'Die Leiste hat die Einrichtungssitzung nicht bestätigt.',
 networkList:'Die Leiste konnte ihre WLAN-Liste nicht abrufen.',
 invisible:'Die Leiste findet das Heimnetz des C5 nicht. Prüfe die Reichweite und das 2,4-GHz-WLAN.',
 flash:'Der C5 konnte die Speicherung nicht bestätigen.',
 full:'Alle zusätzlichen Geräteplätze sind belegt.',
 conflict:'Die Adresse ist bereits einem anderen Gerät zugeordnet. Prüfe die Geräteliste.',
 rejected:'Die Leiste hat die WLAN-Einrichtung abgelehnt.',
 pending:'Der Zugang ist auf dem C5 gesichert. Die Leiste ist im Heimnetz noch nicht erreichbar.',
 idle:'Die Suche wurde beendet. Du kannst sie neu starten.'
};
function tapoNeu(){
 if(data.viaAP||!data.online)throw Error('Öffne den C5 im Heimnetz.');
 modal('TP-Link Tapo',`<div class="stack">
  <h3>Neue L920-5 verbinden</h3>
  <ol class="lscSteps tapoSteps"><li>Stecke die neue Leiste ein. Lass sie während der Einrichtung eingeschaltet.</li>
  <li>Bleib mit diesem Browser im Heimnetz. Der C5 wechselt kurz ins Einrichtungsnetz der Leiste und kommt automatisch zurück.</li>
  <li>Prüfe das Modell und bestätige erst dann die Übernahme deines WLANs. Die Anmeldung und die Zuordnung speichert der C5.</li></ol>
  <small>Starte die Suche zwischen zwei Rennen. In dieser Zeit empfängt der C5 keine Rennsignale.</small>
  ${btn('tapoFind','Leiste suchen','refresh','primary')}
  ${btn('tapoResume','Gespeicherte Einrichtung fortsetzen')}
  <small>Für bereits mit der Tapo-App verbundene Leuchten wähle „Manuell hinzufügen“.</small>
 </div>`);
}
async function tapoAktion(op,werte={}){
 const rev=data.rev,find=op==='tapoFind';
 modal('TP-Link Tapo',`<div class="stack"><h3>${find?'Leiste wird gesucht':'Verbindung wird geprüft'}</h3>
 <p id="tapoPhase" role="status">Der C5 ist während des WLAN-Wechsels kurz offline. Lass die Leiste eingeschaltet.</p></div>`);
 const hinweis=$('#tapoPhase');
 const offen=()=>dlg.open&&hinweis.isConnected;
 const body={rev,...werte};
 if(op!=='tapoState')await api(op,body);
 const ende=Date.now()+95000;
 while(offen()&&Date.now()<ende){
   await sleep(op==='tapoState'?400:1300);
   if(!offen())return;
   let r;
   try{r=await api('tapoState',{rev})}catch(e){if(e.code===409){await reload(false);throw e}continue}
   if(!offen())return;
   if(r.state==='searching'||r.state==='connecting'){
     hinweis.textContent=r.state==='searching'?'Der C5 prüft Modell und WLAN-Empfang …':'Die Leiste wird im Heimnetz gesucht. Der Zugang ist bereits auf dem C5 gesichert.';continue;
   }
   if(r.state==='found'){
     modal('Tapo gefunden',`<form id="tapoBind" class="stack">
       <div><h3>${esc(r.model)} · 50 Farbzonen</h3><p>Die neue Leiste sieht dein Heimnetz. Prüfe vor dem Verbinden, ob nur deine eigene Leiste im Einrichtungsmodus ist.</p></div>
       <label>Name<input name="alias" maxlength="44" value="Tapo L920-5" required></label>
       <label>Funktion an der Strecke<select name="role">${options(roles,0)}</select></label>
       <p>Der C5 übergibt den WLAN-Namen und das Passwort für „${esc(data.ssid)}“ verschlüsselt an diese Leiste. Er erzeugt einen eigenen Gerätezugang und speichert ihn vor dem Wechsel im Flash. Die bisherigen Leuchten bleiben erhalten. Mit der Funktion Startampel kannst du unter Strecke die 50 Zonen einrichten und testen.</p>
       <button class="primary">Mit WLAN verbinden und speichern</button>
     </form>`);return;
   }
   if(r.state==='saved'){
     filter='';page='home';pick=r.id;dlg.close();await reload(false);toast('Tapo im Heimnetz geprüft und auf dem C5 gespeichert.');return;
   }
   modal('TP-Link Tapo',`<div class="stack"><p>${tapoHinweise[r.state]||'Einrichtung aktuell nicht verfügbar.'}</p>
   ${r.pending?btn('tapoResume','Im Heimnetz erneut suchen','refresh','primary'):btn('tapoNew','Zur Einrichtung')}</div>`);return;
 }
 if(offen())throw Error('C5 noch nicht erreichbar. Sobald er wieder im Heimnetz ist, kannst du die gespeicherte Einrichtung fortsetzen.');
}
function lscButton(){
 return btn('lsc',qrSymbol+'LSC mit QR-Code importieren','','primary');
}
const stores=`<div class="storelinks"><a href="https://apps.apple.com/de/app/lsc-smart-connect/id1461044590" target="_blank" rel="noopener noreferrer">iPhone · App Store ↗</a><a href="https://play.google.com/store/apps/details?id=com.lscsmartconnection.smart" target="_blank" rel="noopener noreferrer">Android · Google Play ↗</a></div>`;
const einrichten=[
 ['App auf dem Handy installieren',`Lade <b>LSC Smart Connect</b> von Electro Cirkel. Melde dich in der App an oder erstelle dort ein Konto.${stores}`],
 ['Lampe in der App hinzufügen',`Schalte die Lampe ein. Tippe in LSC oben auf <b>+</b> und wähle <b>Gerät hinzufügen</b>. Folge den Schritten für dein 2,4-GHz-WLAN. Teste in der App, ob sich die Lampe schalten lässt. Lass sie eingeschaltet und gekoppelt.`],
 ['Benutzercode am C5 eingeben',`Öffne auf einem zweiten Bildschirm <b>http://smart-c5.local</b> und wähle <b>Import</b>. Tippe in LSC auf <b>Ich</b> oder <b>Profil</b>. Wähle über das Zahnrad <b>Konto und Sicherheit</b>. Kopiere den <b>Benutzercode</b> (User Code). Die PIN ist ein anderer Wert. Wähle hier <b>LSC mit QR-Code importieren</b>. Gib deinen Code einmal ein und drücke <b>QR-Code anzeigen</b>. Der C5 trägt ihn künftig automatisch ein.`],
 ['QR-Code scannen und speichern',`Öffne auf der Startseite von <b>LSC Smart Connect</b> den Scanner. Scanne damit den QR-Code auf dem zweiten Bildschirm. Prüfe und bestätige die Freigabe. Wähle dann am C5 die Lampe aus. Der C5 sucht sie automatisch im WLAN. Wähle die Funktion, etwa <b>Startampel</b>. Tippe auf <b>Prüfen und speichern</b>.`]
];
function schritte(anzahl=4){
 return '<ol class="lscSteps">'+einrichten.slice(0,anzahl).map(([title,body])=>`<li><h3>${title}</h3><div>${body}</div></li>`).join('')+'</ol>';
}
function lscAnleitung(){
 return `<section class="card full stack lscGuide"><div><div class="caps">Schritt für Schritt</div><h2>LSC-Lampe einrichten</h2>
 <p>Du brauchst dein Handy mit <b>LSC Smart Connect</b> und einen zweiten Bildschirm für den QR-Code. Verbinde die Lampe und den C5 mit demselben Heimnetz.</p></div>
 ${!data.online||data.viaAP?`<div class="hint">Verbinde zuerst den C5 unter <b>WLAN</b> mit deinem Heimnetz. Öffne dann <b>http://smart-c5.local</b> im Heimnetz. ${btn('page:wifi','Zum WLAN','wifi')}</div>`:''}
 ${schritte()}
 <div class="hint">Jeder neue QR-Import braucht kurz Internet. Sie kann in der App <b>Home Assistant</b> heißen und mehrere Geräte umfassen. Prüfe den Umfang vor dem Bestätigen. Der C5 speichert die ausgewählte Lampe und ihren Schlüssel und steuert sie danach lokal. Du musst Home Assistant dafür nicht installieren.</div>
 <div class="between wrap"><div class="grow"><h3>Schon in LSC eingerichtet?</h3><p>Dann kannst du bei Schritt 3 einsteigen.</p></div>${lscButton()}</div></section>`;
}
const lscWeg=()=>btn('page:import','LSC einrichten · Schritt für Schritt','help','lscLink');
async function openLSC(){
 if(data.viaAP||!data.online)return beginLSC();
 modal('LSC Smart Connect','<p id="lscWait">Benutzercode vom C5 laden …</p>');
 const wait=$('#lscWait');
 try{
  const result=await api('lscCode',{mode:'read'});
  if(dlg.open&&wait.isConnected)beginLSC(result.user||'');
 }catch(e){
  if(dlg.open&&wait.isConnected)modal('LSC Smart Connect',`<div class="stack"><p class="hint warn">${esc(e.message)}</p>${btn('lsc','Erneut laden','refresh')}</div>`);
 }
}
function codeInput(f){
 const user=f.elements.account.value.trim();
 if(!/^[a-zA-Z0-9_-]{6,40}$/.test(user))throw Error('Bitte den Benutzercode unter Konto und Sicherheit prüfen.');
 return user;
}
async function editCode(remove){
 const f=$('#lscStart');
 if(!f)return;
 if(remove&&!confirm('Gespeicherten Benutzercode vom C5 entfernen? Die Leuchten bleiben eingerichtet.'))return;
 const user=remove?'':codeInput(f);
 const result=await api('lscCode',remove?{mode:'delete'}:{mode:'save',user});
 if(!(remove?result.removed:result.saved))throw Error('Änderung nicht bestätigt.');
 if(dlg.open&&f.isConnected){
  beginLSC(user);
  $('#codeInfo').textContent=remove?'Benutzercode entfernt. Die Leuchten bleiben eingerichtet.':'Auf dem C5 gespeichert. Beim nächsten Import ist der Code schon eingetragen.';
 }
}
function beginLSC(saved=''){
 if(data.viaAP||!data.online){
  modal('LSC Smart Connect',`<div class="stack"><div class="hint">Verbinde den C5 unter WLAN mit dem Heimnetz der Lampe. Öffne dort <b>http://smart-c5.local</b> auf einem zweiten Bildschirm. Für die Freigabe benötigt der C5 Internet.</div>${schritte(2)}</div>`);return;
 }
 modal('LSC Smart Connect',`<form id="lscStart" class="stack" autocomplete="off">
 <div class="caps">QR-Import · Benutzercode</div>
 ${saved?'':`<details class="lscSetup" ${data.devices.some(d=>d.type===1||d.type===2)?'':'open'}><summary>Neu? App laden und Lampe hinzufügen</summary>${schritte(2)}</details>
 <p>Gehe in <b>LSC Smart Connect</b> zu <b>Ich</b> oder <b>Profil</b>. Wähle über das Zahnrad <b>Konto und Sicherheit</b>. Kopiere den <b>Benutzercode</b> (User Code). Die PIN ist ein anderer Wert.</p>`}
 <label>Benutzercode aus der LSC-App<input name="account" type="text" autocomplete="off" autocapitalize="off" spellcheck="false" placeholder="Hier einfügen" required maxlength="40"></label>
 <div id="codeInfo" class="hint" role="status">${saved?'Vom C5 geladen. Du kannst direkt den QR-Code anzeigen.':'Mit „QR-Code anzeigen“ speichert der C5 deinen Code automatisch. Du kannst ihn auch ohne Import speichern.'}</div>
 <button class="primary">${qrSymbol} QR-Code anzeigen</button>
 <div class="actions">${btn('lscRemember',saved?'Änderung speichern':'Nur Code speichern')}${saved?btn('lscForget','Code entfernen'):''}</div>
 <small>Jeder mit Zugriff auf diese Seite im Heimnetz kann den Benutzercode sehen und ändern. Für einen neuen Import musst du die Freigabe in der App bestätigen.</small>
 <p>Öffne <b>http://smart-c5.local</b> auf einem zweiten Bildschirm. Scanne den QR-Code mit <b>LSC Smart Connect</b> auf dem Handy.</p>
 <small>Der C5 benötigt für die Freigabe Internet. Die App kann „Home Assistant“ anzeigen und mehrere Geräte freigeben. Prüfe den Umfang vor dem Bestätigen. Der C5 speichert nur die gewählte Lampe und beendet die Sitzung nach dem Import.</small></form>`);
 $('#lscStart').elements.account.value=saved;
}
function stopLSC(){
 const c=lsc;lsc=null;
 if(!c)return;
 clearTimeout(c.timer);
 if(!c.done)api('lscStop',{flow:c.flow}).catch(()=>{});
}
function isLSC(c){return lsc===c&&dlg.open}
function qrFail(c,e){
 if(!isLSC(c))return;
 clearTimeout(c.timer);
 modal('LSC Smart Connect',`<div class="stack"><div class="hint warn">${esc(e.message)}</div>${btn('lscRestart','Neu starten','refresh','primary')}</div>`);
}
async function invoke(c,op,extra={}){
 const obj=await api(op,{...extra,flow:c.flow});
 if(!isLSC(c))throw Error('Import beendet.');
 return obj;
}
function drawQR(canvas,q){
 const n=q.width;
 if(n<21||n>97||q.pixels?.length!==n*n)throw Error('QR-Code unvollständig. Bitte neu starten.');
 const unit=9;canvas.width=canvas.height=(n+8)*unit;
 const ctx=canvas.getContext('2d');ctx.fillStyle='white';ctx.fillRect(0,0,canvas.width,canvas.height);ctx.fillStyle='#000';
 for(let i=0;i<q.pixels.length;i++)if(q.pixels[i]==='1')ctx.fillRect((4+i%n)*unit,(4+Math.floor(i/n))*unit,unit,unit);
}
async function startLSC(f){
 const user=codeInput(f);
 const flow=Array.from(crypto.getRandomValues(new Uint8Array(16)),b=>b.toString(16).padStart(2,'0')).join('');
 const c=lsc={flow,timer:null,done:false};
 modal('LSC Smart Connect','<p>QR-Code wird direkt über den C5 angefordert …</p>');
 try{
  const q=await invoke(c,'lscStart',{user});
  c.until=Date.now()+q.seconds*1000;
  modal('Mit LSC scannen',`<div class="stack"><div class="caps">QR-Import · Freigabe</div>
  <canvas id="qrCode" aria-label="QR-Code für den Scanner der LSC-App" style="image-rendering:pixelated;width:min(290px,100%);height:auto;margin:auto"></canvas>
  <p>Öffne auf deinem Handy <b>LSC Smart Connect</b>. Tippe auf der Startseite auf das <b>Scan-Symbol</b> und richte den Scanner der App auf diesen QR-Code. Prüfe und bestätige die angezeigte Freigabe.</p>
  <small>Lass diese Seite offen. Danach wählst du hier die Lampe und die Funktion <b>Startampel</b> oder einen Sektor aus.</small>
  <div class="hint" id="qrHint">Warte auf die Bestätigung in der App …</div>
  <small>Der QR-Code ist nur für dich bestimmt. Nicht teilen. Bei „Home Assistant“ handelt es sich um den von Tuya angezeigten Integrationsnamen.</small></div>`);
  drawQR($('#qrCode'),q);
  c.timer=setTimeout(()=>pollLSC(c),2600);
 }catch(e){qrFail(c,e)}
}
async function pollLSC(c){
 if(!isLSC(c))return;
 try{
  if(Date.now()>c.until)throw Error('Der QR-Code ist abgelaufen. Einen neuen QR-Code anfordern.');
  const q=await invoke(c,'lscPoll');
  if(q.state!=='accepted'){
    const left=Math.max(0,Math.ceil((c.until-Date.now())/1000));
    $('#qrHint').textContent=q.retry?'Verbindung zu Tuya wird erneut geprüft …':'Warte auf Bestätigung · noch '+left+' Sekunden';
    c.timer=setTimeout(()=>pollLSC(c),3000);return;
  }
  modal('Freigabe bestätigt','<p>Deine freigegebenen Geräte werden geladen …</p>');
  c.homes=(await invoke(c,'lscHomes')).homes;
  if(c.homes.length>1)chooseHome(c);else await listLSC(c,0);
 }catch(e){qrFail(c,e)}
}
function chooseHome(c){
 modal('Zuhause auswählen',`<div class="stack"><p>Wo ist die Lampe in der LSC-App eingerichtet?</p>${c.homes.map((name,i)=>btn('lscHome:'+i,esc(name||'Zuhause '+(i+1)),'home')).join('')}</div>`);
}
async function listLSC(c,home,again=false){
 modal('Geräte suchen','<p>Der C5 sucht die freigegebenen Leuchten in deinem Heimnetz …</p>');
 try{
  let r=await invoke(c,again?'lscFind':'lscList',again?{again:true}:{home});
  c.home=home;
  if(r.lamps.length){
    await sleep(900);
    if(!isLSC(c))return;
    r=await invoke(c,'lscFind');
  }
  c.lamps=r.lamps;
  renderLSC(c);
 }catch(e){qrFail(c,e)}
}
function renderLSC(c){
 modal('Gerät auswählen',`<div class="stack"><div class="caps">QR-Import · Auf dem C5 speichern</div>
 <p>${c.lamps.length?'Wähle die eingeschaltete Lampe. Der C5 sucht sie automatisch im WLAN.':'Keine direkt steuerbaren WLAN-Geräte in diesem Zuhause gefunden.'}</p>
 ${c.lamps.map((d,i)=>`<button type="button" class="device" data-act="lscItem:${i}" ${d.known?'disabled':''}>${badge(d)}<span class="grow text">${esc(d.name)}<small>${d.known?'Bereits auf dem C5':d.found?'Im Heimnetz gefunden':'Antippen, um im WLAN zu suchen'}</small></span>${d.known?'✓':ico('add')}</button>`).join('')}
 <div class="actions">${c.homes.length>1?btn('lscHomes','Zuhause wechseln','home'):''}${btn('lscAgain','Erneut suchen','refresh')}</div></div>`);
}
async function selectLSC(c,k){
 let d=c.lamps[k];
 if(!d.found||d.known){
  modal('Leuchte suchen',`<div class="stack"><h3>${esc(d.name)}</h3><p>Lass die Lampe eingeschaltet. Der C5 wartet auf ihre Meldung im Heimnetz.</p><div class="hint" id="searchHint" role="status">Suche läuft …</div></div>`);
  try{
   for(let i=0;i<14&&isLSC(c);i++){
    if(i)await sleep(1000);
    if(!isLSC(c))return;
    const r=await invoke(c,'lscFind',{again:i%2===0});
    c.lamps=r.lamps;d=r.lamps[k];
    if(!d||d.known)return renderLSC(c);
    if(d.found)break;
    $('#searchHint').textContent='Suche im WLAN · '+(i+1)+' von 14';
   }
  }catch(e){qrFail(c,e);return}
  if(!isLSC(c))return;
  if(!d.found){
   modal('Leuchte noch nicht gefunden',`<div class="stack"><p>Prüfe, ob du <b>${esc(d.name)}</b> in LSC Smart Connect schalten kannst. Die Leuchte und der C5 müssen im gleichen Heimnetz sein. Ein Gastnetz kann die Suche verhindern.</p>
   <div class="actions">${btn('lscBack','Zurück')}${btn('lscItem:'+k,'Erneut suchen','refresh','primary')}</div></div>`);
   return;
  }
 }
 modal('Gerät übernehmen',`<form id="lscSave" class="stack" data-i="${k}">
 <div class="hint">Im Heimnetz gefunden. Der C5 prüft die Verbindung, bevor er die Lampe speichert. Die Farbe bleibt unverändert.</div>
 <label>Name<input name="name" value="${esc(d.name)}" required maxlength="44"></label>
 ${roleField(d)}<label>Standort (optional)<input name="room" placeholder="Boxengasse" maxlength="32"></label>
 <label>Geräteart<select name="kind">${options(kinds,d.kind)}</select></label>
 <label id="channelBox" ${d.kind?'hidden':''}>Datenpunkt für den Schalter<input name="channel" type="number" value="1" min="1" max="255"></label>
 <div class="actions">${btn('lscBack','Zurück')}<button class="primary grow">Prüfen und speichern</button></div></form>`);
 const f=$('#lscSave');f.elements.kind.onchange=()=>$('#channelBox').hidden=+f.elements.kind.value!==0;
}
async function findStored(d,automatic=false){
 const flow=Array.from(crypto.getRandomValues(new Uint8Array(16)),b=>b.toString(16).padStart(2,'0')).join('');
 if(!automatic)modal('Im WLAN neu finden',`<div class="stack"><h3>${esc(d.name)}</h3><p>Der C5 sucht die Leuchte. Lass sie eingeschaltet. Die Farbe bleibt unverändert.</p></div>`);
 const label=automatic?$('#feedback'):null;
 if(label)label.textContent='Suche im WLAN …';
 let active=false;
 try{
  await api('lscLocate',{flow,id:d.id,rev:data.rev});active=true;
  for(let n=0;n<18;n++){
   await sleep(850);
   if(!automatic&&!dlg.open)return;
   const r=await api('lscLocated',{flow});
   if(!r.found)continue;
   active=false;
   if(!automatic)dlg.close();
   await reload(false);
   toast(r.changed?'Leuchte gefunden und Zuordnung aktualisiert.':'Leuchte im WLAN bestätigt.');
   return;
  }
  throw Error('Suche abgelaufen. Bitte erneut suchen.');
 }catch(e){
  if(automatic){render();if($('#feedback'))$('#feedback').textContent='Leuchte nicht erreichbar'}
  if(automatic||dlg.open)throw e;
 }finally{if(active)await api('lscStop',{flow}).catch(()=>{})}
}
async function saveLSC(f){
 const c=lsc, fields=f.elements;
 const args={index:+f.dataset.i,rev:data.rev,role:+fields.role.value,name:fields.name.value.trim(),room:fields.room.value.trim(),kind:+fields.kind.value,
 channel:+fields.channel.value};
 const submit=f.querySelector('.primary');
 c.saving=true;submit.disabled=true;submit.textContent='Verbindung wird geprüft …';
 try{
  const res=await invoke(c,'lscSave',args);
  c.done=true;dlg.close();pick=res.id;filter=String(args.role);page='home';
  await reload(false);
  if(res.linked===false){toast('Gerät gespeichert. Bitte unter Leuchten die WLAN-Suche wiederholen.',true);return}
  toast(res.closed?'Gerät geprüft und dauerhaft auf dem C5 gespeichert.':'Gespeichert. Die Abmeldung bei Tuya wurde nicht bestätigt. Freigabe in der App prüfen.',!res.closed);
 }catch(e){
  if(e.code===410)qrFail(c,e);else throw e;
 }finally{c.saving=false;submit.disabled=false;submit.textContent='Prüfen und speichern'}
}
function imports(){
 return `<div class="grid">
 ${lscAnleitung()}
 <section class="card stack"><h2>TP-Link Tapo</h2><p>Neue L920-5 einschalten und vom C5 im Einrichtungsnetz suchen lassen. Der C5 speichert den Zugang und ermittelt die Adresse selbst.</p>${tapoHinzufuegen()}</section>
 <form id="import" class="card stack"><h2>Aus Datei importieren</h2><p>Öffne eine C5-Sicherung, eine TinyTuya-Geräteliste oder eine JSON- oder CSV-Datei. Streckenprofile kannst du einzeln als Entwurf übernehmen.</p>
 <label>Datei auswählen<input type="file" id="file" accept=".json,.csv,.txt"></label>
 <label>Oder Daten einfügen<textarea name="raw" rows="6" placeholder="JSON oder CSV einfügen" spellcheck="false" autocomplete="off"></textarea></label>
 <button class="primary">Vorschau öffnen</button><small>Dateien werden lokal im Browser verarbeitet. Bestehende Geräte werden beim Import übersprungen.</small></form>
 <div class="stack"><section class="card stack"><h2>Geräteliste exportieren</h2><p>Geräteliste mit Längen, Abschnittsaufteilung, Farben, Startfolgen und Sektoreinstellungen als JSON sichern. Passwörter und Geräteschlüssel bleiben auf dem C5.</p>
 ${btn('export','Geräteliste herunterladen')}</section>
 <section class="card stack"><h2>Importformat</h2><p>Beispiel für eine CSV-Datei</p><pre>name,room,ip,type,kind,channel
Ampel,Start,192.168.1.50,wled,rgb,0
Relais,Boxen,192.168.1.51,shelly,switch,0</pre>
 <small>Unterstützt werden tuya35, tuya34, tapo, wled und shelly. Tuya benötigt außerdem das Feld key. Tapo-Zugangsdaten kannst du im Gerätedialog eingeben.</small>
 ${btn('page:help','Anleitung lesen','help')}</section></div></div>`;
}
function csv(s){
 const sep=s.split('\n')[0].includes(';')?';':',',rows=[];let row=[],value='',q=false;
 for(let i=0;i<=s.length;i++){
   const c=s[i]??'\n';
   if(c==='"'){if(q&&s[i+1]==='"'){value+='"';i++}else q=!q}
   else if(!q&&(c===sep||c==='\n')){row.push(value);value='';if(c==='\n'){if(row.some(Boolean))rows.push(row);row=[]}}
   else if(c!=='\r')value+=c;
 }
 if(q||rows.length<2)throw Error('CSV mit Kopfzeile und Geräten erwartet.');
 const keys=rows.shift().map(x=>x.trim());
 return rows.map(row=>Object.fromEntries(keys.map((k,i)=>[k,row[i]??''])));
}
function norm(o){
 const t=String(o.type??'').toLowerCase(), v=String(o.version||'');
 const type=({tuya35:1,tuya34:2,lsc:1,tapo:3,wled:4,shelly:5})[t]||(+t||({'3.4':2,'3.5':1})[v]||0);
 let kind=({rgb:1,switch:0,dimmer:2})[o.kind]??Number(o.kind??(type===5||['cz','kg','pc'].includes(o.category)?0:1));
 const secret=type<=3?String(o.secret||o.key||o.local_key||''):'';
 const d={role:Number(o.role??0),name:String(o.name||'').trim(),room:String(o.room||'').trim(),ip:String(o.ip||o.address||'').trim(),type,kind,secret,
 channel:Number(o.channel??(type<=2?kind?20:1:0)),favorite:[true,'true',1,'1'].includes(o.favorite)};
 if(!Number.isInteger(d.role)||!roles[d.role])throw Error('Unbekannte Streckenfunktion.');
 validate(d);if(type===5&&kind!==0||type===4&&kind!==1)throw Error('Geräteart passt nicht zur Anbindung.');
 return d;
}
function duplicate(a,b){return a.ip===b.ip&&!(a.type===b.type&&a.kind===0&&b.kind===0&&[1,2,5].includes(a.type)&&a.channel!==b.channel)}
function parseImport(raw){
 let obj;raw=raw.trim();
 if(!raw||size(raw)>1500000)throw Error('Datei oder Einfügedaten bis 1,5 MB auswählen.');
 if(/^[{[]/.test(raw)){try{obj=JSON.parse(raw)}catch{throw Error('Ungültiges JSON. Format prüfen.')}}else obj=csv(raw);
 const rows=Array.isArray(obj)?obj:obj.devices||[obj];
 if(!Array.isArray(rows)||rows.length>300)throw Error('Pro Import bis zu 300 Einträge prüfen.');
 const seen=[...data.devices];let space=data.free;
 preview=rows.map((o,i)=>{
   let d;
   try{d=norm(o);
     if(seen.some(x=>duplicate(d,x)))throw Error('Schon vorhanden');
     if(!space)throw Error('Kein freier Platz');
     seen.push(d);space--;return {d};
   }catch(e){return {name:o?.name||'Zeile '+(i+1),err:e instanceof TypeError?'Ungültiger Eintrag':e.message}}
 });
 return preview;
}
// Nur die öffentlichen Felder eines Rennprofils in eine Datei übernehmen.
// Beim Einlesen wird daraus ein neuer Entwurf. Keine Freigabe über alte IPs.
function streckenprofil(x){
 const ungueltig=()=>{throw Error('Das Streckenprofil ist unvollständig oder ungültig.')};
 const nummer=v=>Number.isSafeInteger(v)?v:ungueltig();
 const liste=(v,n)=>Array.isArray(v)&&v.length<=n?v:ungueltig();
 const werte=(o,felder)=>Object.fromEntries(felder.map(k=>[k,nummer(o?.[k])]));
 const p=x?.plan,g=x?.geometry,r=x?.program;
 if(!p||!g||!r||typeof p.enabled!=='boolean'||typeof p.mappedOnly!=='boolean')ungueltig();
 return {
   groups:nummer(x.groups),
   plan:{enabled:p.enabled,mappedOnly:p.mappedOnly,...werte(p,['finish','interval','level']),map:liste(p.map,64).map(nummer)},
   geometry:{...werte(g,['first','lengthMm','offsetMm','totalMm']),widths:liste(g.widths,64).map(nummer)},
   program:{...werte(r,['yellow','green','sector']),steps:liste(r.steps,12).map(v=>werte(v,['h','level','target','ms']))}
 };
}
async function streckenliste(){
 const {rev,devices}=data,eintraege=[];
 for(const {id,name,room,ip,type,kind,channel,favorite,role,capacity} of devices){
   const d={name,room,ip,type,kind,channel,favorite,role};
   if(capacity)d.profile=streckenprofil(await api('stripStored',{id,rev,action:0}));
   eintraege.push(d);
 }
 return {format:'C5-Streckensignale',version:1,devices:eintraege};
}
function profilImport(obj,raw){
 if(obj.version!==1||!Array.isArray(obj.devices)||obj.devices.length>13)throw Error('Unbekanntes Format der C5-Geräteliste.');
 const profile=obj.devices.filter(d=>d?.profile);
 if(!profile.length)return false;
 const ziele=data.devices.filter(d=>d.role&&d.raceCapable);
 modal('Streckenprofile übernehmen',`<section class="stack" id="restoreProfiles">
  <p>Wähle für den gewünschten Ablauf eine eingerichtete Leuchte aus. Die IP-Adresse kann sich geändert haben. Die Funktion am Ziel bleibt erhalten.</p>
  ${profile.map((d,i)=>`<div class="card stack">
    <strong class="text">${esc(d.name)}</strong>
    <small>${esc(roles[d.role]||'')} · ${esc(d.profile.plan?.map?.length)} von ${esc(d.profile.groups)} Abschnitten</small>
    <label>Übernehmen für<select data-target="${i}"><option value="">Leuchte wählen</option>${ziele.map(z=>`<option value="${z.id}" ${z.capacity&&z.capacity!==d.profile.groups?'disabled':''}>${esc(z.name)} · ${roles[z.role]} · ${z.capacity||'Anzahl prüfen'}</option>`).join('')}</select></label>
    <button type="button" class="primary" data-draft="${i}">Als Entwurf öffnen</button>
   </div>`).join('')}
  <small>Eine passende Leuchte fehlt? Richte sie zuerst über Import ein und weise ihr unter Leuchten eine Funktion zu. Die Datei enthält keine Zugangsdaten.</small>
  <button type="button" id="onlyDevices">Nur Geräteliste prüfen</button>
 </section>`);
 const host=$('#restoreProfiles');
 host.onclick=e=>{
   const button=e.target.closest('button');
   if(!button)return;
   run(async()=>{
     if(button.id==='onlyDevices')return geraeteImport(raw);
     const i=+button.dataset.draft;
     const id=host.querySelector(`[data-target="${i}"]`).value;
     const d=ziele.find(z=>String(z.id)===id);
     if(!d)throw Error('Wähle eine passende Leuchte für den Entwurf.');
     await startDialog(d,streckenprofil(profile[i].profile));
   });
 };
 return true;
}
async function previewImport(f){
 const file=$('#file').files[0];
 if(file?.size>1500000)throw Error('Datei zu groß.');
 const raw=file?await file.text():f.elements.raw.value;
 if(size(raw)>1500000)throw Error('Datei oder Eingabe zu groß.');
 if(raw.trimStart().startsWith('{')){
   let obj;
   try{obj=JSON.parse(raw)}catch{throw Error('Ungültiges JSON. Format prüfen.')}
   if(obj?.format==='C5-Streckensignale'&&profilImport(obj,raw))return;
 }
 geraeteImport(raw);f.reset();
}
function geraeteImport(raw){
 parseImport(raw);
 const n=preview.filter(i=>i.d).length;
 modal('Import prüfen',`<form id="confirmImport" class="stack"><p>${n} von ${preview.length} Geräten verfügbar. Bestehende Einträge bleiben erhalten.</p><div>
 ${preview.map((i,k)=>i.d?`<label class="item check"><input type="checkbox" name="device" value="${k}" checked><span class="text">${esc(i.d.name)}<small>${esc(i.d.ip)} · ${types[i.d.type]} · ${kinds[i.d.kind]}</small></span></label>`:`<div class="item text">${esc(i.name)}<small>${esc(i.err)}</small></div>`).join('')}</div>
 <button class="primary" ${!n?'disabled':''}>Auswahl auf C5 speichern</button></form>`);
}
function download(name,obj){
 const url=URL.createObjectURL(new Blob([JSON.stringify(obj,null,2)],{type:'application/json'}));
 const a=document.createElement('a');a.href=url;a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(url),2000);
}
function speicherAnzeige(){
 const {firmwareBytes:n,slotBytes:limit,flashBytes:gesamt}=data;
 if(!(n>0&&limit>=n))return '';
 const bytes=n=>n.toLocaleString('de-DE')+' Byte';
 return `<div class="capacity">
  <div class="between"><b>Firmware</b><strong>${(100*n/limit).toLocaleString('de-DE',{maximumFractionDigits:1})} %</strong></div>
  <progress max="${limit}" value="${n}" aria-label="Firmwarebelegung"></progress>
  <small>${bytes(n)} von ${bytes(limit)} belegt</small>
  <b>${bytes(limit-n)} frei</b>
  <small>Der C5 hat insgesamt ${gesamt/1048576} MB Flash. Der Balken gilt für den aktiven Programmbereich.</small></div>`;
}
function wifi(){
 return `<div class="grid"><div class="stack"><section class="card stack">
 <div class="between"><h2>Heim-WLAN</h2>${online()}</div>
 <div><h3 class="text">${esc(data.ssid||'Keine Verbindung')}</h3><small>${data.online?esc(data.address)+' · '+data.rssi+' dBm':''}</small></div>
 <div class="hint">${data.stored?'WLAN-Name und Passwort sind dauerhaft auf dem C5 gespeichert.':'Richte dein Heimnetz für automatische Verbindungen ein.'}</div>
 <div class="line"></div>
 <form id="network" class="stack"><h3>${data.stored?'WLAN wechseln':'WLAN einrichten'}</h3>
 <label>Netzwerkname (SSID)<input id="ssid" name="ssid" autocomplete="off" placeholder="Dein WLAN" required maxlength="32"></label>
 ${btn('scan','WLANs suchen','wifi')}<div id="networks" hidden></div>
 <label>WLAN-Passwort<input name="wlanText" type="text" required autocomplete="off" autocapitalize="off" autocorrect="off" spellcheck="false" minlength="8" maxlength="63" placeholder="Sichtbar eingeben oder einfügen"></label>
 <small>Der C5 prüft die Anmeldung vor dem Speichern. Bei einem Fehler behält er das bisherige WLAN. Die Adresse kann sich ändern.</small>
 <button class="primary">Prüfen und speichern</button></form></section>
 <form id="track" class="card stack"><h2>C-Host · Startampel</h2>
 <label>IPv4-Adresse des C-Hosts<input name="sender" maxlength="15" autocomplete="off" placeholder="Leer zum Abschalten" value="${esc(data.trackHost||'')}"></label>
 <small>Auf dem C-Host die Seite /track-light öffnen und dort die Adresse dieser Ampel eingeben. Alle aktiven Startampeln folgen dem Rennen mit ihrem eigenen Ablauf. Leuchten unter Leuchten → Zuordnung ändern auf Reserve stellen, um sie auszunehmen. Ohne aktives Profil sind es 50 %. Nur in einem vertrauenswürdigen Heimnetz verwenden.</small>
 <button class="primary">C-Host speichern</button></form>
 <section class="card stack"><h2>System</h2><span class="muted">ESP32-C5 · smart-c5.local · ${Math.floor(data.uptime/60)} Min. in Betrieb</span>
 ${speicherAnzeige()}${btn('restart','C5 neu starten','refresh')}</section></div>
 <div class="stack"><form id="ap" class="card stack"><div class="between"><h2>Zugangspunkt</h2><span class="chip ${data.ap?'green':''}">${data.ap?'Aktiv':'Bereit'}</span></div>
 <div><h3>${esc(data.apName)}</h3><small>http://192.168.247.1</small></div>
 <label>AP-Modus<select name="mode"><option value="auto" ${!data.permanent?'selected':''}>Automatisch bei WLAN-Ausfall</option><option value="always" ${data.permanent?'selected':''}>Immer aktiv</option></select></label>
 <small>Offenes Einrichtungs-WLAN. Verbinde dich direkt mit ${esc(data.apName)} und öffne http://192.168.247.1. In Automatik endet der Zugangspunkt nach der Einrichtung, wenn kein Gerät mehr verbunden ist.</small>
 <button class="primary">AP-Einstellungen speichern</button></form>
 <section class="card stack"><h2>Direkt im Heimnetz</h2><p>Auf jedem Handy, Tablet oder Computer im gleichen Netz öffnen.</p>
 <a href="http://smart-c5.local/">http://smart-c5.local/</a><small>Lokales HTTP. Jeder im selben Netz kann die Geräte bedienen. Gespeicherte Zugangsdaten werden nicht angezeigt.</small></section></div></div>`;
}
async function changeWifi(ssid,password){
 if(size(ssid)>32||size(password)<8||size(password)>63)throw Error('Netzname bis 32 Byte und Passwort mit 8 bis 63 Byte eingeben.');
 await api('wifi',{ssid,password});
 dlg.close();
 modal('WLAN wird geprüft','<p>Der C5 testet die Verbindung und speichert das WLAN nach erfolgreicher Anmeldung. Bei einer neuen Adresse öffne <b>http://smart-c5.local</b>.</p>');
 await sleep(2200);
 for(let i=0;i<20;i++){
   try{
    const j=await api('overview');if(!j.testing){
      data=j;dlg.close();page='wifi';render();
      if(j.wifiResult===2&&j.online)toast('Verbunden und dauerhaft gespeichert');
      else toast('WLAN nicht übernommen. Bisheriges Profil behalten.',true);
      return;
    }
   }catch{return}
   await sleep(2000);
 }
}
async function scanWifi(){
 const box=$('#networks');box.hidden=false;box.textContent='WLANs werden gesucht …';
 for(let i=0;i<26;i++){
 const j=await api('scan');
 if(j.pending){await sleep(650);continue}
 const names=[...new Set(j.networks)];box.innerHTML=names.length?`<select aria-label="Gefundene WLANs"><option value="">WLAN auswählen …</option>${names.map(n=>'<option>'+esc(n)+'</option>').join('')}</select>`:'Kein WLAN gefunden. Du kannst den Namen direkt eingeben.';
 if(names.length)box.firstChild.onchange=e=>$('#ssid').value=e.target.value;
 return;
 }
 box.textContent='Suche abgelaufen. Netzname manuell eingeben.';
}

function help(){
 const texts=[
 ['Leiste bekommt eine andere IP','Der C5 prüft die Gerätekennungen beim WLAN-Start und regelmäßig im Heimnetz. Nach einem Verbindungsfehler sucht er erneut. Erst nach erfolgreichem Lesen der Leuchte ändert er die gespeicherte Adresse. Unter Leuchten → Jetzt prüfen kannst du die Suche direkt starten. Gespeicherte Längen und Abläufe kannst du mit Vorschau auch bei ausgeschalteter Leiste bearbeiten.'],
 ['Startampel und Sektoren','Unter Leuchten mit dem Stift die Funktion wählen. Auf Strecke nach Startampel oder Sektor filtern, dann die Leuchte antippen. Rot, Gelb, Grün, Blau und Aus senden sofort einen Test an die ausgewählte Farbleuchte. Die Signaltasten wechseln die ganze Leiste. Für die Aufteilung von LSC oder Tapo wähle unter Leuchten die Funktion Startampel und dann Länge und Startablauf. Reserve ist für noch nicht zugeordnete Leuchten gedacht. Für die automatische Startampel unter WLAN die C-Host-Adresse speichern. Am C-Host unter Zeitnahme → WLAN-Startampel die Adresse des C5 eintragen.'],
 ['Länge, Zuschnitt und mehrere Leisten','Unter Leuchten die Zuordnung ändern und Startampel wählen. Über Länge und Startablauf in Zentimetern die Länge eintragen, erste Zone und Anzahl wählen. Bei gekürzten Leisten zählen nur die nutzbaren Zonen. Unter Randstücke und Verlängerungen kannst du die Breiten in Millimetern anpassen. Nach Länge verteilt die Felder anhand der Mitte jeder Zone. Für zwei hintereinander montierte Leisten mit 300 und 500 cm trägst du bei beiden 800 cm gesamt ein, als Anfang 0 und 300 cm. Danach für beide Nach Länge wählen und speichern. Wenn sich die Zahl der Zonen geändert hat, wähle Abschnitte neu auslesen. Länge und Anzahl bleiben bis zur eigenen Anpassung unverändert. Die maximale Zahl adressierbarer Zonen bestimmt der Controller.'],
 ['Start und Sektoren','Unter Eigene Farben und Schrittfolge kannst du bis zu zwölf Schritte einstellen und die Farben für Gelb und Grün wählen. Eigener Farbton erlaubt 0 bis 359 Grad. 0 steht für Rot, 120 für Grün und 240 für Blau. Die Probe auf der Seite Strecke testet alle gespeicherten Startampeln gemeinsam. Für einen Sektor zuerst die Funktion unter Leuchten wählen und dann Sektorsignale einschalten. Allgemeine Flaggen sind optional. Einzelne Sektornummern sendet der aktuelle C-Host noch nicht.'],
 ['Fünf rote Startlichter','Unter Strecke bei deiner Startampel auf Startampel einrichten oder Startampel bearbeiten tippen. Prüfe mit Abschnitte testen die letzte sichtbare Nummer. Stelle diese Anzahl ein, verteile die Felder und wähle den Ablauf. Für die Tapo L920-5 teilt Gleichmäßig die 50 Zonen in fünf Felder mit je zehn Zonen. Der C5 setzt alle wartenden Zonen auf 0 %. Bei LSC bleiben sie mit 1 % Blau an. Die getestete LSC-Leiste zeigt für Schwarz Restlicht. Mit Leiste testen kannst du die Folge vor dem Speichern ausprobieren. Für den Rennbetrieb setze das Häkchen für den C-Host und wähle Auf C5 speichern. Die Einstellung bleibt nach dem Ausschalten erhalten.'],
 ['Erster Start und WLAN','Versorge den C5 per USB mit Strom. Er verbindet sich mit dem gespeicherten WLAN. Ohne Profil startet sein eigenes WLAN sofort, bei Verbindungsverlust nach rund 42 Sekunden. Verbinde dich mit dem C5-WLAN und öffne http://192.168.247.1. Wähle WLAN, suche dein Heimnetz und speichere das Passwort. Danach öffnest du http://smart-c5.local im Heimnetz.'],
 ['Leuchten einrichten','Für LSC unter Leuchten → Hinzufügen den QR-Import wählen. Der C5 findet die Lampe im Heimnetz. Beim Bearbeiten einer gespeicherten LSC-Leuchte kannst du „Im WLAN neu finden“ wählen. Nur bei manueller Einrichtung anderer Geräte brauchst du die Adresse. Speichern legt das Profil an, die Streckenansicht fragt den Zustand ab. Der Stift öffnet die Bearbeitung, der Stern markiert Favoriten. Entfernen löscht das lokale Profil. Schaltbefehle werden nicht automatisch wiederholt.'],

 ['LSC und Tuya manuell','Das Gerät muss bereits aktiviert sein. Für Tuya 3.4 oder 3.5 brauchst du den 16 Byte langen lokalen Geräteschlüssel. Leuchtmittel nutzen Datenpunkte 20, 21, 22 und 24. Bei Schaltern gibst du den passenden Datenpunkt an, oft 1. Die vorhandene LSC-Leiste erscheint automatisch. Nach einem Adresswechsel kannst du unter Leuchten → Bearbeiten die Adresse erneut prüfen und zuordnen.'],
 ['Tapo L920-5 direkt einrichten','Neue Leiste einschalten. Unter Import auf Neue Tapo L920-5 einrichten tippen. Suche starten und die Geräteangabe prüfen. Dann Mit WLAN verbinden und speichern wählen. Das kann etwa eine Minute dauern. Das Handy bleibt im Heimnetz. Der C5 merkt sich die lokale Anmeldung und sucht die Adresse selbst. Bei einer Unterbrechung wähle Gespeicherte Einrichtung fortsetzen. Wähle als Funktion Startampel. Tippe unter Strecke auf diese Leiste und dann auf Startampel einrichten. Die Signaltasten gelten für die ganze Leiste. Über Leuchten → Stift → Im WLAN neu finden lässt sich die Adresse aktualisieren. Beim Entfernen des Geräts geht der auf dem C5 erzeugte Zugang verloren.'],
 ['TP-Link Tapo mit App-Konto','Für eingerichtete Tapo-Leuchten und Steckdosen mit KLAP v2. Wähle den passenden Gerätetyp und trage die bei Tapo verwendete E-Mail und das Passwort einmal ein. Der Browser berechnet daraus den dauerhaften Anmeldeschlüssel. Einige Geräte erfordern die Freigabe der Drittanbieter-Kompatibilität in Tapo. Ältere Verschlüsselungsverfahren und Geräte hinter einem Hub werden nicht unterstützt.'],
 ['WLED und Shelly','WLED nutzt die lokale JSON-Schnittstelle. RGB-Farben stellen Segment 0 auf eine feste Farbe. Shelly unterstützt Switch.GetStatus und Switch.Set ab Generation 2, Kanal 0 bis 15. Beide Profile setzen im aktuellen Stand einen lokalen HTTP-Zugriff ohne zusätzliche Anmeldung voraus.'],
 ['Dateien importieren','Import liest eine JSON-Liste oder ein Objekt mit devices sowie CSV mit Komma oder Semikolon. Für TinyTuya brauchst du name, ip, version (3.4 oder 3.5) und key. Prüfe Geräteart und Kanal vor dem Import. Die exportierte Geräteliste enthält die Streckenprofile ohne Zugangsdaten. Zum Wiederherstellen die Datei öffnen, das Ziel auswählen und den Entwurf prüfen. Erst Auf C5 speichern schreibt das Profil. Für Tuya kannst du in der Datei einen lokalen Schlüssel ergänzen. Für Tapo gib die Geräteanmeldung im Dialog zum Hinzufügen ein.'],
 ['Speicherung und Datenschutz','Der C5 speichert WLAN, Leuchten, Funktionen, Standorte, Favoriten, Schlüssel und AP-Einstellungen im Flash. Nach einem Neustart sucht er die bekannten LSC- und Tapo-Leisten im WLAN. Ein Stromausfall löst keine Schaltaktion aus. Das Einrichtungs-WLAN ist offen. Nutze es nur in einer vertrauten Umgebung. Die Oberfläche verwendet lokales HTTP. Nutze sie nur in einem vertrauenswürdigen Netz, ohne Portfreigabe. Für die Uhrzeit nutzt der C5 den Browser. Die Geräte selbst können weiterhin Herstellerdienste verwenden.']
 ];
 return `<div class="stack">${lscAnleitung()}<section class="card">${texts.map(([title,p],i)=>`<details ${i===0?'open':''}><summary>${title}</summary><p>${p}</p></details>`).join('')}</section></div>`;
}
async function reload(read=true){
 data=await api('overview');render();
 if(read&&page==='home'&&data.online&&akt()&&!akt().capacity)await control(0,false);
}
async function action(el){
 const [op,v]=el.dataset.act.split(':'),id=Number(v),d=data?.devices.find(x=>x.id===id);
 if(op==='page'){page=v;preview=[];render();window.scrollTo(0,0);if(v==='home')await reload();return}
 if(op==='refresh')return reload();
 if(op==='tapoNew')return tapoNeu();
 if(op==='tapoFind'||op==='tapoResume')return tapoAktion(op);
 if(op==='lsc')return openLSC();
 if(op==='lscRemember')return editCode(false);
 if(op==='lscForget')return editCode(true);
 if(op==='lscRestart'){stopLSC();return openLSC()}
 if(op==='lscHome')return listLSC(lsc,id);
 if(op==='lscHomes')return chooseHome(lsc);
 if(op==='lscItem')return selectLSC(lsc,id);
 if(op==='tapoLocate'){
   const t=await api('tapoLocate',{id,rev:data.rev});dlg.close();await reload(false);
   toast(t.changed?'Neue Adresse auf dem C5 gespeichert.':'Tapo im Heimnetz bestätigt.');return;
 }
 if(op==='locate')return findStored(d);
 if(op==='manual')return editor();
 if(op==='lscAgain')return listLSC(lsc,lsc.home,true);
 if(op==='lscBack')return renderLSC(lsc);
 if(op==='add'){
  modal('Leuchte hinzufügen',`<div class="stack"><div><h3>LSC Smart Connect</h3><p>Wähle die Lampe nach dem Scannen aus. Der C5 findet sie automatisch im WLAN.</p></div>${lscButton()}
  <div><h3>TP-Link Tapo</h3><p>Eine neue L920-5 direkt über den C5 ins Heimnetz aufnehmen.</p></div>${tapoHinzufuegen()}
  <div><h3>Andere Geräte</h3><p>TP-Link Tapo, WLED, Shelly oder ein vorhandener lokaler Schlüssel.</p></div>${btn('manual','Manuell hinzufügen','add')}</div>`);return;
 }
 if(op==='edit')return editor(d);
 if(op==='pick'||op==='filter'){if(op==='pick')pick=id;else filter=el.dataset.role;render();if(akt()&&!akt().capacity)await control(0,false);return}
 if(op==='favorite'){const {name,ip,room,type,kind,channel,role}=d;return save([{id,role,name,ip,room,type,kind,channel,favorite:!d.favorite}])}
 if(op==='delete'){
   modal('Gerät entfernen?',`<div class="stack"><p class="text">„${esc(d.name)}“ und den gespeicherten Zugang vom C5 löschen?${!id?' Das entfernt auch die bisherige USB-Zuordnung der LSC-Leiste.':d.tapoBound?' Dabei geht der Gerätezugang verloren. Zum erneuten Einrichten kann ein Werksreset der Tapo nötig sein.':''} Das Gerät selbst bleibt unverändert.</p><div class="actions">${btn('close','Abbrechen')+btn('erase:'+id,'Vom C5 löschen','','danger')}</div></div>`);return;
 }
 if(op==='erase'){await api('delete',{rev:data.rev,id,confirmed:true});dlg.close();await reload(false);toast('Gerät entfernt');return}
 if(op==='testAll')return gesamtprobe();
 if(op==='locateAll')return sucheAlle();
 if(op==='demoStart'||op==='demoStop')return $('#raceDemo').lauf(op==='demoStop');
 if(op==='sector'){
   await api('sector',{rev:data.rev,sector:id-1,color:el.dataset.act.split(':')[2]});
   toast(roles[id]+' · Signal gesendet');return;
 }
 if(op==='plan')return startDialog(d||akt());
 if(op==='strip')return stripDialog();
 if(op==='range'){
  const f=$('#stripPaint');f.elements.first.value=id;f.elements.last.value=el.dataset.act.split(':')[2];f.oninput();return;
 }
 if(op==='read')return control(0);
 if(op==='power'){if(akt().on<0)return control(0);return control(akt().on?1:2)}
 if(['preset','off','apply'].includes(op))return control(signal(op,v).action);
 if(op==='scan')return scanWifi();
 if(op==='restart'&&confirm('C5 neu starten? Alle gespeicherten Profile bleiben erhalten.')){
   await api('restart');toast('C5 startet neu …');await sleep(9500);location.reload();return;
 }
 if(op==='export')download('C5-Streckensignale.json',await streckenliste());
}
document.addEventListener('click',e=>{
 const el=e.target.closest('[data-act]');if(!el)return;
 if(el.dataset.act==='close'){if(!lsc?.saving)dlg.close();return}
 if(switching){
   const [op,v]=el.dataset.act.split(':');
   if(['preset','off','apply'].includes(op)){
     nextSignal=signal(op,v);
     if($('#feedback'))$('#feedback').textContent='Letzte Auswahl wird übernommen …';
   }
   return;
 }
 run(()=>action(el));
});
document.addEventListener('submit',e=>{
 e.preventDefault();const f=e.target,v=f.elements;
 run(async()=>{
 if(f.id==='tapoBind')return tapoAktion('tapoJoin',{name:v.alias.value.trim(),role:+v.role.value,confirmed:true});
 if(f.id==='startPlan')return f.uebernehmen();
 if(f.id==='stripPaint')return stripPaint(f);
 if(f.id==='lscStart')return startLSC(f);
 if(f.id==='lscSave')return saveLSC(f);
 if(f.id==='editor')return saveEditor(f);
 if(f.id==='track'){await api('track',{ip:v.sender.value.trim()});await reload(false);toast('C-Host-Einstellung gespeichert');return}
 if(f.id==='network')return changeWifi(v.ssid.value,v.wlanText.value);
 if(f.id==='ap'){await api('ap',{permanent:v.mode.value==='always'});f.reset();toast('AP-Einstellungen gespeichert');await sleep(900);return reload(false)}
 if(f.id==='import')return previewImport(f);
 if(f.id==='confirmImport'){
   const rows=new FormData(f).getAll('device').map(k=>preview[k].d);
   if(!rows.length)throw Error('Bitte etwas zum Import auswählen.');
   await api('save',{rev:data.rev,devices:rows});dlg.close();toast('Auswahl auf dem C5 gespeichert');
   page='devices';return reload(false);
 }
 });
});
dlg.addEventListener('cancel',e=>{if(lsc?.saving)e.preventDefault()});
dlg.addEventListener('close',()=>{if(dlg.open)return;stopLSC();preview=[];dlg.innerHTML=''});
document.addEventListener('input',e=>{
 const t=e.target;
 if(t.id==='search')document.querySelectorAll('[data-query]').forEach(x=>x.hidden=!x.dataset.query.includes(t.value.toLowerCase()));
 if(t.id==='custom'){fromHex(t.value);updatePaint()}
 if(t.id==='bri'){paint.v=+t.value;updatePaint()}
 if(t.id==='hue'){paint.h=+t.value;paint.s=100;paint.white=false;updatePaint()}
});
run(async()=>{try{await reload()}catch(e){if(!data)root.innerHTML='<section class="auth card stack">'+brand+'<p>C5 nicht erreichbar.</p><button data-act="refresh">Neu laden</button></section>';throw e}});
})();

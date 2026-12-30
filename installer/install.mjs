const ui = id => document.getElementById(id);
const flashHash = b => globalThis.SparkMD5.ArrayBuffer.hash(b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength));
const block = msg => {throw new Error(msg)};
async function pruefen(p){
  const files=[];
  for(const [i,x] of p.parts.entries()){
    if(x.address!==[8192,32768,57344,65536][i])block('Die Speicheraufteilung passt nicht.');
    const data=Uint8Array.from(atob(x.b64),c=>c.charCodeAt(0));
    const hash=await crypto.subtle.digest('SHA-256',data);
    const sha=Array.from(new Uint8Array(hash),v=>v.toString(16).padStart(2,'0')).join('');
    if(!data.length||data.length>[24576,3072,8192,3342336][i]||sha!==x.sha256||flashHash(data)!==x.md5)
      block('Die Installationsdatei ist beschädigt.');
    files.push({address:x.address,data});
  }
  if(files.length!==4||files[3].data[12]!==23||files[3].data.length!==p.versions[0].length||
     flashHash(files[3].data)!==p.versions[0].md5)block('Die Firmware passt nicht zum C5.');
  return files;
}
async function profil(loader,p,files){
  if(loader.chip?.IMAGE_CHIP_ID!==23||loader.chip.CHIP_NAME!=='ESP32-C5')
    block('Bitte einen ESP32-C5 auswählen.');
  const info=await loader.getSecurityInfo(false);
  if(!loader.IS_STUB||loader.secureDownloadMode!==false||info.chipId!==23||info.flags!==0||
     info.flashCryptCnt!==0||![6,7].includes(info.keyPurposes?.length)||info.keyPurposes.slice(0,6).some(k=>k!==0))
    block('Geräteschutz aktiv oder unklar. Schreiben ist gesperrt.');
  if(await loader.detectFlashSize()!=='8MB')block('Dieses Paket benötigt einen ESP32-C5 mit 8 MB.');
  if(await loader.flashMd5sum(0,p.flash)===p.blank)return 'leer';
  for(let i=0;i<3;i++){
    const ist=await loader.flashMd5sum(files[i].address,files[i].data.length);
    if(ist!==p.parts[i].md5&&!(i===2&&ist===p.emptyOta))
      block('Andere Firmware oder abweichende Speicheraufteilung. Das Board bleibt unverändert.');
  }
  for(const [i,alt] of p.versions.entries()){
    if(await loader.flashMd5sum(65536,alt.length)===alt.md5)return i?'update':'aktuell';
  }
  block('Keine bekannte C5-Ampelversion. Das Board bleibt unverändert.');
}
async function schreiben(loader,p,files,modus,progress){
  if(!['leer','update'].includes(modus)||await profil(loader,p,files)!==modus)
    block('Die erneute Prüfung hat das Ziel nicht bestätigt.');
  const send=modus==='leer'?files:[files[3]];
  await loader.writeFlash({fileArray:send,flashMode:'keep',flashFreq:'keep',flashSize:'keep',
    eraseAll:false,compress:true,calculateMD5Hash:flashHash,
    reportProgress(i,aktuell,gesamt){if(gesamt)progress(Math.floor(98*(i+aktuell/gesamt)/send.length))}});
  for(const part of send){
    if(await loader.flashMd5sum(part.address,part.data.length)!==flashHash(part.data))
      block('Prüfung der geschriebenen Firmware fehlgeschlagen. Verbindung kontrollieren.');
  }
  progress(100);
}

const verbinden=ui('connect'),install=ui('install'),trennen=ui('close'),bar=ui('progress');
let ziel=null,files=null;
function status(text,fehler=false){ui('notice').textContent=text;ui('notice').className=fehler?'bad':''}
function tasten(aktiv){
  verbinden.hidden=!!ziel;verbinden.disabled=aktiv||!files;
  install.hidden=!ziel||ziel.modus==='aktuell';install.disabled=aktiv;
  trennen.hidden=!ziel;trennen.disabled=aktiv;
}
async function ende(){
  const z=ziel;ziel=null;
  if(!z)return;
  try{if(z.loader?.chip)await z.loader.after('hard_reset')}catch{}
  try{await z.transport.disconnect()}catch{}
}
verbinden.onclick=async()=>{
  tasten(true);bar.hidden=true;
  try{
    const port=await navigator.serial.requestPort();
    status('Chip, Speicher und bisherige Firmware werden geprüft …');
    const transport=new Transport(port);
    const terminal={clean(){},write(){},writeLine(){}};
    const loader=new ESPLoader({transport,baudrate:115200,terminal});
    ziel={transport,loader};
    await loader.main();
    const modus=await profil(loader,paket,files);
    ziel.modus=modus;
    install.textContent=modus==='update'?'Ampel aktualisieren':'Auf leeren C5 installieren';
    status(modus==='aktuell'?'Diese Version ist schon installiert. Mit „Trennen“ startet die Ampel wieder.':
      modus==='update'?'C5 Ampel erkannt. Beim Update bleiben WLAN und Streckenprofile gespeichert.':
      'Leerer ESP32-C5 mit 8 MB erkannt. Das Board ist bereit für die Erstinstallation.');
  }catch(e){
    await ende();
    if(e.name==='NotFoundError')status('Keine Auswahl. Du kannst einen C5 verbinden.');
    else status(e.message?.match(/^(Bitte |Geräteschutz|Dieses Paket|Andere Firmware|Keine bekannte)/)?e.message:
      'Verbindung fehlgeschlagen. USB-Kabel prüfen und andere Programme am Anschluss schließen.',true);
  }finally{tasten(false)}
};
trennen.onclick=async()=>{tasten(true);await ende();status('Verbindung getrennt.');tasten(false)};
install.onclick=async()=>{
  if(!ziel||install.disabled)return;
  tasten(true);bar.value=0;bar.hidden=false;
  status('Firmware wird geprüft und geschrieben. USB angeschlossen lassen.');
  try{
    await schreiben(ziel.loader,paket,files,ziel.modus,n=>bar.value=n);
    await ende();status('Installation geprüft. Die Ampel startet jetzt neu.');
  }catch(e){
    await ende();status('Die Installation wurde nicht vollständig bestätigt. USB prüfen und erneut verbinden.',true);
  }finally{tasten(false)}
};
async function init(){
  try{
    files=await pruefen(paket);
    if(!isSecureContext||!navigator.serial){
      status('Die Datei ist geprüft. Zum Installieren lokal in Chrome oder Edge auf einem Computer öffnen.',true);return;
    }
    tasten(false);status('Paket geprüft. Jetzt den Ampel-C5 auswählen.');
  }catch{status('Die Installationsdatei konnte nicht geprüft werden.',true)}
}
init();

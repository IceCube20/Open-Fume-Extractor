#pragma once
namespace ofe_node_cli_web {
static const char HTML[] = R"HTML(
<style>
.node-cli{max-width:1120px;margin:0 auto}.cli-tools{display:flex;align-items:end;gap:12px;margin-bottom:16px;flex-wrap:wrap}.cli-target{flex:1 1 260px;min-width:0}.cli-target label{margin-top:0}.cli-tools button{flex:none}.cli-console{margin:0;min-height:320px;height:48vh;max-height:640px;overflow:auto;padding:16px;border:1px solid var(--line);border-radius:6px;background:var(--card);color:var(--text);font:14px/1.55 ui-monospace,Consolas,monospace;white-space:pre-wrap;overflow-wrap:anywhere;letter-spacing:0}.cli-command{display:flex;gap:12px;align-items:end;margin-top:16px}.cli-command>div{flex:1;min-width:0}.cli-command label{margin-top:0}.cli-command button{flex:none;min-height:42px}.cli-state{min-height:24px;margin:12px 0 0;color:var(--muted)}button:disabled{opacity:.5;cursor:default}@media(max-width:520px){.cli-tools{gap:10px}.cli-command{flex-wrap:wrap}.cli-command>div{flex-basis:100%}.cli-command button{flex:1}.cli-console{min-height:260px;padding:12px}}
</style>
<section class="node-cli">
<div class="cli-tools"><div class="cli-target"><label for="cli-target" id="cli-target-label">Node</label><select id="cli-target"></select></div><button type="button" class="secondary" id="cli-refresh" title="Refresh nodes" aria-label="Refresh nodes">&#8635;</button><button type="button" class="secondary" id="cli-clear">Clear</button><button type="button" class="secondary" id="cli-download">Download</button><button type="button" class="secondary" id="cli-crash-download">Crash report</button></div>
<pre id="cli-output" class="cli-console" role="log" aria-label="CLI output" tabindex="0"></pre>
<form id="cli-form" class="cli-command"><div><label for="cli-command" id="cli-command-label">Command</label><input id="cli-command" maxlength="63" autocomplete="off" autocapitalize="off" spellcheck="false" list="cli-commands" placeholder="help"><datalist id="cli-commands"><option value="help"><option value="resetinfo"><option value="crash"><option value="crash download"><option value="faults"><option value="info"><option value="status"><option value="heap"><option value="tasks"><option value="busdiag"><option value="modules"><option value="module 0x20"><option value="routes"><option value="network"><option value="mqtt"><option value="log"><option value="webcert"><option value="io"><option value="perf"><option value="perf detail"><option value="perf sync"><option value="perf frames"><option value="perf reset"><option value="perf auto status"><option value="perf auto on"><option value="perf auto off"><option value="render"><option value="tile"><option value="refresh"><option value="ppa"><option value="rotcopy"><option value="busdiag reset"><option value="timerdiag"><option value="timerdiag previous"><option value="wifidiag"><option value="rgbprobe"><option value="rgbresync"><option value="qspibench"><option value="qspi sync"><option value="qspi async"><option value="reboot confirm"></datalist></div><button type="submit" id="cli-send">Send</button><button type="button" class="secondary" id="cli-cancel" disabled>Cancel</button></form>
<p id="cli-state" class="cli-state" role="status" aria-live="polite"></p>
</section>
)HTML";
static const char JS[] = R"JS(
(()=>{'use strict';
const $=id=>document.getElementById(id),de=window.ofeCliGerman,word=(a,b)=>de?a:b;
const target=$('cli-target'),input=$('cli-command'),output=$('cli-output'),state=$('cli-state');
let busy=false,controller=null,nodes=[],history=[],historyAt=0;
$('cli-target-label').textContent=word('Ziel','Target');$('cli-command-label').textContent=word('Befehl','Command');
for(const [id,a,b] of [['cli-clear','Leeren','Clear'],['cli-download','CLI-Protokoll','CLI log'],['cli-crash-download','Absturzbericht','Crash report'],['cli-send','Senden','Send'],['cli-cancel','Abbrechen','Cancel']])$(id).textContent=word(a,b);
$('cli-refresh').title=$('cli-refresh').ariaLabel=word('Nodes aktualisieren','Refresh nodes');
const errors={UNSUPPORTED:word('CLI mit dieser Modul-Firmware noch nicht unterstützt.','CLI is not supported by this module firmware.'),OFFLINE:word('Node offline.','Node offline.'),BUSY:word('Node oder Bus beschäftigt.','Node or bus busy.'),TIMEOUT:word('Keine Antwort vom Node.','No response from node.'),STALE:word('Antwort abgelaufen oder durch eine andere Sitzung ersetzt.','Response expired or replaced by another session.'),INVALID:word('Ungültige Anfrage oder Antwort.','Invalid request or response.')};
function append(text){output.textContent=(output.textContent+text).slice(-65536);output.scrollTop=output.scrollHeight;}
function controls(){const node=nodes.find(n=>n.addr===Number(target.value)),usable=node&&node.online&&node.supported;target.disabled=busy;$('cli-refresh').disabled=busy;input.disabled=busy||!usable;$('cli-send').disabled=busy||!usable;$('cli-crash-download').disabled=busy||!usable||node?.diagnostics_supported===false;$('cli-cancel').disabled=!busy;}
function selection(){const node=nodes.find(n=>n.addr===Number(target.value));state.textContent=!node?'':!node.online?errors.OFFLINE:!node.supported?errors.UNSUPPORTED:word('Bereit','Ready');controls();}
async function refresh(){try{const selected=target.value,r=await fetch('/cli/nodes',{cache:'no-store'});if(!r.ok)throw Error('HTTP '+r.status);nodes=await r.json();target.replaceChildren();for(const n of nodes){const o=document.createElement('option');o.value=String(n.addr);o.textContent=(n.addr?'0x'+n.addr.toString(16).padStart(2,'0').toUpperCase()+' ':'')+n.name+(!n.online?' · Offline':!n.supported?' · '+word('Nicht unterstützt','Unsupported'):'');target.append(o);}if(nodes.some(n=>String(n.addr)===selected))target.value=selected;selection();}catch(e){state.textContent=e.message;}}
target.addEventListener('change',selection);$('cli-refresh').addEventListener('click',refresh);
$('cli-clear').addEventListener('click',()=>{output.textContent='';});
$('cli-download').addEventListener('click',()=>{const url=URL.createObjectURL(new Blob([output.textContent],{type:'text/plain;charset=utf-8'})),a=document.createElement('a');a.href=url;a.download='open-fume-extractor-cli.txt';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);});
$('cli-cancel').addEventListener('click',()=>controller?.abort());
$('cli-crash-download').addEventListener('click',()=>{input.value='crash download';$('cli-form').requestSubmit();});
input.addEventListener('keydown',e=>{if(e.key==='ArrowUp'||e.key==='ArrowDown'){e.preventDefault();historyAt=Math.max(0,Math.min(history.length,historyAt+(e.key==='ArrowUp'?-1:1)));input.value=history[historyAt]||'';}});

function crc32(seed,bytes){let crc=(seed^0xFFFFFFFF)>>>0;for(const byte of bytes){crc^=byte;for(let bit=0;bit<8;bit++)crc=(crc>>>1)^((crc&1)?0xEDB88320:0);}return(crc^0xFFFFFFFF)>>>0;}
async function query(node,command,signal,emit){
 const random=new Uint32Array(1);crypto.getRandomValues(random);const id=random[0]||1,addr=node.addr;
 const capacity=addr===0?8192:node.output_capacity||1024,pageLimit=Math.ceil((capacity-1)/182);
 if(![1024,8192].includes(capacity))throw Error(errors.INVALID);
 let offset=0,total=null,combined='';
 for(let packet=0;packet<pageLimit;packet++){
  let page;
  for(let retry=0;retry<300;retry++){
   if(signal.aborted)throw new DOMException('Aborted','AbortError');
   const body=new URLSearchParams({addr:String(addr),id:String(id),offset:String(offset),command:offset===0?command:''});
   const deadline=setTimeout(()=>controller?.abort(),15000);let response;
   try{response=await fetch('/cli/page',{method:'POST',body,cache:'no-store',signal});page=await response.json();}finally{clearTimeout(deadline);}
   if(response.status===429&&retry<299){await new Promise(resolve=>setTimeout(resolve,100));continue;}
   if(!response.ok||!page.ok)throw Error(errors[page.error]||'HTTP '+response.status);break;
  }
  if(signal.aborted)throw new DOMException('Aborted','AbortError');
  if(page.id!==id||page.offset!==offset||!Number.isInteger(page.total)||page.total<offset||page.total>=capacity||typeof page.text!=='string'||!Number.isInteger(page.count)||page.count<0||page.count>182||new TextEncoder().encode(page.text).length!==page.count||offset+page.count>page.total||(total!==null&&page.total!==total)||(!page.count&&offset<page.total))throw Error(errors.INVALID);
  total=page.total;combined+=page.text;if(emit)emit(page.text);offset+=page.count;
  if(offset===total)return combined;
  await new Promise(resolve=>setTimeout(resolve,30));
 }
 throw Error(errors.INVALID);
}
async function downloadCrash(node,signal){
 const report=await query(node,'crash',signal);append(report);
 const manifest=report.match(/^OFECRASH1 size=(\d+) token=([0-9A-F]{8}) chunk=(\d+) crc32=([0-9A-F]{8})\r?$/m);
 if(!manifest)throw Error(word('Absturzdiagnose nicht unterstützt oder ungültige Antwort.','Crash diagnostics unsupported or invalid reply.'));
 const size=Number(manifest[1]),token=manifest[2],chunk=Number(manifest[3]),expected=parseInt(manifest[4],16)>>>0;
 if(!Number.isSafeInteger(size)||size<0||size>1048576||chunk!==256)throw Error(errors.INVALID);
 if(!size)throw Error(word('Kein gültiger Core Dump gespeichert.','No valid core dump stored.'));
 const bytes=new Uint8Array(size);let offset=0,checksum=0;
 while(offset<size){
  const answer=await query(node,'crash read '+token+' '+offset,signal);
  const match=answer.match(/^OFECHUNK1 token=([0-9A-F]{8}) offset=(\d+) count=(\d+) crc32=([0-9A-F]{8})\r?\n([A-Za-z0-9+/]+={0,2})\r?\n$/);
  if(!match||match[1]!==token||Number(match[2])!==offset||Number(match[3])!==Math.min(chunk,size-offset))throw Error(word('Absturzbericht geändert oder Datenblock ungültig.','Crash report changed or invalid data block.'));
  const decoded=atob(match[5]);
  if(decoded.length!==Number(match[3])||btoa(decoded)!==match[5])throw Error(errors.INVALID);
  const part=Uint8Array.from(decoded,c=>c.charCodeAt(0));
  if(crc32(0,part)!==(parseInt(match[4],16)>>>0))throw Error(word('Prüfsummenfehler; Download verworfen.','Checksum mismatch; download discarded.'));
  bytes.set(part,offset);checksum=crc32(checksum,part);offset+=part.length;
  state.textContent=word('Absturzbericht: ','Crash report: ')+Math.round(offset/size*100)+'% · '+offset+' / '+size+' B';
  await new Promise(resolve=>setTimeout(resolve,30));
 }
 if(signal.aborted)throw new DOMException('Aborted','AbortError');
 if(checksum!==expected)throw Error(word('Gesamtprüfsumme falsch; Download verworfen.','Full checksum mismatch; download discarded.'));
 const url=URL.createObjectURL(new Blob([bytes],{type:'application/octet-stream'})),a=document.createElement('a');
 a.href=url;a.download='open-fume-extractor-crash-'+(node.addr?'0x'+node.addr.toString(16):'mcu')+'-'+token.toLowerCase()+'.bin';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);
 append(word('Core Dump heruntergeladen: ','Core dump downloaded: ')+size+' B\n');
}

$('cli-form').addEventListener('submit',async e=>{e.preventDefault();if(busy)return;const command=input.value.trim(),node=nodes.find(n=>n.addr===Number(target.value));if(!command||!node||!node.online||!node.supported)return;
const normalized=command.toLowerCase(),restartCommand=normalized==='reboot confirm'||(node.addr!==0&&/^(render|tile)\s+/.test(normalized));
if(restartCommand&&!confirm(word('Dieser Befehl kann das Display bzw. den Node neu starten. Fortfahren?','This command may restart the display or node. Continue?')))return;
const downloading=normalized==='crash download';
if(downloading&&node.diagnostics_supported===false){state.textContent=errors.UNSUPPORTED;return;}
if(downloading&&!confirm(word('Ein Core Dump kann Zugangsdaten und andere Speicherinhalte enthalten. Lokal herunterladen?','A core dump may contain credentials and other memory contents. Download locally?')))return;
busy=true;controller=new AbortController();const timeout=setTimeout(()=>controller.abort(),downloading?600000:30000);controls();state.textContent=word('Wird ausgeführt …','Running …');append('\n['+(node.addr?'0x'+node.addr.toString(16).toUpperCase():node.name)+']> '+command+'\n');history.push(command);history=history.slice(-32);historyAt=history.length;input.value='';
try{
 if(downloading)await downloadCrash(node,controller.signal);
 else await query(node,command,controller.signal,append);
 state.textContent=word('Abgeschlossen','Completed');
}catch(error){const text=error.name==='AbortError'?word('Abgebrochen oder Zeitlimit erreicht; bereits ausgeführte Befehle bleiben wirksam.','Cancelled or timed out; commands already executed remain effective.'):error.message;append('! '+text+'\n');state.textContent=text;}
finally{clearTimeout(timeout);controller=null;busy=false;controls();input.focus();}});
refresh();
})();
)JS";
} // namespace ofe_node_cli_web

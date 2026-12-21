import {DemoModel, SCENARIOS, MAX_FILE_BYTES} from "./model.js";
const model=new DemoModel();
const $=id=>document.getElementById(id);
const esc=value=>String(value??"").replaceAll("&","&amp;").replaceAll("<","&lt;").replaceAll(">","&gt;").replaceAll('"',"&quot;").replaceAll("'","&#39;");
const tr=(de,en)=>model.lang==="de"?de:en;
const hx=value=>"0x"+Number(value).toString(16).toUpperCase().padStart(2,"0");
const ROOT=new URL("./",location.href);
const nativeFetch=window.fetch.bind(window);
const views=new Set(["status","config","diagnostics","update","logic","usb"]);
let pageName=new URL(location.href).searchParams.get("page")||"status", layout="web", lcdPage="home", bundle=null, renderSequence=0;
if(!views.has(pageName))pageName="status";
let toastTimer;
function toast(message){$("demo-toast").textContent=String(message);$("demo-toast").hidden=false;clearTimeout(toastTimer);toastTimer=setTimeout(()=>$("demo-toast").hidden=true,4500);}
function download(name,text,type="text/plain"){const url=URL.createObjectURL(new Blob([text],{type})),a=document.createElement("a");a.href=url;a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(url),2000);}
function frameBootstrap(options){
  const api=window.parent.OFEDemo, base=options.base, originalFetch=window.fetch.bind(window), assets=new Set(options.assets);
  document.documentElement.lang=options.lang;
  const store=window.localStorage;
  try{Object.defineProperty(window,"localStorage",{value:{
    getItem:key=>store.getItem("ofe-demo-ui:"+key),setItem:(key,value)=>store.setItem("ofe-demo-ui:"+key,String(value)),
    removeItem:key=>store.removeItem("ofe-demo-ui:"+key),clear:()=>Object.keys(store).filter(k=>k.startsWith("ofe-demo-ui:")).forEach(k=>store.removeItem(k))
  }});}catch{}
  window.OFE_CSRF="demo-only";
  window.fetch=async function(input,init={}){
    const req=input instanceof Request?input:null;
    const url=new URL(req?req.url:input,base);
    if(url.origin!==new URL(base).origin)return new Response("External connections blocked",{status:403});
    if(assets.has(url.href))return originalFetch(url.href,init);
    let body=init.body??(req?await req.text():""),fields={};
    if(body instanceof FormData){for(const [k,v]of body)fields[k]=typeof v==="string"?v:v.name;body="";}
    else if(body instanceof URLSearchParams){fields=Object.fromEntries(body);body="";}
    const result=await api.request(url.pathname+url.search,(init.method||req?.method||"GET").toUpperCase(),fields,typeof body==="string"?body:"");
    return new Response(result.json!==undefined?JSON.stringify(result.json):result.body??"",{status:result.status,headers:{"Content-Type":result.json!==undefined?"application/json":"text/plain","X-OFE-Demo":"1"}});
  };
  class OfflineXHR extends EventTarget{
    constructor(){super();this.upload=new EventTarget();this.readyState=0;this.status=0;this.responseText="";}
    open(method,url){this.method=method;this.url=url;this.readyState=1;}
    setRequestHeader(){} getResponseHeader(){return null;} getAllResponseHeaders(){return "";}
    abort(){this.aborted=true;this.dispatchEvent(new Event("abort"));this.onabort?.();}
    async send(body){try{const r=await fetch(this.url,{method:this.method,body});if(this.aborted)return;this.status=r.status;this.responseText=await r.text();this.response=this.responseType==="json"?JSON.parse(this.responseText):this.responseText;this.readyState=4;this.dispatchEvent(new Event("load"));this.onload?.();this.onreadystatechange?.();}catch{this.dispatchEvent(new Event("error"));this.onerror?.();}}
  }
  window.XMLHttpRequest=OfflineXHR;
  const route=href=>{
    const url=new URL(href,base), p=url.pathname;
    if(url.origin!==new URL(base).origin){api.toast(options.lang==="de"?"Externe Navigation ist in der Demo gesperrt.":"External navigation is blocked in the demo.");return;}
    const map={"/":"status","/config":"config","/diagnostics":"diagnostics","/update":"update","/logic":"logic","/usb":"usb","/display-link":"display"};
    if(map[p]){api.navigate(map[p]);return;}
    if(p==="/config/export"){api.export();return;}
    api.toast(options.lang==="de"?"Dieser Hardware-Endpunkt ist nicht Teil der Browser-Demo.":"This hardware endpoint is not part of the browser demo.");
  };
  document.addEventListener("click",event=>{
    const a=event.target.closest?.("a[href]");if(!a)return;
    const href=a.getAttribute("href");
    if(href.startsWith("#")||href.startsWith("blob:")||href.startsWith("data:"))return;
    event.preventDefault();route(href);
  },true);
  document.addEventListener("submit",event=>{
    if(event.defaultPrevented)return;
    const form=event.target;
    if(!form.action)return;
    event.preventDefault();
    const u=new URL(form.action,base);
    const fields={};for(const[k,v]of new FormData(form))fields[k]=typeof v==="string"?v:v.name;
    api.request(u.pathname+u.search,(form.method||"POST").toUpperCase(),fields,"").then(result=>api.toast(result.status<300?"Demo: OK":result.body));
  });
  document.addEventListener("DOMContentLoaded",()=>{
    for(const id of ["dev_btn","shell_dev_btn"])document.getElementById(id)?.remove();
    const lang=document.getElementById("lang_sel");
    if(lang){lang.value=options.lang;if(options.page!=="status")lang.onchange=()=>api.language(lang.value);}
    const nav=document.querySelector("header nav");
    if(nav){
      for(const [href,label]of [["/usb","USB / SD"],["/display-link","Display"]]){
        if(!nav.querySelector('a[href="'+href+'"]')){const a=document.createElement("a");a.href=href;a.className="btn secondary";a.textContent=label;nav.append(a);}
      }
      nav.querySelectorAll("a").forEach(a=>a.classList.toggle("active",new URL(a.getAttribute("href"),base).pathname===(options.page==="status"?"/":"/"+options.page)));
    }
    const footer=document.querySelector(".footer");if(footer)footer.dataset.demo="true";
    window.restartMaster=async()=>{await api.request("/restart","POST",{},"");api.toast(options.lang==="de"?"Simulierter MCU-Neustart":"Simulated MCU restart");};
    if(options.page==="logic"){
      for(const el of document.querySelectorAll('option[value="live"],button[data-mode="live"],button[onclick*="live"],#logic_enabled')){el.disabled=true;el.title=options.lang==="de"?"Kein echter MCU-Laufzeitkern in der Browser-Demo":"No actual MCU runtime in the browser demo";}
    }
    api.frameReady(options.page,window);
  });
}
function makeFrame(html,view){
  const assets=["responsive.css","responsive.js","connections.js","router.js","libavoid.wasm","logo.png","usb-ui.js"].map(x=>new URL("assets/"+x,ROOT).href);
  html=html.replaceAll("/logo.png",new URL("assets/logo.png",ROOT).href).replaceAll("/favicon.png",new URL("assets/logo.png",ROOT).href);
  const routes={"/logic/responsive.css":"responsive.css","/logic/responsive.js":"responsive.js","/logic/connections.js":"connections.js","/logic/router.mjs":"router.js","/usb/ui.js":"usb-ui.js"};
  for(const [from,to]of Object.entries(routes))html=html.replaceAll(from,new URL("assets/"+to,ROOT).href);
  const boot="<base href='"+esc(ROOT.href)+"'><script>("+frameBootstrap.toString()+")("+JSON.stringify({base:ROOT.href,lang:model.lang,page:view,assets})+");</script>";
  return html.replace("<head>","<head>"+boot);
}
function options(values,selected){return values.map(([value,label])=>'<option value="'+esc(value)+'"'+(String(value)===String(selected)?" selected":"")+">"+esc(label)+"</option>").join("");}
function customPage(view){
  const s=model.snapshot(), title={config:tr("Netzwerk/System","Network/System"),diagnostics:tr("Bus Diagnose","Bus Diagnostics"),update:tr("Firmware-Updates","Firmware Updates"),usb:"USB / SD"}[view];
  const body=['<div class="page-head"><div class="eyebrow">Demo · MCU-P4</div><h1>'+title+'</h1></div>'];
  if(view==="config"){
    body.push('<section class="panel"><h2>'+tr("Hardware / Chip","Hardware / Chip")+'</h2><div class="stat-grid">'+
      [["Board","MCU-P4 · Waveshare PoE"],["Firmware","2.2.1RC"],["Flash","32 MiB"],["PSRAM","32 MiB"]].map(([k,v])=>'<div class="stat"><div class="k">'+k+'</div><div class="v">'+v+'</div></div>').join("")+'</div></section>');
    body.push('<section class="panel"><h2>'+tr("Netzwerk","Network")+'</h2><label>'+tr("Verbindung","Connection")+'</label><select data-demo-setting="network">'+options([["ethernet","Ethernet"],["wifi","WLAN / WiFi"]],model.network)+'</select><label>IP</label><input value="192.0.2.1" readonly><label>SSID</label><input value="OFE Demo" readonly></section>');
    body.push('<section class="panel"><h2>'+tr("Status-LEDs und Energiesparen","Status LEDs and Power Saving")+'</h2><label class="inline"><input type="checkbox" data-demo-setting="leds" '+(model.settings.leds?"checked":"")+'> '+tr("Status-LEDs aktivieren","Enable status LEDs")+'</label><label>'+tr("Helligkeit","Brightness")+' <span id="demo-led-value">'+model.settings.brightness+'</span>%</label><input type="range" min="0" max="100" value="'+model.settings.brightness+'" data-demo-setting="brightness"><label class="inline"><input type="checkbox" data-demo-setting="eco" '+(model.settings.eco?"checked":"")+'> '+tr("Energiesparmodus aktivieren","Enable power saving")+'</label></section>');
    body.push('<section class="panel"><h2>Backup / Restore</h2><div class="actions"><button data-demo-action="export">'+tr("Demo-Backup herunterladen","Download demo backup")+'</button><button class="secondary" data-demo-action="reset">'+tr("Demo zurücksetzen","Reset demo")+'</button></div></section>');
  }
  if(view==="diagnostics"){
    body.push('<section class="panel"><h2>OFE RS485 · 250000 Baud</h2><div class="stat-grid">'+[["Module",s.modules_count],["RX",Math.floor(s.uptime_s*26)],["TX",Math.floor(s.uptime_s*26)],["CRC / LEN / ESC","0 / 0 / 0"]].map(([k,v])=>'<div class="stat"><div class="k">'+k+'</div><div class="v" data-demo-metric="'+k+'">'+v+'</div></div>').join("")+'</div><div class="actions" style="margin-top:14px"><button data-demo-action="scan">'+tr("Module scannen","Scan modules")+'</button><button class="secondary" data-demo-action="trace">'+tr("CSV herunterladen","Download CSV")+'</button></div></section>');
    body.push('<section class="panel"><h2>'+tr("Alarmzentrale","Alarm Center")+'</h2><div id="demo-diag-alarms"></div></section>');
    body.push('<section class="panel"><h2>'+tr("Module und Verbindungen","Modules and Connections")+'</h2><div style="overflow:auto"><table style="min-width:650px"><thead><tr><th>Addr</th><th>'+tr("Modul","Module")+'</th><th>Status</th><th>OFE</th><th>'+tr("Aktion","Action")+'</th></tr></thead><tbody id="demo-diag-modules"></tbody></table></div></section>');
  }
  if(view==="update"){
    body.push('<section class="panel"><h2>'+tr("Update-Simulation","Update Simulation")+'</h2><label>'+tr("Zielgerät","Target device")+'</label><select id="demo-update-target">'+options([[0,"MCU-P4"],...s.modules.map(m=>[m.addr,hx(m.addr)+" "+m.label])],0)+'</select><label>'+tr("Virtuelle Firmwaredatei","Virtual firmware file")+'</label><input value="OFE-demo-firmware.bin" readonly><div class="actions" style="margin-top:14px"><button data-demo-action="update">'+tr("Simulation starten","Start simulation")+'</button><button class="secondary" data-demo-action="abort">'+tr("Abbrechen","Cancel")+'</button></div><div class="progress" style="margin-top:16px"><div class="bar" id="demo-update-bar" style="width:0%"></div></div><p id="demo-update-message" aria-live="polite">'+tr("Bereit","Ready")+'</p></section>');
  }
  if(view==="usb"){
    body.push('<section class="panel"><h2>USB / SD</h2><label>'+tr("Virtuelles Laufwerk","Virtual drive")+'</label><select id="demo-drive">'+options([["usb","OFE DEMO · USB"],["sd","OFE DEMO · SD"]],model.drive)+'</select><div class="actions" style="margin:14px 0"><label class="btn secondary" style="margin:0;cursor:pointer">'+tr("Datei hochladen","Upload file")+'<input id="demo-upload" type="file" hidden></label><button class="secondary" data-demo-action="folder">'+tr("Neuer Ordner","New folder")+'</button></div><div id="demo-file-tree"></div></section>');
  }
  return bundle.pages.prefix+body.join("")+'<div class="footer">Open Fume Extractor · MCU FW 2.2.1RC · Demo</div></main></body></html>';
}
async function navigate(view,replace=false){
  if(view==="display"){setLayout("display");lcdPage="home";drawDisplay(true);return;}
  if(!views.has(view))return;
  pageName=view;const seq=++renderSequence;
  const url=new URL(location.href);url.searchParams.set("page",view);(replace?history.replaceState:history.pushState).call(history,{page:view},"",url);
  if(!bundle)bundle=await (await nativeFetch(new URL("pages.json",ROOT))).json();
  if(seq!==renderSequence)return;
  const html=view==="status"?bundle.pages.status:view==="logic"?bundle.pages.logic:customPage(view);
  $("mcu-frame").srcdoc=makeFrame(html,view);
}
function toolbar(){
  document.documentElement.lang=model.lang;
  $("demo-caption").textContent=tr("Browser-Demo · keine Hardwareverbindung","Browser demo · no hardware connection");
  const names={ready:tr("Bereit","Ready"),work:tr("JBC Work aktiv","JBC Work active"),filter:tr("Filterwarnung","Filter warning"),fault:tr("Tachofehler","Tachometer fault"),local:tr("Weller getrennt","Weller disconnected"),offline:tr("Modul offline","Module offline"),alarms:tr("Viele Alarme","Multiple alarms"),eco:tr("Energiesparen","Power saving")};
  if($("demo-scenario").dataset.lang!==model.lang){$("demo-scenario").innerHTML=options(SCENARIOS.map(x=>[x,names[x]]),model.scenario);$("demo-scenario").dataset.lang=model.lang;}
  if(document.activeElement!==$("demo-scenario"))$("demo-scenario").value=model.scenario;
  $("demo-work").setAttribute("aria-pressed",String(model.work));$("demo-work").title=tr("JBC-Werkzeug entnehmen / ablegen","Remove / replace JBC tool");
  $("demo-reset").title=tr("Demo zurücksetzen","Reset demo");
  $("demo-docs").href="https://github.com/IceCube20/Open-Fume-Extractor/blob/main/docs/"+model.lang+"/README.md";
}
function setLayout(value){
  $("mcu-frame").contentDocument?.activeElement?.blur();
  layout=["web","display","split"].includes(value)?value:"web";
  $("demo-main").dataset.layout=layout;$("web-pane").hidden=layout==="display";$("display-pane").hidden=layout==="web";
  document.querySelectorAll("[data-layout]").forEach(b=>{if(b.tagName==="BUTTON")b.setAttribute("aria-pressed",String(b.dataset.layout===layout));});
  fitDisplay();
}
function fitDisplay(){const w=$("lcd-viewport").clientWidth;if(w)$("lcd-scale").style.transform="scale("+(w/800)+")";}
function field(label,key,value,type="number",extra=""){return '<label class="lcd-field"><span>'+esc(label)+'</span><input data-lcd-field="'+key+'" type="'+type+'" value="'+esc(value)+'" '+extra+"></label>";}
function lcdModule(m,compact=false){
  const status=!m.online?tr("OFE getrennt","OFE offline"):m.type===5&&!m.weller_connected?tr("Gerät getrennt","Device disconnected"):m.output_fault_mask&~2?tr("Fehler","Error"):m.output_fault_mask&2?tr("Warnung","Warning"):m.output_power?tr("Aktiv","Active"):tr("Bereit","Ready");
  const cls=m.alarm_error?"is-error":m.alarm_warning?"is-warning":"";
  const type=[1,9].includes(m.type)?"JBC":[2,3,5].includes(m.type)?tr("Absaugung","Extraction"):m.type===6?"Display":tr("Gerätebus","Device bus");
  let text='<article class="lcd-module '+cls+'"><h3>'+esc(m.label)+'</h3><p>'+hx(m.addr)+" · "+type+" · "+status+"</p>";
  if(!compact&&[2,3,5].includes(m.type))text+='<div class="lcd-metrics"><div>'+tr("Leistung","Power")+'<strong>'+m.output_power/10+' %</strong></div><div>'+tr("Drehzahl","Speed")+'<strong>'+m.output_rpm+' RPM</strong></div></div>';
  if(!compact&&m.type===3)text+="<p>"+tr("Filter: ","Filter: ")+(m.output_fault_mask&2?tr("Bald wechseln","Change soon"):tr("Sehr gut","Very good"))+"</p>";
  if(compact)text+='<div class="lcd-row"><span>'+esc(m.module_fw)+'</span><button data-lcd-action="locate" data-addr="'+m.addr+'">'+(m.locate_active?tr("Beenden","Stop"):tr("Lokalisieren","Locate"))+"</button></div>";
  return text+"</article>";
}
function updateProgress(){
  if(!model.update)return null;
  const u=model.update;if(u.phase==="running"&&model.now()-u.started>=9000)u.phase="done";
  return {...u,progress:u.phase==="done"?100:u.phase==="aborted"?u.progress:Math.min(99,Math.floor((model.now()-u.started)/90))};
}
function drawDisplay(force=false){
  if(!bundle)return;
  const s=model.snapshot(), display=model.modules.find(m=>m.type===6), u=updateProgress();
  $("lcd").dataset.theme=display.display_theme==="light"?"light":"dark";
  $("lcd-content").style.filter="brightness("+(display.display_brightness/100)+")";
  $("lcd").style.transform=display.display_rotation===180?"rotate(180deg)":"";
  const locating=display.locate_active;$("lcd-locate").hidden=!locating;
  $("lcd-locate").querySelector("strong").textContent=tr("Modul lokalisieren","Locate module");$("lcd-locate-close").textContent=tr("Beenden","Stop");
  if(!force&&document.activeElement?.closest("#lcd-content"))return;
  const alarm=s.error_count?"#ff8480":s.warning_count?"#f1cd67":"#66dfb3", caption={home:tr("Absaugung","Extraction"),modules:tr("Module","Modules"),alarms:tr("Alarme","Alarms"),system:tr("System","System")}[lcdPage];
  const wifi='<svg class="lcd-wifi" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><path d="M12 20h.01M2 8.82a15 15 0 0 1 20 0M5 12.859a10 10 0 0 1 14 0M8.5 16.429a5 5 0 0 1 7 0"/></svg>';
  let html='<div class="lcd-head"><span>'+caption+'</span><div class="lcd-brand">Open Fume Extractor<small>by IceCube20</small></div><div class="lcd-indicators"><span class="lcd-time">'+new Date().toLocaleTimeString("de-DE",{hour:"2-digit",minute:"2-digit"})+'</span><span style="color:'+alarm+'">'+(s.alarm_count?s.alarm_count:"✓")+"</span>"+wifi+'</div></div><div class="lcd-body">';
  if(u){
    const target=u.addr===0?"MCU-P4":model.modules.find(m=>m.addr===u.addr)?.label;
    html+='<div class="lcd-empty" style="margin:50px 35px"><strong>'+tr("Firmware-Update","Firmware Update")+'</strong><p style="font-size:20px">'+esc(target)+' · WLAN · Demo</p><div class="lcd-progress" style="height:16px"><span style="width:'+u.progress+'%"></span></div><p>'+u.progress+' %</p><button data-lcd-action="update-stop">'+(u.phase==="running"?tr("Abbrechen","Cancel"):tr("Zurück","Back"))+"</button></div>";
  } else if(lcdPage==="home"){
    const main=model.mainOutput(),after=s.afterrun_remaining_s;
    html+='<div class="lcd-home"><div class="lcd-left"><div class="lcd-output"><div class="lcd-statusline"><span>'+tr("Absaugung","Extraction")+'</span><span>'+s.output_rpm+' RPM '+s.requested_power+'%</span></div><div class="lcd-row lcd-quick"><span>'+(s.output_active?(after?tr("Nachlauf","Afterrun"):tr("Aktiv","Active")):tr("Bereit","Ready"))+'</span><button data-lcd-action="continuous" class="'+(model.settings.continuous?"is-on":"")+'">'+tr("Dauerlauf","Continuous")+'</button><button data-lcd-action="out1" class="'+(main?.io_output_mask&1?"is-on":"")+'">OUT 1</button><button data-lcd-action="out2" class="'+(main?.io_output_mask&2?"is-on":"")+'">OUT 2</button></div><div class="lcd-progress"><span style="width:'+s.requested_power+'%"></span></div></div>';
    html+='<div class="lcd-control-grid"><label class="lcd-field"><span>'+tr("Stufe","Level")+'</span><select data-lcd-field="level">'+options([[0,tr("Hoch","High")],[1,tr("Mittel","Medium")],[2,tr("Niedrig","Low")],[3,tr("Benutzer","Custom")]],model.settings.level)+'</select></label>'+field(tr("Leistung %","Power %"),"power",model.settings.power,"number",'min="0" max="100"')+field(tr("Nachlauf (s)","Afterrun (s)"),"afterrun",model.settings.afterrun,"number",'min="0" max="120"')+"</div>";
    html+='<div class="lcd-control-grid two">'+field(tr("Nachlaufleistung %","Afterrun power %"),"afterrunPower",model.settings.afterrunPower,"number",'min="0" max="100"')+'<div class="lcd-field"><span>'+tr("Nachlauf","Afterrun")+"</span><span>"+after+' s</span></div></div><label class="lcd-choice"><span>'+tr("Haupteingang","Main input")+'</span><select data-lcd-field="input">'+options([[1,tr("Alle JBC-Module","All JBC modules")],[0,tr("Kein Eingang","No input")]],model.main.type)+'</select></label><label class="lcd-choice"><span>'+tr("Hauptausgang","Main output")+'</span><select data-lcd-field="output">'+options([[0,tr("Kein Ausgang","No output")],...s.modules.filter(m=>m.role_output).map(m=>[m.addr,hx(m.addr)+" "+m.label])],model.main.output)+'</select></label></div><div class="lcd-right"><article class="lcd-module lcd-jbc"><h3><span>JBC</span><span>Work '+(model.work?"1":"0")+' · Stand '+(model.work?"2":"3")+'</span></h3><p>'+tr("2 Stationen verbunden","2 stations connected")+'</p></article>';
    const order=[...(main?[main]:[]),...model.modules.filter(m=>![1,9,6].includes(m.type)&&m.addr!==main?.addr)];
    html+=order.map(m=>lcdModule(m)).join("")+"</div></div>";
  } else if(lcdPage==="modules"){
    html+='<div class="lcd-module-list">'+s.modules.map(m=>lcdModule(m,true)).join("")+"</div>";
  } else if(lcdPage==="alarms"){
    html+=s.alarm_items.length?s.alarm_items.map(a=>'<article class="lcd-alarm '+(a.critical?"is-error":"is-warning")+'"><strong>'+esc(a.title)+'</strong><p>'+esc(a.detail)+"</p></article>").join(""):'<div class="lcd-empty">'+tr("Keine aktiven Alarme","No active alarms")+"</div>";
  } else {
    html+='<div class="lcd-settings"><div><h3>'+tr("Bildschirm","Display")+'</h3><label class="lcd-field"><span>'+tr("Ausrichtung","Orientation")+'</span><select data-lcd-field="rotation">'+options([[0,"0°"],[180,"180°"]],display.display_rotation)+'</select></label>'+field(tr("Helligkeit %","Brightness %"),"brightness",display.display_brightness,"range",'min="10" max="100"')+'<label class="lcd-field"><span>'+tr("Farbschema","Theme")+'</span><select data-lcd-field="theme">'+options([["dark",tr("Dunkel","Dark")],["light",tr("Hell","Light")]],display.display_theme)+'</select></label><label class="lcd-field"><span>'+tr("Sprache","Language")+'</span><select data-lcd-field="language">'+options([["de","Deutsch"],["en","English"]],model.lang)+'</select></label></div><div><h3>'+tr("Display-Verbindung","Display Connection")+'</h3><p style="font-size:18px">WLAN · MCU '+tr("verbunden","connected")+'</p><p style="font-size:18px">OFE Demo · −54 dBm</p><p style="font-size:18px">'+esc($("demo-display").selectedOptions[0].textContent)+'</p><button data-lcd-action="locate" data-addr="'+display.addr+'">'+tr("Display lokalisieren","Locate display")+"</button></div></div>";
  }
  html+='</div><nav class="lcd-nav">'+[["home",tr("Start","Home")],["modules",tr("Module","Modules")],["alarms",tr("Alarme","Alarms")+(s.alarm_count?" ("+s.alarm_count+")":"")],["system",tr("System","System")]].map(([key,label])=>'<button data-lcd-page="'+key+'" class="'+(lcdPage===key?"is-on":"")+'">'+label+"</button>").join("")+"</nav>";
  const scroll=$("lcd-content").querySelector(".lcd-body")?.scrollTop||0,rightScroll=$("lcd-content").querySelector(".lcd-right")?.scrollTop||0;
  $("lcd-content").innerHTML=html;const body=$("lcd-content").querySelector(".lcd-body");if(body)body.scrollTop=scroll;
  const right=$("lcd-content").querySelector(".lcd-right");if(right)right.scrollTop=rightScroll;
}
function updateCustom(){
  const doc=$("mcu-frame").contentDocument;if(!doc)return;
  const s=model.snapshot(), a=doc.getElementById("demo-diag-alarms");
  if(a)a.innerHTML=s.alarm_items.length?s.alarm_items.map(x=>'<p style="color:'+(x.critical?"#e77b7b":"#d6b35a")+'"><strong>'+esc(x.title)+"</strong> · "+esc(x.detail)+"</p>").join(""):'<p>'+tr("Keine aktiven Alarme","No active alarms")+"</p>";
  const rows=doc.getElementById("demo-diag-modules");
  if(rows&&!doc.activeElement?.closest("#demo-diag-modules"))rows.innerHTML=s.modules.map(m=>"<tr><td>"+hx(m.addr)+"</td><td>"+esc(m.label)+"</td><td>"+(m.online?"Online":"Offline")+"</td><td>"+(m.locate_active?tr("Lokalisierung","Locating"):"RS485")+'</td><td><button class="secondary" data-demo-action="locate" data-addr="'+m.addr+'">'+tr("Lokalisieren","Locate")+"</button></td></tr>").join("");
  for(const key of ["RX","TX"]){const e=doc.querySelector('[data-demo-metric="'+key+'"]');if(e)e.textContent=Math.floor(s.uptime_s*26);}
  const u=updateProgress(),bar=doc.getElementById("demo-update-bar"),msg=doc.getElementById("demo-update-message");
  if(bar)bar.style.width=(u?.progress||0)+"%";
  if(msg&&u)msg.textContent=u.phase==="running"?tr("Simulation läuft","Simulation running")+" · "+u.progress+"%":u.phase==="done"?tr("Simulation abgeschlossen","Simulation complete"):tr("Simulation abgebrochen","Simulation cancelled");
}
function filesRender(doc){
  const box=doc.getElementById("demo-file-tree");if(!box)return;
  box.innerHTML=model.folders.map(f=>'<details open style="margin:10px 0"><summary>'+esc(f)+'</summary>'+model.files.filter(x=>x.path.slice(0,x.path.lastIndexOf("/"))===f).map(file=>'<div style="display:flex;align-items:center;gap:8px;flex-wrap:wrap;margin:8px 0 8px 16px"><span style="flex:1;overflow-wrap:anywhere">'+esc(file.path.split("/").pop())+'</span><button class="secondary" data-demo-action="file-download" data-path="'+esc(file.path)+'">↓</button><button class="secondary" data-demo-action="file-rename" data-path="'+esc(file.path)+'">'+tr("Umbenennen","Rename")+'</button><button class="danger" data-demo-action="file-delete" data-path="'+esc(file.path)+'">'+tr("Löschen","Delete")+"</button></div>").join("")+"</details>").join("");
  box.innerHTML+=model.files.filter(f=>!f.path.includes("/")).map(f=>'<p>'+esc(f.path)+' <button data-demo-action="file-download" data-path="'+esc(f.path)+'">↓</button></p>').join("");
}
window.OFEDemo={
  model,toast,unimplemented:new Set(),export:()=>download("ofe-demo-config.json",JSON.stringify(model.exportSettings(),null,2),"application/json"),
  navigate,
  language(lang){model.lang=lang==="en"?"en":"de";toolbar();navigate(pageName,true);drawDisplay(true);},
  async request(path,method,fields,raw){const result=model.request(path,method,fields,raw);if(path.startsWith("/language/set"))toolbar();if(result.status===501){window.OFEDemo.unimplemented.add(method+" "+path);if(method!=="GET")toast(result.body);}drawDisplay();return result;},
  frameReady(view,win){
    const doc=win.document;
    if(["config","update","diagnostics","usb"].includes(view)){
      doc.addEventListener("change",async event=>{
        const el=event.target,key=el.dataset.demoSetting;
        if(key){if(key==="network")model.network=el.value;else model.settings[key]=el.type==="checkbox"?el.checked:Math.max(0,Math.min(100,Number(el.value)));toast(tr("In der Demo übernommen","Applied in demo"));drawDisplay();}
        if(el.id==="demo-drive"){model.selectDrive(el.value);filesRender(doc);toast(tr("Virtuelles Laufwerk gewechselt","Virtual drive changed"));}
        if(el.id==="demo-upload"&&el.files[0]){
          const file=el.files[0];if(file.size>MAX_FILE_BYTES){toast(tr("Demo-Dateilimit: 1 MiB","Demo file limit: 1 MiB"));return;}
          if(!/\.(txt|json|csv|ofeprofile)$/i.test(file.name)){toast(tr("In der Demo nur Text-, JSON-, CSV- und Profildateien","Demo accepts text, JSON, CSV and profile files only"));return;}
          try{model.addFile(file.name,await file.text());filesRender(doc);}catch(error){toast(error.message);}
        }
      });
      doc.addEventListener("input",event=>{if(event.target.dataset.demoSetting==="brightness"){model.settings.brightness=Number(event.target.value);doc.getElementById("demo-led-value").textContent=event.target.value;}});
      doc.addEventListener("click",event=>{
        const button=event.target.closest("[data-demo-action]");if(!button)return;const action=button.dataset.demoAction, path=button.dataset.path;
        if(action==="export")window.OFEDemo.export();
        if(action==="reset")resetDemo();
        if(action==="scan"){model.request("/scan","POST");toast(tr("8 simulierte Module gefunden","8 simulated modules found"));}
        if(action==="trace")download("ofe-demo-bus.csv","time_ms;address;command;result\n"+model.modules.map(m=>[model.now()-model.started,hx(m.addr),"STATUS",m.online?"OK":"TIMEOUT"].join(";")).join("\n"),"text/csv");
        if(action==="locate"){const m=model.modules.find(m=>m.addr===Number(button.dataset.addr));if(m)m.locate_active=!m.locate_active;}
        if(action==="update"){model.update={addr:Number(doc.getElementById("demo-update-target").value),started:model.now(),phase:"running",progress:0};drawDisplay(true);}
        if(action==="abort"){const u=updateProgress();if(u){model.update={...u,phase:"aborted"};drawDisplay(true);}}
        if(action==="folder"){const name=win.prompt(tr("Ordnername","Folder name"));if(name&&/^[\p{L}\p{N} _-]{1,60}$/u.test(name)&&!model.folders.includes(name)){model.folders.push(name);filesRender(doc);}}
        if(action==="file-download"){const f=model.files.find(f=>f.path===path);if(f)download(f.path.split("/").pop(),f.text);}
        if(action==="file-delete"&&win.confirm(tr("Datei löschen?","Delete file?"))){model.files=model.files.filter(f=>f.path!==path);filesRender(doc);}
        if(action==="file-rename"){
          const f=model.files.find(f=>f.path===path),name=win.prompt(tr("Neuer Dateiname","New filename"),path?.split("/").pop());
          if(f&&name){try{const folder=path.includes("/")?path.slice(0,path.lastIndexOf("/")+1):"";model.addFile(folder+name,f.text);model.files=model.files.filter(x=>x!==f);filesRender(doc);}catch(error){toast(error.message);}}
        }
        updateCustom();drawDisplay();
      });
      doc.getElementById("demo-upload")?.setAttribute("accept",".txt,.json,.csv,.ofeprofile");
      filesRender(doc);updateCustom();
    }
  }
};
function resetDemo(){model.reset();lcdPage="home";toolbar();navigate("status",true);drawDisplay(true);toast(tr("Demo zurückgesetzt","Demo reset"));}
$("demo-scenario").addEventListener("change",event=>{model.scenarioSet(event.target.value);toolbar();drawDisplay(true);updateCustom();});
$("demo-work").addEventListener("click",()=>{model.work=!model.work;toolbar();drawDisplay(true);});
$("demo-reset").addEventListener("click",resetDemo);
document.querySelectorAll("button[data-layout]").forEach(b=>b.addEventListener("click",()=>setLayout(b.dataset.layout)));
$("display-fullscreen").addEventListener("click",()=>{if(document.fullscreenElement)document.exitFullscreen();else $("display-pane").requestFullscreen?.().catch(()=>toast(tr("Vollbild nicht verfügbar","Fullscreen unavailable")));});
$("demo-display").addEventListener("change",()=>drawDisplay(true));
$("lcd-locate-close").addEventListener("click",()=>{model.modules.find(m=>m.type===6).locate_active=false;drawDisplay(true);});
$("lcd-content").addEventListener("click",event=>{
  const button=event.target.closest("button");if(!button)return;
  if(button.dataset.lcdPage){lcdPage=button.dataset.lcdPage;drawDisplay(true);return;}
  const action=button.dataset.lcdAction;
  if(action==="continuous")model.settings.continuous=!model.settings.continuous;
  if(action==="out1"||action==="out2"){const m=model.mainOutput();if(m){const bit=action==="out1"?0:1;model.setOutput(bit,!(m.io_output_mask&(1<<bit)),m.addr);}}
  if(action==="locate"){const m=model.modules.find(m=>m.addr===Number(button.dataset.addr));if(m)m.locate_active=!m.locate_active;}
  if(action==="update-stop"){const u=updateProgress();if(u?.phase==="running")model.update={...u,phase:"aborted"};else model.update=null;}
  drawDisplay(true);
});
$("lcd-content").addEventListener("change",event=>{
  const el=event.target,key=el.dataset.lcdField,display=model.modules.find(m=>m.type===6);
  if(["power","level","afterrun","afterrunPower"].includes(key))model.settings[key]=Math.max(0,Math.min(key==="level"?3:key==="afterrun"?120:100,Number(el.value)||0));
  if(key==="input")model.main.type=Number(el.value);
  if(key==="output")model.main.output=Number(el.value);
  if(key==="rotation")display.display_rotation=Number(el.value);
  if(key==="brightness")display.display_brightness=Number(el.value);
  if(key==="theme")display.display_theme=el.value;
  if(key==="language")window.OFEDemo.language(el.value);
  drawDisplay(true);
});
addEventListener("resize",fitDisplay);new ResizeObserver(fitDisplay).observe($("lcd-viewport"));
addEventListener("popstate",()=>{const view=new URL(location.href).searchParams.get("page")||"status";navigate(views.has(view)?view:"status",true);});
setInterval(()=>{toolbar();drawDisplay();updateCustom();},500);
toolbar();
navigate(pageName,true).then(()=>{drawDisplay(true);fitDisplay();}).catch(error=>toast(tr("Demo konnte nicht geladen werden: ","Could not load demo: ")+error.message));

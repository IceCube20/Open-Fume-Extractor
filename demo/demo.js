import {DemoModel, SCENARIOS} from "./model.js";
import {displayMarkup, displayAssets} from "./display.js";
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
    if(body instanceof FormData){for(const [k,v]of body){if(typeof v==="string")fields[k]=v;else{if(v.size>1048576)return new Response("Demo file limit: 1 MiB",{status:413});fields[k]=v.name;if(k==="chunk")fields.chunk_bytes=Array.from(new Uint8Array(await v.arrayBuffer()));else fields[k+"_text"]=await v.text();}}body="";}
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
    if(p==="/usb/file"){api.fileDownload(url.searchParams.get("token"));return;}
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
    if(u.origin!==new URL(base).origin){api.toast(options.lang==="de"?"Externe Formulare sind in der Demo gesperrt.":"External forms are blocked in the demo.");return;}
    const fields={};for(const[k,v]of new FormData(form))fields[k]=typeof v==="string"?v:v.name;
    api.request(u.pathname+u.search,(form.method||"POST").toUpperCase(),fields,"").then(result=>api.toast(result.status<300?"Demo: OK":result.body));
  });
  document.addEventListener("DOMContentLoaded",()=>{
    for(const id of ["dev_btn","shell_dev_btn"])document.getElementById(id)?.remove();
    const lang=document.getElementById("lang_sel");
    if(lang){lang.value=options.lang;if(options.page!=="status")lang.onchange=()=>api.language(lang.value);}
    const nav=document.querySelector("header nav");
    if(nav){
      for(const [href,label]of [["/usb","USB / SD"]]){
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

async function navigate(view,replace=false){
  if(view==="display"){setLayout("display");lcdPage="home";drawDisplay(true);return;}
  if(!views.has(view))return;
  pageName=view;const seq=++renderSequence;
  const url=new URL(location.href);url.searchParams.set("page",view);(replace?history.replaceState:history.pushState).call(history,{page:view},"",url);
  if(!bundle)bundle=await (await nativeFetch(new URL("pages.json",ROOT))).json();
  displayAssets(bundle.icons);
  if(seq!==renderSequence)return;
  const html=view==="status"?bundle.pages.status:view==="logic"?bundle.pages.logic:bundle.pages.native[view][model.lang];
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

function updateProgress(){
  if(!model.update)return null;
  const u=model.update;if(u.phase==="running"&&model.now()-u.started>=9000)u.phase="done";
  return {...u,progress:u.phase==="done"?100:u.phase==="aborted"?u.progress:Math.min(99,Math.floor((model.now()-u.started)/90))};
}
function drawDisplay(force=false){
  if(!bundle)return;
  const display=model.modules.find(m=>m.type===6);
  $("lcd").dataset.theme=display.display_theme==="light"?"light":"dark";
  $("lcd-content").style.filter="brightness("+(display.display_brightness/100)+")";
  $("lcd").style.transform=display.display_rotation===180?"rotate(180deg)":"";
  $("lcd-locate").hidden=!display.locate_active;
  $("lcd-locate").querySelector("strong").textContent=tr("Modul lokalisieren","Locate module");
  $("lcd-locate-close").textContent=tr("Beenden","Stop");
  if(!force&&document.activeElement?.closest("#lcd-content"))return;
  const positions=new Map([...$("lcd-content").querySelectorAll(".lcd-body,.lcd-right")].map(e=>[e.className,e.scrollTop]));
  $("lcd-content").innerHTML=displayMarkup(model,lcdPage,updateProgress());
  for(const el of $("lcd-content").querySelectorAll(".lcd-body,.lcd-right"))el.scrollTop=positions.get(el.className)||0;
}
function updateSimulation(){
  const doc=$("mcu-frame").contentDocument,u=updateProgress();
  const bar=doc?.getElementById("demo-update-bar"),msg=doc?.getElementById("demo-update-message");
  if(bar)bar.style.width=(u?.progress||0)+"%";
  if(msg)msg.textContent=!u?tr("Bereit","Ready"):u.phase==="running"?tr("Simulation läuft","Simulation running")+" · "+u.progress+"%":u.phase==="done"?tr("Simulation abgeschlossen","Simulation complete"):tr("Simulation abgebrochen","Simulation cancelled");
}
window.OFEDemo={
  model,toast,unimplemented:new Set(),export:()=>download("ofe-demo-config.json",JSON.stringify(model.exportSettings(),null,2),"application/json"),
  fileDownload(token){const result=model.request("/usb/file?token="+token);if(result.status===200)download(model.native.transfer?.name||"demo.txt",result.body);else toast(result.body);model.request("/usb/release","POST",{token});},
  navigate,
  language(lang){model.lang=lang==="en"?"en":"de";toolbar();navigate(pageName,true);drawDisplay(true);},
  async request(path,method,fields,raw){const result=model.request(path,method,fields,raw);if(path.startsWith("/language/set"))toolbar();if(result.status===501){window.OFEDemo.unimplemented.add(method+" "+path);if(method!=="GET")toast(result.body);}drawDisplay();return result;},
  frameReady(view,win){
    const doc=win.document;
    if(view==="config"){
      const values={status_led_brightness_range:model.settings.brightness,status_led_brightness:model.settings.brightness,module_power_save_idle_min:model.native.ecoMinutes};
      for(const [id,value]of Object.entries(values)){const el=doc.getElementById(id);if(el)el.value=value;}
      for(const [id,value]of Object.entries({status_led_enabled:model.settings.leds,module_power_save_enabled:model.settings.eco})){const el=doc.getElementById(id);if(el)el.checked=value;}
      for(const [key,value]of Object.entries({...model.native.network,...model.native.mqtt})){const el=doc.querySelector('[name="'+key+'"]');if(el)el.value=value;}
      win.statusLedBrightnessChanged?.(model.settings.brightness);
      win.syncLedChecks?.();win.syncPowerSaveChecks?.();win.toggleStaticIp?.();
    }
    if(view==="update"){
      const panel=doc.createElement("section");panel.className="panel";panel.id="demo-update-simulation";
      panel.innerHTML='<h2>'+tr("Demo · Fortschrittsanzeige","Demo · Progress preview")+'</h2><select id="demo-update-target">'+options([[0,"MCU-P4"],...model.modules.map(m=>[m.addr,hx(m.addr)+" "+m.label])],0)+'</select><div class="actions" style="margin-top:12px"><button data-demo-action="update">'+tr("Simulation starten","Start simulation")+'</button><button class="secondary" data-demo-action="abort">'+tr("Abbrechen","Cancel")+'</button></div><div class="progress" style="margin-top:12px"><div class="bar" id="demo-update-bar"></div></div><p id="demo-update-message" aria-live="polite"></p>';
      doc.querySelector("main").prepend(panel);
      panel.addEventListener("click",event=>{
        const action=event.target.closest("[data-demo-action]")?.dataset.demoAction;
        if(action==="update")model.update={addr:Number(doc.getElementById("demo-update-target").value),started:model.now(),phase:"running",progress:0};
        if(action==="abort"){const u=updateProgress();if(u)model.update={...u,phase:"aborted"};}
        updateSimulation();drawDisplay(true);
      });
      // Keep native validation intact; the browser demo cannot install firmware.
      for(const el of doc.querySelectorAll('form input[type=file],form button[type=submit],#c6_file,#c6_download,#c6_install')){el.disabled=true;el.title=tr("Keine Firmware-Installation in der Demo","No firmware installation in the demo");}
      updateSimulation();
    }
  }
};
function resetDemo(){model.reset();lcdPage="home";toolbar();navigate("status",true);drawDisplay(true);toast(tr("Demo zurückgesetzt","Demo reset"));}
$("demo-scenario").addEventListener("change",event=>{model.scenarioSet(event.target.value);toolbar();drawDisplay(true);updateSimulation();});
$("demo-work").addEventListener("click",()=>{model.work=!model.work;toolbar();drawDisplay(true);});
$("demo-reset").addEventListener("click",resetDemo);
document.querySelectorAll("button[data-layout]").forEach(b=>b.addEventListener("click",()=>setLayout(b.dataset.layout)));
$("display-fullscreen").addEventListener("click",()=>{if(document.fullscreenElement)document.exitFullscreen();else $("display-pane").requestFullscreen?.().catch(()=>toast(tr("Vollbild nicht verfügbar","Fullscreen unavailable")));});
$("demo-display").addEventListener("change",()=>drawDisplay(true));
$("lcd-locate-close").addEventListener("click",()=>{model.modules.find(m=>m.type===6).locate_active=false;drawDisplay(true);});
$("lcd-content").addEventListener("click",event=>{
  const button=event.target.closest("[data-lcd-page],[data-lcd-action],[data-lcd-open]");if(!button)return;
  if(button.dataset.lcdPage){lcdPage=button.dataset.lcdPage;drawDisplay(true);return;}
  if(button.dataset.lcdOpen){model.displayDetail=Number(button.dataset.lcdOpen);lcdPage="detail";drawDisplay(true);return;}
  const action=button.dataset.lcdAction;
  const display=model.modules.find(m=>m.type===6);
  if(action==="brightness-up"||action==="brightness-down")display.display_brightness=Math.max(10,Math.min(100,display.display_brightness+(action==="brightness-up"?10:-10)));
  if(action==="afterrun-enabled")model.settings.afterrunEnabled=model.settings.afterrunEnabled===false;
  if(action==="connection")model.displayDialog=true;
  if(action==="close-dialog")model.displayDialog=false;
  if(action==="pair")toast(tr("Keine Bluetooth-Verbindung in der Browser-Demo","No Bluetooth connection in the browser demo"));
  if(action==="continuous")model.settings.continuous=!model.settings.continuous;
  if(action==="out1"||action==="out2"){const m=lcdPage==="detail"?model.modules.find(m=>m.addr===model.displayDetail):model.mainOutput();if(m?.online){const bit=action==="out1"?0:1;model.setOutput(bit,!(m.io_output_mask&(1<<bit)),m.addr);}}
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
  if(["screensaver","backlightMode","backlightDelay"].includes(key))display[key]=Number(el.value);
  if(key==="language")window.OFEDemo.language(el.value);
  drawDisplay(true);
});
$("lcd-content").addEventListener("keydown",event=>{if(["Enter"," "].includes(event.key)&&event.target.matches('[role="button"]')){event.preventDefault();event.target.click();}});
addEventListener("resize",fitDisplay);new ResizeObserver(fitDisplay).observe($("lcd-viewport"));
addEventListener("popstate",()=>{const view=new URL(location.href).searchParams.get("page")||"status";navigate(views.has(view)?view:"status",true);});
setInterval(()=>{toolbar();drawDisplay();updateSimulation();},500);
toolbar();
navigate(pageName,true).then(()=>{drawDisplay(true);fitDisplay();}).catch(error=>toast(tr("Demo konnte nicht geladen werden: ","Could not load demo: ")+error.message));

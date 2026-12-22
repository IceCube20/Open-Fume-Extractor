// DOM recreation of OfeDisplayUi/SettingsUi/BridgeHomeUi (800 x 480).
// It shares simulated state, but does not execute LVGL or the display firmware.
const esc=value=>String(value??"").replaceAll("&","&amp;").replaceAll("<","&lt;").replaceAll(">","&gt;").replaceAll('"',"&quot;");
const hx=value=>"0x"+Number(value).toString(16).toUpperCase().padStart(2,"0");
const box=(x,y,w,h)=>`style="left:${x}px;top:${y}px;width:${w}px;${h?`height:${h}px;`:""}"`;
const at=(text,x,y,w,cls="",h=0)=>`<span class="lcd-at ${cls}" ${box(x,y,w,h)}>${text}</span>`;
const opts=(values,selected)=>values.map(([value,label])=>`<option value="${esc(value)}" ${String(value)===String(selected)?"selected":""}>${esc(label)}</option>`).join("");
const select=(key,values,selected,x,y,w)=>`<select class="lcd-at" data-lcd-field="${key}" ${box(x,y,w,44)}>${opts(values,selected)}</select>`;
const number=(key,value,x,y,w,max=100)=>`<input class="lcd-at lcd-number" type="number" data-lcd-field="${key}" value="${value}" min="0" max="${max}" ${box(x,y,w,44)}>`;
const button=(text,action,x,y,w,extra="")=>`<button class="lcd-at" data-lcd-action="${action}" ${box(x,y,w,44)} ${extra}>${text}</button>`;
// Same Lucide WiFi/Bluetooth paths already used by WebTransportIcons.h (ISC).
const icon=paths=>`<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">${paths}</svg>`;
const wifi=icon('<path d="M12 20h.01M2 8.82a15 15 0 0 1 20 0M5 12.859a10 10 0 0 1 14 0M8.5 16.429a5 5 0 0 1 7 0"/>');
const bluetooth=icon('<path d="m7 7 10 10-5 5V2l5 5L7 17"/>');
const names={1:"JBC FAE",9:"JBC USB",2:"Fan/IO",3:"Fan/IO Pro",5:"Weller",6:"Display",7:"Universal RS232",8:"Modbus RTU"};
let fanRaster="",ecoSvg="";
export function displayAssets(icons){
  if(fanRaster||!icons?.fan)return;
  ecoSvg=icons.eco;
  fanRaster='<svg viewBox="0 0 21 21" fill="currentColor" aria-hidden="true">'+icons.fan.map((alpha,i)=>alpha?`<rect x="${i%21}" y="${Math.floor(i/21)}" width="1" height="1" opacity="${alpha/255}"/>`:"").join("")+"</svg>";
}
function fan(active,percent=100){const period=6000-Math.min(100,percent)*45;return `<span class="lcd-fan ${active?"spinning":""}" style="--fan-period:${period}ms;--fan-phase:-${Date.now()%period}ms">${fanRaster}</span>`;}
function moduleCard(m,main,tr){
  const type=names[m.type],output=m.role_output,local=m.type===5&&!m.weller_connected;
  const status=!m.online?"Offline":local?tr("Gerät getrennt","Device disconnected"):output?(m.output_power?tr("An","On"):tr("Aus","Off")):"Online";
  const severity=m.alarm_error?"is-error":m.alarm_warning?"is-warning":"";
  const color=m.type===5?"#55B9CA":m.type===7?"#F1B84B":m.type===8?"#E28B52":"#4A90D9";
  let detail="";
  if([2,3,5].includes(m.type))detail+=`<p>Filter: ${m.output_fault_mask&2?tr("Bald wechseln","Replace soon"):tr("Sehr gut","Very good")}</p><p>${tr("Restlaufzeit: ","Remaining: ")}10d 0h 0m</p>`;
  if(m.type===3)detail+=`<p>${tr("Druck","Pressure")}: 18 ADC · Filter 12 %</p>`;
  if([7,8].includes(m.type))detail+=`<p>${tr("Temperatur","Temperature")}: 23.4 °C</p><p>${tr("Freigabe","Enable")}: ${tr("Aus","Off")}</p>`;
  if(m.alarm_error)detail+=`<p>${!m.online?tr("Modul offline","Module offline"):tr("Drehzahlsignal fehlt","Tachometer signal missing")}</p>`;
  return `<article class="lcd-module ${severity}" data-lcd-open="${m.addr}" tabindex="0" role="button" style="--module-color:${color}">
    ${output?fan(m.online&&m.output_power>0,m.output_power/10):""}<h3>${esc(m.label)}</h3><div class="lcd-identity">${type} · ${hx(m.addr)}${m.addr===main?.addr?" · "+tr("Hauptausgang","Main output"):""} · ${status}</div>
    ${output?`<div class="lcd-metrics"><div>${tr("Leistung","Power")}<strong>${m.online&&!local?m.output_power/10+" %":"--"}</strong></div><div>${tr("Drehzahl","Speed")}<strong>${m.online&&!local?m.output_rpm+" RPM":"--"}</strong></div></div>`:""}<div class="lcd-card-detail">${detail}</div></article>`;
}
function home(model,s,tr){
  const main=model.mainOutput(),after=s.afterrun_remaining_s;
  let html='<div class="lcd-home"><div class="lcd-left"><div class="lcd-output">';
  html+=fan(s.output_active,s.requested_power)+at(tr("Absaugung","Extraction"),44,9,132)+at(s.requested_power+"%",310,3,54,"lcd-18 lcd-right-text")+at(s.output_rpm+" RPM",194,5,106,"lcd-18 lcd-right-text");
  html+=at(s.output_active?tr("An","On"):tr("Aus","Off"),16,32,100)+at(tr("Nachlauf","Afterrun")+": "+after+"s",16,54,116,"lcd-muted");
  html+=button(tr("Dauerlauf","Continuous"),"continuous",120,32,92,`aria-pressed="${model.settings.continuous}"`)+button("OUT1","out1",220,32,68,`aria-pressed="${!!(main?.io_output_mask&1)}"`)+button("OUT2","out2",296,32,68,`aria-pressed="${!!(main?.io_output_mask&2)}"`);
  html+=`<div class="lcd-progress lcd-at" ${box(16,80,344,6)}><span style="width:${s.requested_power}%"></span></div></div><div class="lcd-home-settings">`;
  html+=at(tr("Stufe","Level"),12,8,140,"lcd-muted")+at(tr("Leistung (%)","Power (%)"),160,8,98,"lcd-muted")+at(tr("Nachlauf (s)","Afterrun (s)"),266,8,98,"lcd-muted");
  html+=select("level",[[0,tr("Hoch","High")],[1,tr("Mittel","Medium")],[2,tr("Niedrig","Low")],[3,tr("Benutzer","Custom")]],model.settings.level,12,30,140)+number("power",model.settings.power,160,30,98)+number("afterrun",model.settings.afterrun,266,30,98,3600);
  html+=at(tr("Nachlaufleistung","Afterrun power"),12,84,140,"lcd-muted")+button(model.settings.afterrunEnabled===false?tr("Aus","Off"):tr("An","On"),"afterrun-enabled",12,106,140)+at(tr("Nachlaufleistung (%)","Afterrun power (%)"),160,84,204,"lcd-muted")+number("afterrunPower",model.settings.afterrunPower,160,106,98);
  html+=at(tr("Haupteingang","Main input"),12,180,116,"lcd-muted")+select("input",[[1,tr("Alle JBC-Module","All JBC modules")],[0,tr("Kein Eingang","No input")]],model.main.type,136,166,228);
  html+=at(tr("Hauptausgang","Main output"),12,236,116,"lcd-muted")+select("output",[[0,tr("Kein Ausgang","No output")],...s.modules.filter(m=>m.role_output).map(m=>[m.addr,hx(m.addr)+" "+m.label])],model.main.output,136,222,228);
  html+='</div></div><div class="lcd-right">';
  html+=`<article class="lcd-module lcd-jbc" data-lcd-page="modules" tabindex="0" role="button"><strong>JBC</strong><span class="lcd-work ${model.work?"active":""}" title="Work"></span><span class="lcd-work-count">${model.work?1:0}</span><span class="lcd-stand active" title="Stand"></span><span class="lcd-stand-count">${model.work?2:3}</span><small>${tr("2 Stationen verbunden","2 stations connected")}</small></article>`;
  const order=[...(main?[main]:[]),...model.modules.filter(m=>![1,9,6].includes(m.type)&&m.addr!==main?.addr)];
  html+=order.map(m=>moduleCard(m,main,tr)).join("");
  html+=`<article class="lcd-module lcd-alarm-center" data-lcd-page="alarms" tabindex="0" role="button"><h3>${tr("Alarmzentrale","Alarm center")}</h3><p>${s.alarm_count?`${s.error_count} ${tr("Fehler","errors")} · ${s.warning_count} ${tr("Warnungen","warnings")}`:tr("Keine aktiven Alarme","No active alarms")}</p></article></div></div>`;
  return html;
}
function system(model,display,tr){
  const d=display;
  let html='<div class="lcd-settings"><div class="lcd-settings-group">';
  html+=at(tr("Anzeige","Display"),0,0,380,"lcd-18")+at(tr("Helligkeit","Brightness"),0,32,380,"lcd-muted");
  html+=button("−","brightness-down",0,56,52)+at(d.display_brightness+"%",64,56,252,"lcd-brightness lcd-18",44)+button("+","brightness-up",328,56,52);
  html+=at(tr("Sprache","Language"),0,112,186,"lcd-muted")+select("language",[["en","English"],["de","Deutsch"]],model.lang,0,136,186);
  html+=at(tr("Farbschema","Theme"),194,112,186,"lcd-muted")+select("theme",[["dark",tr("Dunkel","Dark")],["light",tr("Hell","Light")]],d.display_theme,194,136,186);
  html+=at(tr("Bildschirm drehen","Screen rotation"),0,200,380,"lcd-muted")+select("rotation",[[0,"0°"],[180,"180°"]],d.display_rotation,0,224,380);
  html+='</div><div class="lcd-settings-group">'+at(tr("Ruhe & Beleuchtung","Sleep & backlight"),0,0,380,"lcd-18");
  html+=at(tr("Bildschirmschoner","Screensaver"),0,32,380,"lcd-muted")+select("screensaver",[[0,tr("Aus","Off")],[1,"1 min"],[2,"2 min"],[5,"5 min"],[10,"10 min"]],d.screensaver||0,0,56,380);
  html+=at(tr("Beleuchtung aus","Backlight off"),0,112,380,"lcd-muted")+select("backlightMode",[[0,tr("Aus","Off")],[1,tr("Nur im Energiesparmodus","Only in power saving")],[2,tr("Immer","Always")]],d.backlightMode||0,0,136,380);
  html+=at(tr("Ausschalten nach","Turn off after"),0,200,380,"lcd-muted")+select("backlightDelay",Array.from({length:60},(_,i)=>[i+1,(i+1)+" min"]),d.backlightDelay||1,0,224,380);
  html+='</div><div class="lcd-settings-divider"></div>';
  html+=button("Benchmark","benchmark",0,304,380,`disabled title="${tr("Nur auf echter Hardware verfügbar","Only available on real hardware")}"`)+button(tr("Verbindung einrichten","Connection settings"),"connection",396,304,380)+"</div>";
  return html;
}
function connection(model,tr){
  return `<div class="lcd-dialog-shade"><section class="lcd-connection" role="dialog" aria-modal="true"><h2>${tr("Display-Verbindung","Display connection")}</h2><button class="lcd-close" data-lcd-action="close-dialog" aria-label="${tr("Schließen","Close")}">×</button><p>WLAN: MCU ${tr("verbunden","connected")} | 192.0.2.2 · -54 dBm</p><div class="lcd-connection-grid"><div><button data-lcd-action="pair">${tr("Per Bluetooth koppeln","Pair via Bluetooth")}</button><h3>WLAN</h3><label>SSID<select><option>OFE Demo</option></select></label><label>${tr("Passwort","Password")}<input type="password" value="demo-only" readonly></label></div><div><label>${tr("Verbindung","Connection")}<select><option>${tr("Automatisch","Automatic")}</option><option>WLAN</option><option>RS485</option></select></label><h3>MCU</h3><label>IP / Host<input value="192.0.2.1" readonly></label><label>${tr("Kopplungscode","Pairing code")}<input type="password" value="demo-only" readonly></label></div></div><div class="lcd-connection-actions"><button data-lcd-action="close-dialog">${tr("Übernehmen","Apply")}</button><button data-lcd-action="close-dialog">${tr("Vom MCU","From MCU")}</button></div></section></div>`;
}
export function displayMarkup(model,page,update){
  const s=model.snapshot(),d=model.modules.find(m=>m.type===6),tr=(de,en)=>model.lang==="de"?de:en;
  const caption={home:tr("Absaugung","extractor"),modules:tr("Busmodule","bus modules"),alarms:tr("Alarme","alarms"),system:tr("Einstellungen","display settings"),detail:tr("Moduldetails","module details")}[page];
  const now=new Date(),date=now.toLocaleDateString("de-DE"),clock=now.toLocaleTimeString("de-DE",{hour:"2-digit",minute:"2-digit"});
  let html=`<div class="lcd-head"><span class="lcd-subtitle">${caption}</span><div class="lcd-brand">Open Fume Extractor<small>by IceCube20</small></div><span class="lcd-clock">${clock}<br>${date}</span><button class="lcd-alarm-icon" data-lcd-page="alarms" style="color:${s.error_count?"#FF4D5E":"#FFB020"}" ${s.alarm_count?"":"hidden"}>${s.alarm_count}</button><span class="lcd-eco ${s.power_save_active?"active":""}" title="Eco">${ecoSvg}</span><button class="lcd-bluetooth" data-lcd-action="connection" aria-label="Bluetooth">${bluetooth}</button><button class="lcd-wifi" data-lcd-action="connection" aria-label="WLAN -54 dBm">${wifi}</button></div><div class="lcd-body" data-page="${page}">`;
  if(update){
    html+=`<div class="lcd-update"><h2>${tr("Firmware-Update","Firmware update")}</h2><p>${esc(update.addr===0?"MCU-P4":model.modules.find(m=>m.addr===update.addr)?.label)} · WLAN · Demo</p><div class="lcd-progress"><span style="width:${update.progress}%"></span></div><p>${update.progress}%</p><button data-lcd-action="update-stop">${update.phase==="running"?tr("Abbrechen","Cancel"):tr("Zurück","Back")}</button></div>`;
  }else if(page==="home")html+=home(model,s,tr);
  else if(page==="system")html+=system(model,d,tr);
  else if(page==="modules")html+='<div class="lcd-module-list">'+s.modules.map(m=>`<button class="lcd-module-row ${m.alarm_error?"is-error":m.alarm_warning?"is-warning":""}" data-lcd-open="${m.addr}"><strong>${hx(m.addr)} ${esc(m.label)}</strong><small>${names[m.type]} · ${m.module_fw} · ${m.online?"Online":"Offline"}</small></button>`).join("")+"</div>";
  else if(page==="alarms")html+='<div class="lcd-alarm-list">'+(s.alarm_items.length?s.alarm_items.map(a=>`<article class="lcd-alarm ${a.critical?"is-error":"is-warning"}"><strong>${esc(a.title)}</strong><p>${esc(a.detail)}</p></article>`).join(""):`<p>${tr("Keine aktiven Alarme","No active alarms")}</p>`)+"</div>";
  else if(page==="detail"){
    const m=s.modules.find(m=>m.addr===model.displayDetail)||s.modules[0];
    html+=`<div class="lcd-detail"><h2>${hx(m.addr)} ${esc(m.label)}</h2><p>${names[m.type]} · ${m.module_fw} · ${m.online?"Online":"Offline"}</p><div class="lcd-detail-grid">${[[tr("Seriennummer","Serial number"),m.uid],["OFE",m.online?tr("Verbunden","Connected"):"Offline"],["CPU",m.module_cpu_load_pct+"%"],["Heap",Math.round(m.module_heap_free/1024)+" KiB"],...(m.role_output?[[tr("Leistung","Power"),m.output_power/10+" %"],[tr("Drehzahl","Speed"),m.output_rpm+" RPM"]]:[])].map(([label,value])=>`<div><span>${label}</span><strong>${esc(value)}</strong></div>`).join("")}</div>${m.role_output?`<div class="lcd-detail-actions"><button data-lcd-action="out1" ${m.online?"":"disabled"}>OUT1</button><button data-lcd-action="out2" ${m.online?"":"disabled"}>OUT2</button></div>`:""}</div>`;
  }
  html+='</div><nav class="lcd-nav">'+[["home",tr("Start","Home")],["modules",tr("Module","Modules")],["alarms",tr("Alarme","Alarms")],["system","System"]].map(([key,label])=>`<button data-lcd-page="${key}" class="${page===key?"is-on":""}">${label}</button>`).join("")+"</nav>";
  if(model.displayDialog)html+=connection(model,tr);
  return html;
}

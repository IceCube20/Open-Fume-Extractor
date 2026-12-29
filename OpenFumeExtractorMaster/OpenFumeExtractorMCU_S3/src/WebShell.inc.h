#pragma once

#include "WebTypography.h"
#include "WebTransportIcons.h"
#include "WebHttpsPolling.h"

// Shared Web UI language helpers, CSRF script injection and page shell.
static bool web_is_german() { return strcmp(web_lang, "de") == 0; }
static const char* web_text(const char* de, const char* en) { return web_is_german() ? de : en; }

static String web_csrf_script() {
  web_csrf_init();
  String js = F("<script>document.documentElement.lang='");
  js += web_is_german() ? F("de") : F("en");
  js += F("';window.OFE_CSRF='");
  js += web_csrf_token;
  js += F(R"CSRF(';(function(){
var t=window.OFE_CSRF,of=window.fetch;
function local(u){try{return new URL(u,document.baseURI).origin===location.origin}catch(e){return false}}
function writes(m){m=String(m||'GET').toUpperCase();return m!=='GET'&&m!=='HEAD'}
window.fetch=function(u,o){
  var request=typeof Request!=='undefined'&&u instanceof Request;
  var method=o&&o.method!==undefined?o.method:(request?u.method:'GET');
  if(local(request?u.url:u)&&writes(method)){
    o=Object.assign({},o);var h=new Headers(o.headers!==undefined?o.headers:(request?u.headers:{}));
    h.set('X-CSRF-Token',t);o.headers=h;
  }
  return of.call(window,u,o);
};
var xo=XMLHttpRequest.prototype.open,xs=XMLHttpRequest.prototype.send;
XMLHttpRequest.prototype.open=function(m,u){this._ofe_csrf=local(u)&&writes(m);return xo.apply(this,arguments)};
XMLHttpRequest.prototype.send=function(b){if(this._ofe_csrf)this.setRequestHeader('X-CSRF-Token',t);return xs.apply(this,arguments)};
function f(){document.querySelectorAll('form').forEach(function(x){
  if(local(x.action)&&writes(x.method)&&!x.querySelector('input[name=csrf]')){
    var i=document.createElement('input');i.type='hidden';i.name='csrf';i.value=t;x.appendChild(i);
  }
})}
if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',f);else f();
})();</script>)CSRF");
#if OFE_WEB_HTTPS_ENABLE
#if defined(CONFIG_IDF_TARGET_ESP32P4)
  js += F("<script>window.OFE_TLS_POLL_LANES=2;</script>");
#endif
  js += F(OFE_WEB_HTTPS_POLLING_SCRIPT);
#endif
  js += F(OFE_TRANSPORT_HEADER_SCRIPT);
#if defined(CONFIG_IDF_TARGET_ESP32P4)
  js += F("<script defer src='/usb/ui.js'></script>");
#endif
  js += F(R"JS(<script>
function cpuCoreText(values){
  if(!Array.isArray(values)||!values.length)return '-';
  return values.map((value,core)=>'Core '+core+': '+(typeof value==='number'&&Number.isFinite(value)&&value>=0&&value<=100?Math.round(value)+'%':'-')).join(' · ');
}
function runtimeProfileHtml(s,de){
  if(!s)return '';
  const t=(g,e)=>de?g:e;
  if(!s.active||!Number.isFinite(Number(s.window_ms))||Number(s.window_ms)<=0)return t('Warte auf Messfenster','Awaiting sample window');
  const n=v=>Number.isFinite(Number(v))?Math.max(0,Number(v)):0;
  const ms=v=>(n(v)/1000).toFixed(2)+' ms';
  const labels={loop:t('Steuerloop','Control loop'),http:'HTTP / WLAN',https:'HTTPS',mqtt:'MQTT',heap:t('Heap-Diagnose','Heap diagnostics'),mqtt_send:t('MQTT-Versand','MQTT publish')};
  let html='<div>'+t('Task-CPU (100% = ein Kern)','Task CPU (100% = one core)')+' · '+t('Fenster','Window')+' '+n(s.window_ms)+' ms · '+t('Alter','Age')+' '+n(s.age_ms)+' ms</div>';
  for(const task of s.tasks||[]){
    if(!Object.hasOwn(labels,task.id))continue;
    const core=Number.isInteger(task.core)&&task.core>=0?'Core '+task.core:t('flexibel / unbekannt','floating / unknown');
    const cpu=typeof task.cpu_pct==='number'&&Number.isFinite(task.cpu_pct)&&task.cpu_pct>=0&&task.cpu_pct<=100?Math.round(task.cpu_pct)+'%':'-';
    html+='<div>'+labels[task.id]+' ('+core+'): <strong>'+cpu+'</strong></div>';
  }
  if(s.https)html+='<div>HTTPS: '+n(s.https.requests)+' '+t('Anfragen','requests')+' · '+n(s.https.connections)+' '+t('TLS-Verbindungen','TLS connections')+' · '+n(s.https.errors)+' '+t('Fehler','errors')+'</div>';
  html+='<div style="margin-top:6px">'+t('Loop-Abschnitte: Laufzeit inkl. Warten/Verdrängung, keine CPU-Prozente','Loop phases: elapsed time includes waits/preemption, not CPU percentages')+'</div>';
  const phases={local:t('CLI / LEDs / lokaler Service','CLI / LEDs / local service'),command:t('Bedienbefehle','Commands'),ota:'OTA',scheduler:'Bus-Scheduler',logic:t('Logik','Logic'),maintenance:t('Nachbereitung','Maintenance')};
  for(const [key,label] of Object.entries(phases)){
    const p=s.phases&&s.phases[key];if(!p)continue;
    html+='<div>'+label+': '+(n(p.calls)?'Ø '+ms(p.avg_us)+' · max '+ms(p.max_us)+' · '+(n(p.total_us)/n(s.window_ms)).toFixed(1)+' ms/s':'-')+'</div>';
  }
  return html;
}
</script>)JS");
  return js;
}


static void web_shell_begin(String& html, const char* title, const char* section, const char* active_page) {
  html += F("<!doctype html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><meta name='color-scheme' content='dark'><link rel='icon' type='image/png' href='/favicon.png'><link rel='apple-touch-icon' href='/logo.png'><title>");
  html += html_escape(String(title));
  html += F("</title><style>:root{--bg:#0c0d0f;--card:#181b20;--card2:#20242a;--line:#303640;--text:#f3f5f7;--muted:#9ba5b1;--blue:#4a90d9;--green:#59c77a}*{box-sizing:border-box}body{margin:0;font-family:var(--ofe-font-ui);background:var(--bg);color:var(--text)}header{padding:12px 18px;min-height:66px;background:#17191d;border-bottom:1px solid #2a2e35;display:flex;align-items:center;justify-content:space-between;gap:16px;position:sticky;top:0;z-index:5}.brand{display:flex;align-items:center;gap:10px;font-size:18px;font-weight:700}.brand-dev{min-height:28px;padding:4px 9px;font-size:11px;margin-left:4px}.brand-logo{width:38px;height:38px;border-radius:9px;object-fit:cover;box-shadow:0 0 0 1px #303640}.brand-text{line-height:1.05}.brand span{display:block;color:#929ba6;font-size:12px;font-weight:400;margin-top:4px}.nav,.actions{display:flex;gap:8px;align-items:center;flex-wrap:wrap}main{width:100%;min-width:0;margin:auto;padding:24px 18px 40px}.page-head{margin-bottom:18px}.eyebrow{color:var(--green);font-size:12px;font-weight:700;text-transform:uppercase}.page-head h1{font-size:25px;margin:5px 0}.page-head p,.muted,.panel p{color:var(--muted);line-height:1.45}.grid,.stat-grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:12px}.panel{border:1px solid var(--line);background:var(--card);border-radius:8px;padding:18px;margin-bottom:12px}.panel h2{font-size:17px;margin:0 0 5px}.stat{background:var(--card2);border:1px solid #343b45;border-radius:7px;padding:12px}.k,label{display:block;color:var(--muted);font-size:12px;margin:12px 0 6px}.v{font-size:18px;font-weight:700}input,select{width:100%;min-height:42px;background:#101216;color:var(--text);border:1px solid #414854;border-radius:7px;padding:10px 11px;font:inherit;outline:none}input:focus,select:focus{border-color:var(--blue);box-shadow:0 0 0 3px rgba(74,144,217,.16)}button,.btn{min-height:40px;background:#326da5;color:#fff;border:1px solid #417fb9;border-radius:7px;padding:9px 14px;font-weight:700;text-decoration:none;display:inline-flex;align-items:center;justify-content:center;gap:6px;cursor:pointer;transition:background .15s,transform .08s,opacity .15s}button:hover,.btn:hover{background:#3a7fbe}button:active,.btn:active{transform:translateY(1px)}.secondary,.btn.secondary{background:#242a31;color:#dce5ef;border-color:#3a424d}.nav .active{background:#326da5;border-color:#417fb9;color:#fff}button.danger{background:#8f3b3b;border-color:#a94646}button.danger:hover{background:#a94646}.dev-toggle{min-height:34px;font-size:12px}.nav select{width:auto}.msg{border:1px solid #665329;background:#2a2417;color:#f2c96b;border-radius:7px;padding:11px}.progress{height:10px;background:#101216;border:1px solid #343a43;border-radius:99px;overflow:hidden;margin-top:14px}.bar{height:100%;width:0;background:var(--green);transition:width .15s}.upload-stat{color:var(--muted);font-size:14px;margin-top:8px;min-height:20px}.panel input[type=file]+button{margin-top:16px}.footer{display:flex;justify-content:space-between;color:#77818d;font-size:13px;margin-top:18px;padding-top:14px;border-top:1px solid #252a31}@media(max-width:700px){header{align-items:flex-start;flex-direction:column}.nav{width:100%}.nav>*{flex:1}.grid,.stat-grid{grid-template-columns:1fr}main{padding:18px 12px}}.inline-alias{width:130px;max-width:100%;height:24px;min-height:0;padding:0;border:0;background:transparent;color:var(--text);font-weight:800;font-size:1rem}.inline-alias:focus{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:0 6px;outline:none}</style>" OFE_WEB_TYPOGRAPHY_STYLE "</head><body><header><div class='brand'><img class='brand-logo' src='/logo.png' alt=''><div class='brand-text'>Open Fume Extractor<span>by IceCube20</span></div><button class='secondary dev-toggle brand-dev' id='shell_dev_btn' data-enabled='");
  html += developer_override_active() ? F("1") : F("0");
  html += F("' onclick='toggleShellDevMode()'>");
  if (developer_override_active()) html += F("&#10003; ");
  html += web_text("Entwicklermodus", "Developer mode");
  html += F("</button>" OFE_TRANSPORT_HEADER_HTML "</div><nav class='nav'><select id='lang_sel' data-no-dirty='1' onchange='setShellLang(this.value)'><option value='de'");
  if (web_is_german()) html += F(" selected");
  html += F(">Deutsch</option><option value='en'");
  if (!web_is_german()) html += F(" selected");
  html += F(">English</option></select><a class='btn "); html += strcmp(active_page, "status") == 0 ? F("active") : F("secondary"); html += F("' href='/'>Status</a><a class='btn "); html += strcmp(active_page, "config") == 0 ? F("active") : F("secondary"); html += F("' href='/config'>"); html += web_text("Netzwerk/System", "Network/System"); html += F("</a><a class='btn "); html += strcmp(active_page, "update") == 0 ? F("active") : F("secondary"); html += F("' href='/update'>Updates</a><a class='btn "); html += strcmp(active_page, "diagnostics") == 0 ? F("active") : F("secondary"); html += F("' href='/diagnostics'>"); html += web_text("Bus Diagnose", "Bus Diagnostics"); html += F("</a><a class='btn "); html += strcmp(active_page, "logic") == 0 ? F("active") : F("secondary"); html += F("' href='/logic'>"); html += web_text("Logik Designer", "Logic Designer"); html += F("</a><a class='btn "); html += strcmp(active_page, "cli") == 0 ? F("active") : F("secondary"); html += F("' href='/cli'>CLI</a><button class='danger' onclick='restartShellMaster()'>"); html += web_text("Neustart", "Restart"); html += F("</button></nav></header><main>");
#if !OFE_DEVELOPER_MODE_ENABLE
  const int dev_button_start = html.indexOf("<button class='secondary dev-toggle brand-dev' id='shell_dev_btn'");
  if (dev_button_start >= 0) {
    const int dev_button_end = html.indexOf("</button>", dev_button_start);
    if (dev_button_end >= dev_button_start) html.remove(dev_button_start, dev_button_end + 9 - dev_button_start);
  }
#endif
  html += web_csrf_script();
  html += F("<div class='page-head'><div class='eyebrow'>"); html += html_escape(String(section)); html += F("</div><h1>"); html += html_escape(String(title)); html += F("</h1></div>");
}
static void web_shell_end(String& html) {
  html += F("<div class='footer'><span>Open Fume Extractor</span><span>MCU FW " MASTER_FW_VERSION "</span></div></main><script>function shellLang(){var e=document.getElementById('lang_sel');return e&&e.value==='en'?'en':'de'}function setShellDevMode(enabled){enabled=!!enabled;localStorage.setItem('ofe_dev_mode',enabled?'1':'0');document.body.classList.toggle('dev-mode',enabled);var b=document.getElementById('shell_dev_btn');if(b){b.dataset.enabled=enabled?'1':'0';b.textContent=(enabled?'\u2713 ':'')+(shellLang()==='de'?'Entwicklermodus':'Developer mode')}try{if(typeof DEV_MODE!=='undefined')DEV_MODE=enabled;if(typeof devMode!=='undefined')devMode=enabled;if(typeof applyUpdateDevMode==='function')applyUpdateDevMode();if(typeof applyDevMode==='function')applyDevMode();}catch(e){}}async function refreshShellDevMode(){try{var r=await fetch('/led_state',{cache:'no-store'});if(!r.ok)return;var d=await r.json();if(typeof d.developer_mode==='boolean')setShellDevMode(!!d.developer_mode);}catch(e){}}async function setShellLang(v){var s=document.getElementById('lang_sel'),previous=document.documentElement.lang;s.disabled=true;try{var r=await fetch('/language/set?lang='+(v==='en'?'en':'de'),{method:'POST',cache:'no-store'});if(!r.ok)throw await r.text();location.reload();}catch(e){s.value=previous;alert((previous==='de'?'Sprache konnte nicht gespeichert werden: ':'Could not save language: ')+e);}finally{s.disabled=false;}}async function toggleShellDevMode(){var lang=shellLang();var btn=document.getElementById('shell_dev_btn');var active=btn&&btn.dataset.enabled==='1';var body=new URLSearchParams();body.set('enabled',active?'0':'1');if(!active){var pw=prompt(lang==='de'?'Entwicklerpasswort':'Developer password');if(pw===null)return;body.set('password',pw)}try{var r=await fetch('/developer/mode',{method:'POST',body:body,cache:'no-store'});if(!r.ok)throw await r.text();var j=await r.json().catch(function(){return {enabled:!active}});setShellDevMode(!!j.enabled);}catch(e){alert((lang==='de'?'Entwicklermodus: ':'Developer mode: ')+e)}}async function restartShellMaster(){if(!confirm(shellLang()==='de'?'MCU wirklich neu starten':'Restart master'))return;await fetch('/restart',{method:'POST',cache:'no-store'});setTimeout(function(){location.reload()},3500)}refreshShellDevMode();window.addEventListener('pageshow',refreshShellDevMode);</script></body></html>");
}

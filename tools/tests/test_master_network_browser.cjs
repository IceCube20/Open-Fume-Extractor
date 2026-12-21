const fs=require('node:fs');
const path=require('node:path');
const assert=require('node:assert/strict');
const {chromium}=require('playwright');
const root=path.join(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src');
const icons=fs.readFileSync(path.join(root,'WebTransportIcons.h'),'utf8');
const status=fs.readFileSync(path.join(root,'WebStatus.inc.h'),'utf8');
const html=icons.match(/OFE_TRANSPORT_HEADER_HTML R"ICON\(([\s\S]*?)\)ICON"/)[1];
const shared=icons.match(/OFE_TRANSPORT_HEADER_SCRIPT R"ICONS\(([\s\S]*?)\)ICONS"/)[1];
const script=shared.match(/<script>([\s\S]*?)<\/script>/)[1];
const style=status.match(/<style>([\s\S]*?)<\/style>/)[1]+shared.match(/<style>([\s\S]*?)<\/style>/)[1];
const header=status.slice(status.indexOf('<header>'),status.indexOf('<main>')).replace(')HTML" OFE_TRANSPORT_HEADER_HTML R"HTML(',html);
const cell=status.match(/^<div class="stat-cell wifi-cell">.*$/m)[0];
const masterStart=status.indexOf('<div class="overview-group"><div class="section-title master-section-title">');
const master=status.slice(masterStart,status.indexOf('\n</div></div>',masterStart)+14).replaceAll(')HTML" MASTER_MCU_MODEL R"HTML(','MCU-P4');
const wifiFunctions=['wifiPct','lanActivityAt','lanAlignLeds','lanActivityPulse','lanAnimate','lanReceive','lanSet','wifiSet'].map(name=>status.match(new RegExp('^function '+name+'\\(.*$','m'))[0]).join('\n');
const out=path.join(__dirname,'build-checks/master-network-ui');fs.mkdirSync(out,{recursive:true});
(async()=>{
 const browser=await chromium.launch({headless:true,executablePath:process.env.OFE_BROWSER_EXECUTABLE});
 try{
  for(const [width,height,dpr] of [[320,740,1],[390,844,1],[768,1024,1],[1051,900,1],[1440,900,1],[390,844,1.25],[1051,900,1.25],[390,844,2]]){
   const page=await browser.newPage({viewport:{width,height},deviceScaleFactor:dpr}),errors=[];
   page.on('pageerror',e=>errors.push(e.message));
   await page.route('http://ofe.test/**',route=>{
    const url=new URL(route.request().url());
    if(url.pathname==='/display-link/ble')return route.fulfill({contentType:'application/json',body:JSON.stringify({active:true,wifi:true,network_transport:'ethernet',network_ip:'192.0.2.10',wifi_enabled:false})});
    if(url.pathname==='/logo.png')return route.fulfill({contentType:'image/png',body:Buffer.from('iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+jV5kAAAAASUVORK5CYII=','base64')});
    return route.fulfill({contentType:'text/html',body:'<html></html>'});
   });
   await page.goto('http://ofe.test/');
   assert(master.includes(cell));
   await page.setContent(`<style>:root{--ofe-font-ui:Arial,sans-serif}${style}</style>${header}<main><section class="overview-board">${master}</section></main>`);
   assert.equal(await page.locator('header button[data-i18n="refresh"]').count(),0);
   await page.addScriptTag({content:`let uiLang='de';window.setLang=v=>{uiLang=v};function t(){return uiLang==='de'?'WLAN Signal':'WiFi Signal'}function set(id,value){const e=document.getElementById(id);if(e)e.textContent=value}${wifiFunctions}\n${script}`});
   await page.evaluate(()=>{set('master_fw','2.1.12RC-Developer');set('master_serial_number','000012345678ABCD');set('master_ip','192.0.2.10');set('uptime','1m');set('datetime','2026-11-16 15:00:00');set('cpu_load','CPU 10%');set('cpu_cores','Core 0: 0% · Core 1: 19%')});
   await page.waitForFunction(()=>document.querySelector('.transport-network').dataset.transport==='ethernet');
   const network=page.locator('.transport-network'),ethernet=page.locator('[data-network-icon=ethernet]'),wifi=page.locator('[data-network-icon=wifi]');
   assert(await ethernet.isVisible());assert(!(await wifi.isVisible()));
   assert((await network.getAttribute('class')).includes('is-on'));assert((await network.getAttribute('title')).includes('WLAN aus'));
   assert((await page.locator('.transport-ble').getAttribute('class')).includes('is-on'));
   const before=await network.boundingBox();
   const lan={network_transport:'ethernet',ethernet_connected:true,ethernet_link:true,ethernet_speed_mbps:100,ethernet_activity_available:true,ethernet_activity_history:'0000000000000000',ethernet_activity_seq:10,master_ip:'192.0.2.10',wifi_enabled:false,wifi_connected:false,wifi_rssi:0};
   await page.evaluate(d=>wifiSet(d),lan);
   assert(!(await page.locator('#wifi_meter').isVisible()));assert(await page.locator('#network_mode').isVisible());
   assert.equal(await page.locator('#network_title').textContent(),'Netzwerk');
   assert(!(await page.locator('#wifi_ssid').isVisible()));
   assert(!(await page.locator('.wifi-cell').textContent()).includes('192.0.2.10'));
   assert((await page.locator('#ethernet_details').textContent()).includes('100 Mbit/s'));
   assert((await page.locator('#ethernet_details').textContent()).includes('WLAN aus'));
   assert((await page.locator('#lan_link').getAttribute('class')).includes('is-on'));
   const portColor=await page.locator('#lan_port').evaluate(e=>getComputedStyle(e).color),labelColor=await page.locator('#network_title').evaluate(e=>getComputedStyle(e).color);
   assert.equal(portColor,'rgb(127, 137, 149)');
   assert(portColor.match(/\d+/g).every((value,i)=>Number(value)<Number(labelColor.match(/\d+/g)[i])));
   assert(!(await page.locator('#lan_activity').getAttribute('class')).includes('is-pulse'));
   await page.evaluate(d=>wifiSet(d),{...lan,ethernet_activity_seq:11});
   assert(!(await page.locator('#lan_activity').getAttribute('class')).includes('is-pulse')); // Counter/poll changes alone never flash.
   await page.evaluate(d=>wifiSet(d),{...lan,ethernet_activity_seq:11});
   assert(!(await page.locator('#lan_activity').getAttribute('class')).includes('is-pulse'));
   assert(await page.evaluate(()=>lanActivityAt('0000000800000000',700)));
   assert(!(await page.evaluate(()=>lanActivityAt('0000000800000000',100))));
   assert(!(await page.evaluate(()=>lanActivityAt('ffffffffffffffff',1280))));
   await page.evaluate(d=>{const t=performance.now();lanReceive(d,t-20,t)}, {...lan,ethernet_activity_history:'ffffffffffffffff'});
   assert((await page.locator('#lan_activity').getAttribute('class')).includes('is-pulse'));
   const stamp=await page.evaluate(()=>lanReceive.at);
   await page.evaluate(d=>wifiSet(d),{...lan,modules:Array.from({length:9},(_,addr)=>({addr}))});
   assert.equal(await page.evaluate(()=>lanReceive.at),stamp); // Full status/module rendering cannot reset replay.
   const ledBox=await page.locator('#lan_link').boundingBox(),portBox=await page.locator('#lan_port svg').boundingBox();
   const activityBox=await page.locator('#lan_activity').boundingBox();
   assert.equal(ledBox.width,activityBox.width);assert.equal(ledBox.height,activityBox.height);assert.equal(ledBox.y,activityBox.y);
   for(const box of [ledBox,activityBox])for(const v of [box.x,box.y])assert(Math.abs(v*dpr-Math.round(v*dpr))<0.04);
   for(const box of [ledBox,activityBox]){
    assert(Math.abs(box.y+box.height/2-(portBox.y+36))<=0.6,`LED must center in the gray lower corner ${width}`);
    assert(portBox.y+42-box.y-box.height>=2.5,`LED must leave space below its window ${width}`);
   }
   assert(ledBox.x+ledBox.width<portBox.x+portBox.width/2&&activityBox.x>portBox.x+portBox.width/2);
   assert(Math.abs(ledBox.x+ledBox.width/2-(portBox.x+11))<=0.6,`Link LED must center between left wall and latch ${width}`);
   assert(Math.abs(activityBox.x+activityBox.width/2-(portBox.x+37))<=0.6,`Activity LED must center between latch and right wall ${width}`);
   assert.equal(await page.locator('#lan_activity').evaluate(e=>getComputedStyle(e).animationName),'none');
   assert.equal(await page.locator('#lan_activity').evaluate(e=>e.getAnimations().length),0); // JS shapes real traffic; no free-running CSS animation.
   const activitySamples=await page.evaluate(async()=>{
    const values=[];for(let i=0;i<36;i++){values.push(document.getElementById('lan_activity').classList.contains('is-pulse'));await new Promise(r=>setTimeout(r,10))}return values;
   });
   assert(activitySamples.includes(true)&&activitySamples.includes(false),'Busy link visibly pulses instead of staying on');
   await page.screenshot({path:path.join(out,`ethernet-${width}-dpr${dpr}.png`),fullPage:true});
   if(width===1440&&dpr===1){
    const zoom=await page.addStyleTag({content:'#network_mode{zoom:4}'});
    await page.locator('#lan_port').screenshot({path:path.join(out,'port-detail.png')});
    await zoom.evaluate(e=>e.remove());
   }
   await page.locator('#lang_sel').selectOption('en');
   await page.evaluate(d=>wifiSet(d),{...lan,ethernet_activity_seq:13});
   assert((await page.locator('#ethernet_details').textContent()).includes('WiFi off'));
   await page.evaluate(d=>wifiSet(d),{...lan,ethernet_activity_available:false,ethernet_activity_seq:14});
   await page.evaluate(d=>lanReceive(d),{...lan,ethernet_activity_available:false});
   assert(!(await page.locator('#lan_activity').getAttribute('class')).includes('is-pulse'));
   assert((await page.locator('#lan_activity').getAttribute('title')).includes('unavailable'));
   await page.evaluate(d=>wifiSet(d),{...lan,ethernet_activity_seq:0xffffffff});
   assert(!(await page.locator('#lan_activity').getAttribute('class')).includes('is-pulse'));
   await page.evaluate(d=>wifiSet(d),{...lan,ethernet_activity_seq:0});
   assert(!(await page.locator('#lan_activity').getAttribute('class')).includes('is-pulse'));
   await page.evaluate(()=>wifiSet({network_transport:'wifi',wifi_connected:true,wifi_rssi:-55,wifi_ssid:'Saved WiFi',master_ip:'192.0.2.20',wifi_enabled:true}));
   assert(await wifi.isVisible());assert(!(await ethernet.isVisible()));assert(await page.locator('#wifi_meter').isVisible());
   assert(!(await page.locator('#network_mode').isVisible()));assert.equal(await page.locator('#wifi_db').textContent(),'-55 dBm');
   assert(!(await page.locator('#lan_link').getAttribute('class')).includes('is-on'));
   assert(await page.locator('#wifi_ssid').isVisible());
   const after=await network.boundingBox();assert.equal(before.width,after.width);assert.equal(before.height,after.height);
   await page.locator('#lang_sel').selectOption('en');assert((await network.getAttribute('title')).startsWith('WiFi connected'));
   await page.screenshot({path:path.join(out,`wifi-${width}.png`),fullPage:true});
   await page.evaluate(()=>window.ofeSetNetworkHeader({network_transport:'ap',wifi:true}));
   assert((await network.getAttribute('class')).includes('is-ap'));assert(!(await network.getAttribute('class')).includes('is-on'));
   await page.evaluate(()=>window.ofeSetNetworkHeader({network_transport:'offline',wifi:true,wifi_connected:false}));
   assert(!(await network.getAttribute('class')).includes('is-on'));assert.equal(await network.getAttribute('title'),'Network disconnected');
   await page.evaluate(()=>window.ofeSetNetworkHeader({network_transport:'unknown'}));
   assert.equal(await network.getAttribute('title'),'Network status unavailable');
   assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),`overflow ${width}`);
   assert.deepEqual(errors,[]);await page.close();
  }
  console.log('PASS: actual shared header + status JS, Ethernet/WiFi/AP/offline, legacy pairing flag isolation, BLE, language, stable icons, 320/390/768/1440 screenshots');
 }finally{await browser.close()}
})().catch(error=>{console.error(error);process.exitCode=1});

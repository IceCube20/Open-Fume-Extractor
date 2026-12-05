'use strict';
const fs=require('node:fs'),path=require('node:path'),http=require('node:http'),assert=require('node:assert/strict');
const {chromium}=require('playwright');
const root=path.resolve(__dirname,'../..');
const source=fs.readFileSync(path.join(root,'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebConfig.inc.h'),'utf8');
const literal=[...source.matchAll(/html \+= F\(("(?:\\.|[^"\\])*")\)/g)]
  .map(m=>JSON.parse(m[1])).find(s=>s.includes('function syncLedChecks()'));
assert(literal,'actual configuration JavaScript not found');
const script=literal.slice(literal.indexOf('function syncLedChecks()'),literal.indexOf('function toggleStaticIp()'));
let saved={enabled:false,minutes:30},requests=[],failure=0;
const server=http.createServer((req,res)=>{
  if(req.method==='GET'){
    res.setHeader('Content-Type','text/html; charset=utf-8');
    const extra=Array.from({length:35},(_,i)=>`<input name="network_field_${i}" value="0">`).join('');
    res.end(`<form id="configForm"><input name="csrf" value="test-csrf"><input name="wifi_pass" value="unrelated-wifi-secret"><textarea name="mqtt_ca">${'certificate-data'.repeat(1000)}</textarea>${extra}<input type="checkbox" id="module_power_save_enabled"><input id="module_power_save_enabled_value" name="module_power_save_enabled_value" value="0"><input id="module_power_save_idle_min" name="module_power_save_idle_min" type="number" min="1" max="1440" value="1"><button type="button" onclick="savePowerSave()">Apply</button></form><span id="power_save_msg"></span><span id="status_led_msg"></span><span id="mqtt_msg"></span><span id="web_login_msg"></span><script>window.OFE_CSRF='test-csrf';${script}</script>`);
    return;
  }
  let body='';req.on('data',part=>body+=part);req.on('end',()=>{
    requests.push({url:req.url,type:req.headers['content-type'],body,csrf:req.headers['x-csrf-token']});
    // Match the Arduino multipart parser's abort above WEBSERVER_MAX_POST_ARGS.
    if(String(req.headers['content-type']).startsWith('multipart/form-data')&&
       [...body.matchAll(/Content-Disposition: form-data; name=/g)].length>32){req.socket.destroy();return;}
    if(failure===2){req.socket.destroy();return;}
    if(failure===1){res.writeHead(507);res.end('Failed to persist power-save settings');return;}
    if(failure===3){res.writeHead(403);res.end('bad csrf token');return;}
    if(failure===4){res.setHeader('Content-Type','application/json');res.end('{"ok":false}');return;}
    const data=new URLSearchParams(body);
    if(['/config/leds','/config/mqtt','/config/web-login'].includes(req.url)){
      assert(String(req.headers['content-type']).startsWith('application/x-www-form-urlencoded'));
      assert([...data.keys()].length>32,'exercise the expanded network form');
      assert.equal(data.get('csrf'),'test-csrf');res.end('{"ok":true,"credentials_changed":false}');return;
    }
    if(req.url!=='/config/power-save'||!String(req.headers['content-type']).startsWith('application/x-www-form-urlencoded')){
      res.writeHead(400);res.end('Expected a bounded URL-encoded power-save request');return;
    }
    if(data.get('csrf')!=='test-csrf'||req.headers['x-csrf-token']!=='test-csrf'){
      res.writeHead(403);res.end('bad csrf token');return;
    }
    saved={enabled:data.get('module_power_save_enabled_value')==='1',minutes:Number(data.get('module_power_save_idle_min'))};
    res.setHeader('Content-Type','application/json');res.end('{"ok":true}');
  });
});
(async()=>{
  await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
  let browser;
  try{
    browser=await chromium.launch({headless:true,channel:process.platform==='win32'?'msedge':undefined});
    for(const width of [390,1440]){
      const page=await browser.newPage({viewport:{width,height:800}});
      await page.goto(`http://127.0.0.1:${server.address().port}/config`);
      const legacyFailed=await page.evaluate(async()=>{
        try{await fetch('/config/power-save',{method:'POST',body:new FormData(document.getElementById('configForm'))});return false;}
        catch{return true;}
      });
      assert(legacyFailed,'legacy multipart copy must hit the reproduced 32-field abort');
      await page.check('#module_power_save_enabled');await page.click('button');
      await page.waitForFunction(()=>document.getElementById('power_save_msg').textContent==='Gespeichert');
      assert.deepEqual(saved,{enabled:true,minutes:1});
      const r=requests.at(-1),params=new URLSearchParams(r.body);
      assert.deepEqual([...params.keys()].sort(),['csrf','module_power_save_enabled_value','module_power_save_idle_min']);
      assert(!r.body.includes('unrelated-wifi-secret')&&!r.body.includes('certificate-data'));
      assert(r.body.length<200,'power-save submission must not include the full network form');
      await page.uncheck('#module_power_save_enabled');await page.evaluate(()=>savePowerSave());
      assert.deepEqual(saved,{enabled:false,minutes:1});
      await page.check('#module_power_save_enabled');await page.fill('#module_power_save_idle_min','60');
      await page.evaluate(()=>savePowerSave());assert.deepEqual(saved,{enabled:true,minutes:60});
      const before=requests.length;await page.fill('#module_power_save_idle_min','0');
      await page.evaluate(()=>savePowerSave());assert.equal(requests.length,before);
      await page.fill('#module_power_save_idle_min','60');
      failure=1;await page.evaluate(()=>savePowerSave());
      assert.match(await page.textContent('#power_save_msg'),/Fehler: Failed to persist/);
      failure=2;await page.evaluate(()=>savePowerSave());
      assert.match(await page.textContent('#power_save_msg'),/^Fehler:/);
      failure=3;await page.evaluate(()=>savePowerSave());
      assert.match(await page.textContent('#power_save_msg'),/Fehler: bad csrf token/);
      failure=4;await page.evaluate(()=>savePowerSave());
      assert.match(await page.textContent('#power_save_msg'),/Fehler: Power-save settings were not accepted/);
      failure=0;
      for(const [fn,msg] of [['saveStatusLeds','status_led_msg'],['saveMqtt','mqtt_msg'],['saveWebLogin','web_login_msg']]){
        await page.evaluate(name=>window[name](),fn);
        await page.waitForFunction(id=>document.getElementById(id).textContent==='Gespeichert',msg);
      }
      await page.close();
    }
    console.log('PASS: actual config JS; 32-field multipart abort, URL-encoded Eco/LED/MQTT/login, desktop/mobile enable/disable/delay, bounded Eco request, CSRF, no unrelated Eco fields, HTTP/network/validation failures');
  }finally{if(browser)await browser.close();await new Promise(resolve=>server.close(resolve));}
})().catch(error=>{console.error(error);process.exitCode=1});

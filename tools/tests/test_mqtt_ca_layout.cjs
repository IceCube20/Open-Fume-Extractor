const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {chromium}=require('playwright');
const root=path.resolve(__dirname,'../..'),src=path.join(root,'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src');
const read=name=>fs.readFileSync(path.join(src,name),'utf8');
const config=read('WebConfig.inc.h');
const line=config.split('\n').find(line=>line.includes("<textarea id='mqtt_ca'"));
const html=JSON.parse(line.match(/F\((".*")\);/)[1]);
const field=html.slice(html.indexOf("<label for='mqtt_ca'"));
const tlsLine=config.split('\n').find(line=>line.includes("id='mqtt_tls'"));
const tlsPrefix=[...tlsLine.matchAll(/F\(("(?:\\.|[^"\\])*")\)/g)].map(match=>JSON.parse(match[1])).find(text=>text.includes("id='mqtt_tls'"));
const tlsControl=tlsPrefix.slice(tlsPrefix.indexOf('<input'))+' checked>';
const shell=read('WebShell.inc.h');
const css=JSON.parse(shell.match(/html \+= F\(("<\/title><style>[^\n]+?") OFE_WEB_TYPOGRAPHY_STYLE/)[1]).match(/<style>([\s\S]*?)<\/style>/)[1];
const theme=read('WebTheme.h').match(/<style>([\s\S]*?)<\/style>/)[1];
const typography=JSON.parse(read('WebTypography.h').match(/#define OFE_WEB_TYPOGRAPHY_STYLE ("[^\n]+?") OFE_WEB_FORM_STYLE/)[1]);
const out=path.join(__dirname,'build-checks/mqtt-ca-layout');fs.mkdirSync(out,{recursive:true});
(async()=>{
 const browser=await chromium.launch({headless:true,channel:'msedge'});
 const checkboxSizes=new Set();
 try{
  for(const width of [320,390,1366])for(const mode of ['light','dark']){
   const page=await browser.newPage({viewport:{width,height:900},hasTouch:width<=390});
   await page.setContent(`<!doctype html><html data-ofe-theme="${mode}"><meta name="viewport" content="width=device-width,initial-scale=1"><style>${css}${theme}</style>${typography}<main><form class="panel"><h2>MQTT</h2><label>${tlsControl}TLS</label><label>Broker Host</label><input value="mqtt.home.arpa">${field}</textarea><p class="muted" style="font-size:12px;margin-top:5px">Bei TLS ist ein CA-Zertifikat erforderlich. Ohne TLS wird unverschlüsselt verbunden.</p><div id="mqtt_save_actions" class="actions" style="margin-top:20px"><button type="button">MQTT speichern</button></div></form><section class="panel"><h2 id="display-title">Display-Verbindung</h2><div class="actions" style="margin-top:18px"><a class="btn" href="/display-link">Displays koppeln</a></div></section></main></html>`);
   const checkbox=await page.locator('#mqtt_tls').boundingBox();
   assert(checkbox.width>=10&&checkbox.width<=20&&checkbox.height>=10&&checkbox.height<=20,JSON.stringify(checkbox));
   checkboxSizes.add(`${checkbox.width}x${checkbox.height}`);
   await page.locator('#mqtt_ca').fill('-----BEGIN CERTIFICATE-----\n'+Array(40).fill('MIIDezCCAmOgAwIBAgIUHyPLgFPQ7SP7rJXjwT'+('A'.repeat(40))).join('\n')+'\n-----END CERTIFICATE-----');
   const metrics=await page.locator('#mqtt_ca').evaluate(el=>{const box=el.getBoundingClientRect();return {left:box.left,right:box.right,height:box.height,resize:getComputedStyle(el).resize,overflow:document.documentElement.scrollWidth>innerWidth}});
   assert(metrics.height>=280&&metrics.left>=0&&metrics.right<=width&&!metrics.overflow&&metrics.resize==='vertical',JSON.stringify(metrics));
   const gaps=await page.evaluate(()=>({mqtt:document.querySelector('#mqtt_save_actions button').getBoundingClientRect().top-document.querySelector('#mqtt_ca').getBoundingClientRect().bottom,display:document.querySelector('a[href="/display-link"]').getBoundingClientRect().top-document.querySelector('#display-title').getBoundingClientRect().bottom}));
   assert(gaps.mqtt>=20&&gaps.display>=18,JSON.stringify(gaps));
   await page.locator('#mqtt_ca').evaluate(el=>{el.scrollTop=0;el.blur()});
   await page.screenshot({path:path.join(out,`${width}-${mode}.png`),fullPage:true});
   await page.close();
  }
  console.log(`PASS: real MQTT controls at 320/390/1366 px, light/dark, touch/desktop; TLS checkbox ${[...checkboxSizes].join(', ')} px; certificate height/resize, button spacing and no overflow`);
 }finally{await browser.close()}
})().catch(error=>{console.error(error);process.exitCode=1});

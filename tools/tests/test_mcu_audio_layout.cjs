const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {chromium}=require('playwright');
const src=path.resolve(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src');
const read=n=>fs.readFileSync(path.join(src,n),'utf8');
const shell=read('WebShell.inc.h');
const css=JSON.parse(shell.match(/html \+= F\(("<\/title><style>[^\n]+?") OFE_WEB_TYPOGRAPHY_STYLE/)[1]).match(/<style>([\s\S]*?)<\/style>/)[1];
let styles=JSON.parse(read('WebTypography.h').match(/#define OFE_WEB_TYPOGRAPHY_STYLE ("[^\n]+?") OFE_WEB_FORM_STYLE/)[1]);
for(const name of ['WebFormStyles.h','WebHeaderStyles.h','WebTheme.h'])styles+=read(name).match(/R"([A-Z]+)\(([\s\S]*?)\)\1"/)[2];
const out=path.join(__dirname,'build-checks/mcu-audio-native');
function audioWave(rate=44100,channels=2,seconds=.1){
 const frames=Math.round(rate*seconds),bytes=Buffer.alloc(44+frames*channels*2);
 bytes.write('RIFF',0);bytes.writeUInt32LE(bytes.length-8,4);bytes.write('WAVEfmt ',8);bytes.writeUInt32LE(16,16);bytes.writeUInt16LE(1,20);bytes.writeUInt16LE(channels,22);bytes.writeUInt32LE(rate,24);bytes.writeUInt32LE(rate*channels*2,28);bytes.writeUInt16LE(channels*2,32);bytes.writeUInt16LE(16,34);bytes.write('data',36);bytes.writeUInt32LE(bytes.length-44,40);
 for(let i=0;i<frames;i++)for(let channel=0;channel<channels;channel++)bytes.writeInt16LE(Math.round(Math.sin(i*440*2*Math.PI/rate)*16000),44+(i*channels+channel)*2);
 return bytes;
}
(async()=>{
 const browser=await chromium.launch({headless:true,channel:'msedge'});
 try{
  for(const lang of ['de','en'])for(const width of [320,390,1366])for(const mode of ['light','dark']){
   const page=await browser.newPage({viewport:{width,height:900},hasTouch:width<500});
   const errors=[],requests=[],clips=Array.from({length:4},(_,slot)=>({slot,bytes:0,duration_ms:0,busy:false}));let failure=false;
   page.on('pageerror',e=>errors.push(e.message));
   await page.route('http://ofe.test/**',async route=>{
    const request=route.request(),url=new URL(request.url());
    if(url.pathname==='/config')return route.fulfill({contentType:'text/html',body:`<!doctype html><html data-ofe-theme="${mode}"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><style>${css}</style>${styles}<main>${fs.readFileSync(path.join(out,`audio-${lang}.html`),'utf8')}</main></html>`});
    requests.push({path:url.pathname,method:request.method(),headers:request.headers(),body:Object.fromEntries(new URLSearchParams(request.postData()||''))});
    if(failure)return route.fulfill({status:507,body:'Failed to persist audio settings'});
    if(url.pathname==='/config/audio/clip/import'){
     const body=request.postDataBuffer(),start=body.indexOf('\r\n\r\n')+4,end=body.lastIndexOf('\r\n--'),wav=body.subarray(start,end);
     assert.equal(request.headers()['x-csrf-token'],'test-token');assert.equal(wav.toString('ascii',0,4),'RIFF');assert.equal(wav.length,Number(url.searchParams.get('size')));assert.equal(wav.readUInt32LE(24),16000);assert.equal(wav.readUInt16LE(22),1);assert.equal(wav.readUInt16LE(34),16);assert.equal(wav.readUInt32LE(40),wav.length-44);
     clips[Number(url.searchParams.get('slot'))]={slot:Number(url.searchParams.get('slot')),bytes:wav.length,duration_ms:Math.round((wav.length-44)/32),busy:false};
    }
    if(url.pathname==='/config/audio/clip/delete')clips[Number(new URLSearchParams(request.postData()).get('slot'))].bytes=0;
    return route.fulfill({status:url.pathname.endsWith('/preview')?202:200,contentType:'application/json',body:JSON.stringify({ok:true,state:2,config:{enabled:true,volume:37},error:'ESP_OK',clips})});
   });
   await page.goto('http://ofe.test/config');
   assert.equal(await page.locator('#audioForm').count(),1);
   assert.equal(await page.locator('#audioForm select').count(),5);
   assert.equal(await page.locator('#audioForm [data-preview]').count(),4);
   assert.equal(await page.locator('#audio_startup option').count(),16);
   assert.equal(await page.locator('#audio_enabled').isChecked(),false);
   assert.equal(await page.locator('#audio_volume').inputValue(),'20');
   assert.equal(await page.locator('#audio_repeat').inputValue(),'0');
   assert.equal(await page.locator('#audioForm form').count(),0);
   assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);
   for(const selector of ['#audioForm select','#audioForm button','#audio_volume','#audio_clips button:visible']){
    for(const box of await page.locator(selector).evaluateAll(els=>els.map(e=>{const r=e.getBoundingClientRect();return {left:r.left,right:r.right,width:r.width,height:r.height}})))
     assert(box.left>=0&&box.right<=width&&box.width>15&&box.height>5,JSON.stringify(box));
   }
   await page.locator('#audio_enabled').check();
   await page.locator('#audio_volume').fill('37');
   assert.equal(await page.locator('#audio_volume_text').innerText(),'37%');
   await page.locator('#audio_warning').selectOption('11');
   await page.locator('#audio_repeat').selectOption('2');
   await page.locator('[data-preview=warning]').click();
   await page.waitForResponse(r=>r.url().endsWith('/config/audio/status'));
   const preview=requests.find(r=>r.path.endsWith('/preview'));
   assert.deepEqual(preview.body,{csrf:'test-token',sound:'11',volume:'37'});
   assert.equal(preview.headers['x-csrf-token'],'test-token');
   await page.locator('#audioForm button[type=submit]').click();
   await page.waitForFunction(()=>/Gespeichert|Saved/.test(document.querySelector('#audio_message').textContent));
   const save=requests.find(r=>r.path==='/config/audio');
   assert.equal(save.body.enabled,'1');assert.equal(save.body.repeat,'2');assert.equal(save.body.warning,'11');
   await page.locator('#audio_enabled').uncheck();
   await page.locator('#audioForm button[type=submit]').click();
   await page.waitForTimeout(100);
   assert.equal(requests.filter(r=>r.path==='/config/audio').at(-1).body.enabled,'0');
   await page.locator('#audio_clip_file_0').setInputFiles({name:'my<sound>.wav',mimeType:'audio/wav',buffer:audioWave()});
   await page.waitForFunction(()=>/Sound importiert|Sound imported/.test(document.querySelector('#audio_clip_message').textContent));
   assert.equal(await page.locator('#audio_clip_message img').count(),0);
   assert(clips[0].bytes>=3244&&clips[0].bytes<=3246);
   assert.match(await page.locator('#audio_clip_meta_0').innerText(),/0.1 s/);
   await page.locator('#audio_startup').selectOption('12');
   const imports=()=>requests.filter(r=>r.path==='/config/audio/clip/import').length;
   const before=imports();
   await page.locator('#audio_clip_file_0').setInputFiles({name:'broken.mp3',mimeType:'audio/mpeg',buffer:Buffer.from('not audio')});
   await page.waitForFunction(()=>/Audioformat nicht lesbar|Cannot decode/.test(document.querySelector('#audio_clip_message').textContent));assert.equal(imports(),before);
   await page.locator('#audio_clip_file_0').setInputFiles({name:'long.wav',mimeType:'audio/wav',buffer:audioWave(16000,1,10.1)});
   await page.waitForFunction(()=>/maximal 10|at most 10/.test(document.querySelector('#audio_clip_message').textContent));assert.equal(imports(),before);
   await page.evaluate(base64=>{window.ofeUsbPick=async options=>{window.testUsbOptions=options;return new File([Uint8Array.from(atob(base64),c=>c.charCodeAt(0))],'sd-sound.wav',{type:'audio/wav'})}},audioWave(48000,1).toString('base64'));
   await page.locator('[data-clip-usb="1"]').click();
   await page.waitForFunction(()=>document.querySelector('#audio_clip_message').textContent.includes('sd-sound.wav'));
   assert.equal(await page.evaluate(()=>window.testUsbOptions.maxBytes),2*1024*1024);assert(clips[1].bytes>=3244);
   await page.locator('[data-clip-preview="1"]').click();await page.waitForTimeout(100);
   assert.equal(requests.filter(r=>r.path.endsWith('/preview')).at(-1).body.sound,'13');
   page.once('dialog',dialog=>dialog.accept());await page.locator('[data-clip-delete="0"]').click();
   await page.waitForFunction(()=>/Sound gel.scht|Sound deleted/.test(document.querySelector('#audio_clip_message').textContent));assert.equal(clips[0].bytes,0);
   failure=true;
   await page.locator('#audioForm button[type=submit]').click();
   await page.waitForFunction(()=>document.querySelector('#audio_message').textContent.includes('Failed to persist'));
   assert.equal(await page.locator('#audioForm button[type=submit]').isEnabled(),true);
   assert.deepEqual(errors,[]);
   await page.screenshot({path:path.join(out,`${lang}-${width}-${mode}.png`),fullPage:true});
   await page.close();
  }
  console.log('PASS: actual DE/EN audio forms, light/dark, 320/390/1366 px; real Web Audio conversion of 44.1 kHz stereo/48 kHz mono, upload/USB-SD selection/custom preview/delete, malformed/long input rejection, CSRF, no overflow');
 }finally{await browser.close()}
})().catch(error=>{console.error(error);process.exitCode=1});

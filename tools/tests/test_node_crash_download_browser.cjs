const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict'),zlib=require('node:zlib'),{chromium}=require('playwright');
const root=path.resolve(__dirname,'../..'),ui=fs.readFileSync(path.join(root,'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/NodeCliWebUi.h'),'utf8');
const html=ui.match(/R"HTML\(([\s\S]*?)\)HTML"/)[1],js=ui.match(/R"JS\(([\s\S]*?)\)JS"/)[1];
const image=Buffer.from(Array.from({length:1025},(_,i)=>(i*31+17)&255)),token='1A2B3C4D';
const hex=n=>n.toString(16).padStart(8,'0').toUpperCase();
const nodes=[{addr:0,name:'MCU',online:true,supported:true,diagnostics_supported:true},
 {addr:32,name:'Fan/IO',online:true,supported:true,diagnostics_supported:true,output_capacity:1024},
 {addr:64,name:'Display',online:true,supported:true,diagnostics_supported:true,output_capacity:8192},
 {addr:33,name:'Old firmware',online:true,supported:true,diagnostics_supported:false}];
(async()=>{
 const browser=await chromium.launch({headless:true,executablePath:process.env.OFE_BROWSER_EXECUTABLE});
 try{
  for(const de of [true,false]){
   const page=await browser.newPage({viewport:{width:390,height:900}}),errors=[],requests=[],sessions=new Map();let mode='valid',downloads=0;
   page.on('pageerror',e=>errors.push(e.message));page.on('download',()=>++downloads);
   await page.route('http://ofe.test/**',async route=>{
    const req=route.request(),url=new URL(req.url());
    if(url.pathname==='/cli/nodes')return route.fulfill({contentType:'application/json',body:JSON.stringify(nodes)});
    if(url.pathname!=='/cli/page')return route.fulfill({contentType:'text/html',body:`<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">${html}<script>window.ofeCliGerman=${de};${js}</script>`});
    const data=Object.fromEntries(new URLSearchParams(req.postData())),id=Number(data.id),offset=Number(data.offset);requests.push(data);
    if(!sessions.has(id)){
     let text;
     if(data.command==='crash'){
      const size=mode==='empty'?0:mode==='oversize'?1048577:image.length,checksum=mode==='bad-full-crc'?0:zlib.crc32(image);
      text=`OFECRASH1 size=${size} token=${token} chunk=256 crc32=${hex(checksum)}\nStorage: ${mode==='empty'?'empty':'ready'}\nCrash ELF SHA-256: old-firmware-hash\n`;
     }else{
      const read=data.command.match(/^crash read ([0-9A-F]{8}) (\d+)$/);assert(read);
      assert.equal(read[1],token);const start=Number(read[2]),part=image.subarray(start,Math.min(start+256,image.length));
      const replyToken=mode==='stale'&&start>=256?'00000001':token,checksum=mode==='bad-chunk-crc'?0:zlib.crc32(part);
      const encoded=mode==='bad-base64'?'AAAA===':part.toString('base64');
      text=`OFECHUNK1 token=${replyToken} offset=${start} count=${part.length} crc32=${hex(checksum)}\n${encoded}\n`;
     }
     sessions.set(id,{text,command:data.command});
    }
    const session=sessions.get(id);
    if(mode==='cancel'&&session.command.startsWith('crash read'))await new Promise(r=>setTimeout(r,300));
    const bytes=Buffer.from(session.text),end=Math.min(offset+182,bytes.length),text=bytes.subarray(offset,end).toString();
    return route.fulfill({contentType:'application/json',body:JSON.stringify({ok:true,id,offset,total:bytes.length,count:end-offset,text})}).catch(()=>{});
   });
   await page.goto('http://ofe.test/cli');await page.waitForFunction(()=>document.querySelectorAll('#cli-target option').length===4);
   for(const addr of ['0','32','64']){
    mode='valid';requests.length=0;await page.selectOption('#cli-target',addr);
    page.once('dialog',d=>d.accept());const pending=page.waitForEvent('download');
    await page.click('#cli-crash-download');const download=await pending;
    await page.waitForFunction(()=>!document.querySelector('#cli-target').disabled);
    assert.deepEqual(fs.readFileSync(await download.path()),image);
    assert.match(download.suggestedFilename(),/^open-fume-extractor-crash-(mcu|0x20|0x40)-1a2b3c4d\.bin$/);
    assert(requests.every(r=>r.addr===addr));
    const reads=[...sessions.values()].filter(s=>s.command.startsWith('crash read'));
    assert(reads.length>=5);assert((await page.locator('#cli-output').textContent()).includes('old-firmware-hash'));
    assert(!(await page.locator('#cli-output').textContent()).includes(image.subarray(0,100).toString('base64')));
    sessions.clear();
   }
   for(const failure of ['empty','oversize','stale','bad-chunk-crc','bad-full-crc','bad-base64']){
    mode=failure;const count=downloads;page.once('dialog',d=>d.accept());
    await page.click('#cli-crash-download');await page.waitForFunction(()=>!document.querySelector('#cli-target').disabled);
    assert.equal(downloads,count,'invalid data must never create a file: '+failure);
    assert.notEqual(await page.locator('#cli-state').textContent(),de?'Abgeschlossen':'Completed');
    sessions.clear();
   }
   mode='cancel';requests.length=0;const count=downloads;
   page.once('dialog',d=>d.accept());await page.click('#cli-crash-download');
   await page.waitForFunction(()=>document.querySelector('#cli-state').textContent.includes('Running')||document.querySelector('#cli-state').textContent.includes('ausgeführt'));
   await page.waitForTimeout(100);await page.click('#cli-cancel');
   await page.waitForFunction(()=>!document.querySelector('#cli-target').disabled);
   assert.equal(downloads,count);await page.waitForTimeout(350);
   await page.selectOption('#cli-target','33');assert(await page.locator('#cli-crash-download').isDisabled());
   const before=requests.length;await page.fill('#cli-command','crash download');await page.press('#cli-command','Enter');
   assert.equal(requests.length,before);
   assert.deepEqual(errors,[]);await page.close();
  }
  console.log('PASS: crash download from MCU/module/display, exact binary content, paging, DE/EN, stale token, bad chunk/full CRC, invalid base64, empty/oversize, cancellation and old firmware gate');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});

const fs=require('node:fs'),path=require('node:path'),http=require('node:http'),{once}=require('node:events'),assert=require('node:assert/strict'),{chromium}=require('playwright');
const src=path.resolve(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src');
const ui=fs.readFileSync(path.join(src,'WebUsbStorageUi.h'),'utf8').match(/R"USBJS\(([\s\S]*?)\)USBJS"/)[1];
const backupParser=fs.readFileSync(path.join(src,'WebConfig.inc.h'),'utf8').match(/function setBackupStatus[\s\S]*?(?=async function submitBackupImport)/)[0];
const c6Ui=fs.readFileSync(path.join(src,'HostedC6WebUi.h'),'utf8').replace(/\)C6"\r?\n#define OFE_C6_UI_TAIL R"C6\(/g,'').match(/<script>([\s\S]*?)<\/script>/)[1];
const largeSize=8*1024*1024+37,maxSize=2147483647;
const uploadSize=8*1024*1024,payload=Buffer.alloc(largeSize);for(let i=0;i<payload.length;i++)payload[i]=(i*31+(i>>>8))&255;
const state={detected:true,mounted:true,phase:'idle',message:'Ready',generation:1,token:0,transfer_limit:maxSize,chunk_limit:8192,upload_chunk_limit:65536,buffered_read:false,directories:[{index:0,path:''}],files:[
 {index:0,name:'large.dat',path:'large.dat',size:largeSize},
 {index:1,name:'firmware.bin',path:'firmware.bin',size:largeSize},
 {index:2,name:'backup.json',path:'backup.json',size:largeSize},
 {index:3,name:'small.bin',path:'small.bin',size:4}
]};
Object.assign(state,{drive:0,drive_instance:101,drive_limit:4,drives:[{index:0,instance:101,label:'USB 1',connected:true,selected:true,mounted:true,capacity_bytes:16000000000}]});
const calls=[],serverErrors=[];let selectedFile,write=null,downloadGate=null,nativeActive=false,finishDownload,chunkGate=null,ackChunk,rejectBegin=false,invalidBackup=false,c6Lan=true;
let expectedWrite=payload,expectedChunk=65536,activeChunks=0,maxActiveChunks=0,failWriteStage='';
const server=http.createServer((req,res)=>{void (async()=>{
 const u=new URL(req.url,'http://localhost');calls.push(u.pathname);
 const json=j=>{res.setHeader('Content-Type','application/json');res.end(JSON.stringify(j));};
 const fail=text=>{res.statusCode=409;res.end(text);};
 if(u.pathname==='/usb/status'){
  // The device HTTP task cannot serve status until its native attachment finishes.
  if(nativeActive&&downloadGate)await downloadGate;return json(state);
 }
 if(u.pathname==='/usb/file'){
  assert.equal(u.searchParams.get('token'),'71');assert(selectedFile);
  const native=!!downloadGate;nativeActive=native;
  res.setHeader('Content-Type','application/octet-stream');res.setHeader('Content-Disposition',`attachment; filename="${selectedFile.name}"`);res.setHeader('Content-Length',selectedFile.size);
  const prefix=selectedFile.index===2?Buffer.from(invalidBackup?'invalid':'{"product":"Open Fume Extractor","schema":1,"master":{}}'):Buffer.alloc(0);
  let offset=0;while(offset<selectedFile.size){const chunk=Buffer.alloc(Math.min(8192,selectedFile.size-offset),selectedFile.index===2?32:17);if(offset===0)prefix.copy(chunk);if(!res.write(chunk))await once(res,'drain');offset+=chunk.length;if(native&&offset===8192&&downloadGate)await downloadGate;}
  res.end();state.phase='idle';state.token=0;nativeActive=false;return;
 }
 const parts=[];for await(const part of req)parts.push(part);const body=Buffer.concat(parts),p=new URLSearchParams(body.toString());
 if(['/usb/command','/usb/manage','/usb/write/begin'].includes(u.pathname)){assert.equal(Number(p.get('drive')),state.drive);assert.equal(Number(p.get('drive_instance')),state.drive_instance);assert.equal(Number(p.get('generation')),state.generation);}
 if(u.pathname==='/usb/command'){
  assert.equal(p.get('action'),'read');assert.equal(Number(p.get('generation')),state.generation);selectedFile=state.files.find(f=>f.index===Number(p.get('index')));assert(selectedFile);state.phase='ready';state.token=71;return json({ok:true});
 }
 if(u.pathname==='/usb/release'){if(p.get('token')==='72'){state.token=0;state.phase='idle';return json({ok:true});}return fail('Session already auto-closed');}
 if(u.pathname===failWriteStage){res.statusCode=409;return json({ok:false,code:'BUSY',error:'Write rejected without retry'});}
 if(u.pathname==='/usb/write/begin'){
  if(rejectBegin){assert.equal(Number(p.get('size')),maxSize);return fail('boundary accepted');}
  assert.equal(Number(p.get('directory')),0);assert.equal(Number(p.get('generation')),state.generation);
  write={name:p.get('name'),size:Number(p.get('size')),received:0,chunks:0,bytes:[]};state.phase='receiving';state.token=72;return json({ok:true,token:72});
 }
 if(u.pathname==='/usb/write/chunk'){
  activeChunks++;maxActiveChunks=Math.max(maxActiveChunks,activeChunks);assert.equal(activeChunks,1,'File chunks must never overlap');
  assert.equal(u.searchParams.get('token'),'72');assert.equal(Number(u.searchParams.get('offset')),write.received);
  const data=await new Request(u,{method:'POST',headers:req.headers,body}).formData(),chunk=data.get('chunk');
  assert(chunk.size>0&&chunk.size<=expectedChunk);assert.equal(chunk.size,Math.min(expectedChunk,write.size-write.received));
  const bytes=Buffer.from(await chunk.arrayBuffer());assert.deepEqual(bytes,expectedWrite.subarray(write.received,write.received+chunk.size));
  if(chunkGate)await chunkGate;write.bytes.push(bytes);write.received+=chunk.size;write.chunks++;activeChunks--;return json({ok:true});
 }
 if(u.pathname==='/usb/write/commit'){
  assert.equal(write.received,write.size);assert.equal(write.chunks,Math.ceil(write.size/expectedChunk));assert.deepEqual(Buffer.concat(write.bytes),expectedWrite);state.phase='idle';state.token=0;state.generation++;return json({ok:true});
 }
 if(u.pathname==='/update/c6/status')return json({phase:0,lan:c6Lan,host:0x020700,expected:0x020700,current:0x020600,error:'OK',received:0,written:0,verification:0});
 if(u.pathname.startsWith('/update/'))throw Error('Unexpected install/staging request: '+u.pathname);
 res.setHeader('Content-Type','text/html');res.end('<html></html>');
 })().catch(e=>{serverErrors.push(e);res.statusCode=500;res.end(String(e));});});
(async()=>{
 server.listen(0,'127.0.0.1');await once(server,'listening');const base=`http://127.0.0.1:${server.address().port}`;
 const browser=await chromium.launch({headless:true,executablePath:process.env.OFE_BROWSER_EXECUTABLE});
 try{
  const page=await browser.newPage({acceptDownloads:true}),errors=[];page.on('pageerror',e=>errors.push(e.message));
  async function mount(purpose,extra=''){
   await page.goto(base);await page.setContent(`<select id="lang_sel"><option value="en">en</option></select><div id="usb-storage" data-usb-purpose="${purpose}"></div>${extra}`);await page.addScriptTag({content:ui});await page.waitForSelector('.usb-row');
  }
  const button=name=>page.getByRole('button',{name,exact:true}),row=name=>page.locator('.usb-row').filter({has:page.locator('.usb-path',{hasText:name})});
  await mount('update','<input id="master_fw_file" type="file"><input id="module_fw_file" type="file">');
  await page.evaluate(()=>{
   window.fullFileObjects=0;window.fileFetches=0;const fetch=window.fetch;
   window.fetch=(url,options)=>{if(String(url).startsWith('/usb/file')){window.fileFetches++;throw Error('Native download must not fetch a blob');}return fetch(url,options);};
   window.File=new Proxy(File,{construct(){window.fullFileObjects++;throw Error('Native download must not construct a File');}});
   URL.createObjectURL=()=>{window.fullFileObjects++;throw Error('Native download must not create an object URL');};
  });
  downloadGate=new Promise(resolve=>finishDownload=resolve);await row('large.dat').click();
  const downloadEvent=page.waitForEvent('download');await button('Download').click();const download=await downloadEvent;
  assert.equal(download.url(),base+'/usb/file?token=71');assert.equal(download.suggestedFilename(),'large.dat');
  await page.waitForFunction(()=>document.getElementById('usb-status').textContent==='Download started: large.dat');
  assert(await page.locator('.usb-progress').isHidden());assert(await button('Download').isDisabled());assert(await button('Upload file').isDisabled());
  assert.equal(await page.evaluate(()=>window.ofeUsbSave(new Blob(['busy']),'busy.txt')),false);
  await page.clock.install();await page.clock.fastForward(121000);
  assert(await button('Download').isDisabled());assert.equal(state.token,71);assert(!calls.includes('/usb/release'));
  assert.deepEqual(await page.evaluate(()=>[window.fileFetches,window.fullFileObjects]),[0,0]);
  finishDownload();downloadGate=null;assert.equal(await download.failure(),null);assert.equal(fs.statSync(await download.path()).size,largeSize);
  await page.clock.resume();await page.evaluate(()=>document.dispatchEvent(new Event('visibilitychange')));await page.waitForFunction(()=>!document.querySelector('.usb-actions button').disabled);
  assert.equal(state.phase,'idle');assert(!calls.includes('/usb/release'));
  // A lost attachment request leaves Ready until the worker lease expires.
  await page.evaluate(()=>{HTMLAnchorElement.prototype.click=function(){};});
  for(const recovery of ['lease','disconnect','error']){
   await row('large.dat').click();await button('Download').click();await page.waitForFunction(()=>document.querySelector('.usb-progress').hidden);
   assert.equal(state.phase,'ready');assert(await button('Download').isDisabled());
   if(recovery==='disconnect'){
    state.mounted=false;await page.evaluate(()=>document.dispatchEvent(new Event('visibilitychange')));await page.waitForFunction(()=>document.querySelector('#usb-connection').textContent==='Detected, not mounted');state.mounted=true;
   }
   state.phase=recovery==='error'?'error':'idle';state.token=0;state.message='Attachment could not start';
   await page.evaluate(()=>document.dispatchEvent(new Event('visibilitychange')));await page.waitForFunction(()=>!document.querySelector('.usb-global button').disabled);
   if(recovery==='error'){assert.equal(await page.locator('#usb-status').textContent(),'Attachment could not start');assert.equal(await page.locator('#usb-status').getAttribute('data-error'),'true');}
   state.phase='idle';state.token=0;
  }
  assert(!calls.includes('/usb/release'));
  // Reload to remove the native-download memory guards before consumer-only reads.
  await mount('update','<input id="master_fw_file" type="file"><input id="module_fw_file" type="file">');
  await page.evaluate(()=>{window.firmwareChanges=[];for(const id of ['master_fw_file','module_fw_file'])document.getElementById(id).addEventListener('change',e=>window.firmwareChanges.push([id,e.target.files[0].size]));});
  await row('firmware.bin').click();await button('Select firmware').click();await page.waitForFunction(()=>window.firmwareChanges.length===1);
  await page.waitForFunction(()=>!document.querySelector('.usb-actions button').disabled);await page.locator('#usb-target').selectOption('module');await button('Select firmware').click();await page.waitForFunction(()=>window.firmwareChanges.length===2);
  assert.deepEqual(await page.evaluate(()=>window.firmwareChanges),[['master_fw_file',largeSize],['module_fw_file',largeSize]]);
  await page.waitForFunction(()=>!document.querySelector('.usb-actions button').disabled);
  // A delayed durable chunk acknowledgement must block the next request and progress.
  delete state.transfer_limit;chunkGate=new Promise(resolve=>ackChunk=resolve);
  await page.evaluate(n=>{const bytes=new Uint8Array(n);for(let i=0;i<n;i++)bytes[i]=(i*31+(i>>>8))&255;window.exportResult=null;void window.ofeUsbSave(new Blob([bytes]),'large-export.dat').then(r=>window.exportResult=r);},largeSize);
  const dialog=page.getByRole('dialog'),firstChunk=page.waitForRequest('**/usb/write/chunk?*');await dialog.getByRole('button',{name:'Save',exact:true}).click();
  await firstChunk;assert.equal(write.received,0);assert.equal(write.chunks,0);
  await page.waitForTimeout(250);assert.equal(calls.filter(p=>p==='/usb/write/chunk').length,1);assert.equal(activeChunks,1);
  assert.equal(await page.getByRole('progressbar').getAttribute('aria-valuenow'),'0');ackChunk();chunkGate=null;
  await page.waitForFunction(()=>window.exportResult===true,null,{timeout:60000});assert.equal(write.received,largeSize);
  assert.equal(write.chunks,129);assert.equal(write.bytes.at(-1).length,37);
  state.transfer_limit=maxSize;
  expectedWrite=payload.subarray(0,uploadSize);
  async function upload(name,bytes=expectedWrite){
   await page.waitForFunction(()=>!document.querySelector('.usb-global button').disabled);
   await button('Upload file').click();await dialog.locator('#usb-upload').setInputFiles({name,mimeType:'application/octet-stream',buffer:bytes});await dialog.getByRole('button',{name:'Upload',exact:true}).click();
   await page.waitForFunction(name=>document.querySelector('#usb-status').textContent.startsWith('Saved to drive: '+name+' \u00b7 Average: '),name,{timeout:60000});
   assert.equal(write.received,bytes.length);
  }
  const before64=calls.filter(p=>p==='/usb/write/chunk').length;await upload('large-upload.dat');
  const negotiatedRequests=calls.filter(p=>p==='/usb/write/chunk').length-before64;assert.equal(negotiatedRequests,128);
  delete state.upload_chunk_limit;expectedChunk=8192;
  await page.evaluate(()=>document.dispatchEvent(new Event('visibilitychange')));await page.waitForTimeout(100);
  const beforeFallback=calls.filter(p=>p==='/usb/write/chunk').length;await upload('legacy-upload.dat');
  const fallbackRequests=calls.filter(p=>p==='/usb/write/chunk').length-beforeFallback;assert.equal(fallbackRequests,1024);assert.equal(fallbackRequests,8*negotiatedRequests);
  console.log(`PASS: identical 8 MiB multipart uploads: ${negotiatedRequests} negotiated 65536-byte requests vs ${fallbackRequests} legacy 8192-byte requests (8x fewer HTTP chunk requests; not a device throughput measurement)`);
  // Invalid metadata must never produce unbounded, fractional or zero-size slices.
  expectedWrite=payload.subarray(0,65573);
  for(const [limit,chunk] of [[null,8192],[0,8192],[-1,8192],[1.5,8192],['65536',8192],[Number.MAX_SAFE_INTEGER+1,8192],[16384,16384],[Number.MAX_SAFE_INTEGER,65536]]){
   state.upload_chunk_limit=limit;expectedChunk=chunk;
   await page.evaluate(()=>document.dispatchEvent(new Event('visibilitychange')));await page.waitForTimeout(100);
   await upload('limit-'+String(limit)+'.dat');assert.equal(write.chunks,Math.ceil(expectedWrite.length/chunk));
  }
  state.upload_chunk_limit=65536;expectedChunk=65536;expectedWrite=payload.subarray(0,4);
  // A rejected begin, chunk or commit must never be retried, even for BUSY.
  for(const stage of ['/usb/write/begin','/usb/write/chunk','/usb/write/commit']){
   failWriteStage=stage;const before=calls.length;
   await page.waitForFunction(()=>!document.querySelector('.usb-global button').disabled);await button('Upload file').click();await dialog.locator('#usb-upload').setInputFiles({name:'failure.dat',mimeType:'application/octet-stream',buffer:expectedWrite});await dialog.getByRole('button',{name:'Upload',exact:true}).click();
   await page.waitForFunction(()=>document.querySelector('.usb-progress').hidden&&!document.querySelector('.usb-global button').disabled);
   const sent=calls.slice(before);assert.equal(sent.filter(p=>p===stage).length,1);assert.equal(sent.filter(p=>p==='/usb/write/begin').length,1);
   assert.equal(sent.filter(p=>p==='/usb/write/commit').length,stage==='/usb/write/commit'?1:0);
   assert.equal(sent.filter(p=>p==='/usb/release').length,stage==='/usb/write/begin'?0:1);assert.equal(await page.locator('#usb-status').getAttribute('data-error'),'true');
   assert((await page.locator('#usb-status').textContent()).includes('Write rejected without retry'));failWriteStage='';
  }
  // Check the signed VFS boundary without allocating a multi-gigabyte Blob.
  await page.evaluate(n=>{window.exportResult=null;void window.ofeUsbSave({size:n},'over-limit.dat').then(r=>window.exportResult=r);},maxSize+1);
  await dialog.getByRole('button',{name:'Save',exact:true}).click();assert((await dialog.locator('.usb-dialog-error').textContent()).includes('filesystem maximum'));await dialog.getByRole('button',{name:'Cancel',exact:true}).click();await page.waitForFunction(()=>window.exportResult===false);
  rejectBegin=true;await page.evaluate(n=>{window.exportResult=null;void window.ofeUsbSave({size:n},'at-limit.dat').then(r=>window.exportResult=r);},maxSize);await dialog.getByRole('button',{name:'Save',exact:true}).click();await page.waitForFunction(()=>window.exportResult===false);assert((await page.locator('#usb-status').textContent()).includes('boundary accepted'));rejectBegin=false;
  await mount('config','<input id="backup_json"><div id="backup_status"></div><button id="backup_import_btn" disabled></button>');await page.addScriptTag({content:backupParser});
  await row('backup.json').click();await button('Select backup').click();await page.waitForFunction(()=>!document.getElementById('backup_import_btn').disabled);assert.equal(await page.locator('#backup_json').inputValue().then(s=>s.length),largeSize);
  await page.waitForFunction(()=>!document.querySelector('.usb-actions button').disabled);invalidBackup=true;await button('Select backup').click();await page.waitForFunction(()=>document.getElementById('backup_status').textContent.includes('Backup ungültig'));assert(await page.locator('#backup_import_btn').isDisabled());invalidBackup=false;
  const c6Fields=['current','state','bar','catalog_state'].map(id=>`<div id="c6_${id}"></div>`).join('')+['download','cancel','install','catalog_check'].map(id=>`<button id="c6_${id}"></button>`).join('')+'<input id="c6_file" type="file"><input id="c6_recovery" type="checkbox"><input id="c6_legacy" type="checkbox">';
  await mount('update',c6Fields);await page.evaluate(()=>{window.OFE_C6={size:4,expected:0x020700,de:false,csrf:'test',catalog:''};window.OFE_C6_CATALOG={load:async()=>{throw Error('offline')}};});await page.addScriptTag({content:c6Ui});
  await page.waitForFunction(()=>!document.getElementById('c6_file').disabled);await row('firmware.bin').click();await page.locator('#usb-target').selectOption('c6');await button('Select firmware').click();await page.waitForFunction(()=>document.getElementById('c6_state').textContent==='Incorrect file size');assert(!calls.includes('/update/c6/begin'));
  await page.waitForFunction(()=>!document.querySelector('.usb-actions button').disabled);c6Lan=false;await page.evaluate(()=>document.dispatchEvent(new Event('visibilitychange')));await page.waitForFunction(()=>document.getElementById('c6_file').disabled);await page.locator('#usb-target').dispatchEvent('change');assert(await button('Select firmware').isDisabled());assert(await page.locator('#c6_install').isDisabled());
  assert.equal(maxActiveChunks,1);assert.deepEqual(errors,[]);assert.deepEqual(serverErrors,[]);await page.close();
  console.log('PASS: native streamed >6 MiB download without browser full-file objects or early release, blocked status past 120s and lost-start recovery, >8 MiB byte-equal upload/export with sequential durable negotiated/fallback chunks, safe metadata bounds, no write retries, dynamic/filesystem limits, large firmware/backup validation handoffs and C6 guards');
 }finally{finishDownload?.();ackChunk?.();await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;}).finally(()=>{server.closeAllConnections();server.close();});

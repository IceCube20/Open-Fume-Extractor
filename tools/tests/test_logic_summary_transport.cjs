const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const file=fs.readFileSync(path.join(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebStatus.inc.h'),'utf8');
const start=file.indexOf('async function loadLogicSummary('),end=file.indexOf('function renderRules(',start);
const code=file.slice(start,end),sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 for(const protocol of ['http:','https:']){
  let active=0,maximum=0,reads=0,failSlot=-1,renders=[];
  const context={location:{protocol},logicSummaryLast:0,logicSummaryCache:null,renderLogicSummary:defs=>renders.push(defs),
   fetch:async url=>{
    active++;maximum=Math.max(maximum,active);await sleep(5);active--;
    if(url==='/logic/list')return {ok:true,json:async()=>({active:3,items:Array.from({length:32},(_,slot)=>({slot,used:true,name:'slot '+slot}))})};
    const slot=Number(new URL(url,'https://test').searchParams.get('slot'));reads++;
    return {ok:slot!==failSlot,json:async()=>({schema:1,nodes:[],links:[]})};
   }};
  vm.createContext(context);vm.runInContext(code,context);
  await context.loadLogicSummary(true);
  assert.equal(reads,32);assert.equal(context.logicSummaryCache.length,32);
  assert.equal(maximum,protocol==='https:'?1:32);
  assert.equal(context.logicSummaryCache[3].selected,true);
  const before=reads;await context.loadLogicSummary();assert.equal(reads,before,'five-second summary cache retained');
  failSlot=7;await context.loadLogicSummary(true);assert.equal(context.logicSummaryCache.length,31);assert.equal(context.loadLogicSummary.busy,false);
  failSlot=-1;await context.loadLogicSummary(true);assert.equal(context.logicSummaryCache.length,32);
  const running=context.loadLogicSummary(true);await context.loadLogicSummary(true);await running;
  assert.equal(context.logicSummaryCache.length,32);assert.equal(context.loadLogicSummary.busy,false);
 }
 console.log('PASS: actual logic summary: all 32 definitions, HTTPS sequential / HTTP parallel, selected/names/cache preserved, overlapping refresh suppressed and failed-read recovery');
})().catch(error=>{console.error(error);process.exitCode=1});

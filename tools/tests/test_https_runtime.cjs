const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm'),assert=require('node:assert/strict');
const file=path.resolve(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebShell.inc.h');
const source=fs.readFileSync(file,'utf8');
const start=source.indexOf('function runtimeProfileHtml('),end=source.indexOf('</script>)JS',start);
assert(start>0&&end>start);
const context={};vm.createContext(context);vm.runInContext(source.slice(start,end),context);
const state={active:true,window_ms:1000,age_ms:10,tasks:[{id:'loop',core:1,cpu_pct:27},{id:'https',core:0,cpu_pct:8}],
 https:{requests:1234,connections:2,errors:0},phases:{}};
for(const de of [true,false]){
 const html=context.runtimeProfileHtml(state,de);
 assert(html.includes('HTTPS (Core 0): <strong>8%</strong>'));
 assert(html.includes('HTTPS: 1234 '+(de?'Anfragen':'requests')+' · 2 '+(de?'TLS-Verbindungen':'TLS connections')));
 assert(!context.runtimeProfileHtml({...state,https:undefined,tasks:[]},de).includes('HTTPS'));
 const hostile=context.runtimeProfileHtml({...state,https:{requests:'<img src=x>',connections:-1,errors:NaN}},de);
 assert(!hostile.includes('<img')&&hostile.includes('HTTPS: 0 '));
}
console.log('PASS: actual runtime UI: HTTPS Core 0 CPU, connection/request/error counters, DE/EN, HTTP-only view and hostile-number escaping');

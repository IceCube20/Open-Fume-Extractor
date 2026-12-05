const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const source=fs.readFileSync(path.join(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebStatus.inc.h'),'utf8');
const code=source.slice(source.indexOf('function resetReasonText('),source.indexOf('function ups('));
const context={};vm.createContext(context);vm.runInContext(code,context);
const text=context.resetReasonText;
assert.equal(text(null,true),'-');assert.equal(text({},false),'-');assert.equal(text({reset_reason:'4'},true),'-');
for(const de of [true,false]){
  for(const name of ['UNKNOWN','POWERON','EXTERNAL','SOFTWARE','PANIC','INT_WATCHDOG','TASK_WATCHDOG','WATCHDOG','DEEPSLEEP','BROWNOUT','SDIO','USB','JTAG','EFUSE','POWER_GLITCH','CPU_LOCKUP']){
    const label=text({reset_reason:4,reset_reason_name:name},de);
    assert.ok(label.endsWith(' (4)'));assert.ok(!label.startsWith('undefined'));
    if(name!=='UNKNOWN')assert.notEqual(label,text({reset_reason:4,reset_reason_name:'UNKNOWN'},de));
  }
}
assert.equal(text({reset_reason:97,reset_reason_name:'OTHER'},true),'Unbekannt (97)');
assert.equal(text({reset_reason:9,reset_reason_name:'BROWNOUT'},true),'Unterspannung (9)');
assert.equal(text({reset_reason:4,reset_reason_name:'PANIC'},false),'Exception / panic (4)');
assert.ok(source.includes("set('master_reset',resetReasonText(d,uiLang==='de'))"));
console.log('PASS: actual reset UI formatter, both languages, missing/old API and unknown reset causes');

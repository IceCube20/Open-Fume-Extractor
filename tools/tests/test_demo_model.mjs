import test from "node:test";
import assert from "node:assert/strict";
import {DemoModel,MAX_FILE_BYTES} from "../../demo/model.js";
import {displayMarkup} from "../../demo/display.js";
const setup=()=>{let time=100000;const model=new DemoModel(()=>time);return {model,advance:ms=>time+=ms};};
test("fixture is fictional and ready",()=>{const {model}=setup(),s=model.snapshot();assert.equal(s.modules.length,8);assert.equal(s.alarm_count,0);assert.equal(s.master_ip,"192.0.2.1");assert.equal(new Set(s.modules.map(m=>m.uid)).size,8);assert.equal(s.jbc_inputs_count,2);});
test("Work, afterrun and expiry share one state",()=>{const {model,advance}=setup();model.work=true;assert.equal(model.snapshot().output_power,800);model.work=false;assert.equal(model.snapshot().afterrun_remaining_s,10);assert.equal(model.snapshot().output_power,300);advance(11000);assert.equal(model.snapshot().output_power,0);});
test("continuous overrides idle Work",()=>{const {model}=setup();model.settings.continuous=true;assert.equal(model.snapshot().output_power,800);});
test("actual web form names and level order match firmware UI",()=>{const {model}=setup();model.request("/jbc/settings","POST",{suction:"0",select:"44",continuous:"1",delay_work:"4"});assert.equal(model.settings.power,44);assert.equal(model.snapshot().output_power,1000);model.request("/jbc/settings","POST",{suction:"2"});assert.equal(model.snapshot().output_power,300);model.request("/jbc/settings","POST",{suction:"3"});assert.equal(model.snapshot().output_power,440);});
test("individual output endpoint affects the matching module",()=>{const {model}=setup();assert.equal(model.request("/output/module?addr=32&power=55&enable=1","POST").status,200);assert.equal(model.snapshot().modules.find(m=>m.addr===32).output_power,550);assert.equal(model.snapshot().output_power,0);});
test("no main input produces a warning",()=>{const {model}=setup();model.main.type=0;assert.equal(model.snapshot().warning_count,1);model.work=true;assert.equal(model.snapshot().output_power,0);});
test("fault suppresses output",()=>{const {model}=setup();model.scenarioSet("fault");model.work=true;const s=model.snapshot();assert.equal(s.output_power,0);assert.equal(s.error_count,1);});
test("optional disconnection can be muted",()=>{const {model}=setup();model.scenarioSet("local");assert.equal(model.snapshot().warning_count,1);const m=model.modules.find(m=>m.addr===48);m.connection_warnings_enabled=false;assert.equal(model.snapshot().alarm_count,0);assert.equal(m.weller_connected,false);});
test("required disconnected output remains an error",()=>{const {model}=setup();model.scenarioSet("local");model.main.output=48;model.modules.find(m=>m.addr===48).connection_warnings_enabled=false;assert.equal(model.snapshot().error_count,1);});
test("offline known node remains an error",()=>{const {model}=setup();model.scenarioSet("offline");model.modules.find(m=>m.addr===48).connection_warnings_enabled=false;assert.equal(model.snapshot().error_count,1);});
test("full alarm scenario exceeds the old six rows",()=>{const {model}=setup();model.scenarioSet("alarms");assert(model.snapshot().alarm_count>6);});
test("outputs synchronize virtual entities",()=>{const {model}=setup();model.setOutput(1,true,33);const m=model.modules.find(m=>m.addr===33);assert.equal(m.io_output_mask,2);assert.equal(m.universal_entities.find(e=>e.id===41).value_bool,true);});
test("request API mutates only supported operations",()=>{const {model}=setup();assert.equal(model.request("/unimplemented","POST").status,501);assert.equal(model.request("http://192.168.255.254/state").status,403);assert.equal(model.request("/module/label","GET").status,501);});
test("graph limit failure preserves stored graph",()=>{const {model}=setup();const old=JSON.stringify(model.graphs[0]);const result=model.request("/logic/json/save?slot=0","POST",{},JSON.stringify({nodes:Array.from({length:65},()=>({id:"a",type:"input"})),links:[]}));assert.equal(result.status,400);assert.equal(JSON.stringify(model.graphs[0]),old);});
test("graph save has no executable JS path",()=>{const {model}=setup();const graph={schema:1,name:"Draft",nodes:[],links:[],enabled:false};assert.equal(model.request("/logic/json/save?slot=1","POST",{},JSON.stringify(graph)).status,200);assert.equal(model.graphs[1].name,"Draft");});
test("virtual drives remain separate",()=>{const {model}=setup();model.addFile("hello.txt","Hello");model.selectDrive("sd");assert(!model.files.some(f=>f.path==="hello.txt"));model.selectDrive("usb");assert(model.files.some(f=>f.path==="hello.txt"));});
test("file bounds and traversal are rejected",()=>{const {model}=setup();assert.throws(()=>model.addFile("../bad","bad"));assert.throws(()=>model.addFile("large","a".repeat(MAX_FILE_BYTES+1)));model.addFile("valid.txt","Hi");assert.throws(()=>model.addFile("valid.txt","Replace"));});
test("locate and display orientation are local",()=>{const {model}=setup(),m=model.modules.find(m=>m.type===6);assert.equal(model.request("/module/locate","POST",{uid:m.uid,enabled:"1"}).status,200);assert(m.locate_active);assert.equal(model.request("/display/set","POST",{addr:m.addr,rotation:"180"}).status,200);assert.equal(m.display_rotation,180);});
test("scan request has a bounded completion state",()=>{const {model,advance}=setup();const r=model.request("/scan","POST");assert.equal(r.json.scan_id,1);assert.equal(model.snapshot().bus_scan_completed_id,0);advance(1600);assert.equal(model.snapshot().bus_scan_completed_id,1);});
test("reset clears uploaded files, graphs and fault scenario",()=>{const {model}=setup();model.addFile("private.txt","local");model.scenarioSet("fault");model.reset();assert.equal(model.snapshot().alarm_count,0);assert(!model.files.some(f=>f.path==="private.txt"));});
test("original config form writes update the shared model",()=>{
 const {model}=setup();assert.equal(model.request("/config/leds","POST",{status_led_enabled_value:"0",status_led_brightness:"65"}).status,200);
 assert.equal(model.settings.leds,false);assert.equal(model.settings.brightness,65);
 assert.equal(model.request("/config/power-save","POST",{module_power_save_enabled_value:"1",module_power_save_idle_min:"3"}).json.ok,true);
 assert.equal(model.request("/diagnostics/state").json.power_save_idle_min,3);
 assert.equal(model.request("/config/wifi-scan","POST").json.status,"complete");
});
test("diagnostics keep all eight module identities without contacting hardware",()=>{
 const {model}=setup(),s=model.request("/diagnostics/state?view=local").json;
 assert.equal(s.modules.length,8);assert.equal(s.view,"local");assert.equal(s.ofe_crc_errors,0);
 assert.equal(model.request("/diagnostics/control","POST",{action:"start",addr:"0x11"}).json.ok,true);
 assert.equal(model.request("/diagnostics/state").json.target_addr,17);
});
test("all firmware writes and external download attempts are denied",()=>{
 const {model}=setup();for(const path of ["/update/master/begin","/update/master/chunk","/update/c6/begin","/update/module/end"]){assert.equal(model.request(path,"POST").status,403);}
 assert.equal(model.request("https://espressif.github.io/arduino-esp32/hosted/esp32c6-v2.13.1.bin").status,403);
 assert.equal(model.update,null);
});
test("native USB operations preserve drive context and folder contents",()=>{
 const {model}=setup(),ctx=()=>{const s=model.request("/usb/status").json;return {drive:s.drive,drive_instance:s.drive_instance,generation:s.generation};};
 let r=model.request("/usb/manage","POST",{...ctx(),action:"mkdir",directory:0,name:"Created"});assert.equal(r.status,200);
 const dir=model.request("/usb/status").json.directories.find(d=>d.path==="Created");
 model.addFile("Created/example.txt","Hello");
 r=model.request("/usb/manage","POST",{...ctx(),action:"move_dir",index:dir.index,directory:0,name:"Renamed"});assert.equal(r.status,200);
 assert(model.files.some(f=>f.path==="Renamed/example.txt"));
 assert.equal(model.request("/usb/manage","POST",{...ctx(),action:"rmdir",index:dir.index}).status,400);
 assert.equal(model.request("/usb/manage","POST",{drive:0,drive_instance:1,generation:0,action:"mkdir",directory:0,name:"Stale"}).status,400);
});
test("native uploads preserve UTF-8 across chunks and reject binary firmware",()=>{
 const {model}=setup(),s=model.request("/usb/status").json,context={drive:s.drive,drive_instance:s.drive_instance,generation:s.generation};
 assert.equal(model.request("/usb/write/begin","POST",{...context,directory:0,name:"firmware.bin",size:1}).status,400);
 const data=new TextEncoder().encode("Grüße"),r=model.request("/usb/write/begin","POST",{...context,directory:0,name:"hello.txt",size:data.length});assert.equal(r.status,200);
 const token=r.json.token;
 assert.equal(model.request("/usb/write/chunk","POST",{token,offset:0,chunk_bytes:[...data.slice(0,3)]}).status,200);
 assert.equal(model.request("/usb/write/chunk","POST",{token,offset:3,chunk_bytes:[...data.slice(3)]}).status,200);
 assert.equal(model.request("/usb/write/commit","POST",{token}).status,200);
 assert.equal(model.files.find(f=>f.path==="hello.txt").text,"Grüße");
});
test("native backup import accepts only the demo's bounded schema",()=>{
 const {model}=setup(),backup=model.exportSettings();backup.settings.power=66;
 assert.equal(model.request("/config/import","POST",{},JSON.stringify(backup)).status,200);assert.equal(model.settings.power,66);
 backup.demo=false;assert.equal(model.request("/config/import","POST",{},JSON.stringify(backup)).status,400);
});
test("display uses current compact modules, main-output ordering and system controls",()=>{
 const {model}=setup();let html=displayMarkup(model,"home",null);
 assert(html.indexOf('data-lcd-open="33"')<html.indexOf('data-lcd-open="32"'));
 assert(html.includes('lcd-alarm-center'));assert(html.includes('afterrun-enabled'));
 html=displayMarkup(model,"modules",null);assert.equal((html.match(/class="lcd-module-row/g)||[]).length,8);
 assert(!html.includes("Lokalisieren"));
 html=displayMarkup(model,"system",null);for(const field of ["screensaver","backlightMode","backlightDelay","rotation","theme","language"])assert(html.includes('data-lcd-field="'+field+'"'));
});

// Browser-only model. No network, serial, Bluetooth or firmware-writing APIs.
import {nativeRequest, nativeDefaults} from "./native-api.js";
const copy = value => structuredClone(value);
const clamp = (value, min, max) => Math.min(max, Math.max(min, Number(value) || 0));
const address = value => Number(value) || 0;
const hex = value => "0x" + Number(value).toString(16).toUpperCase();
export const SCENARIOS = ["ready", "work", "filter", "fault", "local", "offline", "alarms", "eco"];
export const MAX_FILE_BYTES = 1024 * 1024;
const versions = {1:"1.1.77RC",9:"1.1.93RC",2:"1.1.87RC",3:"1.1.83RC",5:"1.1.91RC",6:"1.0.51RC",7:"1.0.87beta",8:"1.0.74beta"};
function fixture() {
  const specs = [[16,1,"JBC FAE Bus DDE",1],[17,9,"JBC USB DDE",65537],
    [32,2,"Fan/IO",81956],[33,3,"Fan/IO Pro",82212],
    [48,5,"Weller Zero Smog",16420],[64,6,"Display P4 800x480",1024],
    [80,7,"Universal RS232",65536],[96,8,"Modbus RTU",65536]];
  return specs.map(([addr,type,label,caps],index) => {
    const fan = type === 2 || type === 3;
    const profile = fan ? "schema=1\nfan_enabled=1\nfan_output_mode=2\nfan_enable_pin=18\nfan_pwm_pin=19\nfan_tacho_pin=21\nfan_pwm_freq=1000\nfan_tacho_ppr=2\nfan_min_rpm=600\nentities:\n40 switch out1 rw source=profile access=rw role=output_enable en=Light de=Licht gpio=22 idx=0 value_on=1 value_off=0\n41 switch out2 rw source=profile access=rw role=output_enable en=Valve de=Ventil gpio=23 idx=1 value_on=1 value_off=0\n" :
      (type === 7 || type === 8) ? "schema=1\nbaud=9600\nframe=8N1\nentities:\n20 sensor temperature ro en=Temperature de=Temperatur unit=C\n21 switch enable rw en=Enable de=Freigabe\n" : "";
    return {addr,type,label,name:label,type_name:label,uid:(index+16).toString(16).padStart(16,"0").toUpperCase(),
      caps,online:true,role_input:type===1||type===9,role_output:fan||type===5,output_enabled:fan||type===5,
      module_fw:versions[type],telemetry_valid:true,module_cpu_load_pct:8+index,module_heap_free:fan?161792:134144,
      module_loop_max_ms:3,module_uptime_s:7200,comm_quality:0,comm_quality_text:"RS485 OK",
      offline_events:0,misses:0,miss_total:0,timeouts:0,locate_supported:true,locate_active:false,
      connection_warnings_supported:[1,9,5,7,8].includes(type),connection_warnings_enabled:true,
      jbc_link_flags:1,station_addr:24,station_type:"DDE",jbc_work_mask:0,jbc_stand_mask:3,
      jbc_usb_connected:type===9,jbc_usb_station:"DDE",jbc_usb_station_name:"DEMO DDE",jbc_usb_port_count:2,
      jbc_usb_ports:[],weller_connected:true,weller_uart_age_sec:0,weller_light:false,
      output_fault_mask:0,io_fault_mask:0,output_power:0,output_rpm:0,manual_enabled:false,manual_power_pct:30,io_input_mask:0,io_output_mask:0,weller_speed_percent:30,
      io_in1_alias:"Taster",io_in2_alias:"Freigabe",io_out1_alias:"Licht",io_out2_alias:"Ventil",
      fanio_filter_runtime_valid:fan,fanio_filter_mode:type===3?2:1,fanio_filter_flags:0,
      fanio_filter_remaining_s:864000,fanio_filter_runtime_s:36000,fanio_filter_lifetime_s:900000,
      fanio_filter_cal_quality:3,fanio_filter_pressure:18,fanio_filter_fill_pct:12,
      weller_filter_runtime_s:24000,weller_filter_lifetime_s:900000,weller_filter_remaining_s:876000,
      universal_descriptor:profile,universal_descriptor_valid:!!profile,universal_descriptor_crc:addr,
      universal_entities:fan?[{id:40,value_bool:false,value:"0"},{id:41,value_bool:false,value:"0"}]:
        [{id:20,value:"23.4",value_float:23.4},{id:21,value:"0",value_bool:false}],
      display_rotation:0,display_brightness:80,display_language:"de",display_theme:"dark",
      display_transport:"wifi",display_wifi_rssi:-54,display_backlight_on:true};
  });
}
function initialGraph() {
  return {schema:1,name:"Werkbank / Workbench",enabled:false,slot:0,
    nodes:[{id:"in",type:"input",x:60,y:70,name:"Taster",signal:"manual",inputMode:"switch",value:false},
      {id:"ton",type:"ton",x:330,y:70,name:"TON",delay:1000},
      {id:"out",type:"output",x:610,y:70,name:"Licht",signal:"uni:32:switch:40"}],
    links:[{from:"in",to:"ton",port:0},{from:"ton",to:"out",port:0}]};
}
export class DemoModel {
  constructor(now=()=>Date.now()) { this.now=now; this.reset(); }
  reset() {
    this.started=this.now(); this.scenario="ready"; this.modules=fixture(); this.lang="de";
    this.settings={power:80,level:3,afterrun:10,afterrunPower:30,continuous:false,leds:true,brightness:50,eco:true};
    this.main={type:1,addr:0,bit:0,output:33}; this.rules=[]; this.graphs={0:initialGraph()}; this.activeSlot=0;
    this.work=false; this.lastDemand=false; this.afterrunUntil=0; this.scanId=0; this.scanUntil=0;
    this.update=null; this.network="ethernet"; this.drive="usb"; this.files=[
      {path:"OFE/readme.txt",text:"Open Fume Extractor browser demo. No real device data.\n"},
      {path:"OFE/Backups/demo-config.json",text:JSON.stringify({demo:true,main:this.main},null,2)},
      {path:"Profiles/example.ofeprofile",text:"schema=1\nbaud=9600\nframe=8N1\nentities:\n"}];
    this.folders=["OFE","OFE/Backups","Profiles","Firmware"];
    this.volumes={};
    this.native=nativeDefaults();
  }
  scenarioSet(name) {
    if(!SCENARIOS.includes(name))throw Error("Unknown demo scenario");
    this.scenario=name; this.work=name==="work"; this.afterrunUntil=0; this.lastDemand=this.work;
    for(const m of this.modules){m.online=true;m.output_fault_mask=0;m.io_fault_mask=0;m.fanio_filter_flags=0;m.jbc_link_flags=1;m.weller_connected=true;}
    if(name==="filter")this.modules.find(m=>m.addr===33).output_fault_mask=2;
    if(name==="fault")this.modules.find(m=>m.addr===33).output_fault_mask=0x100;
    if(name==="offline")this.modules.find(m=>m.addr===48).online=false;
    if(name==="local")this.modules.find(m=>m.addr===48).weller_connected=false;
    if(name==="alarms")for(const m of this.modules)if(m.type!==6)m.online=false;
    this.settings.continuous=false;
  }
  mainOutput() {return this.modules.find(m=>m.addr===this.main.output);}
  snapshot() {
    const now=this.now(), seconds=Math.floor((now-this.started)/1000);
    const inputAvailable=this.main.type!==0 && this.modules.some(m=>m.online&&(this.main.addr?m.addr===this.main.addr:[1,9].includes(m.type)));
    const demand=(this.work&&inputAvailable)||this.settings.continuous;
    if(!demand&&this.lastDemand)this.afterrunUntil=now+this.settings.afterrun*1000;
    if(demand)this.afterrunUntil=0;
    this.lastDemand=demand;
    const afterrun=!demand&&now<this.afterrunUntil;
    const main=this.mainOutput(), outputReady=!!main?.online&&!main.output_fault_mask&&!(main.type===5&&!main.weller_connected);
    const power=outputReady?(demand?([100,60,30,this.settings.power][this.settings.level]??this.settings.power):afterrun?this.settings.afterrunPower:0):0;
    const alarms=[];
    const alarm=(title,detail,critical)=>alarms.push({title,detail,critical});
    const de=this.lang==="de";
    if(!inputAvailable)alarm(de?"Haupteingang Absaugung":"Main extractor input",de?"Kein Haupteingang Absaugung gewählt":"No main extractor input selected",false);
    if(!this.main.output)alarm(de?"Hauptausgang Absaugung":"Main extractor output",de?"Kein Hauptausgang Absaugung gewählt":"No main extractor output selected",false);
    for(const m of this.modules){
      m.jbc_work_mask=this.work?1:0;m.jbc_stand_mask=this.work?2:3;
      m.module_uptime_s=7200+seconds;
      const localPower=m.addr===this.main.output?power:m.online&&!m.output_fault_mask&&m.manual_enabled&&!(m.type===5&&!m.weller_connected)?m.manual_power_pct:0;
      const active=localPower>0;
      m.output_power=localPower*10;m.output_rpm=active?Math.round(600+localPower*24):0;
      m.output_feedback_enabled=active;
      if(m.type===5)m.weller_uart_age_sec=m.weller_connected?0:30;
      const local=m.type===5&&!m.weller_connected;
      const required=m.addr===this.main.output;
      m.alarm_warning=!!(m.output_fault_mask&2)||(local&&!required&&m.connection_warnings_enabled);
      m.alarm_error=!m.online||!!(m.output_fault_mask&~2)||(local&&required);
      m.fanio_filter_flags=m.output_fault_mask&2?1:0;
      m.module_warning=m.alarm_warning;m.module_error=m.alarm_error;
      if(!m.online)alarm(m.label,de?"Modul offline":"Module offline",true);
      else if(m.output_fault_mask&~2)alarm(m.label,de?"Drehzahlsignal fehlt":"Tachometer signal missing",true);
      else if(m.output_fault_mask&2)alarm(m.label,de?"Filter bald wechseln":"Filter change soon",false);
      else if(local&&(required||m.connection_warnings_enabled))alarm(m.label,de?"Weller-Verbindung getrennt":"Weller link disconnected",required);
    }
    const rpm=main?.output_rpm||0, eco=this.scenario==="eco"&&!demand&&!afterrun;
    const copyModules=copy(this.modules);
    const state={
      uptime_ms:now-this.started,uptime_s:seconds,master_uid:"0000000000000001",master_serial_number:"0000000000000001",
      master_fw:"2.2.1RC",master_model:"MCU-P4",master_dev:false,modules:copyModules,modules_count:copyModules.length,
      datetime:new Date(now).toLocaleString("sv-SE"),heap_free:321536,heap_min_free:260096,heap_largest:204800,
      psram_free:30408704,cpu_load_pct:Math.round(12+3*Math.sin(seconds/4)),cpu_core_load_pct:[5,23],
      loop_max_ms:12,scheduler_max_ms:8,command_max_ms:2,ota_max_ms:1,logic_max_ms:1,
      reset_reason:3,reset_reason_text:"Demo",network_transport:this.network,ethernet_connected:this.network==="ethernet",
      ethernet_speed_mbps:100,ethernet_link:true,network_ip:"192.0.2.1",ip:"192.0.2.1",ethernet_ip:"192.0.2.1",
      wifi_ip:"192.0.2.2",master_ip:"192.0.2.1",wifi_rssi:-54,wifi_ssid:"OFE Demo",hostname:"ofe-demo.invalid",
      lan_link:true,lan_activity_counter:seconds*27,lan_rx_packets:seconds*21,lan_tx_packets:seconds*6,
      level:this.settings.level,power:this.settings.power,afterrun_s:this.settings.afterrun,
      afterrun_power:this.settings.afterrunPower*10,afterrun_power_percent:this.settings.afterrunPower,afterrun_power_enabled:true,output_addr:this.main.output,active_output_addr:this.main.output,preferred_output_addr:this.main.output,
      output_power:power*10,requested_power:power,output_rpm:rpm,output_enabled:power>0,output_active:power>0,
      output_module:{valid:!!main,online:!!main?.online,enabled:power>0,power:power*10,rpm,fault_mask:main?.output_fault_mask||0},
      main_input_source_type:this.main.type,main_input_source_addr:this.main.addr,main_input_source_bit:this.main.bit,
      input_rules:copy(this.rules),jbc_present:true,jbc_inputs_count:this.modules.filter(m=>m.online&&[1,9].includes(m.type)).length,work:this.work,work_mask:this.work?1:0,afterrun_ms:afterrun?this.afterrunUntil-now:0,afterrun_remaining_s:afterrun?Math.ceil((this.afterrunUntil-now)/1000):0,
      jbc:{suction_level:this.settings.level,select_flow:this.settings.power*10,delay_work_sec:this.settings.afterrun,
        delay_stand_sec:5,stand_intakes:true,continuous:this.settings.continuous,work:this.work,work_mask:this.work?1:0,
        afterrun:afterrun,afterrun_remaining_sec:afterrun?Math.ceil((this.afterrunUntil-now)/1000):0,error:main?.output_fault_mask||0},
      power_save_enabled:this.settings.eco,power_save_active:eco,power_save_delay_min:1,led_enabled:this.settings.leds,
      led_brightness:this.settings.brightness,alarm_count:alarms.length,alarms_count:alarms.length,alarm_items:alarms,
      alarms:alarms.map(a=>a.title+": "+a.detail),alarm_text:alarms.map(a=>a.title+": "+a.detail).join("; ")||"OK",
      alarm_critical:alarms.some(a=>a.critical),warning_count:alarms.filter(a=>!a.critical).length,error_count:alarms.filter(a=>a.critical).length,
      bus_scan_completed_id:now<this.scanUntil?Math.max(0,this.scanId-1):this.scanId,
      scan_status:{id:this.scanId,scan_id:this.scanId,state:now<this.scanUntil?"running":"done",phase:now<this.scanUntil?"running":"done",requested_ms:0,completed_ms:now<this.scanUntil?0:now-this.started,count:this.modules.length},
      usb_detected:true,usb_mounted:true,usb_drives_count:2,usb_available:true,display_wifi_active:true
    };
    return state;
  }
  leds() {
    const s=this.snapshot();
    return {enabled:this.settings.leds,brightness:this.settings.brightness,uptime_ms:s.uptime_ms,master_ofe:1,
      master_evt:s.error_count?13:s.warning_count?12:s.output_active?9:6,master_eco:s.power_save_active,
      lan_link:true,lan_rx_packets:s.lan_rx_packets,lan_tx_packets:s.lan_tx_packets,
      modules:this.modules.map(m=>({addr:m.addr,valid:true,online:m.online,eco:s.power_save_active,ofe:m.online?1:3,
        evt:m.locate_active?14:m.alarm_error?13:m.alarm_warning?12:s.output_active&&m.addr===this.main.output?9:6}))};
  }
  setOutput(bit,value,addr=32) {const m=this.modules.find(m=>m.addr===Number(addr));if(!m?.online)throw Error("Module offline");m.io_output_mask=value?(m.io_output_mask|(1<<bit)):(m.io_output_mask&~(1<<bit));const e=m.universal_entities.find(e=>e.id===40+bit);if(e){e.value_bool=!!value;e.value=value?"1":"0";}}
  graphList() {return {active:this.activeSlot,max_definitions:32,max_nodes:64,max_links:128,max_outputs:32,max_json_bytes:24000,
    items:Object.entries(this.graphs).map(([slot,g])=>({slot:Number(slot),used:true,name:g.name,enabled:g.enabled,nodes:g.nodes.length,links:g.links.length}))};}
  exportSettings() {return {schema:1,product:"Open Fume Extractor",demo:true,settings:copy(this.settings),main:copy(this.main),master:{led_enabled:this.settings.leds},network:copy(this.native.network)};}
  selectDrive(drive){
    if(!["usb","sd"].includes(drive))throw Error("Unknown virtual drive");
    this.volumes[this.drive]={files:this.files,folders:this.folders};
    const selected=this.volumes[drive]||{files:[],folders:["OFE"]};
    this.drive=drive;this.files=selected.files;this.folders=selected.folders;
  }
  addFile(path,text) {
    if(typeof text!=="string"||new TextEncoder().encode(text).length>MAX_FILE_BYTES)throw Error("Demo file limit: 1 MiB");
    if(!path||path.length>200||path.split("/").some(part=>!part||part==="."||part==="..")||/[\\<>:"|?*\x00-\x1f]/.test(path))throw Error("Invalid demo path");
    if(this.files.some(f=>f.path===path))throw Error("File already exists");
    if(this.files.length>=32)throw Error("Demo file limit: 32 files");
    this.files.push({path,text});
  }
  request(path,method="GET",fields={},raw="") {
    const u=new URL(path,"https://demo.invalid");
    if(u.origin!=="https://demo.invalid")return {status:403,body:"External requests are blocked"};
    const p=u.pathname, args=Object.fromEntries(u.searchParams);Object.assign(args,fields);
    const ok=(body="OK")=>({status:200,body}),json=body=>({status:200,json:body});
    const m=this.modules.find(x=>args.uid?x.uid===args.uid:x.addr===address(args.addr));
    try {
      const native=nativeRequest(this,p,args,method,raw);if(native)return native;
      if(p==="/state")return json(this.snapshot());
      if(p==="/led_state")return json(this.leds());
      if(p==="/display-link/ble")return json({active:false,connected:false,available:false,busy:false,demo:true,network_transport:this.network,network_ip:"192.0.2.1",wifi_enabled:this.network==="wifi",usb_detected:true,usb_mounted:this.native.mounted});
      if(p==="/descriptors")return json({modules:copy(this.modules)});
      if(p==="/language/set"){this.lang=args.lang==="en"?"en":"de";return ok();}
      if(p==="/developer/mode")return {status:403,body:"Developer mode is unavailable in the public demo"};
      if(p==="/module/label"&&method==="POST"){if(!m)throw Error("Unknown module");m.label=String(args.label||"").slice(0,40);return ok();}
      if(p==="/module/locate"&&method==="POST"){if(!m?.online)throw Error("Module offline");m.locate_active=args.enabled==="1";return ok();}
      if(p==="/module/connection_warnings"&&method==="POST"){if(!m?.online)throw Error("Module offline");m.connection_warnings_enabled=args.enabled==="1";return ok();}
      if(p==="/module/io_alias"&&method==="POST"){if(!m)throw Error("Unknown module");const key=String(args.key||"");if(!["in1","in2","out1","out2"].includes(key))throw Error("Unknown alias");m["io_"+key+"_alias"]=String(args.alias||"").slice(0,32);return ok();}
      if(p==="/module/reboot"&&method==="POST"){if(!m)throw Error("Unknown module");m.module_uptime_s=0;return ok();}
      if(p==="/restart"&&method==="POST"){this.started=this.now();return ok();}
      if(p==="/scan"&&method==="POST"){this.scanId++;this.scanUntil=this.now()+1500;return json({ok:true,scan_id:this.scanId});}
      if(p==="/routing/main"&&method==="POST"){this.main.type=address(args.st);this.main.addr=address(args.sa);this.main.bit=address(args.sb);return ok();}
      if(p==="/output/select"&&method==="POST"){const n=address(args.addr);if(n&&!this.modules.some(x=>x.addr===n&&x.role_output))throw Error("Invalid output");this.main.output=n;return ok();}
      if(p==="/jbc/settings"&&method==="POST"){
        for(const [key,value] of Object.entries(args)){
          if(["suction_level","suction"].includes(key))this.settings.level=clamp(value,0,3);
          if(["power","select_flow","custom_power","select"].includes(key))this.settings.power=clamp(Number(value)>100?Number(value)/10:value,0,100);
          if(key==="afterrun_power")this.settings.afterrunPower=clamp(value,0,100);
          if(["delay_work_sec","delay_work","afterrun"].includes(key))this.settings.afterrun=clamp(value,0,3600);
          if(key==="continuous")this.settings.continuous=value==="1"||value==="on"||value==="true";
        }return ok();
      }
      if(p==="/output/module"&&method==="POST"){
        if(!m?.online||!m.role_output)throw Error("Output module offline");
        const pct=clamp(args.power,0,100),enable=args.enable===undefined?m.manual_enabled:args.enable==="1";
        m.manual_power_pct=pct;m.manual_enabled=enable;
        if(m.addr===this.main.output){this.settings.level=3;this.settings.power=pct;this.settings.continuous=enable;}
        return ok();
      }
      if(p==="/io/set"&&method==="POST"){
        const bit=clamp(args.bit??args.out??args.output,0,1),enabled=args.value==="1"||args.enabled==="1";
        this.setOutput(bit,enabled,args.addr);
        if(m?.type===5&&bit===0){m.manual_enabled=enabled;m.manual_power_pct=m.weller_speed_percent;if(m.addr===this.main.output)this.settings.continuous=enabled;}
        return ok();
      }
      if(p==="/display/set"&&method==="POST"){
        if(!m||m.type!==6)throw Error("Unknown display");
        if(args.rotation!==undefined)m.display_rotation=Number(args.rotation)===180?180:0;
        if(args.brightness!==undefined)m.display_brightness=clamp(args.brightness,5,100);
        if(args.theme!==undefined)m.display_theme=["light","dark","auto"].includes(args.theme)?args.theme:"dark";
        if(args.language!==undefined)m.display_language=args.language==="en"?"en":"de";
        return ok();
      }
      if(p==="/weller/set"&&method==="POST"){if(!m)throw Error("Unknown module");if(args.light!==undefined)m.weller_light=args.light==="1";if(args.speed!==undefined){m.weller_speed_percent=clamp(args.speed,30,100);m.manual_power_pct=m.weller_speed_percent;}if(args.filter_reset!==undefined)m.weller_filter_runtime_s=0;return ok();}
      if(p==="/universal/profile/read")return ok(m?.universal_descriptor||"");
      if(p==="/universal/entity"&&method==="POST"){
        if(!m?.online)throw Error("Module offline");
        const e=m.universal_entities.find(x=>x.id===Number(args.id));if(!e)throw Error("Unknown entity");
        e.value=String(args.value||"0");e.value_bool=e.value==="1";
        if(m.type===2||m.type===3)this.setOutput(Number(args.id)===41?1:0,e.value_bool,m.addr);
        return ok();
      }
      if(p==="/logic/list")return json(this.graphList());
      if(p==="/logic/json")return this.graphs[address(args.slot)]?json(copy(this.graphs[address(args.slot)])):{status:404,body:"No definition"};
      if(p==="/logic/select"&&method==="POST"){this.activeSlot=clamp(args.slot,0,31);return ok();}
      if(p==="/logic/new"&&method==="POST"){let slot=0;while(this.graphs[slot]&&slot<32)slot++;if(slot===32)throw Error("All slots are used");this.graphs[slot]={schema:1,name:String(args.name||"Demo").slice(0,64),enabled:false,slot,nodes:[],links:[]};this.activeSlot=slot;return json({ok:true,slot});}
      if(p==="/logic/delete"&&method==="POST"){delete this.graphs[address(args.slot)];return ok();}
      if(p==="/logic/json/save"&&method==="POST"){
        if(new TextEncoder().encode(raw).length>24000)throw Error("Graph too large");
        const g=JSON.parse(raw);
        if(!Array.isArray(g.nodes)||!Array.isArray(g.links)||g.nodes.length>64||g.links.length>128)throw Error("Graph limits exceeded");
        if(!g.nodes.every(n=>n&&typeof n.id==="string"&&typeof n.type==="string"))throw Error("Invalid node");
        this.graphs[clamp(args.slot,0,31)]=copy(g);return ok();
      }
      if(p==="/logic/runtime")return json({valid:false,enabled:false,nodes:[],outputs:[],demo:true});
      if(p==="/config/export")return json(this.exportSettings());
      return {status:501,body:this.lang==="de"?"Diese Hardwarefunktion wird in der Browser-Demo nicht ausgeführt.":"This hardware function is not executed in the browser demo."};
    }catch(error){return {status:400,body:error.message};}
  }
}

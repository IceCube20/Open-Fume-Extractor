// In-memory adapters for the original MCU page renderers. No device I/O.
export const nativeDefaults=()=>({generation:1,operation:0,token:0,transfer:null,phase:"idle",mounted:true,
  tracing:false,target:0,ecoMinutes:1,audio:{state:2,enabled:false,volume:20,startup:1,warning:2,error:3,critical:4},
  network:{},mqtt:{},login:{}});
const bytes=text=>new TextEncoder().encode(text).length;
const leaf=name=>typeof name==="string"&&/^[^\\/<>:"|?*\x00-\x1f]{1,90}$/.test(name)&&!name.includes("..");
export function nativeRequest(model,path,args,method,raw){
  const n=model.native,ok=(body="OK")=>({status:200,body}),json=value=>({status:200,json:value});
  const folders=()=>["",...model.folders].map((path,index)=>({path,index}));
  const files=()=>model.files.map((file,index)=>({index,path:file.path,name:file.path.split("/").pop(),size:bytes(file.text)}));
  const drive=()=>model.drive==="sd"?1:0;
  const context=()=>{
    if(Number(args.drive)!==drive()||Number(args.drive_instance)!==drive()+1||Number(args.generation)!==n.generation)throw Error("Drive or file list changed. Select again.");
  };
  const state=()=>({detected:true,mounted:n.mounted,phase:n.phase,message:"",drive:drive(),drive_instance:drive()+1,
    generation:n.generation,token:n.token,transfer_limit:1048576,upload_chunk_limit:65536,files:files(),directories:folders(),
    completed_operation:n.operation,result:"OK",developer_mode:false,
    drives:["usb","sd"].map((kind,index)=>({index,instance:index+1,kind,connected:true,mounted:n.mounted&&index===drive(),
      selected:index===drive(),volume_name:kind==="sd"?"OFE DEMO SD":"OFE DEMO USB",capacity_bytes:1073741824}))});
  if(path==="/config/wifi-scan")return json({status:"complete",networks:[{ssid:"OFE Demo",rssi:-54,secure:true}]});
  if(path==="/config/audio/status")return json({...n.audio,clips:[]});
  if(path==="/config/audio"&&method==="POST"){
    n.audio.enabled=args.enabled==="1";n.audio.volume=Math.max(0,Math.min(100,Number(args.volume)||0));
    for(const key of ["startup","warning","error","critical"])if(args[key]!==undefined)n.audio[key]=Number(args[key]);
    return json({...n.audio,clips:[]});
  }
  if(path==="/config/audio/preview")return {status:501,body:model.lang==="de"?"Die Browser-Demo spielt keine Hardware-Tonsignale ab.":"The browser demo does not play hardware audio signals."};
  if(path==="/config/leds"&&method==="POST"){
    model.settings.leds=args.status_led_enabled_value==="1";
    model.settings.brightness=Math.max(10,Math.min(100,Number(args.status_led_brightness)||50));return ok();
  }
  if(path==="/config/power-save"&&method==="POST"){
    model.settings.eco=args.module_power_save_enabled_value==="1";n.ecoMinutes=Math.max(1,Math.min(1440,Number(args.module_power_save_idle_min)||1));return json({ok:true});
  }
  if(path==="/config/save"&&method==="POST"){
    for(const key of ["hostname","ssid","ip_mode","ip","gateway","subnet","dns1","dns2","eth_ip_mode","eth_ip","eth_gateway","eth_subnet","eth_dns1","eth_dns2"])if(args[key]!==undefined)n.network[key]=String(args[key]).slice(0,64);
    return ok(model.lang==="de"?"Nur in der Demo gespeichert; keine Netzwerkverbindung geändert.":"Saved in demo only; no network connection changed.");
  }
  if(path==="/config/mqtt"&&method==="POST"){
    for(const key of ["mqtt_enabled_value","mqtt_tls_value","mqtt_ha_value","mqtt_host","mqtt_port","mqtt_topic","mqtt_disc"])n.mqtt[key]=String(args[key]||"").slice(0,64);
    return ok();
  }
  if(path==="/config/web-login"&&method==="POST")return json({credentials_changed:false,demo:true});
  if(path==="/config/import"&&method==="POST"){
    if(typeof raw!=="string"||raw.length>65536)throw Error("Invalid demo backup");
    const data=JSON.parse(raw);
    if(data.product!=="Open Fume Extractor"||data.schema!==1||data.demo!==true)throw Error("Only browser-demo backups can be imported here");
    if(data.settings)for(const key of ["power","afterrunPower","brightness","level","afterrun"]){const value=data.settings[key];if(Number.isFinite(value))model.settings[key]=Math.max(0,Math.min(key==="level"?3:key==="afterrun"?3600:100,value));}
    return json({ok:true,demo:true});
  }
  if(path==="/diagnostics/state"){
    const s=model.snapshot(),count=Math.floor(s.uptime_ms*26/1000);
    return json({...s,view:args.view||"ofe",developer_mode:false,active:n.tracing,target_addr:n.target,started_ms:1,sample_ms:s.uptime_ms,
      ofe_baud:250000,ofe_tx_frames:count,ofe_rx_frames:count,ofe_tx_wire_bytes:count*28,ofe_rx_wire_bytes:count*40,
      ofe_crc_errors:0,ofe_bad_length:0,ofe_bad_version:0,ofe_escape_errors:0,ofe_overflow_errors:0,ofe_short_frames:0,
      request_bad_seq_total:0,request_bad_cmd_total:0,request_late_response_total:0,avg_latency_ms:2,max_latency_ms:7,
      stored:0,dropped:0,psram:true,trace_newest_seq:0,trace_oldest_seq:0,events:[],power_save_idle_min:n.ecoMinutes,
      modules:s.modules.map(m=>({...m,name:m.label,transport:m.type===6?"wifi":"rs485",device_bus:m.type===9?"JBC USB":m.type===1?"JBC RS232":m.type===5?"Weller":m.type===8?"Modbus RTU":m.type===7?"RS232":"I/O",
        device_link_state:m.online?1:0,device_detail:"Demo",ofe_tx_frames:count,ofe_rx_frames:m.online?count:0,ofe_tx_wire_bytes:count*28,ofe_rx_wire_bytes:count*40,avg_latency_ms:2,max_latency_ms:7}))});
  }
  if(path==="/diagnostics/events")return json({epoch:1,events:[],cursor_seq:0,reset:false});
  if(path==="/diagnostics/control"&&method==="POST"){
    if(args.action==="start")n.tracing=true;
    if(args.action==="stop")n.tracing=false;
    n.target=Number(args.addr)||0;return json({ok:true});
  }
  if(path==="/update/c6/status")return json({phase:0,error:"OK",current:134401,host:134157,expected:134157,received:0,written:0,lan:model.network==="ethernet",other_busy:false,owned:false,verification:0});
  if(path==="/update/c6/catalog")return json({ok:true,boards:[],releases:[],checked:true,demo:true});
  if(path==="/demo-c6-catalog")return json({schema:1,releases:[]});
  if(path.startsWith("/update/")||path==="/update")return {status:403,body:model.lang==="de"?"Firmware-Installation ist in der Browser-Demo gesperrt.":"Firmware installation is disabled in the browser demo."};
  if(path==="/usb/status")return json(state());
  if(path==="/usb/drive"&&method==="POST"){
    if(![0,1].includes(Number(args.index))||Number(args.instance)!==Number(args.index)+1)throw Error("Invalid virtual drive");
    if(n.token)throw Error("Drive busy");model.selectDrive(Number(args.index)?"sd":"usb");n.generation++;n.mounted=true;return json({ok:true});
  }
  if(path==="/usb/command"&&method==="POST"){
    context();
    if(args.action==="read"){
      const file=model.files[Number(args.index)];if(!file)throw Error("No file");
      n.transfer={name:file.path.split("/").pop(),text:file.text};n.token++;if(!n.token)n.token=1;n.phase="ready";
    }else if(args.action==="eject")n.mounted=false;
    else if(args.action!=="refresh")throw Error("Unknown command");
    return json({ok:true,token:n.token});
  }
  if(path==="/usb/file"){
    if(!n.token||Number(args.token)!==n.token||n.phase!=="ready")throw Error("Invalid read token");return ok(n.transfer.text);
  }
  if(path==="/usb/release"&&method==="POST"){
    if(Number(args.token)!==n.token)throw Error("Invalid transfer token");n.token=0;n.transfer=null;n.phase="idle";return json({ok:true});
  }
  if(path==="/usb/manage"&&method==="POST"){
    context();const dirs=folders(),parent=dirs[Number(args.directory)];if(!parent)throw Error("Unknown directory");
    const action=args.action,index=Number(args.index),source=action.endsWith("dir")?dirs[index]?.path:model.files[index]?.path;
    const next=(parent.path?parent.path+"/":"")+args.name;
    if(!["delete","rmdir"].includes(action)&&!leaf(args.name))throw Error("Invalid name");
    if(model.folders.includes(next)||model.files.some(f=>f.path===next))throw Error("Destination already exists");
    if(action==="mkdir"){if(model.folders.length>=24||next.split("/").length>6)throw Error("Demo folder limit");model.folders.push(next);}
    else if(action==="delete"){if(!source)throw Error("No file");model.files.splice(index,1);}
    else if(action==="rmdir"){
      if(!source||model.folders.some(f=>f.startsWith(source+"/"))||model.files.some(f=>f.path.startsWith(source+"/")))throw Error("Directory is not empty");model.folders=model.folders.filter(f=>f!==source);
    }else if(action==="move"||action==="move_dir"){
      if(!source||next===source||next.startsWith(source+"/")||next.split("/").length>6)throw Error("Invalid destination");
      for(const file of model.files)if(file.path===source||action==="move_dir"&&file.path.startsWith(source+"/"))file.path=next+file.path.slice(source.length);
      if(action==="move_dir")model.folders=model.folders.map(f=>f===source||f.startsWith(source+"/")?next+f.slice(source.length):f);
    }else throw Error("Unknown file operation");
    n.operation++;n.generation++;return json({ok:true,operation:n.operation});
  }
  if(path==="/usb/write/begin"&&method==="POST"){
    context();const parent=folders()[Number(args.directory)||0];
    if(!parent||!leaf(args.name)||!Number.isSafeInteger(Number(args.size))||Number(args.size)>1048576||Number(args.size)<0||! /\.(txt|json|csv|ofeprofile)$/i.test(args.name))throw Error("Demo accepts text/JSON/CSV/profile files up to 1 MiB");
    const path=(parent.path?parent.path+"/":"")+args.name;
    if(model.files.some(f=>f.path===path))throw Error("File already exists");
    n.token=1;n.transfer={name:path,data:[],received:0,size:Number(args.size)};n.phase="receiving";return json({ok:true,token:n.token});
  }
  if(path==="/usb/write/chunk"&&method==="POST"){
    if(n.phase!=="receiving"||Number(args.token)!==n.token||Number(args.offset)!==n.transfer.received)throw Error("Invalid upload chunk");
    if(!Array.isArray(args.chunk_bytes)||args.chunk_bytes.length>65536||args.chunk_bytes.some(v=>!Number.isInteger(v)||v<0||v>255)||n.transfer.received+args.chunk_bytes.length>n.transfer.size)throw Error("Invalid upload size");
    n.transfer.data.push(...args.chunk_bytes);n.transfer.received+=args.chunk_bytes.length;return json({ok:true});
  }
  if(path==="/usb/write/commit"&&method==="POST"){
    if(n.phase!=="receiving"||Number(args.token)!==n.token||n.transfer.received!==n.transfer.size)throw Error("Incomplete upload");
    const text=new TextDecoder("utf-8",{fatal:true}).decode(new Uint8Array(n.transfer.data));
    model.addFile(n.transfer.name,text);n.generation++;n.token=0;n.transfer=null;n.phase="idle";return json({ok:true});
  }
  return null;
}

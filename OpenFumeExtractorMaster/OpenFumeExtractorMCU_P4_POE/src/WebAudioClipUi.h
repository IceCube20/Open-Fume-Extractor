#pragma once
#define OFE_AUDIO_CLIP_STYLE R"CLIPS(<style>
#audio-panel .audio-clips{border-top:1px solid var(--line);margin-top:22px;padding-top:18px}#audio-panel .audio-clips h3{margin:0 0 12px;font-size:16px}
#audio-panel .audio-clip{display:flex;align-items:center;gap:12px;padding:12px 0;border-bottom:1px solid var(--line);flex-wrap:wrap}#audio-panel .audio-clip-label{flex:1;min-width:120px}#audio-panel .audio-clip-label strong{display:block;font-size:14px}#audio-panel .audio-clip-label span{font-size:12px}
#audio-panel .audio-clip-actions{display:flex;gap:8px;align-items:center;flex-wrap:wrap}#audio-panel .audio-clip-actions button{margin:0;min-height:40px;padding:8px 10px;display:inline-flex;align-items:center;justify-content:center;gap:6px}#audio-panel .audio-clip-actions svg{width:20px;height:20px;fill:currentColor;flex:none}#audio-panel .audio-clip-progress{display:flex;gap:12px;align-items:center;flex-wrap:wrap;margin-top:12px}#audio-panel .audio-clip-progress[hidden]{display:none}
@media(max-width:650px){#audio-panel .audio-clip-label{flex-basis:100%}#audio-panel .audio-clip-actions{width:100%}#audio-panel .audio-clip-actions button{flex:none}}
</style>)CLIPS"
#define OFE_AUDIO_CLIP_SCRIPT R"CLIPS(<script>
(()=>{const root=document.getElementById('audio_clips');if(!root)return;const de=document.getElementById('audioForm').dataset.lang!=='en',t=(a,b)=>de?a:b,limit=2*1024*1024;let controller=null,picking=false;
const token=()=>document.querySelector('#audioForm input[name=csrf]').value,message=document.getElementById('audio_clip_message'),progress=document.getElementById('audio_clip_progress');
function show(text,error=false){message.textContent=text;message.style.color=error?'var(--bad,#ef7777)':''}
function controls(){root.querySelectorAll('button:not(#audio_clip_cancel)').forEach(b=>b.disabled=!!controller||picking||b.dataset.unavailable==='1');progress.hidden=!controller}
async function response(r){if(!r.ok)throw Error(await r.text()||'HTTP '+r.status);const s=await r.json();paint(s);return s}
function paint(s){for(const clip of s.clips||[]){const node=document.getElementById('audio_clip_meta_'+clip.slot);if(node)node.textContent=clip.bytes?(clip.duration_ms/1000).toFixed(1)+' s \u00b7 '+Math.round(clip.bytes/1024)+' KiB'+(clip.busy?t(' \u00b7 Belegt',' \u00b7 Busy'):''):t('Leer','Empty');for(const action of ['preview','delete']){const button=root.querySelector('[data-clip-'+action+'="'+clip.slot+'"]');if(button)button.dataset.unavailable=!clip.bytes||clip.busy?'1':'0'}}controls()}
async function refresh(){try{await response(await fetch('/config/audio/status',{cache:'no-store'}))}catch(e){show(e.message,true)}}
async function normalize(file){
 if(!file.size||file.size>limit)throw Error(t('Quelldatei maximal 2 MiB.','Source file: at most 2 MiB.'));
 const Offline=window.OfflineAudioContext||window.webkitOfflineAudioContext;if(!Offline)throw Error(t('Dieser Browser kann keine Audiodateien umwandeln.','This browser cannot convert audio files.'));
 let audio;try{audio=await new Offline(1,1,16000).decodeAudioData(await file.arrayBuffer())}catch{throw Error(t('Audioformat nicht lesbar. Bitte WAV oder MP3 verwenden.','Cannot decode audio. Please use WAV or MP3.'))}
 if(!Number.isFinite(audio.duration)||audio.duration<=0||audio.duration>10)throw Error(t('Der Sound darf maximal 10 Sekunden lang sein.','The sound must be at most 10 seconds long.'));
 const frames=Math.min(160000,Math.max(1,Math.ceil(audio.duration*16000))),context=new Offline(1,frames,16000),source=context.createBufferSource();source.buffer=audio;source.connect(context.destination);source.start();
 const rendered=await context.startRendering(),samples=rendered.getChannelData(0),bytes=new ArrayBuffer(44+frames*2),view=new DataView(bytes),text=(offset,value)=>{for(let i=0;i<value.length;i++)view.setUint8(offset+i,value.charCodeAt(i))};
 text(0,'RIFF');view.setUint32(4,bytes.byteLength-8,true);text(8,'WAVEfmt ');view.setUint32(16,16,true);view.setUint16(20,1,true);view.setUint16(22,1,true);view.setUint32(24,16000,true);view.setUint32(28,32000,true);view.setUint16(32,2,true);view.setUint16(34,16,true);text(36,'data');view.setUint32(40,frames*2,true);
 for(let i=0;i<frames;i++){const value=Number.isFinite(samples[i])?Math.max(-1,Math.min(1,samples[i])):0;view.setInt16(44+i*2,Math.round(value*(value<0?32768:32767)),true)}
 return new Blob([bytes],{type:'audio/wav'});
}
async function importFile(slot,file){
 if(!file||controller)return;controller=new AbortController();const current=controller;controls();show(t('Sound wird vorbereitet \u2026','Preparing sound \u2026'));
 try{const wav=await normalize(file);if(current.signal.aborted)throw new DOMException('Aborted','AbortError');const data=new FormData();data.append('sound',wav,'sound.wav');show(t('Sound wird gespeichert \u2026','Saving sound \u2026'));
  const request=Date.now().toString(36)+Math.random().toString(36).slice(2,10);
  await response(await fetch('/config/audio/clip/import?slot='+slot+'&size='+wav.size+'&request='+request,{method:'POST',headers:{'X-CSRF-Token':token()},body:data,signal:current.signal,cache:'no-store'}));show(t('Sound importiert: ','Sound imported: ')+file.name)
 }catch(e){show(e.name==='AbortError'?t('Abgebrochen. Gespeicherten Stand pr\u00fcfen.','Cancelled. Check the stored sound.'):e.message,true)}finally{controller=null;controls();await refresh()}
}
root.querySelectorAll('[data-clip-upload]').forEach(button=>button.onclick=()=>document.getElementById('audio_clip_file_'+button.dataset.clipUpload).click());
root.querySelectorAll('input[type=file]').forEach(input=>input.onchange=()=>{const file=input.files[0];input.value='';void importFile(Number(input.dataset.slot),file)});
root.querySelectorAll('[data-clip-usb]').forEach(button=>button.onclick=async()=>{if(controller||picking)return;if(!window.ofeUsbPick){show(t('USB-/SD-Browser ist noch nicht bereit.','USB/SD browser is not ready yet.'),true);return}picking=true;controls();let file=null;try{file=await window.ofeUsbPick({accept:'.wav,.mp3,.ogg,.m4a,.aac,.flac',maxBytes:limit,title:t('Sound von USB / SD','Sound from USB / SD')})}catch(e){show(e.message,true)}finally{picking=false;controls()}if(file)await importFile(Number(button.dataset.clipUsb),file)});
root.querySelectorAll('[data-clip-delete]').forEach(button=>button.onclick=async()=>{if(controller||picking||!confirm(t('Sound l\u00f6schen? Seine Zuordnungen verwenden danach den Standardton.','Delete sound? Its assignments will then use the default tone.')))return;picking=true;controls();try{await response(await fetch('/config/audio/clip/delete',{method:'POST',headers:{'X-CSRF-Token':token()},body:new URLSearchParams({slot:button.dataset.clipDelete,csrf:token()})}));show(t('Sound gel\u00f6scht','Sound deleted'))}catch(e){show(e.message,true)}finally{picking=false;controls()}});
root.querySelectorAll('[data-clip-preview]').forEach(button=>button.onclick=async()=>{try{await response(await fetch('/config/audio/preview',{method:'POST',headers:{'X-CSRF-Token':token()},body:new URLSearchParams({sound:String(12+Number(button.dataset.clipPreview)),volume:document.getElementById('audio_volume').value,csrf:token()})}));show('')}catch(e){show(e.message,true)}});
document.getElementById('audio_clip_cancel').onclick=()=>controller?.abort();void refresh();
})();</script>)CLIPS"
static void append_audio_clip_settings(String& html) {
  html += F(OFE_AUDIO_CLIP_STYLE "<div class='audio-clips' id='audio_clips'><h3>"); html += web_text("Eigene Sounds", "Custom sounds"); html += F("</h3>");
  for (unsigned i = 0; i < ofe_audio::CLIP_SLOTS; ++i) {
    html += F("<div class='audio-clip'><div class='audio-clip-label'><strong>"); html += web_text("Eigener Sound ", "Custom sound "); html += i + 1;
    html += F("</strong><span class='muted' id='audio_clip_meta_"); html += i; html += F("'></span></div><div class='audio-clip-actions'><input hidden type='file' accept='.wav,.mp3,.ogg,.m4a,.aac,.flac' data-usb-action='1' id='audio_clip_file_"); html += i;
    html += F("' data-slot='"); html += i; html += F("'><button type='button' class='secondary' data-clip-upload='"); html += i;
    html += F("'><svg viewBox='0 0 24 24' data-icon='mdi:upload' aria-hidden='true'><path d='M9,16H15V10H19L12,3L5,10H9V16M5,18H19V20H5V18Z'/></svg>"); html += web_text("Importieren", "Import"); html += F("</button><button type='button' class='secondary' data-clip-usb='"); html += i;
    html += F("'>USB / SD</button><button type='button' class='secondary' data-clip-preview='"); html += i; html += F("' title='"); html += web_text("Probeh\u00f6ren", "Preview"); html += F("' aria-label='"); html += web_text("Probeh\u00f6ren", "Preview");
    html += F("'><svg viewBox='0 0 24 24' data-icon='mdi:play' aria-hidden='true'><path d='M8,5.14V19.14L19,12.14L8,5.14Z'/></svg></button><button type='button' class='secondary' data-clip-delete='"); html += i;
    html += F("' title='"); html += web_text("L\u00f6schen", "Delete"); html += F("' aria-label='"); html += web_text("L\u00f6schen", "Delete");
    html += F("'><svg viewBox='0 0 24 24' data-icon='mdi:delete' aria-hidden='true'><path d='M9,3V4H4V6H5V19A2,2 0 0,0 7,21H17A2,2 0 0,0 19,19V6H20V4H15V3H9M7,6H17V19H7V6Z'/></svg></button></div></div>");
  }
  html += F("<div class='audio-clip-progress' id='audio_clip_progress' hidden><span class='muted'>"); html += web_text("Import l\u00e4uft", "Import in progress");
  html += F("</span><button type='button' class='secondary' id='audio_clip_cancel'>"); html += web_text("Abbrechen", "Cancel");
  html += F("</button></div><div id='audio_clip_message' role='status' style='margin-top:12px;overflow-wrap:anywhere'></div></div>" OFE_AUDIO_CLIP_SCRIPT);
}

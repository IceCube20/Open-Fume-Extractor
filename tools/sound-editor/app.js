(function () {
  'use strict';
  const E=window.OfeSound, $=id=>document.getElementById(id);
  const clone=value=>JSON.parse(JSON.stringify(value));
  const waveNames={sine:'Sinus',gong:'Gong',triangle:'Dreieck',square:'Rechteck'};
  const storageKey='ofe.sound-editor.v1';
  let project=E.preset('melody'), selected=0, presetId='melody', samples=E.render(project);
  let history=[], future=[], source=null, context=null, playing=false, loop=false;
  let started=0, playSerial=0, raf=0, messageTimer=0, saveTimer=0, rangeBefore=null;
  const seconds=ms=>(ms/1000).toLocaleString('de-DE',{minimumFractionDigits:2,maximumFractionDigits:2});
  const icon=(name)=>window.OfeIcons ? window.OfeIcons[name]||'' : '';
  function icons(parent=document) {
    parent.querySelectorAll('[data-icon]').forEach(el=>{el.innerHTML=icon(el.dataset.icon);});
  }
  function message(text,error=false) {
    const el=$('message');el.textContent=text;el.classList.toggle('error',error);el.hidden=false;
    clearTimeout(messageTimer);messageTimer=setTimeout(()=>{el.hidden=true;},5000);
  }
  try {
    const saved=localStorage.getItem(storageKey);
    if (saved && saved.length<=65536) { project=E.validate(JSON.parse(saved));selected=project.steps.length?0:-1;presetId=null; }
  } catch (_) { /* A blocked browser store must not prevent editing. */ }
  function autosave() {
    clearTimeout(saveTimer);
    saveTimer=setTimeout(()=>{
      try {localStorage.setItem(storageKey,JSON.stringify(project));$('save-status').textContent='Lokal gesichert';}
      catch (_) {$('save-status').textContent='Nicht gesichert';}
    },300);
  }
  function snapshot() {return {project:clone(project),selected,presetId};}
  function remember(before) {history.push(before);if(history.length>60)history.shift();future=[];}
  function stop() {
    ++playSerial;playing=false;cancelAnimationFrame(raf);
    if(source){source.onended=null;try{source.stop();}catch(_){}source.disconnect();source=null;}
    $('play').innerHTML=icon('play');$('play').title='Abspielen';$('play').setAttribute('aria-label','Abspielen');
    $('play').disabled=!samples.length;$('stop').disabled=true;$('play-time').textContent='0,00';
    $('audio-status').textContent='Bereit';draw(0);
  }
  function apply(next,selection=selected,preset=null,rememberEdit=true) {
    try {next=E.validate(next);}catch(error){message(error.message,true);update();return false;}
    if(rememberEdit)remember(snapshot());stop();project=next;
    selected=Math.max(-1,Math.min(selection,project.steps.length-1));
    if(selected<0&&project.steps.length)selected=0;
    presetId=preset;samples=E.render(project);update();autosave();return true;
  }
  function edit(mutator,rememberEdit=true) {const next=clone(project);mutator(next);return apply(next,selected,null,rememberEdit);}
  function selectedEdit(mutator) {if(selected<0)return;edit(p=>mutator(p.steps[selected]));}
  function stepTime(index) {return project.steps.slice(0,index).reduce((sum,s)=>sum+s.ms,0);}
  function update() {
    $('name').value=project.name;$('wave-label').textContent=project.name.toLocaleUpperCase('de-DE');
    for(const key of ['volume','attack','release']) {
      $(key).value=project[key];$(key+'-value').textContent=project[key]+(key==='volume'?' %':' ms');
    }
    const duration=E.duration(project);$('duration').textContent=seconds(duration)+' s';
    $('step-count').textContent=project.steps.length;
    $('budget-text').textContent=seconds(duration)+' / 10 s';$('budget-fill').style.width=(duration/100)+'%';
    $('budget-fill').style.background=duration>9000?'#dfb76d':'';
    $('file-size').textContent=((44+samples.length*2)/1024).toLocaleString('de-DE',{maximumFractionDigits:1})+' KiB WAV';
    let peak=0;for(const value of samples)peak=Math.max(peak,Math.abs(value));
    $('peak').textContent=peak?'Spitze '+(20*Math.log10(peak)).toLocaleString('de-DE',{maximumFractionDigits:1})+' dBFS':'Stille';
    $('undo').disabled=!history.length;$('redo').disabled=!future.length;
    $('play').disabled=!samples.length;$('export').disabled=!samples.length;
    $('add-tone').disabled=project.steps.length>=E.MAX_STEPS||duration>E.MAX_MS-10;
    $('add-pause').disabled=$('add-tone').disabled;
    document.querySelectorAll('.preset').forEach(button=>{
      button.classList.toggle('selected',button.dataset.preset===presetId);
      button.setAttribute('aria-pressed',String(button.dataset.preset===presetId));
    });
    const steps=$('steps');steps.replaceChildren();
    project.steps.forEach((step,i)=>{
      const button=document.createElement('button');button.type='button';
      button.className='step'+(i===selected?' selected':'')+(step.type==='pause'?' pause':'');
      button.setAttribute('aria-pressed',String(i===selected));button.dataset.index=i;
      const labels=[String(i+1).padStart(2,'0'),E.note(step.hz),step.type==='tone'?step.hz+' Hz':'Stille',step.type==='tone'?waveNames[step.wave]:'Pause',step.ms+' ms'];
      ['step-number','step-note','step-frequency','step-wave','step-duration'].forEach((name,j)=>{
        const span=document.createElement('span');span.className=name;span.textContent=labels[j];button.append(span);
      });
      button.setAttribute('aria-label',`Schritt ${i+1}: ${step.type==='pause'?'Pause':E.note(step.hz)+', '+step.hz+' Hertz'}, ${step.ms} Millisekunden`);
      button.onclick=()=>{selected=i;update();};steps.append(button);
    });
    $('empty').hidden=project.steps.length>0;
    const step=project.steps[selected],tone=step&&step.type==='tone';
    $('step-settings').disabled=!step;$('tone-settings').hidden=!tone;
    $('selected-title').textContent=step?(tone?'Ton ':'Pause ')+String(selected+1).padStart(2,'0'):'Kein Schritt';
    $('selected-note').textContent=step?E.note(step.hz):'-';
    for(const key of ['duplicate','delete','move-up','move-down'])$(key).disabled=!step;
    $('move-up').disabled=!step||selected===0;$('move-down').disabled=!step||selected===project.steps.length-1;
    $('duplicate').disabled=!step||project.steps.length>=E.MAX_STEPS||duration+step.ms>E.MAX_MS;
    if(step){
      $('step-type').value=step.type;$('step-ms').value=step.ms;
      $('frequency').value=tone?step.hz:440;$('wave').value=step.wave;$('gain').value=step.gain;
      $('gain-value').textContent=step.gain+' %';
      $('note-select').value=[...$('note-select').options].find(option=>Math.abs(Number(option.value)-step.hz)<.5)?.value||'';
      $('position').textContent=seconds(stepTime(selected))+' - '+seconds(stepTime(selected)+step.ms)+' s';
    }else $('position').textContent='-';
    draw();
  }
  function draw(position=playing&&context?(context.currentTime-started)*1000:0) {
    const canvas=$('waveform'),rect=canvas.getBoundingClientRect(),dpr=Math.min(devicePixelRatio||1,2);
    const width=Math.max(1,Math.round(rect.width)),height=Math.max(1,Math.round(rect.height));
    if(canvas.width!==Math.round(width*dpr)||canvas.height!==Math.round(height*dpr)){
      canvas.width=Math.round(width*dpr);canvas.height=Math.round(height*dpr);
    }
    const ctx=canvas.getContext('2d');ctx.setTransform(dpr,0,0,dpr,0,0);ctx.clearRect(0,0,width,height);
    const total=Math.max(E.duration(project),1),left=15,right=width-15,top=43,bottom=height-29,mid=(top+bottom)/2;
    if(project.steps[selected]){
      ctx.fillStyle='#283e343f';const x=left+(right-left)*stepTime(selected)/total;
      ctx.fillRect(x,top,(right-left)*project.steps[selected].ms/total,bottom-top);
    }
    ctx.strokeStyle='#263a3a';ctx.lineWidth=1;
    for(let i=0;i<=4;i++){
      const x=left+(right-left)*i/4;ctx.beginPath();ctx.moveTo(x,top);ctx.lineTo(x,bottom);ctx.stroke();
      ctx.fillStyle='#718a89';ctx.font='10px Consolas, monospace';ctx.textAlign=i===0?'left':i===4?'right':'center';
      ctx.fillText(seconds(total*i/4)+' s',x,height-10);
    }
    ctx.strokeStyle='#34504b';ctx.beginPath();ctx.moveTo(left,mid);ctx.lineTo(right,mid);ctx.stroke();
    if(samples.length){
      ctx.strokeStyle='#9ce1b6';ctx.lineWidth=1.2;ctx.beginPath();
      for(let x=0;x<right-left;x++){
        const a=Math.floor(x*samples.length/(right-left)),b=Math.max(a+1,Math.floor((x+1)*samples.length/(right-left)));
        let lo=1,hi=-1;for(let i=a;i<b&&i<samples.length;i++){lo=Math.min(lo,samples[i]);hi=Math.max(hi,samples[i]);}
        ctx.moveTo(left+x,mid-hi*(bottom-top)*.47);ctx.lineTo(left+x,mid-lo*(bottom-top)*.47);
      }ctx.stroke();
    }
    if(playing){
      const x=left+(right-left)*Math.min(position,total)/total;
      ctx.strokeStyle='#e3f5ff';ctx.lineWidth=1.5;ctx.beginPath();ctx.moveTo(x,top-5);ctx.lineTo(x,bottom+3);ctx.stroke();
    }
  }
  async function play() {
    if(playing){stop();return;}
    if(!samples.length)return;
    const serial=++playSerial;$('play').disabled=true;
    try{
      const Audio=window.AudioContext||window.webkitAudioContext;
      if(!Audio)throw new Error('Dieser Browser bietet keine Audiowiedergabe. WAV-Export ist weiterhin moeglich.');
      if(!context)context=new Audio();
      await context.resume();if(serial!==playSerial)return;
      const buffer=context.createBuffer(1,samples.length,E.RATE);buffer.copyToChannel(samples,0);
      source=context.createBufferSource();source.buffer=buffer;source.loop=loop;source.connect(context.destination);
      source.onended=()=>{if(serial===playSerial)stop();};
      started=context.currentTime;playing=true;source.start();
      $('play').innerHTML=icon('pause');$('play').title='Wiedergabe anhalten';$('play').setAttribute('aria-label','Wiedergabe anhalten');
      $('play').disabled=false;$('stop').disabled=false;$('audio-status').textContent='Wiedergabe';
      const animate=()=>{if(!playing)return;const ms=((context.currentTime-started)*1000)%E.duration(project);$('play-time').textContent=seconds(ms);draw(ms);raf=requestAnimationFrame(animate);};animate();
    }catch(error){stop();message(error.message,true);}
  }
  function download(buffer,name,type) {
    const url=URL.createObjectURL(new Blob([buffer],{type})),a=document.createElement('a');
    a.href=url;a.download=name;document.body.append(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(url),2000);
  }
  function add(type){
    const ms=Math.min(type==='pause'?100:200,E.MAX_MS-E.duration(project));
    if(ms<10||project.steps.length>=E.MAX_STEPS){message('Die Tonfolge ist voll.',true);return;}
    const next=clone(project),index=selected<0?next.steps.length:selected+1;
    next.steps.splice(index,0,{type,ms,hz:type==='tone'?660:0,gain:type==='tone'?100:0,wave:'sine'});
    apply(next,index);
  }
  function move(delta){
    const index=selected+delta;if(selected<0||index<0||index>=project.steps.length)return;
    const next=clone(project);[next.steps[selected],next.steps[index]]=[next.steps[index],next.steps[selected]];apply(next,index);
  }
  function undo(redo=false){
    const from=redo?future:history,to=redo?history:future;if(!from.length)return;
    to.push(snapshot());const state=from.pop();apply(state.project,state.selected,state.presetId,false);
  }
  E.presets.forEach(p=>{
    const button=document.createElement('button');button.className='preset';button.dataset.preset=p.id;
    const symbol=document.createElement('span');symbol.innerHTML=icon('music-2');
    const name=document.createElement('span');name.textContent=p.name;button.append(symbol,name);
    button.onclick=()=>apply(E.preset(p.id),0,p.id);$('presets').append(button);
  });
  $('preset-count').textContent=E.presets.length;
  for(let midi=36;midi<=95;midi++){
    const hz=Math.round(440*Math.pow(2,(midi-69)/12)),option=document.createElement('option');
    option.value=hz;option.textContent=E.note(hz)+'  /  '+hz+' Hz';$('note-select').append(option);
  }
  $('name').onchange=event=>edit(p=>{p.name=event.target.value;});
  for(const key of ['volume','attack','release','gain']){
    $(key).oninput=event=>{
      if(!rangeBefore)rangeBefore=snapshot();
      edit(p=>{if(key==='gain'){if(selected>=0)p.steps[selected].gain=Number(event.target.value);}else p[key]=Number(event.target.value);},false);
    };
    $(key).onchange=()=>{if(rangeBefore){remember(rangeBefore);rangeBefore=null;update();}};
  }
  $('frequency').onchange=event=>selectedEdit(step=>{step.hz=Number(event.target.value);});
  $('step-ms').onchange=event=>selectedEdit(step=>{step.ms=Number(event.target.value);});
  $('wave').onchange=event=>selectedEdit(step=>{step.wave=event.target.value;});
  $('note-select').onchange=event=>{if(event.target.value)selectedEdit(step=>{step.hz=Number(event.target.value);});};
  $('step-type').onchange=event=>selectedEdit(step=>{
    step.type=event.target.value;step.hz=step.type==='tone'?660:0;step.gain=step.type==='tone'?100:0;
  });
  $('play').onclick=play;$('stop').onclick=stop;
  $('loop').onclick=()=>{loop=!loop;$('loop').setAttribute('aria-pressed',String(loop));if(source)source.loop=loop;};
  $('add-tone').onclick=()=>add('tone');$('add-pause').onclick=()=>add('pause');
  $('move-up').onclick=()=>move(-1);$('move-down').onclick=()=>move(1);
  $('duplicate').onclick=()=>{if(selected<0)return;const next=clone(project);next.steps.splice(selected+1,0,clone(next.steps[selected]));apply(next,selected+1);};
  $('delete').onclick=()=>{if(selected<0)return;const next=clone(project);next.steps.splice(selected,1);apply(next,Math.min(selected,next.steps.length-1));};
  $('undo').onclick=()=>undo();$('redo').onclick=()=>undo(true);
  $('new-project').onclick=()=>apply({schema:1,name:'Mein Sound',volume:70,attack:5,release:16,steps:[]},-1);
  $('export').onclick=()=>{try{download(E.wav(project),E.filename(project.name)+'.wav','audio/wav');message('WAV fuer den MCU-Sound-Import exportiert.');}catch(error){message(error.message,true);}};
  $('save-project').onclick=()=>{download(JSON.stringify(project,null,2),E.filename(project.name)+'.ofesound.json','application/json');message('Projekt gespeichert.');};
  $('open-project').onclick=()=>$('project-file').click();
  $('project-file').onchange=async event=>{
    const file=event.target.files[0];if(!file)return;
    try{if(file.size>65536)throw new Error('Die Projektdatei ist zu gross (maximal 64 KiB).');
      const value=E.validate(JSON.parse(await file.text()));apply(value,0);message('Projekt geladen.');
    }catch(error){message('Projekt konnte nicht geladen werden: '+error.message,true);}
    finally{event.target.value='';}
  };
  $('help').onclick=()=>$('help-dialog').showModal();
  $('close-help').onclick=$('help-ok').onclick=()=>$('help-dialog').close();
  document.addEventListener('keydown',event=>{
    if(event.target.closest('input,select,textarea,button,dialog'))return;
    if(event.code==='Space'){event.preventDefault();play();}
    else if(event.key==='Delete')$('delete').click();
    else if((event.ctrlKey||event.metaKey)&&event.key==='z'){event.preventDefault();undo(event.shiftKey);}
  });
  document.addEventListener('visibilitychange',()=>{if(document.hidden)stop();});
  window.addEventListener('pagehide',stop);
  new ResizeObserver(()=>draw()).observe($('waveform'));
  icons();update();
})();

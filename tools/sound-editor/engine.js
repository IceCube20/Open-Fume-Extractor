(function (root, factory) {
  const api = factory();
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.OfeSound = api;
})(typeof globalThis !== 'undefined' ? globalThis : this, function () {
  'use strict';
  const RATE = 16000, MAX_MS = 10000, MAX_STEPS = 64;
  const WAVES = ['sine', 'gong', 'triangle', 'square'];
  const presets = [
    ['melody', 'Startmelodie', 'melody', [[523,110],[659,110],[784,140],[1047,230]]],
    ['chime', 'Gong', 'gong', [[660,700],[0,100],[523,900]]],
    ['beep', 'Signalton', 'sine', [[880,140]]],
    ['double', 'Doppelton', 'sine', [[660,100],[0,90],[660,100]]],
    ['rising', 'Aufsteigend', 'sine', [[523,100],[659,100],[784,160]]],
    ['falling', 'Absteigend', 'sine', [[880,100],[659,100],[440,180]]],
    ['triple', 'Dreifach', 'sine', [[784,90],[0,80],[784,90],[0,80],[784,90]]],
    ['attention', 'Aufmerksamkeit', 'sine', [[440,110],[0,90],[880,200]]],
    ['alternating', 'Wechselton', 'sine', [[660,180],[990,180],[660,180],[990,180]]],
    ['confirm', 'Bestaetigung', 'sine', [[659,80],[1047,120]]],
    ['sonar', 'Sonar', 'sine', [[1175,120],[0,180],[1175,120]]]
  ].map(([id,name,wave,notes]) => ({id,name,notes,wave:wave==='melody'?'sine':wave}));
  const fail = message => { throw new Error(message); };
  function number(value, min, max, label) {
    if (typeof value !== 'number' || !Number.isFinite(value) || value < min || value > max)
      fail(label + ' muss zwischen ' + min + ' und ' + max + ' liegen.');
    return value;
  }
  function validate(input) {
    if (!input || input.schema !== 1 || !Array.isArray(input.steps)) fail('Keine gueltige OFE-Sounddatei.');
    if (input.steps.length > MAX_STEPS) fail('Maximal 64 Schritte pro Sound.');
    if (typeof input.name !== 'string' || input.name.length > 60 || /[\x00-\x1f]/.test(input.name)) fail('Ungueltiger Projektname.');
    const project = {schema:1,name:input.name,volume:number(input.volume,0,100,'Pegel'),
      attack:number(input.attack,1,100,'Einblendung'),release:number(input.release,1,250,'Ausblendung'),steps:[]};
    for (const step of input.steps) {
      if (!step || !['tone','pause'].includes(step.type)) fail('Unbekannter Schritttyp.');
      const clean = {type:step.type,ms:number(step.ms,10,5000,'Dauer'),hz:0,gain:0,wave:'sine'};
      if (!Number.isInteger(clean.ms)) fail('Die Dauer muss in ganzen Millisekunden angegeben sein.');
      if (step.type === 'tone') {
        clean.hz = number(step.hz,40,6000,'Frequenz');
        clean.gain = number(step.gain,0,100,'Tonpegel');
        if (!WAVES.includes(step.wave)) fail('Unbekannte Klangform.');
        clean.wave = step.wave;
      }
      project.steps.push(clean);
    }
    if (duration(project) > MAX_MS) fail('Der Sound darf maximal 10 Sekunden lang sein.');
    return project;
  }
  function duration(project) { return project.steps.reduce((sum,step) => sum + step.ms,0); }
  function preset(id) {
    const p = presets.find(p => p.id===id);
    if (!p) fail('Unbekannte Vorlage.');
    return validate({schema:1,name:p.name,volume:70,attack:5,release:16,
      steps:p.notes.map(([hz,ms]) => ({type:hz?'tone':'pause',hz,ms,gain:100,wave:p.wave}))});
  }
  function oscillator(wave, phase, hz) {
    const base = Math.sin(phase);
    if (wave==='sine') return base;
    if (wave==='gong') return hz*2<RATE/2 ? (base*4 + Math.sin(phase*2))/5 : base;
    let value=0, norm=0;
    // Drop harmonics above Nyquist instead of generating aliased square waves.
    for (let n=1;n<=13 && hz*n<RATE/2;n+=2) {
      const scale=wave==='triangle' ? (((n-1)/2)%2?-1:1)/(n*n) : 1/n;
      value += Math.sin(phase*n)*scale; norm += Math.abs(scale);
    }
    return norm ? value/norm : 0;
  }
  function render(input) {
    const p=validate(input), samples=new Float32Array(Math.round(duration(p)*RATE/1000));
    let offset=0;
    for (const step of p.steps) {
      const count=Math.round(step.ms*RATE/1000);
      if (step.type==='tone') {
        const attack=Math.max(1,Math.min(count/2,p.attack*RATE/1000));
        const release=Math.max(1,Math.min(count/2,p.release*RATE/1000));
        const amplitude=.82*(p.volume/100)*(step.gain/100);
        for(let i=0;i<count;i++) {
          const envelope=Math.min(1,i/attack,(count-1-i)/release);
          const decay=step.wave==='gong' ? Math.pow(1-i/count,2) : 1;
          samples[offset+i]=oscillator(step.wave,i*2*Math.PI*step.hz/RATE,step.hz)*amplitude*envelope*decay;
        }
      }
      offset+=count;
    }
    return samples;
  }
  function wav(input) {
    const samples=render(input);
    if (!samples.length) fail('Fuege zuerst einen Ton oder eine Pause hinzu.');
    const buffer=new ArrayBuffer(44+samples.length*2),view=new DataView(buffer);
    const text=(at,value)=>{for(let i=0;i<value.length;i++)view.setUint8(at+i,value.charCodeAt(i));};
    text(0,'RIFF');view.setUint32(4,buffer.byteLength-8,true);text(8,'WAVE');text(12,'fmt ');
    view.setUint32(16,16,true);view.setUint16(20,1,true);view.setUint16(22,1,true);
    view.setUint32(24,RATE,true);view.setUint32(28,RATE*2,true);view.setUint16(32,2,true);
    view.setUint16(34,16,true);text(36,'data');view.setUint32(40,samples.length*2,true);
    samples.forEach((v,i)=>view.setInt16(44+i*2,Math.round(v<0?v*32768:v*32767),true));
    return buffer;
  }
  function note(hz) {
    if (!hz) return 'Pause';
    const n=Math.round(69+12*Math.log2(hz/440));
    return ['C','C#','D','D#','E','F','F#','G','G#','A','A#','H'][((n%12)+12)%12]+(Math.floor(n/12)-1);
  }
  function filename(name) { return (name.trim().replace(/[^a-zA-Z0-9_-]+/g,'-').replace(/^-|-$/g,'')||'ofe-sound').slice(0,60); }
  return {RATE,MAX_MS,MAX_STEPS,WAVES,presets,validate,duration,preset,render,wav,note,filename};
});

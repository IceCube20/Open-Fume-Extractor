'use strict';
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm'),assert=require('node:assert/strict');
const source=fs.readFileSync(path.resolve(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebLogic.inc.h'),'utf8');
function extract(name){const start=source.indexOf('function '+name+'(');assert(start>=0);const end=source.indexOf('\nfunction ',start+1);return source.slice(start,end<0?source.length:end);}
const code=['latchMode','linksTo','portValue','linkedValues','evalGraph'].map(extract).join('\n');
function simulator(nodes,links){
 let time=0;const graph={nodes,links},context=vm.createContext({graph,lastTick:0,performance:{now:()=>time}});
 vm.runInContext(code,context);return {graph,tick(dt=200){time+=dt;return vm.runInContext('evalGraph()',context)}};
}
for(const target of ['toggle','sr'])for(const port of target==='toggle'?[0,1]:[0]){
 const input={id:'input',type:'input',value:false},timer={id:'timer',type:'ton',delay:1000},
   sink={id:'sink',type:target,latchMode:'rs'},pulse={id:'edge',type:'pulse'},out={id:'out',type:'output'};
 // Same insertion pattern as the user's plan: TONs and latches exist before R_TRIG is added.
 const sim=simulator([input,sink,timer,out,pulse],[
  {from:'input',to:'timer',port:0},{from:'timer',to:'edge',port:0},
  {from:'edge',to:'sink',port},{from:'sink',to:'out',port:0}]);
 sim.tick();input.value=true;
 let seen=false;for(let i=0;i<10;++i)seen=sim.tick().out||seen;
 assert(seen,target+' must receive the late TON -> R_TRIG pulse');
 assert.equal(sim.tick().out,true,'held TON must not retrigger/reset the latch');
 input.value=false;sim.tick();sim.tick();input.value=true;
 for(let i=0;i<10;++i)sim.tick();
 assert.equal(!!sink.mem,target==='sr'||port===1,'second true edge toggles T or sets S');
}
// The six delayed stages in the supplied LED plan, with R_TRIG blocks added last.
const input={id:'start',type:'input',value:false},nodes=[input],links=[];
for(let i=0;i<6;++i){
 nodes.push({id:'t'+i,type:'toggle'},{id:'ton'+i,type:'ton',delay:1000});
 links.push({from:'t'+i,to:'ton'+i,port:0});
}
links.push({from:'start',to:'t0',port:0});
for(let i=0;i<5;++i){
 nodes.push({id:'r'+i,type:'pulse'});
 links.push({from:'ton'+i,to:'r'+i,port:0},{from:'r'+i,to:'t'+(i+1),port:1});
}
const sequence=simulator(nodes,links);sequence.tick();input.value=true;sequence.tick();input.value=false;
for(let i=0;i<50;++i)sequence.tick();
assert(nodes.find(n=>n.id==='t5').mem,'all delayed stages must receive their edge');
// Stable direct input must not toggle repeatedly merely because it was inserted after its sink.
const held={id:'in',type:'input',value:true},toggle={id:'t',type:'toggle'};
const reverse=simulator([toggle,held],[{from:'in',to:'t',port:0}]);
reverse.tick();assert(toggle.mem);for(let i=0;i<20;++i){reverse.tick();assert(toggle.mem);}
const replacement={id:'t',type:'toggle'};
reverse.graph.nodes=[replacement,{id:'in',type:'input',value:false}];
reverse.tick();assert(!replacement.mem,'new graph objects must not reuse cached values with the same node IDs');
console.log('PASS: actual simulation TON -> late R_TRIG -> Toggle T/S and RS, repeated edges, six-stage LED sequence and reverse-order held inputs');

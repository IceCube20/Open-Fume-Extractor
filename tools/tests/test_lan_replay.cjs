const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm'),assert=require('node:assert/strict');
const source=fs.readFileSync(path.join(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebStatus.inc.h'),'utf8');
let now=1000,frames=0;const nodes={};
function node(id){if(!nodes[id]){const classes=new Set();nodes[id]={style:{},setAttribute(){},getBoundingClientRect:()=>({left:0,top:0}),classList:{toggle(k,on){if(on)classes.add(k);else classes.delete(k)},remove:k=>classes.delete(k),contains:k=>classes.has(k)}};}return nodes[id];}
const context={document:{getElementById:node},window:{devicePixelRatio:1},uiLang:'de',performance:{now:()=>now},requestAnimationFrame:()=>++frames,cancelAnimationFrame(){},set(){}};
vm.createContext(context);
vm.runInContext(['lanActivityAt','lanAlignLeds','lanActivityPulse','lanAnimate','lanReceive','lanSet'].map(name=>source.match(new RegExp('^function '+name+'\\(.*$','m'))[0]).join('\n'),context);
const active=()=>node('lan_activity').classList.contains('is-pulse');
const lan={ethernet_link:true,ethernet_activity_available:true,ethernet_activity_history:'0000000800000000'};
context.lanReceive(lan,1000,1000);assert(active());const frame=context.lanReceive.frame;
now=1010;for(let n=0;n<9;n++)context.lanSet({...lan,ethernet_activity_history:'0000000000000000'});
assert.equal(context.lanReceive.at,1000);assert.equal(context.lanReceive.frame,frame);assert(active());
now=1100;context.lanAnimate();assert(!active());
now=1200;context.lanReceive({...lan,ethernet_activity_history:'0000000100000000'},1100,1200);context.lanAnimate();assert(active());
now=1250;context.lanAnimate();assert(active(),'A short packet remains visible for 60 ms');
now=1270;context.lanAnimate();assert(!active());
context.lanReceive({...lan,ethernet_activity_available:false},now,now);
let on=0,off=0,rises=0,previous=false,run=0,longestOn=0;
for(let n=0;n<400;n++){
 now=1400+n*10;
 if(n%20===0)context.lanReceive({...lan,ethernet_activity_history:'ffffffffffffffff'},now,now);
 context.lanAnimate();
 if(active()){on++;run+=10;if(!previous)rises++;longestOn=Math.max(longestOn,run)}else{off++;run=0}
 previous=active();
 // Nine-module status refreshes must not prolong/restart the activity pulse.
 for(let m=0;m<9;m++)context.lanSet(lan);
}
assert(on>150&&off>150,'Saturated traffic has visible light AND dark intervals');
assert(longestOn<=60,'Continuous activity cannot hold the LED on');
assert(rises>=30&&rises<=35,'Bounded pulse rate, not a 50 Hz packet flicker');
assert.equal(context.lanReceive.samples.length,8);
now+=10;context.lanReceive({...lan,ethernet_activity_history:'0000000000000000'},now,now);
now+=80;context.lanAnimate();assert(!active(),'No traffic after the final pulse means no blinking');
for(let n=0;n<100;n++){now+=10;context.lanAnimate();assert(!active(),'Idle data never produces synthetic pulses');}
now+=4001;context.lanAnimate();assert(!active());assert.equal(context.lanReceive.frame,0);
context.lanReceive({...lan,ethernet_activity_history:'ffffffffffffffff'},now,now);assert(active());
context.lanReceive({...lan,ethernet_activity_available:false},now,now);assert(!active());assert.equal(context.lanReceive.samples.length,0);
context.lanReceive({...lan,ethernet_activity_history:'ffffffffffffffff'},now,now);context.lanSet({ethernet_link:false});assert(!active());
assert(!context.lanActivityAt('bogus',100));assert(!context.lanActivityAt('ffffffffffffffff',1280));assert(!context.lanActivityAt('ffffffffffffffff',-1));
console.log('PASS: real-history LAN replay, visible 60 ms pulses/pauses under continuous traffic and nine-module refreshes, short packets, no idle blinking, RTT, bounded history, stale/malformed/unavailable/disconnected data');

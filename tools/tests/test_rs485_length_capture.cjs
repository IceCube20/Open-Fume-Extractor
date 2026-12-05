const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm'),assert=require('node:assert/strict');
const source=fs.readFileSync(path.join(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebRs485Quality.h'),'utf8');
const context={window:{},document:{getElementById:()=>null}};vm.createContext(context);vm.runInContext(source.match(/<script>([\s\S]*?)<\/script>/)[1],context);
const Session=context.window.OfeRs485QualitySession;
const sample=(sequence=0)=>({sample_ms:1000,ofe_baud:250000,ofe_bad_length:0,ofe_length_capture:{sequence,requested:false},modules:[{addr:80,type:7,transport:'rs485',requests:100,responses:100}]});
function feed(s,d,batch,len){d.sample_ms+=500;d.modules[0].requests++;d.modules[0].responses++;d.ofe_length_capture=batch;d.ofe_bad_length=len;s.feed(d,d.sample_ms);return s.report().length_errors;}
function record(sequence){return {sequence,observed_ms:1500,actual_length:8,expected_length:17,header_verified:false,header:{version:1,dst:1,src:80,seq:126,cmd:67,len:9},actual_crc_valid:false,prefix_crc_checked:false,prefix_crc_valid:false,remaining_length:0,raw_length:8,raw_truncated:false,raw_hex:'0101507E43090000'};}
function batch(sequence,records,requested=true){return {sequence,requested,cursor_valid:true,records};}
let d=sample(),s=new Session(d,30,1000);
feed(s,d,batch(1,[],false),1);assert.equal(s.captureSequence,0); // response in flight at Start
let r=feed(s,d,batch(1,[record(1)]),1);assert.equal(r.captured,1);assert.equal(r.missing,0);assert(r.complete);
feed(s,d,batch(1,[record(1)]),1);assert.equal(s.report().length_errors.captured,1);
const exported=s.report();exported.length_errors.records[0].header.src=99;assert.equal(s.report().length_errors.records[0].header.src,80);
d=sample();s=new Session(d,30,1000);r=feed(s,d,batch(10,[record(9),record(10)]),10);assert.equal(r.missing,8);
d=sample();s=new Session(d,300,1000);for(let n=1;n<=70;n++)r=feed(s,d,batch(n,[record(n)]),n);
assert.equal(r.captured,64);assert.equal(r.discarded,6);assert.equal(r.missing,6);assert(!r.complete);
d=sample(0xfffffffe);s=new Session(d,30,1000);r=feed(s,d,batch(0,[record(0xffffffff),record(0)]),2);assert.equal(r.captured,2);assert.equal(r.missing,0);
d=sample(8);s=new Session(d,30,1000);r=feed(s,d,batch(9,[record(8),record(9),record(9)]),1);assert.equal(r.captured,1);
for(const changes of [{raw_hex:'<img>'},{raw_length:999999},{header_verified:true},{header:{version:1,dst:1,src:32,seq:126,cmd:67,len:9}},{raw_truncated:true}]){
 d=sample();s=new Session(d,30,1000);r=feed(s,d,batch(1,[{...record(1),...changes}]),1);assert.equal(r.captured,0);assert.equal(r.invalid_records,1);assert.equal(r.missing,1);
}
d=sample();delete d.ofe_length_capture;s=new Session(d,30,1000);d.sample_ms+=500;s.feed(d,1500);assert(!s.report().length_errors.supported);
if(process.argv[2]){
 const fixtures=JSON.parse(fs.readFileSync(process.argv[2],'utf8'));
 for(const [name,after,len] of [['one',0,1],['overflow',0,20],['after19',19,1],['wrap',0xfffffffe,2],['truncated',0,1]]){
  d=sample(after);s=new Session(d,30,1000);r=feed(s,d,fixtures[name],len);
  assert.equal(r.invalid_records,0,name);assert.equal(r.captured,fixtures[name].records.length,name);
  assert.equal(r.missing,fixtures[name].missing,name);
 }
}
console.log('PASS: actual session collector, real C++ JSON fixtures, old API, baseline exclusion, in-flight metadata, duplicates, gaps, wrap, invalid records, bounded retention and independent exports');

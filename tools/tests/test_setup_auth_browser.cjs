'use strict';
const fs=require('node:fs'),path=require('node:path'),http=require('node:http'),assert=require('node:assert/strict');
const {chromium}=require('playwright');
const out=path.join(__dirname,'build-checks/setup-auth');
const read=n=>fs.readFileSync(path.join(out,n),'utf8');
const csrf=read('csrf.txt'),cookie=read('cookie.txt'),value=cookie.split(';')[0],password='Fixture-Password-42';
let state;
const server=http.createServer(async(req,res)=>{
 const body=[];for await(const chunk of req)body.push(chunk);
 const form=new URLSearchParams(Buffer.concat(body).toString()),url=new URL(req.url,'http://fixture');
 const send=(code,html)=>{res.writeHead(code,{'Content-Type':'text/html; charset=utf-8','Cache-Control':'no-store'});res.end(html)};
 const redirect=()=>{res.writeHead(303,{'Location':'/config','Set-Cookie':cookie,'Cache-Control':'no-store'});res.end()};
 if(url.pathname==='/config/password'&&req.method==='POST'){
  assert.equal(form.get('csrf'),csrf);assert.equal(form.get('web_pass_confirm'),password);
  state.password=form.get('web_pass');assert.equal(state.password,password);state.posts++;return redirect();
 }
 if(url.pathname==='/config/setup-login'&&req.method==='POST'){
  assert.equal(form.get('csrf'),csrf);state.posts++;
  if(form.get('web_user')==='admin'&&form.get('web_pass')===state.password)return redirect();
  return send(200,read('invalid-'+state.lang+'.html'));
 }
 if(url.pathname==='/config'){
  if(!state.password)return send(200,`<meta name="viewport" content="width=device-width,initial-scale=1"><form method="post" action="/config/password"><input type="hidden" name="csrf" value="${csrf}"><input name="web_pass" type="password"><input name="web_pass_confirm" type="password"><button>Save</button></form>`);
  if((req.headers.cookie||'').split(';').map(v=>v.trim()).includes(value))return send(200,'<h1 id="network">Network setup</h1><input name="ssid"><button>Save network</button>');
  return send(200,read('login-'+state.lang+'.html'));
 }
 send(404,'Not found');
});
(async()=>{
 await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
 const base='http://127.0.0.1:'+server.address().port;
 const browser=await chromium.launch({headless:true,channel:'msedge'});
 try{for(const width of [390,1440])for(const lang of ['de','en']){
  state={password:null,lang,posts:0};
  const context=await browser.newContext({viewport:{width,height:844},isMobile:width===390,hasTouch:width===390});
  const page=await context.newPage(),errors=[],challenges=[];
  page.on('pageerror',e=>errors.push(e.message));page.on('response',r=>{if(r.status()===401||r.headers()['www-authenticate'])challenges.push(r.url())});
  await page.goto(base+'/config');
  await page.fill('[name=web_pass]',password);await page.fill('[name=web_pass_confirm]',password);
  await Promise.all([page.waitForNavigation(),page.click('button')]);
  assert(await page.locator('#network').isVisible());assert.equal(state.posts,1);
  const stored=(await context.cookies()).find(c=>c.name==='ofe_setup');
  assert(stored&&stored.httpOnly&&stored.sameSite==='Strict'&&stored.path==='/config');
  assert(!(await page.evaluate(()=>document.cookie)).includes('ofe_setup'));
  await context.clearCookies();await page.reload();
  assert(await page.locator('#setup_user').isVisible());
  await page.fill('#setup_user','admin');await page.fill('#setup_pass','wrong');
  await Promise.all([page.waitForNavigation(),page.click('button')]);
  assert.equal(await page.locator('[role=alert]').textContent(),lang==='de'?'Benutzer oder Passwort ist falsch.':'Incorrect username or password.');
  assert(!(await context.cookies()).some(c=>c.name==='ofe_setup'));
  assert(!(await page.content()).includes(password));
  await page.screenshot({path:path.join(out,'login-'+lang+'-'+width+'.png')});
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  await page.fill('#setup_user','admin');await page.fill('#setup_pass',password);
  await Promise.all([page.waitForNavigation(),page.click('button')]);
  assert(await page.locator('#network').isVisible());assert.equal(state.posts,3);
  assert.deepEqual(errors,[]);assert.deepEqual(challenges,[]);await context.close();
 }
 console.log('PASS: real C++ login markup, password POST/303/cookie continuation, missing-session login and retry, HttpOnly cookie, no Basic challenge; DE/EN 390/1440. Chromium fixture, not a physical iOS CNA test.');
 }finally{await browser.close();await new Promise(resolve=>server.close(resolve))}
})().catch(e=>{console.error(e);server.close();process.exitCode=1});

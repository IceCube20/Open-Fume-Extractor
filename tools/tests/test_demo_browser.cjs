"use strict";
const fs=require("node:fs"),path=require("node:path"),assert=require("node:assert/strict");
const {chromium}=require("playwright");
const root=path.resolve(__dirname,"../.."),out=path.join(__dirname,"build-checks/demo-browser");
const demoUrl=process.env.OFE_DEMO_URL||"http://127.0.0.1:8767/demo/",demoBase=new URL("./",demoUrl);
fs.mkdirSync(out,{recursive:true});
(async()=>{
 const browser=await chromium.launch({headless:true,channel:process.env.OFE_TEST_BROWSER_CHANNEL||(process.platform==="win32"?"msedge":undefined)});
 try{
  for(const [width,height]of [[1440,1000],[390,844]]){
   const context=await browser.newContext({viewport:{width,height},acceptDownloads:true});
   const page=await context.newPage(),errors=[],logs=[],requests=[];
   page.on("pageerror",e=>errors.push(e.message));
   page.on("console",m=>{if(m.type()==="error"||m.type()==="warning")logs.push(m.text());});
   page.on("request",r=>requests.push(r.url()));
   page.on("dialog",d=>d.accept());
   await page.goto(demoUrl);
   await page.waitForFunction(()=>window.OFEDemo&&document.getElementById("mcu-frame").contentDocument?.querySelectorAll("#details .module-card").length===8,{timeout:15000}).catch(async e=>{
     console.log("INITIAL",width,errors,logs,await page.locator("#mcu-frame").evaluate(f=>f.contentDocument?.body.innerText.slice(0,2000)));
     throw e;
   });
   await page.screenshot({path:path.join(out,"web-"+width+".png")});
   assert.deepEqual(await page.evaluate(()=>[...OFEDemo.unimplemented]),[],"All normal polling endpoints are simulated");
   await page.frameLocator("#mcu-frame").locator("#jbc_cont").selectOption("1");
   await page.waitForFunction(()=>OFEDemo.model.settings.continuous);
   await page.frameLocator("#mcu-frame").locator("#jbc_select").fill("48");
   await page.frameLocator("#mcu-frame").locator("#jbc_select").dispatchEvent("change");
   await page.waitForFunction(()=>OFEDemo.model.settings.power===48);
   await page.locator("#demo-work").click();
   await page.waitForFunction(()=>OFEDemo.model.snapshot().output_power>0);
   await page.locator('[data-layout="split"]').click();
   await page.screenshot({path:path.join(out,"split-"+width+".png")});
   await page.locator('[data-layout="display"]').click();
   await page.locator('[data-lcd-field="power"]').fill("64");
   await page.locator('[data-lcd-field="power"]').dispatchEvent("change");
   await page.waitForFunction(()=>OFEDemo.model.settings.power===64);
   await page.screenshot({path:path.join(out,"display-home-"+width+".png")});
   await page.locator('[data-lcd-page="alarms"]').click();
   await page.locator("#demo-scenario").selectOption("alarms");
   await page.waitForFunction(()=>document.querySelectorAll(".lcd-alarm").length>6);
   await page.screenshot({path:path.join(out,"display-alarms-"+width+".png")});
   await page.locator("#demo-scenario").selectOption("ready");
   await page.locator('[data-lcd-page="system"]').click();
   await page.locator('[data-lcd-field="rotation"]').selectOption("180");
   assert.equal(await page.locator("#lcd").evaluate(e=>e.style.transform),"rotate(180deg)");
   await page.locator('[data-lcd-field="rotation"]').selectOption("0");
   await page.locator('[data-lcd-field="theme"]').selectOption("light");
   await page.screenshot({path:path.join(out,"display-light-"+width+".png")});
   await page.locator('[data-lcd-field="language"]').selectOption("en");
   await page.waitForFunction(()=>OFEDemo.model.lang==="en");
   await page.locator('[data-layout="web"]').click();
   await page.evaluate(()=>OFEDemo.navigate("logic"));
   await page.waitForFunction(()=>document.getElementById("mcu-frame").contentDocument?.querySelectorAll(".logic-node").length===3);
   await page.waitForTimeout(1000);
   const routing=await page.frameLocator("#mcu-frame").locator("body").evaluate(()=>({status:typeof logicRouterStatus==="undefined"?"":logicRouterStatus,text:document.getElementById("logic_msg")?.textContent}));
   assert.equal(routing.status,"ready","Use the existing libavoid router, not an accidental fallback");
   await page.frameLocator("#mcu-frame").locator("body").evaluate(()=>toggleInput("in"));
   await page.waitForTimeout(1200);
   assert.equal(await page.frameLocator("#mcu-frame").locator("body").evaluate(()=>!!evalGraph().out),true,"Original TON simulation reaches output");
   await page.screenshot({path:path.join(out,"logic-"+width+".png")});
   await page.evaluate(()=>OFEDemo.navigate("config"));
   await page.waitForFunction(()=>document.getElementById("mcu-frame").contentDocument?.querySelector('[data-demo-setting="network"]'));
   await page.frameLocator("#mcu-frame").locator('[data-demo-setting="network"]').selectOption("wifi");
   assert.equal(await page.evaluate(()=>OFEDemo.model.network),"wifi");
   for(const name of ["diagnostics","usb","update"]){
     await page.evaluate(name=>OFEDemo.navigate(name),name);
     await page.waitForFunction(name=>document.getElementById("mcu-frame").contentDocument?.body?.innerText.includes(name==="usb"?"USB / SD":name==="update"?"Update Simulation":"Bus Diagnostics"),name);
     await page.screenshot({path:path.join(out,name+"-"+width+".png")});
   }
   await page.frameLocator("#mcu-frame").locator('[data-demo-action="update"]').click();
   await page.waitForFunction(()=>OFEDemo.model.update?.phase==="running");
   await page.frameLocator("#mcu-frame").locator('[data-demo-action="abort"]').click();
   assert.equal(await page.evaluate(()=>OFEDemo.model.update.phase),"aborted");
   const denied=await page.locator("#mcu-frame").evaluate(async f=>({external:(await f.contentWindow.fetch("http://192.168.255.254/state")).status,unknown:(await f.contentWindow.fetch("/not-implemented")).status}));
   assert.deepEqual(denied,{external:403,unknown:501});
   const leaked=requests.filter(u=>{const url=new URL(u);return url.origin!==demoBase.origin||!url.pathname.startsWith(demoBase.pathname);});
   assert.deepEqual(leaked,[],"No request escapes static demo directory");
   assert.deepEqual(errors,[],"No unhandled JavaScript errors");
   const unexpectedLogs=logs.filter(x=>!x.includes("An iframe which has both allow-scripts and allow-same-origin"));
   assert.deepEqual(unexpectedLogs,[],"No browser errors or routing fallbacks");
   console.log("DEMO",width,JSON.stringify({errors,requests:requests.length,routing:routing.status}));
   await context.close();
  }
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exit(1);});

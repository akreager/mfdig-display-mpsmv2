// Host-only browser acceptance using the actual C++ API worker; no devices.
const fs=require('fs'),path=require('path');
const [modulePath,executable]=process.argv.slice(2);
if(!modulePath||!executable)throw Error('Supply installed Playwright module and Chromium paths; no installation');
const {chromium}=require(modulePath);
(async()=>{
 const root=path.resolve(__dirname,'../artifacts');const stem=path.join(root,'native_shared_preflight_browser_20261011');
 for(const name of [stem+'.json',stem+'.png',stem+'_launched.png'])if(fs.existsSync(name))throw Error('Preserve existing browser evidence');
 const browser=await chromium.launch({headless:true,executablePath:executable,args:['--no-sandbox']});
 const context=await browser.newContext({httpCredentials:{username:'review',password:'host-only'},viewport:{width:1200,height:1100}});const page=await context.newPage();const errors=[],commands=[];
 page.on('pageerror',e=>errors.push(String(e)));page.on('request',r=>{if(r.url().endsWith('/api/command'))commands.push(r.postData())});
 try{
  await page.goto('http://127.0.0.1:8767');await page.locator('#stop').waitFor();await page.waitForFunction(()=>!document.getElementById('stop').disabled);
  await page.locator('#stop').click();await page.locator('#risk').waitFor({state:'visible'});await page.locator('#riskAccept').click();await page.waitForFunction(()=>document.getElementById('connection').textContent==='Idle');
  await page.locator('[data-view=files]').click();await page.locator('#refreshFiles').click();const prepare=page.locator('#fileList button').filter({hasText:'Prepare'});await prepare.waitFor();await prepare.click();
  await page.waitForFunction(()=>!document.getElementById('launchPrepared').disabled,{},{timeout:25000});
  const ready=await page.evaluate(()=>({name:document.getElementById('selectedName').textContent,metadata:document.getElementById('selectedMeta').textContent,previewVisible:!document.getElementById('selectedPreview').hidden,launchEnabled:!document.getElementById('launchPrepared').disabled,hostOnly:document.querySelector('footer').textContent}));
  if(!ready.previewVisible||!ready.metadata.includes('60 min')||!ready.hostOnly.includes('HOST-SIMULATED'))throw Error('Preflight did not use native cache');await page.screenshot({path:stem+'.png',fullPage:true});
  await page.locator('#launchPrepared').click();await page.waitForFunction(()=>document.getElementById('connection').textContent==='Printing');await page.locator('[data-view=overview]').click();await page.waitForFunction(()=>!document.getElementById('preview').disabled);
  const launched=await page.evaluate(()=>({state:document.getElementById('connection').textContent,eta:document.getElementById('eta').textContent,previewEnabled:!document.getElementById('preview').disabled}));await page.screenshot({path:stem+'_launched.png',fullPage:true});
  if(errors.length)throw Error(errors.join('\n'));
  const report={kind:'Real browser with actual native C++ owner/cache/parser and explicitly simulated motion/SD',hardwareAccessed:false,ready,launched,commands,uncaughtErrors:errors};fs.writeFileSync(stem+'.json',JSON.stringify(report,null,2),{flag:'wx'});console.log(JSON.stringify(report,null,2));
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});

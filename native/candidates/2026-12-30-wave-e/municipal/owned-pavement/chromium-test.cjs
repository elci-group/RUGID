const {chromium}=require('playwright');const assert=require('node:assert/strict');const fs=require('fs');const http=require('http');const path=require('path');
(async()=>{
const server=http.createServer((req,res)=>{let file=path.join(__dirname,'dist',new URL(req.url,'http://localhost').pathname);if(file.endsWith('/'))file=path.join(file,'index.html');let ext=path.extname(file);res.setHeader('Content-Type',ext==='.js'||ext==='.mjs'?'text/javascript':ext==='.json'?'application/json':ext==='.css'?'text/css':ext==='.html'?'text/html':'application/octet-stream');let s=fs.createReadStream(file);s.on('error',()=>{res.statusCode=404;res.end()});s.pipe(res)});await new Promise(r=>server.listen(0,'127.0.0.1',r));let browser;
try{
 browser=await chromium.launch({headless:true,executablePath:'/usr/bin/chromium',args:['--use-angle=swiftshader','--enable-unsafe-swiftshader','--disable-gpu-sandbox','--disable-breakpad']});
 let page=await browser.newPage({viewport:{width:1280,height:720}});const errors=[];page.on('pageerror',e=>errors.push(String(e)));
 let u='http://127.0.0.1:'+server.address().port;await page.goto(u+'/?stopAudit=1');await page.waitForFunction(()=>window.__stopPreview||document.querySelector('#status').textContent.includes('World unavailable'),{},{timeout:45000});
 let result=await page.evaluate(()=>({preview:window.__stopPreview||null,status:document.querySelector('#status').textContent,rendered:window.__rendered||0,webgl2:!!document.createElement('canvas').getContext('webgl2')}));
 if(result.preview?.status==='source_pavement_diagnostic'){
  await page.waitForFunction(()=>window.__rendered>0,{},{timeout:45000});result=await page.evaluate(()=>({preview:window.__stopPreview,status:document.querySelector('#status').textContent,rendered:window.__rendered||0,triangles:window.__qa?.worldTriangles}));assert.equal(result.preview.rows.length,4);assert.equal(result.preview.triangleCount,48);assert.ok(result.rendered>0)
 }else throw Error(JSON.stringify(result));
 console.log(JSON.stringify({result,errors}));
}finally{if(browser)await browser.close();server.close()}
})().catch(e=>{console.error(e);process.exitCode=1})

// node render.cjs: draws the concept pages at 200 percent, and names every text that is cut or leaves the window.
const {chromium}=require('playwright'),path=require('path');
(async()=>{const b=await chromium.launch(),p=await b.newPage({viewport:{width:960,height:620},deviceScaleFactor:2});
 p.on('pageerror',e=>{console.log('error',e.message);process.exitCode=1});
 for(const d of['a','b'])for(const s of['main','tail','browser']){await p.goto('file://'+path.join(__dirname,d+'.html')+'?s='+s);await p.evaluate(()=>document.fonts.ready);await p.waitForTimeout(150);
  const bad=await p.evaluate(()=>{const o=[],T=[];const w=document.createTreeWalker(document.body,4);while(w.nextNode()){const n=w.currentNode;if(!n.data.trim()||n.parentElement.closest('script,style'))continue;const r=document.createRange();r.selectNodeContents(n);const q=r.getBoundingClientRect(),t=n.data.trim().slice(0,30);
    if(q.left<0||q.top<0||q.right>960||q.bottom>620)o.push('outside: '+t);const c=n.parentElement;if(c.scrollWidth>c.clientWidth+1&&getComputedStyle(c).overflow=='hidden')o.push('cut: '+t);
    for(const[u,v]of T)if(q.left<v.right-1&&v.left<q.right-1&&q.top<v.bottom-4&&v.top<q.bottom-4)o.push('over: '+t+' / '+u);T.push([t,q])}for(const e of document.querySelectorAll('.card'))if(e.getBoundingClientRect().right>949)o.push('card past the margin');return o});
  await p.screenshot({path:path.join(__dirname,`${d}_${s}.png`)});console.log(d,s,bad.join(' | ')||'ok')}
 await b.close()})();

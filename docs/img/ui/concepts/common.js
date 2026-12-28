// Shared by the two concept pages. The waveforms are renders of the bundled presets (data.js).
const $=s=>document.querySelector(s), state=new URLSearchParams(location.search).get('s')||'main';
const MACROS=[['Punch',100],['Growl',25],['Drive',80],['Boost',82],['Flange',35]], LEN=460, NOTE=43.65;
const path=(c,w,h,g=.96)=>{const m=h/2,x=i=>((i+.5)/c.length*w).toFixed(1),k=m*g;
 return `M0 ${m}`+c.map((v,i)=>`L${x(i)} ${(m-k*v[0]).toFixed(1)}`).join('')+`L${w} ${m}`+c.map((v,i)=>`L${x(i)} ${(m-k*v[1]).toFixed(1)}`).reverse().join('')+'Z'};
const wave=(c,w,h,col,o='')=>`<svg width="${w}" height="${h}" ${o}><path d="${path(c,w,h)}" fill="${col}"/><rect y="${h/2-.5}" width="${w}" height="1" fill="${col}"/></svg>`;
const ICON={prev:'M10 3L5 8l5 5',next:'M6 3l5 5-5 5',down:'M3 6l5 5 5-5',right:'M6 3l5 5-5 5',undo:'M6 2L2 6l4 4M2 6h8c5 0 5 8 0 8H6',redo:'M10 2l4 4-4 4M14 6H6c-5 0-5 8 0 8h4',close:'M3 3l10 10M13 3L3 13',
 search:'M7 2a5 5 0 100 10A5 5 0 007 2M11 11l3.5 3.5',heart:'M8 14C-2 7 4 0 8 5c4-5 10 2 0 9z',out:'M2 8v6h12V8M8 10V2M4.5 5.5L8 2l3.5 3.5',dice:'M2 2h12v12H2zM5.4 5.5v-.1M8 8v-.1M10.6 10.6v-.1',menu:'M2 4h12M2 8h12M2 12h12',play:'M5 3l8 5-8 5z'};
const ic=(n,s=14,c='currentColor',f='none')=>`<svg width="${s}" height="${s}" viewBox="0 0 16 16" style="flex:none"><path d="${ICON[n]}" fill="${f}" stroke="${c}" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/></svg>`;
const mascot=s=>`<img src="../../../../plugin/Resources/mascot.svg" width="${s}" height="${s}">`;
const arc=(r,a,b,c)=>{const p=t=>[c+r*Math.sin(t),c-r*Math.cos(t)].map(v=>v.toFixed(2)).join(' ');return `M${p(a)}A${r} ${r} 0 ${b-a>Math.PI?1:0} 1 ${p(b)}`};
const knob=(v,s,val,by)=>{const c=s/2,r=c-5,a=-2.356,b=a+4.712*v,q=s/14,col=by?'#8a8a8a':'#ff6e00';
 return `<svg width="${s}" height="${s}"><path d="${arc(r,a,2.356,c)}" fill="none" stroke="#2e2e2e" stroke-width="${q}" stroke-linecap="round"/>${v>.01?`<path d="${arc(r,a,b,c)}" fill="none" stroke="${by?'#2e2e2e':'#471f00'}" stroke-width="${q+4}" stroke-linecap="round"/><path d="${arc(r,a,b,c)}" fill="none" stroke="${col}" stroke-width="${q}" stroke-linecap="round"/>`:''}
 <circle cx="${c}" cy="${c}" r="${r-q-2}" fill="#171717" stroke="#737373" stroke-width="2"/><path d="M${c+(r-q-6)*Math.sin(b)} ${c-(r-q-6)*Math.cos(b)}L${c+(r-q-6-s*.09)*Math.sin(b)} ${c-(r-q-6-s*.09)*Math.cos(b)}" stroke="#e6e6e6" stroke-width="3" stroke-linecap="round"/>
 ${val!==undefined?`<text x="${c}" y="${c+s*.055}" text-anchor="middle" fill="#e6e6e6" font-size="${s*.16}" font-family="Int">${val}</text>`:''}</svg>`};
// The pitch of the preset: 66 semitones down in 380 ms. shape() is the tension curve of the engine's envelope.
const TK=window.TENSION_K||10, shape=x=>x>=1?1:(1-Math.exp(-TK*x))/(1-Math.exp(-TK));
const hz=ms=>NOTE*2**(66/12*(1-shape(ms/380)));
const yHz=(f,h)=>h-h*Math.log(f/32)/Math.log(2700/32);
const pitch=(w,h,nodes=true)=>{let d='';for(let i=0;i<=300;i++){const t=LEN*(i/300)**2;d+=(i?'L':'M')+(t/LEN*w).toFixed(1)+' '+yHz(hz(t),h).toFixed(1)}
 const n=(x,y)=>`<circle cx="${x}" cy="${y}" r="6" fill="#000" stroke="#000" stroke-width="6"/><circle cx="${x}" cy="${y}" r="5" fill="#000" stroke="#ff6e00" stroke-width="2.5"/>`;
 return `<path d="${d}" fill="none" stroke="#000" stroke-width="6"/><path d="${d}" fill="none" stroke="#ff6e00" stroke-width="2.5"/>`+(nodes?n(0,yHz(hz(0),h))+n(380/LEN*w,yHz(NOTE,h)):'')};
// The big display: full wave, a lit part, pitch, sections, playhead.
const stage=(w,h,{c=DATA.kicks.raw_01.w,play=null,lit=null,nodes=true,marks=true,axis=true,dimmed=false}={})=>{const X=t=>t/LEN*w;
 let s=`<svg width="${w}" height="${h}"><defs><clipPath id="cp${w}${h}"><rect y="-5" width="${play!==null?X(play):0}" height="${h+10}"/></clipPath></defs>`;
 if(axis)for(const f of[50,100,500,1000,2000])s+=`<rect y="${yHz(f,h)}" width="${w}" height="1" fill="#242424"/><text x="${w+8}" y="${yHz(f,h)+4}" fill="#ff6e00" font-size="11" font-family="Int">${f<1e3?f:f/1e3+'k'}</text>`;
 if(axis)s+=`<text x="${w+8}" y="-6" fill="#ff6e00" font-size="11" font-family="Int">Hz</text>`;
 s+=`<path d="${path(c,w,h)}" fill="${lit||dimmed?'#383838':'#666'}"/>`;
 if(play!==null)s+=`<path d="${path(c,w,h)}" fill="#d4d4d4" clip-path="url(#cp${w}${h})"/>`;
 if(lit)s+=`<path d="${path(lit,w,h)}" fill="#d4d4d4"/>`;
 if(marks)for(const t of[3,170])s+=`<path d="M${X(t)} -18V${h}" stroke="#e6e6e6" stroke-dasharray="3 3"/>`;
 if(marks)for(const[n,x,a]of[['TOK',-6,'end'],['PUNCH',X(3)+7,'start'],['TAIL',X(170)+7,'start']])s+=`<text x="${x}" y="-7" text-anchor="${a}" fill="#e6e6e6" font-size="12" font-family="Disp">${n}</text>`;
 s+=pitch(w,h,nodes);
 if(play!==null)s+=`<rect x="${X(play)-1}" y="-4" width="2" height="${h+8}" fill="#ffe135"/>`;
 if(axis)for(const t of[0,100,200,300,400])s+=`<text x="${X(t)}" y="${h+17}" text-anchor="middle" fill="#a3a3a3" font-size="11" font-family="Int">${t}${t==400?' ms':''}</text>`;
 return s+'</svg>'};
const L=DATA.layers, flat=[[0,0],[0,0]];
const LAYERS=[['Tok','Click at the start',L.tick,1],['Punch','The hit',L.punch,1],['Tail','The note that rings',L.tail,1],['Rumble','Low end behind it',flat,0],['Bus','Everything together',DATA.kicks.raw_01.w,1]];
const FAM={hardstyle:'Hardstyle',rawstyle:'Rawstyle',hardcore:'Hardcore',uptempo:'Uptempo'}, cap=s=>s[0].toUpperCase()+s.slice(1);
const ORDER=['euphoric_01','raw_01','zaag_01','zaag_02','zaag_03','gabber_01','frenchcore_01','uptempo_01'];

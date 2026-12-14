#include "replay_script.hpp"

#ifndef WRAITH_VERSION
#define WRAITH_VERSION "dev"
#endif

#include <sstream>

namespace app {

// The replay client script: frames, events and the frame controls.
std::string replayScript()
{
    std::ostringstream js;
    js << "const c=document.getElementById('stage'),g=c.getContext('2d');";
    js << "const play=document.getElementById('play'),prev=document.getElementById('prev'),next=document.getElementById('next'),scrub=document.getElementById('scrub'),clock=document.getElementById('clock'),frame=document.getElementById('frame'),cells=document.getElementById('cells'),cellsCount=document.getElementById('cells-count');";
    js << "let i=0,playing=false,last=0,showCells=false;";
    js << "function setPlaying(next){playing=next;play.textContent=playing?'Pause':'Play';play.setAttribute('aria-pressed',String(playing));}";
    js << "function bounds(){let x0=1e9,x1=-1e9,z0=1e9,z1=-1e9;for(const f of frames)for(const p of f.players){x0=Math.min(x0,p.x);x1=Math.max(x1,p.x);z0=Math.min(z0,p.z);z1=Math.max(z1,p.z);}if(x0>x1)return{x0:-10,x1:10,z0:-10,z1:10};const pad=4;return{x0:x0-pad,x1:x1+pad,z0:z0-pad,z1:z1+pad};}";
    js << "const B=bounds();";
    js << "function draw(){g.fillStyle='#161b20';g.fillRect(0,0,c.width,c.height);const f=frames[i]||{t:0,players:[]};g.strokeStyle='#2b323a';g.lineWidth=1;for(let n=1;n<8;n++){const x=n*c.width/8,y=n*c.height/8;g.beginPath();g.moveTo(x,0);g.lineTo(x,c.height);g.moveTo(0,y);g.lineTo(c.width,y);g.stroke();}if(showCells){const alive=f.players.filter(p=>p.hp<0||p.hp>0.01);const hasBlue=alive.some(p=>p.team===0),hasRed=alive.some(p=>p.team===1);if(!hasBlue||!hasRed){cellsCount.textContent='map cells need both teams';}else{let bc=0,rc=0;const gw=16,gh=16;for(let row=0;row<gh;row++){for(let col=0;col<gw;col++){const x=B.x0+(col+.5)*(B.x1-B.x0)/gw,z=B.z0+(row+.5)*(B.z1-B.z0)/gh;let nb=1e9,nr=1e9;for(const p of alive){const dx=p.x-x,dz=p.z-z,d=dx*dx+dz*dz;if(p.team===0)nb=Math.min(nb,d);else if(p.team===1)nr=Math.min(nr,d);}if(nb<nr){bc++;g.fillStyle='rgba(121,167,255,.18)';g.fillRect(col*c.width/gw,row*c.height/gh,c.width/gw+1,c.height/gh+1);}else if(nr<nb){rc++;g.fillStyle='rgba(228,106,106,.18)';g.fillRect(col*c.width/gw,row*c.height/gh,c.width/gw+1,c.height/gh+1);}}}cellsCount.textContent='blue '+bc+' · red '+rc+' cells';}}else{cellsCount.textContent='map cells off';}const sx=c.width/(B.x1-B.x0),sz=c.height/(B.z1-B.z0);for(const p of f.players){const x=(p.x-B.x0)*sx,z=(p.z-B.z0)*sz;g.fillStyle=p.team===1?'#e06c75':p.team===0?'#79a7ff':'#77c7a8';g.beginPath();g.arc(x,z,6,0,Math.PI*2);g.fill();if(p.hp>=0){g.fillStyle='#f2f0e9';g.fillRect(x-8,z-14,16,3);g.fillStyle='#77c7a8';g.fillRect(x-8,z-14,16*Math.max(0,Math.min(1,p.hp)),3);}}clock.textContent=f.t.toFixed(1)+' s';frame.textContent='Frame '+(frames.length?i+1:0)+' / '+frames.length;scrub.value=i;scrub.setAttribute('aria-valuetext','Frame '+(frames.length?i+1:0)+' of '+frames.length+', '+f.t.toFixed(1)+' seconds');}";
    js << "function tick(now){if(playing&&frames.length){if(now-last>80){i=(i+1)%frames.length;last=now;}requestAnimationFrame(tick);}draw();}";
    js << "function stopAt(at){setPlaying(false);i=Math.max(0,Math.min(frames.length-1,at));draw();}";
    js << "const swingJump=document.getElementById('swing-jump');if(swingJump)swingJump.onclick=()=>stopAt(Number(swingJump.dataset.frame));";
    js << "play.onclick=()=>{setPlaying(!playing);if(playing){last=performance.now();requestAnimationFrame(tick);}};";
    js << "prev.onclick=()=>stopAt(i-1);next.onclick=()=>stopAt(i+1);";
    js << "cells.onclick=()=>{showCells=!showCells;cells.setAttribute('aria-pressed',String(showCells));draw();};";
    js << "scrub.oninput=()=>{setPlaying(false);i=+scrub.value;draw();};";
    js << "document.addEventListener('keydown',(event)=>{const tag=(event.target.tagName||'').toLowerCase();if(['button','input','select','textarea','summary'].includes(tag))return;if(event.key==='m'||event.key==='M'){event.preventDefault();cells.click();}else if(event.key==='ArrowLeft'){event.preventDefault();stopAt(i-1);}else if(event.key==='ArrowRight'){event.preventDefault();stopAt(i+1);}else if(event.key==='Home'){event.preventDefault();stopAt(0);}else if(event.key==='End'){event.preventDefault();stopAt(frames.length-1);}else if(event.key===' '){event.preventDefault();play.click();}});";
    js << "const timeline=document.getElementById('timeline'),span=Math.max(0.001,frames.length?frames[frames.length-1].t:0);for(const e of events){const b=document.createElement('button');b.type='button';b.className='event '+e.type;b.dataset.event=e.type;b.dataset.frame=e.frame;b.style.left='clamp(6px,'+Math.max(0,Math.min(100,e.t/span*100))+'%,calc(100% - 6px))';b.title=e.text+' at '+e.t.toFixed(1)+' s';b.setAttribute('aria-label',e.text+' at '+e.t.toFixed(1)+' seconds');b.onclick=()=>stopAt(e.frame);timeline.appendChild(b);}";
    js << "const marks=document.getElementById('marks');for(let n=0;n<frames.length;n++){if(frames.length>12&&n%Math.ceil(frames.length/12)!==0)continue;const m=document.createElement('button');m.type='button';m.className='mark';m.dataset.frame=n;m.textContent=frames[n].t.toFixed(1)+' s';m.setAttribute('aria-label','Jump to '+frames[n].t.toFixed(1)+' seconds');m.onclick=()=>stopAt(n);marks.appendChild(m);}";
    js << "const doctor=document.getElementById('doctor'),doctorLatest=document.getElementById('doctor-latest'),doctorError=document.getElementById('doctor-error'),doctorCause=document.getElementById('doctor-cause'),doctorRetry=document.getElementById('doctor-retry');";
    js << "const buildVersion='" << WRAITH_VERSION << "';";
    js << "function versionParts(value){return String(value||'').replace(/^v/,'').split('.').map((n)=>parseInt(n,10)||0);}";
    js << "function isNewer(remote,local){const a=versionParts(remote),b=versionParts(local);for(let n=0;n<Math.max(a.length,b.length);n++){if((a[n]||0)!==(b[n]||0))return (a[n]||0)>(b[n]||0);}return false;}";
    js << "async function checkLatest(){doctor.setAttribute('aria-busy','true');doctorRetry.hidden=true;doctorLatest.textContent='checking...';const control=typeof AbortController==='function'?new AbortController():null;const timer=setTimeout(()=>{if(control)control.abort();},4000);try{const r=await fetch('https://api.github.com/repos/ezurinho/combat-wraith/releases/latest',{headers:{Accept:'application/vnd.github+json'},signal:control?control.signal:undefined});if(!r.ok)throw new Error('GitHub returned '+r.status);const d=await r.json();const tag=String(d.tag_name||'unknown');doctorLatest.textContent=tag+(isNewer(tag,buildVersion)?' · newer release':' · up to date');}catch(e){doctorLatest.textContent='check failed';doctorCause.textContent='Cause: '+(e.name==='AbortError'?'release check timed out':e.message);doctorRetry.hidden=false;}finally{clearTimeout(timer);doctor.setAttribute('aria-busy','false');}}";
    js << "doctorRetry.onclick=()=>checkLatest();";
    js << "document.getElementById('doctor-open').onclick=()=>{doctor.hidden=false;document.getElementById('doctor-open').setAttribute('aria-expanded','true');checkLatest();};document.getElementById('doctor-close').onclick=()=>{doctor.hidden=true;document.getElementById('doctor-open').setAttribute('aria-expanded','false');document.getElementById('doctor-open').focus();};";
    js << "window.addEventListener('error',(e)=>{doctorError.textContent=e.message||'page error';doctorCause.textContent='Cause: '+e.message;});";
    js << "draw();";
    return js.str();
}

} // namespace app

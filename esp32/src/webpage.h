// The phone app served by the timer's hotspot (see webexport.cpp). One self-contained page, no internet needed.
#pragma once

static const char WEB_PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#0d0f11">
<title>Stage Timer</title>
<style>
:root{--bg:#0d0f11;--p1:#16191d;--p2:#1f2328;--ln:#2b3036;--tx:#eceff2;--dim:#8b939c;--or:#ff6b1a;--or2:#ff8a3d;--gn:#2fbf71;--rd:#ff4d4d}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;background:var(--bg);color:var(--tx);font:15px/1.4 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
body{background-image:linear-gradient(rgba(255,255,255,.025) 1px,transparent 1px),linear-gradient(90deg,rgba(255,255,255,.025) 1px,transparent 1px);background-size:24px 24px;min-height:100vh;padding-bottom:84px}
.mono{font-family:ui-monospace,"SF Mono",Menlo,Consolas,monospace}
header{position:sticky;top:0;z-index:5;background:rgba(13,15,17,.92);backdrop-filter:blur(8px);border-bottom:1px solid var(--ln);padding:12px 16px 10px;display:flex;align-items:center;gap:12px}
.logo{width:34px;height:34px;border-radius:50%;border:3px solid var(--or);position:relative;flex:none}
.logo:before,.logo:after{content:"";position:absolute;background:var(--or)}
.logo:before{left:50%;top:-7px;bottom:-7px;width:2px;margin-left:-1px}
.logo:after{top:50%;left:-7px;right:-7px;height:2px;margin-top:-1px}
.brand{font-weight:800;letter-spacing:.14em;text-transform:uppercase;font-size:15px}
.brand small{display:block;font-weight:600;letter-spacing:.08em;color:var(--dim);font-size:11px}
.stat{margin-left:auto;text-align:right;font-size:11px;color:var(--dim);letter-spacing:.06em;text-transform:uppercase}
.stat b{display:block;color:var(--tx);font-size:13px}
main{padding:14px 14px 0;max-width:640px;margin:0 auto}
h2{font-size:12px;letter-spacing:.18em;text-transform:uppercase;color:var(--or);margin:22px 4px 10px;display:flex;align-items:center;gap:8px}
h2:after{content:"";flex:1;height:1px;background:var(--ln)}
.seg{display:flex;background:var(--p1);border:1px solid var(--ln);border-radius:12px;padding:4px;gap:4px}
.seg button{flex:1;border:0;border-radius:9px;padding:10px;background:none;color:var(--dim);font-weight:700;letter-spacing:.1em;text-transform:uppercase;font-size:13px}
.seg button.on{background:var(--or);color:#111}
.drill{display:flex;gap:12px;align-items:center;background:var(--p1);border:1px solid var(--ln);border-left:3px solid var(--or);border-radius:12px;padding:12px 14px;margin:10px 0;cursor:pointer}
.drill .num{font:800 22px/1 ui-monospace,Menlo,monospace;color:var(--or);width:34px}
.drill .t{font-weight:700;font-size:16px}.drill .s{color:var(--dim);font-size:13px}
.tags{display:flex;flex-wrap:wrap;gap:6px;margin-top:6px}
.tag{font:600 11px/1 ui-monospace,Menlo,monospace;letter-spacing:.04em;background:var(--p2);border:1px solid var(--ln);color:var(--tx);border-radius:20px;padding:5px 9px}
.tag.o{border-color:var(--or);color:var(--or2)}
.chev{margin-left:auto;color:var(--dim);font-size:20px}
.card{background:var(--p1);border:1px solid var(--ln);border-radius:16px;padding:14px;margin:10px 0}
.lesson{position:fixed;inset:0;z-index:10;background:var(--bg);display:none;flex-direction:column}
.lesson.on{display:flex}
.lhead{display:flex;align-items:center;gap:10px;padding:12px 14px;border-bottom:1px solid var(--ln)}
.lhead .t{font-weight:800;font-size:17px;flex:1}
.ib{background:var(--p2);border:1px solid var(--ln);color:var(--tx);border-radius:10px;min-width:42px;height:40px;font-size:18px;font-weight:700}
.flash{flex:1;overflow:auto;padding:16px;display:flex;flex-direction:column;align-items:center}
.fc{width:100%;max-width:520px;background:#1b1f24;border:1px solid var(--ln);border-radius:18px;padding:18px;box-shadow:0 10px 30px rgba(0,0,0,.4);text-align:center}
.fc .k{font:700 12px/1 ui-monospace,Menlo,monospace;letter-spacing:.2em;color:var(--or)}
.fc img{width:100%;max-width:396px;aspect-ratio:2/1;margin:14px auto;display:block;image-rendering:auto}
.fc .x{font-size:20px;font-weight:700;line-height:1.35}
.fc .tip{color:var(--dim);font-size:13px;margin-top:12px}
.facts{text-align:left;margin-top:12px;display:grid;gap:8px}
.facts div{background:var(--p2);border-radius:10px;padding:8px 10px}
.facts span{display:block;font:600 10px/1.4 ui-monospace,Menlo,monospace;letter-spacing:.14em;color:var(--dim)}
.dots{display:flex;gap:6px;justify-content:center;margin:14px 0 4px}
.dots i{width:8px;height:8px;border-radius:4px;background:var(--ln)}.dots i.on{width:22px;background:var(--or)}
.lfoot{display:flex;gap:10px;padding:12px 14px calc(12px + env(safe-area-inset-bottom));border-top:1px solid var(--ln)}
.btn{display:inline-flex;align-items:center;justify-content:center;gap:8px;border:0;border-radius:12px;padding:13px 16px;font-weight:800;letter-spacing:.08em;text-transform:uppercase;font-size:13px;text-decoration:none;color:#111;background:var(--or)}
.btn.g{background:var(--p2);color:var(--tx);border:1px solid var(--ln)}
.btn.y{background:#e62117;color:#fff}
.btn.w{width:100%}
.row{display:flex;align-items:center;gap:12px;padding:12px 2px;border-bottom:1px solid var(--ln)}
.row:last-child{border-bottom:0}
.row label{flex:1;font-weight:600}.row label small{display:block;color:var(--dim);font-weight:400;font-size:12px}
input,select{background:var(--p2);border:1px solid var(--ln);color:var(--tx);border-radius:10px;padding:10px;font:600 15px ui-monospace,Menlo,monospace;min-width:0}
input[type=number]{width:96px;text-align:right}
input[type=text]{width:100%}
select{max-width:200px}
input[type=range]{width:150px;accent-color:var(--or);padding:0}
.sw{appearance:none;-webkit-appearance:none;width:52px;height:30px;border-radius:15px;background:var(--ln);position:relative;padding:0;border:0;flex:none}
.sw:before{content:"";position:absolute;width:24px;height:24px;border-radius:50%;background:#fff;top:3px;left:3px;transition:.15s}
.sw:checked{background:var(--or)}.sw:checked:before{left:25px}
.val{font:700 14px ui-monospace,Menlo,monospace;color:var(--or2);width:58px;text-align:right}
nav{position:fixed;left:0;right:0;bottom:0;z-index:6;display:flex;background:rgba(13,15,17,.96);border-top:1px solid var(--ln);padding:6px 6px calc(6px + env(safe-area-inset-bottom))}
nav button{flex:1;background:none;border:0;color:var(--dim);padding:8px 0;font:700 11px/1.2 system-ui;letter-spacing:.12em;text-transform:uppercase}
nav button svg{display:block;margin:0 auto 4px;width:24px;height:24px}
nav button.on{color:var(--or)}
.toast{position:fixed;left:50%;bottom:96px;transform:translateX(-50%) translateY(20px);background:var(--gn);color:#06140c;font-weight:800;padding:10px 18px;border-radius:24px;opacity:0;transition:.2s;z-index:20;letter-spacing:.05em}
.toast.on{opacity:1;transform:translateX(-50%)}
.toast.bad{background:var(--rd);color:#fff}
table{width:100%;border-collapse:collapse;font-size:13px}
td{padding:10px 4px;border-bottom:1px solid var(--ln)}td.n{text-align:right;font-family:ui-monospace,Menlo,monospace}
td .s{color:var(--dim);font-size:11px}
.grid2{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.note{color:var(--dim);font-size:12px;margin:8px 4px}
.hide{display:none!important}
.modal{position:fixed;inset:0;z-index:30;background:rgba(0,0,0,.7);display:none;align-items:flex-end;justify-content:center}
.modal.on{display:flex}
.sheet{background:var(--p1);border:1px solid var(--ln);border-radius:18px 18px 0 0;padding:20px 18px calc(20px + env(safe-area-inset-bottom));width:100%;max-width:560px}
.sheet h3{margin:0 0 8px;font-size:18px}.sheet p{color:var(--dim);margin:0 0 14px}
.sheet .btn{margin-top:8px}
#intro{position:fixed;inset:0;z-index:50;background:#1b1f24;overflow:hidden;display:flex;align-items:center;justify-content:center;transition:opacity .4s}
#intro.out{opacity:0;pointer-events:none}
#intro::after{content:"";position:absolute;inset:0;pointer-events:none;background-image:linear-gradient(rgba(236,239,242,.04) 1px,transparent 1px),linear-gradient(90deg,rgba(236,239,242,.04) 1px,transparent 1px);background-size:32px 32px}
#iw{position:relative;width:320px;height:480px;flex:none}
#iw>*,#ikick>*{position:absolute}#iw img{display:block;mix-blend-mode:lighten}
#iw .a{opacity:0;animation-fill-mode:forwards;animation-timing-function:cubic-bezier(.2,.8,.2,1)}
#ish{left:-6px;top:196px;width:264px;height:132px;animation:inl .8s .2s}
#itg{left:56px;top:208px;width:264px;height:132px;animation:inr .8s .35s}
#ign{left:0;top:320px;height:3px;width:320px;background:#8b939c;border-radius:2px;transform-origin:left;animation:grow .6s 0s}
#ilz{left:0;top:0;width:320px;height:480px;overflow:visible}
#ilz line{stroke:#ff6b1a;stroke-width:2;stroke-dasharray:6 5;animation:fade .25s 2s forwards}
#iret{left:256px;top:283px;width:0;height:0}
#iret i{position:absolute;border:2px solid #ff6b1a;border-radius:50%;left:-45px;top:-45px;width:90px;height:90px;opacity:0;animation:ret .85s 1.15s forwards}
#iflash{left:181px;top:251px;width:0;height:0}
#iflash i{position:absolute;left:-16px;top:-16px;width:32px;height:32px;border-radius:50%;background:#ff6b1a;opacity:0;animation:flash .3s 2s forwards}
#ihit{left:256px;top:283px;width:0;height:0}
#ihit b{position:absolute;left:-11px;top:-11px;width:22px;height:22px;opacity:0;animation:pop .35s 2s forwards}
#ihit b::before,#ihit b::after{content:"";position:absolute;left:9px;top:-3px;width:4px;height:28px;background:#ff6b1a;border-radius:2px;transform:rotate(45deg)}
#ihit b::after{transform:rotate(-45deg)}
#ihit i{position:absolute;border:3px solid #ff6b1a;border-radius:50%;left:-5px;top:-5px;width:10px;height:10px;opacity:0;animation:rip .7s 2s forwards}
#ikick{left:0;top:0;width:320px;height:480px;animation:kick .35s 2s}
.ittl{left:0;width:320px;text-align:center;font:800 48px/1 system-ui,sans-serif;letter-spacing:6px}
#it1{top:28px;color:#eceff2;animation:up .45s 2.35s}#it2{top:82px;color:#ff6b1a;animation:up .45s 2.53s}
#ibar{left:100px;top:148px;width:120px;height:4px;border-radius:2px;background:#ff6b1a;transform:scaleX(0);animation:bar .45s 2.75s forwards}
#isub{left:0;top:162px;width:320px;text-align:center;font:600 13px system-ui,sans-serif;letter-spacing:2px;color:#8b939c;animation:fadein .45s 2.95s}
#iclk{left:0;top:340px;width:320px;text-align:center;font:500 88px/1 ui-monospace,Menlo,Consolas,monospace;color:#eceff2;opacity:0}
#iclk.on{opacity:1}#iclk.hit{color:#ff6b1a}
#iskip{left:0;top:452px;width:320px;text-align:center;font-size:13px;color:#8b939c}
@keyframes inl{from{opacity:0;transform:translateX(-200px)}to{opacity:1;transform:none}}
@keyframes inr{from{opacity:0;transform:translateX(200px)}to{opacity:1;transform:none}}
@keyframes grow{from{opacity:1;transform:scaleX(0)}to{opacity:1;transform:scaleX(1)}}
@keyframes ret{0%{opacity:0;transform:scale(1)}30%{opacity:1}100%{opacity:1;transform:scale(.29)}}
@keyframes flash{0%{opacity:1;transform:scale(.2)}40%{opacity:1;transform:scale(1)}100%{opacity:0;transform:scale(1.4)}}
@keyframes pop{0%{opacity:1;transform:scale(2)}100%{opacity:1;transform:scale(1)}}
@keyframes rip{0%{opacity:.9}100%{opacity:0;width:110px;height:110px;left:-55px;top:-55px}}
@keyframes kick{0%{transform:translateX(-7px)}40%{transform:translateX(3px)}100%{transform:none}}
@keyframes up{from{opacity:0;transform:translateY(22px)}to{opacity:1;transform:none}}
@keyframes bar{to{opacity:1;transform:scaleX(1)}}
@keyframes fadein{to{opacity:1}}
@keyframes fade{to{opacity:0}}
.kgear{display:flex;align-items:center;gap:10px;padding:10px 14px}.kgear label{flex:1;font-weight:700}
.ki{background:var(--p1);border:1px solid var(--ln);border-radius:12px;padding:12px 14px;margin:8px 0}
.ki .t{font-weight:700;font-size:16px;display:flex;align-items:center;gap:8px}.ki .s{color:var(--dim);font-size:12px}
.ki .b{display:flex;gap:8px;margin-top:10px}.ki .b .btn{padding:9px 12px;font-size:12px}
.ki audio{width:100%;height:36px;margin-top:8px}
.tg{margin-left:auto;font:700 11px/1 ui-monospace,Menlo,monospace;letter-spacing:.06em;border-radius:20px;padding:6px 10px;background:var(--p2);color:var(--dim);border:1px solid var(--ln);white-space:nowrap}
.tg.o{background:var(--or);color:#111;border-color:var(--or)}.tg.g{background:var(--gn);color:#06140c;border-color:var(--gn)}
.chk{width:24px;height:24px;accent-color:var(--or);flex:none}
.restock{border-color:var(--or)}.restock li{margin:4px 0}
.chips{display:flex;flex-wrap:wrap;gap:8px;margin:8px 0}.chips button{background:var(--p2);border:1px solid var(--ln);color:var(--tx);border-radius:20px;padding:8px 14px;font-weight:700}
.chips button.on{background:var(--or);color:#111;border-color:var(--or)}
.tg.r{background:var(--rd);color:#fff;border-color:var(--rd)}
.pb{height:6px;background:var(--p2);border-radius:3px;margin:8px 0 4px;overflow:hidden}.pb i{display:block;height:100%}
.st4{display:grid;grid-template-columns:repeat(4,1fr);gap:6px;margin:8px 0}.st4 div{background:var(--p1);border:2px solid var(--ln);border-radius:12px;padding:8px 2px;text-align:center;font:700 10px/1.3 system-ui;letter-spacing:.06em;color:var(--dim)}
.st4 b{display:block;font-size:24px;letter-spacing:0}
.big{font:700 22px/1 ui-monospace,Menlo,monospace}
.q6{display:grid;grid-template-columns:repeat(5,1fr);gap:6px;margin-top:8px}.q6 .btn{padding:9px 0;font-size:12px}
.ckl{display:flex;align-items:center;gap:10px;padding:6px 0}
#safebody .frm input:not(.chk),#safebody .frm select{width:100%;max-width:none}
.frm{display:grid;gap:8px}.frm .r2{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.kseg button{letter-spacing:.02em;padding:10px 2px;font-size:11px;white-space:nowrap}
td.n{white-space:nowrap}
</style></head><body>
<div id="intro" class="hide"><div id="iw">
<div id="ikick"><div id="ign" class="a"></div><img id="ish" class="a" alt=""><img id="itg" class="a" alt="">
<svg id="ilz" viewBox="0 0 320 480"><line x1="181" y1="251" x2="181" y2="251"/></svg>
<div id="iret"><i></i></div><div id="iflash"><i></i></div><div id="ihit"><i></i><b></b></div></div>
<div id="it1" class="ittl a">STAGE</div><div id="it2" class="ittl a">TIMER</div><div id="ibar"></div>
<div id="isub" class="a">SHOT TIMER &middot; DRILLS &middot; SCORING</div>
<div id="iclk" class="mono">0.00</div><div id="iskip">tap to skip</div></div></div>
<header><div class="logo"></div><div class="brand">Stage Timer<small id="sub">Phone link</small></div>
<div class="stat"><span>Battery</span><b id="bat" class="mono">--</b></div></header>
<main>
<section id="t-drills">
<div class="seg" id="kseg"><button data-k="pistol" class="on">Pistol</button><button data-k="rifle">Rifle</button></div>
<div id="dlist"></div>
</section>
<section id="t-set" class="hide"><div id="sform"></div>
<div style="display:flex;gap:10px;margin:18px 0"><button class="btn w" id="save">Save to timer</button><button class="btn g" id="beep">Test beep</button></div>
<p class="note">Changes can't be saved while a string is running.</p>
<h2>Phone hotspot</h2><div class="card">
<p class="note" style="margin-top:0">For drill videos, the timer can join your phone's personal hotspot so your phone keeps its internet. Save the hotspot here, then on the timer pick Phone link, Join my phone's hotspot.</p>
<div class="row" style="flex-wrap:wrap"><label>Hotspot name</label><input type="text" id="hss" autocomplete="off" autocapitalize="off"></div>
<div class="row" style="flex-wrap:wrap"><label>Password <small id="hsn"></small></label><input type="text" id="hsp" autocomplete="off" autocapitalize="off" placeholder="unchanged"></div>
<button class="btn w" id="hsave" style="margin-top:10px">Save hotspot</button></div></section>
<section id="t-kit" class="hide">
<div class="seg kseg" id="kitseg"><button data-v="fix" class="on">Fix later</button><button data-v="stock">Supplies</button><button data-v="pack">Pack</button><button data-v="score">Scores</button><button data-v="gear">Gear</button></div>
<div id="kitbody"><p class="note">Loading...</p></div></section>
<section id="t-safe" class="hide">
<div class="seg kseg" id="safeseg"><button data-v="maint" class="on">Service</button><button data-v="inv">Inventory</button><button data-v="kits">Kits</button><button data-v="ammo">Ammo</button><button data-v="xls">Export</button></div>
<div id="safebody"><p class="note">Loading...</p></div></section>
<section id="t-hist" class="hide">
<h2>Export</h2><div class="grid2">
<a class="btn g" href="/strings.csv">History CSV</a><a class="btn g" href="/strings.json">History JSON</a>
<a class="btn g" href="/uspsa.csv">USPSA</a><a class="btn g" href="/ipsc.csv">IPSC</a><a class="btn g" href="/issf.csv">ISSF</a></div>
<p class="note">If a download does nothing, open this page in your normal browser (192.168.4.1) instead of the sign-in window.</p>
<h2>Recent strings</h2><div class="card" style="padding:4px 10px"><table id="htab"></table></div></section>
</main>
<div class="lesson" id="les"><div class="lhead"><button class="ib" id="lx">&#x2715;</button><div class="t" id="lt"></div></div>
<div class="flash" id="lf"><div class="fc" id="fc"></div><div class="dots" id="dots"></div></div>
<div class="lfoot"><button class="ib" id="lp">&#x2039;</button><a class="btn y" id="vid" target="_blank" rel="noopener" style="flex:1">&#9654; Videos</a><button class="ib" id="ln">&#x203A;</button></div></div>
<nav id="nav">
<button data-t="drills" class="on"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="12" cy="12" r="8"/><circle cx="12" cy="12" r="3"/><path d="M12 1v5M12 18v5M1 12h5M18 12h5"/></svg>Drills</button>
<button data-t="set"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><path d="M4 6h10M18 6h2M4 12h4M12 12h8M4 18h12M20 18h0"/><circle cx="16" cy="6" r="2"/><circle cx="10" cy="12" r="2"/><circle cx="18" cy="18" r="2"/></svg>Settings</button>
<button data-t="kit"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><rect x="3" y="7" width="18" height="13" rx="2"/><path d="M8 7V4h8v3M3 13h18"/></svg>Kit</button>
<button data-t="safe"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><rect x="3" y="3" width="18" height="17" rx="2"/><circle cx="12" cy="11.5" r="3.5"/><path d="M12 8v1M12 14v1M7 20v2M17 20v2"/></svg>Safe</button>
<button data-t="hist"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="12" cy="13" r="8"/><path d="M12 9v4l3 2M9 2h6"/></svg>History</button>
</nav>
<div class="toast" id="toast"></div>
<div class="modal" id="vm"><div class="sheet"><h3>Videos need your phone's internet</h3>
<p>You're on the timer's own Wi-Fi, which has no internet, so the video page can't load. Two ways to watch:</p>
<p><b style="color:var(--tx)">Best:</b> on the timer, open Settings, Phone link, Join my phone's hotspot. Set up the hotspot in this app's Settings tab first.</p>
<p><b style="color:var(--tx)">Or:</b> copy the link, leave the timer's Wi-Fi, and open it later.</p>
<button class="btn w" id="vcopy">Copy video link</button><button class="btn g w" id="vopen">Try to open anyway</button><button class="btn g w" id="vclose">Close</button></div></div>
<script>
const $=s=>document.querySelector(s),E=(t,c,h)=>{const e=document.createElement(t);if(c)e.className=c;if(h!=null)e.innerHTML=h;return e};
const esc=s=>String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
function toast(m,bad){const t=$('#toast');t.textContent=m;t.className='toast on'+(bad?' bad':'');clearTimeout(t._h);t._h=setTimeout(()=>t.className='toast',1800)}
fetch('/time?ms='+Date.now()+'&tz='+new Date().getTimezoneOffset(),{method:'POST'});
// ---- intro, once per browser session
function intro(ids){const I=$('#intro');if(!ids||sessionStorage.introSeen||!I)return;sessionStorage.introSeen=1;
let done=false,raf;const end=()=>{if(done)return;done=true;cancelAnimationFrame(raf);I.classList.add('out');setTimeout(()=>I.remove(),450)};
I.onclick=end;const W=$('#iw'),fit=()=>W.style.transform='scale('+Math.min(innerWidth/320,innerHeight/480)+')';fit();addEventListener('resize',fit);
let n=0;const go=()=>{if(++n<2)return;I.classList.remove('hide');const t0=performance.now(),C=$('#iclk');
 const L=$('#ilz line');const tick=t=>{const e=t-t0,k=Math.max(0,Math.min(1,(e-1150)/600)),q=1-(1-k)*(1-k);L.setAttribute('x2',181+75*q);L.setAttribute('y2',251+32*q);if(e>=1150&&e<2000){C.className='mono on';C.textContent=((e-1150)/1000).toFixed(2)}
 else if(e>=2000&&!C.classList.contains('hit')){C.className='mono on hit';C.textContent='0.85'}
 if(e>4700)return end();raf=requestAnimationFrame(tick)};raf=requestAnimationFrame(tick)};
[['#ish',ids[0]],['#itg',ids[1]]].forEach(([q,a])=>{const m=$(q);m.onload=go;m.onerror=end;m.src='/art/'+a+'.bmp'});
setTimeout(()=>{if(n<2)end()},2500)}
// ---- range kit
let K=null,kv='fix',kfix=0,kpm=0,kmatch='',kitem='Mag',kedit='';
const KITEMS=['Mag','Optic','Light','Holster','Firearm','Ammo','Battery','Other'];
function kload(){return fetch('/api/kit').then(r=>r.json()).then(k=>{K=k;kdraw()}).catch(()=>{})}
function kop(o){return fetch('/api/kit',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(o)})
 .then(r=>{if(!r.ok)return r.text().then(t=>{throw t});return r.json()}).then(k=>{K=k;kdraw()}).catch(e=>toast(typeof e=='string'?e:'Not saved',1))}
const pname=id=>(K.profiles.find(p=>p.id==id)||{}).name||'';
const dshort=ms=>ms?new Date(ms).toLocaleDateString(undefined,{weekday:'short',month:'short',day:'numeric'}):'';
const f2=(v,n)=>v==null?'':(+v).toFixed(n);
document.querySelectorAll('#kitseg button').forEach(b=>b.onclick=()=>{kv=b.dataset.v;kdraw()});
function gearBar(){return `<div class="card kgear"><label>Gear profile</label><select onchange="kop({op:'profile.select',id:+this.value})">${K.profiles.map(p=>`<option value="${p.id}"${p.id==K.active?' selected':''}>${esc(p.name)}</option>`).join('')}</select></div>`}
function kdraw(){if(!K)return;document.querySelectorAll('#kitseg button').forEach(b=>b.classList.toggle('on',b.dataset.v==kv));
let h='';
if(kv=='fix'){const open=K.issues.filter(i=>!i.done),fixed=K.issues.filter(i=>i.done);
 h+=gearBar()+`<h2>New flag</h2><div class="card frm"><div class="note" style="margin:0">Against: <b style="color:var(--tx)">${esc(K.stage||'no recent string')}</b> · ${esc(pname(K.active))}</div>
 <div class="chips">${KITEMS.map(x=>`<button class="${x==kitem?'on':''}" onclick="kitem='${x}';kdraw()">${x}</button>`).join('')}</div>
 <div class="r2"><input type="number" id="kn" placeholder="No. (e.g. 3)" min="0" max="99"><input type="text" id="kt" placeholder="What happened?"></div>
 <button class="btn w" onclick="kop({op:'issue.add',item:kitem+($('#kn').value>0?' '+$('#kn').value:''),text:$('#kt').value})">Flag it</button></div>
 <div class="seg" style="margin-top:14px"><button class="${kfix?'':'on'}" onclick="kfix=0;kdraw()">Open (${open.length})</button><button class="${kfix?'on':''}" onclick="kfix=1;kdraw()">Fixed (${fixed.length})</button></div>`;
 const L=kfix?fixed:open;
 h+=L.length?L.map(i=>`<div class="ki"><div class="t">${esc(i.item||'Issue')}${i.voice?'<span class="tg o">voice</span>':''}</div>
  <div class="s">${[i.stage,pname(i.profile),dshort(i.at)].filter(x=>x).map(esc).join(' · ')}</div>${i.text?`<div>${esc(i.text)}</div>`:''}
  ${i.voice?`<audio controls preload="none" src="/voice/${i.id}.wav"></audio>`:''}
  <div class="b"><button class="btn ${i.done?'g':''}" style="${i.done?'':'background:var(--gn);color:#06140c'}" onclick="kop({op:'issue.done',id:${i.id},done:${!i.done}})">${i.done?'Reopen':'&#10003; Fixed'}</button>
  <button class="btn g" onclick="if(confirm('Delete this flag?'))kop({op:'issue.del',id:${i.id}})">Delete</button></div></div>`).join(''):`<p class="note">${kfix?'Nothing fixed yet.':'No open items.'}</p>`}
else if(kv=='stock'){h+=`<div class="card restock"><b style="color:var(--or)">Before the next trip</b>${K.restock.length?'<ul style="margin:6px 0 0;padding-left:20px">'+K.restock.map(x=>`<li>${esc(x)}</li>`).join('')+'</ul>':'<div class="note">All stocked and charged.</div>'}</div>`;
 [[0,'Stock'],[1,'Charge']].forEach(([b,t])=>{h+=`<h2>${t}</h2>`+K.supplies.filter(x=>!!x.battery==!!b).map(x=>`<div class="ki" style="display:flex;align-items:center;gap:10px" onclick="kop({op:'supply.toggle',id:${x.id}})"><b style="flex:1">${esc(x.name)}</b>
  <span class="tg ${x.flagged?'o':''}">${x.flagged?(b?'CHARGE':'LOW'):(b?'Charged':'OK')}</span><button class="ib" onclick="event.stopPropagation();if(confirm('Remove ${esc(x.name).replace(/'/g,'')}?'))kop({op:'supply.del',id:${x.id}})">&#x2715;</button></div>`).join('')});
 h+=`<h2>Add</h2><div class="card frm"><input type="text" id="sn" placeholder="Name"><div class="r2"><button class="btn g" onclick="kop({op:'supply.add',name:$('#sn').value,battery:false})">To stock</button><button class="btn g" onclick="kop({op:'supply.add',name:$('#sn').value,battery:true})">To charge</button></div></div>`}
else if(kv=='pack'){const L=K.pack.filter(p=>!p.profile||p.profile==K.active),came=L.filter(p=>p.state);
 h+=gearBar()+`<div class="seg"><button class="${kpm?'':'on'}" onclick="kpm=0;kdraw()">Packing</button><button class="${kpm?'on':''}" onclick="kpm=1;kdraw()">Pack-up</button></div>`;
 if(!kpm){h+=`<p class="note">${came.length} of ${L.length} packed</p>`+L.map(p=>`<label class="ki" style="display:flex;align-items:center;gap:12px"><input type="checkbox" class="chk" ${p.state?'checked':''} onchange="kop({op:'pack.state',id:${p.id},state:this.checked?'packed':''})">
  <span style="flex:1"><b>${esc(p.name)}</b>${p.need&&!p.state?`<div style="color:var(--or2);font-size:12px">${esc(p.need)}</div>`:''}</span>${p.profile?'':'<span class="s" style="color:var(--dim);font-size:11px">every trip</span>'}
  <button class="ib" onclick="event.preventDefault();if(confirm('Remove from the list?'))kop({op:'pack.del',id:${p.id}})">&#x2715;</button></label>`).join('');
  h+=`<h2>Add</h2><div class="card frm"><input type="text" id="pn" placeholder="Name"><div class="r2"><button class="btn g" onclick="kop({op:'pack.add',name:$('#pn').value,profile:K.active})">This gear</button><button class="btn g" onclick="kop({op:'pack.add',name:$('#pn').value,profile:0})">Every trip</button></div></div>`}
 else{const back=came.filter(p=>p.state=='back').length;h+=`<p class="note">${back} of ${came.length} back in the bag</p>`+(came.length?came.map(p=>`<div class="ki"><div class="t">${esc(p.name)}</div><div class="r2" style="display:grid;grid-template-columns:1fr 1fr;gap:8px;margin-top:8px">
  <select onchange="if(this.value=='lent'){const w=prompt('Lent to whom?','');if(w!=null)kop({op:'pack.state',id:${p.id},state:'lent',lentTo:w});else kdraw()}else kop({op:'pack.state',id:${p.id},state:this.value})">
  ${[['packed','Not checked'],['back','Back in the bag'],['missing','Missing'],['used','Used up'],['lent','Lent out']].map(([v,t])=>`<option value="${v}"${p.state==v?' selected':''}>${t}</option>`).join('')}</select>
  <span class="tg ${p.state=='back'?'g':p.state=='packed'?'':'o'}" style="align-self:center;text-align:center">${p.state=='lent'?'Lent: '+esc(p.lentTo):p.state=='packed'?'to check':({back:'back',missing:'missing',used:'used up'})[p.state]}</span></div></div>`).join(''):'<p class="note">Nothing was marked as packed yet.</p>')+
  `<button class="btn w" style="margin-top:12px" onclick="if(confirm('Missing, used up and lent items become reminders on the next list. Start it?')){kpm=0;kop({op:'pack.next'})}">Start the next packing list</button>`}}
else if(kv=='score'){const M=K.matches;if(!M.length)h+='<p class="note">No matches yet. Strings get a match name in USPSA, IPSC and ISSF modes (Settings, Mode &amp; match).</p>';
 else{if(!M.find(m=>m.name==kmatch))kmatch=M[0].name;const m=M.find(x=>x.name==kmatch),sc=sid=>K.scores.find(s=>s.sid==sid)||{};
  let posted=0,pend=0,pts=0;m.stages.forEach(s=>{const c=sc(s.sid);if(c.state=='posted'){posted++;pts+=+c.points||0}if(c.state=='pending')pend++});
  h+=`<div class="card kgear"><label>Match</label><select onchange="kmatch=this.value;kdraw()">${M.map(x=>`<option${x.name==kmatch?' selected':''}>${esc(x.name)}</option>`).join('')}</select></div>
  <p class="note">${m.stages.length} stages · ${posted} posted · ${pend} pending${posted?' · '+pts.toFixed(2)+' pts':''}</p>
  <div class="card" style="padding:4px 10px"><table>${m.stages.map(s=>{const c=sc(s.sid);return `<tr onclick="kedit=kedit=='${s.sid}'?'':'${s.sid}';kdraw()"><td><b>${esc(s.stage)}</b><div class="s">${s.pts!=null?f2(s.pts,0)+' pts':''}${s.hf!=null?' · HF '+f2(s.hf,4):''}</div></td><td class="n">${f2(s.time,2)} s</td>
   <td class="n">${c.state=='posted'?`<span class="tg g">${c.hf?'HF '+f2(c.hf,4):''}${c.points?' '+f2(c.points,2)+' pts':''}${c.place?' #'+c.place:''}</span>`:c.state=='pending'?'<span class="tg o">pending</span>':'<span class="tg">enter</span>'}</td></tr>`+
   (kedit==s.sid?`<tr><td colspan="3"><div class="frm"><select id="es">${[['','Not entered'],['pending','Score pending'],['posted','Posted']].map(([v,t])=>`<option value="${v}"${(c.state||'')==v?' selected':''}>${t}</option>`).join('')}</select>
   <div class="r2"><input type="number" step="0.0001" id="eh" placeholder="Hit factor" value="${c.hf||''}"><input type="number" step="0.01" id="ep" placeholder="Stage points" value="${c.points||''}"></div>
   <div class="r2"><input type="number" id="epl" placeholder="Place" value="${c.place||''}"><input type="text" id="en" placeholder="Note" value="${esc(c.note||'')}"></div>
   <button class="btn w" onclick="let st=$('#es').value;if(!st&&($('#eh').value||$('#ep').value))st='posted';kedit='';kop({op:'score.set',sid:'${s.sid}',state:st,hf:+$('#eh').value||0,points:+$('#ep').value||0,place:+$('#epl').value||0,note:$('#en').value})">Save</button></div></td></tr>`:'')}).join('')}</table></div>
  <a class="btn g w" style="margin-top:10px" href="/scorecard.csv?match=${encodeURIComponent(kmatch)}">Export scorecard CSV</a>
  <p class="note">Tap a stage to enter the posted score, or mark it pending.</p>`}}
else if(kv=='gear'){h+='<h2>Gear profiles</h2>'+K.profiles.map(p=>`<div class="ki" style="display:flex;gap:8px;align-items:center"><input type="radio" class="chk" name="gp" ${p.id==K.active?'checked':''} onchange="kop({op:'profile.select',id:${p.id}})">
  <input type="text" value="${esc(p.name)}" onchange="kop({op:'profile.rename',id:${p.id},name:this.value})"><button class="ib" onclick="if(confirm('Delete this profile? Its pack items become every-trip items.'))kop({op:'profile.del',id:${p.id}})">&#x2715;</button></div>`).join('')+
  `<div class="card frm"><input type="text" id="gn" placeholder="New profile, e.g. PCC or 22 trainer"><button class="btn w" onclick="kop({op:'profile.add',name:$('#gn').value})">Add profile</button></div>
  <p class="note">The profile picks the pack list and is saved with each flag.</p>`+(CRASH?`<h2>Last restart</h2><div class="card" style="font:12px/1.5 ui-monospace,Menlo,monospace;word-break:break-all">${esc(CRASH)}</div><p class="note">Send this to whoever maintains the firmware if the timer restarts on its own.</p>`:'')}
$('#kitbody').innerHTML=h}
setInterval(()=>{if(!$('#t-kit').classList.contains('hide')&&!document.activeElement.matches('input,select'))kload()},8000);
// ---- gun safe
let SF=null,sv='maint',skind='firearm',sopen=0,sedit=0;
const SKINDS=[['firearm','Firearms'],['accessory','Accessories'],['gear','Gear']];
function sload(){return fetch('/api/safe').then(r=>r.json()).then(k=>{SF=k;sdraw()}).catch(()=>{})}
function sop(o){return fetch('/api/safe',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(o)})
 .then(r=>{if(!r.ok)return r.text().then(t=>{throw t});return r.json()}).then(k=>{SF=k;sdraw()}).catch(e=>toast(typeof e=='string'?e:'Not saved',1))}
document.querySelectorAll('#safeseg button').forEach(b=>b.onclick=()=>{sv=b.dataset.v;sopen=sedit=0;sdraw()});
const sitem=id=>SF.items.find(i=>i.id==id),sammo=id=>SF.ammo.find(a=>a.id==id);
const ititle=i=>i?(i.name||[i.make,i.model].filter(x=>x).join(' ')||'Item'):'';
const atitle=a=>a?[a.cal,a.name].filter(x=>x).join(' ')||'Ammo':'';
const nf=n=>(+n||0).toLocaleString();
const v=id=>{const e=$('#'+id);return e?e.value.trim():''},vi=id=>parseInt(v(id))||0;
const DUEC={due:'var(--rd)',soon:'var(--or)',ok:'var(--gn)'},DUET={due:'DUE',soon:'SOON',ok:'OK'},DUEG={due:'r',soon:'o',ok:'g'};
function kitSel(){return `<div class="card kgear"><label>Count rounds for</label><select onchange="sop({op:'kit.select',id:+this.value})"><option value="0">Nothing (off)</option>${SF.kits.map(k=>`<option value="${k.id}"${k.id==SF.active?' selected':''}>${esc(k.name)}</option>`).join('')}</select></div>`}
function taskHtml(t,showItem){const it=sitem(t.item);let sub=[];if(t.everyRounds)sub.push(nf(t.roundsSince)+' / '+nf(t.everyRounds)+' rds');if(t.everyDays)sub.push((t.daysSince>=0?t.daysSince:'?')+' / '+t.everyDays+' days');
 let h=`<div class="ki">${showItem&&it?`<div class="s">${esc(ititle(it))}</div>`:''}<div class="t">${esc(t.name)}<span class="tg ${DUEG[t.due]}">${DUET[t.due]}</span></div>
 <div class="pb"><i style="width:${Math.min(100,t.progress*100)}%;background:${DUEC[t.due]}"></i></div><div class="s">${sub.join(' · ')}${t.lastAt?' · last done '+dshort(t.lastAt):''}</div>
 <div class="b"><button class="btn" style="background:var(--gn);color:#06140c" onclick="if(confirm('Mark ${esc(t.name).replace(/'/g,'')} done?')){const n=prompt('Note (optional)','');sop({op:'task.done',id:${t.id},note:n||''})}">&#10003; Done</button>
 <button class="btn g" onclick="sedit=sedit==${t.id}?0:${t.id};sdraw()">Edit</button></div>`;
 if(sedit==t.id)h+=`<div class="frm" style="margin-top:10px"><input type="text" id="te${t.id}" value="${esc(t.name)}" placeholder="Task">
 <div class="r2"><input type="number" id="tr${t.id}" value="${t.everyRounds||''}" placeholder="Every … rounds"><input type="number" id="td${t.id}" value="${t.everyDays||''}" placeholder="Every … days"></div>
 <div class="r2"><button class="btn" onclick="sedit=0;sop({op:'task.set',id:${t.id},name:v('te${t.id}'),everyRounds:vi('tr${t.id}'),everyDays:vi('td${t.id}')})">Save</button><button class="btn g" onclick="if(confirm('Remove this task?')){sedit=0;sop({op:'task.del',id:${t.id}})}">Remove</button></div></div>`;
 return h+'</div>'}
function logHtml(l,showItem){const it=sitem(l.item);return `<div class="ki" style="display:flex;gap:10px;align-items:center"><div style="flex:1"><b>${showItem&&it?esc(ititle(it))+': ':''}${esc(l.text)}</b><div class="s">${[dshort(l.at),l.rounds?nf(l.rounds)+' rds':''].filter(x=>x).join(' · ')}</div></div>
 <button class="ib" onclick="if(confirm('Delete this log entry?'))sop({op:'log.del',id:${l.id}})">&#x2715;</button></div>`}
function itemForm(i,kind){const p=i?'e':'n',g=(i?i.kind:kind)=='gear';return `<div class="frm" style="margin-top:10px">
 <input type="text" id="${p}nm" placeholder="Name, e.g. ${kind=='firearm'?'Glock 34':kind=='accessory'?'RMR':'Belt'}" value="${esc(i?i.name:'')}">
 <div class="r2"><input type="text" id="${p}mk" placeholder="Make" value="${esc(i?i.make:'')}"><input type="text" id="${p}md" placeholder="Model" value="${esc(i?i.model:'')}"></div>
 ${g?'':`<div class="r2"><input type="text" id="${p}sn" placeholder="Serial" value="${esc(i?i.serial:'')}"><input type="text" id="${p}cl" placeholder="Caliber" value="${esc(i?i.cal:'')}"></div>
 <input type="number" id="${p}rd" placeholder="Rounds fired so far" value="${i&&i.rounds?i.rounds:''}">`}
 <input type="text" id="${p}nt" placeholder="Notes" value="${esc(i?i.notes:'')}">
 <button class="btn w" onclick="sop({op:'${i?'item.set':'item.add'}',${i?'id:'+i.id+',':''}kind:'${i?i.kind:kind}',name:v('${p}nm'),make:v('${p}mk'),model:v('${p}md'),serial:v('${p}sn'),cal:v('${p}cl'),rounds:vi('${p}rd'),notes:v('${p}nt')})${i?'.then(()=>{sedit=0})':''}">${i?'Save':'Add'}</button></div>`}
function kitForm(k){const id=k?k.id:0,acc=SF.items.filter(i=>i.kind!='firearm');return `<div class="frm" style="margin-top:10px">
 <input type="text" id="kn${id}" placeholder="Kit name, e.g. Carry Optics" value="${esc(k?k.name:'')}">
 <label class="s">Firearm</label><select id="kf${id}"><option value="0">None</option>${SF.items.filter(i=>i.kind=='firearm').map(i=>`<option value="${i.id}"${k&&k.firearm==i.id?' selected':''}>${esc(ititle(i))}</option>`).join('')}</select>
 <label class="s">Ammo</label><select id="ka${id}"><option value="0">None</option>${SF.ammo.map(a=>`<option value="${a.id}"${k&&k.ammo==a.id?' selected':''}>${esc(atitle(a))}</option>`).join('')}</select>
 <label class="s">Accessories &amp; gear</label>${acc.length?acc.map(i=>`<label class="ckl"><input type="checkbox" class="chk kc${id}" value="${i.id}"${k&&k.items.includes(i.id)?' checked':''}><span style="flex:1">${esc(ititle(i))}</span><span class="s">${i.kind}</span></label>`).join(''):'<p class="note">Add accessories and gear on the Inventory tab first.</p>'}
 <button class="btn w" onclick="sedit=0;sop({op:'kit.save',id:${id},name:v('kn${id}'),firearm:+$('#kf${id}').value,ammo:+$('#ka${id}').value,items:[...document.querySelectorAll('.kc${id}:checked')].map(c=>+c.value)})">Save kit</button>
 ${k?`<button class="btn g w" onclick="if(confirm('Delete this kit? The firearm, accessories and ammo stay in the safe.')){sedit=0;sop({op:'kit.del',id:${id}})}">Delete kit</button>`:''}</div>`}
function sdraw(){if(!SF)return;document.querySelectorAll('#safeseg button').forEach(b=>b.classList.toggle('on',b.dataset.v==sv));
let h='';const T=SF.tasks.slice().sort((a,b)=>b.progress-a.progress),low=SF.ammo.filter(a=>a.low>0&&a.count<=a.low);
if(sv=='maint'){const c=d=>SF.tasks.filter(t=>t.due==d).length;
 h+=`<div class="st4"><div style="${c('due')?'border-color:var(--rd);color:var(--rd)':''}"><b>${c('due')}</b>DUE</div><div style="${c('soon')?'border-color:var(--or);color:var(--or)':''}"><b>${c('soon')}</b>SOON</div><div style="${c('ok')?'border-color:var(--gn);color:var(--gn)':''}"><b>${c('ok')}</b>OK</div><div style="${low.length?'border-color:var(--or);color:var(--or)':''}"><b>${low.length}</b>AMMO LOW</div></div>`+kitSel();
 h+=T.length?'<h2>Most due first</h2>'+T.map(t=>taskHtml(t,true)).join(''):'<p class="note">No maintenance tasks yet. Add a firearm on the Inventory tab: it comes with Clean, Lubricate and Recoil spring tasks.</p>';
 if(SF.log.length)h+='<h2>Recent work</h2>'+SF.log.slice(0,10).map(l=>logHtml(l,true)).join('');
 h+=`<p class="note">Live-fire strings and counted shots add rounds to the selected kit's firearm and accessories, and take them off its ammo. Dry-fire drills don't count.</p>`}
else if(sv=='inv'){h+=`<div class="seg">${SKINDS.map(([k,t])=>`<button class="${k==skind?'on':''}" onclick="skind='${k}';sopen=sedit=0;sdraw()">${t} (${SF.items.filter(i=>i.kind==k).length})</button>`).join('')}</div>`;
 const L=SF.items.filter(i=>i.kind==skind);
 h+=L.map(i=>{const tk=T.filter(t=>t.item==i.id),worst=tk.find(t=>t.due!='ok'),kits=SF.kits.filter(k=>k.firearm==i.id||k.items.includes(i.id)).map(k=>k.name);
  let x=`<div class="ki"><div class="t" onclick="sopen=sopen==${i.id}?0:${i.id};sedit=0;sdraw()" style="cursor:pointer">${esc(ititle(i))}${worst?`<span class="tg ${DUEG[worst.due]}">${worst.due=='due'?'Due':'Soon'}: ${esc(worst.name)}</span>`:i.kind!='gear'?`<span class="tg">${nf(i.rounds)} rds</span>`:''}</div>
  <div class="s">${[i.name&&!i.name.includes(i.make)&&i.make,i.model,i.cal,i.serial&&'SN '+i.serial].filter(x=>x).map(esc).join(' · ')}</div>`;
  if(sopen==i.id){x+=`${i.notes?`<div style="margin-top:6px">${esc(i.notes)}</div>`:''}<div class="s" style="margin-top:6px">${i.kind!='gear'?nf(i.rounds)+' rounds · ':''}${kits.length?'Kits: '+kits.map(esc).join(', ')+' · ':''}added ${dshort(i.added)||'?'}</div>
   ${i.kind!='gear'?`<div class="q6">${[-50,50,100,200,500].map(n=>`<button class="btn g" onclick="sop({op:'item.rounds',id:${i.id},add:${n}})">${n>0?'+':''}${n}</button>`).join('')}</div>`:''}
   <div class="b"><button class="btn g" onclick="sedit=sedit==-${i.id}?0:-${i.id};sdraw()">Edit details</button><button class="btn g" onclick="if(confirm('Remove from the safe? Its tasks and log go too.'))sop({op:'item.del',id:${i.id}})">Remove</button></div>
   ${sedit==-i.id?itemForm(i):''}<h2>Maintenance</h2>${tk.map(t=>taskHtml(t,false)).join('')||'<p class="note">No tasks.</p>'}
   <div class="frm"><input type="text" id="tn${i.id}" placeholder="New task, e.g. Clean"><div class="r2"><input type="number" id="tr0${i.id}" placeholder="Every … rounds"><input type="number" id="td0${i.id}" placeholder="Every … days"></div>
   <button class="btn g w" onclick="sop({op:'task.add',item:${i.id},name:v('tn${i.id}'),everyRounds:vi('tr0${i.id}'),everyDays:vi('td0${i.id}')})">Add task</button></div>
   <h2>Work log</h2><div class="frm"><div style="display:flex;gap:8px"><input type="text" id="lg${i.id}" placeholder="What was done?"><button class="btn" onclick="sop({op:'log.add',item:${i.id},text:v('lg${i.id}')})">Log</button></div></div>
   ${SF.log.filter(l=>l.item==i.id).slice(0,15).map(l=>logHtml(l,false)).join('')}`}
  return x+'</div>'}).join('')||'<p class="note">Nothing here yet.</p>';
 h+=`<h2>Add ${({firearm:'a firearm',accessory:'an accessory',gear:'gear'})[skind]}</h2><div class="card">${itemForm(null,skind)}</div>`}
else if(sv=='kits'){h+=kitSel()+'<p class="note">A kit is a firearm saved with its accessories and ammo.</p>';
 h+=SF.kits.map(k=>{const f=sitem(k.firearm),a=sammo(k.ammo),acc=k.items.map(sitem).filter(x=>x).map(ititle);
  return `<div class="ki"><div class="t">${esc(k.name)}${k.id==SF.active?'<span class="tg g">IN USE</span>':''}</div><div class="s">${[f&&ititle(f),acc.join(', '),a&&atitle(a)+' ('+nf(a.count)+')'].filter(x=>x).map(esc).join(' · ')||'Empty'}</div>
  <div class="b">${k.id!=SF.active?`<button class="btn" onclick="sop({op:'kit.select',id:${k.id}})">Use this kit</button>`:''}<button class="btn g" onclick="sedit=sedit==${k.id}?0:${k.id};sdraw()">Edit</button></div>${sedit==k.id?kitForm(k):''}</div>`}).join('');
 h+=`<h2>New kit</h2><div class="card">${kitForm(null)}</div>`}
else if(sv=='ammo'){const tot=SF.ammo.reduce((s,a)=>s+a.count,0);
 h+=`<div class="card restock"><b class="big">${nf(tot)}</b> <span class="note">rounds on hand</span>${low.length?`<div style="color:var(--or);margin-top:6px">Low: ${low.map(a=>esc(atitle(a))).join(', ')}</div>`:''}</div>`;
 h+=SF.ammo.map(a=>{const lo=a.low>0&&a.count<=a.low;return `<div class="ki"><div class="t" onclick="sedit=sedit==${a.id}?0:${a.id};sdraw()" style="cursor:pointer"><span style="flex:1">${esc(a.cal||'Ammo')}<div class="s" style="font-weight:400">${esc(a.name)}</div></span><span class="big" style="color:${lo?'var(--or)':'var(--tx)'}">${nf(a.count)}</span></div>
  ${lo?`<span class="tg o" style="display:inline-block;margin-top:6px">LOW · warn at ${nf(a.low)}</span>`:''}
  <div class="q6">${[-100,-50,50,100,500].map(n=>`<button class="btn g" onclick="sop({op:'ammo.adj',id:${a.id},add:${n}})">${n>0?'+':''}${n}</button>`).join('')}</div>
  ${sedit==a.id?`<div class="frm" style="margin-top:10px"><div class="r2"><input type="text" id="ac${a.id}" value="${esc(a.cal)}" placeholder="Caliber"><input type="text" id="an${a.id}" value="${esc(a.name)}" placeholder="Load / brand"></div>
  <div class="r2"><input type="number" id="ak${a.id}" value="${a.count}" placeholder="On hand"><input type="number" id="al${a.id}" value="${a.low||''}" placeholder="Warn at or below"></div>
  <div class="r2"><button class="btn" onclick="sedit=0;sop({op:'ammo.set',id:${a.id},cal:v('ac${a.id}'),name:v('an${a.id}'),count:vi('ak${a.id}'),low:vi('al${a.id}')})">Save</button><button class="btn g" onclick="if(confirm('Remove this ammo?')){sedit=0;sop({op:'ammo.del',id:${a.id}})}">Remove</button></div></div>`:''}</div>`}).join('');
 h+=`<h2>Add ammo</h2><div class="card frm"><div class="r2"><input type="text" id="acn" placeholder="Caliber, e.g. 9mm"><input type="text" id="ann" placeholder="Load, e.g. 124 gr FMJ"></div>
 <div class="r2"><input type="number" id="akn" placeholder="Rounds on hand"><input type="number" id="aln" placeholder="Warn at or below"></div><button class="btn w" onclick="sop({op:'ammo.add',cal:v('acn'),name:v('ann'),count:vi('akn'),low:vi('aln')})">Add ammo</button></div>`}
else if(sv=='xls'){h+=`<h2>Spreadsheets</h2><p class="note">CSV files open in Excel, Numbers and Google Sheets.</p><div class="grid2">
 ${[['inventory','Inventory'],['maintenance','Maintenance'],['log','Work log'],['ammo','Ammo'],['kits','Kits']].map(([k,t])=>`<a class="btn g" href="/safe.csv?t=${k}">${t}</a>`).join('')}</div>
 <p class="note">If a download does nothing, open this page in your normal browser (192.168.4.1) instead of the sign-in window. The timer can also save all five to its SD card from Inventory or Service.</p>`}
$('#safebody').innerHTML=h}
setInterval(()=>{if(!$('#t-safe').classList.contains('hide')&&!document.activeElement.matches('input,select'))sload()},8000);
let LINK='ap',CRASH='';
function info(){fetch('/api/info').then(r=>r.json()).then(i=>{LINK=i.link||'ap';CRASH=i.crash||'';$('#bat').textContent=i.battery>=0?i.battery+'%':'USB';$('#sub').textContent=i.ssid+' · v'+i.ver;intro(i.intro)}).catch(()=>{})}
info();setInterval(info,15000);
document.querySelectorAll('nav button').forEach(b=>b.onclick=()=>{document.querySelectorAll('nav button').forEach(x=>x.classList.toggle('on',x==b));
['drills','set','kit','safe','hist'].forEach(t=>$('#t-'+t).classList.toggle('hide',t!=b.dataset.t));if(b.dataset.t=='hist')hist();if(b.dataset.t=='kit')kload();if(b.dataset.t=='safe')sload();if(b.dataset.t=='set')loadSet();scrollTo(0,0)});
// ---- drills
let D=[],kind='pistol',cur=null,ci=0;
fetch('/api/drills').then(r=>r.json()).then(d=>{D=d;list()});
document.querySelectorAll('#kseg button').forEach(b=>b.onclick=()=>{kind=b.dataset.k;document.querySelectorAll('#kseg button').forEach(x=>x.classList.toggle('on',x==b));list()});
const rds=d=>d.rds?d.rds+(d.rds==1?' rd':' rds'):'dry fire',par=d=>d.par>0?'par '+d.par.toFixed(2)+'s':'untimed';
function list(){const L=$('#dlist');L.innerHTML='';D.filter(d=>d.k==kind).forEach((d,i)=>{const e=E('div','drill',
`<div class="num">${String(i+1).padStart(2,'0')}</div><div><div class="t">${esc(d.n)}</div><div class="s">${esc(d.s)}</div>
<div class="tags"><span class="tag">${esc(d.dist)}</span><span class="tag">${rds(d)}</span><span class="tag o">${par(d)}</span></div></div><div class="chev">&#x203A;</div>`);
e.onclick=()=>openL(d,i);L.appendChild(e)})}
function openL(d,i){cur=d;cur.i=i;ci=0;$('#lt').textContent=d.n;$('#vid').href=d.v;$('#les').classList.add('on');show()}
function show(){const d=cur,n=d.steps.length+2,f=$('#fc');let h;
if(ci==0)h=`<div class="k">${d.k.toUpperCase()} DRILL ${String(d.i+1).padStart(2,'0')}</div><img src="/art/${d.art[0]}.bmp" alt=""><div class="x">${esc(d.s)}</div>
<div class="tags" style="justify-content:center;margin-top:12px"><span class="tag">${esc(d.dist)}</span><span class="tag">${rds(d)}</span><span class="tag o">${par(d)}</span></div>
<div class="facts"><div><span>TARGET</span>${esc(d.tgt)}</div><div><span>START</span>${esc(d.start)}</div><div><span>GOAL</span>${esc(d.goal)}</div></div>`;
else if(ci<=d.steps.length)h=`<div class="k">STEP ${ci} / ${d.steps.length}</div><img src="/art/${d.art[ci]}.bmp" alt=""><div class="x">${esc(d.steps[ci-1])}</div>`;
else h=`<div class="k">COACH'S TIP</div><img src="/art/${d.tipArt}.bmp" alt=""><div class="x">${esc(d.tip)}</div><div class="tip">Follow your range's rules. Wear eye and ear protection.</div>`;
f.innerHTML=h;$('#dots').innerHTML=Array.from({length:n},(_,k)=>`<i class="${k==ci?'on':''}"></i>`).join('');
$('#lp').disabled=ci==0;$('#ln').disabled=ci==n-1;$('#lf').scrollTop=0}
$('#vid').onclick=e=>{if(LINK!='ap')return;e.preventDefault();$('#vm').classList.add('on')};
$('#vclose').onclick=()=>$('#vm').classList.remove('on');
$('#vopen').onclick=()=>{$('#vm').classList.remove('on');window.open(cur.v,'_blank')};
$('#vcopy').onclick=()=>{const t=cur.v;const done=()=>toast('Link copied');if(navigator.clipboard&&navigator.clipboard.writeText)navigator.clipboard.writeText(t).then(done,()=>fb());else fb();
 function fb(){const a=E('textarea');a.value=t;document.body.appendChild(a);a.select();try{document.execCommand('copy');done()}catch(x){prompt('Copy this link',t)}a.remove()}};
$('#lx').onclick=()=>$('#les').classList.remove('on');
$('#lp').onclick=()=>{if(ci>0){ci--;show()}};$('#ln').onclick=()=>{if(ci<cur.steps.length+1){ci++;show()}};
let sx=null;$('#lf').addEventListener('touchstart',e=>sx=e.touches[0].clientX,{passive:true});
$('#lf').addEventListener('touchend',e=>{if(sx==null)return;const dx=e.changedTouches[0].clientX-sx;sx=null;if(Math.abs(dx)>50)(dx<0?$('#ln'):$('#lp')).click()});
// ---- settings
const MODES=['Shot timer','Shots fired counter','USPSA stage','IPSC stage','ISSF series','Practice drills'];
const S=[['Mode & match',[['appMode','Mode','sel',MODES.map((m,i)=>[i,m])],['match','Match or session name','text'],
 ['uspsaDiv','USPSA division','sel','Open,Limited,Limited Optics,Carry Optics,Production,Single Stack,Revolver,PCC'],['uspsaMajor','USPSA Major power factor','bool'],
 ['ipscDiv','IPSC division','sel','Open,Standard,Production,Production Optics,Classic,Revolver,Optics,PCC'],['ipscMajor','IPSC Major power factor','bool'],
 ['issfEvent','ISSF event','sel',[['rapid_fire','Rapid fire pistol'],['pistol_precision','25m pistol, precision'],['pistol_duel','25m pistol, rapid (duel)'],['standard','Standard pistol']]],
 ['issfLoad','ISSF load time','num','s',0,300,5],['counterGoal','Counter goal','num','shots',10,5000,10]]],
['Start signal & par',[['mode','Start signal','sel',[['RANDOM','Random delay'],['FIXED','Fixed delay'],['INSTANT','Instant'],['LISTEN','Listen only (no beep)']]],
 ['delayMin','Shortest delay','num','s',0,10,0.5],['delayMax','Longest delay','num','s',0,10,0.5],['delayFixed','Fixed delay','num','s',0,10,0.5],
 ['parOn','Par beeps','bool'],['pars','Par times','text','Seconds, comma separated: 2, 5, 8']]],
['Mic: live fire (timers, live drills)',[['threshold','Sensitivity','range','dB',-50,0,1,'Lower is more sensitive'],['micGain','Mic gain','range','dB',0,30,3]]],
['Mic: dry fire (dry-fire drills)',[['dryThr','Sensitivity','range','dB',-50,0,1],['dryGain','Mic gain','range','dB',0,30,3]]],
['Mic: shots counted',[['cntThr','Sensitivity','range','dB',-50,0,1],['cntGain','Mic gain','range','dB',0,30,3]]],
['Mic: voice notes',[['voiceGain','Mic gain','range','dB',0,30,3]]],
['Shot detection (every profile)',[['echo','Echo / recoil reject','num','ms',0,400,10],['echoLevel','Ignore quieter echoes','bool']]],
['Stopping',[['longStop','Hold to stop','bool'],['autoStop','Auto-stop after quiet','num','s (0 = off)',0,120,1],['maxShots','Stop after shots','num','0 = off',0,99,1]]],
['Sound',[['volume','Beep volume (start and par beeps)','range','%',0,100,5],['voiceVol','Voice note volume','range','%',0,100,5],['beepFreq','Pitch','num','Hz',500,4000,100],['beepDur','Length','num','ms',100,1000,50]]],
['Display',[['outdoor','Outdoor theme','bool'],['intro','Intro animation at power-on','bool'],['brightness','Brightness','range','%',10,100,5]]]];
let SET={};
function loadSet(){fetch('/api/settings').then(r=>r.json()).then(s=>{SET=s;form()});
 fetch('/api/hotspot').then(r=>r.json()).then(h=>{$('#hss').value=h.ssid;$('#hsn').textContent=h.saved?'Saved. Leave empty to keep it.':''})}
$('#hsave').onclick=()=>fetch('/api/hotspot',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({ssid:$('#hss').value,pass:$('#hsp').value})})
 .then(r=>{if(!r.ok)throw r;$('#hsp').value='';toast('Hotspot saved');loadSet()}).catch(()=>toast('Not saved',1));
function form(){const F=$('#sform');F.innerHTML='';S.forEach(([g,fs])=>{F.appendChild(E('h2',null,esc(g)));const c=E('div','card');
fs.forEach(([k,l,t,a,lo,hi,st,hint])=>{const r=E('div','row');let lab=`<label>${esc(l)}${t=='num'||t=='range'?`<small>${esc(hint||a||'')}</small>`:t=='text'&&a?`<small>${esc(a)}</small>`:''}</label>`;
let inp;const v=SET[k];
if(t=='bool'){inp=E('input','sw');inp.type='checkbox';inp.checked=!!v;inp.onchange=()=>SET[k]=inp.checked}
else if(t=='sel'){inp=E('select');const o=typeof a=='string'?a.split(',').map(x=>[x,x]):a;o.forEach(([val,txt])=>{const op=E('option',null,esc(txt));op.value=val;if(String(val)==String(v))op.selected=true;inp.appendChild(op)});
 inp.onchange=()=>SET[k]=typeof o[0][0]=='number'?+inp.value:inp.value}
else if(t=='range'){inp=E('input');inp.type='range';inp.min=lo;inp.max=hi;inp.step=st;inp.value=v;const vv=E('span','val',v+a);inp.oninput=()=>{SET[k]=+inp.value;vv.textContent=inp.value+(a=='%'?'%':' '+a)};vv.textContent=v+(a=='%'?'%':' '+a);
 r.innerHTML=lab;r.appendChild(inp);r.appendChild(vv);c.appendChild(r);return}
else if(t=='num'){inp=E('input');inp.type='number';inp.min=lo;inp.max=hi;inp.step=st;inp.value=v;inp.inputMode='decimal';inp.onchange=()=>SET[k]=+inp.value}
else{inp=E('input');inp.type='text';inp.value=v||'';inp.oninput=()=>SET[k]=inp.value;r.style.flexWrap='wrap'}
r.innerHTML=lab;r.appendChild(inp);c.appendChild(r)});F.appendChild(c)})}
$('#save').onclick=()=>fetch('/api/settings',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(SET)})
 .then(r=>{if(!r.ok)throw r;return r.json()}).then(s=>{SET=s;form();toast('Saved to the timer')}).catch(()=>toast("Not saved: a string is running",1));
$('#beep').onclick=()=>fetch('/api/beep',{method:'POST'}).then(()=>toast('Beep!'));
// ---- history
function hist(){fetch('/api/history').then(r=>r.json()).then(h=>{$('#htab').innerHTML=h.length?h.map(x=>`<tr><td><b>${esc(x.t)}</b><div class="s">${esc(x.m.toUpperCase())} · ${esc(x.d)}</div></td><td class="n">${x.n} sh</td><td class="n" style="color:var(--or2)">${esc(x.r)}</td></tr>`).join(''):'<tr><td>No strings yet.</td></tr>'})}
</script></body></html>)HTML";

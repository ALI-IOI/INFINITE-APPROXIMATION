/* A QR code that moves. Every dark square of the code is the front of a small cube: the cubes fold out of a turning
   drone (or the letters IOI, an open book, a snake in a figure eight), then lie down flat into the exact code and stay there long enough to be scanned.
   While it is flat only the colour moves, between two inks that are both dark enough to read. The corner squares, the
   four-module margin and dark on light are what readers rely on (ISO/IEC 18004), so those are never touched.
   QRLive.scene(matrix, "drone" | "ioi" | "book" | "snake") → {draw(ctx, x, y, size, seconds), length, flat}. No page
   needed: tests and the video maker use it too. On a page, every .qr-live with a drawn code in it (one square per path
   step, margin 4) comes alive by itself, and stays a plain code where scripts are off.
   This file is the same in all four sites. */
"use strict";
const QRLive=(()=>{
const LOOP=10, FLAT=6, PLATE="#F7F9FA";
// each shape brings its own inks: the resting one, the warm one, and paper for the book's pages (never while it is flat)
const INKS={drone:[[18,24,28],[138,54,0]],ioi:[[18,24,28],[138,54,0]],book:[[33,22,11],[122,14,18],[196,164,108]],snake:[[10,34,24],[16,84,54]]};
const ease=x=>{x=Math.max(0,Math.min(1,x)); return x*x*x*(x*(6*x-15)+10);}, mix=(a,b,k)=>a.map((v,i)=>v+(b[i]-v)*k), css=(c,l=1)=>`rgb(${c.map(v=>Math.round(Math.max(0,Math.min(255,v*l+(l>1?(l-1)*46:0))))).join(" ")})`;
/* the shapes: [x, y, z, warm, move(seconds) → [x,y,z] for the parts that turn]; x right, y down, z towards you */
function drone(){
  const v=[], add=(x,y,z,warm=0)=>v.push([x,y,z,warm]);
  for(let z=-4;z<=4;z++) for(let x=-2;x<=2;x++) for(let y=-1;y<=1;y++) if(!(Math.abs(z)===4&&(Math.abs(x)===2||y!==0))) add(x,y,z);
  add(0,1,5,1); add(0,2,4,1); add(-1,-2,-2,1); add(0,-2,-2,1); add(1,-2,-2,1);
  for(const sx of [-1,1]) for(const sz of [-1,1]){ const cx=9*sx, cz=8*sz;
    for(let i=3;i<=9;i++) add(i*sx,0,Math.round(i*8/9)*sz); add(cx,-1,cz); add(cx,1,cz); add(cx,-2,cz,1);
    for(let r=1;r<=5;r++) for(const half of [0,Math.PI]) { const from=half+(sx*sz>0?0:Math.PI/2); v.push([cx,-3,cz,1,t=>{const a=from+sx*sz*t*Math.PI*3.2; return [cx+Math.cos(a)*r,-3,cz+Math.sin(a)*r];}]); } }
  for(const sx of [-1,1]){ for(let z=-5;z<=5;z++) add(4*sx,5,z); for(const z of [-3,3]){add(3*sx,2,z); add(3*sx,3,z); add(4*sx,4,z);} }
  return v;
}
function ioi(){
  const rows=["#####..#########..#####","#####..#########..#####","..#....###...###....#..",".###...###...###...###.",".###...###...###...###.",".###...###...###...###.",".###...###...###...###.",".###...###...###...###.",".###...###...###...###.",".###...###...###...###.","..#....###...###....#..","#####..#########..#####","#####..#########..#####"], v=[];
  rows.forEach((r,y)=>[...r].forEach((c,x)=>{ if(c==="#") for(const z of [-.5,.5]) v.push([x-11,y-6,z,x>6&&x<16?1:0]); })); return v;
}
// an open book whose leaf turns over and over; the cover shows round the pages
function book(){
  const v=[], sag=x=>-Math.sin(Math.min(1,Math.abs(x)/9)*Math.PI*.8)*2.6+1;
  for(let z=-5;z<=5;z++){ for(const s of [-1,1]) for(let x=1;x<=8;x++) if(Math.abs(z)<5) v.push([x*s,sag(x),z,-1]); for(const s of [-1,1]) v.push([9*s,1.7,z,1]); v.push([0,1.7,z,1]); }
  for(const z of [-5,5]) for(let x=-8;x<=8;x++) if(x) v.push([x,1.7,z,1]);
  for(let z=-4;z<=4;z++) for(let r=1;r<=7;r++) v.push([r,-1,z,-1,t=>{const k=ease((t*.7%1)*1.15), a=Math.PI*k-Math.sin(Math.PI*k)*.35*(r/7); return [Math.cos(a)*r*1.05,sag(r)*.6-1-Math.sin(a)*r,z];}]);
  return v;
}
// the snake lies in a figure eight, one half over the other, and its head looks about
function snake(){
  const seen=new Set(), v=[], N=420, put=(x,y,z,w)=>{const k=[x,y,z].map(Math.round).join(); if(!seen.has(k)){seen.add(k); v.push([...k.split(",").map(Number),w]);}};
  for(let i=0;i<N;i++){ const a=Math.PI*.62+i/N*Math.PI*1.93, d=1+Math.sin(a)**2, x=13*Math.cos(a)/d, y=17*Math.sin(a)*Math.cos(a)/d, z=2.4*Math.sin(a), thick=1.15*Math.min(1,(N-i)/110);
    for(let dx=-1;dx<=1;dx++) for(let dy=-1;dy<=1;dy++) for(let dz=-1;dz<=1;dz++) if(Math.hypot(dx,dy,dz)<=thick) put(x+dx,y+dy,z+dz,Math.floor(i/26)%2); }
  const a=Math.PI*.62, d=1+Math.sin(a)**2, hx=13*Math.cos(a)/d, hy=17*Math.sin(a)*Math.cos(a)/d, hz=2.4*Math.sin(a);
  for(let x=0;x<=4;x++) for(let y=-1;y<=1;y++) for(let z=0;z<=2;z++) if(!(x===4&&y)) v.push([hx+x,hy+y,hz+z,1,t=>[hx+x,hy+y+Math.sin(t*4+x*.3)*.5,hz+z]]);
  return v;
}
const SHAPES={drone,ioi,book,snake};
function scene(M,shape){
  const [INK,EMBER,PAPER]=INKS[shape];
  const n=M.length, half=(n-1)/2, code=[]; M.forEach((r,y)=>r.forEach((on,x)=>{ if(on) code.push([x-half,y-half]); }));
  const byX=(a,b)=>a[0]-b[0]||a[1]-b[1], S=SHAPES[shape]().sort(byX); code.sort(byX);
  if(S.length>code.length) throw new Error("This shape needs more cubes than the code has");
  const cubes=code.map(([x,y],i)=>({x,y,s:S[Math.floor(i*S.length/code.length)],late:Math.abs(Math.sin(i*12.9898)*43758.5453)%1}));
  // the cubes' places at a moment: 0 is flat, 1 is the shape
  function at(t){
    t=((t%LOOP)+LOOP)%LOOP; const m=t-FLAT, going=LOOP-FLAT, yaw=m<=0?0:shape!=="drone"?(shape==="snake"?.6:.8)*Math.sin(Math.PI*2*ease(m/going)):Math.PI*2*ease(m/going)   /* only the drone turns right round: the others would be edge-on */, tilt=m<=0?0:(shape==="book"?.85:.5)*ease(m/1.1)*ease((going-m)/1.1);
    return {t,yaw,tilt,cubes:cubes.map(c=>{ const d=c.late*.35, k=m<=0?0:ease((m-d)/.95)*ease((going-m-(.35-d))/.95), s=c.s; let [sx,sy,sz]=s;
      if(s[4]) [sx,sy,sz]=s[4](t);
      const lift=Math.sin(Math.PI*k)*5*(c.late-.5);
      return {k,x:c.x+(sx-c.x)*k,y:c.y+(sy-c.y)*k+lift*.6,z:sz*k+lift,warm:s[3]*k,fx:c.x,fy:c.y}; })};
  }
  function draw(ctx,ox,oy,size,t){
    const u=size/(n+8), mx=ox+size/2, my=oy+size/2, f=at(t), cy=Math.cos(f.yaw), sy=Math.sin(f.yaw), cp=Math.cos(f.tilt), sp=Math.sin(f.tilt), flat=f.yaw===0&&f.tilt===0;
    ctx.fillStyle=PLATE; ctx.fillRect(ox,oy,size,size);
    // while flat, a warm ring runs outwards twice; the ink stays dark
    const tint=c=>{const w=c.k?0:Math.max(0,1-Math.abs(Math.hypot(c.fx,c.fy)-((f.t/3)%1*1.6-.3)*n*.75)/4); return c.warm<0?mix(INK,PAPER,-c.warm):mix(INK,EMBER,Math.max(c.warm,w));};
    if(flat){ for(const c of f.cubes){const x0=Math.round(mx+(c.x-.5)*u), y0=Math.round(my+(c.y-.5)*u); ctx.fillStyle=css(tint(c)); ctx.fillRect(x0,y0,Math.round(mx+(c.x+.5)*u)-x0,Math.round(my+(c.y+.5)*u)-y0);} return; }
    // turn about the upright axis, then tilt towards the viewer; every cube turns the same way, so the same three faces show
    const turn=(x,y,z)=>{const a=x*cy+z*sy, b=z*cy-x*sy; return [a,y*cp+b*sp,b*cp-y*sp];}, X=turn(.5,0,0), Y=turn(0,.5,0), Z=turn(0,0,.5);
    const faces=[[X,Y,Z,.78],[Y,Z,X,1.5],[Z,X,Y,1]].map(([N,A,B,l])=>{const s=N[2]<0?-1:1; return {N:N.map(v=>v*s),A,B,l};}).filter(q=>q.N[2]>1e-3);
    const P=f.cubes.map(c=>({c,p:turn(c.x,c.y,c.z)})).sort((a,b)=>a.p[2]-b.p[2]);
    for(const {c,p} of P){ const col=tint(c); for(const {N,A,B,l} of faces){ const q=(a,b)=>[mx+(p[0]+N[0]+A[0]*a+B[0]*b)*u,my+(p[1]+N[1]+A[1]*a+B[1]*b)*u];
      ctx.beginPath(); [[-1,-1],[1,-1],[1,1],[-1,1]].forEach(([a,b],i)=>{const [x,y]=q(a,b); i?ctx.lineTo(x,y):ctx.moveTo(x,y);}); ctx.closePath(); ctx.fillStyle=css(col,l); ctx.fill(); } }
  }
  return {draw,at,length:LOOP,flat:FLAT};
}
// a canvas that plays it: still for people who asked for less motion, and stopped while it can't be seen
function play(canvas,M,shape){
  const s=scene(M,shape), ctx=canvas.getContext("2d"), calm=matchMedia("(prefers-reduced-motion:reduce)"), root=document.documentElement, off=()=>calm.matches||held||root.matches(".jr-paused,.time-stopped");   // the site's own Pause motion
  let id=0, seen=false, held=false, from=null;
  const size=()=>{const w=Math.round(canvas.clientWidth*Math.min(2,devicePixelRatio||1))||600; if(canvas.width!==w) canvas.width=canvas.height=w;};
  const frame=now=>{ id=0; if(!canvas.isConnected) return stop(); size(); from??=now; s.draw(ctx,0,0,canvas.width,off()?0:(now-from)/1000); go(); };
  const go=()=>{ if(!id&&seen&&!off()) id=requestAnimationFrame(frame); }, once=()=>{from=null; if(!id) id=requestAnimationFrame(frame);};
  const io=new IntersectionObserver(e=>{seen=e[0].isIntersecting; go();}), ro=new ResizeObserver(once), mo=new MutationObserver(()=>{if(off()!==was){was=off(); once();}}); let was=off(); mo.observe(root,{attributes:true,attributeFilter:["class"]}); io.observe(canvas); ro.observe(canvas); calm.addEventListener("change",once);
  const stop=()=>{io.disconnect(); ro.disconnect(); mo.disconnect(); calm.removeEventListener("change",once); cancelAnimationFrame(id);};
  once(); return {stop,hold(on){held=on; once();}};
}
// a code already drawn on the page: read its squares, lay the moving one over it, and offer to hold it still
function wake(box){
  const svg=box.querySelector("svg"), path=svg?.querySelector("path"), n=svg?svg.viewBox.baseVal.width-8:0; if(!path||!(n>=21)) return;
  const M=Array.from({length:n},()=>new Array(n).fill(0)); for(const [,x,y] of path.getAttribute("d").matchAll(/M(\d+) (\d+)h1v1h-1z/g)) M[y-4][x-4]=1;
  const c=document.createElement("canvas"), hold=box.parentElement.querySelector("[data-qr-hold]"); c.setAttribute("aria-hidden","true"); box.append(c);
  const p=play(c,M,box.dataset.shape); if(hold){ hold.hidden=matchMedia("(prefers-reduced-motion:reduce)").matches; hold.addEventListener("click",()=>{const on=hold.getAttribute("aria-pressed")!=="true"; hold.setAttribute("aria-pressed",String(on)); p.hold(on);}); }
}
if(typeof document!=="undefined"){ const all=()=>document.querySelectorAll(".qr-live").forEach(wake); document.readyState==="loading"?document.addEventListener("DOMContentLoaded",all):all(); }
return {scene,play,wake,LOOP,FLAT};
})();

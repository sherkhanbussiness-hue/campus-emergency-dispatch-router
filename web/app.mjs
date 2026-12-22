import {route} from "./router.mjs";
import {makeMap} from "./map.mjs";
const $=id=>document.getElementById(id);
const shapes={
  windows:'<path fill="currentColor" stroke="none" d="M2 4l9-1v8H2zm11-1.3L22 1v10h-9zM2 13h9v8l-9-1zm11 0h9v10l-9-1.7z"/>',
  github:'<path d="M9 22v-4c-4 1.2-4-2-6-2m12 6v-4c0-1-.3-1.5-.8-2 3-.35 6-1.6 6-6 0-1.5-.5-2.5-1.4-3.5.2-1 .2-2.3-.3-3.5-1.7 0-3.4 1-4 1.4a12 12 0 0 0-5 0C8.5 3.8 7 3 5.5 3 5 4.2 5 5.5 5.2 6.5 4.3 7.5 3.8 8.5 3.8 10c0 4.4 3 5.65 6 6-.5.5-.8 1-.8 2"/>',
  arrow:"M5 19L19 5M6 5H19V18", down:"M6 9l6 6 6-6",swap:"M7 3v18M3 7l4-4 4 4M17 21V3M13 17l4 4 4-4",
  reset:"M3 4v6h6M3 10a9 9 0 1 1 2 8",
  origin:'<circle cx="12" cy="12" r="8"/><circle cx="12" cy="12" r="3" fill="currentColor"/>',
  pin:'<path d="M12 22S4 14 4 9a8 8 0 0 1 16 0c0 5-8 13-8 13Z"/><circle cx="12" cy="9" r="2.5"/>',
  route:'<circle cx="5" cy="18" r="3"/><circle cx="19" cy="6" r="3"/><path d="M8 18h10a3 3 0 0 0 0-6H6a3 3 0 0 1 0-6h10"/>',
  block:'<circle cx="12" cy="12" r="9"/><path d="M6 6l12 12"/>',
  traffic:"M4 18v-4m5 4V9m6 9V5m5 13V2",undo:"M9 4 3 10l6 6M3 10h12a6 6 0 0 1 5 9",redo:"M15 4l6 6-6 6m6-6H9a6 6 0 0 0-5 9",
  plus:"M12 5v14M5 12h14",minus:"M5 12h14",fit:"M3 9V3h6M15 3h6v6M21 15v6h-6M9 21H3v-6",
  step:"M5 5l10 7-10 7zM19 5v14",play:'<path fill="currentColor" d="M6 4l13 8-13 8Z"/>',
  pause:'<path stroke-width="4" d="M8 5v14M16 5v14"/>'
};
function icon(name) {
  const d=shapes[name];
  return '<svg aria-hidden="true" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round" stroke-linecap="round">'+
    (d.startsWith("<")?d:'<path d="'+d+'"/>')+'</svg>';
}
document.querySelectorAll("[data-i]").forEach(el=>el.innerHTML=icon(el.dataset.i));
const response=await fetch("./campus.json");
if(!response.ok) throw new Error("Campus data unavailable");
const original=await response.json();
let map=structuredClone(original), mode="route", algorithm=1, results=[], index=0, timer=null;
const svg=$("map"), view=makeMap(svg,map), undo=[], redo=[];
const names=["Dijkstra","A* Euclidean","A* Manhattan"];
const edge=id=>map.edges.find(e=>e.id===id);
const node=id=>map.nodes.find(n=>n.id===id);
const current=()=>results[algorithm];
const finish=()=>current().events.length-1;
const fmt=r=>Number.isFinite(r.cost)?r.cost.toFixed(1):"—";
const from=$("from"), to=$("to");
for (const n of map.nodes) for (const el of [from,to]) el.add(new Option(n.name,n.id));
from.value="N16"; to.value="N10";

function render() {
  const r=current();
  const step=r.events[index];
  $("trace").max=finish(); $("trace").value=index;
  $("count").textContent=step.kind+" "+step.node+" · "+(index+1)+" / "+r.events.length;
  $("play").innerHTML=timer?'<i>'+icon("pause")+'</i>Pause':'<i>'+icon("play")+'</i>Play search';
  view.draw(r,index,from.value,to.value);
}
function pause() { clearInterval(timer); timer=null; }
function refresh() {
  pause();
  results=names.map((_,i)=>route(map,from.value,to.value,i));
  const r=current(), ok=Number.isFinite(r.cost);
  index=finish();
  $("time").innerHTML=ok?fmt(r)+" <em>s</em>":"No route";
  $("distance").innerHTML=ok?r.length.toLocaleString("en-US")+" <em>m</em>":"—";
  $("algorithms").innerHTML=results.map((v,i)=>'<button data-algo="'+i+'" aria-pressed="'+(i===algorithm)+'"><span>'+names[i]+'</span><span>'+fmt(v)+'</span><span>'+v.expanded+'</span></button>').join("");
  const delta=results[0].expanded-r.expanded;
  let info="Dijkstra finds a fastest route without a heuristic.";
  if (algorithm===1) info=delta>0?"A* finds the same travel time as Dijkstra with "+delta+" fewer "+(delta===1?"expansion.":"expansions."):"Euclidean distance is a lower bound on travel time when divided by the maximum speed.";
  if (algorithm===2) info="Manhattan distance can overestimate travel time on diagonal roads.";
  $("explain").textContent=ok?info:"This destination is isolated. Reopen a blocked road or reset the map.";
  $("undo").disabled=!undo.length;
  $("redo").disabled=!redo.length;
  const css=document.documentElement.style;
  css.setProperty("--route",algorithm===2?"#c77dbb":"#b8f34a");
  css.setProperty("--frontier",algorithm===0?"#b4a9ff":"#7fe3f5");
  css.setProperty("--visit",algorithm===0?"#6b5bd2":"#1f8fb0");
  render();
}
function changeMode(next) {
  mode=next;
  for(const button of $("modes").children) button.setAttribute("aria-pressed",String(mode===button.dataset.mode));
  $("hint").textContent=mode==="block"?"Select a road to close or reopen it":mode==="traffic"?"Select a road to cycle traffic · 1× → 2× → 3×":"";
}
function edit(id,kind) {
  const e=edge(id);
  const before={blocked:e.blocked,traffic:e.traffic},after={...before};
  if (kind==="block") after.blocked=!before.blocked;
  if (kind==="traffic") after.traffic=before.traffic>=3?1:before.traffic+1;
  undo.push({id,before,after});
  redo.length=0; Object.assign(e,after); refresh();
}
function history(source,target,key) {
  if(!source.length) return;
  const entry=source.pop();
  Object.assign(edge(entry.id),entry[key]); target.push(entry);refresh();
}
$("undo").onclick=()=>history(undo,redo,"before");
$("redo").onclick=()=>history(redo,undo,"after");
$("modes").onclick=e=>{const b=e.target.closest("button");if(b)changeMode(b.dataset.mode)};
$("algorithms").onclick=e=>{const b=e.target.closest("button");if(b){algorithm=Number(b.dataset.algo);refresh();$("algorithms").children[algorithm].focus({preventScroll:true})}};
from.onchange=to.onchange=refresh;
$("swap").onclick=()=>{[from.value,to.value]=[to.value,from.value];refresh()};
$("reset").onclick=()=>{
  map.edges=structuredClone(original.edges);from.value="N16";to.value="N10";algorithm=1;
  undo.length=redo.length=0;changeMode("route");refresh();view.fit();
};
$("play").onclick=()=>{
  if (timer) pause();
  else {
    if (index===finish()) index=0;
    timer=setInterval(()=>{
      if (index<finish()) ++index;
      if(index===finish()) pause();
      render();
    },260);
  }
  render();
};
$("step").onclick=()=>{pause();index=index===finish()?0:index+1;render()};
$("trace").oninput=e=>{pause();index=Number(e.target.value);render()};
$("fit").onclick=view.fit;
$("plus").onclick=()=>view.zoom(1.22);
$("minus").onclick=()=>view.zoom(1/1.22);
const tip=$("tip");
function pick(el,shift,context=false) {
  if (!el) return;
  const {edge:id,node:n}=el.dataset;
  if (id && context) edit(id,shift?"traffic":"block");
  else if (id && mode!=="route") edit(id,mode);
  else if (n && mode==="route") { (shift?from:to).value=n; refresh(); }
  else if (id && mode==="route") {
    changeMode("block");
    $("hint").textContent=edge(id).name+" · Click again to "+(edge(id).blocked?"reopen":"block");
  }
  tip.hidden=true;
}
let drag=null;
const item=e=>e.target.closest("[data-edge],[data-node]");
svg.addEventListener("pointerdown",e=>{
  if (e.button!==0 && e.button!==1) return;
  drag={start:e.clientX,top:e.clientY,x:e.clientX,y:e.clientY,moved:false,el:item(e)};
  svg.setPointerCapture(e.pointerId);
});
svg.addEventListener("pointermove",e=>{
  tip.hidden=true;
  if (drag) {
    if (!drag.moved && Math.hypot(e.clientX-drag.start,e.clientY-drag.top)<4) return;
    drag.moved=true; svg.classList.add("drag");
    view.pan(e.clientX-drag.x,e.clientY-drag.y);drag.x=e.clientX;drag.y=e.clientY;
    return;
  }
  const target=item(e);
  if (!target || e.pointerType==="touch")return;
  const {edge:id,node:n}=target.dataset;
  if(id){
    const road=edge(id);
    tip.textContent=road.id+" · "+road.name+"\n"+road.length_m+" m  ·  "+road.speed_kmh+" km/h  ·  "+(road.blocked?"Blocked":road.traffic+"× traffic");
  } else tip.textContent=n+" · "+node(n).name+(mode==="route"?"\nClick for destination · Shift-click for start":"");
  const b=svg.getBoundingClientRect();
  tip.hidden=false;
  tip.style.left=Math.max(4,Math.min(b.width-tip.offsetWidth-6,e.clientX-b.x+14))+"px";
  tip.style.top=Math.max(4,Math.min(b.height-tip.offsetHeight-6,e.clientY-b.y+14))+"px";
});
svg.onpointerup=e=>{
  if (drag && !drag.moved && e.button===0) pick(drag.el,e.shiftKey);
  drag=null; svg.classList.remove("drag");
};
svg.onpointercancel=()=>{drag=null;svg.classList.remove("drag")};
svg.onpointerleave=()=>tip.hidden=true;
svg.oncontextmenu=e=>{e.preventDefault();if (item(e)?.dataset.edge)pick(item(e),e.shiftKey,true)};
svg.addEventListener("wheel",e=>{
  e.preventDefault();tip.hidden=true;
  const b=svg.getBoundingClientRect();
  view.zoom(e.deltaY<0?1.15:1/1.15,e.clientX-b.x-b.width/2,e.clientY-b.y-b.height/2);
},{passive:false});
document.addEventListener("keydown",e=>{
  if(e.target.matches("input,select") || e.repeat)return;
  if(e.key==="Enter" && item(e)) {e.preventDefault();pick(item(e),e.shiftKey);return}
  if(e.key===" " && !e.target.closest("button,a")) {e.preventDefault();$("play").click()}
  if(e.ctrlKey || e.metaKey) {
    if(e.key==="z" || e.key==="y"){e.preventDefault();$(e.key==="z"?"undo":"redo").click()}
  } else if(e.key.toLowerCase()==="f") view.fit();
});
refresh();

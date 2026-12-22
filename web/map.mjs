// Decorative surroundings are separate from the measured campus graph.
const path=(d,c,w=1,extra="")=>'<path d="'+d+'" fill="none" stroke="'+c+'" stroke-width="'+w+'" '+extra+'/>';
const at=(x,y,body,deg=0)=>'<g transform="translate('+x+' '+y+') rotate('+deg+')">'+body+'</g>';
const circle=(r,c,s="none",w=0)=>'<circle r="'+r+'" fill="'+c+'" stroke="'+s+'" stroke-width="'+w+'"/>';
function scenery(map) {
  let seed=16;
  const random=()=>((seed=Math.imul(1664525,seed)+1013904223>>>0)/4294967296);
  const n=Object.fromEntries(map.nodes.map(v=>[v.id,v]));
  const clear=(x,y,r)=>map.edges.every(e=>{
    const a=n[e.from],b=n[e.to],u=b.x-a.x,v=b.y-a.y;
    const f=Math.min(1,Math.max(0,((x-a.x)*u+(y-a.y)*v)/(u*u+v*v)));
    return (a.x+u*f-x)**2+(a.y+v*f-y)**2>r*r;
  });
  const blocks=['M-31-12H30V12H-31Z','M-34-23H-13V5H33V23H-34Z',
    'M-35-25H-18V5H16V-25H34V23H-35Z','M-38-12H-10V-26H11V-12H37V9H11V26H-10V9H-38Z'];
  let s='<defs><pattern id="grid" width="50" height="50" patternUnits="userSpaceOnUse"><path d="M0 50V0H50" fill="none" stroke="#19242d" stroke-width="1"/></pattern></defs>'+
    '<rect x="-3000" y="-3000" width="6000" height="6000" fill="url(#grid)"/>';
  const river="M960 -900 Q1400 -260 1188 148 T1135 570 Q1185 708 852 810 T200 876 T-800 1200";
  const streets=["M-270 400H80 M1100 300L1400 300 M80 400V835 M220 180V-440",
    "M-340 66H490L700 -20H1000L1160 80 M-50 65V615L126 756H736L1030 686L1090 580V316",
    "M-200 315H80 M220 620V751 M500 130V65 M900 170L1000 -20 M680 375L655 298L740 120H904L975 252L914 377L950 455",
    "M135 145H315L444 238L503 228L627 296 M155 220V512H385L422 498L480 400 M350 619L287 511V358L390 227",
    "M650 650L654 748 M590 655L590 573L771 549L815 656 M844 641L935 703 M469 730L455 575L500 516L620 480"];
  for (const d of streets) s+=path(d,"#202c37",6)+path(d,"#131c25",3);
  for (let i=0;i<430;i++) {
    const x=Math.round(random()*1390-140), y=Math.round(random()*1100-160);
    if (x>1100 || y>785 || !clear(x,y,53) || (x>340&&x<580&&y>535&&y<745)) continue;
    if (i%3===0) {
      const angle=x<280 ? 0 : x>745 ? 23 : -9;
      const d=blocks[i%4];
      s+=at(x,y,'<path d="'+d+'" fill="#1a2632" stroke="#273644" stroke-width="1.3"/>',angle);
    } else {
      let cluster='';
      for(let j=0;j<8;j++) cluster+=at(Math.round(random()*74-37),Math.round(random()*65-32),
          circle(3+Math.floor(random()*10),j%2?'#172d2a':'#142822','#1a322e',1));
      s+=at(x,y,cluster);
    }
  }
  s+=at(495,597,'<rect x="-72" y="-39" width="144" height="78" rx="39" fill="#1c3030" stroke="#2e4145" stroke-width="8"/>'+
    '<rect x="-51" y="-27" width="102" height="54" fill="#18322d" stroke="#36514a"/>'+circle(9,"none","#36514a",1)+
    path("M0 -27V27 M-51-14H-36V14H-51 M51-14H36V14H51","#36514a"),-3);
  for(const [x,y,a] of [[363,172,-32],[818,298,16],[161,558,0],[559,360,-33],[992,375,16],
      [706,447,-27],[373,486,13],[794,612,0],[585,174,16],[585,716,0],[270,261,12],[229,113,0]]) {
    s+=at(x,y,'<path d="M-35-18H36V-3H-15V19H-35Z M-6 5H36V19H-6Z" fill="#202e3c" stroke="#314150"/>',a);
  }
  return s+path(river,"#152b35",99)+path(river,"#102631",94)+
    path(river,"#193744",1,'stroke-dasharray="12 15"')+path("M1100 300H1290","#263543",9);
}

const labels=[[0,32],[0,32],[0,-22],[0,39],[0,48],[0,-26],[0,33],[0,33],[0,33],[0,36],[0,-25],[0,-24],[0,-25],[0,45],[0,-24],[0,-26],[0,-26],[0,33]];
const short=["Main Gate","Roundabout","Admin","Central","Library","Cafe","Medical","Sports","Boys Hostel","Girls Hostel","CS Dept.","EE Dept.","Auditorium","Labs","Parking","Security","East Gate","Mosque"];
const pin='<path d="M0 1C-4-4-19-18-19-30a19 19 0 1 1 38 0C19-18 4-4 0 1Z" fill="#ff5d8f" stroke="#191828" stroke-width="3"/><circle cy="-30" r="7" fill="#201525"/>';
const unit='<rect x="-24" y="-16" width="48" height="32" rx="8" fill="#f0f6fc" stroke="#111c25" stroke-width="4"/><path d="M-6-9V9M-15 0H3" stroke="#ec3756" stroke-width="6"/><rect x="9" y="-10" width="9" height="20" fill="#37516a" rx="3"/>';
export function makeMap(svg,map) {
  const nodes=Object.fromEntries(map.nodes.map(n=>[n.id,n]));
  const sceneryLayer=scenery(map);
  svg.innerHTML='<g id="camera"><g pointer-events="none">'+sceneryLayer+'</g><g id="network"></g></g>';
  const camera=svg.querySelector("#camera"),network=svg.querySelector("#network");
  let x=0,y=0,k=1,base=1,redraw;
  function transform() {
    camera.setAttribute("transform","translate("+(svg.clientWidth/2+x)+" "+(svg.clientHeight/2+y)+") scale("+(base*k)+") translate(-590 -400)");
  }
  function fit() {
    x=y=0;k=1;
    base=Math.max(.1,Math.min(svg.clientWidth/1230,(svg.clientHeight-138)/692));
    transform();
    redraw?.();
  }
  function zoom(by,px=0,py=0) {
    const next=Math.max(.7,Math.min(4,k*by));
    x=px+(x-px)*next/k;
    y=py+(y-py)*next/k;
    k=next; transform(); redraw?.();
  }
  function draw(result,index,start,end) {
    redraw=()=>draw(result,index,start,end);
    const marks={}, last=index===result.events.length-1;
    for (let j=0;j<=index;++j) marks[result.events[j].node]=result.events[j].kind;
    const size=Math.min(2,Math.max(.84,.82/(base*k)));
    let roads="",overlay="",points="",names="";
    for (const e of map.edges) {
      const a=nodes[e.from], b=nodes[e.to], d="M"+a.x+" "+a.y+"L"+b.x+" "+b.y;
      const c=e.blocked?"#ff3b5c":e.traffic>=2.5?"#f26b3a":e.traffic>=1.5?"#f2a93b":"#4a5a6c";
      roads+='<g class="road" role="button" tabindex="0" aria-label="'+e.id+' '+e.name+'" data-edge="'+e.id+'">'+
        path(d,"#0a1017",13)+path(d,c,7,'class="lane" '+(e.blocked?'stroke-dasharray="14 11"':""))+
        path(d,'transparent',Math.max(24,22/(base*k)))+'</g>';
      const mx=(a.x+b.x)/2, my=(a.y+b.y)/2;
      if (last && result.path.includes(e.id)) {
        const forward=result.stops.indexOf(a.id)<result.stops.indexOf(b.id);
        overlay+=path(d,"var(--route)",19,'opacity=".12" stroke-linecap="round"')+
          path(d,"var(--route)",7,'stroke-linecap="round"')+
          at(mx,my,path("M-5-6L2 0L-5 6","#142416",3),Math.atan2(b.y-a.y,b.x-a.x)*180/Math.PI+(forward?0:180));
      }
      if (e.blocked) overlay+=at(mx,my,circle(14,"#321927","#ff3b5c",2)+path("M-5-5L5 5M-5 5L5-5","#ff3b5c",3));
      else if (e.traffic>1) overlay+=at(mx,my-19,'<text text-anchor="middle" font-size="17" style="fill:'+c+'">'+e.traffic+'×</text>');
    }
    map.nodes.forEach((n,i)=>{
      const mark=marks[n.id], active=last && result.stops.includes(n.id);
      let body=circle(10,"#111923","#7f91a5",3)+circle(4,"#9fb0c2");
      if (!last && mark) body= mark==="Expand" ? circle(13,"var(--visit)","#0e141b",3)+circle(4,"white") : circle(11,"#111923","var(--frontier)",3);
      if (active) body=circle(10,"#121b24","var(--route)",4)+circle(3,"var(--route)");
      if (n.id===start) body=circle(35,"#b8f34a20","#b8f34a70",1.5)+unit;
      if (n.id===end && start!==end) body=circle(17,"#ff5d8f20","#ff5d8f",2)+pin;
      points+=at(n.x,n.y,'<g transform="scale('+size+')" role="button" class="location" aria-label="'+n.name+'" tabindex="0" data-node="'+n.id+'">'+body+
        '<circle class="dot" r="17" fill="transparent"/></g>');
      const small=base*k<.58;
      const [dx,dy]=labels[i];
      const labelY=n.id===end&&n.id!==start?36:n.id===start?-35:dy;
      let offsetY=labelY*size;
      if (small && n.id!==end && n.id!==start) {
        if (n.id==="N05") offsetY=54;
        if (n.id==="N06") offsetY=-36;
        if (n.id==="N02") offsetY=-23*size;
      }
      const tx=Math.max(85,Math.min(1080,n.x+dx));
      names+='<text text-anchor="middle" x="'+tx+'" y="'+(n.y+offsetY)+'" font-size="'+(small?14:17)*size+'">'+(small?short[i]:n.name)+'</text>';
    });
    network.innerHTML=roads+'<g pointer-events="none">'+overlay+'</g>'+points+names;
  }
  new ResizeObserver(fit).observe(svg);
  fit();
  return {draw,zoom,fit,pan(dx,dy){x+=dx;y+=dy;transform();}};
}

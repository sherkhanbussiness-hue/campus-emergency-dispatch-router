// The same f, h, dense ID ordering as the native indexed binary heap.
class OpenSet {
  constructor(n) {
    this.data = [];
    this.pos = new Int32Array(n).fill(-1);
  }
  less(i,j) {
    const a = this.data[i], b = this.data[j];
    return (a.f-b.f || a.h-b.h || a.id-b.id) < 0;
  }
  swap(i,j) {
    const d = this.data;
    [d[i],d[j]] = [d[j],d[i]];
    this.pos[d[i].id]=i;
    this.pos[d[j].id]=j;
  }
  put(id,f,h) {
    const fresh = this.pos[id] < 0;
    let i = fresh ? this.data.length : this.pos[id];
    this.data[i] = {id,f,h};
    this.pos[id] = i;
    while (i > 0) {
      const p = (i-1)>>1;
      if (!this.less(i,p)) break;
      this.swap(i,p);
      i=p;
    }
    return fresh;
  }
  pop() {
    const d = this.data;
    this.swap(0,d.length-1);
    const {id} = d.pop();
    this.pos[id] = -1;
    let i = 0;
    while (2*i+1 < d.length) {
      let j = 2*i+1;
      if (j+1 < d.length && this.less(j+1,j)) ++j;
      if (!this.less(j,i)) break;
      this.swap(i,j);
      i=j;
    }
    return id;
  }
}

export function route(map, start, goal, mode) {
  const {nodes,edges} = map;
  const ids = new Map(nodes.map((v,i)=>[v.id,i]));
  const graph = nodes.map(()=>[]);
  let vmax = 0;
  for (const e of edges) {
    const a = ids.get(e.from), b = ids.get(e.to);
    vmax = Math.max(vmax,e.speed_kmh/3.6);
    if (e.blocked) continue;
    graph[a].push([b,e]);
    if (!e.oneway) graph[b].push([a,e]);
  }
  const s = ids.get(start), t = ids.get(goal);
  function estimate(i) {
    if (!mode || !vmax) return 0;
    const dx = Math.abs(nodes[i].x-nodes[t].x), dy = Math.abs(nodes[i].y-nodes[t].y);
    return (mode === 1 ? Math.hypot(dx,dy) : dx+dy)/vmax;
  }
  const cost = nodes.map(()=>Infinity), prev = [], closed = new Set(), events = [];
  const open = new OpenSet(nodes.length);
  function record(id,kind) {
    events.push({node:nodes[id].id,kind,heap:open.data.length});
  }
  cost[s]=0;
  open.put(s,estimate(s),estimate(s));
  record(s,"Discover");
  while (open.data.length) {
    const u = open.pop();
    closed.add(u);
    record(u,"Expand");
    if (u === t) break;
    for (const [v,e] of graph[u]) {
      const next = cost[u]+e.length_m/(e.speed_kmh/3.6)*e.traffic;
      if (closed.has(v) || next >= cost[v]) continue;
      prev[v]=[u,e];
      cost[v]=next;
      const h = estimate(v);
      if (open.put(v,next+h,h)) record(v,"Discover");
    }
  }
  const path = [], stops = [];
  if (closed.has(t)) {
    let u=t;
    stops.push(nodes[t].id);
    while (u!==s) {
      const [v,e]=prev[u];
      path.unshift(e.id);
      stops.unshift(nodes[v].id);
      u=v;
    }
  }
  return {cost:cost[t], path, stops, events, expanded:closed.size,
    length:edges.reduce((sum,e)=>sum+(path.includes(e.id)?e.length_m:0),0)};
}

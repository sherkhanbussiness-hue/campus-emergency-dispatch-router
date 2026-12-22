import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {route} from "./router.mjs";
const map=JSON.parse(readFileSync(new URL("../data/campus.json",import.meta.url)));
assert.equal(map.nodes.length,18);
assert.equal(map.edges.length,31);
for (const [mode,cost,count] of [[0,"112.5",16],[1,"112.5",10],[2,"117.1",9]]) {
  const r=route(map,"N16","N10",mode);
  assert.equal(r.cost.toFixed(1),cost);
  assert.equal(r.expanded,count);
  assert.equal(r.events.at(-1).node,"N10");
}
for (let state=0;state<3;++state) {
  if (state===1) {
    map.edges.find(e=>e.id==="E25").traffic=3;
    map.edges.find(e=>e.id==="E20").blocked=true;
  }
  if (state===2) for (const e of map.edges) if ([e.from,e.to].includes("N10")) e.blocked=true;
  for (const a of map.nodes) for (const b of map.nodes) {
    const d=route(map,a.id,b.id,0), h=route(map,a.id,b.id,1);
    assert.ok(d.cost===h.cost || Math.abs(d.cost-h.cost)<=1e-6);
    if (a===b) assert.deepEqual(h.stops,[a.id]);
    if (state===2 && a!==b && [a.id,b.id].includes("N10")) assert.equal(h.cost,Infinity);
    for (const id of h.path) assert.ok(!map.edges.find(e=>e.id===id).blocked);
  }
}
console.log("Web routing passed benchmarks and 972 all-pairs comparisons.");

import { copyFile, mkdir } from "node:fs/promises";
const root = new URL("../", import.meta.url);
const out = new URL("dist/", root);
await mkdir(out, { recursive:true });
await copyFile(new URL("LICENSE",root), new URL("LICENSE.txt",out));
for (const part of ["web/index.html","web/style.css","web/app.mjs","web/router.mjs","web/map.mjs","web/icon.svg","data/campus.json"]) {
  await copyFile(new URL(part,root), new URL(part.split("/").pop(),out));
}
console.log("Static campus demo built in dist/");

import { defineConfig } from "vite";
import { svelte } from "@sveltejs/vite-plugin-svelte";
import tailwind from "@tailwindcss/vite";
export default defineConfig({
  plugins: [
    svelte(),
    tailwind(),
    {
      name: "railway-offline",
      apply: "build",
      generateBundle(_, bundle) {
        const urls = [
          "/",
          "/railway.svg",
          "/railway-192.png",
          "/railway-512.png",
          "/manifest.webmanifest",
          ...Object.keys(bundle)
            .filter((f) => f.startsWith("assets/"))
            .map((f) => "/" + f),
        ];
        this.emitFile({
          fileName: "sw.js",
          type: "asset",
          source: `
 const cacheName="railway-${Date.now()}";
 const files=${JSON.stringify(urls)};
 self.addEventListener("install",e=>e.waitUntil(caches.open(cacheName).then(cache=>cache.addAll(files.map(path=>new Request(path,{cache:"reload"}))))));
 self.addEventListener("activate",e=>e.waitUntil(caches.keys().then(keys=>Promise.all(keys.filter(k=>k.startsWith("railway-")&&k!==cacheName).map(k=>caches.delete(k))))));
 self.addEventListener("fetch",e=>{
   const url=new URL(e.request.url);
   if(e.request.method!=="GET"||url.origin!==location.origin)return;
   const path=url.pathname==="/index.html"?"/":url.pathname;
   if(files.includes(path))e.respondWith(caches.open(cacheName).then(c=>c.match(path)).then(hit=>hit||fetch(e.request)));
 });
 `,
        });
      },
    },
  ],
});

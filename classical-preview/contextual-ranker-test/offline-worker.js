/* Classical preview only. The cached shell is versioned as a unit. */
const CACHE='contextual-ranker-test-shell-v21-contextual-ranker';
const scope=new URL(self.registration.scope);
const url=p=>new URL(p,scope).href;
const shell=['./index.html','./src/App.jsx','./vendor/react.development.js','./vendor/react-dom.development.js','./vendor/babel.min.js','./vendor/lucide.js','./icons/pain-icon.svg','./context-worker.js','./context-ranker.js','./packs/modern-context-evidence-1.0.1.json','./packs/classical-context-evidence-1.0.0.json','./packs/joint-context-evidence-1.0.0.json'].map(url);
self.addEventListener('install',event=>event.waitUntil((async()=>{
 const cache=await caches.open(CACHE);
 try{await cache.addAll(shell.map(u=>new Request(u,{cache:'reload'})));}
 catch(error){await caches.delete(CACHE);throw error;}
})()));
self.addEventListener('activate',event=>event.waitUntil((async()=>{
 for(const k of await caches.keys())if(k.startsWith('contextual-ranker-test-shell-')&&k!==CACHE)await caches.delete(k);
 await self.clients.claim();
})()));
self.addEventListener('fetch',event=>{
 if(event.request.method!=='GET')return;
 const u=new URL(event.request.url);
 if(u.origin!==scope.origin)return;
 const canonical=u.origin+u.pathname;
 const navigation=event.request.mode==='navigate'&&(canonical===scope.href||canonical===url('./index.html'));
 const key=navigation?url('./index.html'):canonical;
 if(!shell.includes(key))return;
 event.respondWith((async()=>{
  const cache=await caches.open(CACHE);
  const response=await cache.match(key);
  if(response)return response;
  // If the root application's worker or browser clears the cache, recover online.
  return fetch(event.request);
 })());
});

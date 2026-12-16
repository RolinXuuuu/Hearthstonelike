// npm install --prefix .tools/art three@0.180.0 playwright@1.56.1
import { readFile, readdir } from 'node:fs/promises';
import { chromium } from '../../.tools/art/node_modules/playwright/index.mjs';
import assert from 'node:assert/strict';

const browser = await chromium.launch({channel:'msedge',args:['--enable-unsafe-swiftshader']});
try {
  const page = await browser.newPage();
  const base = 'http://studio.local/';
  const three = '.tools/art/node_modules/three/';
  const models = 'client/Media/Models/';
  await page.route('**/*', async route => {
    const url = route.request().url();
    if(url === base) return route.fulfill({contentType:'text/html',body:`<style>body{margin:0;background:#10232c}</style>
      <script type="importmap">{"imports":{"three":"/build/three.module.js"}}</script>`});
    const file = new URL(url).pathname.slice(1);
    if (!/^[\w./-]+\.(glb|js)$/.test(file)) return route.abort();
    await route.fulfill({body:await readFile((file.endsWith('.js')?three:models)+file),
      contentType:file.endsWith('.js')?'text/javascript':'model/gltf-binary'});
  });
  await page.goto(base);
  const files=[];
  for(const folder of ['Characters','Environment','Props'])
    for(const file of await readdir(models+folder)) if(file.endsWith('.glb')) files.push(`${folder}/${file}`);
  const results=await page.evaluate(async files=>{
    const T=await import('three');
    const {GLTFLoader}=await import('/examples/jsm/loaders/GLTFLoader.js');
    const gltf=new GLTFLoader();
    const renderer=new T.WebGLRenderer({antialias:true,preserveDrawingBuffer:true});
    renderer.setSize(320,320);document.body.append(renderer.domElement);
    const scene=new T.Scene(),camera=new T.OrthographicCamera(-1.32,1.32,1.32,-1.32,.01,100);
    camera.position.z=18;
    const sun=new T.DirectionalLight(0xffeed4,2.25);sun.position.set(-3,4,5);
    scene.add(sun,new T.HemisphereLight(0xffffff,0x9d7884,1.85));
    const gl=renderer.getContext();
    const sample=()=>{
      renderer.render(scene,camera);
      const data=new Uint8Array(320*320*4);gl.readPixels(0,0,320,320,gl.RGBA,gl.UNSIGNED_BYTE,data);
      let count=0,sum=0;
      for(let i=0;i<data.length;i+=4){if(data[i]+data[i+1]+data[i+2]>24) count++;sum+=data[i];}
      return {count,sum};
    };
    const stats=[];
    for (const name of files) {
      const {scene:obj,animations}=await gltf.loadAsync(name);
      const box=new T.Box3().setFromObject(obj),size=box.getSize(new T.Vector3());
      const scale=2.22/Math.max(size.x,size.y);
      obj.scale.multiplyScalar(scale);obj.position.sub(box.getCenter(new T.Vector3()).multiplyScalar(scale));
      scene.add(obj);
      const mixer=new T.AnimationMixer(obj);
      if(animations.length) mixer.clipAction(animations.find(a=>a.name==='Attack')).play();
      const first=sample();mixer.update(.22);
      const second=sample();
      const sockets=['Cast','Impact'].every(bone=>obj.getObjectByName(bone)?.isBone);
      stats.push({name,lit:first.count,motion:Math.abs(first.sum-second.sum),clips:animations.map(a=>a.name).sort(),sockets});
      scene.remove(obj);
      obj.traverse(o=>{if(o.isMesh){o.geometry.dispose();o.material.dispose();}});
    }
    const gallery=[];
    for (const [i,id] of [1,10026,9001,10047,2].entries()) {
      const {scene:obj,animations}=await gltf.loadAsync('Characters/'+id+'.glb');
      obj.position.set((i-2)*2.15,-.95,0);scene.add(obj);
      const mixer=new T.AnimationMixer(obj);
      mixer.clipAction(animations.find(a=>a.name==='Idle')).play();gallery.push(mixer);
    }
    renderer.setClearColor(0x182a37);
    window.onresize=()=>{
      const aspect=innerWidth/innerHeight;
      camera.right=Math.max(5.68,aspect*1.45);camera.left=-camera.right;
      camera.top=camera.right/aspect;camera.bottom=-camera.top;camera.updateProjectionMatrix();
      renderer.setSize(innerWidth,innerHeight);
    };onresize();
    renderer.setAnimationLoop(()=>{for(const m of gallery)m.update(.018);renderer.render(scene,camera);});
    return stats;
  },files);
  for(const [width,height] of [[1280,720],[412,915]]){
    await page.setViewportSize({width,height});
    const visible=await page.evaluate(async()=>{
      const canvas=document.querySelector('canvas');
      const test=document.createElement('canvas');
      test.width=innerWidth;test.height=innerHeight;
      const ctx=test.getContext('2d');
      const capture=async()=>{
        await new Promise(requestAnimationFrame);
        ctx.drawImage(canvas,0,0);
        return ctx.getImageData(0,0,innerWidth,innerHeight).data;
      };
      const a=await capture();
      for(let i=0;i<12;i++)await new Promise(requestAnimationFrame);
      const b=await capture();
      let lit=0,changed=0,edges=0;
      for(let i=0;i<a.length;i+=4){
        const x=(i/4)%innerWidth,y=Math.floor(i/4/innerWidth);
        if(Math.abs(a[i]-b[i])>8)changed++;
        if(a[i]+a[i+1]+a[i+2]>160){
          lit++;
          if(x==0||y==0||x==innerWidth-1||y==innerHeight-1)edges++;
        }
      }
      return {lit,changed,edges};
    });
    assert(visible.lit>1500 && visible.changed>120 && visible.edges===0,JSON.stringify(visible));
    await page.screenshot({path:`out/gallery-${width}.png`});
  }
  for(const r of results){
    assert(r.lit>1200 && r.lit<96000,JSON.stringify(r));
    if(r.name.startsWith('Characters/')){
      assert(r.sockets && r.motion>100,JSON.stringify(r));
      assert.deepEqual(r.clips,['Attack','Block','Cast','Death','Hit','Idle','Spawn']);
    }
  }
  assert.equal(results.filter(s=>s.name.startsWith('Characters/')).length,37);
  console.log(`${files.length} GLB models, 37 animated rigs passed.`);
}finally{await browser.close();}

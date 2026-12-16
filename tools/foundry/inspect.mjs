// npm install --prefix .tools/art three@0.180.0 playwright@1.56.1
import { readFile, mkdir } from 'node:fs/promises';
import { chromium } from '../../.tools/art/node_modules/playwright/index.mjs';
import assert from 'node:assert/strict';

const browser=await chromium.launch({channel:'msedge',args:['--enable-unsafe-swiftshader']});
const folder='out/foundry';await mkdir(folder,{recursive:true});
try {
  const page=await browser.newPage();
  await page.route('**/*',async route=>{
    const path=new URL(route.request().url()).pathname.slice(1);
    if(!path)return route.fulfill({contentType:'text/html',body:`<style>body{margin:0}</style>
      <script type="importmap">{"imports":{"three":"/build/three.module.js"}}</script>`});
    if(!/^[\w/.-]+\.(glb|js)$/.test(path)||path.includes('..'))return route.abort();
    const js=path.endsWith('.js');
    await route.fulfill({contentType:js?'text/javascript':'model/gltf-binary',
      body:await readFile((js?'.tools/art/node_modules/three/':'client/Media/Foundry/')+path)});
  });
  await page.goto('http://foundry.local/');
  for(const mode of ['Orrery','Bindery','Journal','TableSign','carvings','wardens','seals','TurnEngine','Capacitor','Laurel','Card','Reverse','Meridian']) {
  await page.evaluate(async mode=>{
    document.querySelector('canvas')?.remove();
    window.last=null;
    const T=await import('three'),{GLTFLoader}=await import('/examples/jsm/loaders/GLTFLoader.js');
    const renderer=new T.WebGLRenderer({antialias:true,preserveDrawingBuffer:true});
    document.body.append(renderer.domElement);
    const scene=new T.Scene(),camera=new T.OrthographicCamera(-1,1,1,-1,.01,100);
    camera.position.z=30;renderer.setClearColor(0x132531);
    const sun=new T.DirectionalLight(0xffebc8,2.86);sun.position.set(-3,4,5);
    const rim=new T.DirectionalLight(0x66cfff,3);rim.position.set(4,-1,-2);
    scene.add(sun,rim,new T.HemisphereLight(0xfff3dc,0x89c4ee,1.45));
    const loader=new GLTFLoader(),poses=[];
    const parts={TurnEngine:['ClockCase','Ratchet','Needle','Plunger','Catch','Dial'],
      Orrery:['Cabinet','Filigree','LensBed','Iris','Register','Aperture','TrunnionLeft','TrunnionRight','RegisterCase','ReverseKey','ResetKey'],
      Bindery:['Joinery','Recesses','Register','Binding','Rewind','Advance','Signet','Vial0','Vial7'],
      Card:['Setting'],Reverse:['Setting'],TableSign:['Inscription'],
      Journal:['Spine','Runner',...Array.from({length:6},(_,i)=>`Memory${i}`)],
      Meridian:['ClockWestSouth','Shutters','Conduit','WindingKey'],
      Laurel:['Port','Starboard','Gear','Mantle','Citation'],
      Capacitor:['Manifold',...Array.from({length:10},(_,i)=>[`Prism${i}`,`Lock${i}`]).flat()]};
    const device=parts[mode];
    const pieces=mode==='carvings'?[1000648,1069668,1000090,1069542]:null;
    for(let i=0;i<(device?1:pieces?.length??11);i++) {
      const seal=mode==='seals';
      const {scene:obj}=await loader.loadAsync(pieces?`Carving${pieces[i]}.glb`:device?`${mode}.glb`:`${seal?'Seal':'Warden'}${i+1}.glb`);
      if(pieces){
        if(!['Face','Detail','Torso'].every(n=>obj.getObjectByName(n)?.isMesh))throw Error(`Missing joint ${pieces[i]}`);
        obj.scale.setScalar(2.94);
        obj.position.z=-1.15;
      }
      if(seal){obj.add((await loader.loadAsync('PowerSocket.glb')).scene);obj.scale.setScalar(2.85);}
      const required=device??(pieces?[]:seal?['Insignia','Enamel','Housing','Escapement','Interlock']:['Raiment','Mask','Gaze','Crest']);
      for(const name of required)if(!obj.getObjectByName(name)?.isMesh)throw Error(`${i+1} ${name}`);
      const box=new T.Box3().setFromObject(obj),size=box.getSize(new T.Vector3());
      if(device) {
        const award=mode==='Laurel';
        const paper=mode==='Card'||mode==='Reverse';
        const board=mode==='Meridian';
        const press=mode==='Bindery'||mode==='Orrery';
        if(size.z<.29||size.y>(press?12:board?11:mode==='Journal'?5.9:award?5:paper?3.4:2)||size.x>(press?19:board?17.5:award?10.4:paper?2.45:3.8))throw Error(`${mode}: ${size.toArray()}`);
        obj.position.sub(box.getCenter(new T.Vector3()));
        const mount=new T.Group();mount.add(obj);mount.scale.setScalar(3.77/Math.max(size.x,size.y));
        scene.add(mount);poses.push(mount);continue;
      }
      if(size.z<(seal?.92:1.2)||size.y>4.1||size.x>4)throw Error(`model ${i+1}: ${size.toArray()}`);
      scene.add(obj);poses.push(obj);
    }
    let angle=0;
    onpointermove=e=>angle=(e.clientX/innerWidth-.5)*1.08;
    window.draw=()=>{
      const n=device?1:pieces?2:innerWidth<innerHeight?3:4,rows=Math.ceil(poses.length/n);
      const paper=mode==='Card'||mode==='Reverse';
      const span=Math.min(innerWidth/n*(paper?1.28:mode==='Journal'?2:1),innerHeight/rows)/4.35;
      camera.top=innerHeight/(2*span);camera.bottom=-camera.top;
      camera.right=innerWidth/(2*span);camera.left=-camera.right;camera.updateProjectionMatrix();
      renderer.setSize(innerWidth,innerHeight);
      poses.forEach((obj,i)=>{
        const row=Math.floor(i/n),cols=Math.min(n,poses.length-row*n);
        obj.position.set((i%n-(cols-1)*.5)*4.35,((rows-1)*.5-row)*4.35,0);
        obj.rotation.y=angle;
        if(mode==='Orrery') {
          obj.getObjectByName('Aperture').rotation.z=angle*2.;
          obj.getObjectByName('Register').rotation.z=-angle;
          obj.getObjectByName('Iris').rotation.z=angle*.3;
        } else if(mode==='Bindery') {
          obj.getObjectByName('Advance').rotation.z=angle*4.;
          obj.getObjectByName('Rewind').rotation.z=-angle*4.;
          for(let j=0;j<8;j++)obj.getObjectByName(`Vial${j}`).scale.y=.55+angle;
        } else if(mode==='Journal') {
          obj.getObjectByName('Runner').position.y=angle*4.;
          obj.getObjectByName('Memory0').rotation.x=angle*1.3;
        } else if(mode==='Capacitor') {
          for(let j=0;j<10;j++) {
            obj.getObjectByName(`Lock${j}`).visible=j>=8;
            obj.getObjectByName(`Prism${j}`).rotation.y=angle*3.;
          }
        } else if(mode==='Laurel') {
          obj.getObjectByName('Port').rotation.z=-angle;
          obj.getObjectByName('Starboard').rotation.z=angle;
          obj.getObjectByName('Gear').rotation.z=angle*3.;
        } else if(mode==='TurnEngine') {
          obj.getObjectByName('Ratchet').rotation.z=angle*4.;
          obj.getObjectByName('Needle').rotation.z=angle*3.;
          obj.getObjectByName('Plunger').position.z=angle*.18;
        } else if(mode==='Meridian') {
          obj.getObjectByName('ClockWestSouth').rotation.z=angle*4.;
          obj.getObjectByName('Shutters').rotation.z=-angle*3.;
          obj.getObjectByName('WindingKey').position.z=angle*.52;
        } else if(mode==='Card'||mode==='Reverse'||mode==='TableSign')obj.rotation.x=angle*.6;
        else if(pieces)obj.getObjectByName('Face').rotation.y=angle*.35;
        else if(mode==='seals')obj.getObjectByName('Escapement').rotation.z=angle*.72;
        else obj.getObjectByName('Mask').rotation.y=angle*.35;
      });
      renderer.render(scene,camera);
      const ctx=document.createElement('canvas').getContext('2d');
      ctx.canvas.width=innerWidth;ctx.canvas.height=innerHeight;ctx.drawImage(renderer.domElement,0,0);
      const buf=ctx.getImageData(0,0,innerWidth,innerHeight).data;let lit=0,edge=0,delta=0;
      for(let y=0;y<innerHeight;y++)for(let x=0;x<innerWidth;x++) {
        const i=4*(y*innerWidth+x);
        if(buf[i]>35){lit++;if(x<2||x>=innerWidth-2||y<2||y>=innerHeight-2)edge++;}
        if(window.last&&Math.abs(window.last[i]-buf[i])>12)delta++;
      }
      window.last=buf;return {lit,edge,delta};
    };
  },mode);
  for(const [width,height] of [[1600,1050],[412,915]]) {
    await page.setViewportSize({width,height});
    await page.mouse.move(width*.17,100);await page.evaluate(()=>draw());
    await page.mouse.move(width*.61,100);const result=await page.evaluate(()=>draw());
    await page.screenshot({path:`${folder}/${mode}-${width}.png`});
    console.log(mode,width,result);
    // Wide instruments fit inside the projected square; side bars never contain model pixels.
    const area=['TableSign','Bindery','Orrery'].includes(mode)?Math.min(width,height)**2:width*height;
    const ratio=['TurnEngine','Laurel','Journal','TableSign'].includes(mode)?.05:mode==='Capacitor'?.028:.13;
    assert(result.lit>area*ratio&&result.delta>area*ratio*.35&&result.edge===0);
  }
  }
} finally {await browser.close();}

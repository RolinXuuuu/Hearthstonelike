import {Cast,Group,black,iron,brass,bronze,gold,light,teal,regular,diamond,corners,hoop,tau,cos,sin,save} from './metal.mjs';

const scene=new Group(),tilt=.145;
const wood=0x713d29,hide=0x184949,ink=0x182831,claret=0x63333b,azure=0x4fddda;
function mount(mesh,name,x,y,z=0){
  mesh.mesh(name,scene,x-800,(450-y-z*sin(tilt))/cos(tilt),z);
}
function slab(c,x,y,z,w,h,r,mat,f=0,bevel=2,depth=6) {
  c.plate(corners(w,h,r),x,y,z,depth,bevel,mat,f?.16:.75,f);
}
function rule(c,x,y,z,w,h,r,color,thickness=1.35) {
  const path=corners(w,h,r);
  path.forEach(([px,py],i)=>{
    const [u,v]=path[(i+1)%path.length];
    c.rod([[x+px,y+py,z],[x+u,y+v,z]],thickness,color,.77,0,1);
  });
}
const planks=new Cast();
for(let i=-4;i<=4;i++)slab(planks,0,130*i,-90,1850,125,2,wood,2,2,28);
mount(planks,'Joinery',800,450);

// Stacked gilt page edges, oxblood cover, leather inset and mitred brass corners.
function cover(name,x,w,mat){
  const c=new Cast();
  for(const [i,col] of [black,bronze,brass,wood,bronze,gold,claret].entries())
    slab(c,0,0,-77+i*6,w-2*i,897-i*3,27,col,i===3?2:i===6?3:0,3,8);
  slab(c,0,0,-34,w-23,860,21,iron,0,5);
  slab(c,0,0,-29,w-30,854,19,mat,3,3);
  rule(c,0,0,-24,w-19,870,23,gold,1.8);
  rule(c,0,0,-25,w-36,849,21,brass);
  for(const s of [-1,1])for(const t of [-1,1]){
    const ox=s*(w*.5-10),oy=t*434;
    c.plate([[0,-24*t],[-24*s,0],[-77*s,0],[-35*s,-11*t],[-11*s,-35*t],[0,-72*t]],ox,oy,-20,7,2,brass);
    c.bolt(ox-s*15,oy-t*15,-18,5,.82*s*t);
  }
  mount(c,name,x,450);
}
cover('Album',553,1094,hide);cover('Register',1357,478,ink);
const tray=new Cast();
slab(tray,0,0,-17,1035,580,26,bronze,0,4);
slab(tray,0,0,-12,1027,574,23,0x193438,3,2);
rule(tray,0,0,-9,1031,578,25,brass);
for(let i=0;i<10;i++){
  const x=(i%5-2)*211,y=(.5-Math.floor(i/5))*295;
  slab(tray,x,y,-7,188,268,15,black,0,2);
  slab(tray,x,y,-5,182,260,14,0x26343b,3,1);
  rule(tray,x,y,-3,188,268,15,0x925639,1.3);
  tray.ring(x,y,-3,36,1.1,bronze,.76,36);
  for(let j=0;j<4;j++)tray.plate(diamond(6,31),x,y,-2+j*.32,1,.25,bronze,.46,0,j*tau/8);
  for(const s of [-1,1])for(const t of [-1,1]){
    tray.rod([[x+s*67,y+t*133,-1],[x+s*88,y+t*127,0],[x+s*94,y+t*104,0]],2.3,brass,.72,0,5);
  }
}
mount(tray,'Recesses',565.5,463.5);
const spine=new Cast();
for(const s of [-1,1])spine.rod([[s*8,-481,-19],[s*8,481,-19]],12,bronze,.79,0,1,12);
spine.rod([[0,-460,-4],[0,460,-4]],11,brass,.8,0,1,12);
spine.rod([[0,-456,7],[0,456,7]],1.9,light,.83,0,1);
for(const y of [-345,-227,0,227,345]) {
  for(const s of [-1,1]) {
    slab(spine,s*17,y,3,38,57,5,bronze,0,3);
    spine.bolt(s*26,y,6,5,.7*s);
    spine.rod([[-14,y+s*24,6],[0,y+s*24,16],[14,y+s*24,6]],4,gold,.8,0,8);
  }
  spine.rod([[0,y-19,4],[0,y+19,4]],14,iron,.79,0,1,12);
  spine.stone(0,y,19,8,16,azure);
}
mount(spine,'Binding',1109,450);

const rack=new Cast();
slab(rack,0,0,-20,434,472,11,bronze);slab(rack,0,0,-15,426,462,8,0x151822,3);
rule(rack,0,0,-12,433,470,10,brass);
for(const s of [-1,1]) {
  rack.rod([[s*217,-216,-6],[s*217,216,-6]],4.5,brass,.86,0,1,8);
  for(const t of [-1,1])rack.bolt(s*215,t*225,0,5,.5);
}
for(let i=0;i<9;i++)slab(rack,0,203-i*47,-13,380,2,0,0x29333a,0,.2,1);
mount(rack,'Ledger',1361,501);
const graph=new Cast();
for(let i=0;i<8;i++) {
  const x=(i-3.5)*52;
  slab(graph,x,0,-21,36,58,6,bronze);slab(graph,x,0,-17,31,56,4,black);
  for(let y=-20;y<=20;y+=10)slab(graph,x+19,y,-13,5,1,0,brass,0,.25,1);
  const glass=new Cast();
  slab(glass,0,26,0,29,52,5,brass,0,1);
  slab(glass,0,26,3,25,50,4,iron,5,1);
  glass.rod([[-8,4,5],[-8,47,5]],1.4,0x9ffaf6,.3,1,1);
  mount(glass,`Vial${i}`,1181+i*52,235,-8);
}
mount(graph,'GaugeRack',1363,208);
const panel=new Cast();
slab(panel,0,0,-19,409,52,10,bronze);slab(panel,0,0,-13,400,46,7,0x15222c,3);
for(const s of [-1,1])panel.stone(s*195,0,-8,5,11,azure);
mount(panel,'Readout',1360,760);

function wheel(id,x,y,r,n){
  const c=new Cast();
  c.disk(0,0,-8,r*.91,16,black,.75,0,48);c.ring(0,0,-6,r*.84,3,brass);
  for(let i=0;i<n;i++){
    const a=tau*i/n;
    c.plate(corners(9,5,1),...hoop(r*.94,a),-5,6,.9,i%4?brass:gold,.75,0,a);
  }
  c.disk(0,0,-4,r*.74,11,bronze);c.ring(0,0,-3,r*.71,2.4,light);
  c.disk(0,0,1,r*.63,8,teal,.19,3,48);
  for(const [a,b] of regular(r*.69,4))c.dome(a,b,-1,2,2,2,azure,.22,1,0,10);
  mount(c,id,x,y,5);
}
wheel('Rewind',441.5,829.5,38,20);wheel('Advance',680.5,829.5,38,20);wheel('Signet',332,52,43,24);
const dial=new Cast();
slab(dial,0,0,-24,250,60,19,wood,2,3);
slab(dial,0,0,-18,213,53,14,brass,0,2);slab(dial,0,0,-10,205,47,12,ink,3,2);
for(const s of [-1,1])dial.stone(s*80,0,-6,6,11,azure);
mount(dial,'Counter',561,830);
await save(scene,'Bindery');

import { Cast, Group, black, iron, brass, bronze, gold, light, teal, silver,
  corners, diamond, hoop, regular, cos, sin, tau, save } from './metal.mjs';

const scene=new Group(),walnut=0x79422c,ink=0x132431,sea=0x13525a,aqua=0x72f5e6,claret=0x81291b;
const angle=.215;
// Project the face of each button onto the design grid; everything below the cap has real depth.
function mount(piece,name,x,y,z) {
  return piece.mesh(name,scene,x-800,(450-y-z*sin(angle))/cos(angle),z);
}
function fillet(c,w,h,r,z,col,size) {
  const path=corners(w,h,r);
  path.forEach(([x,y],i)=>c.rod([[x,y,z],[...path[(i+1)%path.length],z]],size,col,.8,0,1,6));
}
function socket(c,x,y,z,r,gem) {
  c.disk(x,y,z,r,9,bronze,.85,0,20);
  c.ring(x,y,z,r*.91,r*.115,gold,.88,28);
  c.dome(x,y,z,r*.76,r*.76,r*.49,gem,.35,1,0,12);
}
function cog(name,x,y,z,r,n) {
  const c=new Cast();
  c.ring(0,0,0,r*.85,r*.08,bronze);c.ring(0,0,2,r*.79,r*.02,gold);
  for(let i=0;i<n;i++) {
    const a=tau*i/n;
    c.plate(corners(.20*r,3.45*r/n,1),...hoop(r*.93,a),0,11,1.4,brass,.8,0,a);
  }
  for(const [i,[x,y]] of regular(r*.5,6).entries())
    c.plate(corners(.66*r,.12*r,2),x,y,-1,10,2,brass,.78,0,tau*i/6);
  c.disk(0,0,1,.25*r,18,bronze);c.ring(0,0,0,.245*r,4,brass);c.bolt(0,0,4,r*.16,.6);
  mount(c,name,x,y,z);
}

function bench() {
  const c=new Cast();
  for(let i=-4;i<=4;i++)c.plate(corners(1870,128,4),0,i*134,-95,36,3,walnut,.13,2);
  c.plate(corners(1330,1090,162),0,0,-89,9,4,bronze);
  c.plate(corners(1313,1060,165),0,0,-82,8,3,0x1e3c45,.07,3);
  for(const s of [-1,1]) {
    for(let i=0;i<4;i++)c.rod([[s*(614+i*9),-481,-79],[s*(614+i*9),481,-79]],i===2?3:1,i===2?brass:bronze,.6,0,1);
    for(let i=-26;i<=26;i++)c.rod([[s*603,i*18,-79],[s*603,i*18+9,-79]],1.1,brass,.25,0,1);
    for(const t of [-1,1]) {
      const x=s*730,y=t*410;
      c.disk(x,y,-67,154,30,bronze);c.disk(x,y,-62,142,12,black);
      c.ring(x,y,-63,150,8,brass);c.ring(x,y,-58,138,2,gold);
      cog(`Wheel${s<0?'L':'R'}${t<0?'B':'T'}`,800+x,450-y,-45,106,30);
      c.rod([[s*835,t*201,-64],[s*717,t*240,-43],[s*570,t*391,-39],[s*517,t*540,-44]],22,bronze);
      c.rod([[s*835,t*201,-40],[s*717,t*240,-19],[s*570,t*391,-15],[s*517,t*540,-20]],5,gold);
      for(let i=0;i<3;i++)c.plume([[s*(807-i*22),t*151,-42,13],[s*(759-i*28),t*212,-34,19],
        [s*(689-i*28),t*270,-13,11],[s*(655-i*33),t*319,-15,0]],i===1?gold:brass);
    }
  }
  // A bound leather folio and the recessed rails supporting the card fan.
  const base=new Cast();
  for(const [w,h,r,z,mat,finish] of [[659,725,97,-68,black,0],[646,711,97,-58,brass,0],
    [629,695,92,-53,0x642f20,2],[587,657,89,-49,bronze,0],[564,634,81,-43,0x16444c,3]])
    base.plate(corners(w,h,r),0,0,z,12,7,mat,finish?.1:.8,finish);
  fillet(base,615,683,96,-46,gold,1.8);fillet(base,542,610,81,-40,brass,1.4);
  for(const s of [-1,1])for(const t of [-1,1]) {
    base.bolt(s*271,t*272,-40,8,.8*s*t);
    base.rod([[s*200,t*302,-37],[s*225,t*272,-37],[s*264,t*237,-37]],3,gold);
    base.plate(diamond(11,23),s*229,t*272,-36,6,2,brass,.75,0,s*t*.75);
  }
  for(let i=0;i<3;i++)base.ring(0,114,-41,177+i*5,i===0?1.5:.8,brass,.75,100);
  for(let i=0;i<32;i++) {
    const a=i*tau/32;
    base.plate(diamond(i%4?7:20,2),cos(a)*190,sin(a)*190+114,-40,2,0,brass,.6,0,a);
  }
  mount(base,'Folio',1148,475,0);
  c.mesh('Desk',scene);
}

function instrument() {
  const x=449,y=450,c=new Cast(),dial=new Cast(),ticks=new Cast();
  c.disk(0,0,-61,361,27,black);c.ring(0,0,-49,351,13,bronze,.8,128);
  c.ring(0,0,-35,347,5,brass,.8,128);c.ring(0,0,-34,359,2,gold,.8,128);
  c.disk(0,0,-24,331,40,bronze);c.disk(0,0,-16,320,22,walnut,.19,2,144);
  c.ring(0,0,-16,327,8,brass,.82,160);c.ring(0,0,-12,315,2.7,light,.88,160);
  c.disk(0,0,-12,300,15,ink);c.ring(0,0,-9,300,6,gold,.93,144);
  for(const [i,[a,b]] of regular(308,32).entries())c.bolt(a,b,-10,4,i*.89);
  c.disk(0,0,0,247,23,iron);c.ring(0,0,1,246,7,brass,.86,140);
  c.disk(0,0,6,235,9,sea,.12,3,160);
  c.ring(0,0,7,232,3,light,.81,144);c.ring(0,0,8,224,1.9,teal,.54,144);
  for(let i=0;i<24;i++) {
    const a=tau*i/24;
    c.plate(diamond(i%3===0?96:77,i%3===0?17:7),...hoop(127,a),8,1,.5,i%3===0?brass:0x2b7376,.51,0,a);
    if(i%3===0)c.plate(diamond(79,10),...hoop(134,a),10,2,.3,0x194545,.3,0,a);
  }
  for(let i=0;i<96;i++) {
    const a=tau*i/96;
    dial.plate(corners(21,12,2),...hoop(338,a),-22,20,2,i%4?brass:gold,.82,0,a);
    ticks.plate(corners(i%4===0?27:12,i%4===0?5:2,0.5),...hoop(273,a),0,6,.45,i%4===0?light:brass,.85,0,a);
  }
  for(let i=0;i<12;i++) {
    const a=i*tau/12;
    const [u,v]=hoop(274,a);
    dial.plate(diamond(36,18),u,v,6,12,2,brass,.82,0,a);
    dial.plate(diamond(29,12),u,v,10,9,1.5,ink,.85,0,a);
    dial.stone(u,v,14,22,9,i%3?teal:aqua,a);
  }
  for(const r of [256,290])ticks.ring(0,0,-1,r,1.2,brass,.88,160);
  mount(c,'Bezel',x,y,0);mount(dial,'Ratchet',x,y,0);mount(ticks,'Gauge',x,y,0);
  const cap=new Cast();
  for(const s of [-1,1])for(let j=0;j<3;j++)cap.plume([[0,0,0,14],[s*53,7-j*14,4,13],
    [s*(91-j*11),25-17*j,0,6],[s*(122-j*15),36-24*j,-5,0]],j%2?brass:gold);
  cap.plate(diamond(40,48),0,0,15,15,5,brass);cap.plate(diamond(31,39),0,0,21,10,2,light);
  cap.plate(diamond(25,33),0,0,26,5,2,iron);cap.stone(0,0,29,20,28,aqua);
  mount(cap,'Needle',x,161,43);
}

function key(name,x,y,w,h,z,col,primary=false) {
  const c=new Cast(),r=Math.min(h*.35,28);
  const layer=(pad,d,depth,bevel,mat,metal,finish=0)=>
    c.plate(corners(w-pad*2,h-pad*2,r-pad*.43),0,0,d,depth,bevel,mat,metal,finish);
  layer(-3,-24,22,5,black,.49);layer(-1,-15,12,4,bronze,.8);
  layer(2,-10,9,3,gold,.86);layer(7,-7,7,3,bronze,.86);
  layer(10,0,9,5,col,.29,3);
  fillet(c,w-24,h-24,r-4,.5,primary?light:brass,1.6);
  if(w>290)for(const s of [-1,1]) {
    c.plate(diamond(12,17),s*(w/2-26),0,7,8,1,gold);
    c.stone(s*(w/2-26),0,9,7,11,primary?0xffbf49:teal);
    if(primary)for(let j=0;j<3;j++)c.plume([[s*(w/2-12),-19+j*12,-17,13],
      [s*(w/2+14+j*8),-12+j*9,-15,12],[s*(w/2+31+j*13),8+j*15,-14,0]],j===1?brass:gold);
  }
  mount(c,name,x,y,z);
}
function dialKey(name,x,y,r) {
  const c=new Cast();
  c.disk(0,0,-16,r+6,29,bronze);c.ring(0,0,-12,r+2,5,brass);
  c.disk(0,0,-4,r,15,ink);c.ring(0,0,-3,r-2,4,gold);
  c.dome(0,0,-7,r-7,r-7,9,sea,.27);c.ring(0,0,0,r-10,1.5,brass);
  mount(c,name,x,y,57);
}

bench();instrument();
key('Persona',449,677,382,91,123,0x172939);
key('Deck',1148,468,430,88,85,0x271b25);
key('Practice',1148,600,423,96,35,0xbd3d1c,true);
key('Invite',1020,733,224,83,30,0x17475b);
key('Edit',1276,733,224,83,30,0x17475b);
key('Profile',157,56,243,64,15,0x1c3641);
for(const [name,x] of [['FolioKey',1144],['Shop',1284],['History',1424]])key(name,x,55,123,59,10,0x203740);
dialKey('Settings',1542,55,31);dialKey('Previous',112,448,41);dialKey('Next',786,448,41);
const title=new Cast();
for(const s of [-1,1]) {
  title.rod([[s*190,0,0],[s*263,0,0],[s*293,9,0]],2,gold);
  title.rod([[s*160,-21,0],[s*208,-21,0],[s*237,-8,0]],1.5,brass);
  title.stone(s*270,3,2,12,6,aqua);
}
mount(title,'Inscription',677,54,12);
await save(scene,'Console');

import { Cast, Group, black, iron, gold, light, brass, bronze, teal, corners, diamond, hoop, regular, save, tau } from './metal.mjs';

const world=new Group(),desk=new Cast();
for(let i=-4;i<=4;i++)desk.plate(corners(1730,113,9),0,i*119,-69,12,3,0x5b3225,.11,2);
for(const [w,h,r,z,color,mat] of [[1340,994,178,-55,black,0],[1315,961,168,-46,brass,0],
  [1292,931,151,-40,0x81432a,2],[1238,900,156,-33,gold,0],[1218,882,143,-29,iron,0],
  [1204,860,140,-24,0x5f4933,0],[1190,850,135,-20,0x466077,7]])
  desk.plate(corners(w,h,r),0,16,z,13,6,color,mat?.08:.72,mat);

// Two opposing brass clocks, each with a separate rotating escapement.
for(const s of [-1,1]) {
  const y=s>0?319:-214;
  desk.disk(0,y,-13,101,15,bronze);
  desk.disk(0,y,-9,93,10,0x152737,.35,3);
  desk.ring(0,y,-5,93,4,gold);desk.ring(0,y,-4,84,2,brass);
  for(let j=0;j<28;j++) {
    const a=tau*j/28,[u,v]=hoop(89,a);
    desk.plate(diamond(4,1.4),u,y+v,0,1,0,light,.74,0,a);
  }
  for(const t of [-1,1]) {
    const x=655*t,cornerY=367*s;
    desk.disk(x,cornerY,-29,145,24,bronze);desk.ring(x,cornerY,-19,141,9,brass);
    desk.ring(x,cornerY,-11,130,2.6,gold);desk.disk(x,cornerY,-15,125,25,black);
    const wheel=new Cast();
    for(const [i,[a,b]] of regular(104,32).entries())wheel.plate(corners(22,12,2),a,b,0,10,1.5,brass,.8,0,i*tau/32);
    wheel.ring(0,0,1,94,8,bronze);wheel.ring(0,0,6,91,2,light);
    for(const [i,[a,b]] of regular(54,8).entries())wheel.plate(corners(77,13,4),a,b,-1,11,3,brass,.86,0,i*tau/8);
    wheel.ring(0,0,1,42,6,gold);
    const interactive=s<0&&t<0;
    const cap=interactive?new Cast():wheel;
    cap.disk(0,0,4,36,21,iron);
    cap.stone(0,0,9,28,28,s===1?0xde6543:0x31d5ea);
    if(interactive) {
      cap.ring(0,0,6,33,1.7,light);
      for(const [i,[a,b]] of regular(27,4,tau/8).entries())cap.bolt(a,b,6,3,i*tau/4);
      cap.mesh('WindingKey',world,x,cornerY,-7);
      const vanes=new Cast();
      for(const [i,[a,b]] of regular(78,8,tau/16).entries()) {
        vanes.plate(diamond(24,11),a,b,5,8,2,bronze,.8,0,i*tau/8+tau/16);
        vanes.stone(a,b,7,19,7,0x45ffff,i*tau/8+tau/16);
      }
      vanes.mesh('Shutters',world,x,cornerY,-7);
      const pipe=new Cast(),tube=new Cast();
      const channel=[[0,0,0],[49,57,1],[123,92,0],[208,97,-2]];
      tube.rod(channel,10,bronze,.76,0,28,10);
      tube.rod(channel.map(([x,y,z])=>[x,y,z+5]),7.5,gold,.82,0,28,10);
      tube.rod(channel.map(([x,y,z])=>[x,y,z+8]),5.2,0x173341,.24,0,28,10);
      tube.plate(diamond(35,20),208,97,12,14,3,bronze);
      tube.plate(diamond(28,15),208,97,15,5,2,gold);
      tube.plate(diamond(22,11),208,97,17,5,1,iron);
      tube.stone(208,97,19,16,7,teal);
      tube.mesh('Pipe',world,x+91,cornerY+94,-4);
      pipe.rod(channel,4.3,0x65e8f5,.33,1,28,8);
      pipe.mesh('Conduit',world,x+91,cornerY+94,7);
    }
    wheel.mesh('Clock'+(t<0?'West':'East')+(s<0?'South':'North'),world,x,cornerY,-7);
    for(let i=0;i<3;i++)desk.plume([[t*(825-i*21),s*177,-12,10],[t*(732-i*39),s*282,2,13],
      [t*(558-i*24),s*360,7,9],[t*(466-i*29),s*456,0,0]],i===1?gold:brass);
    desk.rod([[t*624,s*23,-8],[t*625,s*161,-7],[t*596,s*248,3],[t*512,s*317,2],[t*350,s*353,-8]],8,bronze);
    desk.rod([[t*624,s*23,0],[t*625,s*161,1],[t*596,s*248,11],[t*512,s*317,10],[t*350,s*353,0]],2.5,gold);
    for(let j=0;j<9;j++)desk.bolt(t*637,s*(42+21*j),-18,4,j*.6);
    for(let j=0;j<3;j++)desk.plume([[t*68,y+s*20,-5,7],[t*(127+j*30),y+s*(54+j*16),-6,8],
      [t*(215+j*42),y+s*(73+j*17),-9,3],[t*(331+j*47),y+s*(51+j*25),-7,0]],j===1?brass:0x345566);
  }
}
const cut=52;
for(const r of [44,57,78,86])desk.ring(0,cut,-16,r,1.15,0x9d7952,.65);
for(let j=0;j<16;j++) {
  const a=tau*j/16;
  desk.plate(diamond(j%4===0?51:32,j%2===0?6:3),0,cut,-16,1,0,0x997646,.67,0,a);
}
for(const s of [-1,1]) {
  for(const dy of [-4,4])desk.rod([[s*90,cut+dy,-18],[s*571,cut+dy,-18]],1.3,0x9a7f5d,.55,0,1);
  for(let i=0;i<11;i++)desk.plate(diamond(i===0?24:4,i===0?6:3),s*(106+i*46),cut,-16,1,0,brass);
  desk.plate(diamond(42,27),s*570,cut,-11,10,3,bronze);
  desk.plate(diamond(33,22),s*570,cut,-8,10,2,gold);
  desk.stone(s*570,cut,-4,25,16,teal);
}
desk.mesh('Meridian',world);
await save(world,'Meridian');

// Convex, open bezels are filled with the selected card's art in the client.
for(const variant of ['Soldier','Sentinel','Spire']) {
  const setting=new Group(),base=new Cast();
  if(variant==='Sentinel') {
    const guard=[[0,-75],[53,-50],[68,-21],[68,58],[46,68],[0,58],[-46,68],[-68,58],[-68,-21],[-53,-50]];
    base.plate(guard,0,0,-4,14,3,0xc8d1da);
    base.plate(guard.map(([x,y])=>[x*.92,y*.89]),0,0,1,8,2,iron);
  }
  if(variant==='Spire')for(const s of [-1,1])for(let j=0;j<3;j++)
    base.plume([[s*49,j*11-28,2,9],[s*60,j*13,3,8],[s*68,27+j*15,3,0]],j%2?light:gold);
  base.disk(0,0,5,62,23,bronze,.73,0,48);base.ring(0,0,6,60,4,brass,.87,56);
  base.ring(0,0,10,56,3,gold,.83,56);base.ring(0,0,11,52,2,iron,.82,56);
  for(const s of [-1,1]) {
    base.plate(diamond(9,19),s*59,0,13,8,1.6,brass);
    base.stone(s*59,0,14,6,12,light);
  }
  base.mesh('Seat',setting).scale.y=1.12;
  await save(setting,variant);
}

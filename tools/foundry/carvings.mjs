import {Cast,Group,black,gold,light,pearl,bronze,brass,diamond,save} from './metal.mjs';
import {strict as assert} from 'node:assert';

// Sculpt in the same 100 units per metre as the board. The plinth stays put when the head turns.
const signs=[-1,1];
const side=(points,s)=>points.map(([x,...tail])=>[s*x,...tail]);
const ball=(part,x,y,z,rx,ry,rz,col,angle=0,n=16)=>part.dome(x,y,z,rx,ry,rz,col,.18,0,angle,n);
const tuft=(part,path,col,s=1)=>part.plume(side(path,s),col,.19,.76,0,8);
function eyes(part,s,x,y,z,r,glow) {
  ball(part,s*x,y,z,r*1.44,r*1.08,r*.68,black,s*.27,12);
  part.dome(s*x,y,z+1,r*1.18,r*.72,r*.7,glow,.09,1,s*.28,12);
  ball(part,s*(x-.7),y,z+r*.67,r*.31,r*.64,r*.29,black,0,10);
  ball(part,s*x-1,y+1,z+r*.9,.85,.85,.8,pearl,0,8);
}

async function sculpt(id,design) {
  const scene=new Group(),chest=new Cast(),head=new Cast(),trim=new Cast();
  const shade=design(chest,head,trim);
  chest.disk(0,0,12.2,51.8,8,shade,.21,0,48);
  chest.mesh('Torso',scene);
  const joint=head.mesh('Face',scene);
  trim.mesh('Detail',joint);
  const triangles=[chest,head,trim].reduce((sum,p)=>sum+p.indices.length/3,0);
  assert(triangles<24000,`${id} triangle budget: ${triangles}`);
  console.log(id,triangles,'triangles');
  await save(scene,`Carving${id}`);
}

// Dark chestnut mane, double crescent tusks and a rosewood snout.
await sculpt(1000648,(chest,head,trim)=>{
  const bark=0x6c3023,rust=0xae4b24,amber=0xe68242,hide=0x482227;
  ball(chest,0,-6,22,45,44,18,hide);
  ball(head,0,0,33,35,34,26,bark,0,24);
  for(const s of signs) {
    for(let i=0;i<5;i++)tuft(chest,[[15,15-i*9,24,14],[32,22-i*12,28,12],[52-i*2,23-i*15,19,0]],i%2?bark:rust,s);
    tuft(head,[[17,17,34,14],[36,31,32,13],[46,50,23,0]],rust,s);
    tuft(head,[[23,21,42,7],[37,34,39,7],[44,48,27,0]],hide,s);
    eyes(head,s,18,4,54,5.7,0xffb52c);
    tuft(head,[[4,11,56,4],[20,15,54,7],[37,22,39,0]],amber,s);
    tuft(head,[[13,-5,49,14],[31,-11,45,14],[37,-29,42,4]],rust,s);
    tuft(trim,[[14,-28,52,9],[32,-26,59,8],[43,-15,60,6],[47,4,58,4],[43,18,56,0]],pearl,s);
    trim.plume(side([[15,-25,51,10],[22,-26,56,9],[26,-25,57,8]],s),brass);
  }
  for(let i=-2;i<=2;i++)tuft(head,[[i*6,12,43,10],[i*9,31,38,10],[i*11,50-5*Math.abs(i),21,0]],i%2?bark:amber);
  ball(head,0,-17,57,23,16,14,hide);
  ball(head,0,-15,65,21,13,10,0xcb785a);
  for(const s of signs)ball(head,9*s,-14,74,4.2,6.2,2,black,s*.3,12);
  trim.ring(0,-27,75,8.3,2.1,gold,.84,20);
  return 0x371925;
});

// A lean marbled wolf, layered guard hairs, dark muzzle and red throat clasp.
await sculpt(1069668,(chest,head,trim)=>{
  const slate=0x344963,blue=0x577791,white=0xe2e7d8,gray=0xacc6c7;
  ball(chest,0,-8,19,39,43,16,slate);
  ball(head,0,5,35,30,32,20,slate,0,22);
  for(const s of signs) {
    for(let i=0;i<5;i++) {
      tuft(chest,[[6,17-i*9,29,11],[30,13-i*9,33,14],[54-3*i,22-15*i,23,0]],i%2?blue:slate,s);
      tuft(chest,[[5,12-i*9,33,8],[24,2-i*8,44,9],[44-5*i,1-12*i,32,0]],i%2?gray:white,s);
    }
    head.plate(side([[11,23],[38,56],[39,27],[23,4]],s),0,0,39,14,2,slate,.27);
    head.plate(side([[21,25],[36,48],[34,26],[25,16]],s),0,0,41,6,1,0x181b32,.15);
    for(let i=0;i<3;i++)tuft(head,[[9,8-7*i,44,8],[22,5-6*i,48,10],[41-2*i,7-11*i,40,0]],i==0?blue:white,s);
    eyes(head,s,14,7,54,4.8,0x5cf9ed);
    tuft(head,[[4,11,57,3],[13,16,52,5],[28,23,43,0]],gray,s);
    tuft(head,[[4,-8,50,10],[10,-13,57,9],[14,-18,55,5]],white,s);
    tuft(trim,[[12,-15,59,3.6],[12,-20,60,2.6],[9,-26,59,0]],pearl,s);
    tuft(trim,[[0,20,50,6],[9,35,42,6],[14,44,37,0]],blue,s);
  }
  ball(head,0,-19,47,14,11,10,black);
  ball(head,0,-10,61,12,10,10,gray);
  ball(head,0,-10,69,9,6,5,0x161826);
  head.plate([[0,21],[-4,13],[0,-6],[4,13]],0,0,58,7,1,white,.3);
  chest.plate(diamond(12,10),0,-39,42,5,1.3,gold);
  chest.stone(0,-39,44,8,8,0xc73933);
  return 0x122634;
});

// Snow mantle around a recessed blue face, a pair of curled horns and three ice braids.
await sculpt(1000090,(chest,head,trim)=>{
  const ice=0x9adcf1,shade=0x326080,white=0xf5efe0,skin=0x224963;
  ball(chest,0,-16,24,45,33,24,shade);
  ball(head,0,10,34,34,34,21,ice);
  for(const s of signs) {
    ball(chest,s*37,-17,29,18,18,16,ice);
    for(let i=0;i<4;i++)tuft(chest,[[11,3-i*8,34,11],[30,3-i*8,41,11],[50-i*3,-6-i*10,31,0]],i%2?ice:white,s);
    trim.plume(side([[19,20,28,12],[38,23,30,10],[49,34,32,7],[46,46,36,4],[37,51,40,0]],s),0xe5c074,.46,1);
    trim.plume(side([[19,20,29,13],[27,21,29,13],[32,22,30,11]],s),0x815133,.7,1);
    for(let i=0;i<3;i++)tuft(head,[[15,16-7*i,38,9],[29,13-7*i,46,11],[36-i,1-i*9,38,0]],i%2?ice:white,s);
  }
  for(let j=-2;j<=2;j++)tuft(head,[[j*7,21,38,9],[j*9,34,41,10],[j*11+8,52-6*Math.abs(j),23,0]],j%2?ice:white);
  ball(head,0,6,50,24,20,15,skin,0,24);
  ball(head,0,-5,59,17,10,10,shade);
  for(const s of signs) {
    eyes(head,s,11,10,64,4.7,0x8dffff);
    tuft(head,[[1,16,66,4],[11,22,61,6],[26,22,54,0]],white,s);
    tuft(head,[[10,-9,66,3.7],[15,-3,67,3.5],[16,4,65,0]],pearl,s);
    ball(head,s*4,3,66,2.1,1.5,1.7,black);
  }
  for(let j=-2;j<=2;j++) {
    tuft(head,[[j*7,-8,52,9],[j*9,-22,55,9],[j*10,-43+Math.abs(j)*7,47,0]],j%2?ice:white);
    if(j%2===0)trim.stone(j*10,-37+Math.abs(j)*6,53,4.6,11,0x4cbbea);
  }
  return 0x203556;
});

// A jade sentry in a carved scarlet headdress. The wooden shield has its own metal rim and boss.
await sculpt(1069542,(chest,head,trim)=>{
  const jade=0x2c9b8d,shadow=0x163e45,scarlet=0xc5323a,orange=0xf17a44;
  ball(chest,0,-16,24,41,31,22,shadow);
  ball(head,0,10,36,24,25,18,jade);
  for(const s of signs) {
    tuft(head,[[14,6,33,11],[36,12,32,8],[51,28,21,0]],jade,s);
    tuft(head,[[12,8,43,4],[32,12,37,5],[43,22,29,0]],shadow,s);
    for(let i=0;i<4;i++)tuft(trim,[[6,25,31,8],[s*(7+i*6),38-i*3,33,9],[s*(4+i*11),57-i*6,20,0]],i%2?orange:scarlet);
    eyes(head,s,10,10,52,5,0xffe476);
    head.plate(side([[1,16],[20,25],[20,18],[7,13]],s),0,0,56,5,1,shadow,.27);
    tuft(head,[[10,-5,54,5],[20,1,57,4],[26,14,50,0]],pearl,s);
    chest.plate(side([[19,-11],[27,3],[44,3],[52,-13],[43,-25]],s),0,0,36,11,2,gold);
    ball(chest,s*37,-22,38,11,12,9,jade);
    for(let i=0;i<3;i++)ball(chest,s*(29+i*5),-23,44,3,5,4,jade);
  }
  head.plate([[-20,25],[0,31],[20,25],[0,17]],0,0,53,7,1,gold);
  head.stone(0,24,55,5,7,0xeb4542);
  head.plate([[0,15],[-5,1],[0,-5],[5,1]],0,0,60,9,2,jade,.25);
  const guard=[[0,6],[32,-7],[28,-30],[0,-50],[-28,-30],[-32,-7]];
  chest.plate(guard,0,0,60,10,2,brass);
  chest.plate(guard.map(([x,y])=>[x*.88,y*.86]),0,-3,62,4,1.5,bronze,.16,2);
  for(const s of signs) {
    chest.rod(side([[0,-4,65],[26,-12,65],[19,-28,65],[0,-43,65]],s),1.4,gold,.77,0,10);
    chest.plate(side([[6,-13],[24,-14],[16,-26],[8,-27]],s),0,0,65,3,1,scarlet,.27);
    chest.bolt(s*23,-11,68,2.5);
  }
  chest.plate(diamond(11,15),0,-21,67,6,1.5,light);
  chest.stone(0,-21,69,7,11,jade);
  return 0x123235;
});

import { black, gold, light, brass, pearl, bronze, diamond, tau, hoop } from './metal.mjs';
import { ball, eye, sides, side, statuette, taper } from './statuette.mjs';

// The bell hangs off the red collar. Two tapered horn coils curl behind the ears.
await statuette(9201,(body,head,bell)=>{
  const fleece=0xfff0bf,white=0xfffcdd,soot=0x54424c,cheek=0xaf7374;
  ball(body,0,-20,21,34,31,20,0xdbb889);
  for(let i=0;i<12;i++) {
    const [x,y]=hoop(36,i*tau/12);
    ball(body,x,y,22,15,15,12,i%2?fleece:0xe3c99e,0,12);
  }
  for(const s of sides) {
    const loop=[[24,23,29,11],[34,36,29,10],[49,32,27,8],[53,18,30,7],[45,10,35,5.7],[36,16,40,3],[42,23,43,.2]];
    taper(head,s,loop,0xc98a4d);
    taper(head,s,loop.map(([x,y,z,r])=>[x-1,y,z+r*.69,r*.22]),light);
    taper(head,s,[[18,5,37,9],[36,2,43,11],[51,-8,40,1.7]],soot);
    taper(head,s,[[25,5,46,3],[37,2,52,5],[47,-6,44,0]],0xe79389);
    ball(body,s*25,-31,39,10,13,8,soot,-s*.6,14);
    ball(body,s*23,-28,43,3.1,6,3,0x8e6862,-s*.64,10);
  }
  ball(head,0,3,39,27,33,21,soot,0,22);
  for(let i=-2;i<=2;i++)ball(head,i*11,29-2*i*i,43,13,14,11,i%2?fleece:white,i*.24,14);
  for(let i=-1;i<=1;i++)ball(head,i*13,41-3*i*i,33,13,11,11,i?fleece:white,0,14);
  for(const s of sides) {
    eye(head,s*12,5,57,6.4,0xf4bc45,s*.07);
    ball(head,s*18,-5,55,5.8,3.5,2,cheek,s*.22,12);
  }
  ball(head,0,-10,57,14,11,9,0xdfaa8c);
  ball(head,0,-8,66,5.8,3.5,2.2,0x452032);
  head.rod([[-5,-13,65],[0,-15,66],[5,-13,65]],.95,0x723731,.15,0,6);
  head.rod([[-23,-18,46],[0,-26,51],[23,-18,46]],5,0xbd262b,.15,0,12,10);
  bell.ring(0,-27,54,5.2,1.7,gold,.85,20);
  bell.dome(0,-35,58,8,8,7,brass,.83);
  bell.plate([[-10,-40],[10,-40],[6,-33],[-6,-33]],0,0,64,9,1.1,gold);
  bell.dome(0,-42,60,2.8,3.5,2.7,light);bell.stone(0,-35,65,2.5,4,0x58c6dc);
  return 0x36344b;
});

// A wide lily seat, folded hind legs and a mobile translucent-looking throat sac.
await statuette(9202,(body,head,sac)=>{
  const pond=0x124547,leaf=0x308853,lime=0x84cf39,lit=0xc7eb48,moss=0x3f983e;
  ball(body,0,-28,20,48,16,12,leaf);
  ball(body,0,-17,29,30,27,21,moss);
  for(const s of sides) {
    ball(body,s*32,-18,25,16,21,13,moss,-s*.54);
    for(let i=0;i<3;i++) {
      const x=17+i*8,y=-42+i*4;
      taper(body,s,[[26,-16,39,5],[18,-30,45,4],[x,y,48,2]],lime);
      ball(body,s*x,y,49,3.6,3.4,3.1,lit,0,10);
    }
    for(let i=0;i<2;i++)taper(body,s,[[27,-25,19,3],[s*3+37+i*5,-7,20,5],[42+i*7,19+i*8,17,0]],i?leaf:0x67bd77);
  }
  ball(head,0,9,37,40,24,21,lime,0,22);
  ball(head,0,0,44,35,15,18,0xc2e759);
  for(const s of sides) {
    ball(head,s*22,27,42,15,18,14,moss);
    ball(head,s*22,28,48,13,14,11,lime);
    ball(head,s*22,28,54,10,11,7,0xffbf2e);
    ball(head,s*22,29,60,8.2,4.2,2.8,black,.08*s,16);
    ball(head,s*22-3,31,63,2.1,2.1,1.1,pearl,0,10);
    ball(head,s*7,12,57,2.1,3,1.8,pond,.35*s,10);
    for(let i=0;i<3;i++)ball(head,s*(22+i*5),8+i%2*4,55-i*2,1.6,1.6,1.6,0x4b982c,0,8);
  }
  head.rod([[-33,6,53],[-22,0,60],[0,-4,63],[22,0,60],[33,6,53]],1.45,0x3e3035,.1,0,20);
  ball(sac,0,-19,45,21,16,14,0xffdf68,0,22);
  for(let i=-1;i<=1;i++)sac.rod([[i*8,-9,56],[i*10,-18,59-Math.abs(i)*2],[i*7,-29,55]],.8,0xe2a63c,.18,0,8);
  for(let i=0;i<5;i++)taper(head,1,[[1,39,32,3],[5+i*2,46,31+i,4.4],[i*6-7,47+8*Math.sin(i*.8),26,0]],i%2?0xed5681:0xffb5b0);
  return pond;
});

// Volcanic scales and a separate lower jaw. The upper teeth stay attached to the snout.
await statuette(9239,(body,head,jaw)=>{
  const ash=0x40203a,red=0xb2372a,hide=0xe35f27,ember=0xff9937,throat=0x872436;
  ball(body,0,-12,21,39,40,14,red);
  for(const s of sides) {
    for(let i=0;i<5;i++) {
      const y=27-i*12;
      taper(body,s,[[16,y-12,23,11],[35,y-1,23,11],[51-Math.abs(2-i)*4,y+10,17,0]],i%2?ash:red);
      taper(body,s,[[26,y-9,35,2.4],[38,y+1,32,2],[47-Math.abs(2-i)*4,y+8,22,0]],ember);
    }
    for(let i=0;i<2;i++)taper(head,s,[[13+i*8,17,27,11],[17+i*11,38,24,9],[23+i*15,54-i*14,19,0]],i?ash:hide);
  }
  ball(head,0,9,36,32,33,18,red,0,22);
  taper(head,1,[[0,23,43,8],[0,43,35,9],[0,57,25,0]],ember);
  ball(head,0,-9,47,28,27,10,ash);
  ball(jaw,0,-27,47,27,16,15,hide,0,22);
  ball(jaw,0,-23,54,25,13,10,throat);
  ball(jaw,0,-26,61,17,6,5,0xeb6567);
  for(const s of sides) {
    eye(head,18*s,15,49,6.5,light,s*.44);
    taper(head,s,[[3,20,53,5],[19,25,52,7],[34,35,39,0]],ember);
    for(let i=0;i<3;i++) {
      const x=9+i*7,y=6-i*2;
      taper(head,s,[[x,y,60,4.3],[x+1,y-9,65,2.9],[x,y-17+(i===1?-3:1),65,0]],pearl);
      taper(jaw,s,[[x,-30,62,4],[x+1,-24,66,3],[x,-16+i,66,0]],pearl);
    }
    taper(head,s,[[17,4,42,9],[29,5,48,8],[40,14,49,0]],hide);
    taper(head,s,[[4,28,47,4],[17,35,43,2.5],[29,40,34,0]],ash);
  }
  ball(head,0,6,57,26,11,14,hide,0,24);
  for(const s of sides) {
    ball(head,10*s,7,70,3.5,3,2,ash,s*.38,12);
    ball(head,s*6,12,67,4,2.2,2.5,ember,0,12);
  }
  for(let i=-1;i<=1;i++)taper(head,1,[[i*6,-1,66,3],[i*6,-4,68,2],[i*6,-8,68,0]],pearl);
  return 0x30192c;
});

// The tail loops behind the ears; the paws and cap of the acorn form one mobile grip.
await statuette(9240,(body,head,grip)=>{
  const chestnut=0xae4a26,copper=0xe77e2b,cream=0xffdb9e,umber=0x582239;
  taper(body,1,[[-3,-31,20,11],[30,-17,19,15],[40,15,26,17],[21,36,26,15],[11,28,28,10],[24,19,33,0]],chestnut);
  for(const i of [0,1,2]) {
    const x=i*6;
    taper(body,1,[[7,-33,24,3],[29+x,-8,32,5],[34+x,17,36,5],[20+x,37+i*4,33,3.5],[12,30+i*4,31,0]],i===1?cream:copper);
  }
  ball(body,-8,-20,32,25,28,15,chestnut);
  ball(body,-9,-23,42,18,21,10,cream);
  for(const s of sides) {
    const x=-11+s*16;
    taper(head,1,[[x,14,32,11],[x+s*6,34,36,10],[x+s*10,53,33,0]],chestnut);
    taper(head,1,[[x,20,42,6],[x+s*6,31,44,6],[x+s*9,45,39,0]],0xf9a784);
    taper(head,1,[[x,35,33,4],[x+s*7,45,30,3],[x+s*16,53,24,0]],copper);
  }
  ball(head,-10,7,45,27,26,18,copper,0,22);
  for(const s of sides) {
    ball(head,-10+s*17,-2,49,13,12,11,cream,s*.38);
    eye(head,-10+s*13,10,60,7.1,0x483228,s*.15);
    taper(head,1,[[-10+s*8,20,58,2.3],[-10+s*15,22,56,2.5],[-10+s*19,20,55,0]],umber);
    for(let i=0;i<2;i++)head.rod([[-10+s*17,-4+i*3,59],[-10+s*25,-6+i*6,60],[-10+s*36,-8+i*8,55]],.55,cream,.2,0,6);
  }
  ball(head,-10,-5,61,11,8,6,cream);
  ball(head,-10,-2,67,5,3.1,3,umber);
  for(const s of sides)head.plate([[-2,4],[2,4],[2,-3],[-2,-4]],-10+s*2.4,-11,65,3,.35,pearl,.12);
  ball(grip,2,-29,58,13,15,10,0xbc651f,-.28);
  ball(grip,3,-21,61,15,7,10,umber,-.22);
  for(let i=-2;i<=2;i++)grip.bolt(3+i*5,-20-i,71,1.4,.33);
  taper(grip,1,[[5,-18,58,3],[9,-13,60,3],[17,-11,57,1.6]],brass);
  taper(grip,1,[[10,-13,60,2],[19,-8,61,5],[27,-4,53,0]],0x84b742);
  for(const s of sides) {
    ball(grip,2+s*13,-32,61,6,8,6,copper,-s*.67);
    for(let i=0;i<3;i++)ball(grip,2+s*(9+i*2),-29-i*2,66,2,3,2,cream,s*.54,10);
  }
  return 0x1a4143;
});

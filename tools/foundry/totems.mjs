import { black, gold, brass, bronze, silver, pearl, light, corners, diamond, regular } from './metal.mjs';
import { ball, sides, side, statuette, taper } from './statuette.mjs';

// A split copper censer. Three tongues of flame turn as a unit inside its crown.
await statuette(9003,(body,head,fire)=>{
  const soot=0x482133,rust=0x922b2a,heat=0xf74916,amber=0xff9b21;
  body.plate([[-26,-47],[26,-47],[16,-17],[30,14],[0,30],[-30,14],[-16,-17]],0,0,31,17,3,soot,.14,2);
  for(let i=0;i<3;i++) {
    body.plate(corners(47-i*5,7,2),0,-43+i*11,35,15,1.8,i===1?rust:brass);
    body.stone(0,-43+i*11,38,6,4,amber);
  }
  for(const s of sides) {
    for(let i=0;i<3;i++)taper(body,s,[[22-i*3,-31+i*8,25,6],[37+i*3,-8+i*9,25,8],[53-i*8,8+i*16,22,0]],i===1?heat:rust);
    head.plate(side(s,[[1,-21],[22,-16],[34,10],[26,19],[1,8]]),0,0,47,17,2.2,bronze);
    head.plate(side(s,[[3,-3],[23,2],[26,12],[7,4]]),0,0,50,4,1.2,amber,.2,1);
    head.plate(side(s,[[3,6],[29,20],[35,16],[5,0]]),0,0,53,6,1.4,gold);
    taper(head,s,[[17,-15,37,4],[28,-4,44,4],[42,12,39,4],[43,33,30,0]],gold);
    taper(fire,s,[[4,14,30,8],[17,25,31,10],[20,39,27,5],[17,52,23,0]],heat,1);
    taper(fire,s,[[3,15,43,6],[13,24,43,7],[14,38,37,0]],amber,1);
  }
  taper(fire,1,[[0,9,32,10],[-6,29,34,13],[5,44,31,8],[-3,59,29,0]],amber,1);
  taper(fire,1,[[0,12,47,7],[-2,23,47,6],[4,42,47,0]],pearl,1);
  head.plate(diamond(9,17),0,-7,56,12,1.7,brass);
  head.stone(0,-6,59,5.3,11,heat);
  return 0x3a1728;
});

// Basalt slabs interlock around an amber keystone; the central rock floats inside a metal cage.
await statuette(9004,(body,head,keystone)=>{
  const stone=0x667885,fault=0x283441,rim=0xbac3b6,glow=0xffb034;
  body.plate(regular(43,8,.39),0,-5,25,10,4,fault,.34);
  for(const s of sides) {
    body.plate(side(s,[[4,-47],[27,-43],[19,-24],[3,-26]]),0,0,40,14,3,stone,.33);
    for(let i=0;i<3;i++) {
      const slab=side(s,[[18,-12],[32,-19],[47,-9],[49,6],[36,17],[19,11]]);
      body.plate(slab,-s*Math.abs(1-i)*5,18-i*20,28+i*4,12,2.8,i===1?rim:stone,.29);
      body.plate(diamond(3.6,8),s*(39-Math.abs(1-i)*4),19-i*20,32+i*4,3,1,fault,.45,0,-s*.27);
      body.stone(s*(39-Math.abs(1-i)*4),19-i*20,34+i*4,1.8,5,glow,-s*.27);
    }
    head.plate(side(s,[[4,15],[12,46],[21,53],[34,45],[26,15]]),0,0,34,14,3,stone,.41);
    head.plate(side(s,[[9,-21],[24,-15],[30,7],[6,2]]),0,0,49,19,3.1,stone,.28);
    head.plate(side(s,[[5,7],[25,13],[24,3],[6,-1]]),0,0,54,7,1,glow,.12,1);
    head.plate(side(s,[[0,8],[7,25],[29,23],[33,14],[12,9]]),0,0,56,18,3,rim,.26);
    for(let i=0;i<2;i++)head.plate(corners(8,19-i*6,2),s*(8+i*10),-24+i*3,53-i*3,9,1.7,i?brass:rim,.35);
  }
  head.plate(diamond(10,16),0,8,59,12,2,brass);
  head.plate(diamond(6,12),0,8,63,8,1.6,fault,.28);
  head.ring(0,31,46,15,3.6,brass,.84,24);
  keystone.plate(diamond(11,16),0,32,54,9,1.35,fault);
  keystone.stone(0,32,58,8,13,glow);
  return 0x291d19;
});

// Carved aquamarine vessel, a fan of curling breakers and an independent drop of spring water.
await statuette(9005,(body,head,drop)=>{
  const bed=0x113857,deep=0x126480,wave=0x1aa5aa,foam=0x7aeee3;
  body.plate([[-19,-48],[-28,-35],[-14,-16],[-20,20],[20,20],[14,-16],[28,-35],[19,-48]],0,0,32,16,2.8,deep,.28);
  body.plate(corners(48,7,2),0,-42,36,13,1.8,gold);
  for(const s of sides) {
    taper(body,s,[[10,-34,26,7],[30,-28,28,10],[44,-12,29,6],[51,3,26,0]],wave);
    taper(body,s,[[21,-33,36,3],[35,-24,35,3],[44,-12,35,0]],foam,1);
    taper(head,s,[[5,3,28,6],[28,6,28,11],[40,21,24,7],[29,33,20,4],[25,26,21,0]],deep);
    taper(head,s,[[7,9,35,2],[26,12,36,5],[35,22,31,3],[29,29,29,0]],foam,1);
    head.plate(side(s,[[0,7],[19,17],[29,12],[26,-14],[8,-28],[0,-18]]),0,0,43,13,2.3,wave,.4);
    head.rod(side(s,[[5,0,47],[14,-5,48],[23,0,47]]),2,bed,.23,0,10);
    head.rod(side(s,[[8,-3,48],[15,-7,48],[21,-4,48]]),1,pearl,.22,1,10);
    taper(head,s,[[4,-16,48,3],[19,-13,49,4],[25,-4,44,0]],gold);
    taper(head,s,[[5,4,45,3],[18,12,47,4],[28,21,43,0]],gold);
    for(let i=0;i<3;i++)drop.dome(s*(23+i*7),41-i*8,31,2+i*.47,3+i*.52,2,foam,.13,1,s*.53,10);
  }
  head.plate(diamond(8,16),0,-16,53,7,1.5,brass);
  head.stone(0,-18,56,5,9,foam);
  head.ring(0,25,28,21,2,brass,.83,32);
  taper(drop,1,[[0,13,42,4],[0,23,42,13],[-1,34,43,9],[4,51,38,0]],0x39daf5,1);
  ball(drop,0,20,45,13,12,10,0x1aabdc);
  drop.dome(-5,25,54,3.2,5,1.4,pearl,.16,1,-.49,12);
  taper(drop,1,[[-10,19,53,2],[0,14,54,2.6],[11,20,50,0]],foam,1);
  return bed;
});

// A forked lightning rod. Swept vanes frame a violet coil with a free-moving discharge.
await statuette(9006,(body,head,arc)=>{
  const dusk=0x2c285d,violet=0x7045b4,night=0x1b2244,sky=0x74d6ff;
  body.plate([[-16,-45],[0,-52],[16,-45],[21,-10],[0,15],[-21,-10]],0,0,33,16,3,dusk);
  for(let i=0;i<3;i++)body.plate(corners(41-i*3,6,1.5),0,-22-i*10,38,12,1.4,i===1?gold:silver,.8);
  for(const s of sides) {
    for(let i=0;i<3;i++) {
      const wing=side(s,[[17,-17],[33,-10],[53,12],[27,5],[13,0]]);
      body.plate(wing,-s*i*4,21-i*17,31-i,12,1.8,i===1?violet:silver);
      taper(body,s,[[19,14-i*17,33,2],[27,18-i*17,35,3],[49-i*4,29-i*17,32,0]],sky,1);
    }
    taper(head,s,[[18,3,37,8],[22,22,33,7],[29,34,30,4],[24,50,27,0]],gold);
    head.plate(side(s,[[0,-18],[20,-12],[27,20],[0,10]]),0,0,46,8,2.3,night,.66);
    head.plate(side(s,[[3,-3],[23,5],[19,-4],[4,-8]]),0,0,50,4,1,sky,.14,1);
    head.plate(side(s,[[3,1],[28,13],[23,18],[1,9]]),0,0,52,6,1.5,violet);
    head.plate(side(s,[[3,-14],[21,-11],[15,-20],[3,-24]]),0,0,49,7,1.5,brass);
  }
  head.ring(0,26,36,17,3.4,silver,.86,32);
  head.disk(0,26,40,14.8,6,dusk,.54);
  head.stone(0,-16,54,6,14,0x9755df);
  const bolt=[[11,55],[-13,22],[-2,23],[-8,5],[15,32],[4,31]];
  arc.plate(bolt,0,0,51,7,1.4,violet,.41);
  arc.plate(bolt,0,0,54,3,.37,sky,.19,1);
  arc.rod([[-5,13,55],[2,27,56],[-6,26,56],[8,50,56]],1.34,light,.18,1,8);
  return night;
});

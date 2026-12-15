import { Cast, Group, black, iron, gold, light, brass, bronze, corners, diamond, save } from './metal.mjs';

function frame(back) {
  const c=new Cast(),obj=new Group();
  const layer=(w,h,r,y,z,mat,finish=0,metal=.77)=>c.plate(corners(w,h,r),0,y,z,4,2,mat,metal,finish);
  layer(228,326,18,0,0,black);layer(224,322,17,0,3,brass);layer(216,315,15,0,6,light);
  layer(211,309,15,0,8,iron);layer(204,302,14,0,11,iron,5,.36);
  for(const s of [-1,1]) {
    c.rod([[s*99,-125,13],[s*99,127,13]],1.25,gold,.68,0,1);
    for(const t of [-1,1]) {
      const corner=[[s*109,t*136],[s*82,t*156],[s*33,t*156],[s*73,t*148],[s*93,t*126],[s*110,t*79]];
      c.plate(corner,0,0,15,6,2,brass);
      c.rod([[s*102,t*90,18],[s*89,t*137,18],[s*44,t*151,18]],2.2,light);
      c.plate(diamond(9,18),s*92,t*139,19,5,2,bronze,.82,0,-s*t*.7);
      c.stone(s*92,t*139,20,6,13,light,-s*t*.7);
    }
    for(let i=0;i<3;i++)c.plume([[s*105,16+i*16,13,3],[s*100,40+18*i,16,6],
      [s*82,65+21*i,17,4],[s*65,81+22*i,16,0]],i===1?light:brass);
  }
  if(back) {
    for(let i=0;i<8;i++)c.plate(diamond(42-i*3,138-i*5),0,0,12+i*.4,2,1,i%2?iron:gold,.78,i%2?5:0);
    for(const r of [69,76,88])c.ring(0,0,19,r,2.2,gold);
    for(let i=0;i<12;i++)c.plate(diamond(i%3===0?15:7,i%3===0?81:59),0,0,18+i*.5,2,2,i%3?brass:light,.7,0,i*Math.PI/6);
    c.disk(0,0,29,39,9,black);c.ring(0,0,30,38,4,gold);
    c.stone(0,0,36,21,36,0x61e1ff);
  } else {
    layer(198,145,15,-81,14,brass);layer(192,138,15,-81,16,0xf8ddad,6,.08);
    for(const s of [-1,1]) {
      c.rod([[s*86,-47,19],[s*87,-99,19],[s*70,-130,19],[s*35,-133,19]],1.1,0xba8646,.24);
      c.plume([[s*50,-136,21,3],[s*74,-131,21,5],[s*90,-106,21,0]],gold);
      c.plate(diamond(12,24),s*103,-15,25,9,2,brass);
    }
    layer(233,42,12,-15,24,bronze);layer(229,38,11,-15,27,light);
    layer(222,33,10,-15,30,black);layer(214,30,10,-15,32,iron,5,.3);
    layer(125,30,13,-141,23,brass);layer(120,26,12,-141,25,black);
    layer(112,23,10,-141,27,iron,5,.24);
    for(const s of [-1,1])c.stone(s*107,-15,33,4,7,light);
  }
  c.mesh('Setting',obj);return obj;
}
await save(frame(false),'Card');
await save(frame(true),'Reverse');

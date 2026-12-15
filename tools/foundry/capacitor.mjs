import {Cast,Group,black,iron,bronze,brass,gold,light,corners,diamond,tau,regular,save} from './metal.mjs';

const frame=new Group(),body=new Cast();
for(const [w,h,r,z,c] of [[360,55,17,-5,black],[357,52,17,1,brass],[350,45,14,6,gold],[343,40,12,9,iron]])
  body.plate(corners(w,h,r),0,0,z,8,2,c);
for(const s of [-1,1]) {
  body.rod([[-148,s*26,1],[69,s*26,1],[152,s*26,1]],2.25,bronze,.76,0,2);
  body.rod([[-136,s*22,9],[145,s*22,9]],1.1,light,.74,0,1);
  body.bolt(s*172,0,10,3.8,.5*s);
}
body.plate(corners(71,53,17),-136,0,10,10,2,bronze);
body.plate(corners(67,48,15),-136,0,13,6,1.4,gold);
body.plate(corners(63,45,13),-136,0,15,5,1,0x152433,.32,3);
for(const s of [-1,1])body.plate(diamond(13,1.15),-136,s*18,16,2,0,brass);
for(let i=0;i<10;i++) {
  const x=-89+i*26.75;
  body.plate(regular(14.1,6,tau/12),x,0,11,6,.7,brass);
  body.plate(regular(12.3,6,tau/12),x,0,12,4,.55,black);
  body.plate(regular(8,6,tau/12),x,0,12.5,2,.25,0x243846,.24);
  body.plate(diamond(2.4,1.2),x,-17,11,1,0,brass);
  const quartz=new Cast(),lock=new Cast();
  quartz.stone(0,0,0,11.1,14.5,0x36c8ff);
  quartz.mesh(`Prism${i}`,frame,x,0,16);
  lock.ring(0,3.5,6,4.4,1.55,light,.87,16,0,Math.PI);
  lock.plate(corners(12,8,2),0,-2.1,8,4,.95,gold);
  lock.plate(diamond(1.75,3),0,-2.2,9.2,1,.2,black);
  lock.mesh(`Lock${i}`,frame,x,0,22);
}
body.mesh('Manifold',frame);
await save(frame,'Capacitor');

import {Cast,Group,black,iron,brass,bronze,gold,light,teal,corners,diamond,regular,tau,save} from './metal.mjs';

const clock=new Group(),chassis=new Cast(),bezel=new Cast(),dial=new Cast(),hand=new Cast(),cap=new Cast();
const center=81;
const enamel=(c,w,h,r,z)=>c.plate(corners(w,h,r),0,0,z,4,1.5,iron,.4,5);

// The gauge and the spring-loaded lever share a pair of copper return pipes.
chassis.plate(corners(221,82,21),0,-4,-1,23,4,black);
chassis.plate(corners(218,80,23),0,0,4,11,3,brass);
chassis.plate(corners(208,72,20),0,0,7,7,2,black);
for(const s of [-1,1]) {
  chassis.rod([[s*74,22,-6],[s*72,58,-9],[s*45,76,-8],[s*18,78,-8]],5,brass,.7);
  chassis.rod([[s*74,-18,-5],[s*72,-39,-6],[s*54,-51,-7],[s*8,-54,-7]],4,brass,.7);
  chassis.plate(corners(14,29,5),s*109,0,11,17,2,bronze);
  chassis.bolt(s*109,0,14,5.3,s*.6);
  chassis.plume([[s*45,89,1,1],[s*53,70,0,6],[s*52,45,2,9],[s*38,35,5,0]],gold,.78);
  for(let j=0;j<3;j++)chassis.plate(diamond(6,3.1),s*(34+j*12),-44,3,4,1,light);
}
chassis.disk(0,center,-1,44,19,bronze,.8,0,60);
chassis.ring(0,center,1,43,3,brass,.8,56);
chassis.mesh('ClockCase',clock);
for(const [i,[x,y]] of regular(39.5,28).entries()) {
  const angle=i*tau/28;
  bezel.plate(corners(7.2,5.4,1),x,y,6,8,1,gold,.78,0,angle);
}
bezel.ring(0,0,6,35.8,2.45,light,.8,48);
bezel.mesh('Ratchet',clock,0,center);
dial.disk(0,0,5,34,9,black,.4,0,56);
dial.disk(0,0,6,32,4,iron,.2,5,56);
dial.ring(0,0,8,31,1.15,brass,.85,48);
for(const [i,[x,y]] of regular(27.5,24).entries())
  dial.plate(diamond(i%3===0?3.7:1.8,1.05),x,y,8,2,0,i%3===0?light:brass,.68,0,i*tau/24);
dial.mesh('Dial',clock,0,center);
hand.plate([[-6,34],[0,22],[6,34],[0,39]],0,0,12,4,1,bronze);
hand.stone(0,31,13,4.7,7.4,0x88fff4);
hand.mesh('Needle',clock,0,center);

cap.plate(corners(191,59,15),0,0,12,14,4,bronze);
cap.plate(corners(188,55,14),0,0,16,8,3,gold);
cap.plate(corners(180,49,13),0,0,18,5,1.4,bronze);
enamel(cap,176,46,12,20);
for(const s of [-1,1]) {
  cap.plate(diamond(11,16),s*81,0,23,4,1.4,brass);
  cap.stone(s*81,0,24,6,10,teal);
  cap.plate(diamond(38,1),0,s*21,21,1,0,light);
}
cap.mesh('Plunger',clock);
const lock=new Cast();
lock.plate(diamond(28,11),0,0,4,8,1.5,bronze);
lock.plate(diamond(23,8),0,0,7,7,1.6,gold);
lock.plate(diamond(18,5),0,0,9,3,1,iron,.15,5);
lock.mesh('Catch',clock,0,-48);
await save(clock,'TurnEngine');

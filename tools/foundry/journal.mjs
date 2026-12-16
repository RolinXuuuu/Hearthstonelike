import {Cast,Group,brass,bronze,black,gold,light,iron,corners,diamond,regular,save,tau} from './metal.mjs';

// Six recessed sockets, two winding knobs and a short runner along the right edge.
const frame=new Group(),body=new Cast(),ink=0x172638;
for(const [w,h,c,z,tone,finish] of [[111,566,34,-12,black,0],[106,561,32,-7,bronze,0],
  [99,556,29,-4,gold,0],[91,550,26,0,0x633323,2],[80,534,24,4,ink,3]])
  body.plate(corners(w,h,c),0,0,z,12,2,tone,finish?.17:.83,finish);
for(const s of [-1,1]) {
  body.rod([[s*42,-228,7],[s*42,228,7]],2,gold,.82,0,1);
  body.rod([[s*47,-238,2],[s*47,238,2]],1.5,brass,.82,0,1);
  for(let i=-3;i<=3;i++)body.bolt(s*43,78*i,10,3.2,i*.6);
  body.disk(0,s*253,10,22,14,bronze,.8,0,32);
  body.ring(0,s*253,10,20,2.6,gold,.83,32);
  body.disk(0,s*253,13,17,4,ink,.32,3,32);
  for(const a of [-1,1])body.plume([[0,s*275,0,4],[a*25,s*260,3,5],[a*36,s*241,3,0]],brass);
}
for(let i=0;i<6;i++) {
  const y=(2.5-i)*78;
  body.disk(0,y,7,36,7,black,.42,0,40);
  body.ring(0,y,7,36,2.1,brass,.79,40);
  body.ring(0,y,8,30,1.3,iron,.87,40);
  for(let k=0;k<4;k++)body.plate(diamond(23,3),0,y,8,1,.46,0x384658,.41,0,k*tau/8);
  body.bolt(0,y,9,5,.74);
  const mount=new Cast();
  mount.disk(0,0,1,34,8,black,.88,0,48);
  mount.ring(0,0,2,32,3,light,.8,48);
  mount.ring(0,0,4,29,3.8,iron,.34,5);
  mount.ring(0,0,6,26,1.2,gold,.87,48);
  for(const [k,[x,dy]] of regular(32,8).entries())mount.plate(diamond(3,2),x,dy,7,2,.5,gold,.8,0,k*tau/8);
  mount.mesh(`Memory${i}`,frame,0,y,14);
}
body.mesh('Spine',frame);
const runner=new Cast();
runner.plate(diamond(9,15),0,0,3,8,1.7,brass);
runner.plate(diamond(6,12),0,0,7,5,1,light);
runner.stone(0,0,9,5,9,0x4de7df);
runner.mesh('Runner',frame,47,196,14);
await save(frame,'Journal');

const label=new Group(),cap=new Cast();
for(const [w,h,c,z,tone,finish] of [[224,87,22,-18,black,0],[219,82,21,-11,brass,0],
  [212,77,19,-6,light,0],[206,71,17,-3,bronze,0],[199,66,16,0,ink,3]])
  cap.plate(corners(w,h,c),0,0,z,11,1.6,tone,finish?.15:.81,finish);
for(const s of [-1,1]) {
  cap.plate(diamond(10,17),s*98,0,4,7,1.6,brass);
  cap.stone(s*98,0,6,6,11,0x56dfda);
  cap.rod([[s*66,-22,3],[s*78,-16,3],[s*90,0,3]],1,brass,.88,0,10);
}
cap.mesh('Inscription',label);
await save(label,'TableSign');

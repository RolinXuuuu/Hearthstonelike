import {Cast,Group,black,iron,brass,bronze,gold,light,pearl,regular,diamond,corners,tau,save} from './metal.mjs';

// Axles sit under the two ruby pins. Folding the wings leaves the face and title clear.
const award=new Group(),hub=new Cast(),drum=new Cast(),scroll=new Cast();
hub.disk(0,0,-62,192,28,black);
hub.disk(0,0,-58,186,12,bronze);
hub.disk(0,0,-54,175,10,iron,.22,5);
hub.ring(0,0,-51,171,5,brass);
hub.ring(0,0,-49,159,1.6,light);
for(const [i,[x,y]] of regular(150,40).entries()) {
  hub.plate(diamond(i%5?8:24,4),x,y,-52,3,.5,i%5?brass:gold,.76,0,i*tau/40);
}
for(const [i,[x,y]] of regular(198,56).entries()) {
  const angle=i*tau/56;
  drum.plate(corners(19,13,2),x,y,-56,15,2,brass,.87,0,angle);
  if(i%4===0)drum.stone(x,y,-54,7.2,5,light,angle);
}
drum.ring(0,0,-54,186,7,gold);
drum.ring(0,0,-51,179,2.1,pearl);
drum.mesh('Gear',award);
for(const s of [-1,1]) {
  const side=path=>path.map(([x,...p])=>[x*s,...p]);
  const wing=new Cast();
  for(let j=0;j<5;j++) {
    const a=116-j*46,x=325-j*28,z=-90+j*6;
    const quill=side([[0,-12],[41,a*.56-28],[x-86,a-42],[x,a+27],[x-24,a-26],[x-79,a-68],[83,a*.5-53]]);
    wing.plate(quill,0,0,z,13,4,bronze);
    wing.plate(quill,0,0,z+4,8,2,gold);
    wing.plume(side([[18,-18,z+6,4],[99,a*.6-27,z+7,15],[x-76,a-53,z+6,18],[x-18,a,z+7,0]]),j%2?light:pearl,.7,.42);
    wing.plume(side([[62,a*.36-28,z+8,1],[x-80,a-51,z+15,3],[x-28,a-13,z+10,0]]),brass);
  }
  wing.plate(side([[-5,28],[50,88],[132,102],[72,37],[62,-17],[0,-78]]),0,0,-48,13,4,bronze);
  wing.plate(side([[4,25],[55,80],[114,94],[62,34],[53,-16],[2,-68]]),0,0,-45,8,3,iron,.4,5);
  wing.plume(side([[20,40,-41,5],[89,112,-38,13],[159,150,-54,0]]),gold);
  wing.mesh(s<0?'Port':'Starboard',award,s*185,1);
  hub.disk(s*193,0,-30,42,30,bronze,.7,0,12);
  hub.ring(s*193,0,-29,35,5,light,.84,48);
  hub.disk(s*193,0,-26,30,8,iron,.3,5,32);
  hub.stone(s*193,0,-23,17,26,0xff713c);
  for(const y of [-1,1])hub.bolt(s*193,y*35,-21,4.5,.35*s);
  hub.plume(side([[4,193,-38,11],[90,186,-42,10],[141,203,-65,0]]),light);
  scroll.plate(side([[112,-162],[225,-118],[337,-136],[289,-176],[325,-226],[214,-208],[134,-241]]),0,0,-32,14,4,bronze);
  scroll.plate(side([[120,-163],[225,-124],[326,-140],[279,-176],[314,-220],[214,-201],[136,-235]]),0,0,-25,10,2,iron,.16,5);
  scroll.plate(side([[166,-124],[244,-151],[212,-232],[152,-221]]),0,0,0,18,4,black);
}
hub.plate(diamond(49,53),0,187,-21,18,4,bronze);
hub.plate(diamond(41,47),0,187,-16,11,3,light);
hub.plate(diamond(35,40),0,187,-13,10,2,iron,.3,5);
hub.mesh('Mantle',award);
const banner=(x,y)=>[[-x,0],[-x+32,y-11],[0,y],[x-32,y-11],[x,0],[x-34,-y+10],[0,-y],[-x+34,-y+10]];
for(const [i,col] of [black,brass,light,bronze,iron].entries())
  scroll.plate(banner(229-i*5,69-i*4),0,-180,89+i*6,12,3,col,i===4?.18:.78,i===4?5:0);
for(const s of [-1,1]) {
  scroll.plate(diamond(61,2),s*141,-180,116,4,.6,brass);
  scroll.plate(diamond(15,21),s*156,-180,119,6,2,gold);
  scroll.stone(s*156,-180,122,10,15,0x86fff5);
  scroll.plate(diamond(6,7),s*119,-180,119,5,.7,light);
}
scroll.mesh('Citation',award);
await save(award,'Laurel');

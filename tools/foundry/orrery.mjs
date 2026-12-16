import { Cast, Group, black, iron, gold, light, brass, bronze, silver, corners, diamond, hoop, tau, save } from './metal.mjs';

// Coordinates are measured from the centre of the 1600 x 900 desktop, y upwards.
const scene=new Group(), base=new Cast(), trim=new Cast(), dock=new Cast();
const jade=0x54efda, lapis=0x17354a, lacquer=0x184344, oxblood=0x772d25, bone=0xffdfa6;
const brassEdge=(c,x,y,w,h,z,face,material=3,cut=22)=>{
  const layers=[[0,0,bronze],[9,5,gold],[14,7,iron],[20,8,face]];
  for(const [i,[inset,rise,tint]] of layers.entries())
    c.plate(corners(w-inset,h-inset,cut-inset*.34),x,y,z+rise,4,i?1.6:3,tint,i===3?.18:.83,i===3?material:0);
};
brassEdge(base,0,0,1490,830,-56,0x995434,2,65);
brassEdge(base,0,0,1442,782,-39,0x122931,3,53);
for(const s of [-1,1]) {
  for(const t of [-1,1]) {
    trim.rod([[s*704,t*292,-25],[s*692,t*330,-20],[s*658,t*361,-20],[s*606,t*372,-25]],3.3,brass);
    trim.plate(diamond(15,31),s*677,t*343,-14,6,3,gold,.8,0,-s*t*.72);
    trim.stone(s*677,t*343,-12,10,22,jade,-s*t*.72);
    for(let i=0;i<4;i++)trim.bolt(s*(576-i*159),t*402,-45,4.9,i);
  }
  trim.rod([[65+s*5,-336,-27],[65+s*5,336,-27]],2.4,s>0?gold:brass,.84,0,1);
  trim.plate(diamond(14,34),65,s*306,-2,3,2,brass);
  trim.stone(65,s*306,2,8,22,jade);
}
base.mesh('Cabinet',scene);trim.mesh('Filigree',scene);

const cx=-323,cy=28;
const lens=new Cast(), bezel=new Cast(), regulator=new Cast(), iris=new Cast();
for(const [r,z,col,metal,surface] of [[350,-23,black,.52,0],[345,-15,bronze,.73,0],[334,-10,iron,.62,0],
    [296,-8,brass,.85,0],[286,-4,lapis,.12,3],[275,0,0x142230,.12,3]])lens.disk(0,0,z,r,7,col,metal,surface,144);
for(const [r,z,t,col] of [[344,-9,6,brass],[338,-5,3,light],[332,-5,2,brass],[298,-3,4,gold],[287,-2,6,bronze],
    [280,3,2,light],[261,4,1.5,brass],[238,3,1,brass]])lens.ring(0,0,z,r,t,col,.85,160);
for(let i=0;i<24;i++) {
  const a=tau*i/24;
  iris.plate(diamond(i%2?10:20,i%2?61:96),...hoop(i%2?180:158,a),4,2,.8,i%2?0x21495c:0x18555c,.3,0,a-tau/4);
  iris.plate(diamond(3,54),...hoop(195,a),6,1,.4,brass,.72,0,a-tau/4);
  iris.stone(...hoop(255,a),6,2.4,i%2?3.8:8,jade,a-tau/4);
}
for(let i=0;i<120;i++) {
  const a=tau*i/120,major=i%5===0;
  regulator.plate(corners(major?7:2.6,major?24:12,.8),...hoop(major?315:321,a),1,5,.68,major?light:brass,.8,0,a-tau/4);
}
for(let i=0;i<12;i++) {
  const a=tau*(i+.5)/12;
  bezel.ring(0,0,8,289,3.2,i%2?gold:light,.83,18,a+.044,tau/12-.088);
  bezel.plate(diamond(9,17),...hoop(289,a),12,5,1.6,bronze,.84,0,a-tau/4);
  bezel.stone(...hoop(289,a),15,5,12,jade,a-tau/4);
}
lens.mesh('LensBed',scene,cx,cy);regulator.mesh('Register',scene,cx,cy);
bezel.mesh('Aperture',scene,cx,cy);iris.mesh('Iris',scene,cx,cy);
for(const side of [-1,1]) {
  const pin=new Cast();
  pin.plate(corners(100,58,13),0,0,10,27,6,bronze);
  pin.plate(corners(91,46,11),0,0,20,12,4,brass);
  pin.disk(0,0,25,35,12,iron);pin.ring(0,0,26,33,4,gold);
  pin.plate(diamond(21,11),0,0,29,6,2,brass);pin.stone(0,0,30,16,7,jade);
  pin.mesh(side<0?'TrunnionLeft':'TrunnionRight',scene,cx+side*330,cy);
}

// Inset enamel register and a separate slotted rail for physical related prints.
brassEdge(dock,380,155,546,354,-23,lacquer,3,29);
brassEdge(dock,380,293,503,71,-5,oxblood,3,19);
brassEdge(dock,380,-186,546,306,-23,0x102028,3,28);
for(const s of [-1,1]) {
  dock.plate(diamond(9,19),380+s*227,293,8,9,2,bronze);
  dock.stone(380+s*227,293,12,6,14,bone);
  for(const y of [194,47,-98]) {
    dock.rod([[380+s*12,y,-11],[380+s*202,y,-11],[380+s*224,y,-11]],1.1,brass,.69,0,2);
    dock.stone(380+s*228,y,-10,6,3,gold);
  }
  for(const y of [-63,-304])dock.bolt(380+s*243,y,-10,6,s*.68);
}
dock.mesh('RegisterCase',scene);
for(const [name,x] of [['ReverseKey',-362],['ResetKey',-286]]) {
  const button=new Cast();
  button.disk(0,0,1,35,19,black);button.ring(0,0,4,31,4,gold);
  button.disk(0,0,9,27,8,iron,.42,3);button.ring(0,0,10,24,1.3,brass);
  button.mesh(name,scene,x,-348);
}
await save(scene,'Orrery');

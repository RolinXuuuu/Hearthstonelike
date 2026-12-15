import {readFile} from 'node:fs/promises';
import {Cast,Group,black,iron,brass,bronze,gold,light,silver,pearl,regular,diamond,corners,hoop,tau,save} from './metal.mjs';

const classes=JSON.parse(await readFile('content/source/classes.json','utf8'));
const socket=new Group(),base=new Cast(),ring=new Cast(),back=new Cast();
base.disk(0,0,-6,56,17,black);base.ring(0,0,-4,54,3,bronze);base.ring(0,0,-1,52,2,gold);
for(const s of [-1,1]) {
  base.plate(corners(15,17,3),s*52,0,5,12,2,bronze);
  base.bolt(s*54,0,6,4,.5*s);
}
base.mesh('Housing',socket);
for(const [i,[x,y]] of regular(47,24).entries()) {
  ring.plate(corners(6,6,1),x,y,2,6,1,brass,.81,0,i*tau/24);
  if(i%3===0)ring.stone(x,y,3,4,2.6,0x62ffe2,i*tau/24);
}
ring.ring(0,0,1,44,2.7,light,.78,56);ring.mesh('Escapement',socket);
// The reverse is a recessed keyhole under a pair of mechanically separate hinges.
back.disk(0,0,5,41,9,iron,.5,0,64);back.ring(0,0,6,39,2,brass,.84,64);
back.disk(0,0,7,34,3,0x253039,.19,3,48);back.ring(0,0,7,31,1.4,bronze);
back.ring(0,6,10,11,3.1,brass,.88,32,0,Math.PI);
back.plate(corners(28,20,4),0,-5,11,6,2,brass);
back.disk(0,-3,12,4,3,black,.21,0,16);back.plate(diamond(3,7),0,-8,12,2,.4,black);
for(const sign of [-1,1])back.bolt(sign*26,0,10,3);
back.mesh('Interlock',socket).rotation.y=Math.PI;
await save(socket,'PowerSocket');

for(const {id,color} of classes) {
  const enamel=parseInt(color,16),obj=new Group(),coin=new Cast(),mark=new Cast();
  coin.disk(0,0,6,41,10,bronze,.81,0,56);
  coin.ring(0,0,7,39,2.5,light,.84,56);
  coin.disk(0,0,8,36,3,iron,.42,5,56);
  coin.ring(0,0,9,34,1,brass,.76,56);
  for(const [i,[x,y]] of regular(31,16).entries())coin.plate(diamond(2.1,.85),x,y,10,1,0,enamel,.18,1,i*tau/16);
  coin.mesh('Enamel',obj);
  const plate=(path,col=gold,z=16,width=1.4)=>mark.plate(path,0,0,z,4,width,col,.78);
  const gem=(x,y,w,h,col=enamel,z=19)=>mark.stone(x,y,z,w,h,col);
  const line=(pts,r=2,col=light,z=16)=>mark.rod(pts.map(([x,y])=>[x,y,z]),r,col,.81,0,12,8);
  const mirror=(fn)=>{for(const s of [-1,1])fn(s);};
  switch(id) {
    case 1: // split shield
      plate([[-21,16],[0,23],[21,16],[18,-6],[0,-25],[-18,-6]],silver);
      plate([[-16,12],[0,18],[16,12],[13,-4],[0,-18],[-13,-4]],bronze,19,1);
      gem(0,1,7,18,0xff733b,22);
      mirror(s=>line([[3,4],[s*8,6],[s*14,8]],1.5,light,22));break;
    case 2: // three tongues of flame
      plate([[-18,-5],[-15,10],[-10,4],[-2,26],[7,16],[10,7],[16,14],[19,-5],[12,-17],[0,-23],[-12,-18]],0xff9632);
      plate([[-10,-10],[-2,10],[1,3],[6,9],[11,-8],[4,-18],[-4,-18]],pearl,19,1);
      gem(0,-10,5,10,0xff5223,21);break;
    case 3: // wind compass
      mark.ring(0,0,13,16,2.5,gold,.81,36);
      mirror(s=>{line([[s*25,0],[s*11,0]]);line([[0,s*25],[0,s*11]]);});
      plate([[-17,-18],[4,10],[1,15],[20,21],[15,1],[10,4]],pearl,18,1);gem(0,0,6,7);break;
    case 4: // rising sun and banners
      for(let i=0;i<8;i++) {
        let a=i*tau/8,[x,y]=hoop(18,a);
        mark.plate(diamond(i%2===0?9:6,3.5),x,y,16,4,1,light,.79,0,a);
      }
      mark.ring(0,0,17,11,2.5,gold,.83,32);gem(0,0,10,10,pearl);break;
    case 5: // twin curled wings
      mirror(s=>{for(let j=0;j<3;j++)mark.plume([[s*3,-9-j*4,14,4],[s*(13-j*2),j*-6,16,5],[s*(23-j*3),21-j*11,17,0]],j===0?pearl:silver);});
      gem(0,0,8,20,0xffc654,23);mark.ring(0,16,17,7,1.6,light,.8,24);break;
    case 6: // veiled eye
      mirror(s=>line([[-24,0],[0,s*12],[24,0]],2.8,s>0?silver:gold));
      mark.ring(0,0,18,8,2.3,pearl,.8,28);gem(0,0,4,9,0xff6897);
      mirror(s=>line([[s*19,s*17],[s*11,s*16],[s*4,s*12]],1.6,silver));break;
    case 7: // forked lightning
      plate([[-15,0],[0,24],[14,24],[3,6],[17,6],[-7,-25],[-3,-5],[-17,-5]],pearl);
      mirror(s=>{gem(s*21,s*9,4,7);gem(s*16,-s*14,3,5);});break;
    case 8: // fractured singularity
      for(let i=0;i<3;i++){
        let a=tau*i/3;
        mark.ring(0,0,14,19,3,light,.85,22,a+.2,1.45);
        let [x,y]=hoop(19,a);gem(x,y,5,6,0xda7bff);
      }
      mark.ring(0,0,16,10,2,silver,.76,32);gem(0,0,6,12,0xcb32ff);break;
    case 9: // veined leaf
      plate([[-15,8],[-4,17],[19,23],[19,4],[12,-11],[-3,-17],[-16,-10]],0xabdb5d);
      line([[-20,-22],[-1,-1],[13,17]],2.2,pearl,19);
      line([[-6,12],[-4,-4],[11,-5]],1.4,gold,19);break;
    case 10: // crescent and emerald iris
      mirror(s=>mark.plume([[s*25,19,16,0],[s*17,4,15,5],[s*15,-7,16,5],[s*5,-22,17,0]],silver));
      plate([[-15,5],[-2,0],[0,18],[3,0],[15,5],[0,-17]],light);gem(0,-1,5,12,0x66ff55,21);break;
    case 11: // ice rune
      for(let j=0;j<6;j++) {
        const a=j*tau/6+Math.PI/2,[x,y]=hoop(16,a);
        mark.plate(diamond(10,3.5),x,y,16,4,1,silver,.78,0,a);
        let [u,v]=hoop(13,a);mark.stone(u,v,17,5,2,pearl,a);
      }
      mark.ring(0,0,18,8,2,light,.83,24);gem(0,0,7,8,0x45deff);break;
    default:throw Error(`Missing crest: ${id}`);
  }
  mark.mesh('Insignia',obj);
  await save(obj,`Seal${id}`);
}

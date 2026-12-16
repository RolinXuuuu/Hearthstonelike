import { Cast, Group, black, pearl, save } from './metal.mjs';
import { strict as assert } from 'node:assert';

export const sides=[-1,1];
export const side=(s,points)=>points.map(([x,...rest])=>[s*x,...rest]);
export const ball=(part,x,y,z,rx,ry,rz,col,roll=0,n=16)=>part.dome(x,y,z,rx,ry,rz,col,.13,0,roll,n);
export const taper=(part,s,points,col,lit=0)=>part.plume(side(s,points),col,.19,.82,lit,10);
export function eye(part,x,y,z,r,iris,slope=0) {
  ball(part,x,y,z,r*1.05,r*1.23,r*.74,black,slope);
  ball(part,x,y,z+1,r*.95,r*1.08,r*.74,iris,slope);
  ball(part,x-Math.sign(x)*.68,y+.64,z+2,r*.68,r*.97,r*.71,0x19162b,slope);
  part.dome(x-r*.32,y+r*.54,z+2+r*.63,r*.25,r*.24,1.08,pearl,.12,1,0,10);
}

export async function statuette(id,design) {
  const chest=new Cast(),head=new Cast(),detail=new Cast(),scene=new Group();
  const ground=design(chest,head,detail);
  chest.disk(0,0,12.2,51.8,8,ground,.21,0,48);
  chest.mesh('Torso',scene);
  const face=head.mesh('Face',scene);
  detail.mesh('Detail',face);
  const triangles=(chest.indices.length+head.indices.length+detail.indices.length)/3;
  assert(triangles<24000,`${id}: ${triangles} triangles`);
  console.log(id,triangles,'triangles');
  await save(scene,`Carving${id}`);
}

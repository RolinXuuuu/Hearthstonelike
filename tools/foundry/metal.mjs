// npm install --prefix .tools/art three@0.180.0
import * as T from '../../.tools/art/node_modules/three/build/three.module.js';
import { GLTFExporter } from '../../.tools/art/node_modules/three/examples/jsm/exporters/GLTFExporter.js';
import { mkdir, writeFile } from 'node:fs/promises';
import { strict as assert } from 'node:assert';

// Node exposes Blob but not the FileReader adapter used for binary glTF exports.
globalThis.FileReader ??= class {
  async readAsArrayBuffer(blob) { this.result = await blob.arrayBuffer(); this.onloadend(); }
};

export const gold=0xedb455, light=0xffda83, brass=0xaa6837, bronze=0x6d3827, iron=0x273243,
  black=0x161322, silver=0xaabdc9, pearl=0xfff1be, teal=0x309d9d;
export const tau=2*Math.PI;
export const {sin,cos}=Math;
export const {Vector3,Group}=T;
export const hoop=(radius,angle)=>[radius*cos(angle),radius*sin(angle)];
export const regular=(radius,n,a=0)=>Array.from({length:n},(_,i)=>hoop(radius,a+i*tau/n));
export const diamond=(w,h)=>[[w,0],[0,h],[-w,0],[0,-h]];
export const corners=(w,h,r)=>{
  const x=w/2,y=h/2;
  return [[x-r,y],[-x+r,y],[-x,y-r],[-x,r-y],[r-x,-y],[x-r,-y],[x,r-y],[x,y-r]];
};

// One draw per independently moving part. TEXCOORD_0 stores alloy and finish,
// not a texture lookup: 0 satin, 1 luminous crystal, 2 walnut, 3 leather, 4 silk.
export class Cast {
  pos=[];norm=[];rgb=[];surface=[];indices=[];
  add(geo,x,y,z,color,alloy=.72,finish=0,roll=0) {
    if(roll)geo.rotateZ(roll);
    const c=new T.Color(color),offset=this.pos.length/3;
    const p=geo.getAttribute('position'),n=geo.getAttribute('normal');
    for(let i=0;i<p.count;i++) {
      this.pos.push(p.getX(i)+x,p.getY(i)+y,p.getZ(i)+z);
      this.norm.push(n.getX(i),n.getY(i),n.getZ(i));
      this.rgb.push(c.r,c.g,c.b);this.surface.push(alloy,finish);
    }
    const index=geo.getIndex();
    for(let i=0;i<(index?.count??p.count);i++)this.indices.push(offset+(index?index.getX(i):i));
    geo.dispose();
  }
  // z is the front surface, in centi-world units. The bevel extends sideways.
  plate(path,x,y,z,depth,bevel,color,metal=.65,finish=0,angle=0) {
    const s=new T.Shape(path.map(([a,b])=>new T.Vector2(a,b)));
    const geo=new T.ExtrudeGeometry(s,{depth,bevelEnabled:bevel>0,bevelThickness:bevel,
      bevelSize:bevel,bevelSegments:bevel>2?2:1,curveSegments:4});
    this.add(geo,x,y,z-depth-bevel,color,metal,finish,angle);
  }
  dome(x,y,z,rx,ry,rz,col,metal=.65,finish=0,angle=0,n=20) {
    this.add(new T.SphereGeometry(1,n,Math.max(6,n/2)).scale(rx,ry,rz),x,y,z,col,metal,finish,angle);
  }
  disk(x,y,z,r,depth,col,metal=.6,finish=0,n=96) {
    this.add(new T.CylinderGeometry(r,r,depth,n).rotateX(Math.PI/2),x,y,z-depth/2,col,metal,finish);
  }
  ring(x,y,z,r,t,col,metal=.85,n=96,start=0,arc=tau) {
    this.add(new T.TorusGeometry(r,t,t>3?10:6,n,arc),x,y,z,col,metal,0,start);
  }
  rod(points,r,col,metal=.78,finish=0,tubes=16,sides=6) {
    const c=new T.CatmullRomCurve3(points.map(p=>new T.Vector3(...p)));
    this.add(new T.TubeGeometry(c,tubes,r,sides,false),0,0,0,col,metal,finish);
  }
  // Tapered profiles swept along a 3D centre line, used for horns, feathers and leaves.
  plume(points,col,metal=.65,flatten=.68,finish=0,n=10) {
    const line=new T.CatmullRomCurve3(points.map(([x,y,z])=>new T.Vector3(x,y,z)));
    const len=(points.length-1)*4,frame=line.computeFrenetFrames(len,false);
    const vertices=[],indices=[];
    for(let i=0;i<=len;i++) {
      const f=i/4,k=Math.min(Math.floor(f),points.length-2);
      const radius=Math.max(.035,T.MathUtils.lerp(points[k][3],points[k+1][3],f-k));
      for(let j=0;j<n;j++) {
        const a=tau*j/n,v=line.getPointAt(i/len);
        v.addScaledVector(frame.normals[i],radius*cos(a));
        v.addScaledVector(frame.binormals[i],radius*sin(a));v.z=line.getPointAt(i/len).z*(1-flatten)+v.z*flatten;
        vertices.push(...v.toArray());
        if(i) {
          const a0=(i-1)*n+j,b=(i-1)*n+(j+1)%n;
          indices.push(a0,b,a0+n,b,b+n,a0+n);
        }
      }
    }
    const geo=new T.BufferGeometry();geo.setAttribute('position',new T.Float32BufferAttribute(vertices,3));
    geo.setIndex(indices);geo.computeVertexNormals();this.add(geo,0,0,0,col,metal,finish);
  }
  bolt(x,y,z,r,angle=0) {
    this.disk(x,y,z,r,2,bronze,.88,0,12);
    this.dome(x,y,z,r*.87,r*.87,r*.42,gold,.85,0,0,10);
    this.add(new T.BoxGeometry(1.35*r,.27*r,.2),x,y,z+r*.4,bronze,.29,0,angle);
  }
  stone(x,y,z,rx,ry,col,roll=0) {
    this.add(new T.OctahedronGeometry(1).scale(rx,ry,Math.min(rx,ry)*.82),x,y,z,col,.28,1,roll);
  }
  mesh(name,parent,x=0,y=0,z=0) {
    const geo=new T.BufferGeometry();
    for(const [id,values,size] of [['position',this.pos,3],['normal',this.norm,3],['color',this.rgb,3],['uv',this.surface,2]]) {
      assert(values.length>0&&values.every(Number.isFinite),`${name}: invalid ${id}`);
      geo.setAttribute(id,new T.Float32BufferAttribute(values,size));
    }
    geo.setIndex(this.indices);geo.scale(.01,.01,.01);
    const mesh=new T.Mesh(geo,new T.MeshStandardMaterial({vertexColors:true,roughness:.43,metalness:.3}));
    mesh.name=name;mesh.position.set(x*.01,y*.01,z*.01);parent.add(mesh);return mesh;
  }
}

export async function save(scene,name) {
  const dir='client/Media/Foundry';await mkdir(dir,{recursive:true});
  const binary=await new GLTFExporter().parseAsync(scene,{binary:true});
  await writeFile(`${dir}/${name}.glb`,new Uint8Array(binary));
  console.log(name, Math.round(binary.byteLength/1024),'KiB');
}

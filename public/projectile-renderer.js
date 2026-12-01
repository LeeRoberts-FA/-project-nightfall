export class ProjectileRenderer {
  constructor(THREE,scene,world){
    this.THREE=THREE;this.scene=scene;this.world=world;
    this.geometry=new THREE.SphereGeometry(.045,6,4);
    this.transform=new THREE.Matrix4();
    this.groups=[0xffd59b,0xb4f23b].map(color=>({material:new THREE.MeshBasicMaterial({color}),mesh:null,capacity:0}));
  }
  ensure(group,count){
    if(count<=group.capacity)return;
    let capacity=Math.max(32,group.capacity);
    while(capacity<count)capacity*=2;
    const mesh=new this.THREE.InstancedMesh(this.geometry,group.material,capacity);
    mesh.instanceMatrix.setUsage(this.THREE.DynamicDrawUsage);
    mesh.frustumCulled=false;mesh.count=0;mesh.visible=false;
    if(group.mesh){this.scene.remove(group.mesh);group.mesh.dispose()}
    this.scene.add(mesh);group.mesh=mesh;group.capacity=capacity;
  }
  sync(bullets){
    const counts=[0,0];
    for(const b of bullets)counts[b.enemy?1:0]++;
    for(let i=0;i<2;i++)this.ensure(this.groups[i],counts[i]);
    const indices=[0,0];
    for(const b of bullets){
      const i=b.enemy?1:0,p=this.world(b.x,b.y);
      this.transform.makeScale(1,1,b.enemy?1:3);
      this.transform.setPosition(p[0],1.2,p[2]);
      this.groups[i].mesh.setMatrixAt(indices[i]++,this.transform);
    }
    for(let i=0;i<2;i++){
      const mesh=this.groups[i].mesh;
      if(mesh){mesh.count=counts[i];mesh.visible=counts[i]>0;if(counts[i])mesh.instanceMatrix.needsUpdate=true}
    }
  }
  report(){
    return {friendly:this.groups[0].mesh?.count??0,hostile:this.groups[1].mesh?.count??0,batches:this.groups.filter(g=>g.mesh?.visible).length};
  }
  dispose(){
    for(const g of this.groups){if(g.mesh){this.scene.remove(g.mesh);g.mesh.dispose();g.mesh=null}g.material.dispose();g.capacity=0}
    this.geometry.dispose();
  }
}

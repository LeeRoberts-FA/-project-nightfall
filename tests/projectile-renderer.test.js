'use strict';
const {test}=require('node:test'),assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path'),THREE=require('three');
const load=import('data:text/javascript;base64,'+fs.readFileSync(path.join(__dirname,'../public/projectile-renderer.js')).toString('base64'));
test('real Three.js: projectile batches preserve transforms and grow without stale meshes',async()=>{
  const {ProjectileRenderer}=await load;
  const scene=new THREE.Scene(),p=new ProjectileRenderer(THREE,scene,(x,y)=>[x,0,y]);
  try{
    p.sync([{x:7,y:11,enemy:false},{x:13,y:17,enemy:true}]);
    assert.deepEqual(p.report(),{friendly:1,hostile:1,batches:2});
    const old=p.groups[0].mesh;let disposed=0;old.addEventListener('dispose',()=>disposed++);
    p.sync(Array.from({length:257},(_,i)=>({x:i,y:i*2,enemy:i%2===0})));
    assert.deepEqual(p.report(),{friendly:128,hostile:129,batches:2});
    assert.equal(disposed,1);assert.equal(old.parent,null);assert.equal(scene.children.length,2);
    const matrix=new THREE.Matrix4(),position=new THREE.Vector3(),rotation=new THREE.Quaternion(),scale=new THREE.Vector3();
    p.groups[0].mesh.getMatrixAt(0,matrix);matrix.decompose(position,rotation,scale);
    assert.ok(Math.abs(position.y-1.2)<1e-6);assert.equal(position.x,1);assert.equal(position.z,2);assert.deepEqual(scale.toArray(),[1,1,3]);
    p.groups[1].mesh.getMatrixAt(0,matrix);matrix.decompose(position,rotation,scale);assert.deepEqual(scale.toArray(),[1,1,1]);
    p.sync([{x:3,y:4,enemy:true}]);assert.deepEqual(p.report(),{friendly:0,hostile:1,batches:1});
    p.sync([]);assert.deepEqual(p.report(),{friendly:0,hostile:0,batches:0});
    p.sync([{x:8,y:9,enemy:false}]);assert.deepEqual(p.report(),{friendly:1,hostile:0,batches:1});
  }finally{p.dispose()}
  assert.equal(scene.children.length,0);
});

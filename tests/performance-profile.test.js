'use strict';
const {test}=require('node:test');
const assert=require('node:assert/strict');

test('mobile profile reduces render resolution, shadows, texture filtering, and transient geometry',async()=>{
  const {selectPerformanceProfile}=await import('../public/performance-profile.mjs');
  const profile=selectPerformanceProfile({coarsePointer:true,width:390,height:844});
  assert.equal(profile.name,'mobile');
  assert.equal(profile.maxPixelRatio,1.25);
  assert.equal(profile.antialias,false);
  assert.equal(profile.shadows,false);
  assert.equal(profile.maxAnisotropy,2);
  assert.equal(profile.rainParticles,240);
  assert.equal(profile.bulletPoolSize,60);
});

test('desktop profile retains high-quality rendering and the larger effect budgets',async()=>{
  const {selectPerformanceProfile}=await import('../public/performance-profile.mjs');
  const profile=selectPerformanceProfile({coarsePointer:false,width:1440,height:900});
  assert.equal(profile.name,'desktop');
  assert.equal(profile.maxPixelRatio,1.5);
  assert.equal(profile.antialias,true);
  assert.equal(profile.shadows,true);
  assert.equal(profile.shadowMapSize,1024);
  assert.equal(profile.maxAnisotropy,4);
  assert.equal(profile.rainParticles,600);
  assert.equal(profile.bulletPoolSize,100);
});

test('coarse-pointer tablets use desktop profile at large viewport sizes',async()=>{
  const {selectPerformanceProfile}=await import('../public/performance-profile.mjs');
  assert.equal(selectPerformanceProfile({coarsePointer:true,width:1024,height:768}).name,'mobile');
  assert.equal(selectPerformanceProfile({coarsePointer:true,width:1280,height:900}).name,'desktop');
});

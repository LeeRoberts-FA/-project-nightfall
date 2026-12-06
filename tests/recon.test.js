'use strict';

const {test}=require('node:test');
const assert=require('node:assert/strict');
const {district,advanceRecon}=require('../server/recon');

test('recon survey rewards living connected operatives only',()=>{
 const site=district.sites[0];
 const active={alive:true,closed:false,x:site.x,y:site.y,xp:0};
 const dead={alive:false,closed:false,x:site.x,y:site.y,xp:0};
 const disconnected={alive:true,closed:true,x:site.x,y:site.y,xp:0};
 const room={
  players:new Map([
   ['active',active],
   ['dead',dead],
   ['disconnected',disconnected],
  ]),
  surveyed:new Set(),
 };
 const awards=[];
 const complete=advanceRecon(room,(player,amount)=>{player.xp+=amount;awards.push([player,amount])},()=>{});
 assert.equal(complete,false);
 assert.equal(active.xp,60);
 assert.equal(dead.xp,0);
 assert.equal(disconnected.xp,0);
 assert.equal(awards.length,1);
 assert.deepEqual([...room.surveyed],[site.id]);
});

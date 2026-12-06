'use strict';

const {test}=require('node:test');
const assert=require('node:assert/strict');
const {district,followCompanion,advanceRecon}=require('../server/recon');

test('recon companion follows the leader at a bounded server movement speed',()=>{
 const leader={id:'leader',alive:true,closed:false,x:500,y:400};
 const companion={leaderId:'leader',x:100,y:100};
 followCompanion(companion,new Map([['leader',leader]]),1,district.size);
 assert.ok(Math.hypot(companion.x-100,companion.y-100)<=21);
 assert.ok(Math.hypot(leader.x-companion.x,leader.y-companion.y)<Math.hypot(leader.x-100,leader.y-100));
});

test('recon companion ignores dead or disconnected leaders and stays put without an operative',()=>{
 const companion={leaderId:'leader',x:100,y:100};
 const players=new Map([
  ['leader',{id:'leader',alive:false,closed:false,x:500,y:400}],
  ['guest',{id:'guest',alive:true,closed:true,x:600,y:400}],
 ]);
 followCompanion(companion,players,.1,district.size);
 assert.deepEqual({x:companion.x,y:companion.y},{x:100,y:100});
});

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

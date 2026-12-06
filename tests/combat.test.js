'use strict';
const {test}=require('node:test'),assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path');
const crypto=require('node:crypto');
const progressionFile=path.join(__dirname,'.nightfall-combat-'+process.pid+'.json');
process.env.NIGHTFALL_DATA_FILE=progressionFile;
process.env.PORT='0';
const rifleProfileToken='c'.repeat(64);
const rifleProfileId=crypto.createHash('sha256').update(rifleProfileToken).digest('hex');
fs.writeFileSync(progressionFile,JSON.stringify({version:1,profiles:{[rifleProfileId]:{scrap:100,armorPlating:false}}}));
const {server,rooms,tick,handle,resolvePosition}=require('../server');
const {createBossState}=require('../server/boss');
const base=Date.now();
function operative(id){return {id,socket:{write(){}},buffer:Buffer.alloc(0),room:null,mx:0,my:0,angle:0,firing:false,useAbility:false,shootAt:0,abilityAt:0,points:0,kills:0,xp:0,level:1,upgrades:{damage:0,armor:0,mobility:0}}}
function capturedOperative(id){const frames=[];return {...operative(id),frames,socket:{write:frame=>frames.push(frame)}}}
function receivedMessages(player){return player.frames.map(frame=>{let length=frame[1]&127,offset=2;if(length===126){length=frame.readUInt16BE(2);offset=4}else if(length===127){length=Number(frame.readBigUInt64BE(2));offset=10}return JSON.parse(frame.subarray(offset,offset+length).toString('utf8'))})}
test('rifle tuning purchase trusts persistent server salvage and changes authoritative shot damage',()=>{
 const player=operative('rifle-upgrade');
 handle(player,{type:'create',mode:'solo',mission:'raid',profileToken:rifleProfileToken,inventory:{scrap:99999}});
 assert.equal(player.inventory.scrap,100,'client-provided salvage is ignored');
 handle(player,{type:'start'});
 handle(player,{type:'craft',item:'rifle-tuning'});
 assert.equal(player.inventory.scrap,0);
 assert.equal(player.equipment.rifleDamage,true);
 handle(player,{type:'craft',item:'rifle-tuning'});
 assert.equal(player.inventory.scrap,0,'a second purchase cannot spend or grant anything');

 const returning=operative('rifle-upgrade-returning');
 handle(returning,{type:'create',mode:'solo',mission:'raid',profileToken:rifleProfileToken});
 assert.equal(returning.inventory.scrap,0);
 assert.equal(returning.equipment.rifleDamage,true,'the rifle tier is loaded from the persistent profile');

 const room=rooms.get(player.room);
 player.firing=true;
 tick(.01,Date.now()+10000);
 const shot=room.bullets.find(bullet=>bullet.id===player.id);
 assert.equal(shot.damage,22*1.15,'the server applies the permanent rifle tier to weapon damage');
 rooms.delete(room.code);
 rooms.delete(returning.room);
});
test('collision keeps players outside authored car cover',()=>{const o=require('../public/arena.json').obstacles[0];const p=resolvePosition(o.x,o.y);assert.ok(Math.hypot(p[0]-o.x,p[1]-o.y)>=o.r+18-1e-6)});
test('Warden phase, telegraph, and cooldown snapshots replicate to the squad',()=>{
 const host=capturedOperative('boss-host'),guest=capturedOperative('boss-guest');
 handle(host,{type:'create',mission:'raid',name:'HOST'});
 handle(guest,{type:'join',code:host.room,name:'GUEST'});
 handle(host,{type:'start'});
 const room=rooms.get(host.room),now=Date.now()+10000;
 room.enemies=[{id:'warden-test',x:host.x+250,y:host.y,hp:1000,maxHp:1000,r:78,boss:true,kind:'warden',bossState:createBossState(now-1),speed:80}];
 host.frames.length=0;guest.frames.length=0;
 tick(.065,now);
 let hostBoss=receivedMessages(host).find(message=>message.type==='snapshot').state.enemies.find(enemy=>enemy.boss);
 let guestBoss=receivedMessages(guest).find(message=>message.type==='snapshot').state.enemies.find(enemy=>enemy.boss);
 assert.equal(hostBoss.bossState.telegraph.attack,'radial-burst');
 assert.deepEqual(hostBoss.bossState,guestBoss.bossState);
 room.enemies[0].hp=600;host.frames.length=0;guest.frames.length=0;
 tick(.065,now+65);
 hostBoss=receivedMessages(host).find(message=>message.type==='snapshot').state.enemies.find(enemy=>enemy.boss);
 guestBoss=receivedMessages(guest).find(message=>message.type==='snapshot').state.enemies.find(enemy=>enemy.boss);
 assert.equal(hostBoss.phase,2);
 assert.equal(hostBoss.bossState.telegraph,null);
 assert.equal(hostBoss.bossState.cooldownMs,500);
 assert.deepEqual(hostBoss.bossState,guestBoss.bossState);
 rooms.delete(room.code);
});
test('both Recruit solo operations are winnable through actual combat and award XP',()=>{
 for(const mission of ['raid','outbreak']){const p=operative(mission);handle(p,{type:'create',mode:'solo',mission,difficulty:'recruit',name:'QA',cls:'assault'});handle(p,{type:'start'});const r=rooms.get(p.room);let now=base,maxWave=0,reloads=0,lastAmmo=30;
  for(let n=0;n<14000&&r.phase==='playing';n++){now+=65;const enemy=r.enemies.filter(e=>e.hp>0).sort((a,b)=>Math.hypot(a.x-p.x,a.y-p.y)-Math.hypot(b.x-p.x,b.y-p.y))[0];
   if(enemy){p.angle=Math.atan2(enemy.y-p.y,enemy.x-p.x);p.firing=true;const d=Math.hypot(enemy.x-p.x,enemy.y-p.y);const t=n*.065*.24;const tx=1000+Math.cos(t)*650,ty=600+Math.sin(t)*370;let dx=tx-p.x,dy=ty-p.y;if(d<200){dx+=(p.x-enemy.x)*3;dy+=(p.y-enemy.y)*3}const len=Math.hypot(dx,dy)||1;p.mx=dx/len;p.my=dy/len;p.useAbility=true;}else{p.firing=false;p.mx=p.my=0}
   if(p.points){handle(p,{type:'upgrade',key:p.upgrades.damage<5?'damage':'armor'})}
   tick(.065,now);maxWave=Math.max(maxWave,r.wave);if(p.ammo>lastAmmo)reloads++;lastAmmo=p.ammo;
  }
  assert.equal(r.phase,'won',mission+' did not reach victory; wave '+r.wave+' hp '+p.hp);assert.equal(maxWave,mission==='raid'?4:6);assert.ok(p.kills>10);assert.ok(p.level>1);assert.ok(reloads>0);assert.ok(p.inventory.scrap>0,'authoritative enemy kills award salvage');
  const returning=operative(mission+'-returning');handle(returning,{type:'create',mode:'solo',mission,profileToken:p.profileToken,inventory:{scrap:999}});
  assert.equal(returning.inventory.scrap,p.inventory.scrap,'a redeploy reloads server inventory and ignores client-supplied counts');
  rooms.delete(r.code);rooms.delete(returning.room);
 }
});
test('outbreak clear bonuses are granted once by the server and persist across redeploys',()=>{
 const player=operative('outbreak-clear');
 handle(player,{type:'create',mode:'solo',mission:'outbreak',difficulty:'recruit'});
 handle(player,{type:'start'});
 const room=rooms.get(player.room),startScrap=player.inventory.scrap;
 assert.ok(room.enemies.every(enemy=>enemy.kind==='shambler'),'wave one uses its authored server-side composition');
 assert.ok(room.enemies.every(enemy=>!enemy.home),'authored spawns are not mistaken for recon patrol homes');
 const before=room.enemies.map(enemy=>[enemy.x,enemy.y]);
 tick(.065,base+65);
 assert.ok(room.enemies.some((enemy,index)=>enemy.x!==before[index][0]||enemy.y!==before[index][1]),'infected advance toward operatives');
 room.enemies=[];
 tick(.065,base+130);
 assert.equal(player.inventory.scrap,startScrap+5,'wave one grants its defined clear bonus');
 tick(.065,base+195);
 assert.equal(player.inventory.scrap,startScrap+5,'an empty wave cannot award the clear bonus again');
 const returning=operative('outbreak-returning');
 handle(returning,{type:'create',mode:'solo',mission:'outbreak',profileToken:player.profileToken});
 assert.equal(returning.inventory.scrap,startScrap+5,'the clear reward survives a profile reload');
 rooms.delete(room.code);
 rooms.delete(returning.room);
});
test('Recon patrol leader follows the squad-selected target instead of its individual nearest operative',()=>{
 const host=operative('recon-squad-host'),guest=operative('recon-squad-guest');
 handle(host,{type:'create',mission:'recon',difficulty:'nightmare'});
 handle(guest,{type:'join',code:host.room});
 handle(host,{type:'start'});
 const room=rooms.get(host.room);
 const leader=room.enemies.find(enemy=>enemy.squadId==='recon-patrol-1'&&enemy.squadLeader);
 leader.x=810;
 leader.y=300;
 Object.assign(host,{x:800,y:300});
 Object.assign(guest,{x:1200,y:360});
 const startX=leader.x;

 tick(.065,Date.now()+10000);

 assert.ok(leader.x>startX,'the leader advances toward the operative nearest its squad, not the host beside it');
 rooms.delete(room.code);
});
test('Blackwater Recon lets a squad explore both districts and extract after any survey order',()=>{
 const {district}=require('../server/recon');
 const host=operative('recon-host'),guest=operative('recon-guest');
 handle(host,{type:'create',mission:'recon',difficulty:'recruit',cls:'scout'});
 handle(guest,{type:'join',code:host.room,cls:'scout'});
 handle(host,{type:'start'});
 const room=rooms.get(host.room);
 let now=Date.now(),returning;
 function travel(player,site,arrival=20){
  for(let frame=0;frame<320;frame++){
   const dx=site.x-player.x,dy=site.y-player.y,distance=Math.hypot(dx,dy);
   if(distance<=arrival){handle(player,{type:'input'});return}
   handle(player,{type:'input',mx:dx/distance,my:dy/distance,angle:Math.atan2(dy,dx)});
   tick(.065,now+=65);
  }
  assert.fail('Could not reach '+site.name);
 }
 try{
  assert.equal(district.schemaVersion,1);
  assert.equal(room.wave,0);
  assert.equal(room.enemies.length,3);
  assert.deepEqual({x:host.x,y:host.y},district.spawn);
  handle(host,{type:'input',angle:0,ability:true});
  handle(host,{type:'input',angle:0});
  tick(.065,now+=65);
  assert.equal(host.x,district.spawn.x+180,'a neutral input cannot swallow a class-ability press');
  travel(host,{x:district.extraction.x,y:600,name:'yard access road'});
  travel(host,district.extraction);
  assert.ok(host.x>district.districts[1].fromX,'host crossed the arena boundary on foot');
  assert.equal(room.phase,'playing','evacuation is locked while there are unsurveyed sites');
  assert.equal(room.surveyed.size,0);

  const [triage,pump,relay]=district.sites;
  travel(host,relay);
  assert.deepEqual([...room.surveyed],[relay.id]);
  for(let n=0;n<6;n++)tick(.065,now+=65);
  assert.equal(host.xp,60,'holding position cannot award a survey twice');
  assert.equal(guest.xp,60,'survey experience is shared with the squad');
  travel(guest,triage);
  travel(host,pump);
  assert.deepEqual([...room.surveyed],[relay.id,triage.id,pump.id]);
  assert.equal(host.level,2);
  assert.equal(guest.level,2);
  assert.equal(room.wave,0,'recon never advances a wave');
  travel(host,district.extraction,district.extraction.radius);
  assert.equal(room.phase,'won');
  assert.deepEqual(host.missionProgress,{completedMissions:['recon'],safehouseUnlocked:true,safehouse:'blackwater-safehouse'});
  assert.deepEqual(guest.missionProgress,host.missionProgress,'successful squad extraction saves each operative mission record');
  returning=operative('recon-returning');
  handle(returning,{type:'create',mode:'solo',mission:'raid',profileToken:host.profileToken});
  assert.deepEqual(returning.missionProgress,host.missionProgress,'the safehouse unlock is loaded on a later deployment');
  handle(host,{type:'start'});
  assert.equal(room.phase,'playing');
  assert.equal(room.surveyed.size,0,'redeploy resets mission-local survey progress');
  assert.deepEqual({x:host.x,y:host.y},district.spawn);
  assert.equal(room.mission,'recon','replay cannot swap the server-owned operation');
 }finally{rooms.delete(room.code);if(returning?.room)rooms.delete(returning.room)}
});
test('a failed mission does not persist a clear or unlock the safehouse',()=>{
 const player=operative('recon-failed');
 handle(player,{type:'create',mode:'solo',mission:'recon',difficulty:'recruit'});
 handle(player,{type:'start'});
 const room=rooms.get(player.room);
 room.lives=0;
 player.hp=0;
 tick(.065,Date.now()+100);
 assert.equal(room.phase,'lost');
 assert.deepEqual(player.missionProgress,{completedMissions:[],safehouseUnlocked:false,safehouse:null});
 const returning=operative('recon-failed-returning');
 handle(returning,{type:'create',mode:'solo',mission:'raid',profileToken:player.profileToken});
 assert.deepEqual(returning.missionProgress,player.missionProgress);
 rooms.delete(room.code);
 rooms.delete(returning.room);
});
test.after(()=>{server.close();fs.rmSync(progressionFile,{force:true});fs.rmSync(progressionFile+'.tmp',{force:true})});

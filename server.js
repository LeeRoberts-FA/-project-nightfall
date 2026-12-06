'use strict';
const http=require('node:http'),crypto=require('node:crypto'),fs=require('node:fs'),path=require('node:path');
const obstacles=require('./public/arena.json').obstacles;
const {district, reconPatrols, activePatrol, followCompanion, advanceRecon}=require('./server/recon');
const {createProgressionStore,awardLoot}=require('./server/progression');
const {OUTBREAK_WAVES,outbreakWave,waveClearScrap}=require('./server/zombies');
const {chooseSquadTarget,formationGoal}=require('./server/hostile-squads');
const {createBossState,updateBossState,bossSnapshot}=require('./server/boss');
const arenaSize={width:2000,height:1200};
function resolvePosition(x,y,radius=18,size=arenaSize){
  for(const obstacle of obstacles){
    const dx=x-obstacle.x,dy=y-obstacle.y,distance=Math.hypot(dx,dy);
    const minimum=obstacle.r+radius;
    if(distance===0){x=obstacle.x+minimum}
    else if(distance<minimum){
      x=obstacle.x+dx/distance*minimum;
      y=obstacle.y+dy/distance*minimum;
    }
  }
  return [clamp(x,25,size.width-25),clamp(y,25,size.height-25)];
}
const PORT=Number(process.env.PORT)||Number(process.argv[process.argv.indexOf('--port')+1])||3000,players=new Map(),rooms=new Map(),progression=createProgressionStore(process.env.NIGHTFALL_DATA_FILE||path.join(__dirname,'.nightfall-profiles.json')),classes={assault:{hp:120,speed:205,damage:22},medic:{hp:115,speed:200,damage:16},heavy:{hp:165,speed:155,damage:27},scout:{hp:100,speed:260,damage:19}};
const DIFFICULTIES={recruit:{label:'RECRUIT',enemyHp:.65,enemyDamage:.7,enemySpeed:.82,spawns:.78,lives:2},veteran:{label:'VETERAN',enemyHp:1,enemyDamage:1,enemySpeed:1,spawns:1,lives:0},nightmare:{label:'NIGHTMARE',enemyHp:1.5,enemyDamage:1.45,enemySpeed:1.25,spawns:1.35,lives:-2}};
const missions=new Set(['raid','outbreak','recon']);
const uid=()=>crypto.randomBytes(5).toString('hex'),rand=(a,b)=>a+Math.random()*(b-a),clamp=(x,a,b)=>Math.min(b,Math.max(a,x));
function send(p,data){if(p&&!p.closed)try{p.socket.write(frame(Buffer.from(JSON.stringify(data))))}catch{}}
function broadcast(room,data){for(const p of room.players.values())send(p,data)}
function frame(payload){const n=payload.length,h=n<126?Buffer.from([129,n]):n<65536?Buffer.from([129,126,n>>8,n&255]):Buffer.from([129,127,0,0,0,0,(n/16777216)&255,(n/65536)&255,(n/256)&255,n&255]);return Buffer.concat([h,payload])}
function summary(r){return {code:r.code,host:r.host,mode:r.mode||'coop',mission:r.mission||'raid',difficulty:r.difficulty||'veteran',maxWave:r.mission==='recon'?0:r.mission==='outbreak'?OUTBREAK_WAVES.length:4,...(r.surveyed&&{surveyed:[...r.surveyed]}),phase:r.phase,wave:r.wave,lives:r.lives,players:[...r.players.values()].map(x=>({id:x.id,name:x.name,cls:x.cls,hp:Math.ceil(x.hp),maxHp:x.maxHp,x:Math.round(x.x),y:Math.round(x.y),level:x.level,xp:x.xp,points:x.points,kills:x.kills,upgrades:x.upgrades,equipment:{armorPlating:x.equipment?.armorPlating===true,rifleDamage:x.equipment?.rifleDamage===true},inventory:{scrap:x.inventory?.scrap||0},missionProgress:x.missionProgress,alive:x.alive,angle:x.angle||0,firing:!!x.firing,ammo:x.ammo??30,reloading:Date.now()<(x.reloadAt||0),abilityReady:Date.now()>x.abilityAt}))}}
function err(p,message){send(p,{type:'error',message})}
function remove(p){if(!p.room)return;const r=rooms.get(p.room);if(!r)return;r.players.delete(p.id);if(r.host===p.id)r.host=r.players.keys().next().value;if(!r.players.size)rooms.delete(r.code);else broadcast(r,{type:'room',room:summary(r)});p.room=null}
function spawn(r,boss=false,placement){
  const d=DIFFICULTIES[r.difficulty],outbreak=r.mission==='outbreak';
  let x,y,kind;
  if(placement&&Number.isFinite(placement.x)&&Number.isFinite(placement.y)){
    ({x,y,kind}=placement);
  }else{
    const side=Math.floor(Math.random()*4);
    x=side===0?60:side===1?1940:rand(60,1940);
    y=side===2?60:side===3?1140:rand(60,1140);
    const roll=Math.random();
    kind=placement?.kind|| (boss?(outbreak?'harvester':'warden'):!outbreak?'drone':r.wave>=4&&roll<.16?'bloater':r.wave>=2&&roll<.45?'runner':r.wave>=3&&roll<.62?'spitter':'shambler');
  }
  const hp=Math.ceil((boss?(outbreak?1250:1100)+(r.players.size-1)*500:kind==='bloater'?115+14*r.wave:kind==='runner'?30+8*r.wave:kind==='spitter'?45+9*r.wave:38+12*r.wave)*(r.mode==='solo'?.76:1)*d.enemyHp);
  return {id:uid(),x,y,hp,maxHp:hp,r:boss?78:kind==='bloater'?30:kind==='runner'?17:20,boss,kind,...(boss&&{bossState:createBossState(Date.now())}),home:placement&&Number.isFinite(placement.x)&&Number.isFinite(placement.y)?placement:undefined,...(placement?.squadId&&{squadId:placement.squadId,squadLeader:placement.squadLeader,role:placement.role,formationSlot:placement.formationSlot}),hitAt:0,attackAt:0,phase:1,speed:(kind==='runner'?190:kind==='bloater'?55:kind==='spitter'?88:boss?80:105)*d.enemySpeed};
}
function nextWave(r){r.wave++;r.enemies=[];r.bullets=[];r.next=0;const d=DIFFICULTIES[r.difficulty],outbreak=r.mission==='outbreak',definition=outbreak?outbreakWave(r.wave,(r.mode==='solo'?.82:1)*d.spawns):null,boss=outbreak?!!definition?.boss:r.wave===4;if(outbreak){for(const kind of definition?.enemies||[])r.enemies.push(spawn(r,boss,{kind}))}else{const count=boss?1:Math.max(2,Math.ceil((3+r.wave*2+(r.players.size-1)*2)*(r.mode==='solo'?.82:1)*d.spawns));for(let n=0;n<count;n++)r.enemies.push(spawn(r,boss))}broadcast(r,{type:'notice',message:boss?'BOSS INBOUND — '+(outbreak?'THE HARVESTER':'THE WARDEN TITAN'):(outbreak?'INFECTION SURGE ':'HOSTILE WAVE ')+r.wave+' — '+r.enemies.length+' CONTACTS'})}
function startedMessage(r,resumed){
  return {type:'started',room:summary(r),resumed,district:r.mission==='recon'?district:undefined};
}
function start(r){
  r.phase='playing';
  r.wave=0;
  r.completedWave=0;
  r.lives=Math.max(1,(r.mode==='solo'?6:4)+DIFFICULTIES[r.difficulty].lives);
  r.next=0;
  r.bullets=[];
  const recon=r.mission==='recon';
  for(const p of r.players.values()){
    const position=recon?district.spawn:{x:rand(300,430),y:rand(500,680)};
    const maxHp=classes[p.cls].hp+(p.equipment?.armorPlating?25:0);
    Object.assign(p,{...position,hp:maxHp,maxHp,alive:true,respawnAt:0,level:1,xp:0,points:0,kills:0,upgrades:{damage:0,armor:0,mobility:0},abilityAt:0,mx:0,my:0,firing:false,useAbility:false,shootAt:0,ammo:30,reloadAt:0,protectedUntil:Date.now()+5500});
  }
  if(recon){
    r.surveyed=new Set();
    r.enemies=reconPatrols(r.difficulty).map(placement=>spawn(r,false,placement));
    r.companion={id:'recon-sentinel',name:'SENTINEL',cls:'scout',leaderId:r.host,x:district.spawn.x-55,y:district.spawn.y+35};
  }else{
    r.companion=null;
    nextWave(r);
  }
  broadcast(r,startedMessage(r));
}
function finish(r,won){
  if(won)for(const p of r.players.values()){
    try{p.missionProgress=progression.completeMission(p.profileToken,r.mission)}
    catch(error){console.error('Could not persist mission completion:',error.message);send(p,{type:'notice',message:'MISSION CLEAR — PROGRESS STORAGE UNAVAILABLE'})}
  }
  r.phase=won?'won':'lost';
  broadcast(r,{type:'finished',won,room:summary(r)});
}
function reward(p,amount){p.xp+=amount;while(p.xp>=p.level*90){p.xp-=p.level*90;p.level++;p.points++;send(p,{type:'notice',message:'LEVEL '+p.level+' — UPGRADE AVAILABLE'})}}
function sendProfile(p,profile,action){
 p.profileToken=profile.token;p.inventory=profile.inventory;p.equipment=profile.equipment;p.missionProgress=profile.missionProgress;
 send(p,{type:'profile',profileToken:p.profileToken,inventory:p.inventory,equipment:p.equipment,missionProgress:p.missionProgress,action});
}
function craft(p,item){
 if(typeof p.profileToken!=='string')return err(p,'Sync your operative profile before crafting');
 let result;
 try{
  if(item==='rifle-tuning')result=progression.craftRifleTuning(p.profileToken);
  else if(item==='armor-plating')result=progression.craftArmorPlating(p.profileToken);
  else return err(p,'Unknown equipment blueprint');
 }catch(error){
  console.error('Could not persist crafted equipment:',error.message);
  return err(p,'EQUIPMENT STORAGE UNAVAILABLE — CRAFT NOT SAVED');
 }
 if(!result.success){
  const message=result.reason==='already-crafted'
   ?(item==='rifle-tuning'?'Rifle tuning is already installed':'Titanium plating is already installed')
   :(item==='rifle-tuning'?'100 salvage required for rifle tuning':'50 salvage required to craft titanium plating');
  return err(p,message);
 }
 p.inventory=result.inventory;p.equipment=result.equipment;
 if(item==='armor-plating'&&Number.isFinite(p.maxHp)){
  p.maxHp+=25;if(p.alive)p.hp=Math.min(p.maxHp,p.hp+25);
 }
 sendProfile(p,{token:p.profileToken,...result,missionProgress:p.missionProgress},{type:'craft',item});
 send(p,{type:'notice',message:item==='rifle-tuning'?'RIFLE TUNING INSTALLED — +15% WEAPON DAMAGE':'TITANIUM PLATING CRAFTED — +25 MAX HP'});
}
function completeOutbreakWave(r){
  if(r.mission!=='outbreak'||r.completedWave===r.wave)return;
  r.completedWave=r.wave;
  const amount=waveClearScrap(r.wave);
  for(const p of r.players.values()){
    if(p.closed)continue;
    try{
      p.inventory=progression.grantScrap(p.profileToken,amount);
      send(p,{type:'loot',item:'scrap',amount,inventory:p.inventory,source:'wave-clear',wave:r.wave});
    }catch(error){
      console.error('Could not persist wave-clear salvage:',error.message);
      send(p,{type:'notice',message:'WAVE BONUS STORAGE UNAVAILABLE — REWARD NOT SAVED'});
    }
  }
  broadcast(r,{type:'notice',message:'INFECTION WAVE '+r.wave+' CLEARED — '+amount+' BONUS SCRAP BANKED'});
}
function shoot(r,p,a,enemy=false){const damage=enemy?12*DIFFICULTIES[r.difficulty].enemyDamage:classes[p.cls].damage*(1+.22*p.upgrades.damage)*(p.equipment?.rifleDamage?1.15:1);r.bullets.push({x:p.x,y:p.y,vx:Math.cos(a)*(enemy?350:800),vy:Math.sin(a)*(enemy?350:800),damage,ttl:enemy?2.2:1.8,enemy,id:p.id})}
function handle(p,m){if(!m||typeof m!=='object')return;
if(m.type==='resume'){const code=String(m.code||'').toUpperCase().replace(/[^A-F0-9]/g,'');const r=rooms.get(code),token=String(m.token||'');if(!r||!token||token.length!==48)return err(p,'Session expired — create or join a squad again');const prior=[...r.players.values()].find(x=>x.resumeToken===token&&(!x.disconnectedAt||Date.now()-x.disconnectedAt<90000));if(!prior)return err(p,'Session expired — create or join a squad again');const sock=p.socket,buffer=p.buffer,oldId=p.id;prior.closed=true;prior.room=null;try{prior.socket.destroy()}catch{}players.delete(oldId);players.delete(prior.id);Object.assign(p,prior,{socket:sock,buffer,room:r.code,closed:false,disconnectedAt:0,mx:0,my:0,firing:false,useAbility:false});r.players.set(p.id,p);players.set(p.id,p);send(p,{type:'welcome',you:p.id,code:r.code,resumeToken:p.resumeToken,profileToken:p.profileToken,inventory:p.inventory,equipment:p.equipment,missionProgress:p.missionProgress,resumed:true});broadcast(r,{type:'room',room:summary(r)});if(r.phase==='playing')send(p,startedMessage(r,true));else if(r.phase==='won'||r.phase==='lost')send(p,{type:'finished',won:r.phase==='won',room:summary(r)});return}

if(m.type==='profile'){
 const profile=progression.attach(m.profileToken);
 sendProfile(p,profile);
 return;
}
if(m.type==='craft')return craft(p,m.item);
if(m.type==='create'||m.type==='join'){if(p.room)return err(p,'Already in a squad');let r;if(m.type==='create'){let code;do{code=crypto.randomBytes(4).toString('hex').slice(0,6).toUpperCase()}while(rooms.has(code));r={code,host:p.id,phase:'lobby',mode:m.mode==='solo'?'solo':'coop',mission:missions.has(m.mission)?m.mission:'raid',difficulty:typeof m.difficulty==='string'&&Object.hasOwn(DIFFICULTIES,m.difficulty)?m.difficulty:'veteran',players:new Map(),wave:0,lives:4,enemies:[],bullets:[],next:0};rooms.set(code,r)}else{r=rooms.get(String(m.code||'').toUpperCase().replace(/[^A-F0-9]/g,''));if(!r)return err(p,'Squad code not found');if(r.mode==='solo')return err(p,'Solo training missions do not accept squadmates. Create a co-op squad instead.');if(r.phase!=='lobby')return err(p,'Raid already started');if(r.players.size>=4)return err(p,'Squad full: 4 players maximum')}const profile=progression.attach(m.profileToken);p.profileToken=profile.token;p.inventory=profile.inventory;p.equipment=profile.equipment;p.missionProgress=profile.missionProgress;p.room=r.code;p.resumeToken=crypto.randomBytes(24).toString('hex');p.name=String(m.name||'OPERATIVE').replace(/[<>]/g,'').trim().slice(0,18)||'OPERATIVE';p.cls=classes[m.cls]?m.cls:'assault';p.maxHp=classes[p.cls].hp+(p.equipment.armorPlating?25:0);p.hp=p.maxHp;p.x=350;p.y=600;p.alive=true;r.players.set(p.id,p);send(p,{type:'welcome',you:p.id,code:r.code,resumeToken:p.resumeToken,profileToken:p.profileToken,inventory:p.inventory,equipment:p.equipment,missionProgress:p.missionProgress});broadcast(r,{type:'room',room:summary(r)});return}
const r=rooms.get(p.room);if(!r||!r.players.has(p.id))return;
if(m.type==='leave')return remove(p);
if(m.type==='start'){if(r.host!==p.id)return err(p,'Only leader can deploy');if(r.players.size<(r.mode==='solo'?1:2))return err(p,'Two operatives required for co-op raids. Use SOLO TRAINING to play alone.');if(!['lobby','won','lost'].includes(r.phase))return;return start(r)}
if(r.phase!=='playing')return;
if(m.type==='input'){p.mx=clamp(Number(m.mx)||0,-1,1);p.my=clamp(Number(m.my)||0,-1,1);p.angle=Number.isFinite(m.angle)?clamp(m.angle,-50,50):0;p.firing=m.firing===true;if(m.ability===true&&p.alive)p.useAbility=true;if(m.reload===true&&p.ammo<30&&!p.reloadAt)p.reloadAt=Date.now()+1700}
if(m.type==='upgrade'){const k=m.key;if(!['damage','armor','mobility'].includes(k)||p.points<1||p.upgrades[k]>=5)return;p.points--;p.upgrades[k]++;if(k==='armor'){p.maxHp+=25;p.hp=Math.min(p.maxHp,p.hp+25)}send(p,{type:'notice',message:k.toUpperCase()+' UPGRADED'})}
}
function tick(dt,now){for(const r of rooms.values()){for(const p of [...r.players.values()])if(p.closed&&p.disconnectedAt&&now-p.disconnectedAt>=90000){remove(p);players.delete(p.id)}if(r.phase!=='playing'||!r.players.size||![...r.players.values()].some(p=>!p.closed))continue;
const recon=r.mission==='recon',size=recon?district.size:arenaSize;
if(recon&&r.companion)followCompanion(r.companion,r.players,dt,size);
for(const p of r.players.values()){if(p.closed)continue;if(!p.alive){if(p.respawnAt&&now>=p.respawnAt){p.alive=true;p.hp=p.maxHp;p.x=350;p.y=600;if(recon)Object.assign(p,district.spawn);p.protectedUntil=now+4200;p.respawnAt=0}continue}
const speed=classes[p.cls].speed*(1+.11*p.upgrades.mobility),len=Math.max(1,Math.hypot(p.mx||0,p.my||0));
[p.x,p.y]=resolvePosition(p.x+(p.mx||0)/len*speed*dt,p.y+(p.my||0)/len*speed*dt,18,size);
if(p.reloadAt&&now>=p.reloadAt){p.ammo=30;p.reloadAt=0}
if(p.firing&&now>p.shootAt&&!p.reloadAt){if(p.ammo>0){shoot(r,p,p.angle);p.ammo--;p.shootAt=now+(p.cls==='heavy'?270:180)}else p.reloadAt=now+1700}
if(p.useAbility){
  p.useAbility=false;
  if(now>=p.abilityAt){
    p.abilityAt=now+16000;
    if(p.cls==='medic'){
      for(const ally of r.players.values())if(ally.alive&&Math.hypot(ally.x-p.x,ally.y-p.y)<420)ally.hp=Math.min(ally.maxHp,ally.hp+65);
    }else if(p.cls==='assault'){
      for(let i=-2;i<=2;i++)shoot(r,p,p.angle+i*.16);
    }else if(p.cls==='scout'){
      p.x=clamp(p.x+Math.cos(p.angle)*180,25,size.width-25);
      p.y=clamp(p.y+Math.sin(p.angle)*180,25,size.height-25);
    }else{
      p.hp=Math.min(p.maxHp,p.hp+50);
    }
  }
}
}
const alive=[...r.players.values()].filter(p=>p.alive&&!p.closed);
const squads=new Map();
if(recon)for(const enemy of r.enemies)if(enemy.squadId){
  if(!squads.has(enemy.squadId))squads.set(enemy.squadId,[]);
  squads.get(enemy.squadId).push(enemy);
}
const squadTargets=new Map();
for(const [id,squad] of squads){
  squadTargets.set(id,chooseSquadTarget(squad,alive,target=>squad.some(enemy=>activePatrol(enemy.home,enemy,target))));
}
for(const e of r.enemies){if(e.hp<=0)continue;
  const squad=squads.get(e.squadId);
  const selected=squadTargets.get(e.squadId);
  const targets=squad?selected&&activePatrol(e.home,e,selected)?[selected]:[]:e.home?alive.filter(p=>activePatrol(e.home,e,p)):alive;
  if(!targets.length){
    if(e.home){
      const dx=e.home.x-e.x,dy=e.home.y-e.y;
      const distance=Math.hypot(dx,dy),step=Math.min(distance,e.speed*dt);
      if(distance>0){e.x+=dx/distance*step;e.y+=dy/distance*step}
    }
    continue;
  }
  const p=targets.reduce((a,b)=>Math.hypot(a.x-e.x,a.y-e.y)<Math.hypot(b.x-e.x,b.y-e.y)?a:b);
  const angle=Math.atan2(p.y-e.y,p.x-e.x),d=Math.hypot(p.x-e.x,p.y-e.y);
  if(e.boss){
    const bossUpdate=updateBossState(e.bossState,e.hp,e.maxHp,now,DIFFICULTIES[r.difficulty].enemySpeed);
    if(d>180){e.x+=Math.cos(angle)*e.speed*dt;e.y+=Math.sin(angle)*e.speed*dt}
    if(bossUpdate.attack){for(let a=0;a<Math.PI*2;a+=Math.PI/(5+e.bossState.phase*2))shoot(r,{x:e.x,y:e.y,id:e.id,cls:'assault',upgrades:{damage:0}},a,true)}
  }else{
    const goal=squad?formationGoal(e,squad,p):p;
    const goalDistance=Math.hypot(goal.x-e.x,goal.y-e.y);
    const moveAngle=Math.atan2(goal.y-e.y,goal.x-e.x);
    if(e.kind==='spitter'&&d<500&&d>160&&now>e.attackAt){shoot(r,{x:e.x,y:e.y,id:e.id,cls:'assault',upgrades:{damage:0}},angle,true);e.attackAt=now+1900/DIFFICULTIES[r.difficulty].enemySpeed}
    const safe=e.kind==='spitter'?190:35;
    if(d>safe&&goalDistance>8){e.x+=Math.cos(moveAngle)*e.speed*dt;e.y+=Math.sin(moveAngle)*e.speed*dt}
    for(const other of r.enemies){if(other===e||other.hp<=0)continue;const dx=e.x-other.x,dy=e.y-other.y,sep=Math.hypot(dx,dy)||1;if(sep<e.r+other.r+10){const push=(e.r+other.r+10-sep)*.16;e.x+=dx/sep*push;e.y+=dy/sep*push}}
    if(d<e.r+24&&now>e.hitAt){if(now>(p.protectedUntil||0)){p.hp=Math.max(0,p.hp-(e.kind==='bloater'?18:9)*DIFFICULTIES[r.difficulty].enemyDamage);p.protectedUntil=now+650}e.hitAt=now+(e.kind==='runner'?1100:1500)}
  }
}
for(const e of r.enemies){[e.x,e.y]=resolvePosition(e.x,e.y,Math.min(e.r,26),size)}
for(const b of r.bullets){b.x+=b.vx*dt;b.y+=b.vy*dt;b.ttl-=dt;if(obstacles.some(o=>Math.hypot(b.x-o.x,b.y-o.y)<o.r))b.ttl=0;if(b.ttl<=0)continue;if(b.enemy){for(const p of r.players.values()){if(!p.closed&&p.alive&&Math.hypot(b.x-p.x,b.y-p.y)<22){if(now>(p.protectedUntil||0)){p.hp=Math.max(0,p.hp-b.damage);p.protectedUntil=now+650}b.ttl=0;break}}}else{for(const e of r.enemies){if(e.hp>0&&Math.hypot(b.x-e.x,b.y-e.y)<e.r+5){e.hp-=b.damage;b.ttl=0;if(e.hp<=0){const p=r.players.get(b.id);if(p){p.kills++;reward(p,e.boss?450:e.kind==='bloater'?42:e.kind==='spitter'?34:24);try{send(p,awardLoot(p,e,progression))}catch(error){console.error('Could not persist salvage:',error.message);send(p,{type:'notice',message:'SALVAGE STORAGE UNAVAILABLE — REWARD NOT SAVED'})}}if(e.boss){completeOutbreakWave(r);finish(r,true);break}}break}}}}
r.bullets=r.bullets.filter(b=>b.ttl>0);r.enemies=r.enemies.filter(e=>e.hp>0);for(const p of r.players.values()){if(p.alive&&p.hp<=0){p.alive=false;p.useAbility=false;if(r.lives>0){r.lives--;p.respawnAt=now+4000}else p.respawnAt=0}}
if(r.phase!=='playing')continue;
if(![...r.players.values()].some(p=>p.alive||p.respawnAt)){finish(r,false);continue}
if(recon){
  if(advanceRecon(r,reward,(room,message)=>broadcast(room,{type:'notice',message}))){
    finish(r,true);
    continue;
  }
}else{
  if(r.enemies.length===0&&!r.next){if(r.mission==='outbreak')completeOutbreakWave(r);r.next=now+2600}
  if(r.next&&now>=r.next)nextWave(r);
}
broadcast(r,{type:'snapshot',state:{...summary(r),...(r.companion&&{companion:{...r.companion,x:Math.round(r.companion.x),y:Math.round(r.companion.y),alive:true}}),enemies:r.enemies.map(e=>({id:e.id,x:Math.round(e.x),y:Math.round(e.y),hp:Math.ceil(e.hp),maxHp:e.maxHp,boss:e.boss,kind:e.kind,phase:e.boss?e.bossState.phase:e.phase,r:e.r,...(e.boss&&{bossState:bossSnapshot(e.bossState,now)}),...(e.squadId&&{squadId:e.squadId,role:e.role})})),bullets:r.bullets.map(b=>({x:Math.round(b.x),y:Math.round(b.y),enemy:b.enemy})),nextWave:r.next?Math.max(0,Math.ceil((r.next-now)/1000)):0}})
}}
function parseFrames(p,buf){p.buffer=Buffer.concat([p.buffer,buf]);while(p.buffer.length>=2){const b=p.buffer,opcode=b[0]&15,masked=!!(b[1]&128);let len=b[1]&127,pos=2;if(len===126){if(b.length<4)return;len=b.readUInt16BE(2);pos=4}else if(len===127){if(b.length<10)return;len=Number(b.readBigUInt64BE(2));pos=10}if(len>65536){p.socket.destroy();return}if(!masked){p.socket.destroy();return}if(b.length<pos+4+len)return;const mask=b.subarray(pos,pos+4),data=Buffer.from(b.subarray(pos+4,pos+4+len));for(let i=0;i<data.length;i++)data[i]^=mask[i%4];p.buffer=b.subarray(pos+4+len);if(opcode===8){p.socket.end();return}if(opcode===9){p.socket.write(Buffer.from([0x8a,0]));continue}if(opcode===1){try{handle(p,JSON.parse(data.toString('utf8')))}catch{}}}}
const root=path.join(__dirname,'public'),mime={'.html':'text/html','.js':'application/javascript','.mjs':'application/javascript','.css':'text/css','.glb':'model/gltf-binary','.webp':'image/webp','.png':'image/png','.json':'application/json','.svg':'image/svg+xml','.ico':'image/x-icon','.jpg':'image/jpeg','.jpeg':'image/jpeg','.gif':'image/gif'};
const server=http.createServer((req,res)=>{res.setHeader('X-Content-Type-Options','nosniff');res.setHeader('Referrer-Policy','strict-origin-when-cross-origin');let u;try{u=new URL(req.url,'http://localhost')}catch{res.writeHead(400).end();return}if(u.pathname==='/SkeletonUtils.js'){fs.readFile(path.join(__dirname,'node_modules','three','examples','jsm','utils','SkeletonUtils.js'),(e,data)=>{if(e)res.writeHead(503).end('Skeleton utilities unavailable');else res.writeHead(200,{'content-type':'application/javascript','cache-control':'public, max-age=86400'}).end(data)});return}if(u.pathname==='/utils/BufferGeometryUtils.js'){fs.readFile(path.join(__dirname,'node_modules','three','examples','jsm','utils','BufferGeometryUtils.js'),(e,data)=>{if(e)res.writeHead(503).end('Geometry utilities unavailable');else res.writeHead(200,{'content-type':'application/javascript','cache-control':'public, max-age=86400'}).end(data)});return}if(u.pathname==='/GLTFLoader.js'){fs.readFile(path.join(__dirname,'node_modules','three','examples','jsm','loaders','GLTFLoader.js'),(e,data)=>{if(e)res.writeHead(503).end('Loader unavailable');else res.writeHead(200,{'content-type':'application/javascript','cache-control':'public, max-age=86400'}).end(data)});return}if(u.pathname==='/three.module.js'){fs.readFile(path.join(__dirname,'node_modules','three','build','three.module.js'),(e,data)=>{if(e){res.writeHead(503).end('3D engine unavailable')}else res.writeHead(200,{'content-type':'application/javascript','cache-control':'public, max-age=86400'}).end(data)});return}if(u.pathname==='/health'){res.writeHead(200,{'content-type':'application/json','cache-control':'no-store'}).end(JSON.stringify({ok:true,game:'Project Nightfall',version:'1.3.0',release:'quarantine',commit:process.env.RENDER_GIT_COMMIT||null,rooms:rooms.size}));return}let pathname;try{pathname=decodeURIComponent(u.pathname==='/'?'/index.html':u.pathname)}catch{res.writeHead(400).end();return}const file=path.resolve(root,'.'+pathname);if(!file.startsWith(root+path.sep)){res.writeHead(403).end();return}fs.readFile(file,(e,data)=>e?res.writeHead(404).end('Not Found'):res.writeHead(200,{'content-type':mime[path.extname(file)]||'text/plain','x-content-type-options':'nosniff'}).end(data))});
server.on('upgrade',(req,socket)=>{if(req.url!=='/ws'||req.headers.upgrade?.toLowerCase()!=='websocket'||!req.headers['sec-websocket-key'])return socket.destroy();const accept=crypto.createHash('sha1').update(req.headers['sec-websocket-key']+'258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64');socket.write('HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: '+accept+'\r\n\r\n');const p={id:uid(),socket,buffer:Buffer.alloc(0),room:null,mx:0,my:0,angle:0,firing:false,useAbility:false,shootAt:0,abilityAt:0,points:0,kills:0,xp:0,level:1,upgrades:{damage:0,armor:0,mobility:0},closed:false};players.set(p.id,p);socket.on('data',b=>parseFrames(p,b));const close=()=>{if(p.closed)return;p.closed=true;const r=rooms.get(p.room);if(r&&(r.phase==='playing'||r.phase==='lobby')){p.disconnectedAt=Date.now();p.mx=0;p.my=0;p.firing=false;p.useAbility=false;broadcast(r,{type:'notice',message:(p.name||'OPERATIVE')+' connection lost — squad slot reserved for 90 seconds'})}else{remove(p);players.delete(p.id)}};socket.on('close',close);socket.on('error',close)});
let last=Date.now();setInterval(()=>{const now=Date.now(),dt=Math.min(.065,(now-last)/1000);last=now;tick(dt,now)},65).unref();
server.listen(PORT,'0.0.0.0',()=>console.log('Project Nightfall live on port '+PORT));
module.exports={server,rooms,tick,handle,resolvePosition};

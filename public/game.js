'use strict';
(()=>{const $=s=>document.getElementById(s),screen=['home','lobby','game','result'];let socket,me,room,state,choice='assault',mission='raid',difficulty='recruit',phase='home',keys=new Set(),firing=false,holdFire=false,aim=-Math.PI/2,ability=false,reload=false,assist=true,cameraYaw=0,showUpgrades=false,cam={x:0,y:0,s:1,w:1,h:1},mouse={x:0,y:0},stick={move:{x:0,y:0,active:false},aim:{x:0,y:0,active:false}},toastTimer,resumeToken=null,profileToken=readProfileToken(),profile={ready:false},reconnectTimer=0,reconnectAttempt=0;const canvas=$('canvas'),ctx=canvas.getContext('2d');let scene3d=null,lastFrame=0,mode3d='loading',renderArmory=()=>{};function readProfileToken(){try{const token=localStorage.getItem('nightfall-profile-v1');return /^[a-f0-9]{64}$/.test(token||'')?token:null}catch{return null}}function adoptProfile(data){if(!data)return;profile={ready:true,inventory:data.inventory||profile.inventory||{scrap:0},equipment:data.equipment||profile.equipment||{armorPlating:false,rifleDamage:false},missionProgress:data.missionProgress||profile.missionProgress||{completedMissions:[],safehouseUnlocked:false}};if(/^[a-f0-9]{64}$/.test(data.profileToken||'')){profileToken=data.profileToken;try{localStorage.setItem('nightfall-profile-v1',profileToken)}catch{}}renderArmory(document,profile,choice)}import('/armory.mjs').then(({renderArmory:render})=>{renderArmory=render;renderArmory(document,profile,choice)}).catch(error=>console.error('Armory UI unavailable:',error));const screen3d=document.createElement('canvas');screen3d.id='combat3d';screen3d.setAttribute('aria-label','Three-dimensional third-person combat scene');canvas.parentElement.insertBefore(screen3d,canvas);import('/scene3d.js').then(async m=>{try{scene3d=new m.NightfallScene(screen3d);await scene3d.ready;mode3d='active';canvas.classList.add('input-overlay');$('renderStatus').textContent='3D READY';$('renderStatus').dataset.ready='true'}catch(err){console.error('3D initialization:',err);mode3d='fallback';screen3d.remove();$('renderStatus').textContent='3D UNAVAILABLE — COMPATIBILITY MODE';$('graphicsNotice').classList.remove('hidden')}}).catch(err=>{console.warn('3D renderer unavailable; using compatible 2D mode',err);mode3d='fallback';screen3d.remove();$('renderStatus').textContent='3D UNAVAILABLE — COMPATIBILITY MODE';$('graphicsNotice').classList.remove('hidden')});
const missionNames={raid:'TITAN RAID',outbreak:'BLACKWATER OUTBREAK',recon:'BLACKWATER RECON'};
let district=null,reconTarget=null,localMoving=false,directionalAim=false,readGamepad=()=>null;
import('/gamepad.mjs').then(({createGamepadInput})=>{
  readGamepad=createGamepadInput(()=>navigator.getGamepads?.());
}).catch(error=>console.warn('Gamepad input unavailable',error));

window.__nightfallControlsReport=()=>({move:{...stick.move},aim:{...stick.aim},holdFire,assist});
window.__nightfallNetworkReport=()=>({playerId:me,phase,surveyed:state?.surveyed,players:state?.players.map(p=>({id:p.id,x:p.x,y:p.y,angle:p.angle,ammo:p.ammo,alive:p.alive}))||[]});
window.__nightfallVisualReport=()=>{const actor=scene3d?.entities.get('p'+me);const p=actor?.obj.position.clone();if(p){p.y+=1;p.project(scene3d.camera)}return {playerId:me,replicatedPlayers:state?.players.map(p=>({id:p.id,x:p.x,y:p.y,ammo:p.ammo}))||[],renderer:mode3d,performanceProfile:scene3d?{...scene3d.performanceProfile,shadowMapEnabled:scene3d.renderer.shadowMap.enabled,renderPixelRatio:scene3d.renderer.getPixelRatio()}:null,drawCalls:scene3d?.renderer.info.render.calls||0,triangles:scene3d?.renderer.info.render.triangles||0,loadedCharacters:scene3d?Object.keys(scene3d.models):[],displayedCharacterModels:scene3d?[...scene3d.entities.values()].filter(e=>!!e.model).length:0,activeEntities:scene3d?.entities.size||0,playerVisible:actor?.obj.visible??false,playerProjected:p?{x:p.x,y:p.y,z:p.z}:null,playerWorld:actor?.obj.position.toArray()||null,cameraYaw:scene3d?.cameraYaw||0,cameraPosition:scene3d?.camera.position.toArray()||null,characterFill:{intensity:scene3d?.characterFill.intensity||0,distance:scene3d?.characterFill.distance||0,position:scene3d?.characterFill.position.toArray()||null},actorGeometry:scene3d?.debugActor(me)||null,pbrTexturesReady:!!(scene3d?.pbr?.asphalt?.map?.image&&scene3d?.pbr?.bricks?.map?.image&&scene3d?.pbr?.concrete?.map?.image),modelSkinnedMeshes:actor?.model?(()=>{let count=0;actor.model.traverse(n=>{if(n.isSkinnedMesh)count++});return count})():0}};
function view(name){resetInputs();phase=name;document.body.classList.toggle('in-combat',name==='game');window.scrollTo(0,0);for(const s of screen)$(s).classList.toggle('hidden',s!==name);setTimeout(resize,0)}
function notify(message){$('toast').textContent=message;$('toast').classList.remove('hidden');clearTimeout(toastTimer);toastTimer=setTimeout(()=>$('toast').classList.add('hidden'),3600)}
function send(m){if(socket?.readyState===1)socket.send(JSON.stringify(m))}
function myself(){return state?.players?.find(p=>p.id===me)||room?.players?.find(p=>p.id===me)}
function renderMissionProgress(progress){
  if(!progress)return;
  const completed=Array.isArray(progress.completedMissions)?progress.completedMissions:[];
  $('missionProgress').textContent='OPERATIONS CLEARED '+completed.length+' / 3 · BLACKWATER SAFEHOUSE '+(progress.safehouseUnlocked?'UNLOCKED':'LOCKED');
}
function roster(){if(!room)return;$('lobbyOperation').textContent=missionNames[room.mission]+' / '+room.difficulty.toUpperCase();$('roomcode').textContent=room.code;$('count').textContent=room.players.length+'/4';$('inviteLink').textContent=room.mode==='solo'?'Solo training — no invitation required':inviteUrl(room.code);$('roster').replaceChildren();for(const p of room.players){const row=document.createElement('div');row.className='member';const a=document.createElement('b'),b=document.createElement('small');a.textContent=p.name+(p.id===me?' (YOU)':'');b.textContent=p.id===room.host?'SQUAD LEADER':p.cls.toUpperCase();row.append(a,b);$('roster').append(row)}$('start').disabled=room.host!==me||(room.mode!=='solo'&&room.players.length<2);$('hint').textContent=room.host!==me?'Waiting for squad leader to deploy':room.mode==='solo'?'SOLO TRAINING READY — DEPLOY NOW':room.players.length<2?'1 / 2 MINIMUM — Share the invite link with one other player':'2+ OPERATIVES CONNECTED — Squad ready to deploy'}
function results(m){view('result');$('outcome').textContent=m.won?'MISSION COMPLETE':'SQUAD ELIMINATED';const operative=m.room.players.find(p=>p.id===me);adoptProfile(operative);renderMissionProgress(operative?.missionProgress);const victory={
  raid:'Warden Titan neutralized. The outpost is secure.',
  outbreak:'Harvester neutralized. Blackwater is contained.',
  recon:'All three survey reports recovered. Your team extracted; the Blackwater safehouse is now available.'
};$('resultDesc').textContent=m.won?victory[m.room.mission]:'The squad has fallen. Regroup, adjust your class or threat level, and try again.';$('resultRoster').replaceChildren();for(const p of m.room.players){const el=document.createElement('div');el.textContent=p.name+' · LVL '+p.level+' · '+p.kills+' KILLS · '+(p.inventory?.scrap||0)+' SCRAP';$('resultRoster').append(el)}$('replay').classList.toggle('hidden',m.room.host!==me);$('replay').textContent='REPLAY '+missionNames[m.room.mission];$('replayHint').textContent=m.room.host===me?'Replay this operation with the squad, or return to deployment to choose another.':'Waiting for squad leader to replay this operation.'}
function msg(m){if(m.type==='error'){if(/Session expired/i.test(m.message)){resumeToken=null;me=null;room=null;state=null;view('home')}return notify(m.message)}if(m.type==='profile'){adoptProfile(m);return}if(m.type==='notice')return notify(m.message);if(m.type==='loot'){profile.inventory=m.inventory;renderArmory(document,profile,choice);return notify('SALVAGE +'+m.amount+' · '+m.inventory.scrap+' STORED')}if(m.type==='welcome'){me=m.you;resumeToken=m.resumeToken||resumeToken;adoptProfile(m);renderMissionProgress(m.missionProgress);if(/^[a-f0-9]{64}$/.test(m.profileToken||'')){profileToken=m.profileToken;try{localStorage.setItem('nightfall-profile-v1',profileToken)}catch{}}history.replaceState(null,'','?join='+encodeURIComponent(m.code));return}if(m.type==='room'){room=m.room;roster();if(room.phase==='lobby'&&phase!=='lobby')view('lobby');if(room.mode==='solo'&&room.host===me){send({type:'start'});}return}if(m.type==='started')return startGame(m);if(m.type==='snapshot'){state=m.state;hud();return}if(m.type==='finished'){room=m.room;results(m);return}}
function startGame(message){
  room=message.room;
  state=null;
  district=message.district||null;
  reconTarget=null;
  aim=-Math.PI/2;
  cameraYaw=0;
  lastFrame=0;
  lastHp=0;
  showUpgrades=false;
  clearTimeout(toastTimer);
  $('toast').classList.add('hidden');
  $('damageVignette').classList.remove('hit');
  $('upgradePanel').classList.add('hidden');
  if(scene3d){
    scene3d.cameraYaw=0;
    scene3d.cameraReady=false;
    scene3d.resetActors();
    scene3d.setDistrict(district);
  }
  $('fieldLabel').classList.toggle('hidden',!!district);
  $('reconObjective').classList.add('hidden');
  view('game');
  const banner=$('callout');
  banner.classList.toggle('hidden',!!district);
  if(!district){
    banner.textContent=room.mission==='outbreak'?'BLACKWATER OUTBREAK — CONTAIN THE INFECTION':'TITAN RAID — SURVIVE THREE WAVES';
    setTimeout(()=>banner.classList.add('hidden'),1600);
  }
  if(window.matchMedia('(pointer: coarse)').matches){
    setTimeout(()=>{if(phase==='game')notify('DRAG LEFT TO MOVE · HOLD FIRE TO SHOOT')},550);
  }
}
function connect(){const proto=location.protocol==='https:'?'wss:':'ws:',ws=new WebSocket(proto+'//'+location.host+'/ws');socket=ws;$('status').textContent='● CONNECTING';$('connectionNote').textContent='Connecting to multiplayer server…';ws.onopen=()=>{if(socket!==ws)return;clearTimeout(reconnectTimer);reconnectAttempt=0;$('status').textContent='● SERVER ONLINE';$('status').style.color='#7dedc0';$('connectionNote').textContent='Server online · recruit your squad';send({type:'profile',profileToken});if(resumeToken&&room?.code){send({type:'resume',code:room.code,token:resumeToken});$('connectionNote').textContent='Restoring your squad session…';notify('Reconnected — restoring your operative')}};ws.onmessage=e=>{if(socket!==ws)return;try{msg(JSON.parse(e.data))}catch(err){console.error('Game update failed:',err)}};ws.onclose=()=>{if(socket!==ws)return;profile.ready=false;renderArmory(document,profile,choice);$('status').textContent='● RECONNECTING';$('status').style.color='#ffbb83';$('connectionNote').textContent='Connection interrupted; retrying automatically…';if(phase==='game'||phase==='lobby')notify('Network interrupted — holding your squad place for 90 seconds');const backoff=Math.min(18000,1700*Math.pow(1.55,reconnectAttempt++));clearTimeout(reconnectTimer);reconnectTimer=setTimeout(connect,backoff)}}
function inviteUrl(code){return location.origin+location.pathname+'?join='+encodeURIComponent(code)}
function join(type){if(socket?.readyState!==1)return notify('Waiting for server connection');let name=$('name').value.trim()||'OPERATIVE',code=$('code').value.toUpperCase().replace(/[^A-F0-9]/g,'');if(mode3d==='loading')return notify('Preparing character and environment assets…');if(type==='join'&&code.length!==6)return notify('Enter the complete six-character squad code');send({type:type==='solo'?'create':type,name,cls:choice,code,profileToken,mode:type==='solo'?'solo':'coop',mission,difficulty})}
function hud(){const p=myself();if(!p||!state)return;if(district){
  updateReconObjective(p);
}else{
  $('wave').textContent=state.wave===state.maxWave?'BOSS RAID — '+(state.mission==='outbreak'?'THE HARVESTER':'THE WARDEN'):(state.mission==='outbreak'?'INFECTION WAVE ':'WAVE ')+state.wave+' / '+(state.maxWave-1);
}
$('hostiles').textContent=state.maxWave&&state.wave===state.maxWave?(state.mission==='outbreak'?'HARVESTER':'WARDEN TITAN'):state.enemies.length+' HOSTILES';$('lives').textContent=state.lives;$('operative').textContent=p.name+' — '+p.cls.toUpperCase();$('ammo').textContent=p.reloading?'RELOADING…':String(p.ammo??30).padStart(2,'0')+' / 30';$('salvage').textContent=String(p.inventory?.scrap||0);$('reloadButton').disabled=!!p.reloading||p.ammo===30;$('missionDetail').textContent=(district?missionNames.recon:state.mission==='outbreak'?'BLACKWATER':'LAST OUTPOST')+' / '+state.difficulty.toUpperCase();$('nextWave').textContent=state.nextWave?'NEXT WAVE IN '+state.nextWave+'s':'';const boss=state.enemies.find(e=>e.boss);$('bossBar').classList.toggle('hidden',!boss);if(boss){$('bossName').textContent=(state.mission==='outbreak'?'THE HARVESTER':'WARDEN TITAN')+' · PHASE '+boss.phase;$('bossFill').style.width=100*boss.hp/boss.maxHp+'%';const telegraph=boss.bossState?.telegraph;$('bossTelegraph').textContent=telegraph?'⚠ '+telegraph.attack.replaceAll('-',' ').toUpperCase()+' IN '+(telegraph.remainingMs/1000).toFixed(1)+'s':boss.bossState?.cooldownMs?'NEXT ATTACK IN '+(boss.bossState.cooldownMs/1000).toFixed(1)+'s':''}$('downNotice').classList.toggle('hidden',p.alive);$('health').textContent=p.hp+' / '+p.maxHp+' HP';$('hpFill').style.width=100*p.hp/p.maxHp+'%';$('level').textContent='LVL '+p.level;$('xp').textContent=p.xp+' / '+p.level*90+' XP';$('xpFill').style.width=100*p.xp/(p.level*90)+'%';$('points').textContent=p.points;$('ability').textContent=p.abilityReady?'E • CLASS ABILITY READY':'E • ABILITY RECHARGING';if(showUpgrades)for(const b of document.querySelectorAll('[data-upgrade]'))b.disabled=p.points<1||p.upgrades[b.dataset.upgrade]>=5; $('craftArmor').disabled=(p.inventory?.scrap||0)<50||p.equipment?.armorPlating===true;$('craftRifle').disabled=(p.inventory?.scrap||0)<100||p.equipment?.rifleDamage===true}
function updateReconObjective(player){
  const surveyed=state.surveyed||[];
  const remaining=district.sites.filter(site=>!surveyed.includes(site.id));
  const distance=site=>Math.hypot(site.x-player.x,site.y-player.y);
  reconTarget=remaining.reduce((closest,site)=>!closest||distance(site)<distance(closest)?site:closest,null)||district.extraction;
  const area=district.districts.findLast(region=>region.fromX<=player.x);
  const destination=remaining.length?'Survey '+reconTarget.name:'Reach '+reconTarget.name;
  const title=$('reconDestination');
  if(title.textContent!==destination)title.textContent=destination;
  $('reconDistrict').textContent=area.name;
  $('reconDistance').textContent=Math.round(distance(reconTarget)*district.metersPerUnit)+' m';
  $('wave').textContent=remaining.length?'SURVEY '+surveyed.length+' / '+district.sites.length:'EXTRACT';
  const bearing=Math.atan2(reconTarget.y-player.y,reconTarget.x-player.x)+Math.PI/2+(mode3d==='active'?cameraYaw:0);
  $('reconBearing').style.transform='rotate('+bearing+'rad)';
  $('reconObjective').classList.remove('hidden');
}
function rules(open){if(open)resetInputs();$('rules').classList.toggle('hidden',!open)}
document.querySelectorAll('[data-class]').forEach(b=>b.onclick=()=>{choice=b.dataset.class;document.querySelectorAll('[data-class]').forEach(x=>x.classList.toggle('selected',x===b));renderArmory(document,profile,choice)});
document.querySelectorAll('[data-mission]').forEach(b=>b.onclick=()=>{mission=b.dataset.mission;document.querySelectorAll('[data-mission]').forEach(x=>x.classList.toggle('active',x===b))});document.querySelectorAll('[data-difficulty]').forEach(b=>b.onclick=()=>{difficulty=b.dataset.difficulty;document.querySelectorAll('[data-difficulty]').forEach(x=>x.classList.toggle('active',x===b))});function rotateCamera(direction){cameraYaw+=direction*Math.PI/4;if(scene3d)scene3d.cameraYaw=cameraYaw;}
$('cameraLeft').onclick=()=>rotateCamera(-1);$('cameraRight').onclick=()=>rotateCamera(1);
$('solo').onclick=()=>join('solo');$('create').onclick=()=>join('create');$('join').onclick=()=>join('join');$('code').onkeydown=e=>{if(e.key==='Enter')join('join')};$('copy').onclick=async()=>{if(!room||room.mode==='solo')return notify('Create an online squad to share an invitation');const url=inviteUrl(room.code);const title='Project Nightfall — Join my squad';const message='Join my Nightfall co-op squad '+room.code+' to play together';if(typeof navigator.share==='function'){try{await navigator.share({title,text:message,url});return}catch(e){if(e?.name==='AbortError')return}}try{await navigator.clipboard.writeText(url);notify('Invite copied! Send the link to your teammate.')}catch{const fallback=$('inviteLink');fallback.textContent=url;fallback.setAttribute('tabindex','0');fallback.focus();notify('Copy the link shown below or share squad code '+room.code)}};$('start').onclick=()=>send({type:'start'});$('leave').onclick=()=>{send({type:'leave'});resumeToken=null;me=null;room=null;state=null;history.replaceState(null,'',location.pathname);view('home')};$('exitGame').onclick=$('homeResult').onclick=()=>{send({type:'leave'});resumeToken=null;me=null;room=null;state=null;view('home');history.replaceState(null,'',location.pathname)};$('reloadButton').onclick=()=>reload=true;$('soundButton').onclick=()=>{soundOn=!soundOn;$('soundButton').textContent=soundOn?'SOUND ON':'SOUND OFF';if(soundOn)audioInit()};$('assistButton').onclick=()=>{assist=!assist;$('assistButton').textContent=assist?'AUTO AIM ON':'MANUAL AIM'};$('dismissGraphics').onclick=()=>$('graphicsNotice').classList.add('hidden');$('replay').onclick=()=>send({type:'start'});
$('rulesBtn').onclick=()=>rules(true);$('gameRules').onclick=()=>rules(true);$('closeRules').onclick=()=>rules(false);$('understood').onclick=()=>rules(false);$('rules').onclick=e=>{if(e.target===$('rules'))rules(false)};$('inventoryBtn').onclick=()=>{if(phase==='game')return notify('Return to deployment to manage your loadout');renderArmory(document,profile,choice);$('armory').classList.remove('hidden');$('closeArmory').focus()};$('closeArmory').onclick=()=>{$('armory').classList.add('hidden');$('inventoryBtn').focus()};$('armory').onclick=e=>{if(e.target===$('armory'))$('closeArmory').click()};$('armory').onkeydown=e=>{if(e.key==='Escape'){$('closeArmory').click();return}if(e.key!=='Tab')return;const buttons=$('armory').querySelectorAll('button:not(:disabled)'),first=buttons[0],last=buttons[buttons.length-1];if(e.shiftKey&&document.activeElement===first){e.preventDefault();last.focus()}else if(!e.shiftKey&&document.activeElement===last){e.preventDefault();first.focus()}};
$('upgrade').onclick=()=>{$('upgradePanel').classList.toggle('hidden');showUpgrades=!$('upgradePanel').classList.contains('hidden');hud()};$('closeUpgrade').onclick=()=>{showUpgrades=false;$('upgradePanel').classList.add('hidden')};document.querySelectorAll('[data-upgrade]').forEach(b=>b.onclick=()=>send({type:'upgrade',key:b.dataset.upgrade}));$('craftArmor').onclick=()=>send({type:'craft',item:'armor-plating'});$('craftRifle').onclick=()=>send({type:'craft',item:'rifle-tuning'});$('armoryCraftArmor').onclick=()=>send({type:'craft',item:'armor-plating'});$('armoryCraftRifle').onclick=()=>send({type:'craft',item:'rifle-tuning'});$('ability').onclick=()=>ability=true;$('abilityMobile').onpointerdown=e=>{e.preventDefault();ability=true};
window.addEventListener('keydown',e=>{if(['INPUT','TEXTAREA'].includes(e.target.tagName))return;const k=e.key.toLowerCase();if(['arrowup','arrowdown','arrowleft','arrowright',' '].includes(k)&&phase==='game')e.preventDefault();keys.add(k);if(k==='h')rules(true);if(k==='escape'){if(!$('armory').classList.contains('hidden'))$('closeArmory').click();rules(false)}if(k==='e')ability=true;if(k==='r')reload=true;if(phase==='game'&&!e.repeat&&k==='q')rotateCamera(-1);if(phase==='game'&&!e.repeat&&k==='c')rotateCamera(1);if(k==='u')$('upgrade').click();if(['1','2','3'].includes(k)&&showUpgrades)send({type:'upgrade',key:{1:'damage',2:'armor',3:'mobility'}[k]})});window.addEventListener('keyup',e=>keys.delete(e.key.toLowerCase()));
canvas.addEventListener('pointermove',e=>{if(e.pointerType==='touch')return;directionalAim=false;const r=canvas.getBoundingClientRect();mouse.x=e.clientX-r.left;mouse.y=e.clientY-r.top;const p=myself();if(p){if(scene3d&&mode3d==='active'){const hit=scene3d.aimAt(mouse.x,mouse.y),pos=scene3d.world(p.x,p.y);if(hit)aim=Math.atan2(hit.z-pos[2],hit.x-pos[0])}else{const center=point(p.x,p.y);aim=Math.atan2(mouse.y-center.y,mouse.x-center.x)}}});canvas.onpointerdown=e=>{if(e.pointerType!=='touch')firing=true};window.addEventListener('pointerup',e=>{if(e.pointerType!=='touch')firing=false});canvas.oncontextmenu=e=>e.preventDefault();
// Native Touch Events are needed on iOS browsers: pointer capture alone can leave
// the thumbstick visually present but unable to move when an overlay receives input.
function joystick(element,input){const knob=element.firstElementChild;let pointerId=null,touchId=null;
  function move(x,y){const r=element.getBoundingClientRect(),dx=x-r.left-r.width/2,dy=y-r.top-r.height/2,len=Math.max(1,Math.hypot(dx,dy)),radius=Math.max(20,r.width*.31),scale=Math.min(1,radius/len);input.x=dx*scale/radius;input.y=dy*scale/radius;knob.style.transform='translate(calc(-50% + '+dx*scale+'px),calc(-50% + '+dy*scale+'px))'}
  function release(){pointerId=null;touchId=null;input.active=false;input.x=0;input.y=0;knob.style.transform='translate(-50%,-50%)'}
  element.addEventListener('touchstart',e=>{if(touchId!==null)return;const t=e.changedTouches[0];if(!t)return;touchId=t.identifier;input.active=true;move(t.clientX,t.clientY);e.preventDefault()},{passive:false});
  window.addEventListener('touchmove',e=>{if(touchId===null)return;const t=Array.from(e.changedTouches).find(t=>t.identifier===touchId);if(!t)return;move(t.clientX,t.clientY);e.preventDefault()},{passive:false});
  for(const type of ['touchend','touchcancel'])window.addEventListener(type,e=>{if(touchId===null)return;if(Array.from(e.changedTouches).some(t=>t.identifier===touchId))release()},{passive:true});
  element.addEventListener('pointerdown',e=>{if(e.pointerType==='touch'||pointerId!==null)return;e.preventDefault();pointerId=e.pointerId;input.active=true;move(e.clientX,e.clientY);try{element.setPointerCapture(e.pointerId)}catch{}});
  window.addEventListener('pointermove',e=>{if(pointerId!==null&&e.pointerId===pointerId)move(e.clientX,e.clientY)});
  for(const type of ['pointerup','pointercancel'])window.addEventListener(type,e=>{if(pointerId!==null&&e.pointerId===pointerId)release()});
  element.addEventListener('lostpointercapture',e=>{if(pointerId!==null&&e.pointerId===pointerId)release()});
  return release;
}
const releaseMove=joystick($('moveStick'),stick.move),releaseAim=joystick($('aimStick'),stick.aim);
const fireButton=$('fireMobile');const setMobileFire=pressed=>{holdFire=pressed;fireButton.classList.toggle('firing',pressed)};
fireButton.addEventListener('touchstart',e=>{e.preventDefault();setMobileFire(true)},{passive:false});
for(const name of ['touchend','touchcancel'])fireButton.addEventListener(name,e=>{e.preventDefault();setMobileFire(false)},{passive:false});
fireButton.addEventListener('pointerdown',e=>{if(e.pointerType==='touch')return;e.preventDefault();setMobileFire(true);try{fireButton.setPointerCapture(e.pointerId)}catch{}});
for(const name of ['pointerup','pointercancel','lostpointercapture'])fireButton.addEventListener(name,()=>setMobileFire(false));
function resetInputs(){
  keys.clear();
  firing=ability=reload=localMoving=false;
  directionalAim=false;
  releaseMove();
  releaseAim();
  setMobileFire(false);
  readGamepad(false);
  if(phase==='game')send({type:'input',mx:0,my:0,angle:aim});
}
window.addEventListener('blur',resetInputs);
document.addEventListener('visibilitychange',()=>{if(document.hidden)resetInputs()});
window.addEventListener('pointercancel',()=>{firing=false});

setInterval(()=>{
  if(phase!=='game'||socket?.readyState!==1||document.hidden||!$('rules').classList.contains('hidden'))return;
  const gamepad=readGamepad(document.hasFocus());
  if(gamepad?.rotate)rotateCamera(gamepad.rotate);
  const yaw=mode3d==='active'?cameraYaw:0;
  let mx=Number(keys.has('d')||keys.has('arrowright'))-Number(keys.has('a')||keys.has('arrowleft'));
  let my=Number(keys.has('s')||keys.has('arrowdown'))-Number(keys.has('w')||keys.has('arrowup'));
  if(stick.move.active){
    mx=stick.move.x;
    my=stick.move.y;
  }else if(!mx&&!my&&gamepad){
    [mx,my]=gamepad.movement;
  }
  const c=Math.cos(yaw),s=Math.sin(yaw);
  [mx,my]=[mx*c+my*s,-mx*s+my*c];
  localMoving=Math.hypot(mx,my)>.02;

  const fire=firing||holdFire||keys.has(' ')||!!gamepad?.fire;
  const manual=stick.aim.active&&Math.hypot(stick.aim.x,stick.aim.y)>.15
    ?[stick.aim.x,stick.aim.y]:gamepad?.aim;
  if(manual&&(manual[0]||manual[1])){
    aim=Math.atan2(manual[1],manual[0])-yaw;
    directionalAim=true;
  }else if(assist&&state){
    const player=myself();
    let nearest=null,distance=district?475:Infinity;
    if(player)for(const enemy of state.enemies){
      const separation=Math.hypot(enemy.x-player.x,enemy.y-player.y);
      if(enemy.hp>0&&separation<distance){nearest=enemy;distance=separation}
    }
    if(nearest)aim=Math.atan2(nearest.y-player.y,nearest.x-player.x);
    else if(district&&localMoving&&!fire)aim=Math.atan2(my,mx);
  }
  send({type:'input',mx,my,angle:aim,firing:fire,ability:ability||!!gamepad?.ability,reload:reload||!!gamepad?.reload});
  ability=false;
  reload=false;
},55);
function resize(){if(!canvas.parentElement.offsetWidth)return;const rect=canvas.getBoundingClientRect(),scale=Math.min(devicePixelRatio||1,2);canvas.width=Math.max(1,Math.round(rect.width*scale));canvas.height=Math.max(1,Math.round(rect.height*scale));ctx.setTransform(scale,0,0,scale,0,0);cam.w=rect.width;cam.h=rect.height}window.onresize=resize;
function point(x,y){return {x:(x-cam.x)*cam.s+cam.w/2,y:(y-cam.y)*cam.s+cam.h/2}}
function circle(x,y,r,color){ctx.fillStyle=color;ctx.beginPath();ctx.arc(x,y,r,0,Math.PI*2);ctx.fill()}
let soundOn=false,audio,lastSound=0,lastHp=0;
function audioInit(){audio??=new (window.AudioContext||window.webkitAudioContext)();audio.resume()}
function shotSound(){if(!soundOn)return;audioInit();const now=audio.currentTime;if(now-lastSound<.15)return;lastSound=now;const o=audio.createOscillator(),g=audio.createGain();o.type='sawtooth';o.frequency.setValueAtTime(130,now);o.frequency.exponentialRampToValueAtTime(42,now+.07);g.gain.setValueAtTime(.045,now);g.gain.exponentialRampToValueAtTime(.001,now+.09);o.connect(g).connect(audio.destination);o.start();o.stop(now+.1)}
function drawRadar(p,w){const r=39,cx=w-r-14,cy=r+16,yaw=mode3d==='active'?cameraYaw:0,c=Math.cos(yaw),s=Math.sin(yaw);ctx.save();ctx.beginPath();ctx.arc(cx,cy,r,0,Math.PI*2);ctx.clip();ctx.fillStyle='#0a1416c9';ctx.fillRect(cx-r,cy-r,r*2,r*2);ctx.strokeStyle='#adc4ad44';for(const size of [r*.5,r]){ctx.beginPath();ctx.arc(cx,cy,size-1,0,Math.PI*2);ctx.stroke()}ctx.beginPath();ctx.moveTo(cx-r,cy);ctx.lineTo(cx+r,cy);ctx.moveTo(cx,cy-r);ctx.lineTo(cx,cy+r);ctx.stroke();for(const a of [...state.enemies,...state.players.filter(a=>a.id!==p.id),...(state.companion?[state.companion]:[])]){const dx=(a.x-p.x)*.045,dy=(a.y-p.y)*.045;circle(cx+dx*c-dy*s,cy+dx*s+dy*c,a.boss?4:2.5,a.id==='recon-sentinel'?'#f0cf8f':a.cls?'#a5d3ba':a.boss?'#e6bc70':'#db8066')}
  if(reconTarget){
    const dx=(reconTarget.x-p.x)*.045,dy=(reconTarget.y-p.y)*.045;
    const scale=Math.min(1,(r-7)/(Math.hypot(dx,dy)||1));
    const x=cx+(dx*c-dy*s)*scale,y=cy+(dx*s+dy*c)*scale;
    ctx.fillStyle='#f0cf8f';
    ctx.beginPath();ctx.moveTo(x,y-5);ctx.lineTo(x+5,y);ctx.lineTo(x,y+5);ctx.lineTo(x-5,y);ctx.fill();
  }
  circle(cx,cy,3,'#eff3cf');ctx.restore();ctx.fillStyle='#d7dfc7';ctx.font='8px monospace';ctx.textAlign='center';ctx.fillText('CONTACTS',cx,cy+r+11);}
function drawOverlay(){const w=canvas.clientWidth,h=canvas.clientHeight;if(w!==cam.w||h!==cam.h)resize();ctx.clearRect(0,0,w,h);const p=myself();if(!p)return;drawRadar(p,w);for(const e of state.enemies){const q=scene3d.project(e.x,e.y,e.boss?5.2:e.kind==='bloater'?2.9:2.2);if(q.z>1||Math.abs(q.x)>1.1||Math.abs(q.y)>1.1)continue;const x=(q.x+1)*w/2,y=(1-q.y)*h/2;ctx.fillStyle='#080d10bb';ctx.fillRect(x-23,y,46,4);ctx.fillStyle=e.boss?'#d9a24c':e.kind==='spitter'?'#b6c765':'#b86652';ctx.fillRect(x-23,y,46*e.hp/e.maxHp,4);if(e.kind==='runner'||e.kind==='spitter'||e.kind==='bloater'){ctx.font='9px monospace';ctx.textAlign='center';ctx.fillStyle='#ddd9ce';ctx.fillText(e.kind.toUpperCase(),x,y-5)}}if(p.hp<lastHp){$('damageVignette').classList.add('hit');setTimeout(()=>$('damageVignette').classList.remove('hit'),220)}lastHp=p.hp;if(!assist&&!directionalAim){ctx.strokeStyle='#eee6c6aa';ctx.beginPath();ctx.moveTo(mouse.x-9,mouse.y);ctx.lineTo(mouse.x-3,mouse.y);ctx.moveTo(mouse.x+3,mouse.y);ctx.lineTo(mouse.x+9,mouse.y);ctx.moveTo(mouse.x,mouse.y-9);ctx.lineTo(mouse.x,mouse.y-3);ctx.moveTo(mouse.x,mouse.y+3);ctx.lineTo(mouse.x,mouse.y+9);ctx.stroke()}if(p.firing)shotSound();}
function draw(time){requestAnimationFrame(draw);if(phase!=='game'||!state)return;if(scene3d&&mode3d==='active'){try{scene3d.sync(state,me,aim,Math.min(.065,lastFrame?(time-lastFrame)/1000:.016),localMoving);lastFrame=time;drawOverlay();return}catch(e){console.error('3D frame error, switching to fallback:',e);mode3d='fallback';canvas.classList.remove('input-overlay');screen3d.remove();scene3d=null}}if(!cam.w||cam.w!==canvas.clientWidth)resize();const w=cam.w,h=cam.h,p=myself();if(p){cam.x+=(p.x-cam.x)*.2;cam.y+=(p.y-cam.y)*.2}cam.s=Math.min(1.15,Math.max(.48,w/1160));ctx.clearRect(0,0,w,h);const bg=ctx.createLinearGradient(0,0,w,h);bg.addColorStop(0,state?.mission==='outbreak'?'#263127':'#18323c');bg.addColorStop(1,state?.mission==='outbreak'?'#0b1517':'#081c28');ctx.fillStyle=bg;ctx.fillRect(0,0,w,h);ctx.save();ctx.strokeStyle='#45657533';ctx.lineWidth=1;const interval=110*cam.s,offX=(-(cam.x*cam.s)%interval+interval/2)%interval,offY=(-(cam.y*cam.s)%interval+interval/2)%interval;for(let x=offX;x<w;x+=interval){ctx.beginPath();ctx.moveTo(x,0);ctx.lineTo(x,h);ctx.stroke()}for(let y=offY;y<h;y+=interval){ctx.beginPath();ctx.moveTo(0,y);ctx.lineTo(w,y);ctx.stroke()}const ul=point(0,0),lr=point(district?.size.width||2000,district?.size.height||1200);ctx.strokeStyle='#6adcf48f';ctx.lineWidth=3;ctx.strokeRect(ul.x,ul.y,lr.x-ul.x,lr.y-ul.y);
if(district){
  const seam=point(district.districts[1].fromX,0).x;
  ctx.strokeStyle='#71958388';ctx.setLineDash([6,6]);
  ctx.beginPath();ctx.moveTo(seam,ul.y);ctx.lineTo(seam,lr.y);ctx.stroke();ctx.setLineDash([]);
  for(const site of [...district.sites,district.extraction]){
    const marker=point(site.x,site.y);
    const surveyed=state.surveyed||[];
    ctx.strokeStyle=surveyed.includes(site.id)?'#92b998':site===district.extraction&&reconTarget!==site?'#929b98':'#f0cf8f';
    ctx.lineWidth=2;ctx.beginPath();ctx.arc(marker.x,marker.y,site.radius*cam.s,0,Math.PI*2);ctx.stroke();
  }
}
for(const e of state?.enemies||[]){const q=point(e.x,e.y),r=(e.boss?70:20)*cam.s;circle(q.x,q.y,r,e.boss?'#a94747':e.kind==='runner'?'#e7a76c':e.kind==='spitter'?'#92c96f':e.kind==='bloater'?'#864ea2':e.kind==='shambler'?'#728f6b':'#df6471');circle(q.x,q.y,r*.64,e.boss?'#ff97aa':e.kind==='shambler'?'#c5d28d':'#f5a875');if(e.boss){ctx.strokeStyle='#ff7488';ctx.lineWidth=5;ctx.beginPath();ctx.arc(q.x,q.y,r+13,-Math.PI/2,-Math.PI/2+Math.PI*2*e.hp/e.maxHp);ctx.stroke()}}
if(state?.companion){const q=point(state.companion.x,state.companion.y);circle(q.x,q.y,18*cam.s,'#e1bd6d');ctx.strokeStyle='#fff0b5';ctx.lineWidth=2;ctx.beginPath();ctx.arc(q.x,q.y,23*cam.s,0,Math.PI*2);ctx.stroke();ctx.fillStyle='#fff0b5';ctx.font='bold 10px system-ui';ctx.textAlign='center';ctx.fillText('SENTINEL',q.x,q.y-27*cam.s)}
for(const b of state?.bullets||[]){const q=point(b.x,b.y);circle(q.x,q.y,b.enemy?4:3,b.enemy?'#ff788d':'#a3f5ff')}
for(const ally of state?.players||[]){const q=point(ally.x,ally.y),isMe=ally.id===me;circle(q.x,q.y,23*cam.s,isMe?'#5ce7f5':ally.alive?'#94db8c':'#596c76');ctx.strokeStyle=isMe?'#ffffff':'#b6d7e7';ctx.lineWidth=2;ctx.beginPath();ctx.arc(q.x,q.y,27*cam.s,0,Math.PI*2);ctx.stroke();ctx.fillStyle='#edfcff';ctx.font='bold 12px system-ui';ctx.textAlign='center';ctx.fillText(ally.name,q.x,q.y-32*cam.s);if(ally.alive){ctx.strokeStyle='#d7faff';ctx.beginPath();ctx.moveTo(q.x,q.y);ctx.lineTo(q.x+Math.cos(isMe?aim:0)*32*cam.s,q.y+Math.sin(isMe?aim:0)*32*cam.s);ctx.stroke()}else{ctx.fillStyle='#ff8898';ctx.fillText('DOWN',q.x,q.y+6)}}
ctx.restore();if(district&&p)drawRadar(p,w);if(state?.maxWave&&state?.wave===state?.maxWave){ctx.fillStyle='#ff9cad';ctx.textAlign='center';ctx.font='bold 13px system-ui';ctx.fillText(state.mission==='outbreak'?'☣ THE HARVESTER • BIOHAZARD BOSS':'☠ WARDEN TITAN • BOSS ENCOUNTER',w/2,28)}if(p&&!p.alive){ctx.fillStyle='#ffb2b9';ctx.font='bold 21px system-ui';ctx.textAlign='center';ctx.fillText('OPERATIVE DOWN — WAIT FOR REINFORCEMENT',w/2,h/2)}}
const invite=(new URLSearchParams(location.search).get('join')||'').toUpperCase();if(/^[A-F0-9]{6}$/.test(invite)){$('code').value=invite;$('inviteBannerCode').textContent=invite;$('inviteBanner').classList.remove('hidden');$('join').textContent='JOIN THIS SQUAD →';$('create').textContent='CREATE A DIFFERENT SQUAD →'}connect();requestAnimationFrame(draw);
})();

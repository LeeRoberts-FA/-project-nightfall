'use strict';

const {test}=require('node:test');
const assert=require('node:assert/strict');

test('standard gamepad separates aim from fire and requires neutral input on focus or connection',async()=>{
 const {createGamepadInput}=await import('../public/gamepad.mjs');
 const pad={connected:true,index:0,mapping:'standard',axes:[0,0,0,0],buttons:Array.from({length:8},()=>({pressed:false,value:0}))};
 const read=createGamepadInput(()=>[pad]);

 pad.buttons[7].value=.9;
 assert.equal(read(true),null,'a held trigger after connection must not fire');
 pad.buttons[7].value=0;
 assert.equal(read(true),null,'the first neutral reading arms the controller');
 pad.axes=[.08,-.08,.8,0];
 const aimOnly=read(true);
 assert.deepEqual(aimOnly.movement,[0,0]);
 assert.ok(aimOnly.aim[0]>.7);
 assert.equal(aimOnly.fire,false);

 pad.axes=[1,1,0,0];
 pad.buttons[7].value=.9;
 pad.buttons[2].pressed=true;
 pad.buttons[5].pressed=true;
 const firing=read(true);
 assert.ok(Math.abs(Math.hypot(...firing.movement)-1)<1e-12);
 assert.equal(firing.fire,true);
 assert.equal(firing.reload,true);
 assert.equal(firing.rotate,1);
 const held=read(true);
 assert.equal(held.fire,true);
 assert.equal(held.reload,false);
 assert.equal(held.rotate,0);

 assert.equal(read(false),null);
 assert.equal(read(true),null,'a held trigger after losing focus must not fire');
 pad.connected=false;
 assert.equal(read(true),null);
});

'use strict';
const test=require('node:test'),assert=require('node:assert'),os=require('node:os'),fs=require('node:fs'),path=require('node:path');
const dir=fs.mkdtempSync(path.join(os.tmpdir(),'nf-'));
process.env.NIGHTFALL_DATA_FILE=path.join(dir,'profiles.json');
process.env.PORT='39117';
const {server,rooms,handle}=require('../server');
test.after(()=>server.close());
test('inherited property names are not accepted as operative classes',()=>{
  for(const cls of ['toString','constructor','__proto__','nope']){
    const p={id:'p-'+cls,socket:{write(){}},upgrades:{damage:0,armor:0,mobility:0}};
    handle(p,{type:'create',mode:'solo',cls});
    assert.strictEqual(p.cls,'assault',cls);
    assert.strictEqual(p.maxHp,120,cls);
    rooms.delete(p.room);
  }
});

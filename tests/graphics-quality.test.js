const {test}=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const load=import('data:text/javascript;base64,'+fs.readFileSync(path.join(__dirname,'../public/graphics-quality.js')).toString('base64'));
const feed=(q,ms,n)=>{for(let i=0;i<n;i++)q.sample(ms)};
test('sustained load reduces resolution, bounded at minimum',async()=>{const {AdaptiveResolution}=await load;const q=new AdaptiveResolution(1.5);feed(q,33,100);assert.equal(q.level,1);feed(q,33,1000);assert.equal(q.level,3);assert.equal(q.ratio,1.5*.55)});
test('healthy sustained frame pacing recovers slowly without exceeding base',async()=>{const {AdaptiveResolution}=await load;const q=new AdaptiveResolution(1);feed(q,33,400);assert.equal(q.level,3);feed(q,16,300);assert.equal(q.level,3);feed(q,16,1000);assert.equal(q.level,0);assert.equal(q.ratio,1)});
test('isolated stalls and neutral frame pacing do not oscillate',async()=>{const {AdaptiveResolution}=await load;const q=new AdaptiveResolution(1.25);feed(q,33,50);q.sample(1000);feed(q,20,300);assert.equal(q.level,0);q.sample(NaN);assert.equal(q.frameMs,null);assert.equal(q.ratio,1.25)});

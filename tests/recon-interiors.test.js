'use strict';

const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

test('Recon safehouse interior has bounded access, a clear entry, cover, loot, and a connected route', async () => {
  const { RECON_INTERIOR: interior } = await import('../public/recon-interior-layout.mjs');
  const halfWidth = interior.width / 2;
  const halfDepth = interior.depth / 2;
  const { x: centerX, z: centerZ } = interior.center;
  const doorway = interior.doorway;
  const clearPath = interior.navigation;
  const within = (point) => Math.abs(point.x) <= halfWidth && Math.abs(point.z) <= halfDepth;

  assert.ok(interior.width > doorway.width);
  assert.ok(doorway.width >= 3);
  assert.ok(doorway.height < interior.wallHeight);
  assert.equal(doorway.side, 'front');
  assert.ok(clearPath[0].z > halfDepth, 'entry waypoint should lead in from outside');
  assert.ok(clearPath.slice(1).every(within), 'the interior route stays inside its walls');
  assert.deepEqual(clearPath.at(-1), { x: interior.loot.x, z: interior.loot.z, label: 'CACHE' });
  assert.ok(within(interior.loot), 'loot sits inside the bounds');
  assert.ok(interior.cover.length >= 1);
  assert.ok(interior.cover.every((cover) =>
    Math.abs(cover.x) - cover.width / 2 > doorway.width / 2 &&
    Math.abs(cover.z) + cover.depth / 2 < halfDepth));

  const source = fs.readFileSync(path.join(__dirname, '../public/recon-scene.js'), 'utf8');
  assert.match(source, /buildReconInterior\(view, scenery\)/);
  assert.match(source, /layout\.doorway\.width/);
  assert.match(source, /layout\.cover/);
  assert.match(source, /layout\.loot/);
  assert.match(source, /layout\.navigation/);
});

test('Recon navigation path segments avoid the cover footprints', async () => {
  const { RECON_INTERIOR: interior } = await import('../public/recon-interior-layout.mjs');
  const route = interior.navigation.slice(1);

  for (let i = 0; i < route.length - 1; i++) {
    const from = route[i];
    const to = route[i + 1];
    const minX = Math.min(from.x, to.x);
    const maxX = Math.max(from.x, to.x);
    const minZ = Math.min(from.z, to.z);
    const maxZ = Math.max(from.z, to.z);
    for (const cover of interior.cover) {
      const overlapsX = maxX >= cover.x - cover.width / 2 && minX <= cover.x + cover.width / 2;
      const overlapsZ = maxZ >= cover.z - cover.depth / 2 && minZ <= cover.z + cover.depth / 2;
      assert.ok(!(overlapsX && overlapsZ), `route segment ${i} intersects cover`);
    }
  }
});

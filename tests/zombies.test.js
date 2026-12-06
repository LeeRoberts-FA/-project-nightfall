'use strict';

const { test } = require('node:test');
const assert = require('node:assert/strict');
const { OUTBREAK_WAVES, outbreakWave, waveClearScrap } = require('../server/zombies');

test('outbreak has authored escalating infected compositions and persistent clear rewards', () => {
  assert.equal(OUTBREAK_WAVES.length, 6);
  assert.deepEqual(outbreakWave(1).enemies, Array(5).fill('shambler'));
  assert.deepEqual(outbreakWave(2).enemies, ['shambler', 'shambler', 'shambler', 'shambler', 'runner', 'runner']);
  assert.deepEqual(outbreakWave(3).enemies, ['shambler', 'shambler', 'shambler', 'shambler', 'runner', 'runner', 'runner', 'spitter', 'spitter']);
  assert.deepEqual(outbreakWave(5).enemies.slice(-2), ['bloater', 'bloater']);
  assert.deepEqual(outbreakWave(6), { boss: 'harvester', enemies: ['harvester'] });
  assert.equal(waveClearScrap(1), 5);
  assert.equal(waveClearScrap(5), 22);
  assert.equal(waveClearScrap(6), 50);
  assert.equal(outbreakWave(7), null);
});

test('outbreak population scaling rounds each authored infected group upward', () => {
  assert.deepEqual(outbreakWave(2, 0.6).enemies, ['shambler', 'shambler', 'shambler', 'runner', 'runner']);
  assert.deepEqual(outbreakWave(2, 1.5).enemies, ['shambler', 'shambler', 'shambler', 'shambler', 'shambler', 'shambler', 'runner', 'runner', 'runner']);
});

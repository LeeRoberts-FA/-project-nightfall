'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const { createBossState, bossPhase, updateBossState, bossSnapshot } = require('../server/boss');

test('boss phases have explicit health thresholds', () => {
  assert.equal(bossPhase(700, 1000), 1);
  assert.equal(bossPhase(699, 1000), 2);
  assert.equal(bossPhase(350, 1000), 2);
  assert.equal(bossPhase(349, 1000), 3);
});

test('telegraph resolves only after its windup and phase changes cancel it', () => {
  const state = createBossState(1000);
  assert.deepEqual(updateBossState(state, 1000, 1000, 1000), { attack: false, phaseChanged: false });
  assert.equal(state.telegraph.endsAt, 1900);
  assert.equal(updateBossState(state, 1000, 1000, 1899).attack, false);
  assert.equal(updateBossState(state, 600, 1000, 1900).phaseChanged, true);
  assert.equal(state.phase, 2);
  assert.equal(state.telegraph, null);
  assert.equal(state.nextAttackAt, 2400);
});

test('attack cooldown and telegraph snapshots expose deterministic remaining time', () => {
  const state = createBossState(0);
  updateBossState(state, 1000, 1000, 0);
  let snapshot = bossSnapshot(state, 400);
  assert.equal(snapshot.telegraph.attack, 'radial-burst');
  assert.equal(snapshot.telegraph.remainingMs, 500);
  assert.equal(updateBossState(state, 1000, 1000, 900).attack, true);
  snapshot = bossSnapshot(state, 1000);
  assert.equal(snapshot.telegraph, null);
  assert.equal(snapshot.cooldownMs, 2100);
});


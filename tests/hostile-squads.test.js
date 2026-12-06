'use strict';

const { test } = require('node:test');
const assert = require('node:assert/strict');
const { chooseSquadTarget, formationGoal } = require('../server/hostile-squads');
const { reconPatrols } = require('../server/recon');

test('Recon patrol members receive stable squad identities and combat roles', () => {
  const patrol = reconPatrols('nightmare');
  const firstSquad = patrol.filter(enemy => enemy.squadId === 'recon-patrol-1');

  assert.deepEqual(firstSquad.map(enemy => enemy.role), ['leader', 'rifleman', 'flanker']);
  assert.deepEqual(firstSquad.map(enemy => enemy.formationSlot), [0, 1, 2]);
  assert.equal(firstSquad.filter(enemy => enemy.squadLeader).length, 1);
  assert.ok(patrol.some(enemy => enemy.role === 'support'));
  assert.ok(patrol.some(enemy => enemy.role === 'breacher'));
  assert.equal(reconPatrols('recruit').filter(enemy => enemy.squadId === 'recon-patrol-1').length, 1);
});

test('a hostile squad selects the nearest eligible living operative as its shared target', () => {
  const squad = [{ x: 100, y: 100 }, { x: 140, y: 100 }];
  const players = [
    { id: 'dead', x: 105, y: 100, alive: false, closed: false },
    { id: 'disconnected', x: 105, y: 100, alive: true, closed: true },
    { id: 'outside-patrol', x: 110, y: 100, alive: true, closed: false },
    { id: 'nearby', x: 180, y: 100, alive: true, closed: false },
    { id: 'farther', x: 400, y: 100, alive: true, closed: false },
  ];

  assert.equal(
    chooseSquadTarget(squad, players, player => player.id !== 'outside-patrol').id,
    'nearby',
  );
  assert.equal(chooseSquadTarget(squad, players, () => false), null);
});

test('role formation keeps a leader on target and assigns distinct flanking and support positions', () => {
  const squad = [
    { x: 0, y: 0, role: 'leader' },
    { x: -20, y: -10, role: 'flanker', formationSlot: 1 },
    { x: -30, y: 20, role: 'support', formationSlot: 2 },
    { x: 10, y: 20, role: 'breacher', formationSlot: 3 },
  ];
  const target = { x: 300, y: 200 };
  const goals = squad.map(enemy => formationGoal(enemy, squad, target));

  assert.deepEqual(goals[0], target);
  assert.equal(new Set(goals.slice(1).map(goal => `${goal.x.toFixed(2)},${goal.y.toFixed(2)}`)).size, 3);
  assert.ok(goals.slice(1).every(goal => Number.isFinite(goal.x) && Number.isFinite(goal.y)));
  assert.ok(Math.hypot(goals[2].x - target.x, goals[2].y - target.y) > 160,
    'support holds a firing lane inside spitter range');
});

'use strict';

const { test } = require('node:test');
const assert = require('node:assert/strict');
const { buildArmoryModel } = require('../public/armory.mjs');

test('armory keeps crafting disabled until authoritative profile data arrives', () => {
  const model = buildArmoryModel(null);
  assert.equal(model.ready, false);
  assert.equal(model.scrap, 0);
  assert.equal(model.armor.disabled, true);
  assert.equal(model.rifle.disabled, true);
  assert.equal(model.safehouseUnlocked, false);
  assert.equal(model.missions.every(mission => !mission.complete), true);
});

test('armory reflects server salvage, installed equipment, and mission unlocks', () => {
  const model = buildArmoryModel({
    ready: true,
    inventory: { scrap: 100 },
    equipment: { armorPlating: true, rifleDamage: false },
    missionProgress: { completedMissions: ['raid', 'recon'], safehouseUnlocked: true },
  }, 'scout');

  assert.equal(model.scrap, 100);
  assert.equal(model.className, 'SCOUT');
  assert.equal(model.hp, 125);
  assert.equal(model.damage, '19');
  assert.equal(model.armor.status, 'INSTALLED · +25 MAX HP');
  assert.equal(model.armor.disabled, true);
  assert.equal(model.rifle.disabled, false);
  assert.deepEqual(model.missions.map(mission => mission.complete), [true, false, true]);
  assert.equal(model.safehouseUnlocked, true);
});

test('armory disables unaffordable server-priced blueprints', () => {
  const model = buildArmoryModel({
    ready: true,
    inventory: { scrap: 49 },
    equipment: { armorPlating: false, rifleDamage: false },
    missionProgress: { completedMissions: [], safehouseUnlocked: false },
  });

  assert.equal(model.armor.cost, 50);
  assert.equal(model.rifle.cost, 100);
  assert.equal(model.armor.disabled, true);
  assert.equal(model.rifle.disabled, true);
});

'use strict';

const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { createProgressionStore, scrapDrop, awardLoot, RIFLE_TUNING_COST } = require('../server/progression');

const profileFile = path.join(__dirname, `.progression-test-${process.pid}.json`);
const craftProfileFile = path.join(__dirname, `.craft-test-${process.pid}.json`);
const rifleProfileFile = path.join(__dirname, `.rifle-test-${process.pid}.json`);
const missionProfileFile = path.join(__dirname, `.mission-test-${process.pid}.json`);

test('enemy salvage is server-valued and inventory survives a store restart', () => {
  try {
    const first = createProgressionStore(profileFile);
    const { token, inventory } = first.attach();
    assert.match(token, /^[a-f0-9]{64}$/);
    assert.deepEqual(inventory, { scrap: 0 });

    const player = { profileToken: token };
    const earned = awardLoot(player, { kind: 'runner' }, first);
    assert.equal(earned.amount, 3);
    assert.deepEqual(earned.inventory, { scrap: 3 });
    assert.equal(scrapDrop({ kind: 'bloater' }), 8);
    assert.equal(scrapDrop({ kind: 'spitter' }), 5);
    assert.equal(scrapDrop({ kind: 'shambler' }), 2);
    assert.equal(scrapDrop({ boss: true, kind: 'warden' }), 100);

    const restarted = createProgressionStore(profileFile);
    assert.deepEqual(restarted.attach(token).inventory, { scrap: 3 });
    assert.deepEqual(awardLoot(player, { boss: true }, restarted).inventory, { scrap: 103 });
    assert.notEqual(first.attach('client-injected-inventory-token').token, 'client-injected-inventory-token');
  } finally {
    fs.rmSync(profileFile, { force: true });
    fs.rmSync(profileFile + '.tmp', { force: true });
  }
});

test('rifle tuning spends persistent salvage once and reloads as operative equipment', () => {
  try {
    const first = createProgressionStore(rifleProfileFile);
    const { token } = first.attach();
    first.grantScrap(token, RIFLE_TUNING_COST - 1);
    assert.deepEqual(first.craftRifleTuning(token), { success: false, reason: 'insufficient-scrap' });
    assert.equal(first.attach(token).inventory.scrap, RIFLE_TUNING_COST - 1);

    first.grantScrap(token, 1);
    const crafted = first.craftRifleTuning(token);
    assert.equal(crafted.success, true);
    assert.deepEqual(crafted.inventory, { scrap: 0 });
    assert.deepEqual(crafted.equipment, { armorPlating: false, rifleDamage: true });

    const restarted = createProgressionStore(rifleProfileFile);
    assert.deepEqual(restarted.attach(token).inventory, { scrap: 0 });
    assert.equal(restarted.attach(token).equipment.rifleDamage, true);
    assert.deepEqual(restarted.craftRifleTuning(token), { success: false, reason: 'already-crafted' });
    assert.equal(restarted.attach(token).inventory.scrap, 0);
  } finally {
    fs.rmSync(rifleProfileFile, { force: true });
    fs.rmSync(rifleProfileFile + '.tmp', { force: true });
  }
});

test('crafting persistent titanium plating spends salvage once and survives a restart', () => {
  try {
    const first = createProgressionStore(craftProfileFile);
    const { token } = first.attach();
    first.grantScrap(token, 60);

    const crafted = first.craftArmorPlating(token);
    assert.equal(crafted.success, true);
    assert.deepEqual(crafted.inventory, { scrap: 10 });
    assert.deepEqual(crafted.equipment, { armorPlating: true, rifleDamage: false });

    const restarted = createProgressionStore(craftProfileFile);
    assert.deepEqual(restarted.attach(token).inventory, { scrap: 10 });
    assert.deepEqual(restarted.attach(token).equipment, { armorPlating: true, rifleDamage: false });
    assert.deepEqual(restarted.craftArmorPlating(token), { success: false, reason: 'already-crafted' });
    assert.deepEqual(restarted.attach(token).inventory, { scrap: 10 });
  } finally {
    fs.rmSync(craftProfileFile, { force: true });
    fs.rmSync(craftProfileFile + '.tmp', { force: true });
  }
});

test('mission clears persist idempotently and recon extraction unlocks the safehouse', () => {
  try {
    const first = createProgressionStore(missionProfileFile);
    const { token, missionProgress } = first.attach();
    assert.deepEqual(missionProgress, {
      completedMissions: [],
      safehouseUnlocked: false,
      safehouse: null,
    });

    assert.deepEqual(first.completeMission(token, 'raid'), {
      completedMissions: ['raid'],
      safehouseUnlocked: false,
      safehouse: null,
    });
    const extracted = first.completeMission(token, 'recon');
    assert.deepEqual(extracted, {
      completedMissions: ['raid', 'recon'],
      safehouseUnlocked: true,
      safehouse: 'blackwater-safehouse',
    });
    assert.deepEqual(first.completeMission(token, 'recon'), extracted);

    const restarted = createProgressionStore(missionProfileFile);
    assert.deepEqual(restarted.attach(token).missionProgress, extracted);
    assert.throws(() => restarted.completeMission(token, 'not-a-mission'), /Unknown mission/);
  } finally {
    fs.rmSync(missionProfileFile, { force: true });
    fs.rmSync(missionProfileFile + '.tmp', { force: true });
  }
});

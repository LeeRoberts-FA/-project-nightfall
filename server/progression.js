'use strict';

const crypto = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');

const PROFILE_TOKEN = /^[a-f0-9]{64}$/;
const MAX_SCRAP = 2_147_483_647;
const ARMOR_PLATING_COST = 50;
const RIFLE_TUNING_COST = 100;
const MISSIONS = new Set(['raid', 'outbreak', 'recon']);

function missionProgress(profile) {
  const completedMissions = [...profile.completedMissions];
  const safehouseUnlocked = completedMissions.includes('recon');
  return {
    completedMissions,
    safehouseUnlocked,
    safehouse: safehouseUnlocked ? 'blackwater-safehouse' : null,
  };
}

function createProgressionStore(filePath) {
  let profiles = {};
  try {
    const saved = JSON.parse(fs.readFileSync(filePath, 'utf8'));
    if ([1, 2].includes(saved?.version) && saved.profiles && typeof saved.profiles === 'object') {
      profiles = Object.fromEntries(Object.entries(saved.profiles)
        .filter(([id, profile]) => /^[a-f0-9]{64}$/.test(id) && profile && Number.isSafeInteger(profile.scrap))
        .map(([id, profile]) => [id, {
          scrap: Math.max(0, Math.min(MAX_SCRAP, profile.scrap)),
          armorPlating: profile.armorPlating === true,
          rifleDamage: profile.rifleDamage === true,
          completedMissions: [...new Set(
            (Array.isArray(profile.completedMissions) ? profile.completedMissions : [])
              .filter(mission => MISSIONS.has(mission)),
          )],
        }]));
    }
  } catch (error) {
    if (error.code !== 'ENOENT') console.warn('Could not load progression profiles:', error.message);
  }

  function profileId(token) {
    return crypto.createHash('sha256').update(token).digest('hex');
  }

  function ensureProfile(token) {
    const id = profileId(token);
    if (!profiles[id]) profiles[id] = { scrap: 0, armorPlating: false, rifleDamage: false, completedMissions: [] };
    return profiles[id];
  }

  function persist() {
    const directory = path.dirname(filePath);
    fs.mkdirSync(directory, { recursive: true });
    const temporaryPath = filePath + '.tmp';
    try {
      fs.writeFileSync(temporaryPath, JSON.stringify({ version: 2, profiles }));
      fs.renameSync(temporaryPath, filePath);
    } finally {
      try { fs.rmSync(temporaryPath, { force: true }); } catch {}
    }
  }

  return {
    attach(candidate) {
      const token = typeof candidate === 'string' && PROFILE_TOKEN.test(candidate)
        ? candidate
        : crypto.randomBytes(32).toString('hex');
      const profile = ensureProfile(token);
      return {
        token,
        inventory: { scrap: profile.scrap },
        equipment: { armorPlating: profile.armorPlating, rifleDamage: profile.rifleDamage },
        missionProgress: missionProgress(profile),
      };
    },
    completeMission(token, mission) {
      if (typeof token !== 'string' || !PROFILE_TOKEN.test(token)) throw new TypeError('Invalid operative profile token');
      if (!MISSIONS.has(mission)) throw new RangeError('Unknown mission');
      const profile = ensureProfile(token);
      if (profile.completedMissions.includes(mission)) return missionProgress(profile);

      profile.completedMissions.push(mission);
      try {
        persist();
      } catch (error) {
        profile.completedMissions.pop();
        throw error;
      }
      return missionProgress(profile);
    },
    grantScrap(token, amount) {
      if (typeof token !== 'string' || !PROFILE_TOKEN.test(token)) throw new TypeError('Invalid operative profile token');
      if (!Number.isSafeInteger(amount) || amount < 0) throw new RangeError('Scrap reward must be a non-negative integer');
      const profile = ensureProfile(token);
      const previous = profile.scrap;
      profile.scrap = Math.min(MAX_SCRAP, previous + amount);
      try {
        persist();
      } catch (error) {
        profile.scrap = previous;
        throw error;
      }
      return { scrap: profile.scrap };
    },
    craftArmorPlating(token) {
      if (typeof token !== 'string' || !PROFILE_TOKEN.test(token)) throw new TypeError('Invalid operative profile token');
      const profile = ensureProfile(token);
      if (profile.armorPlating) return { success: false, reason: 'already-crafted' };
      if (profile.scrap < ARMOR_PLATING_COST) return { success: false, reason: 'insufficient-scrap' };

      const previousScrap = profile.scrap;
      profile.scrap -= ARMOR_PLATING_COST;
      profile.armorPlating = true;
      try {
        persist();
      } catch (error) {
        profile.scrap = previousScrap;
        profile.armorPlating = false;
        throw error;
      }
      return {
        success: true,
        inventory: { scrap: profile.scrap },
        equipment: { armorPlating: profile.armorPlating, rifleDamage: profile.rifleDamage },
      };
    },
    craftRifleTuning(token) {
      if (typeof token !== 'string' || !PROFILE_TOKEN.test(token)) throw new TypeError('Invalid operative profile token');
      const profile = ensureProfile(token);
      if (profile.rifleDamage) return { success: false, reason: 'already-crafted' };
      if (profile.scrap < RIFLE_TUNING_COST) return { success: false, reason: 'insufficient-scrap' };

      const previousScrap = profile.scrap;
      profile.scrap -= RIFLE_TUNING_COST;
      profile.rifleDamage = true;
      try {
        persist();
      } catch (error) {
        profile.scrap = previousScrap;
        profile.rifleDamage = false;
        throw error;
      }
      return {
        success: true,
        inventory: { scrap: profile.scrap },
        equipment: { armorPlating: profile.armorPlating, rifleDamage: profile.rifleDamage },
      };
    },
  };
}

function scrapDrop(enemy) {
  if (enemy?.boss) return 100;
  switch (enemy?.kind) {
    case 'bloater': return 8;
    case 'spitter': return 5;
    case 'runner': return 3;
    case 'drone': return 5;
    default: return 2;
  }
}

function awardLoot(player, enemy, store) {
  const amount = scrapDrop(enemy);
  player.inventory = store.grantScrap(player.profileToken, amount);
  return { type: 'loot', item: 'scrap', amount, inventory: player.inventory };
}

module.exports = { createProgressionStore, scrapDrop, awardLoot, ARMOR_PLATING_COST, RIFLE_TUNING_COST };

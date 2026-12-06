'use strict';

const OUTBREAK_WAVES = Object.freeze([
  Object.freeze({ enemies: Object.freeze({ shambler: 5 }), clearScrap: 5 }),
  Object.freeze({ enemies: Object.freeze({ shambler: 4, runner: 2 }), clearScrap: 8 }),
  Object.freeze({ enemies: Object.freeze({ shambler: 4, runner: 3, spitter: 2 }), clearScrap: 12 }),
  Object.freeze({ enemies: Object.freeze({ shambler: 5, runner: 4, spitter: 2 }), clearScrap: 16 }),
  Object.freeze({ enemies: Object.freeze({ shambler: 6, runner: 4, spitter: 3, bloater: 2 }), clearScrap: 22 }),
  Object.freeze({ boss: 'harvester', clearScrap: 50 }),
]);

function outbreakWave(wave, populationScale = 1) {
  const definition = OUTBREAK_WAVES[wave - 1];
  if (!definition) return null;
  if (definition.boss) return { boss: definition.boss, enemies: [definition.boss] };
  const enemies = [];
  for (const [kind, baseCount] of Object.entries(definition.enemies)) {
    const count = Math.ceil(baseCount * populationScale);
    for (let index = 0; index < count; index++) enemies.push(kind);
  }
  return { boss: null, enemies };
}

function waveClearScrap(wave) {
  return OUTBREAK_WAVES[wave - 1]?.clearScrap || 0;
}

module.exports = { OUTBREAK_WAVES, outbreakWave, waveClearScrap };

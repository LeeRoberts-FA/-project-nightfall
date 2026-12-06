export const CLASS_LOADOUTS = Object.freeze({
  assault: { name: 'ASSAULT', weapon: 'FR-7 BURST RIFLE', hp: 120, damage: 22, speed: 205 },
  medic: { name: 'MEDIC', weapon: 'M-12 SUPPORT CARBINE', hp: 115, damage: 16, speed: 200 },
  heavy: { name: 'HEAVY', weapon: 'BR-9 BATTLE RIFLE', hp: 165, damage: 27, speed: 155 },
  scout: { name: 'SCOUT', weapon: 'S-4 RECON RIFLE', hp: 100, damage: 19, speed: 260 },
});

const MISSIONS = [
  { id: 'raid', name: 'TITAN RAID' },
  { id: 'outbreak', name: 'BLACKWATER OUTBREAK' },
  { id: 'recon', name: 'BLACKWATER RECON' },
];

export function buildArmoryModel(profile, selectedClass = 'assault') {
  const ready = profile?.ready === true;
  const scrap = Number.isSafeInteger(profile?.inventory?.scrap)
    ? Math.max(0, profile.inventory.scrap)
    : 0;
  const equipment = profile?.equipment || {};
  const completed = new Set(profile?.missionProgress?.completedMissions || []);
  const loadout = CLASS_LOADOUTS[selectedClass] || CLASS_LOADOUTS.assault;
  const armorOwned = equipment.armorPlating === true;
  const rifleOwned = equipment.rifleDamage === true;

  return {
    ready,
    scrap,
    scrapLabel: ready ? `${scrap} SALVAGE` : 'SYNCING PROFILE',
    className: loadout.name,
    weapon: loadout.weapon,
    hp: loadout.hp + (armorOwned ? 25 : 0),
    damage: `${loadout.damage}${rifleOwned ? ' × 1.15' : ''}`,
    speed: loadout.speed,
    armor: {
      owned: armorOwned,
      cost: 50,
      disabled: !ready || armorOwned || scrap < 50,
      status: armorOwned ? 'INSTALLED · +25 MAX HP' : 'BLUEPRINT · +25 MAX HP',
    },
    rifle: {
      owned: rifleOwned,
      cost: 100,
      disabled: !ready || rifleOwned || scrap < 100,
      status: rifleOwned ? 'INSTALLED · +15% DAMAGE' : 'BLUEPRINT · +15% DAMAGE',
    },
    missions: MISSIONS.map(mission => ({
      ...mission,
      complete: completed.has(mission.id),
    })),
    safehouseUnlocked: profile?.missionProgress?.safehouseUnlocked === true,
  };
}

export function renderArmory(document, profile, selectedClass = 'assault') {
  const model = buildArmoryModel(profile, selectedClass);
  const text = (id, value) => {
    const element = document.getElementById(id);
    if (element) element.textContent = value;
  };
  const disabled = (id, value) => {
    const element = document.getElementById(id);
    if (element) element.disabled = value;
  };

  text('armoryStatus', model.ready ? 'PROFILE SYNCED · SAVED ON SERVER' : 'WAITING FOR SERVER PROFILE SYNC');
  text('armoryScrap', model.scrapLabel);
  text('armoryClass', model.className);
  text('armoryWeapon', model.weapon);
  text('armoryStats', `${model.hp} HP  /  ${model.damage} DAMAGE  /  ${model.speed} SPEED`);
  text('armoryArmorStatus', model.armor.status);
  text('armoryRifleStatus', model.rifle.status);
  text('armorySafehouse', model.safehouseUnlocked ? 'BLACKWATER SAFEHOUSE · UNLOCKED' : 'BLACKWATER SAFEHOUSE · LOCKED');
  disabled('armoryCraftArmor', model.armor.disabled);
  disabled('armoryCraftRifle', model.rifle.disabled);

  for (const mission of model.missions) {
    const element = document.getElementById(`armoryMission-${mission.id}`);
    if (element) {
      element.textContent = mission.complete ? 'CLEARED' : 'NOT CLEARED';
      element.classList.toggle('complete', mission.complete);
    }
  }
  return model;
}

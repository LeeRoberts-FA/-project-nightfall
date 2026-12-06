'use strict';

const { patrols, ...district } = require('./blackwater-district.json');
const surveyXp = 60;
const patrolCount = { recruit: 1, veteran: 2, nightmare: 3 };
const patrolRange = 390;

function reconPatrols(difficulty) {
  return patrols.flatMap((group, groupIndex) => group
    .slice(0, patrolCount[difficulty])
    .map((member, formationSlot) => ({
      ...member,
      squadId: `recon-patrol-${groupIndex + 1}`,
      squadLeader: formationSlot === 0,
      formationSlot,
      role: formationSlot === 0 ? 'leader'
        : member.kind === 'runner' ? 'flanker'
          : member.kind === 'spitter' ? 'support'
            : member.kind === 'bloater' ? 'breacher' : 'rifleman',
    })));
}

function activePatrol(home, enemy, target) {
  return Math.hypot(target.x - home.x, target.y - home.y) < patrolRange
    && Math.hypot(enemy.x - home.x, enemy.y - home.y) < patrolRange;
}

function followCompanion(companion, players, dt, size) {
  const operatives = [...players.values()].filter(player => player.alive && !player.closed);
  const leader = operatives.find(player => player.id === companion.leaderId);
  const target = leader || operatives.reduce((nearest, player) => {
    if (!nearest) return player;
    return Math.hypot(player.x - companion.x, player.y - companion.y)
      < Math.hypot(nearest.x - companion.x, nearest.y - companion.y) ? player : nearest;
  }, null);
  if (!target) return;

  const dx = target.x - companion.x;
  const dy = target.y - companion.y;
  const distance = Math.hypot(dx, dy);
  const step = Math.min(Math.max(0, distance - 72), 210 * Math.min(Math.max(dt, 0), 0.1));
  if (step === 0) return;
  companion.x = Math.min(size.width - 25, Math.max(25, companion.x + dx / distance * step));
  companion.y = Math.min(size.height - 25, Math.max(25, companion.y + dy / distance * step));
}

function atSite(player, site) {
  return Math.hypot(player.x - site.x, player.y - site.y) <= site.radius;
}

function advanceRecon(room, awardXp, report) {
  const active = [...room.players.values()].filter(player => player.alive && !player.closed);
  for (const site of district.sites) {
    if (room.surveyed.has(site.id) || !active.some(player => atSite(player, site))) continue;
    room.surveyed.add(site.id);
    for (const player of active) awardXp(player, surveyXp);
    const complete = room.surveyed.size === district.sites.length;
    report(room, complete ? 'SURVEY COMPLETE — REACH THE EVACUATION PAD' : `SURVEYED — ${site.name.toUpperCase()}`);
  }
  return room.surveyed.size === district.sites.length
    && active.some(player => atSite(player, district.extraction));
}

module.exports = { district, reconPatrols, activePatrol, followCompanion, advanceRecon };

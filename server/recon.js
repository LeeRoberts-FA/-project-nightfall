'use strict';

const { patrols, ...district } = require('./blackwater-district.json');
const surveyXp = 60;
const patrolCount = { recruit: 1, veteran: 2, nightmare: 3 };
const patrolRange = 390;

function reconPatrols(difficulty) {
  return patrols.flatMap(group => group.slice(0, patrolCount[difficulty]));
}

function activePatrol(home, enemy, target) {
  return Math.hypot(target.x - home.x, target.y - home.y) < patrolRange
    && Math.hypot(enemy.x - home.x, enemy.y - home.y) < patrolRange;
}

function atSite(player, site) {
  return Math.hypot(player.x - site.x, player.y - site.y) <= site.radius;
}

function advanceRecon(room, awardXp, report) {
  const active = [...room.players.values()].filter(player => player.alive && !player.closed);
  for (const site of district.sites) {
    if (room.surveyed.has(site.id) || !active.some(player => atSite(player, site))) continue;
    room.surveyed.add(site.id);
    for (const player of room.players.values()) awardXp(player, surveyXp);
    const complete = room.surveyed.size === district.sites.length;
    report(room, complete ? 'SURVEY COMPLETE — REACH THE EVACUATION PAD' : `SURVEYED — ${site.name.toUpperCase()}`);
  }
  return room.surveyed.size === district.sites.length
    && active.some(player => atSite(player, district.extraction));
}

module.exports = { district, reconPatrols, activePatrol, advanceRecon };

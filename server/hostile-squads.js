'use strict';

function chooseSquadTarget(squad, players, eligible = () => true) {
  const active = players.filter(player => player.alive && !player.closed && eligible(player));
  if (!active.length) return null;

  const center = squad.reduce((point, enemy) => ({
    x: point.x + enemy.x / squad.length,
    y: point.y + enemy.y / squad.length,
  }), { x: 0, y: 0 });

  return active.reduce((nearest, player) => {
    if (!nearest) return player;
    return Math.hypot(player.x - center.x, player.y - center.y)
      < Math.hypot(nearest.x - center.x, nearest.y - center.y) ? player : nearest;
  }, null);
}

function formationGoal(enemy, squad, target) {
  if (enemy.role === 'leader' || !target) return target || enemy;

  const center = squad.reduce((point, member) => ({
    x: point.x + member.x / squad.length,
    y: point.y + member.y / squad.length,
  }), { x: 0, y: 0 });
  const dx = target.x - center.x;
  const dy = target.y - center.y;
  const distance = Math.hypot(dx, dy) || 1;
  const forwardX = dx / distance;
  const forwardY = dy / distance;
  const back = enemy.role === 'support' ? 220 : enemy.role === 'breacher' ? -12 : 24;
  const side = enemy.role === 'flanker'
    ? (enemy.formationSlot % 2 === 0 ? 48 : -48)
    : enemy.role === 'support' ? -42
      : enemy.role === 'breacher' ? 30
        : ((enemy.formationSlot % 2 === 0 ? 1 : -1) * 24);

  return {
    x: target.x - forwardX * back - forwardY * side,
    y: target.y - forwardY * back + forwardX * side,
  };
}

module.exports = { chooseSquadTarget, formationGoal };

'use strict';

const TELEGRAPH_MS = Object.freeze({ 1: 900, 2: 800, 3: 700 });
const COOLDOWN_MS = Object.freeze({ 1: 2200, 2: 1800, 3: 1450 });

function createBossState(now = 0) {
  return {
    phase: 1,
    attack: 'radial-burst',
    telegraph: null,
    nextAttackAt: now,
    phaseChangedAt: now
  };
}

function bossPhase(hp, maxHp) {
  const ratio = maxHp > 0 ? hp / maxHp : 0;
  return ratio < 0.35 ? 3 : ratio < 0.7 ? 2 : 1;
}

function updateBossState(state, hp, maxHp, now, attackSpeed = 1) {
  const phase = bossPhase(hp, maxHp);
  if (phase !== state.phase) {
    state.phase = phase;
    state.telegraph = null;
    state.nextAttackAt = now + 500 / attackSpeed;
    state.phaseChangedAt = now;
    return { attack: false, phaseChanged: true };
  }

  if (state.telegraph) {
    if (now < state.telegraph.endsAt) return { attack: false, phaseChanged: false };
    state.telegraph = null;
    state.nextAttackAt = now + COOLDOWN_MS[phase] / attackSpeed;
    return { attack: true, phaseChanged: false };
  }

  if (now >= state.nextAttackAt) {
    state.telegraph = {
      attack: state.attack,
      startedAt: now,
      endsAt: now + TELEGRAPH_MS[phase]
    };
  }
  return { attack: false, phaseChanged: false };
}

function bossSnapshot(state, now) {
  return {
    phase: state.phase,
    attack: state.attack,
    telegraph: state.telegraph && {
      attack: state.telegraph.attack,
      startedAt: state.telegraph.startedAt,
      endsAt: state.telegraph.endsAt,
      remainingMs: Math.max(0, state.telegraph.endsAt - now)
    },
    cooldownMs: state.telegraph ? 0 : Math.max(0, state.nextAttackAt - now),
    phaseChangedAt: state.phaseChangedAt
  };
}

module.exports = { createBossState, bossPhase, updateBossState, bossSnapshot };

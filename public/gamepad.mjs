const deadzone = .18;
const actions = {ability:0, reload:2, rotateLeft:4, rotateRight:5};
const fireTrigger = 7;
const calmInput = [0,0];

function stick(x = 0, y = 0) {
  const magnitude = Math.hypot(x,y);
  if (magnitude <= deadzone) return calmInput;
  const scale = (Math.min(magnitude,1) - deadzone) / ((1 - deadzone) * magnitude);
  return [x * scale,y * scale];
}

export function createGamepadInput(getGamepads) {
  let selected = null;
  let previous = new Set();
  let ready = false;

  return function readGamepad(active) {
    let pads;
    if (active) {
      try { pads = getGamepads(); } catch { /* Browser input permission may be disabled. */ }
    }
    const connected = Array.from(pads || []).filter(pad => pad?.connected && pad.mapping === 'standard');
    const pad = connected.find(candidate => candidate.index === selected) || connected[0];
    if (!pad || pad.index !== selected) {
      selected = pad?.index ?? null;
      previous.clear();
      ready = false;
    }
    if (!pad) return null;

    const movement = stick(pad.axes[0],pad.axes[1]);
    const aim = stick(pad.axes[2],pad.axes[3]);
    const pressed = new Set();
    for (const index of [...Object.values(actions),fireTrigger]) {
      const button = pad.buttons[index];
      if (button?.pressed || button?.value > .5) pressed.add(index);
    }
    if (!ready) {
      ready = movement === calmInput && aim === calmInput && pressed.size === 0;
      return null;
    }
    const edge = index => pressed.has(index) && !previous.has(index);
    const state = {
      movement, aim, fire:pressed.has(fireTrigger),
      ability:edge(actions.ability), reload:edge(actions.reload),
      rotate:Number(edge(actions.rotateRight)) - Number(edge(actions.rotateLeft))
    };
    previous = pressed;
    return state;
  };
}

export const RECON_INTERIOR = Object.freeze({
  center: Object.freeze({ x: 61, z: 10.5 }),
  width: 12,
  depth: 8,
  wallHeight: 4.2,
  doorway: Object.freeze({ width: 3.4, height: 3.15, side: 'front' }),
  navigation: Object.freeze([
    Object.freeze({ x: 0, z: 5.7, label: 'ENTRANCE' }),
    Object.freeze({ x: 0, z: 3.6, label: 'ENTER' }),
    Object.freeze({ x: 0, z: 0.8, label: 'CACHE' }),
    Object.freeze({ x: 2.8, z: -1.6, label: 'CACHE' }),
  ]),
  cover: Object.freeze([
    Object.freeze({ x: -3.8, z: 0.1, width: 1.5, depth: 1.2 }),
    Object.freeze({ x: 3.8, z: 2.3, width: 1.4, depth: 0.9 }),
  ]),
  loot: Object.freeze({ x: 2.8, z: -1.6, label: 'SUPPLY CACHE' }),
});

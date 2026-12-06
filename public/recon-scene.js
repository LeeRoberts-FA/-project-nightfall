import * as THREE from '/three.module.js';
import { RECON_INTERIOR } from '/recon-interior-layout.mjs';

const hazard = 0xdfb266;
const metal = 0x4b5854;
const frame = 0x38413c;

function buildReconInterior(view, scenery) {
  const layout = RECON_INTERIOR;
  const { x: centerX, z: centerZ } = layout.center;
  const halfWidth = layout.width / 2;
  const halfDepth = layout.depth / 2;
  const frontZ = centerZ + halfDepth;
  const rearZ = centerZ - halfDepth;
  const wallThickness = .28;
  const wallColor = 0x53594e;
  const wall = (x, z, width, depth) => {
    const piece = view.mesh(scenery, 'box', wallColor, [x, layout.wallHeight / 2, z],
      [width, layout.wallHeight, depth]);
    piece.material = view.pbr.concrete;
    return piece;
  };
  const floor = view.mesh(scenery, 'box', 0x373c35,
    [centerX, .07, centerZ], [layout.width, .14, layout.depth]);
  floor.material = view.pbr.concrete;

  wall(centerX - halfWidth, centerZ, wallThickness, layout.depth);
  wall(centerX + halfWidth, centerZ, wallThickness, layout.depth);
  wall(centerX, rearZ, layout.width, wallThickness);
  const jambWidth = (layout.width - layout.doorway.width) / 2;
  for (const side of [-1, 1]) {
    wall(centerX + side * (layout.doorway.width / 2 + jambWidth / 2),
      frontZ, jambWidth, wallThickness);
    view.mesh(scenery, 'box', hazard,
      [centerX + side * layout.doorway.width / 2, layout.doorway.height / 2, frontZ],
      [.11, layout.doorway.height, .4]);
  }
  view.mesh(scenery, 'box', frame,
    [centerX, layout.doorway.height + (layout.wallHeight - layout.doorway.height) / 2, frontZ],
    [layout.doorway.width, layout.wallHeight - layout.doorway.height, wallThickness]);
  view.mesh(scenery, 'box', hazard, [centerX, .13, frontZ + .32],
    [layout.doorway.width - .18, .04, .2]);

  for (const [x, z, width, depth] of [
    [centerX, frontZ, layout.width, .24],
    [centerX, rearZ, layout.width, .24],
    [centerX - halfWidth, centerZ, .24, layout.depth],
    [centerX + halfWidth, centerZ, .24, layout.depth],
  ]) {
    view.mesh(scenery, 'box', frame, [x, layout.wallHeight + .05, z], [width, .16, depth]);
  }

  for (const obstacle of layout.cover) {
    const x = centerX + obstacle.x;
    const z = centerZ + obstacle.z;
    for (let row = 0; row < 2; row++) {
      const crate = view.mesh(scenery, 'box', row ? 0x5a594b : 0x665d49,
        [x, .48 + row * .72, z], [obstacle.width, .92, obstacle.depth]);
      crate.material = view.pbr.concrete;
      view.mesh(scenery, 'box', hazard,
        [x, .86 + row * .72, z + obstacle.depth / 2 + .01],
        [obstacle.width * .72, .07, .035]);
    }
  }

  const lootX = centerX + layout.loot.x;
  const lootZ = centerZ + layout.loot.z;
  const cache = view.mesh(scenery, 'box', 0x485746, [lootX, .52, lootZ], [1.35, 1, 1.05]);
  cache.material = view.pbr.concrete;
  view.mesh(scenery, 'box', hazard, [lootX, 1.04, lootZ], [1.42, .08, 1.12]);
  for (const offset of [-.42, .42]) {
    view.mesh(scenery, 'box', frame, [lootX + offset, .54, lootZ + .54], [.08, .9, .06]);
  }
  const lootBeacon = view.mesh(scenery, 'cyl', 0x91caa0,
    [lootX, 1.72, lootZ], [.24, .12, .24]);
  lootBeacon.material = new THREE.MeshBasicMaterial({ color: 0x9be2ab });
  const lootLabel = view.sign(layout.loot.label, 3.1, .48, '#dbebc5', '#17251d');
  lootLabel.position.set(lootX, 2.55, lootZ);
  scenery.add(lootLabel);

  const entranceSign = view.sign('SUPPLY CACHE  ·  ENTER', 5.3, .64, '#efd093', '#17231f');
  entranceSign.position.set(centerX, layout.wallHeight - .38, frontZ + .3);
  scenery.add(entranceSign);
  for (let i = 0; i < layout.navigation.length; i++) {
    const point = layout.navigation[i];
    const x = centerX + point.x;
    const z = centerZ + point.z;
    if (i === 0) {
      view.mesh(scenery, 'box', hazard, [x, .17, z], [.54, .035, .14]);
    }
    if (i === layout.navigation.length - 1) continue;
    const next = layout.navigation[i + 1];
    const dx = next.x - point.x;
    const dz = next.z - point.z;
    const heading = Math.atan2(dx, dz);
    const length = Math.hypot(dx, dz);
    const path = view.mesh(scenery, 'box', 0x9ac79e,
      [centerX + (point.x + next.x) / 2, .15, centerZ + (point.z + next.z) / 2],
      [.11, .025, length]);
    path.rotation.y = heading;
    const arrowZ = centerZ + next.z;
    for (const side of [-1, 1]) {
      const arrow = view.mesh(scenery, 'box', 0x9ac79e,
        [centerX + next.x, .17, arrowZ], [.09, .03, .48]);
      arrow.rotation.y = heading + side * .7;
    }
  }
  const cacheSign = view.sign('CACHE  ·  8m', 3.2, .5);
  cacheSign.position.set(centerX + 3.5, 2.65, rearZ + .25);
  scenery.add(cacheSign);
}

export function buildReconScene(view, district) {
  const world = new THREE.Group();
  const scenery = new THREE.Group();
  world.add(scenery);
  const mesh = (kind, color, position, scale) => view.mesh(scenery, kind, color, position, scale);
  const box = (color, position, scale) => mesh('box', color, position, scale);
  function sign(text, x, y, z, width) {
    const label = view.sign(text, width, .6);
    label.position.set(x,y,z);
    scenery.add(label);
  }

  const [streetEnd] = view.world(district.districts[1].fromX, 0);
  const [yardEnd,,yardEdge] = view.world(district.size.width, district.size.height);
  const yardWidth = yardEnd - streetEnd;
  const ground = new THREE.Mesh(new THREE.PlaneGeometry(yardWidth + 3, yardEdge * 2 + 14), view.pbr.asphalt);
  ground.position.set(streetEnd + yardWidth / 2, .025, 0);
  ground.rotation.x = -Math.PI / 2;
  ground.receiveShadow = true;
  scenery.add(ground);

  buildReconInterior(view, scenery);

  for (const side of [-1, 1]) {
    const z = side * (yardEdge + 4);
    for (let x = streetEnd + 5; x < yardEnd; x += 10) {
      const warehouse = box(metal,[x,3.2,z],[9.8,6.4,5.5]);
      warehouse.material = view.pbr.bricks;
      box(frame,[x,6.5,z],[10.1,.25,5.9]);
      for (const offset of [-3, 0, 3]) {
        box(0x171f1d,[x + offset,3.9,z - side * 2.76],[1.8,.88,.08]);
      }
    }
  }
  view.buildPerimeterWall(scenery, yardEnd + .2);

  const trackCenter = -12;
  box(0x58504b,[streetEnd + yardWidth / 2,.08,trackCenter],[yardWidth,.1,3.5]);
  for (const z of [trackCenter - .76, trackCenter + .76]) {
    box(0x918779,[streetEnd + yardWidth / 2,.22,z],[yardWidth,.13,.13]);
  }
  for (let x = streetEnd + .7; x < yardEnd; x += 1.4) {
    box(0x453d33,[x,.15,trackCenter],[.2,.11,2.3]);
  }

  const checkpoint = district.sites.find(site => site.id === 'triage');
  const [triage,,triageZ] = view.world(checkpoint.x,checkpoint.y);
  for (const offset of [-3.8, 3.8]) {
    box(metal,[triage + offset,1.6,triageZ - 2.5],[.21,3.2,.21]);
    box(hazard,[triage + offset,.55,triageZ - 2.5],[.32,.18,.32]);
  }
  box(frame,[triage,3.3,triageZ - 2.5],[8,.28,.45]);
  sign('TRIAGE CHECKPOINT',triage,3.13,triageZ - 2.2,5.4);

  const pump = district.sites.find(site => site.id === 'pump');
  const [pumpX,,pumpZ] = view.world(pump.x,pump.y);
  for (const x of [pumpX - 3.4, pumpX + 3.4]) {
    for (const z of [pumpZ - 2.9, pumpZ + 2.9]) box(metal,[x,1.65,z],[.24,3.3,.24]);
  }
  const canopy = box(0x323b30,[pumpX,3.3,pumpZ],[7.5,.27,6.1]);
  canopy.material = view.pbr.concrete;
  box(frame,[pumpX,3.54,pumpZ - 1.9],[6.6,.32,1.25]);
  box(hazard,[pumpX-.95,3.16,pumpZ + 1.9],[1.6,.04,.15]);
  box(hazard,[pumpX+.95,3.16,pumpZ + 1.9],[1.6,.04,.15]);
  for (const x of [pumpX - 4.5,pumpX + 4.5]) {
    mesh('cyl',0x647369,[x,1.05,pumpZ - 1.7],[1.45,2.1,1.45]);
    mesh('cyl',hazard,[x,1.85,pumpZ - 1.7],[1.5,.12,1.5]);
    mesh('cyl',0x6f5041,[x,2.3,pumpZ - 1.7],[.36,.48,.36]);
  }
  mesh('cyl',0x6f5041,[pumpX,2.53,pumpZ - 1.7],[.36,9,.36]).rotation.z=Math.PI/2;
  sign('FLOOD PUMP STATION',pumpX,3.08,pumpZ + 3.1,5.8);

  const relay = district.sites.find(site => site.id === 'relay');
  const [relayX,,relayZ] = view.world(relay.x,relay.y);
  for (const x of [relayX - 2.2,relayX + 2.2]) {
    box(metal,[x,2.45,relayZ - 2.6],[.28,4.9,.28]);
    box(hazard,[x,4.55,relayZ - 2.6],[.33,.2,.33]);
  }
  box(frame,[relayX,4.9,relayZ - 2.6],[4.85,.38,.65]);
  box(metal,[relayX,5.78,relayZ - 2.6],[.14,1.6,.14]);
  for (const x of [relayX - 1.1,relayX + 1.1]) {
    box(0x19211c,[x,4.45,relayZ - 2.39],[.58,.8,.35]);
    mesh('cyl',0xb44f36,[x,4.45,relayZ - 2.18],[.27,.08,.27]).rotation.x = Math.PI / 2;
  }
  sign('RAIL SIGNAL TOWER',relayX,3.66,relayZ - 2.21,4.2);

  const [evacX,,evacZ] = view.world(district.extraction.x,district.extraction.y);
  const pad = mesh('cyl',metal,[evacX,.07,evacZ],[8.3,.11,8.3]);
  pad.material = view.pbr.concrete;
  for (const x of [evacX - .7,evacX + .7]) box(0xe2c18b,[x,.14,evacZ],[.25,.025,2]);
  box(0xe2c18b,[evacX,.14,evacZ],[1.65,.025,.25]);
  sign('EVACUATION PAD',evacX,1.05,evacZ - 3.8,4.5);
  view.batchArchitecture(scenery);

  const markers = new Map();
  for (const site of [...district.sites,district.extraction]) {
    const [x,,z] = view.world(site.x,site.y);
    const [edge] = view.world(site.x + site.radius,site.y);
    const radius = edge - x;
    const ring = new THREE.Mesh(new THREE.RingGeometry(radius - .11,radius,40),
      new THREE.MeshBasicMaterial({color:hazard,transparent:true,opacity:.85,depthWrite:false}));
    ring.rotation.x = -Math.PI / 2;
    ring.position.set(x,.17,z);
    world.add(ring);
    markers.set(site.id,ring);
  }
  return {world,markers};
}

export function updateReconMarkers(markers, district, surveyed) {
  const complete = surveyed.length === district.sites.length;
  for (const site of district.sites) {
    const ring = markers.get(site.id);
    const found = surveyed.includes(site.id);
    ring.material.color.setHex(found?0x8ab28e:hazard);
    ring.material.opacity = found?.42:.85;
  }
  const evac = markers.get(district.extraction.id);
  evac.material.color.setHex(complete?0x96d7c0:0x8f9793);
  evac.material.opacity = complete?.9:.3;
}

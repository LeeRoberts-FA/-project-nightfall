const MOBILE_PROFILE = Object.freeze({
  name: 'mobile',
  maxPixelRatio: 1.25,
  antialias: false,
  shadows: false,
  shadowMapSize: 0,
  maxAnisotropy: 2,
  rainParticles: 240,
  bulletPoolSize: 60
});

const DESKTOP_PROFILE = Object.freeze({
  name: 'desktop',
  maxPixelRatio: 1.5,
  antialias: true,
  shadows: true,
  shadowMapSize: 1024,
  maxAnisotropy: 4,
  rainParticles: 600,
  bulletPoolSize: 100
});

export function selectPerformanceProfile({coarsePointer, width, height}) {
  return coarsePointer && Math.min(width, height) < 900 ? MOBILE_PROFILE : DESKTOP_PROFILE;
}

export const PERFORMANCE_PROFILES = Object.freeze({
  mobile: MOBILE_PROFILE,
  desktop: DESKTOP_PROFILE
});

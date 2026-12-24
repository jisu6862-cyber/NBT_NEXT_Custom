// SPDX-License-Identifier: GPL-3.0-only
// the engine control unit values nbt_boost reads, kept in the plugin's dids file; the defaults are the N55's MEVD17.2
const { InstallError } = require('#nbt/errors');

const DIDS = 'dids';
const FIELDS = [
  { key: 'ecu', label: 'Control unit address', value: '12', max: 0xFF,
    tip: 'Diagnostic address of the engine control unit, in hex. 12 for BMW petrol and diesel engines.' },
  { key: 'live', label: 'Boost pressure DID', value: '4205', max: 0xFFFF,
    tip: 'DID with the absolute pressure before the throttle (boost pressure), in hex.' },
  { key: 'liveScale', label: 'Boost hPa per unit', value: '0.078125',
    tip: 'What one raw unit of the boost DID is worth in hPa (mbar). The reply must be two bytes.' },
  { key: 'ambient', label: 'Ambient pressure DID', value: '4201', max: 0xFFFF,
    tip: 'DID with the outside air pressure, in hex. Boost is the boost pressure minus this one.' },
  { key: 'ambientScale', label: 'Ambient hPa per unit', value: '0.0390625',
    tip: 'What one raw unit of the ambient DID is worth in hPa (mbar). The reply must be two bytes.' },
];
const DEFAULTS = Object.fromEntries(FIELDS.map(({ key, value }) => [key, value]));

function id(text, max) {
  return /^[0-9a-fA-F]{1,4}$/.test(text) && Number.parseInt(text, 16) > 0 && Number.parseInt(text, 16) <= max;
}

function scale(text) {
  const match = /^(\d{1,3})(?:\.(\d{1,7}))?$/.exec(text);
  const value = match && Number(match[1]) + Number('0.' + (match[2] ?? '0'));
  return Boolean(match) && value > 0 && value <= 100;
}

// the same rules nbt_boost applies, so a line the reader would refuse is never written
function profileLine(values = DEFAULTS) {
  const v = Object.fromEntries(FIELDS.map(({ key }) => [key, String(values[key] ?? '').trim()]));
  for (const field of FIELDS) {
    if (!(field.max ? id(v[field.key], field.max) : scale(v[field.key]))) {
      throw new InstallError(field.label + ' is not valid: ' + (v[field.key] || 'empty'));
    }
  }
  if (Number.parseInt(v.live, 16) === Number.parseInt(v.ambient, 16)) {
    throw new InstallError('The boost and ambient pressure DIDs must differ.');
  }
  return [v.ecu, v.live, v.liveScale, v.ambient, v.ambientScale].join(' ') + '\n';
}

function parseProfile(text) {
  const parts = text?.trim().split(/\s+/);
  if (parts?.length !== FIELDS.length) return null;
  const values = Object.fromEntries(FIELDS.map(({ key }, index) => [key, parts[index]]));
  try {
    profileLine(values);
    return values;
  } catch {
    return null;
  }
}

module.exports = { DEFAULTS, DIDS, FIELDS, parseProfile, profileLine };

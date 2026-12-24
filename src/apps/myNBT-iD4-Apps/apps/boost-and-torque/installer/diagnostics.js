// SPDX-License-Identifier: GPL-3.0-only
const fs = require('node:fs/promises');
const { join, posix } = require('node:path');
const { InstallError } = require('#nbt/errors');
const { FLAGS, LOG, MANIFEST, READER, READER_LOG, RECORDS, SPEED, managedPath } = require('./paths');

const SPEED_NAMES = ['slow', 'normal', 'fast'];
const READER_EXITS = new Map([
  [0, 'completed'],
  [2, 'invalid arguments'],
  [3, 'MOST startup, link or send failure'],
  [4, 'diagnostic tunnel 06F0 is not in the MOST registry'],
  [5, 'timeout, refusal or implausible pressure'],
  [6, 'local error: another reader is running, or a RAM file failed'],
]);

function describeSpeed(level) {
  return 'speed = ' + level + ' (' + SPEED_NAMES[level - 1] + ')';
}

async function setSpeed(nbt, value, log = console.log) {
  const level = ['1', '2', '3'].includes(String(value)) ? Number(value) : SPEED_NAMES.indexOf(value) + 1;
  if (!level) throw new InstallError('Choose a speed of slow, normal or fast');
  if (!await nbt.directoryExists()) throw new InstallError('Install BoostAndTorque before setting its speed');
  await nbt.validateFiles();
  await nbt.write(SPEED, Buffer.from(level + '\n'));
  log(describeSpeed(level));
  return level;
}

async function status(nbt, log = console.log) {
  for (const path of RECORDS) log(posix.basename(path) + ' = ' + (await nbt.readRecord(path) || 'absent'));
  const installed = await nbt.directoryExists();
  const flags = {};
  for (const name of FLAGS) {
    flags[name] = installed && await nbt.exists(managedPath(name));
    log(name + ' = ' + (flags[name] ? 'present' : 'absent'));
  }
  // without its manifest iDrive does not load the page: an install or uninstall that was cut short (Incomplete)
  if (installed && !await nbt.exists(managedPath(MANIFEST), '-f')) flags.armed = false;
  const setting = installed ? (await nbt.readSpeed())?.toString('latin1') : null;
  const speed = ['1\n', '2\n', '3\n'].includes(setting) ? Number(setting) : 2;
  log(describeSpeed(speed));
  const dids = installed ? await nbt.readProfile() : null;
  if (installed) log('dids = ' + (dids ? Object.values(dids).join(' ') : 'absent or not valid'));
  const data = await nbt.readLog();
  let proven = false;
  if (data === null) log('Boost and torque log unavailable.');
  else {
    const lines = data.toString('utf8').split(/\r\n|[\n\r\v\f\x1c-\x1e\x85\u2028\u2029]/);
    if (lines.at(-1) === '') lines.pop();
    const transition = lines.findLast(line => /load: attempt recorded|proof: attempt removed|proof: unlink failed/.test(line));
    // pages before the proven marker told it in their log only
    proven = Boolean(flags.armed && (flags.proven || transition?.includes('proof: attempt removed')));
    log(lines.slice(-20).join('\n'));
  }
  return { installed, flags, speed, proven, dids };
}

async function saveLogs(nbt, output, log = console.log) {
  const data = await nbt.readLog();
  if (data === null) throw new InstallError('Boost and torque log unavailable');
  await fs.mkdir(output, { recursive: true });
  const target = join(output, posix.basename(LOG));
  await fs.writeFile(target, data);
  log('Saved ' + target);
  const reader = await nbt.readLog(READER_LOG);
  if (reader !== null) {
    const target = join(output, posix.basename(READER_LOG));
    await fs.writeFile(target, reader);
    log('Saved ' + target);
  }
}

async function runReader(nbt, output, seconds, log = console.log) {
  if (!await nbt.directoryExists() || !await nbt.exists(managedPath(READER), '-f')) {
    throw new InstallError('Install BoostAndTorque before running the boost reader');
  }
  await nbt.validateFiles();
  const { code, stdout } = await nbt.runReader(seconds);
  const result = 'exit ' + code + ': ' + (READER_EXITS.get(code) ?? 'unknown');
  const now = new Date();
  const time = [now.getHours(), now.getMinutes(), now.getSeconds()].map(value => String(value).padStart(2, '0')).join('');
  const mode = seconds == null ? 'once' : 'run';
  await fs.mkdir(output, { recursive: true });
  const target = join(output, 'nbt-boost-' + mode + '-' + time + '.txt');
  await fs.writeFile(target, Buffer.concat([stdout, Buffer.from('\n' + result + '\n')]));
  log(stdout.toString('utf8').trimEnd());
  log(result);
  log('Saved ' + target);
  return code;
}

module.exports = { status, setSpeed, saveLogs, runReader };

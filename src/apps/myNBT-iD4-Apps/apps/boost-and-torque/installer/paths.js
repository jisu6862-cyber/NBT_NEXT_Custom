// SPDX-License-Identifier: GPL-3.0-only
const { pagePaths } = require('#nbt/page-paths');
const SPEED = 'speed';
const { DIDS } = require('./dids');
const READER = 'nbt_boost';
const page = pagePaths('BoostAndTorque', '/fs/ram3/boost-and-torque-page.log', {
  settings: [SPEED, DIDS], programs: [READER],
});
const PROOFS = ['proven', 'proven.tmp', 'drawing', 'drawing.tmp', 'displayed'];
page.FLAGS.push('proven');
page.MANAGED.push(...PROOFS);
const { managedPath } = page;
const STOP = '/fs/ram3/boost-and-torque-stop';
const READER_LOG = '/fs/ram3/boost-and-torque-reader.log';
const READER_RUN = '/fs/ram3/nbt_boost';
const READER_SECONDS = [60, 120, 300, 600];
const RECORDS = ['/fs/ram3/boost-and-torque-boost', '/fs/ram3/boost-and-torque-want'];

function readerCommand(seconds) {
  const args = seconds == null ? '--once --verbose' : '--seconds ' + seconds;
  return "cp '" + managedPath(READER) + "' '" + READER_RUN + "' && chmod 700 '" + READER_RUN +
    "' && LD_LIBRARY_PATH=/opt/sys/lib:/lib:/usr/lib '" + READER_RUN + "' " + args + ' 2>&1';
}

module.exports = { ...page, PROOFS, STOP, READER, READER_LOG, READER_RUN, READER_SECONDS, RECORDS, SPEED, readerCommand };

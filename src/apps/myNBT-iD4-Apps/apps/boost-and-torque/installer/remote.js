// SPDX-License-Identifier: GPL-3.0-only
const { PageRemote } = require('#nbt/page-remote');
const paths = require('./paths');
const { READER_RUN, SPEED, managedPath, readerCommand } = paths;
const allowed = require('./whitelist');
const { DIDS, parseProfile, profileLine } = require('./dids');

class BoostAndTorqueNbt extends PageRemote {
  constructor(transport) {
    super(transport, paths, allowed);
  }

  async remove(name) {
    // both replacement and removal start by disarming the page
    if (name === 'armed' && !await this.exists(paths.STOP, '-d')) await this.run("mkdir '" + paths.STOP + "'");
    return super.remove(name);
  }

  async resetProofs() {
    for (const name of paths.PROOFS) await this.remove(name);
  }

  clearRuntime(options) {
    return this.run("rm -f '" + READER_RUN + "'", options);
  }

  async resetSettings() {
    for (const name of [SPEED, SPEED + '.tmp']) await this.remove(name);
  }

  // the control unit values for nbt_boost, checked before the install changes anything
  prepareSettings(settings) {
    return { dids: Buffer.from(profileLine(settings?.dids)) };
  }

  // written before the page is armed
  writeSettings(prepared) {
    return this.write(DIDS, prepared.dids);
  }

  async readProfile() {
    const path = managedPath(DIDS);
    if (await this.exists(path, '-L') || !await this.exists(path, '-f')) return null;
    return parseProfile((await this.readLog(path))?.toString('latin1'));
  }

  async readRecord(path) {
    const data = await this.readLog(path);
    return data?.toString('latin1').replace(/[\x80-\xff]/g, '\ufffd').trim() ?? null;
  }

  runReader(seconds) {
    return this.run(readerCommand(seconds), { timeout: seconds == null ? 60 : seconds + 60, check: false });
  }

  async readSpeed() {
    const path = managedPath(SPEED);
    if (await this.exists(path, '-L') || !await this.exists(path, '-f')) return null;
    return this.readLog(path);
  }
}

module.exports = { BoostAndTorqueNbt };

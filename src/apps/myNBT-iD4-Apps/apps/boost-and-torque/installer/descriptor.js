// SPDX-License-Identifier: GPL-3.0-only
const { BoostAndTorqueNbt } = require('./remote');
const { loadPayload } = require('./payload');
const operations = require('./install');
const diagnostics = require('./diagnostics');
const { FILES } = require('./paths');
const { FIELDS } = require('./dids');

module.exports = {
  fileCount: FILES.length + 1,
  settingsFields: FIELDS,
  remote: transport => new BoostAndTorqueNbt(transport),
  loadPayload,
  ...operations,
  ...diagnostics,
};

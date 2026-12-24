// SPDX-License-Identifier: GPL-3.0-only
// what makes a file the G-Force's own
const { sportIdentity } = require('#nbt/sport-identity');
const paths = require('./paths');

const page = ['<pluginApps>', 'text="G-Force"', '<imageIdModel id="200" imageId="55000"',
  '<image id="300" model="200">', '</pluginApps>'];
const ranges = () => [[55000, 55212]];

const label = 'a G-Force';
const validateIdentity = sportIdentity(paths, { label, etch: '224', page, menu: 'G-Force', ranges });

module.exports = { validateIdentity };

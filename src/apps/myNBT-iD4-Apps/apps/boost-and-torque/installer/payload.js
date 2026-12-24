// SPDX-License-Identifier: GPL-3.0-only
const { loadPayload } = require('#nbt/page-payload');
const paths = require('./paths');

module.exports = { loadPayload: loadPayload.bind(null, paths) };

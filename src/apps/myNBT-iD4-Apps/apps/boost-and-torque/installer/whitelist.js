// SPDX-License-Identifier: GPL-3.0-only
const { pageCommands } = require('#nbt/page-commands');
const paths = require('./paths');
const { READER_LOG, READER_RUN, READER_SECONDS, RECORDS, SPEED, managedPath, readerCommand } = paths;
const { DIDS } = require('./dids');

const commands = pageCommands(paths);
for (const verb of ['test -d', 'mkdir']) commands.add(verb + " '" + paths.STOP + "'");
for (const path of [READER_LOG, managedPath(SPEED), managedPath(DIDS), ...RECORDS]) {
  commands.add("cat '" + path + "'");
}
commands.add("rm -f '" + READER_RUN + "'");
commands.add(readerCommand());
for (const seconds of READER_SECONDS) commands.add(readerCommand(seconds));

module.exports = command => commands.has(command);

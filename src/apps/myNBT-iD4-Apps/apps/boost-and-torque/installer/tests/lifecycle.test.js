// SPDX-License-Identifier: GPL-3.0-only
// verify the stop barrier and display proof reset across payload changes
const assert = require('node:assert/strict');
const fs = require('node:fs/promises');
const { tmpdir } = require('node:os');
const { join } = require('node:path');
const { test } = require('node:test');
const { BoostAndTorqueNbt } = require('#boost/remote');
const { STOP, PROOFS, managedPath } = require('#boost/paths');
const app = require('#boost/descriptor');
const { FakeHeadUnit } = require('#tools/fake-head-unit');
const { fakePayload } = require('#tools/fake-payload');

test('disarm requires the RAM stop marker and replacement clears first display proofs', async t => {
  const root = await fs.mkdtemp(join(tmpdir(), 'boost-install-'));
  t.after(() => fs.rm(root, { force: true, recursive: true }));
  const fake = new FakeHeadUnit(join(root, 'unit'));
  const nbt = new BoostAndTorqueNbt(fake);
  await fake.seed();
  await fakePayload(join(root, 'payload'));
  const { providers, files } = await app.loadPayload(join(root, 'payload'), true);
  const install = () => app.install(nbt, providers, files, () => {});
  const stop = fake.path(STOP);
  const file = name => fake.path(managedPath(name));
  const disarm = "rm -f '" + managedPath('armed') + "'";
  fake.beforeCommand = async command => {
    if (command === disarm) assert.ok((await fs.stat(stop)).isDirectory());
  };
  await install();
  await fs.rmdir(stop);
  for (const name of PROOFS) await fs.writeFile(file(name), '1');
  await fs.writeFile(stop, 'blocked');
  await assert.rejects(install, /mkdir/);
  assert.equal(await fs.readFile(file('armed'), 'utf8'), '1\n');
  await fs.unlink(stop);
  await install();
  for (const name of PROOFS) await assert.rejects(fs.stat(file(name)), { code: 'ENOENT' });
  assert.ok((await fs.stat(stop)).isDirectory());
  await install();
  await fs.rmdir(stop);
  await fs.writeFile(file('drawing'), '1');
  await app.uninstall(nbt, () => {});
  assert.ok((await fs.stat(stop)).isDirectory());
  await assert.rejects(nbt.run("mkdir '" + STOP + "-other'"), /outside/);
});

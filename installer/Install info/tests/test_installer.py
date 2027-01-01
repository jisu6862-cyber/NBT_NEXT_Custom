"""The installer against a fake car (docker needed): python tests/test_installer.py [image [test ...]] (a test by its function: t_used)
Images tried: debian:bookworm-slim (dash) and alpine:3.20 (busybox ash). SPDX-License-Identifier: GPL-3.0-only"""
import hashlib
import subprocess
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)]
import nbt_next_installer as nn          # noqa: E402
from fake_car import FakeCar             # noqa: E402

nn.KO = False
IMAGE = sys.argv[1] if len(sys.argv) > 1 else 'debian:bookworm-slim'
ONLY = sys.argv[2:]
BOX = '-'.join(['nn-test', IMAGE.split(':')[0]] + ONLY[:1])
RW, RAM = '/var/opt/hmi/data/rw', '/fs/ram3'
RT, PL = RW + '/NbtAndroidAutoRT', RW + '/Plugins'
lines = []


def sh(command):
    r = subprocess.run(['docker', 'exec', BOX, 'sh', '-c', command], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    assert r.returncode == 0, (command, r.stdout)
    return r.stdout.decode()


def tree():
    return sh('cd %s && find . -type d | sort; find . -type f -exec sha256sum {} + | sort -k2; '
              'find . -type f -exec stat -c "%%a %%n" {} + | sort -k2' % RW)


def empty_car():
    sh('rm -rf %s %s; mkdir -p %s %s/Other; echo x > %s/Other/keep' % (RW, RAM, RAM, PL, PL))


def used_car(running='a', chosen='a'):
    empty_car()
    sh('mkdir -p {rt}/slot-a {rt}/slot-b {rt}/hud264 {pl}/NbtAndroidAuto {pl}/BoostSport; cd {rt}; echo {c} > slot; '
       'echo old-a > slot-a/version; echo m > slot-a/libNbtAndroidAutoMain.so; echo old-b > slot-b/version; echo z > slot-b/zz; '
       'echo oldhud > hud264/hud264; echo l > {pl}/NbtAndroidAuto/libNbtAndroidAuto.so; echo own > {pl}/BoostSport/own; '
       'touch {pl}/BoostSport/proven; echo running={r} > {ram}/nbt-aa-slot-info'.format(rt=RT, pl=PL, ram=RAM, r=running, c=chosen))


def with_car(work, wanted=None):
    """Runs work(car); wanted = a piece of the expected refusal."""
    del lines[:]
    car = nn.Car('127.0.0.1', fake.port, 'root', password='test', log=lines.append, env='NN_TEST=1 NN_TEST_S=1 ')
    try:
        work(car)
        got = None
    except (nn.InstallError, OSError, EOFError, nn.paramiko.SSHException) as exc:
        got = str(exc) or type(exc).__name__
    finally:
        car.close()
    text = '\n'.join(lines + [got or ''])
    if wanted is None:
        assert got is None, text
    else:
        assert got is not None and wanted in text, (wanted, text)
    return text


def installed(folder, names, version_files):
    """Every file of the payload is on the car with its content and mode."""
    have = {}
    for line in sh('cd %s && find . -type f -exec sha256sum {} +' % folder).splitlines():
        h, n = line.split(None, 1)
        have[n[2:]] = h
    for n, (data, mode) in names.items():
        assert have.get(n) == hashlib.sha256(data).hexdigest(), n
        assert sh('stat -c %%a %s/%s' % (folder, n)).strip() == mode, n


def part(top):
    return {k[len(top) + 1:]: v for k, v in files.items() if k.startswith(top + '/')}


def go(name, check):
    t = time.time()
    check()
    print('ok  %-52s %5.1f s' % (name, time.time() - t), flush=True)


def t_password():
    try:
        nn.Car('127.0.0.1', fake.port, 'root', password='wrong', log=lines.append)
    except nn.InstallError as exc:
        assert 'Login failed' in str(exc)
    else:
        raise AssertionError('a wrong password got in')


def t_fresh():
    empty_car()
    before = tree()
    sh('echo \'{"speedActual":12}\' > %s/nbt-aa-trip' % RAM)
    with_car(lambda c: nn.install(c, lines.append, data=DATA), 'the car is moving')
    assert tree() == before
    sh('rm %s/nbt-aa-trip' % RAM)
    with_car(lambda c: nn.install(c, lines.append, apps=list(nn.APPS), settings=True, data=DATA))
    installed(RT + '/slot-a', part('slot'), 1)
    installed(PL + '/NbtAndroidAuto', part('plugin'), 1)
    installed(RT + '/hud264', part('hud264'), 1)
    for a in nn.APPS:
        installed(PL + '/' + a, part('apps/' + a), 1)
        assert sh('cat %s/%s/armed' % (PL, a)) == '1\n'
    assert sh('cat %s/slot %s/vid.dpi %s/car-gps-on %s/open-on-connect' % (RT, RT, RT, RT)) == 'a\n100\non\nalways\n'
    assert sh('cat %s/hud264/cameras.bin' % RT).startswith('CAM3')
    sh('test -e %s/cluster-off -a ! -e %s/NbtNext/new' % (RT, RW))
    text = with_car(lambda c: nn.simple(c, 'status'))
    assert 'slot from the next start a' in text and 'app FaultCodes: installed' in text, text
    # once more = an update: only changed files, settings stay
    keep = sh('cd %s && find . -type f ! -path "./slot-a/*" -exec sha256sum {} + | sort -k2' % RT)
    sh('cd %s; echo old > slot-a/oneplus_native; rm slot-a/nbt_reset; touch slot-a/proven' % RT)
    text = with_car(lambda c: nn.install(c, lines.append, data=DATA))
    assert 'new: oneplus_native' in text and 'new: nbt_reset' in text and 'new: nbt_carplay' not in text, text
    installed(RT + '/slot-a', part('slot'), 1)
    sh('test -e %s/slot-a/proven' % RT)
    assert keep == sh('cd %s && find . -type f ! -path "./slot-a/*" -exec sha256sum {} + | sort -k2' % RT)
    with_car(lambda c: nn.install(c, lines.append, hud=False), 'undo first')
    with_car(lambda c: nn.undo(c, lines.append))
    assert tree() == before, tree()


def t_old_idrive():
    """The head unit of 2012: its menu rules do not know CarSharing."""
    rules = '/opt/hmi/data/ro/app/hmigenengine'
    for known, want in (('Multimedia Radio', 'Multimedia'), ('Multimedia CarSharing', 'CarSharing'), ('Radio', 'CarSharing')):
        empty_car()
        before = tree()
        sh('mkdir -p %s; echo "%s" > %s/hmigen_generationrules.pbg' % (rules, known, rules))
        for _ in (1, 2):                                                                              # new, then an update
            text = with_car(lambda c: nn.install(c, lines.append, hud=False))
            got = sh('cat %s/slot-a/NbtAndroidAuto.xml' % RT)
            assert '<pluginApp applicationType="%s"' % want in got
            assert got.replace('<pluginApp applicationType="Multimedia"', '<pluginApp applicationType="CarSharing"').encode() == part('slot')['NbtAndroidAuto.xml'][0]
        assert '  new:' not in text, text
        with_car(lambda c: nn.undo(c, lines.append))
        assert tree() == before, tree()
    sh('rm -r ' + rules)


def t_version():
    """The head unit's own version decides the sound source; a file of the driver's stays; undo leaves nothing."""
    f, broker = '/opt/sys/etc/nbt_version.txt', '/srv/servicebroker'
    line = '  7 abc <1.2> MOSTSubSystemIntel.DSYSMOSTServer 4.%d'
    source = lambda: sh('cat %s/audio-source 2>/dev/null || echo none' % RT).strip()
    for ver, most, want, setup in (('NBT_D12505I', 3, 'b8', 'sound: b8'), ('NBT_A11123X', None, 'b8', 'sound: b8'), ('NBT_B13322A', 4, 'f6', 'sound: F6'),
                                   ('NBT_G14024I', 4, 'none', 'sound: F3'), ('NBT_L15184A', 4, 'none', 'sound: F3'), ('NBT_N16094A', 4, 'none', 'sound: F3'),
                                   ('', 3, 'b8', 'not readable'), ('', 4, 'none', 'not readable'), ('', None, 'none', 'not readable')):
        sh('mkdir -p /opt/sys/etc /srv; rm -f %s %s' % (f, broker))
        if ver:
            sh("echo '%s' > %s" % (ver + '\r', f))
        if most is not None:
            sh("echo '%s' > %s" % (line % most, broker))
        for car, hud in ((empty_car, '6wb'), (used_car, '6wb')) if ver == 'NBT_D12505I' else ((used_car, False),):
            car()
            before = tree()
            for _ in (1, 2) if hud else (1,):                                                       # new, then an update
                text = with_car(lambda c: nn.install(c, lines.append, hud=hud, data=DATA))
                assert sh('cat %s/slot' % RT) == ('a\n' if car is empty_car else 'b\n')
                assert source() == want and setup in text and (ver or 'not readable') in text, (ver, most, source(), text)
            with_car(lambda c: nn.undo(c, lines.append))
            assert tree() == before, tree()
    sh("echo NBT_D12505I > %s" % f)                                                                 # the iDrive was updated since
    empty_car()
    with_car(lambda c: nn.install(c, lines.append, hud=False))
    assert source() == 'b8'
    sh("echo NBT_L15184A > %s" % f)
    with_car(lambda c: nn.install(c, lines.append, hud=False))
    assert source() == 'none' and 'iDrive: NBT_L15184A (setup 2014)' in with_car(lambda c: nn.simple(c, 'status'))
    used_car()                                                                                       # the driver's own choice
    sh("echo NBT_D12505I > %s; echo f6 > %s/audio-source" % (f, RT))
    before = tree()
    with_car(lambda c: nn.install(c, lines.append, hud='6wb', data=DATA))
    assert source() == 'f6'
    with_car(lambda c: nn.undo(c, lines.append))
    assert tree() == before, tree()
    sh("echo NBTevo_W18352I > %s" % f)
    with_car(lambda c: nn.install(c, lines.append, hud=False), 'only NBT is supported')
    assert tree() == before, tree()
    sh('rm -f %s %s' % (f, broker))


def t_6wb():
    """A 6WB cluster with a HUD: nbt_cluster draws, hud264 --feed finds the cameras; new, after "no HUD", used car, HUD test."""
    rules = '/opt/hmi/data/ro/app/hmigenengine'
    want = dict(part('hud264'), hud264=files['feed/hud264'])
    for old in (True, False):
        empty_car()
        before = tree()
        if old:
            sh('mkdir -p %s; echo "Multimedia Radio" > %s/hmigen_generationrules.pbg' % (rules, rules))
        for first in (False, '6wb'):                                                                 # nohud before; hudwb at once
            with_car(lambda c: nn.install(c, lines.append, hud=first, data=DATA))
            state = sh('cat %s/NbtNext/aa-state' % RW)
            for _ in (1, 2):                                                                         # the step up, then an update
                text = with_car(lambda c: nn.install(c, lines.append, hud='6wb', data=DATA))
                installed(RT + '/hud264', want, 1)
                sh('cd %s; test ! -e cluster-off -a -e cluster-6wb -a -e hud-6wb -a %s -e option-settings' % (RT, '' if old else '!'))
                assert sh('cat %s/NbtNext/aa-state' % RW) == state.replace('nohud', 'hudwb') and 'mode=hudwb' in state.replace('nohud', 'hudwb')
            assert '  new:' not in text, text
            with_car(lambda c: nn.install(c, lines.append, data=DATA), 'undo first')
            with_car(lambda c: nn.undo(c, lines.append))
            assert tree() == before, tree()
        if old:
            sh('rm -r ' + rules)
    for step in (False, '6wb'):                                                                      # a car with its own hud264
        used_car()
        sh('touch %s/cluster-off' % RT)
        before = tree()
        with_car(lambda c: nn.install(c, lines.append, hud=step, data=DATA))
        with_car(lambda c: nn.install(c, lines.append, hud='6wb', data=DATA))
        installed(RT + '/hud264', want, 1)
        sh('cd %s; test ! -e cluster-off -a -e cluster-6wb -a -e hud-6wb' % RT)
        with_car(lambda c: nn.undo(c, lines.append))
        assert tree() == before, tree()
    assert 'HUD test over' in with_car(lambda c: nn.hudtest(c, lines.append, '6wb'))
    assert tree() == before, tree()


def t_used():
    used_car()
    before = tree()
    a = sh('cd %s/slot-a && sha256sum *' % RT)
    with_car(lambda c: nn.install(c, lines.append, apps=['BoostSport', 'GForce'], data=DATA))
    assert sh('cat %s/slot' % RT) == 'b\n' and sh('cd %s/slot-a && sha256sum *' % RT) == a
    installed(RT + '/slot-b', part('slot'), 1)
    sh('test ! -e %s/BoostSport/own -a ! -e %s/BoostSport/proven' % (PL, PL))
    with_car(lambda c: nn.undo(c, lines.append))
    assert tree() == before, tree()


def t_two_steps():
    used_car()
    before = tree()
    with_car(lambda c: nn.install(c, lines.append, hud=False))
    sh('test ! -e %s/cluster-off' % RT)
    assert sh('cat %s/hud264/hud264' % RT) == 'oldhud\n'
    sh('echo running=b > %s/nbt-aa-slot-info; touch %s/slot-b/proven' % (RAM, RT))        # the new version runs
    assert 'AGAIN' in with_car(lambda c: nn.undo(c, lines.append))
    assert sh('cat %s/slot' % RT) == 'a\n' and sh('ls %s/slot-b/boot.sh' % RT)
    sh('echo running=a > %s/nbt-aa-slot-info' % RAM)
    with_car(lambda c: nn.undo(c, lines.append))
    assert tree() == before, tree()


def t_apps_only():
    empty_car()
    before = tree()
    text = with_car(lambda c: nn.install(c, lines.append, aa=False, apps=list(nn.APPS), engine='n55'))
    assert 'left out' in text
    sh('test ! -e %s/DpfStatus -a ! -e %s' % (PL, RT))
    assert sh('cat %s/BoostAndTorque/dids %s/BoostSport/scales.cfg' % (PL, PL)) == '12 4205 0.078125 4201 0.0390625\nrpm=8000\nnm=600\n'
    with_car(lambda c: nn.install(c, lines.append, aa=False, apps=['GForce'], engine='other'))      # once more: an update
    lib = PL + '/TripAndFuel/libTripAndFuel.so'
    was = sh('sha256sum ' + lib)
    rest = sh('cd %s && find . -type f ! -path "./TripAndFuel/*" -exec sha256sum {} + | sort -k2' % PL)
    with_car(lambda c: nn.install(c, lines.append, aa=False, apps=['TripAndFuel'], tank=70))         # only the tank bar
    want = hashlib.sha256((HERE.parent / 'payload/tank70/TripAndFuel/libTripAndFuel.so').read_bytes()).hexdigest()
    assert sh('sha256sum ' + lib).startswith(want) and not was.startswith(want)
    assert rest == sh('cd %s && find . -type f ! -path "./TripAndFuel/*" -exec sha256sum {} + | sort -k2' % PL)
    assert sh('ls %s/TripAndFuel | wc -l' % PL).strip() == '10'                                     # 7 files, armed, . and ..
    with_car(lambda c: nn.undo(c, lines.append))
    assert tree() == before, tree()


def t_refusals():
    used_car(running='a', chosen='b')
    before = tree()
    with_car(lambda c: nn.install(c, lines.append, data=DATA), 'restart the head unit first')
    sh('mkdir %s/NbtAad' % PL)
    with_car(lambda c: nn.install(c, lines.append, data=DATA), 'NbtAad')
    sh('rmdir %s/NbtAad' % PL)
    fake.damage = 'nbt_carplay'
    used = with_car(lambda c: nn.install(c, lines.append, aa=False, apps=['GForce']))              # not that file: fine
    with_car(lambda c: nn.undo(c, lines.append))
    sh('echo a > %s/slot' % RT)
    before = tree()
    with_car(lambda c: nn.install(c, lines.append, data=DATA), 'bad copy: slot/nbt_carplay')
    fake.damage = None
    assert tree() == before, tree()
    fake.cut = 'nbt_decoder'
    with_car(lambda c: nn.install(c, lines.append, data=DATA), '')
    fake.cut = None
    assert sh('cat %s/slot %s/slot-b/version' % (RT, RT)) == 'a\nold-b\n'
    with_car(lambda c: nn.undo(c, lines.append))                                                     # tidies up
    assert tree() == before, tree()


def t_rest():
    used_car()
    before = tree()
    assert 'HUD test over' in with_car(lambda c: nn.hudtest(c, lines.append))
    assert tree() == before, tree()
    with tempfile.TemporaryDirectory() as d:
        with_car(lambda c: nn.save_logs(c, lines.append, d + '/log.txt'))
        assert 'AA/CarPlay: slot running a' in Path(d, 'log.txt').read_text()
        Path(d, 'cameras.bin').write_bytes(b'nonsense')
        with_car(lambda c: nn.install(c, lines.append, data=d), 'not in the right format')
    assert tree() == before, tree()


if __name__ == '__main__':
    subprocess.run(['docker', 'rm', '-f', BOX], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    subprocess.run(['docker', 'run', '-d', '--rm', '--name', BOX, IMAGE, 'sleep', '1800'], check=True, stdout=subprocess.DEVNULL)
    # root's ls on the head unit shows . and .. as well
    subprocess.run(['docker', 'exec', BOX, 'sh', '-c', 'p=$(command -v ls); echo "#!/bin/sh" > /usr/local/bin/ls; '
                    'echo "exec $p -a \\"\\$@\\"" >> /usr/local/bin/ls; chmod 755 /usr/local/bin/ls'], check=True)
    fake = FakeCar(BOX)
    files = nn.payload()[1]
    try:
        with tempfile.TemporaryDirectory() as DATA:
            Path(DATA, 'cameras.bin').write_bytes(b'CAM3' + b'\0' * 700)
            Path(DATA, 'sections.bin').write_bytes(b'SEC1' + b'\0' * 700)
            for name, check in [('wrong password', t_password), ('a car with nothing on it, then undo', t_fresh),
                                ('an iDrive of 2012: the menu type', t_old_idrive),
                                ('the iDrive version decides the setup', t_version),
                                ('a 6WB cluster with its HUD', t_6wb), ('a car with AA/CarPlay, then undo', t_used), ('undo while the new version runs', t_two_steps),
                                ('apps only, N55', t_apps_only), ('refusals, damaged file, lost connection', t_refusals),
                                ('HUD test, logs, wrong camera file', t_rest)]:
                if not ONLY or check.__name__ in ONLY:
                    go(name, check)
    finally:
        subprocess.run(['docker', 'rm', '-f', BOX], stdout=subprocess.DEVNULL)
    print('all passed:', IMAGE)
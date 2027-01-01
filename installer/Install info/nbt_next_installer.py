#!/usr/bin/env python3
"""NBT NEXT Custom installer: CarPlay / Android Auto, HUD guidance, speed cameras on the HUD and 7 vehicle apps for the
BMW NBT head unit (x86, QNX), over the ENET cable and SSH.

Window:  python nbt_next_installer.py            (one page per series, F1x and F3x)
CLI:     python nbt_next_installer.py --cli status|install|undo|hudtest|settings|logs|reboot|find [options]

The password is asked for and never stored. The files are checked on the PC (SHA-256) and again on the head unit (cksum)
before anything is changed there; car/nbt_next.sh does the changes and keeps what was there.

The SSH part follows nbt_aa_installer.py of nbt-android-auto,
Copyright (C) 2026 JayJay3071 and the NBT Android Auto contributors, GPL-3.0-only.
SPDX-License-Identifier: GPL-3.0-only
"""
import argparse
import getpass
import hashlib
import json
import locale
import queue
import re
import shlex
import socket
import subprocess
import sys
import threading
import time
from pathlib import Path

try:
    import paramiko
except ImportError:
    paramiko = None

NAME = 'NBT NEXT Custom Installer'
HOST = '169.254.199.99'
CAR = '/var/opt/hmi/data/rw/NbtNext'        # the installer's own folder on the head unit
HERE = Path(getattr(sys, '_MEIPASS', Path(__file__).resolve().parent))
BESIDE = Path(sys.executable).parent if getattr(sys, 'frozen', False) else HERE   # my-data and logs live here
DATA = ('cameras.bin', 'sections.bin', 'roads.bin')
MAGIC = {'cameras.bin': (b'CAM1', b'CAM2', b'CAM3'), 'sections.bin': (b'SEC1',), 'roads.bin': None}
APPS = {                                     # folder on the head unit: (Korean, English, engines it has values for)
    'AccelerationTimer': ('가속 시간 측정', 'Acceleration timer', None),
    'BoostSport': ('퍼포먼스 (출력/토크)', 'Performance', None),
    'GForce': ('G-포스', 'G-force', None),
    'TripAndFuel': ('주행/연비', 'Trip and fuel', None),
    'BoostAndTorque': ('부스트/토크', 'Boost and torque', ('n47', 'n55')),
    'DpfStatus': ('DPF 상태와 재생 요청', 'DPF status and regeneration request', ('n47',)),
    'FaultCodes': ('고장 코드', 'Fault codes', None),
}
# the engine's own numbers: boost and ambient pressure identifiers with their scale, and the Performance page's ends
ENGINE_FILES = {
    'n47': {},                               # as built
    'n55': {'BoostAndTorque/dids': b'12 4205 0.078125 4201 0.0390625\n', 'BoostSport/scales.cfg': b'rpm=8000\nnm=600\n'},
    'other': {'BoostSport/scales.cfg': b'rpm=8000\nnm=600\n'},
}


# the window: one page per series with its fuel tank, and the engines beside the DPF app (N47 and N57 share the DDE7 and its numbers)
SERIES = {'F1x': 70, 'F3x': 50}
ENGINES = {'N47 / N57': 'n47', 'N55': 'n55'}
TANKS = (50, 70)                             # litres at the end of the Trip and fuel page's tank bar; 50 is as built


def _korean():
    try:
        import ctypes
        return ctypes.windll.kernel32.GetUserDefaultUILanguage() & 0x3ff == 0x12
    except Exception:
        return (locale.getlocale()[0] or '').lower().startswith('ko')


KO = _korean()


def L(ko, en):
    return ko if KO else en


class InstallError(Exception):
    pass


class NoAnswer(InstallError):                    # nothing at this address: the window looks for the head unit itself
    pass


def cksum(data):
    """The two numbers POSIX cksum prints."""
    table = cksum.table
    crc = 0
    for b in data:
        crc = ((crc << 8) & 0xFFFFFFFF) ^ table[(crc >> 24) ^ b]
    n = len(data)
    while n:
        crc = ((crc << 8) & 0xFFFFFFFF) ^ table[(crc >> 24) ^ (n & 0xFF)]
        n >>= 8
    return (~crc) & 0xFFFFFFFF, len(data)


cksum.table = []
for _i in range(256):
    _c = _i << 24
    for _ in range(8):
        _c = ((_c << 1) ^ 0x04C11DB7) & 0xFFFFFFFF if _c & 0x80000000 else _c << 1
    cksum.table.append(_c)


# --------------------------------------------------------------------------------------------------------------------
class Car:
    """One SSH connection; many connections in a short time lock the head unit's sshd until its next start."""

    def __init__(self, host, port, user, password=None, key=None, log=print, env=''):
        self.log, self.env = log, env
        if paramiko is None:
            raise InstallError(L('파이썬 패키지 paramiko가 없어요: ', 'The Python package paramiko is missing: ') +
                               'pip install -r requirements.txt')
        self.client = paramiko.SSHClient()
        self.client.set_missing_host_key_policy(paramiko.AutoAddPolicy())   # a direct cable; the fingerprint is shown
        try:
            pkey = paramiko.RSAKey.from_private_key_file(key) if key else None
            self.client.connect(host, port=port, username=user, password=password, pkey=pkey,
                                disabled_algorithms={'pubkeys': ['rsa-sha2-512', 'rsa-sha2-256']} if pkey else None,
                                look_for_keys=False, allow_agent=False, timeout=20, banner_timeout=60, auth_timeout=60)
        except paramiko.AuthenticationException:
            raise InstallError(L('로그인 실패: 비밀번호를 확인하세요. 여러 번 틀리면 재시작 전까지 접속이 막혀요.',
                                 'Login failed: check the password. Many tries lock the login until the next start.'))
        except (paramiko.SSHException, OSError) as exc:
            raise NoAnswer(L('%s에 연결되지 않아요 (%s). 케이블, 시동 상태, 주소를 확인하세요.',
                             'No connection to %s (%s). Check the cable, the ignition and the address.') % (host, exc))
        k = self.client.get_transport().get_remote_server_key()
        log('SSH %s  %s %s' % (host, k.get_name(), hashlib.sha256(k.asbytes()).hexdigest()[:32]))
        self.client.get_transport().set_keepalive(15)

    def close(self):
        self.client.close()

    def run(self, command, stdin=b'', timeout=120, check=True, live=False):
        ch = self.client.get_transport().open_session(timeout=20)
        ch.settimeout(timeout)
        ch.exec_command(self.env + command)
        view = memoryview(stdin)
        for at in range(0, len(view), 32768):
            ch.sendall(view[at:at + 32768])
        ch.shutdown_write()
        out, err, shown, end = bytearray(), bytearray(), 0, time.monotonic() + timeout
        while True:
            done = ch.exit_status_ready()
            while ch.recv_ready():
                out += ch.recv(65536)
            while ch.recv_stderr_ready():
                err += ch.recv_stderr(65536)
            if live and b'\n' in out[shown:]:
                cut = out.rindex(b'\n') + 1
                self.log(out[shown:cut].decode('utf-8', 'replace').rstrip())
                shown = cut
            if done and not ch.recv_ready() and not ch.recv_stderr_ready():
                break
            if ch.closed and not done:
                raise InstallError(L('연결이 끊겼어요.', 'The connection was lost.'))
            if time.monotonic() > end:
                ch.close()
                raise InstallError(L('시간 초과: ', 'Timeout: ') + command[:80])
            time.sleep(0.02)
        code = ch.recv_exit_status()
        ch.close()
        if live and out[shown:].strip():
            self.log(out[shown:].decode('utf-8', 'replace').rstrip())
        if check and code != 0:
            tail = '' if live else (bytes(out) + bytes(err)).decode('utf-8', 'replace').strip()
            raise InstallError(tail or L('차에서 거절했어요. 위 안내를 보세요.', 'The head unit refused, see above.'))
        return code, bytes(out)

    def put(self, data, path):
        self.run("cat > '%s'" % path, stdin=data, timeout=900)

    def script(self, *args, **kw):
        kw.setdefault('live', True)
        return self.run('sh %s/nbt_next.sh %s' % (CAR, ' '.join(shlex.quote(a) for a in args)), **kw)

    def begin(self):
        code, out = self.run('uname -s', check=False)
        system = out.decode('ascii', 'replace').strip()
        if system != 'QNX' and 'NN_TEST=' not in self.env:
            raise InstallError(L('NBT 헤드유닛이 아니에요 (%s).', 'This is not an NBT head unit (%s).') % (system or '?'))
        base = CAR.rsplit('/', 1)[0]
        self.run("test -d %s && mkdir -p %s" % (base, CAR))
        self.put((HERE / 'car/nbt_next.sh').read_bytes().replace(b'\r', b''), CAR + '/nbt_next.sh')

    def finish(self):
        try:
            self.script('done', check=False, live=False)
        except (InstallError, paramiko.SSHException, OSError, EOFError):
            pass                                 # the connection is gone; the next action tidies up


# --------------------------------------------------------------------------------------------------------------------
def payload():
    """{'slot/boot.sh': (data, mode)}, each file compared with the manifest."""
    base = HERE / 'payload'
    manifest = json.loads((base / 'manifest.json').read_text(encoding='utf-8'))
    files = {}
    for f in manifest['files']:
        if not (base / f['path']).is_file():
            raise InstallError(L('설치 파일이 없어요: ', 'Missing file: ') + 'payload/' + f['path'])
        data = (base / f['path']).read_bytes()
        if hashlib.sha256(data).hexdigest() != f['sha256']:
            raise InstallError(L('설치 파일이 손상됐어요: ', 'Damaged file: ') + f['path'])
        files[f['path']] = (data, f['mode'])
    return manifest['version'], files


def my_data(folder=None):
    """The camera and road files the user put into my-data."""
    folder, found = Path(folder) if folder else BESIDE / 'my-data', {}
    for name in DATA:
        p = folder / name
        if p.is_file():
            data = p.read_bytes()
            if MAGIC[name] and data[:4] not in MAGIC[name]:
                raise InstallError(L('%s 형식이 달라요.', '%s is not in the right format.') % p)
            found[name] = data
    return found


def fits(app, engine):
    engines = APPS[app][2]
    return engines is None or engine in engines


def send(car, chosen, log):
    folders = sorted({(CAR + '/new/' + n).rsplit('/', 1)[0] for n in chosen})
    car.run('rm -rf %s/new && mkdir -p %s' % (CAR, ' '.join(folders)))
    total, sent, sums = sum(len(d) for d, _ in chosen.values()), 0, []
    log(L('%d개, %.1f MB를 보내요. 끝날 때까지 전원과 케이블을 그대로 두세요.',
          'Sending %d files, %.1f MB. Keep the power and the cable as they are.') % (len(chosen), total / 1e6))
    for name in sorted(chosen):
        data, mode = chosen[name]
        car.put(data, '%s/new/%s' % (CAR, name))
        sums.append('%d %d %s %s' % (cksum(data) + (mode, name)))
        sent += len(data)
        if len(data) > 400000:
            log('  %3d %%  %s' % (sent * 100 // total, name))
    car.put(('\n'.join(sums) + '\n').encode('ascii'), CAR + '/new/sums')


SETUPS = {                                   # car/nbt_next.sh, idrive(): what the head unit's version means
    '2012': ('2012년 이전 구성 (소리: b8)', 'setup for 2012 and older (sound: b8)'),
    '2013': ('2013년 구성 (소리: F6)', 'setup for 2013 (sound: F6)'),
    '2014': ('2014년 이후 구성 (소리: F3)', 'setup for 2014 and newer (sound: F3)'),
}


def show_version(car, log):
    """The head unit's own version decides the setup; nothing to choose."""
    ver, setup = car.script('version', live=False)[1].decode('ascii', 'replace').split()
    log(L('iDrive 버전: %s → %s 자동 선택', 'iDrive version: %s -> %s, chosen by itself') % (
        ver if ver != '?' else L('읽지 못함', 'not readable'), L(*SETUPS[setup])))


def install(car, log, aa=True, hud=True, apps=(), engine='n47', settings=False, data=None, tank=50):
    # hud: False, True (6WA cluster and HUD) or '6wb'
    hud = aa and hud
    mode = 'hudwb' if hud == '6wb' else 'hud' if hud else 'nohud'
    skipped = [a for a in apps if not fits(a, engine)]
    apps = [a for a in apps if a not in skipped]
    for a in skipped:
        log(L('%s: 이 엔진의 값이 없어서 넣지 않아요.', '%s: no values for this engine, left out.') % L(*APPS[a][:2]))
    if not aa and not apps:
        raise InstallError(L('넣을 것을 고르세요.', 'Choose what to install.'))
    version, files = payload()
    log('NBT NEXT Custom ' + version)
    chosen = {}
    for name, item in files.items():
        top = name.split('/')
        if (top[0] in ('slot', 'plugin', 'rt') and aa) or (top[0] == 'hud264' and hud) or (top[0] == 'apps' and top[1] in apps):
            chosen[name] = item
    if hud == '6wb':                             # its nbt_cluster draws, this program finds the cameras for it
        chosen['hud264/hud264'] = files['feed/hud264']
    if tank not in TANKS:
        raise InstallError(L('없는 탱크 용량: %s', 'No such tank size: %s') % tank)
    if tank != 50 and 'TripAndFuel' in apps:
        for name, item in files.items():
            if name.startswith('tank%d/' % tank):
                chosen['apps/' + name.split('/', 1)[1]] = item
        log(L('주행/연비 탱크 눈금: %d L', 'Trip and fuel tank bar: %d l') % tank)
    for name, content in ENGINE_FILES[engine].items():
        if 'apps/' + name in chosen:
            chosen['apps/' + name] = (content, '644')
    if hud:
        extra = my_data(data)
        for name, content in extra.items():
            chosen['hud264/' + name] = (content, '644')
        missing = [n for n in DATA if 'hud264/' + n not in chosen]
        if missing:
            log(L('my-data에 없는 자료: %s. 그 기능 없이 넣어요.', 'Not in my-data: %s. Installed without that.') % ', '.join(missing))
    car.begin()
    try:
        show_version(car, log)
        room = str(sum(len(d) for d, _ in chosen.values()) // 1024 * 2 + 20000)
        car.script('check', 'aa' if aa else 'apps', room)
        send(car, chosen, log)
        car.script('verify', timeout=300)
        if aa:
            car.script('install-aa', mode, timeout=300)
            if settings:
                car.script('settings')
        if apps:
            car.script('install-apps', *apps, timeout=300)
    finally:
        car.finish()
    log(L('끝났어요. 헤드유닛을 재시작하고 처음 한 번은 2분 넘게 켜 두세요. BACK을 길게 누르면 열려요.',
          'Done. Restart the head unit and leave it on for more than 2 minutes the first time. Hold BACK to open it.'))


def undo(car, log, aa=True, apps=True):
    car.begin()
    try:
        if apps:
            car.script('undo-apps', timeout=300)
        if aa:
            car.script('undo-aa', timeout=300)
    finally:
        car.finish()


def simple(car, action, **kw):
    car.begin()
    try:
        return car.script(action, **kw)
    finally:
        car.finish()


def hudtest(car, log, hud=True):
    _, files = payload()
    wb = hud == '6wb'
    car.begin()
    try:
        if wb:
            send(car, {'hud264/hud264': files['feed/hud264'], 'slot/nbt_cluster': files['slot/nbt_cluster']}, log)
        else:
            send(car, {'hud264/hud264': files['hud264/hud264']}, log)
        log(L('HUD를 보세요. 화면이 10초마다 바뀌어요 (약 1분 45초).', 'Watch the HUD: a new picture every 10 s (about 1:45).'))
        car.script('hudtest', *(['hudwb'] if wb else []), timeout=240)
    finally:
        car.finish()


def save_logs(car, log, target=None):
    _, out = simple(car, 'logs', live=False, check=False, timeout=300)
    target = Path(target or BESIDE / ('nbt-next-log-%s.txt' % time.strftime('%Y%m%d-%H%M%S')))
    target.write_bytes(out)
    log(L('기록: %s\n위치 정보가 들어 있을 수 있어요. 공개하기 전에 확인하세요.',
          'Saved: %s\nIt can hold positions: look at it before you publish it.') % target)


def reboot(car, log):
    car.begin()
    try:
        car.script('reset', timeout=40)
    except InstallError as exc:
        if car.client.get_transport() and car.client.get_transport().is_active():
            raise
        log(L('헤드유닛이 재시작해요.', 'The head unit restarts.') + ('' if 'STOP' not in str(exc) else ' ' + str(exc)))
    else:
        log(L('헤드유닛이 재시작해요.', 'The head unit restarts.'))


def find(log):
    """Head units on the cable: the neighbours of the 169.254 network that answer on port 22."""
    flag = {'creationflags': 0x08000000} if sys.platform == 'win32' else {}
    ping = ['ping', '-n', '2', '-w', '700'] if sys.platform == 'win32' else ['ping', '-b', '-c', '2']
    try:
        subprocess.run(ping + ['169.254.255.255'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=10, **flag)
        table = subprocess.run(['arp', '-a'], stdout=subprocess.PIPE, timeout=10, **flag).stdout.decode('ascii', 'replace')
    except (OSError, subprocess.TimeoutExpired):
        table = ''
    seen = [HOST] + [ip for ip in re.findall(r'169\.254\.\d+\.\d+', table) if not ip.endswith('.255')]
    found = []
    for ip in dict.fromkeys(seen):
        try:
            socket.create_connection((ip, 22), timeout=1.5).close()
            found.append(ip)
        except OSError:
            pass
    log(L('찾은 주소: ', 'Found: ') + (', '.join(found) or L('없음 (케이블과 시동 상태를 확인하세요)', 'none (check cable and ignition)')))
    return found


# --------------------------------------------------------------------------------------------------------------------
def window(args):
    import tkinter as tk
    from tkinter import filedialog, messagebox, scrolledtext, ttk
    root = tk.Tk()
    root.title(NAME)
    root.minsize(760, 620)
    f = ttk.Frame(root, padding=12)
    f.pack(fill='both', expand=True)
    ttk.Label(f, text=L('노트북을 ENET 케이블로 차에 연결하고, 차를 P에 두고 시동을 켜세요. 비밀번호는 저장하지 않아요.',
                        'Connect the laptop with the ENET cable, car in P, engine on. The password is not stored.')
              ).grid(row=0, column=0, columnspan=4, sticky='w', pady=(0, 8))
    host, password = tk.StringVar(value=args.host), tk.StringVar()
    ttk.Label(f, text=L('NBT 주소', 'NBT address')).grid(row=1, column=0, sticky='w')
    ttk.Entry(f, textvariable=host, width=24).grid(row=1, column=1, sticky='w', pady=2)
    ttk.Label(f, text=L('root 비밀번호', 'root password')).grid(row=2, column=0, sticky='w')
    ttk.Entry(f, textvariable=password, show='*', width=24).grid(row=2, column=1, sticky='w', pady=2)

    first = list(APPS) if args.apps == 'all' else args.apps.split(',')
    have = [n for n in DATA if (Path(args.data) if args.data else BESIDE / 'my-data').joinpath(n).is_file()]
    note = L('카메라 자료 있음', 'camera files found') if 'cameras.bin' in have else L('카메라 자료 없음, my-data 안내 참고', 'no camera files, see my-data')
    book = ttk.Notebook(f)
    book.grid(row=3, column=0, columnspan=4, sticky='we', pady=8)

    def page(series):
        """One series: its own choices, the tank comes with it."""
        box = ttk.Frame(book, padding=8)
        book.add(box, text='  %s  ' % series)
        p = {'series': series, 'tank': SERIES[series], 'aa': tk.BooleanVar(value=not args.no_aa),
             'hud': tk.BooleanVar(value=not (args.no_hud or args.no_aa)), 'settings': tk.BooleanVar(value=True),
             'cluster': tk.StringVar(value=args.cluster.upper()), 'apps': {},
             'engine': tk.StringVar(value=next((k for k, v in ENGINES.items() if v == args.engine), next(iter(ENGINES))))}
        ttk.Label(box, text=L('%s에 넣을 것 (연료 탱크 %d L)', 'For the %s (fuel tank %d l)') % (series, p['tank'])
                  ).grid(row=0, column=0, columnspan=4, sticky='w', pady=(0, 4))
        ttk.Checkbutton(box, text='CarPlay / Android Auto', variable=p['aa']).grid(row=1, column=0, sticky='w')
        hud = ttk.Checkbutton(box, variable=p['hud'])
        hud.grid(row=2, column=0, columnspan=2, sticky='w')

        def cluster_changed(*_):                 # a 6WB shows the cameras itself, with or without a HUD: always part of it
            wb = p['cluster'].get() == '6WB'
            hud.configure(state='disabled' if wb else 'normal', text=(
                L('계기판/HUD 길안내 + 과속카메라 (6WB 전체 적용) - ', 'Cluster/HUD guidance + speed cameras (every 6WB) - ') if wb else
                L('HUD 길안내 + 과속카메라 - ', 'HUD guidance + speed cameras - ')) + note)
            if wb:
                p['hud'].set(True)
        p['cluster'].trace_add('write', cluster_changed)
        cluster_changed()

        ttk.Label(box, text=L('계기판', 'Cluster')).grid(row=2, column=2, sticky='w')
        ttk.Combobox(box, textvariable=p['cluster'], values=['6WA', '6WB'], state='readonly', width=6).grid(row=2, column=2, padx=(70, 0))
        ttk.Checkbutton(box, text=L('권장 화면 설정 (연결하면 바로 열기 등)', 'Recommended settings (open on connect, ...)'),
                        variable=p['settings']).grid(row=3, column=0, columnspan=3, sticky='w', pady=(0, 6))
        boxes = {}
        for i, a in enumerate(APPS):
            p['apps'][a] = tk.BooleanVar(value=a in first and fits(a, args.engine))
            boxes[a] = ttk.Checkbutton(box, text=L(*APPS[a][:2]), variable=p['apps'][a])
            boxes[a].grid(row=4 + i // 3, column=i % 3, sticky='w', padx=(0, 12))
            if a == 'DpfStatus':                 # the engine stands to its right
                ttk.Combobox(box, textvariable=p['engine'], values=list(ENGINES), state='readonly', width=10
                             ).grid(row=4 + i // 3, column=3, sticky='w')

        def engine_changed(*_):
            for a in APPS:
                ok = fits(a, ENGINES[p['engine'].get()])
                boxes[a].configure(state='normal' if ok else 'disabled')
                p['apps'][a].set(ok)
        p['engine'].trace_add('write', engine_changed)
        return p

    pages = [page(s) for s in SERIES]
    if args.tank:
        book.select(list(SERIES.values()).index(args.tank))

    bar = ttk.Frame(f)
    bar.grid(row=4, column=0, columnspan=4, sticky='w', pady=(0, 8))
    out = scrolledtext.ScrolledText(f, height=16, state='disabled', font=('Consolas', 9))
    out.grid(row=5, column=0, columnspan=4, sticky='nsew')
    f.rowconfigure(5, weight=1)
    f.columnconfigure(3, weight=1)
    q, buttons = queue.Queue(), []
    log = lambda t: q.put(str(t))

    def pump():
        while not q.empty():
            t = q.get()
            if t == '\0done':
                for b in buttons:
                    b.configure(state='normal')
                continue
            if t.startswith('\0host '):
                host.set(t[6:])
                continue
            if args.output:                      # a copy of what the window shows (never the password)
                try:
                    with open(args.output, 'a', encoding='utf-8') as copy:
                        copy.write(t + '\n')
                except OSError:                  # in use by another program: the window goes on
                    pass
            out.configure(state='normal')
            out.insert('end', t + '\n')
            out.see('end')
            out.configure(state='disabled')
        root.after(100, pump)

    def go(work):
        for b in buttons:
            b.configure(state='disabled')
        h, pw = host.get().strip(), password.get()
        log('--- ' + time.strftime('%H:%M:%S'))

        def thread():
            car = None
            try:
                login = dict(password=pw or None, key=args.key, log=log, env=args.env)
                try:
                    car = Car(h, args.port, args.user, **login)
                except NoAnswer:             # its address can change: look for it on the cable
                    log(L('%s에서 응답이 없어서 차를 찾아요...', 'No answer from %s, looking for the head unit...') % h)
                    got = [ip for ip in find(log) if ip != h]
                    if len(got) != 1:
                        raise
                    q.put('\0host ' + got[0])
                    car = Car(got[0], args.port, args.user, **login)
                work(car)
            except InstallError as exc:
                log(L('멈췄어요: ', 'Stopped: ') + str(exc))
            except Exception as exc:
                log('%s: %s' % (type(exc).__name__, exc))
            finally:
                if car:
                    car.close()
                q.put('\0done')
        threading.Thread(target=thread, daemon=True).start()

    def do_install():
        p = pages[book.index('current')]
        apps = [a for a in APPS if p['apps'][a].get()]
        a, s, e = p['aa'].get(), p['settings'].get(), ENGINES[p['engine'].get()]
        h = p['hud'].get() and ('6wb' if p['cluster'].get() == '6WB' else True)
        what = '%s, %s, %s, %d L\n%s\n\n' % (p['series'], p['engine'].get(), p['cluster'].get(), p['tank'], L(
            'iDrive 버전은 차에서 읽어 알맞은 구성으로 설치해요.', 'The iDrive version is read from the car and decides the setup.'))
        if messagebox.askyesno(NAME, what + L('차가 P에 있고 멈춰 있나요? 설치를 시작해요.', 'Is the car parked in P? The installation starts.')):
            go(lambda c: install(c, log, aa=a, hud=h, apps=apps, engine=e, settings=s, data=args.data, tank=p['tank']))

    def do_undo():
        if messagebox.askyesno(NAME, L('이 프로그램으로 넣은 것을 모두 되돌릴까요?', 'Undo everything this installer put in?')):
            go(lambda c: undo(c, log))

    def do_reboot():
        if messagebox.askyesno(NAME, L('헤드유닛을 재시작할까요? 주차 중에만 하세요.', 'Restart the head unit? Only while parked.')):
            go(lambda c: reboot(c, log))

    for i, (t, c) in enumerate([(L('설치', 'Install'), do_install), (L('재시작', 'Restart'), do_reboot), (L('되돌리기', 'Undo'), do_undo)]):
        b = ttk.Button(bar, text=t, command=c)
        b.grid(row=0, column=i, padx=(0, 6))
        buttons.append(b)
    try:
        log('NBT NEXT Custom ' + payload()[0])
    except Exception as exc:
        log(L('설치 파일: ', 'Payload: ') + str(exc))
    if paramiko is None:
        log('pip install -r requirements.txt')
    pump()
    if args.selftest:
        root.after(1500, root.destroy)
    root.mainloop()


def main():
    for s in (sys.stdout, sys.stderr):
        if s and hasattr(s, 'reconfigure'):
            s.reconfigure(encoding='utf-8', errors='replace')
    p = argparse.ArgumentParser(description=NAME)
    p.add_argument('--cli', choices=['status', 'install', 'undo', 'hudtest', 'settings', 'logs', 'reboot', 'find'])
    p.add_argument('--host', default=HOST)
    p.add_argument('--port', type=int, default=22)
    p.add_argument('--user', default='root')
    p.add_argument('--key', help='SSH key file (RSA) instead of the password')
    p.add_argument('--no-aa', action='store_true', help='install: only the apps')
    p.add_argument('--no-hud', action='store_true', help='install: CarPlay / Android Auto without the HUD part')
    p.add_argument('--cluster', choices=['6wa', '6wb'], default='6wa', help='install, hudtest: the instrument cluster of the car (with its HUD)')
    p.add_argument('--apps', default='all', help='install: all, none or names with commas: ' + ','.join(APPS))
    p.add_argument('--engine', choices=list(ENGINE_FILES), default='n47')
    p.add_argument('--tank', type=int, choices=TANKS, help='install: fuel tank in litres (Trip and fuel), 50 when left out; window: the page it starts with')
    p.add_argument('--recommended', action='store_true', help='install: also the recommended settings')
    p.add_argument('--data', help='folder with ' + ', '.join(DATA) + ' (default: my-data beside the program)')
    p.add_argument('--output', help='logs: target file')
    p.add_argument('--selftest', action='store_true', help='check the files and the window, no car')
    p.add_argument('--env', default='', help=argparse.SUPPRESS)      # tests: variables for the script on a fake car
    args = p.parse_args()
    if args.selftest:
        version, files = payload()
        if paramiko is None or cksum(b'123456789') != (930766865, 9):
            sys.exit('selftest failed')
        window(args)
        print('selftest ok:', version, len(files), 'files, paramiko', paramiko.__version__)
        return
    if not args.cli:
        window(args)
        return
    if args.cli == 'find':
        sys.exit(0 if find(print) else 1)
    apps = list(APPS) if args.apps == 'all' else [] if args.apps == 'none' else args.apps.split(',')
    wrong = [a for a in apps if a not in APPS]
    if wrong:
        sys.exit(L('모르는 앱: ', 'Unknown app: ') + ', '.join(wrong))
    hud = '6wb' if args.cluster == '6wb' else True
    try:
        password = None if args.key else getpass.getpass('root@%s password: ' % args.host)
        car = Car(args.host, args.port, args.user, password=password, key=args.key, env=args.env)
        try:
            if args.cli == 'install':
                install(car, print, aa=not args.no_aa, hud=not args.no_hud and hud, apps=apps, engine=args.engine,
                        settings=args.recommended, data=args.data, tank=args.tank or 50)
            elif args.cli == 'undo':
                undo(car, print)
            elif args.cli == 'hudtest':
                hudtest(car, print, hud)
            elif args.cli == 'logs':
                save_logs(car, print, args.output)
            elif args.cli == 'reboot':
                reboot(car, print)
            else:
                simple(car, args.cli)
        finally:
            car.close()
    except InstallError as exc:
        sys.exit(L('멈췄어요: ', 'Stopped: ') + str(exc))


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kordoff @ Cars Done
"""Tests with a pretend head unit: a real SSH server on this PC whose commands run in a folder that looks like the car's disk.

    bash tests/run.sh                       all, side by side
    python tests/test_installer.py          the same one after the other. Needs paramiko and a shell (Git Bash on Windows)"""
import contextlib
import hashlib
import logging
import os
import re
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import unittest
import xml.etree.ElementTree
import zipfile
from pathlib import Path
from unittest import mock

import paramiko

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import app  # noqa: E402
import finder  # noqa: E402
import headunit  # noqa: E402
import make_package  # noqa: E402
from headunit import DATA, FILES, KEYS, PLUGINS, Problem  # noqa: E402

PASSWORD = 'only-for-this-test'
SHELL = r'C:\Program Files\Git\usr\bin\sh.exe' if sys.platform == 'win32' else '/bin/sh'
KEY = paramiko.RSAKey.generate(2048)
QNX = 'SSH-2.0-OpenSSH_5.2 QNX_Secure_Shell-20090621'          # what a head unit's SSH says first
# df -k as an NBT Evo prints it: long names are cut, and one that is mounted below /fs/sda1 comes after it
DF = '''/dev/hd0t177           138596336  42038740  96557596      31%%  /mnt/data/      
/dev/sda0t177             204768     82128    122640      41%%  /fs/sda31/      
/dev/sda0t178             503776    %6d    %6d     %3d%%  /fs/sda1/       
/mnt/data/nav/MISC_          386       386         0     100%%  /fs/sda1/opt/nav
/dev/sda0t179            6655968   3790072   2865896      57%%  /fs/sda0/       
/dev/hd0t179            41943040   1048576  %8d       3%%  /mnt/quota/mm/  
'''
# the head unit's own commands. aa.sh is not run: its answers are in the files answer-*
PRELUDE = '''PATH=/usr/bin:/bin:$PATH
uname() { cat "$ROOT/uname"; }
pidin() { cat "$ROOT/programs" 2>/dev/null || echo "programs"; }
sloginfo() { cat "$ROOT/slog" 2>/dev/null; }
df() { cat "$ROOT/df"; }
sync() { :; }
cp() { [ -f "$ROOT/no-cp" ] && return 1; command cp "$@" && { [ ! -f "$ROOT/bad-cp" ] || echo x >> "$2"; }; }
on() { shift 2; "$@"; }
sh() { echo "$2" >> "$ROOT/calls"; [ "$2" = restore ] && [ ! -f "$ROOT/stuck" ] && rm -f "${1%/*}/ap.bak"; cat "$ROOT/answer-$2" 2>/dev/null; }
'''


class Server(paramiko.ServerInterface):
    def __init__(self, car):
        self.car = car

    def get_allowed_auths(self, username):
        return 'password'

    def check_auth_password(self, username, password):
        good = (username, password) == ('root', PASSWORD)
        return paramiko.AUTH_SUCCESSFUL if good else paramiko.AUTH_FAILED

    def check_channel_request(self, kind, number):
        return paramiko.OPEN_SUCCEEDED

    def check_channel_exec_request(self, channel, command):
        threading.Thread(target=self.car.run, args=(channel, command.decode()), daemon=True).start()
        return True


class Car:
    """The pretend head unit. damage(command, data) may change what arrives; pull(command): the cable comes off at this command"""

    def __init__(self, folder, address='127.0.0.1'):
        self.root = Path(folder)
        self.commands, self.transports, self.asked = [], [], []
        self.damage, self.pull = lambda command, data: data, lambda command: False
        self.silent_restart = False
        for path in (DATA, '/fs/sda0/opt/hmi/ID4', '/fs/sda0/opt/sys/etc', '/fs/sda0/lib', '/dev/i2c/i2c_1/acp', '/dev/shmem'):
            self.path(path).mkdir(parents=True)
        self.path('/fs/sda0/lib/libdce.so.1').write_text('decoder')
        self.path('/fs/sda0/opt/sys/etc/nbt_version.txt').write_text('version NBTevo_D15252I\n')
        (self.root / 'uname').write_text('QNX hu-jacinto 6.5.0\n')
        (self.root / 'answer-reboot').write_text('reboot: on hu-jacinto /opt/car/bin/OnOffDSICommander ecureset\n')
        self.free(474516)
        self.door = socket.create_server((address, 0))
        self.port = self.door.getsockname()[1]
        threading.Thread(target=self.serve, daemon=True).start()

    def free(self, amount, hard_disk=40894464):
        (self.root / 'df').write_text(DF % (503776 - amount, amount, 100 - amount * 100 // 503776, hard_disk))

    def path(self, path):
        return self.root / path.lstrip('/')

    def plugin(self, name):
        return self.path(PLUGINS + '/' + name)

    def calls(self):
        return (self.root / 'calls').read_text().split() if (self.root / 'calls').exists() else []

    def files(self):
        return {p.relative_to(self.root).as_posix(): p.read_bytes() for p in self.root.rglob('*') if p.is_file() and p.name not in ('calls', 'who')}

    def serve(self):
        while True:
            try:
                connection = self.door.accept()[0]
            except OSError:
                return
            # as old as the car's: only ssh-rsa and hmac-sha1
            transport = paramiko.Transport(connection, disabled_algorithms={
                'keys': ['rsa-sha2-512', 'rsa-sha2-256'], 'macs': [m for m in paramiko.Transport._preferred_macs if m != 'hmac-sha1']})
            transport.add_server_key(KEY)
            transport.local_version = QNX
            self.transports.append(transport)
            try:
                transport.start_server(server=Server(self))
            except (paramiko.SSHException, EOFError):
                pass

    def run(self, channel, command):
        self.commands.append(command)
        if self.pull(command):
            channel.get_transport().close()
            return
        data = bytearray()
        while True:
            part = channel.recv(65536)
            if not part:
                break
            data += part
        root = self.root.as_posix()
        if sys.platform == 'win32':
            root = '/%s%s' % (root[0].lower(), root[2:])
        there = command
        if command.startswith('on -f /net/hu-omap '):
            there = re.sub(r"(^|[\s'])/(fs|dev|proc/boot|boot|bin|sbin|usr|opt|mnt/quota)(?=[/\s]|$)", r'\1%s/\2' % root, command[len('on -f /net/hu-omap '):])
            there = there.replace('find ', '/usr/bin/find ', 1)     # not Windows' own
        else:
            there = re.sub(r'(^|\s)/opt/', r'\1%s/jacinto/opt/' % root, there)     # the other processor's
        there = there.replace('/net/hu-omap', root)
        if '/nbt-car-who --who ' in command:            # our program cannot run here: its answer is in the file who
            program = self.path('/dev/shmem/nbt-car-who')
            self.asked.append(program.read_bytes())
            there = 'cat "$ROOT/who"'
        done = subprocess.run([SHELL, '-c', PRELUDE + there], input=self.damage(command, bytes(data)), capture_output=True,
                              env={**os.environ, 'ROOT': root})
        try:
            channel.sendall(done.stdout)
            channel.sendall_stderr(done.stderr)
            if command.endswith((' reboot', ' ecureset')) and b'ecureset' in done.stdout and not done.returncode:
                if not self.silent_restart:
                    channel.get_transport().close()
                return
            channel.send_exit_status(done.returncode)
            channel.close()
        except (OSError, EOFError):
            pass

    def close(self):
        self.door.close()
        for transport in self.transports:
            transport.close()


class Quiet(headunit.Report):
    def __init__(self):
        self.lines, self.steps = [], []

    def log(self, text):
        self.lines.append(text)

    def progress(self, fraction, text):
        self.steps.append(fraction)


NAMES = (b'Flap', b'Drive', b'Tune', b'Filter', b'Turbo', b'Injection', b'Battery', b'Gearbox')
MENU = b'<pages>\n' + b''.join(b'  <pluginApp text="%s">\n    <entryButton id="%d" text="Entry%s"><p/></entryButton>\n    <button id="1%d" text="OpenTest%s"><p/></button>\n  </pluginApp>\n' % (
    name, number, name, number, name) for number, name in enumerate(NAMES)) + b'</pages>\n'
OLD_MENU = b'<page>\n' + b''.join(b'  <button id="%d" text="Open%s"><p/></button>\n' % (number, name) for number, name in enumerate(
    (*NAMES[:4], b'Test'))) + b'</page>\n'          # 0.1: one entry with rows


def build_output(folder, version, both=None):
    """folders like ../app/car-info/out and ../app/car-control/out after the build, with stand-ins for the programs"""
    for name in FILES:
        target = folder / name
        target.parent.mkdir(parents=True, exist_ok=True)
        if name.endswith('_Texts.zip'):
            with zipfile.ZipFile(target, 'w') as texts:
                texts.writestr('en-UK.txt', '100000=English (UK)\n14=Version: %s\n' % (both or {}).get(name.split('/')[0], version))
        elif name == headunit.PAGES:
            target.write_bytes(MENU)
        else:
            start = b'\x7fELF' + bytes(14) + b'\x28\x00' if name in headunit.PROGRAMS else b'text '
            target.write_bytes(start + name.encode() + os.urandom(50000))
    return folder


class Base(unittest.TestCase):
    def setUp(self):
        self.folder = Path(tempfile.mkdtemp(prefix='myevo4apps-test-'))
        self.addCleanup(shutil.rmtree, self.folder, ignore_errors=True)
        self.package = self.new_package('1.0 test')
        self.car = Car(self.folder / 'car')
        self.before = self.car.files()
        self.addCleanup(self.check_commands)
        self.addCleanup(self.car.close)
        self.report, self.pulled = Quiet(), False

    def says(self, **other):
        """what the car's units answer: a B48 with automatic gearbox and rear-wheel drive, unless told otherwise"""
        facts = {'way': 'most', 'engine': '0F2428 known', 'gearbox': '0F14B8 known', 'case': 'silent', 'brakes': '0F1860 known', 'name': 'petrol, B38, B48 or B58'}
        facts.update(other)
        fits = dict.fromkeys(('flap', 'drive', 'tune', 'filter', 'turbo', 'injection', 'battery', 'gearbox'), 'yes')
        fits.update(drive='no', filter='no')
        fits.update(facts.pop('fits', {}))
        text = 'gateway by MOST: 1002\n' + ''.join('who: %s %s\n' % item for item in facts.items()) + ''.join('who: fits %s %s\n' % item for item in fits.items()) + 'who: end\n'
        (self.car.root / 'who').write_text(text)
        return text

    def new_package(self, version, name='package'):
        built = build_output(self.folder / (name + '-built'), version)
        make_package.make(built, built, built, self.folder / name)
        return headunit.load_package(self.folder / name)

    def check_commands(self):
        """after every test: nothing was written outside our three folders, and nobody used shutdown"""
        for command in self.car.commands:
            self.assertNotIn('shutdown', command)
            for path in re.findall(r"(?:cat > |rm -r?f |mkdir |mv -f |chmod \d+ |> )'?([^\s';]+)", command):
                path = path.replace('/net/hu-omap', '')
                self.assertTrue(path == PLUGINS or path.startswith((PLUGINS + '/NbtCarInfo4', PLUGINS + '/NbtCarControl4', PLUGINS + '/NbtSnowRain4', PLUGINS + '/.installed')) or path == '/dev/shmem/nbt-car-who', command)
        self.assertFalse(self.car.path('/dev/shmem/nbt-car-who').exists() and not self.pulled)         # our question to the car leaves nothing behind

    def unit(self, password=PASSWORD):
        unit = headunit.HeadUnit('127.0.0.1', password, self.car.port)
        self.addCleanup(unit.close)
        return unit

    def install(self, *choice, package=None, **options):
        headunit.install(self.unit(), self.report, package or self.package, choice, **options)

    def look(self):
        return headunit.look(self.unit(), self.package[1])

    def ours(self):
        root = self.car.path(PLUGINS)
        return {p.relative_to(root).as_posix(): p.read_bytes() for p in root.rglob('*') if p.is_file()} if root.exists() else {}

    def others(self):
        return {name: data for name, data in self.car.files().items() if '/Plugins/' not in name}

    def assert_installed(self, *choice, package=None, extra=()):
        want = headunit.wanted((package or self.package)[1], choice)
        folders = {name.split('/')[0] for name in want}
        marks = {'.installed-by-nbt-aad'} | {folder + '/.installed-by-nbt-aad' for folder in folders} | ({'NbtCarControl4/on'} if 'NbtCarControl4' in folders else set())
        there = self.ours()
        self.assertEqual(set(there), set(want) | marks | set(extra))
        self.assertEqual({name: there[name] for name in want}, want)
        self.assertEqual(self.others(), {name: data for name, data in self.before.items()})


class Choice(Base):
    def test_every_choice(self):
        """all 1023 choices: only the chosen ones have an entry, and a folder without a chosen app is left out"""
        self.assertEqual(len(KEYS), 10)
        for number in range(1, 1024):
            choice = [key for place, key in enumerate(KEYS) if number >> place & 1]
            want = headunit.wanted(self.package[1], choice)
            self.assertEqual('NbtCarInfo4/NbtCarInfo4.xml' in want, 'info' in choice)
            self.assertEqual('NbtSnowRain4/nbt-snow-rain' in want, 'snow' in choice)
            menu = want.get(headunit.PAGES)
            self.assertEqual(menu is not None, bool(set(choice) - {'info', 'snow'}))
            if menu:
                texts = re.findall(rb'text="Entry(\w+)"', menu)
                self.assertEqual([text.decode().lower() for text in texts], [key for key in KEYS[1:9] if key in choice])
                # nothing of the others stays: a block without its button would still be in the menu (issue 1)
                self.assertEqual((menu.count(b'<pluginApp'), menu.count(b'</pluginApp>'), menu.count(b'OpenTest')), (len(texts),) * 3)
        self.assertEqual(headunit.wanted(self.package[1], KEYS), self.package[1])

    def test_real_pages(self):
        """the same with the real menu, if it was built: the whole block of an entry goes and nothing else, and the file stays good XML"""
        real = Path(app.PACKAGE)
        if not (real / 'package.json').exists():
            self.skipTest('run make_package.py first')
        files = headunit.load_package(real)[1]
        whole = xml.etree.ElementTree.fromstring(files[headunit.PAGES])
        buttons = lambda tree: [button.get('text') for button in tree.iter('entryButton')]
        self.assertEqual(buttons(whole), ['Entry' + name.decode() for name in NAMES])
        text = lambda app: xml.etree.ElementTree.tostring(app).strip()
        blocks = {app.find('entryButton').get('text'): text(app) for app in whole}
        for number in range(2, 512, 2):
            choice = [key for place, key in enumerate(KEYS) if number >> place & 1]
            gone = {'Entry' + item.entry for item in headunit.APPS if item.entry and item.key not in choice}
            tree = xml.etree.ElementTree.fromstring(headunit.wanted(files, choice)[headunit.PAGES])
            self.assertEqual(buttons(tree), [text for text in buttons(whole) if text not in gone])
            self.assertEqual([text(app) for app in tree], [block for name, block in blocks.items() if name not in gone])

    def test_choose_change_and_take_back(self):
        self.install('flap', 'info')
        self.assert_installed('flap', 'info')
        self.car.plugin('NbtCarControl4/test.passed').write_text('N55\n')
        self.car.plugin('NbtCarControl4/flap.electric').write_text('1\n')
        self.car.plugin('NbtCarControl4/proven').write_text('1\n')
        state = self.look()
        self.assertEqual((state.on, state.same, state.hidden), (['info', 'flap'], ['info', 'flap'], []))
        self.install('drive', 'filter')                             # Car Info goes, and the rows of the menu change
        extra = ('NbtCarControl4/test.passed', 'NbtCarControl4/flap.electric')      # the same program: its test still counts
        self.assert_installed('drive', 'filter', extra=extra)
        self.assertIn('Removed: Car Info', self.report.lines)
        self.install('info')
        self.assert_installed('info')

    def test_same_again_copies_nothing(self):
        self.install(*KEYS)
        self.car.commands.clear()
        self.install(*KEYS)
        self.assertFalse([command for command in self.car.commands if '.new' in command])
        self.assert_installed(*KEYS)

    def test_update(self):
        self.install('info', 'tune')
        for name in ('NbtCarInfo4/crashed', 'NbtCarInfo4/loading', 'NbtCarInfo4/bars', 'NbtCarControl4/test.passed', 'NbtCarControl4/proven', 'NbtCarControl4/showing'):
            self.car.plugin(name).write_text('1\n')
        newer = self.new_package('1.1 test', 'newer')
        state = headunit.look(self.unit(), newer[1])
        self.assertEqual((state.on, state.same), (['info', 'tune'], []))
        self.assertTrue(any('switched itself off' in note for note in state.notes))
        self.install('info', 'tune', package=newer)
        self.assert_installed('info', 'tune', package=newer, extra=('NbtCarInfo4/bars',))       # another program: the test has to pass again

    def test_update_from_01(self):
        """0.1 had one entry, Car Control, with a row for each app: those that were chosen stay chosen, and so do the owner's settings"""
        self.install('info', 'flap', 'tune')
        old = OLD_MENU
        for row in (b'OpenDrive', b'OpenFilter'):
            old = re.sub(rb'[^\n]*text="%s"[^\n]*\n' % row, b'', old)
        self.car.plugin('NbtCarControl4/NbtCarControl4.xml').write_bytes(old)
        for name in ('test.passed', 'flap.electric', 'tune.2', 'proven'):
            self.car.plugin('NbtCarControl4/' + name).write_text('1\n')
        state = self.look()
        self.assertEqual((state.on, state.same), (['info', 'flap', 'tune'], ['info']))
        self.install(*state.on)
        # here the program is the same as before, so its test still counts
        self.assert_installed('info', 'flap', 'tune', extra=['NbtCarControl4/' + name for name in ('test.passed', 'flap.electric', 'tune.2')])

    def test_switched_off_by_hand(self):
        self.install('info', 'tune')
        self.car.plugin('NbtCarInfo4/off').write_text('1\n')
        self.car.plugin('NbtCarControl4/on').unlink()
        state = self.look()
        self.assertEqual((state.on, state.hidden), ([], ['info', 'tune']))
        self.assertIn('Switched on again: Car Info, Engine tuning', app.question(state, ['info', 'tune']))
        self.install('info', 'tune')
        self.assert_installed('info', 'tune')

    def test_snow_and_rain(self):
        """the owner's own switch and choices stay with an update, the count of failed starts does not; 'off' put there by hand goes"""
        self.install('snow')
        self.assert_installed('snow')
        for name in ('falling', 'amount.heavy', 'trying', 'off'):
            self.car.plugin('NbtSnowRain4/' + name).write_text('2\n')
        self.assertEqual(self.look().hidden, ['snow'])
        self.install('snow', 'info')
        self.assert_installed('snow', 'info', extra=('NbtSnowRain4/falling', 'NbtSnowRain4/amount.heavy'))
        self.assertEqual(self.look().on, ['info', 'snow'])
        self.assertNotIn('can change', app.question(self.look(), ['info', 'snow']))
        self.install('info')
        self.assert_installed('info')

    def test_nothing_chosen(self):
        for choice in ((), ('info', 'other')):
            with self.assertRaisesRegex(Problem, 'choose at least one'):
                self.install(*choice)
        self.assertEqual(self.car.commands, [])

    def test_question(self):
        state = headunit.State()
        state.on, state.same = ['info', 'flap', 'drive'], ['info']
        text = app.question(state, ['info', 'flap', 'filter'])
        for line in ('New: Diesel particulate filter', 'Updated: Exhaust flap', 'Stays as it is: Car Info', 'REMOVED: xDrive', '%s can change something in the car' % headunit.titles(['flap', 'filter'])):
            self.assertIn(line, text)
        self.assertNotIn('can change', app.question(state, ['info', 'turbo']))
        self.assertIn('Diesel particulate filter can change', app.question(state, ['info', 'filter']))


class Safety(Base):
    def refused(self, text, *choice, **options):
        before = self.car.files()
        with self.assertRaisesRegex(Problem, text):
            self.install(*(choice or KEYS), **options)
        self.assertEqual(self.car.files(), before)

    def test_other_head_units(self):
        name = self.car.root / 'uname'
        name.write_text('Linux car 3.1\n')
        self.refused('not a BMW head unit')
        name.write_text('QNX hu-jacinto 6.5.0\n')
        self.car.path('/fs/sda0/opt/hmi/ID4').rename(self.car.path('/fs/sda0/opt/hmi/ID5'))
        self.refused('does not run iDrive 4')

    def test_stopped_by_the_person(self):
        self.refused('Nothing was changed', agree=lambda state: False)

    def test_full_disk(self):
        self.car.free(1300)
        self.refused('is full')
        self.car.free(2000)
        self.install(*KEYS)

    def test_folder_of_somebody_else(self):
        self.car.plugin('NbtCarControl4').mkdir(parents=True)
        self.car.plugin('NbtCarControl4/mine').write_text('x')
        self.refused('not from this project')
        with self.assertRaisesRegex(Problem, 'Nothing of this project'):
            headunit.uninstall(self.unit(), self.report)

    def test_damaged_copy(self):
        self.install(*KEYS)
        newer = self.new_package('1.1 test', 'newer')
        self.car.damage = lambda command, data: data[:-1] + b'?' if 'NbtCarControl4_ALL_Images' in command and data else data
        self.refused('not the same as the original', package=newer)
        self.assert_installed(*KEYS)

    def test_cable_pulled_while_copying(self):
        self.install(*KEYS)
        newer = self.new_package('1.1 test', 'newer')
        self.car.pull = lambda command: command.startswith('cat > ') and 'NbtCarControl4_ALL_Texts.zip.new' in command
        with self.assertRaises(Problem):
            self.install(*KEYS, package=newer)
        left = {name: data for name, data in self.ours().items() if not name.endswith('.new')}
        self.assertEqual({name: left[name] for name in FILES}, self.package[1])
        self.car.pull = lambda command: False
        self.install(*KEYS, package=newer)
        self.assert_installed(*KEYS, package=newer)

    def test_manifest_comes_last(self):
        self.install(*KEYS)
        moves = [command.split("/")[-1].strip("'") for command in self.car.commands if ' mv -f ' in command]
        self.assertEqual(len(moves), 17)
        self.assertEqual((moves[4], moves[10], moves[-1]), ('NbtCarInfo4.manifest', 'NbtCarControl4.manifest', 'NbtSnowRain4.manifest'))

    def test_wrong_password(self):
        with self.assertRaisesRegex(Problem, 'did not accept the password'):
            self.unit('wrong')

    def test_remove(self):
        self.install(*KEYS)
        self.car.commands.clear()
        headunit.uninstall(self.unit(), self.report)
        self.assertEqual(self.car.files(), self.before)
        self.assertFalse(self.car.path(PLUGINS).exists())
        removals = [command for command in self.car.commands if 'rm ' in command]
        self.assertIn('NbtCarInfo4.manifest', removals[0])

    def test_remove_leaves_android_auto(self):
        self.install('info')
        self.car.plugin('NbtAad4').mkdir()
        self.car.plugin('NbtAad4/aa.sh').write_text('theirs')
        headunit.uninstall(self.unit(), self.report)
        self.assertEqual(set(self.ours()), {'.installed-by-nbt-aad', 'NbtAad4/aa.sh'})

    def test_damaged_package(self):
        for name in ('package.json', FILES[0]):
            folder = self.folder / 'bad'
            shutil.copytree(self.folder / 'package', folder)
            (folder / name).write_bytes((folder / name).read_bytes()[:-1])
            with self.assertRaises(Problem):
                headunit.load_package(folder)
            shutil.rmtree(folder)

    def test_make_refuses(self):
        built = build_output(self.folder / 'mixed', '1.0', {'NbtCarInfo4': '0.9'})
        with self.assertRaisesRegex(SystemExit, 'different versions'):
            make_package.make(built, built, built, self.folder / 'none')
        built = build_output(self.folder / 'pc', '1.0')
        (built / FILES[0]).write_bytes(b'MZ a program for Windows')
        with self.assertRaisesRegex(SystemExit, 'ARM'):
            make_package.make(built, built, built, self.folder / 'none')


class EngineAndGearbox(Base):
    def ask(self):
        return headunit.detect(self.unit(), self.report, self.package[1], 'NBTevo_X')

    def test_a_car_that_answers(self):
        self.says()
        car = self.ask()
        self.assertEqual((car.software, car.engine(), car.gearbox(), car.drive()), ('NBTevo_X', 'Petrol, B38, B48 or B58', 'automatic', 'no xDrive found'))
        self.assertEqual([key for key in KEYS if car.misfit(key)], ['drive', 'filter'])
        self.assertEqual((car.misfit('drive'), car.misfit('filter'), car.misfit('info')), ('Not for this car', 'Not for this engine', ''))
        self.assertEqual(self.car.asked, [self.package[1]['NbtCarControl4/nbt-car-control']])
        there = [command for command in self.car.commands if 'nbt-car-who' in command]
        self.assertEqual(there, ['cat > /net/hu-omap/dev/shmem/nbt-car-who', 'on -f /net/hu-omap chmod 755 /dev/shmem/nbt-car-who',
                                 'on -f /net/hu-omap /dev/shmem/nbt-car-who --who ' + PLUGINS + '/NbtCarControl4', 'rm -f /net/hu-omap/dev/shmem/nbt-car-who'])
        self.assertIn('engine 0F2428, gearbox 0F14B8, brakes 0F1860', '\n'.join(self.report.lines))
        self.assertIn('Not for this car, as far as we know: xDrive, Diesel particulate filter.', self.report.lines)
        self.assertEqual(self.car.files(), self.before)

    def test_other_cars(self):
        self.says(case='0F1480 known', gearbox='silent', fits={'drive': 'no', 'gearbox': 'no'})
        car = self.ask()
        self.assertEqual((car.gearbox(), car.drive(), car.misfit('gearbox')), ('no automatic gearbox found', 'xDrive', 'No automatic gearbox found'))
        self.says(case='000000 other', gearbox='000000 other', refused='case 31', fits={'gearbox': 'unknown'})      # refused: that is no xDrive
        car = self.ask()
        self.assertEqual((car.engine(), car.gearbox(), car.drive()), ('Petrol, B38, B48 or B58', 'not known', 'not known'))
        self.assertIn('Their numbers: engine 0F2428, brakes 0F1860.', self.report.lines)
        self.says(case='silent', refused='case 25')
        self.assertEqual(self.ask().drive(), 'no xDrive found')
        self.says(engine='000000 other', gearbox='000000 other', brakes='silent', name='', fits=dict.fromkeys(KEYS[1:9], 'unknown'))
        self.report.lines.clear()
        self.assertEqual((self.ask().engine(), self.report.lines), ('not known', ['Engine: not known. Gearbox: not known. Drive: no xDrive found.']))
        self.says(engine='0F9999 other', gearbox='0F1111 other', name='', fits=dict.fromkeys(KEYS[1:9], 'unknown'))
        car = self.ask()
        self.assertEqual((car.engine(), car.gearbox(), [key for key in KEYS if car.misfit(key)]), ('not in our list (0F9999)', 'not in our list (0F1111)', []))
        self.assertTrue(any('not in our list yet' in line for line in self.report.lines))

    def test_no_answer(self):
        """ignition off, no way to the car, one of our pages open, a program that does not run or ends too early: nothing is known, and nothing fails"""
        whole = self.says()
        for said, text in (('who: way most\nwho: engine silent\nwho: fits flap unknown\nwho: end\n', 'ignition'), ('who: way none\nwho: end\n', 'ignition'),
                           ('who: way busy\nwho: end\n', 'Leave it'), ('', 'ignition'), (whole[:-9], 'ignition'), ('who:\nwho: \nwho: end', 'ignition'), ('\x00\xff who: x', 'ignition')):
            (self.car.root / 'who').write_text(said, encoding='utf-8')
            self.report.lines.clear()
            car = self.ask()
            self.assertEqual((car.reached, car.engine(), car.gearbox(), car.drive(), [key for key in KEYS if car.misfit(key)]), (False, 'not known', 'not known', 'not known', []), said)
            self.assertEqual(len(self.report.lines), 1)
            self.assertIn(text, self.report.lines[0])

    def test_cable_pulled(self):
        self.pulled = True
        for word in ('cat > /net/hu-omap/dev/shmem', '--who', 'chmod 755 /dev/shmem'):
            self.car.pull = lambda command: word in command
            with self.assertRaises(Problem):
                self.ask()

    def test_in_the_logs(self):
        said = self.says()
        self.report.car = self.ask()
        headunit.save_logs(self.unit(), self.report, self.folder / 'logs.zip')
        with zipfile.ZipFile(self.folder / 'logs.zip') as logs:
            self.assertEqual(logs.read('engine-and-gearbox.txt').decode().split(), said.split())


class RestartAndLogs(Base):
    def test_restart(self):
        with self.assertRaisesRegex(Problem, 'was not found'):
            headunit.restart(self.unit(), self.report)
        tool = self.car.root / 'jacinto/opt/car/bin/OnOffDSICommander'
        tool.parent.mkdir(parents=True)
        tool.write_text('#!/bin/sh\necho "commander-$1" >> "$ROOT/calls"\n')
        tool.chmod(0o755)
        (self.car.root / 'programs').write_text('123 /opt/swdl/swdlMain\n')
        with self.assertRaisesRegex(Problem, 'software update'):
            headunit.restart(self.unit(), self.report)
        self.assertEqual(self.car.calls(), [])
        (self.car.root / 'programs').unlink()
        headunit.restart(self.unit(), self.report)
        self.assertEqual(self.car.calls(), ['commander-ecureset'])
        tool.write_text('#!/bin/sh\necho no >&2\nexit 3\n')
        with self.assertRaisesRegex(Problem, 'did not restart'):
            headunit.restart(self.unit(), self.report)

    def test_restart_with_android_auto(self):
        """its script stops its programs first"""
        self.car.plugin('NbtAad4').mkdir(parents=True)
        self.car.plugin('NbtAad4/aa.sh').write_text('')
        headunit.restart(self.unit(), self.report)
        self.assertEqual(self.car.calls(), ['reboot'])
        (self.car.root / 'answer-reboot').write_text('stop failed: no reboot\n')
        with self.assertRaisesRegex(Problem, 'did not restart'):
            headunit.restart(self.unit(), self.report)

    def test_logs(self):
        self.install('info', 'flap')
        self.car.path('/dev/shmem/nbt-car-control.log').write_text('CMD 12\nVIN WBA00000000000000 at 00:11:22:33:44:55\npassword=secret\n')
        self.car.path('/dev/shmem/other.log').write_text('not ours')
        target = self.folder / 'logs.zip'
        headunit.save_logs(self.unit(), self.report, target)
        with zipfile.ZipFile(target) as logs:
            self.assertEqual(sorted(logs.namelist()), ['nbt-car-control.log', 'overview.txt'])
            text = logs.read('nbt-car-control.log').decode()
            overview = logs.read('overview.txt').decode()
        self.assertIn('CMD 12', text)
        for private in ('WBA0000', '00:11:22', 'secret', PASSWORD):
            self.assertNotIn(private, text + overview)
        self.assertIn('Entries: flap\n', overview.replace('\r', ''))
        self.assertIn('NBTevo_D15252I', overview)


class Door:
    """something with an open SSH port that says this, and remembers what it was told"""

    def __init__(self, address, says, port=0):
        self.heard, self.visits, self.says = b'', 0, says
        self.door = socket.create_server((address, port))
        self.port = self.door.getsockname()[1]
        threading.Thread(target=self.serve, daemon=True).start()

    def serve(self):
        while True:
            try:
                visitor = self.door.accept()[0]
            except OSError:
                return
            self.visits += 1
            with visitor:
                visitor.settimeout(5)
                try:
                    visitor.sendall(self.says)
                    while part := visitor.recv(1000):
                        self.heard += part
                except OSError:
                    pass


class Search(unittest.TestCase):
    """The search for the head unit's address. The cable is this PC's own network 127.0.x.x"""
    CABLE = ('127.0.0.1', 7)

    def setUp(self):
        for name, value in (('NET', '127.0.'), ('USUAL', ('127.0.199.99', '127.0.199.119')), ('neighbours', lambda index: [])):
            patch = mock.patch.object(finder, name, value)
            patch.start()
            self.addCleanup(patch.stop)

    def door(self, address, says=QNX.encode() + b'\r\n', port=0):
        door = Door(address, says, port)
        self.addCleanup(door.door.close)
        patch = mock.patch.object(finder, 'PORT', door.port)
        patch.start()
        self.addCleanup(patch.stop)
        return door

    def test_usual_address(self):
        door = self.door('127.0.199.99')
        self.assertEqual(finder.choose(finder.near(self.CABLE)), ('127.0.199.99', 'Head unit found at 127.0.199.99'))
        time.sleep(0.2)
        self.assertEqual((door.visits, door.heard), (1, b''))       # one look, and not a byte was sent

    def test_not_far_from_it(self):
        self.door('127.0.199.7')
        self.assertEqual(finder.choose(finder.near(self.CABLE))[0], '127.0.199.7')

    def test_one_that_answered_before(self):
        self.door('127.0.44.5')
        self.assertEqual(finder.near(self.CABLE), [])
        with mock.patch.object(finder, 'neighbours', lambda index: ['127.0.44.5'] if index == 7 else []):
            self.assertEqual(finder.choose(finder.near(self.CABLE))[0], '127.0.44.5')

    def test_anywhere(self):
        self.door('127.0.2.200')
        parts = []
        self.assertEqual(finder.choose(finder.everywhere(self.CABLE, progress=parts.append))[0], '127.0.2.200')
        self.assertEqual(parts[0], 0)
        self.assertLess(len(parts), 8)                              # it stops where it finds one

    def test_all_addresses(self):
        with mock.patch.object(finder, 'knock_all', lambda own, addresses, *_: addresses):
            tried = finder.everywhere(self.CABLE)
        self.assertEqual((len(tried), len(set(tried)), tried[0], tried[-1]), (65533, 65533, '127.0.0.2', '127.0.255.254'))

    def test_stopped(self):
        self.door('127.0.2.200')
        self.assertEqual(finder.everywhere(self.CABLE, lambda: True), [])

    def test_another_computer(self):
        """a PC with SSH on the same cable is told, but not filled in: the password must not go there"""
        first = self.door('127.0.199.20', b'SSH-2.0-OpenSSH_for_Windows_9.5\r\n')
        address, text = finder.choose(finder.near(self.CABLE))
        self.assertEqual(address, '')
        self.assertIn('127.0.199.20, but it does not look like', text)
        self.door('127.0.199.30', port=first.port)
        self.assertEqual(finder.choose(finder.near(self.CABLE))[0], '127.0.199.30')

    def test_two_head_units(self):
        first = self.door('127.0.199.99')
        self.door('127.0.199.119', port=first.port)
        address, text = finder.choose(finder.near(self.CABLE))
        self.assertEqual(address, '')
        self.assertIn('More than one answers: 127.0.199.99, 127.0.199.119', text)

    def test_strange_answers(self):
        for says in (b'', b'\x1b]0;\xff\x00' * 500 + b'\n', b'x' * 70000):
            door = self.door('127.0.199.8', says)

            with mock.patch.object(finder, 'USUAL', ('127.0.199.8',)):
                found = finder.near(self.CABLE) if says else []
            if says:
                self.assertTrue(set(found[0][1]) <= set(map(chr, range(32, 127))) and len(found[0][1]) <= 80)
            door.door.close()

    @unittest.skipUnless(sys.platform == 'win32', 'reads the tables of Windows')
    def test_tables_of_windows(self):
        """only a wired network without a router, with its cable in; and on it only what really answered"""
        def line(address, index, state=1):
            return struct.pack('<4sIIIIHH', socket.inet_aton(address), index, 0, 0, 0, 0, state)

        def seen(address, index, kind=3, hardware=b'\x02\0\0\0\0\x01'):
            return struct.pack('<II8s4sI', index, len(hardware), hardware, socket.inet_aton(address), kind)
        places = [line('192.168.1.5', 3), line('169.254.10.1', 4), line('169.254.20.1', 5, 9), line('169.254.30.1', 6), line('169.254.40.1', 8)]
        devices = [seen('169.254.1.1', 4), seen('169.254.1.2', 4, 2), seen('169.254.1.3', 9), seen('169.254.1.4', 4, hardware=bytes(6)),
                   seen('169.254.255.255', 4, 4), seen('224.0.0.22', 4, 4), seen('192.168.1.1', 4)]
        tables = {'GetIpAddrTable': places, 'GetIpNetTable': devices}
        self.assertTrue(finder.windows_table('GetIpAddrTable'))     # the real one can be read
        self.assertIn('127.0.0.1', [socket.inet_ntoa(row[0]) for row in finder.rows(finder.windows_table('GetIpAddrTable'), '<4sIIIIHH')])
        with mock.patch.object(finder, 'NET', '169.254.'), \
                mock.patch.object(finder, 'windows_table', lambda name: struct.pack('<I', len(tables[name])) + b''.join(tables[name])), \
                mock.patch.object(finder, 'adapter_type', {4: 6, 5: 6, 6: 71, 8: 53}.get):
            self.assertEqual(finder.cables(), [('169.254.10.1', 4)])
            self.assertEqual(self.real_neighbours(4), ['169.254.1.1'])

    real_neighbours = staticmethod(finder.neighbours)


class WindowTest(Base):
    def setUp(self):
        super().setUp()
        try:
            import tkinter
            tkinter.Tk().destroy()
        except Exception as error:
            self.skipTest('no screen: %s' % error)
        real, port = self.real, _ = headunit.HeadUnit, self.car.port
        for place, name, value in ((finder, 'cables', lambda: []), (app, 'PACKAGE', self.folder / 'package'),       # never search a real network
                                   (headunit, 'HeadUnit', lambda host, password, _=0: real(host, password, port))):
            patch = mock.patch.object(place, name, value)
            patch.start()
            self.addCleanup(patch.stop)
        app.KEPT.append(app.Window())
        self.window = app.KEPT[-1]
        self.window.boxes, self.asked, self.no = mock.Mock(), [], ()
        self.window.boxes.askyesno.side_effect = lambda title, text, **_: self.asked.append((title, text)) or title not in self.no
        self.addCleanup(self.window.close)
        self.window.host.delete(0, 'end')
        self.window.host.insert(0, '127.0.0.1')

    def job(self, name):
        self.asked.clear()
        self.window.start(name)
        self.until(lambda: not self.window.busy)
        return self.window.status['text'], self.window.text.get('1.0', 'end')

    def until(self, ready):
        ends = time.monotonic() + 60
        while not ready() and time.monotonic() < ends:
            self.window.root.update()
            time.sleep(0.01)
        self.assertTrue(ready())

    def shown(self):
        return {key: (self.window.chosen[key].get(), self.window.states[key]['text']) for key in KEYS}

    def test_whole_way(self):
        window = self.window
        window.start('connect')                                     # without a password nothing starts
        self.assertFalse(window.busy)
        window.password.insert(0, PASSWORD)
        self.assertEqual(window.main['state'], 'disabled')          # first look what is there
        window.start('install')
        self.assertFalse(window.busy)
        status, text = self.job('connect')
        self.assertEqual(status, 'Done', text)
        self.assertIn('nothing of this project', text)
        self.assertEqual(self.car.files(), self.before)
        self.assertEqual(self.shown(), dict.fromkeys(KEYS, (False, 'Not installed')))
        self.assertEqual(window.main['state'], 'normal')
        self.job('install')                                         # nothing is switched on
        self.assertIn('at least one', window.boxes.showinfo.call_args[0][1])

        window.switches['info'].invoke()
        window.switches['tune'].invoke()
        self.no = ('Please check',)
        self.assertEqual(self.job('install')[0], 'Stopped')
        self.assertEqual(self.car.files(), self.before)
        self.no = ('Is the car parked?',)
        status, text = self.job('install')
        self.assertEqual((status, [title for title, _ in self.asked]), ('Done', ['Please check', 'Is the car parked?']), text)
        self.assertIn('New: Car Info, Engine tuning', self.asked[0][1])
        self.assert_installed('info', 'tune')
        self.assertEqual(self.car.calls(), [])                      # without a yes there is no restart
        self.assertEqual(self.shown()['tune'], (True, 'Installed'))
        self.assertEqual(self.shown()['flap'], (False, 'Not installed'))
        self.assertNotIn(PASSWORD, text)

        self.car.plugin('NbtAad4').mkdir()
        self.car.plugin('NbtAad4/aa.sh').write_text('')
        self.no = ()
        window.switches['info'].invoke()
        self.job('install')
        self.assertIn('REMOVED: Car Info', self.asked[0][1])
        self.assertEqual(self.car.calls(), ['reboot'])
        self.assertEqual(self.job('uninstall')[0], 'Done')
        self.assertEqual(self.shown()['tune'][1], 'Not installed')
        self.assertEqual(set(self.ours()), {'.installed-by-nbt-aad', 'NbtAad4/aa.sh'})

    def test_words_after_installing(self):
        """the connection test is named only where there is one"""
        self.car.plugin('NbtAad4').mkdir(parents=True)
        self.car.plugin('NbtAad4/aa.sh').write_text('')
        self.window.password.insert(0, PASSWORD)
        self.job('connect')
        self.window.switches['snow'].invoke()
        text = self.job('install')[1]
        self.assertIn('Vehicle information', text)
        self.assertNotIn('connection test', text)
        self.window.switches['flap'].invoke()
        self.assertIn('Start with the connection test', self.job('install')[1])

    def test_switched_itself_off(self):
        self.install('info', 'snow')
        self.car.plugin('NbtSnowRain4/crashed').write_text('1\n')
        self.window.password.insert(0, PASSWORD)
        self.no = ('Is the car parked?',)
        self.job('connect')
        self.assertEqual((self.shown()['snow'], self.shown()['info']), ((True, 'Switched itself off'), (True, 'Installed')))
        self.job('install')
        self.assertIn('Gets a new try: Snow and rain\nStays as it is: Car Info', self.asked[0][1])
        self.assertEqual(self.shown()['snow'], (True, 'Installed'))

    def test_connect_sets_the_switches(self):
        self.install('drive', 'filter')
        self.window.password.insert(0, PASSWORD)
        self.window.switches['info'].invoke()
        self.job('connect')
        self.assertEqual([key for key, (on, _) in self.shown().items() if on], ['drive', 'filter'])

    def test_engine_and_gearbox(self):
        """after Connect the window says which car it is, and which apps are not for it. They can be chosen all the same"""
        window = self.window
        facts = lambda: [right['text'] for _, right in window.facts.values()]
        self.assertEqual(facts(), [''] * 4)
        self.says()
        window.password.insert(0, PASSWORD)
        status, text = self.job('connect')
        self.assertEqual((status, facts()), ('Done', ['NBTevo_D15252I', 'Petrol, B38, B48 or B58', 'Automatic', 'No xDrive found']), text)
        self.assertEqual(self.car.files(), self.before)
        self.assertEqual([self.shown()[key][1] for key in ('flap', 'drive', 'filter', 'turbo')], ['Not installed', 'Not for this car', 'Not for this engine', 'Not installed'])
        for key in ('turbo', 'filter'):
            window.switches[key].invoke()
        self.no = ('Is the car parked?',)
        self.assertEqual(self.job('install')[0], 'Done')
        self.assertIn('Probably not for this car: Diesel particulate filter.', self.asked[0][1])
        self.assertEqual([self.shown()[key][1] for key in ('drive', 'filter', 'turbo')], ['Not for this car', 'Installed, not for this car', 'Installed'])
        self.assertEqual(len(self.car.asked), 1)                    # at Connect, and not again for the installation
        self.says(case='0F1480 known', fits={'drive': 'yes'})
        self.job('connect')
        self.assertEqual((facts()[3], self.shown()['drive'][1]), ('xDrive', 'Not installed'))         # written as BMW writes it
        (self.car.root / 'who').write_text('who: way most\nwho: engine silent\nwho: end\n')      # the ignition is off now: nothing is claimed
        self.assertIn('ignition', self.job('connect')[1])
        self.assertEqual((facts()[1:], self.shown()['filter'][1], self.shown()['drive'][1]), (['Not known'] * 3, 'Installed', 'Not installed'))

    def test_restart_failed(self):
        self.window.password.insert(0, PASSWORD)
        self.job('connect')
        self.window.switches['info'].invoke()
        status, text = self.job('install')
        self.assertEqual(status, 'Stopped')
        self.assertIn('It is installed, but the head unit was not restarted', text)
        self.assertEqual(self.shown()['info'], (True, 'Installed'))

    def test_wrong_password(self):
        self.window.password.insert(0, 'wrong')
        status, text = self.job('connect')
        self.assertEqual(status, 'Stopped')
        self.assertIn('did not accept the password', text)
        self.assertEqual(self.window.main['state'], 'disabled')

    def test_address_fills_itself_in(self):
        window = self.window
        with mock.patch.object(finder, 'cables', lambda: [('169.254.1.1', 7)]), \
                mock.patch.object(finder, 'near', lambda cable, stopped: [('169.254.8.8', QNX)]):
            window.search()
            self.until(lambda: 'you typed another address' in window.hint['text'])
            self.assertEqual(window.host.get(), '127.0.0.1')        # a typed one stays
            window.host.delete(0, 'end')
            window.search()
            self.until(lambda: window.host.get() == '169.254.8.8')

    def found_at(self, address):
        """the search finds a head unit there"""
        for name, value in (('cables', lambda: [('169.254.1.1', 7)]), ('near', lambda cable, stopped: [(address, QNX)] if address else []),
                            ('everywhere', lambda *_: [])):
            patch = mock.patch.object(finder, name, value)
            patch.start()
            self.addCleanup(patch.stop)

    def guess(self, address='127.0.0.1'):
        """the address in the window is the installer's guess, not typed"""
        self.window.filled = address

    def test_connects_by_itself(self):
        """Connect is pressed first, the cable comes later"""
        window = self.window
        self.guess()
        window.password.insert(0, PASSWORD)
        with self.nobody_opens() as tries:
            for count in (1, 2):                                    # a second press tries it again, and then it waits again
                window.start('connect')
                self.assertTrue(window.busy)
                self.until(lambda: window.waiting and not window.busy)
                self.assertEqual(len(tries), count)
        self.assertIn('by itself', window.status['text'])
        self.assertIn('No connection to 127.0.0.1', window.text.get('1.0', 'end'))
        self.found_at('127.0.0.1')
        self.until(lambda: window.connected and not window.busy)
        self.assertEqual((window.status['text'], window.host.get(), window.waiting), ('Done', '127.0.0.1', False))

    @contextlib.contextmanager
    def nobody_opens(self):
        tries = []

        def call(host, password, port=0):
            tries.append(host)
            raise headunit.Nobody('No connection to %s' % host)
        with mock.patch.object(headunit, 'HeadUnit', call):
            yield tries

    def test_found_at_another_address(self):
        """nobody opens at the usual address, and the search finds the head unit at another one"""
        window = self.window
        window.host.delete(0, 'end')
        window.host.insert(0, '127.0.0.9')
        self.guess('127.0.0.9')
        window.password.insert(0, PASSWORD)
        here = headunit.HeadUnit

        def only_one(host, password, port=0):
            if host != '127.0.0.1':
                raise headunit.Nobody('No connection')
            return here(host, password)
        self.found_at('127.0.0.1')
        with mock.patch.object(headunit, 'HeadUnit', only_one):
            window.start('connect')
            self.until(lambda: window.connected and not window.busy)
        self.assertEqual((window.host.get(), window.status['text']), ('127.0.0.1', 'Done'))

    def test_a_closed_door(self):
        """nobody: only if the address does not open. Somebody who opens and is no head unit is a fault to show"""
        with socket.create_server(('127.0.0.1', 0)) as door:
            port = door.getsockname()[1]
        with self.assertRaises(headunit.Nobody):
            self.real('127.0.0.1', PASSWORD, port)
        other = Door('127.0.0.1', b'HTTP/1.1 400 Bad Request\r\n\r\n' * 200)
        self.addCleanup(other.door.close)
        with self.assertRaises(Problem) as caught:
            self.real('127.0.0.1', PASSWORD, other.port)
        self.assertNotIsInstance(caught.exception, headunit.Nobody)

    def test_connects_with_a_password_that_is_there(self):
        window = self.window
        self.guess()
        window.password.insert(0, PASSWORD)
        window.typed -= 60
        self.found_at('127.0.0.1')
        window.search()
        self.until(lambda: window.connected and not window.busy)

    def test_not_while_typing_and_a_wrong_password_only_once(self):
        window = self.window
        self.guess()
        starts, real = [], window.start
        window.start = lambda job: (starts.append(job), real(job))
        window.password.insert(0, 'wro')
        window.typed += 60                                          # as if a key had just been pressed
        self.found_at('127.0.0.1')
        window.search()
        self.until(lambda: window.known)
        self.assertEqual(starts, [])
        window.password.insert('end', 'ng')
        window.typed = 0
        window.search()
        self.until(lambda: starts and not window.busy)
        self.until(lambda: window.known and 'found at' in window.hint['text'])
        for _ in range(60):
            window.root.update()
            time.sleep(0.01)
        self.assertEqual(starts, ['connect'])
        self.assertIn('did not accept the password', window.text.get('1.0', 'end'))

    def test_another_car_on_the_cable(self):
        """what we filled in does not answer any more: the search begins again and finds the other address"""
        window = self.window
        window.host.delete(0, 'end')
        window.host.insert(0, '127.0.0.9')
        self.guess('127.0.0.9')
        window.known = True
        window.password.insert(0, PASSWORD)
        window.typed -= 60
        here = headunit.HeadUnit

        def only_one(host, password, port=0):
            if host != '127.0.0.1':
                raise headunit.Problem('No connection')
            return here(host, password)
        self.found_at('127.0.0.1')
        with mock.patch.object(headunit, 'HeadUnit', only_one):
            window.start('connect')
            self.until(lambda: window.connected and not window.busy)
        self.assertEqual(window.host.get(), '127.0.0.1')

    def test_connect_does_not_wait_for_the_search(self):
        """the address in the window is tried at once, whatever the search says (issue 11)"""
        window = self.window
        self.guess()
        window.password.insert(0, PASSWORD)
        self.found_at('')                                           # a cable, but the search finds nobody on it
        window.search()
        self.until(lambda: 'No head unit found' in window.hint['text'])
        window.start('connect')
        self.assertTrue(window.busy)
        self.until(lambda: not window.busy)
        self.assertTrue(window.connected)

    def test_a_pc_that_cannot_search(self):
        window = self.window
        self.guess()
        window.password.insert(0, PASSWORD)
        with mock.patch.object(finder, 'cables', mock.Mock(side_effect=OSError)), self.nobody_opens() as tries:
            window.start('connect')
            self.until(lambda: window.known is None and window.status['text'] == 'Stopped')         # once more after the search, then it says so
            self.assertEqual((len(tries), window.waiting, window.busy), (2, False, False))
        self.assertEqual(self.job('connect')[0], 'Done')

    def test_room_for_messages(self):
        """also on a small laptop screen there is room for what the installer has to say"""
        for height, room in ((1080, 180), (768, 90)):
            with mock.patch('tkinter.Misc.winfo_screenheight', lambda _, height=height: height):
                app.KEPT.append(app.Window())
            window = app.KEPT[-1]
            self.addCleanup(window.close)
            for _ in range(20):
                window.root.update()
                time.sleep(0.01)
            self.assertGreaterEqual(window.text.winfo_height(), window.px(room))

    def test_switches_rest_while_a_job_runs(self):
        switch = self.window.switches['info']
        self.window.free(False)
        switch.invoke()
        self.assertFalse(self.window.chosen['info'].get())
        self.window.free(True)
        switch.invoke()
        self.assertTrue(self.window.chosen['info'].get())
        self.until(lambda: not switch.waits)
        self.assertEqual((switch.place, switch.word['text']), (switch.STEPS, 'On'))


class CommandLine(Base):
    def test_install_and_refuse(self):
        options = lambda **more: mock.Mock(**{'job': 'install', 'apps': 'flap,info', 'host': '127.0.0.1', 'port': self.car.port, 'yes': True, **more})
        with mock.patch.object(app, 'PACKAGE', self.folder / 'package'), mock.patch.object(app.getpass, 'getpass', lambda _: PASSWORD), mock.patch('builtins.print'):
            for apps in (None, '', 'flap,wrong'):
                with self.assertRaisesRegex(Problem, 'needs --apps'):
                    app.command_line(options(apps=apps))
            app.command_line(options())
            self.assert_installed('flap', 'info')
            self.assertEqual(self.car.calls(), [])
            app.command_line(options(job='check'))
            app.command_line(options(job='uninstall'))
        self.assertEqual(self.car.files(), self.before)


if __name__ == '__main__':
    unittest.main()

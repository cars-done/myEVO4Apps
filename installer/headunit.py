# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kordoff @ Cars Done
"""What the installer does on an NBT Evo with iDrive 4, over SSH. No window here: see app.py.

SSH ends on the processor hu-jacinto. iDrive and our entries are on hu-omap: its files are under OMAP, and "on -f OMAP CMD" runs a
command there. Everything goes into three folders in iDrive's writable data. Nothing of BMW's is changed."""
import hashlib
import json
import re
import shlex
import time
import zipfile
from pathlib import Path

import paramiko

OMAP = '/net/hu-omap'
DATA = '/fs/sda1/opt/hmi/data/ID4'          # on hu-omap this is also /var/opt/hmi/data/rw
PLUGINS = DATA + '/Plugins'
INFO, CONTROL, SNOW = 'NbtCarInfo4', 'NbtCarControl4', 'NbtSnowRain4'
FOLDERS = (INFO, CONTROL, SNOW)
MARKER = '.installed-by-nbt-aad'            # the same as car-apps.sh's: only folders with it are ours
RAM = '/dev/shmem'
LOGS = ('nbt-car-info.log', 'nbt-car-control-menu.log', 'nbt-car-control.log', 'nbt-snow-rain-menu.log', 'nbt-snow-rain.log')
WHO = RAM + '/nbt-car-who'                 # our program for a moment, to ask the car which engine and gearbox it has: in RAM, and gone afterwards
SOFTWARE = '/fs/sda0/opt/sys/etc/nbt_version.txt'
DISK = '/fs/sda1'                           # where DATA is
SPARE = 1024                                # KB that stay free after copying: settings, and what iDrive writes itself
AA = PLUGINS + '/NbtAad4/aa.sh'             # Android Auto / CarPlay for iDrive 4, if it is there: it knows how to restart with it running
RESTART = ('/opt/car/bin/OnOffDSICommander', '/opt/core/bin/OnOffDSICommander')      # BMW's own, on hu-jacinto


class App:
    """What can be chosen: each is an entry in the menu. entry: its name in the page file that it shares with the others of its folder"""

    def __init__(self, key, title, text, folder, entry=None):
        self.key, self.title, self.text, self.folder, self.entry = key, title, text, folder, entry


APPS = (App('info', 'Car Info', 'Engine speed, speed, torque, temperatures, consumption. Only reads', INFO),
        App('flap', 'Exhaust flap', 'Open, close, automatic. B38 B48 B58 N20 N54 N55 S55 N63 S63 N74', CONTROL, 'Flap'),
        App('drive', 'xDrive', 'All-wheel or rear-wheel drive. Engine lengthwise, automatic gearbox', CONTROL, 'Drive'),
        App('tune', 'Engine tuning', 'Change the map of an MHD, BM3 or MGFlasher tune already in the car', CONTROL, 'Tune'),
        App('filter', 'Diesel particulate filter', 'Diesels: soot, exhaust temperature, asks for a burn-off', CONTROL, 'Filter'),
        App('turbo', 'Turbo', 'Diesel and petrol: boost and its target, air. Only reads', CONTROL, 'Turbo'),
        App('injection', 'Injection', 'Diesel and petrol: rail pressure, quantity, mixture. Only reads', CONTROL, 'Injection'),
        App('battery', 'Battery', 'Diesel and petrol: voltage, current, alternator. Only reads', CONTROL, 'Battery'),
        App('gearbox', 'Gearbox oil', 'Automatic gearbox: temperature, converter clutch. Only reads', CONTROL, 'Gearbox'),
        App('snow', 'Snow and rain', "Falls over iDrive's pages. Off until you switch it on in its own page", SNOW))
KEYS = tuple(app.key for app in APPS)
CHANGES = ('flap', 'drive', 'tune', 'filter')         # can change something in the car

ENTRY = ('lib%s.so', '%s.xml', '%s_ALL_Texts.zip', '%s_ALL_Images.zip', '%s.manifest')
# in the order in which they are switched over: iDrive looks for .manifest, so that one comes last
FILES = ['%s/%s' % (INFO, name % INFO) for name in ENTRY]
FILES += [CONTROL + '/nbt-car-control'] + ['%s/%s' % (CONTROL, name % CONTROL) for name in ENTRY]
FILES += [SNOW + '/nbt-snow-rain'] + ['%s/%s' % (SNOW, name % SNOW) for name in ENTRY]
PAGES = '%s/%s.xml' % (CONTROL, CONTROL)
BLOCK = re.compile(rb' *<pluginApp .*?</pluginApp>\r?\n', re.S)      # one entry with all that belongs to it
PROGRAMS = tuple(name for name in FILES if name.endswith(('.so', '/nbt-car-control', '/nbt-snow-rain')))


class Problem(Exception):
    """Something the person at the laptop has to know. The text is shown as it is."""


class Nobody(Problem):
    """nobody opens at this address"""


def entries(pages, old=True):
    """the keys of the apps that this page file shows. old: also those of 0.1, which were rows of one entry, Car Control"""
    form = b'<entryButton [^\n]* text="Entry%s">' + (b'|<button [^\n]* text="Open%s">' if old else b'')
    return [app.key for app in APPS if app.entry and len(re.findall(form.replace(b'%s', app.entry.encode()), pages)) == 1]


def installed(unit, folder):
    """the keys of the apps in one of our folders on the head unit"""
    if not unit.has('%s/%s/%s.manifest' % (PLUGINS, folder, folder)):
        return []
    if folder != CONTROL:
        return [app.key for app in APPS if app.folder == folder]
    return entries(unit.read(PLUGINS + '/' + PAGES) or b'')


def load_package(folder):
    """(version, {name: bytes}). Refuses a package that is not complete or was damaged."""
    try:
        listing = json.loads((Path(folder) / 'package.json').read_text(encoding='utf-8'))
        if sorted(listing['files']) != sorted(FILES):
            raise Problem('The package does not have the files it should have.')
        files = {}
        for name in FILES:
            files[name] = (Path(folder) / name).read_bytes()
            if hashlib.sha256(files[name]).hexdigest() != listing['files'][name]:
                raise Problem('The package is damaged: ' + name)
        if entries(files[PAGES], old=False) != [app.key for app in APPS if app.entry]:
            raise Problem('The package does not have the entries it should have.')
        return re.sub(r'[^\w. -]', '', listing['version']), files
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        raise Problem('The package cannot be read: %s' % error) from error


def wanted(files, choice):
    """{name: bytes} of what has to be on the head unit for this choice of keys. Four entries are in one plug-in, each a <pluginApp> block of
    the page file. The whole block has to go: a block without its button is still in iDrive's menu, only without a picture (issue 1)"""
    folders = {app.folder for app in APPS if app.key in choice}
    out = {name: data for name, data in files.items() if name.split('/')[0] in folders}
    if PAGES in out:
        for app in APPS:
            if app.entry and app.key not in choice:
                button = b' text="Entry%s">' % app.entry.encode()
                out[PAGES] = BLOCK.sub(lambda block: b'' if button in block.group() else block.group(), out[PAGES])
        assert entries(out[PAGES], old=False) == [app.key for app in APPS if app.entry and app.key in choice]
    return out


class Report:
    """Where a job tells how far it is. The window has its own."""
    car = None                              # a Car, once it was asked

    def log(self, text):
        print(text)

    def progress(self, fraction, text):     # fraction None: busy, for an unknown time
        pass


class HeadUnit:
    def __init__(self, host, password, port=22, user='root'):
        self.client = paramiko.SSHClient()
        # a cable to one's own car: there is no key to compare with yet. The log shows it
        self.client.set_missing_host_key_policy(paramiko.AutoAddPolicy())
        # its OpenSSH is from 2009: of the checks that paramiko offers, only hmac-sha1 worked in the car
        other_macs = [mac for mac in paramiko.Transport._preferred_macs if mac != 'hmac-sha1']
        try:
            self.client.connect(host, port=port, username=user, password=password, look_for_keys=False, allow_agent=False,
                                timeout=15, banner_timeout=60, auth_timeout=60, disabled_algorithms={'macs': other_macs})
        except paramiko.AuthenticationException as error:
            self.close()
            raise Problem('The head unit did not accept the password.') from error
        except (paramiko.SSHException, OSError, EOFError) as error:
            self.close()
            raise (Nobody if isinstance(error, OSError) else Problem)(
                'No connection to %s. Check the cable, the ignition and the IP address, and that SSH is open on the head unit.\n(%s)' % (host, error)) from error
        self.client.get_transport().set_keepalive(15)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def close(self):
        self.client.close()

    def fingerprint(self):
        key = self.client.get_transport().get_remote_server_key()
        return '%s %s' % (key.get_name(), hashlib.sha256(key.asbytes()).hexdigest()[:32])

    def run(self, command, data=b'', timeout=120, check=True, last_word=None):
        """(exit status, output, errors). The status is None if the connection ended first.
        last_word: after this output the head unit goes down, so silence is no fault any more."""
        try:
            channel = self.client.get_transport().open_session(timeout=20)
            channel.exec_command(command)
            channel.settimeout(timeout)
            if data:
                channel.sendall(data)
            channel.shutdown_write()
        except (AttributeError, paramiko.SSHException, OSError, EOFError) as error:
            raise Problem('The connection to the head unit was lost. (%s)' % error) from error
        out, errors, heard, limit = bytearray(), bytearray(), time.monotonic(), timeout
        while True:
            news = False
            while channel.recv_ready():
                out += channel.recv(65536)
                news = True
            while channel.recv_stderr_ready():
                errors += channel.recv_stderr(65536)
                news = True
            if news:
                heard = time.monotonic()
                if last_word and last_word in out:
                    limit = 10
                continue
            quiet = time.monotonic() - heard
            if channel.eof_received or channel.closed:
                if channel.recv_ready() or channel.recv_stderr_ready():
                    continue                # came in between the two looks
                break
            # the status comes before the last output, so the end of the output counts. A command that leaves a program running never
            # ends it: then five quiet seconds after the status
            if channel.exit_status_ready() and quiet > 5:
                break
            if quiet > limit:
                channel.close()
                if limit != timeout:
                    return None, bytes(out), bytes(errors)
                raise Problem('The head unit did not answer in time: ' + command)
            time.sleep(0.01)
        ended = time.monotonic()
        while not channel.exit_status_ready() and not channel.closed and time.monotonic() - ended < 10:
            time.sleep(0.01)
        status = channel.recv_exit_status() if channel.exit_status_ready() else -1
        status = None if status == -1 else status
        channel.close()
        if check and status is None:
            raise Problem('The connection to the head unit was lost.')
        if check and status != 0:
            what = (errors or out).decode('utf-8', 'replace').strip()
            raise Problem('The head unit refused a step (%s): %s\n%s' % (status, command, what))
        return status, bytes(out), bytes(errors)

    # Paths below are as hu-omap sees them
    def on_omap(self, command, **options):
        return self.run('on -f %s %s' % (OMAP, command), **options)

    def has(self, path, kind='e'):
        return self.run('[ -%s %s ]' % (kind, shlex.quote(OMAP + path)), check=False)[0] == 0

    def read(self, path):
        """the bytes of a file, None without it"""
        status, data, _ = self.run('cat ' + shlex.quote(OMAP + path), check=False)
        return data if status == 0 else None

    def write(self, path, data):
        self.run('cat > ' + shlex.quote(OMAP + path), data=data)

    def remove(self, *paths):
        self.run('rm -f ' + ' '.join(shlex.quote(OMAP + path) for path in paths))


def words(data):
    return (data or b'').decode('utf-8', 'replace')


def software(unit):
    found = re.search(r'NBT\w+', words(unit.read(SOFTWARE)))
    return found.group(0) if found else 'unknown'


def check(unit, report):
    """Only reads. Returns the head unit's software version, or raises Problem if this is another head unit."""
    report.log('Connected. SSH key %s' % unit.fingerprint())
    if not words(unit.run('uname -a', check=False)[1]).startswith('QNX'):
        raise Problem('This is not a BMW head unit. Nothing was changed.')
    if not unit.has('/fs/sda0', 'd'):
        raise Problem('This is not an NBT Evo. Nothing was changed.')
    if not unit.has('/fs/sda0/opt/hmi/ID4', 'd') or not unit.has(DATA, 'd'):
        raise Problem('This NBT Evo does not run iDrive 4. Nothing was changed.')
    version = software(unit)
    report.log('Head unit software: ' + version)
    return version


def free_space(unit, disk=DISK):
    """KB free on a disk, or on the one our files go to. None: the head unit did not say"""
    found = re.search(r'^\S+\s+\d+\s+\d+\s+(\d+)\s+\d+%%\s+%s/?\s*$' % disk, words(unit.on_omap('df -k', check=False)[1]), re.M)
    return int(found.group(1)) if found else None


class Car:
    """What the car's own units say about themselves. said: the output of nbt-car-control --who (car-control/src/who.hpp)"""
    WHY = {'drive': 'Not for this car', 'gearbox': 'No automatic gearbox found'}     # the others depend on the engine

    def __init__(self, software='unknown', said=''):
        self.software, self.said = software, said
        rows = [line.split()[1:] for line in said.splitlines() if line.startswith('who: ')]
        rows = [row for row in rows if row] if ['end'] in rows else []       # without its last line it did not get through
        self.way = next((row[1] for row in rows if row[0] == 'way' and len(row) == 2), '')
        self.units = {row[0]: (row[1], row[2] == 'known') for row in rows if row[0] in ('engine', 'gearbox', 'case', 'brakes') and len(row) == 3}
        self.name = next((' '.join(row[1:]) for row in rows if row[0] == 'name'), '')
        self.fits = {row[1]: row[2] for row in rows if row[0] == 'fits' and len(row) == 3 and row[1] in KEYS}
        self.reached = 'engine' in self.units
        self.unsure = [unit for unit, (number, _) in self.units.items() if number == '000000']        # it refused: no number, so no claim

    def misfit(self, key):
        """why an app is not for this car. Empty: it is, or nobody knows"""
        return self.WHY.get(key, 'Not for this engine') if self.fits.get(key) == 'no' else ''

    def engine(self):
        if not self.reached or 'engine' in self.unsure:
            return 'not known'
        return self.name[:1].upper() + self.name[1:] if self.name else 'not in our list (%s)' % self.units['engine'][0]

    def gearbox(self):
        if not self.reached or 'gearbox' in self.unsure:
            return 'not known'
        if 'gearbox' not in self.units:
            return 'no automatic gearbox found'
        number, known = self.units['gearbox']
        return 'automatic' if known else 'not in our list (%s)' % number

    def drive(self):
        return 'not known' if not self.reached or 'case' in self.unsure else 'xDrive' if 'case' in self.units else 'no xDrive found'

    def words(self):
        """for the log"""
        if self.way == 'busy':
            return ['Engine and gearbox: not asked, because one of our pages is open on the head unit or holds the flap. Leave it and press Connect again.']
        if not self.reached:
            return ['Engine and gearbox: the car did not answer. Is the ignition on? You can install all the same.']
        lines = ['Engine: %s. Gearbox: %s. Drive: %s.' % (self.engine(), self.gearbox(), self.drive())]
        numbers = ['%s %s' % (unit, number) for unit, (number, _) in self.units.items() if unit not in self.unsure]
        if numbers:
            lines.append('Their numbers: %s.' % ', '.join(numbers))
        if not self.units['engine'][1] and 'engine' not in self.unsure:
            lines.append('This engine is not in our list yet. Please save the logs and send them to us.')
        wrong = [app.title for app in APPS if self.misfit(app.key)]
        if wrong:
            lines.append('Not for this car, as far as we know: %s.' % ', '.join(wrong))
        return lines


def detect(unit, report, files, version='unknown'):
    """Only reads: asks the engine, the gearbox, the transfer case and the brakes for the number of their type. Returns a Car.
    The program runs from the head unit's RAM and is removed again. If anything goes wrong the car is just not known."""
    report.progress(None, 'Asking the car for its engine and gearbox')
    said = ''
    try:
        unit.write(WHO, files[CONTROL + '/nbt-car-control'])
        unit.on_omap('chmod 755 ' + WHO)
        said = words(unit.on_omap('%s --who %s/%s' % (WHO, PLUGINS, CONTROL), timeout=60, check=False)[1])
    except Problem:
        pass                                # if the connection is gone, the next line says so
    unit.remove(WHO)
    report.car = Car(version, said)
    for line in report.car.words():
        report.log(line)
    return report.car


class State:
    """What is on the head unit now. on: the keys of the apps that are switched on; crashed: those that have switched themselves off, so
    that iDrive does not show them; hidden: switched off by hand; same: those that are as in the package; notes: sentences"""

    def __init__(self):
        self.on, self.same, self.notes, self.hidden, self.crashed = [], [], [], [], []


def look(unit, files):
    """Only reads."""
    state = State()
    for folder in FOLDERS:
        there = lambda name: unit.has('%s/%s/%s' % (PLUGINS, folder, name))
        if not there(folder + '.manifest'):
            continue
        keys = installed(unit, folder)
        title = titles(keys) or folder
        if there('off') if folder != CONTROL else not there('on'):
            state.hidden += keys
            state.notes.append('On the head unit, but switched off: %s.' % title)
        else:
            state.on += keys
        if there('crashed'):
            state.crashed += keys
            state.notes.append(title + ': switched itself off, because iDrive went down with it. Please save the logs and send them to us. '
                               'Install / Update gives it a new try.')
        if there('test.passed'):
            state.notes.append('The connection test has passed in this car.')
        if all(unit.read(PLUGINS + '/' + name) == data for name, data in wanted(files, keys).items()):
            state.same += keys
    return state


def titles(keys):
    return ', '.join(app.title for app in APPS if app.key in keys)


def remove(unit, report, folder):
    """one of our folders. First .manifest: without it iDrive ignores the folder, whatever happens to the rest"""
    path = PLUGINS + '/' + folder
    if not unit.has(path):
        return
    if not unit.has(path + '/' + MARKER):
        raise Problem('The folder %s is not from this project, so it was left alone.' % folder)
    title = titles(installed(unit, folder)) or folder
    unit.remove('%s/%s.manifest' % (path, folder))
    unit.on_omap('rm -rf ' + shlex.quote(path), check=False)
    if unit.has(path):
        raise Problem('Switched off, but the folder could not be removed: %s. Restart the head unit and try again.' % title)
    report.log('Removed: ' + title)


def install(unit, report, package, choice, agree=lambda state: True):
    """Makes the head unit have the chosen apps and no others of ours. package: from load_package; choice: some of KEYS.
    agree(state): go on, now that it is known what is there?
    All new files are copied next to the old ones and read back; only then are they switched over, by renaming; then everything is read once
    more. If the cable is pulled while copying, what was installed before is untouched."""
    version, files = package
    if not choice or set(choice) - set(KEYS):
        raise Problem('Please choose at least one app. To take everything away there is Remove all.')
    report.progress(None, 'Checking the head unit')
    check(unit, report)
    for folder in FOLDERS:
        if unit.has(PLUGINS + '/' + folder) and not unit.has('%s/%s/%s' % (PLUGINS, folder, MARKER)):
            raise Problem('The folder %s is there already, but it is not from this project. Nothing was changed.' % folder)
    if not agree(look(unit, files)):
        raise Problem('Stopped. Nothing was changed.')
    want = wanted(files, choice)
    folders = [folder for folder in FOLDERS if any(name.startswith(folder + '/') for name in want)]
    new = [name for name in want if unit.read(PLUGINS + '/' + name) != want[name]]
    amount, free = sum(len(want[name]) for name in new), free_space(unit)
    if free is None:
        report.log('Note: the head unit did not say how much space is free.')
    elif new and free < amount // 1024 + 1 + SPARE:       # next to the old files, because those stay until all new ones are there
        raise Problem("The head unit's data disk (%s) is full: %.1f MB are free, %.1f MB are needed. Nothing was changed.\n"
                      "The navigation's recorded trips can fill it. Please ask us before you delete anything there."
                      % (DISK, free / 1024, amount / 1024 / 1024 + SPARE / 1024))
    for path in (PLUGINS, *(PLUGINS + '/' + folder for folder in folders)):
        if not unit.has(path, 'd'):
            there = shlex.quote(OMAP + path)
            unit.run('mkdir %s && echo nbt-aad > %s/%s' % (there, there, MARKER))

    done = 0
    try:
        for name in new:
            report.progress(0.05 + 0.7 * done / amount, 'Copying ' + name.split('/')[1])
            path, data = PLUGINS + '/' + name, want[name]
            done += len(data)
            unit.write(path + '.new', data)
            if unit.read(path + '.new') != data:
                raise Problem('A copy on the head unit is not the same as the original: %s. What was installed before is still there. '
                              'Please try again.' % name)
            unit.on_omap('chmod %s %s' % ('755' if name in PROGRAMS else '644', shlex.quote(path + '.new')))
    except Problem:
        try:
            unit.remove(*(PLUGINS + '/' + name + '.new' for name in new))
        except Problem:
            pass                            # no connection: the next installation writes over them
        raise

    # iDrive keeps the old library open, so it cannot be written over ("Resource busy"). Renaming works
    report.progress(0.78, 'Switching over')
    for folder in folders:
        gone = ['crashed', 'loading', 'showing', 'trying']            # an entry that has switched itself off gets a new try
        changed = [name for name in new if name.startswith(folder + '/')]
        if changed:
            gone.append('proven')
        if set(changed) & set(PROGRAMS):
            gone.append('test.passed')      # another program: the connection test has to pass again
        unit.remove(*('%s/%s/%s' % (PLUGINS, folder, name) for name in gone))
    for name in new:
        path = shlex.quote(PLUGINS + '/' + name)
        unit.on_omap('mv -f %s %s' % (shlex.quote(PLUGINS + '/' + name + '.new'), path))

    wrong = []
    for number, (name, data) in enumerate(want.items()):
        report.progress(0.8 + 0.15 * number / len(want), 'Comparing')
        if name in PROGRAMS:
            unit.on_omap('chmod 755 ' + shlex.quote(PLUGINS + '/' + name))
        if unit.read(PLUGINS + '/' + name) != data:
            wrong.append(name)
    if wrong:
        raise Problem('Not the same as the original: %s.\nDo not restart the head unit. Press Install / Update again.' % ', '.join(wrong))
    for folder in folders:
        if folder != CONTROL:
            unit.remove('%s/%s/off' % (PLUGINS, folder))
    if CONTROL in folders:
        unit.write('%s/%s/on' % (PLUGINS, CONTROL), b'1\n')
    for folder in FOLDERS:
        if folder not in folders:
            remove(unit, report, folder)
    report.log('Copied: %d files. Already there: %d. All were read back and are as they should be.' % (len(new), len(want) - len(new)))
    report.log('On the head unit now: %s.' % titles(choice))


def restart(unit, report):
    """BMW's own planned restart. Never use /sbin/shutdown. With Android Auto / CarPlay for iDrive 4 on the head unit its script does it,
    because it first stops its programs and puts the car's hotspot settings back."""
    report.progress(None, 'Restarting the head unit')
    if b'swdl' in unit.on_omap('pidin ar', check=False)[1].lower():
        raise Problem('A software update is running on the head unit, so it was not restarted.')
    if unit.has(AA):
        command = 'on -f %s sh %s reboot' % (OMAP, shlex.quote(AA))
    else:
        tool = next((tool for tool in RESTART if unit.run('[ -x %s ]' % tool, check=False)[0] == 0), None)
        if not tool:
            raise Problem('The head unit was not restarted: its own program for that was not found. Restart it the way you normally do.')
        command = 'echo ecureset; exec %s ecureset' % tool
    status, out, errors = unit.run(command, timeout=300, check=False, last_word=b'ecureset')
    text = words(out + errors)
    if 'ecureset' not in text or 'no reboot' in text or status not in (0, None):
        raise Problem('The head unit did not restart. It said:\n' + (text.strip() or 'nothing'))
    report.log('The head unit is restarting. It is back in about a minute.')


def uninstall(unit, report):
    ours = [folder for folder in FOLDERS if unit.has('%s/%s/%s' % (PLUGINS, folder, MARKER))]
    if not ours:
        raise Problem('Nothing of this project is on the head unit.')
    report.progress(0.5, 'Removing the files')
    for folder in ours:
        remove(unit, report, folder)
    left = words(unit.run('ls -A ' + shlex.quote(OMAP + PLUGINS), check=False)[1]).split()
    if left == [MARKER]:                    # made by us, and nobody else uses it
        unit.on_omap('rm -rf ' + shlex.quote(PLUGINS), check=False)
    report.log('The menu entries are gone after the next restart of the head unit.')


PRIVATE = [
    (re.compile(rb'(?i)((?:pass(?:word|phrase)?|psk|wpa_passphrase)["\']?\s*[=:]\s*)("[^"]*"|\'[^\']*\'|[^\s,;]+)'), rb'\1***'),
    (re.compile(rb'\b(?:[0-9A-Fa-f]{2}[:-]){5}([0-9A-Fa-f]{2})\b'), rb'xx:xx:xx:xx:xx:\1'),     # network and Bluetooth addresses
    (re.compile(rb'(?i)(MAC)[0-9a-f]{10}([0-9a-f]{2})(?![0-9a-f])'), rb'\1**********\2'),    # the same in the name the head unit gives itself on the network
    (re.compile(rb'(BMW|MINI|Rolls-Royce)( ?)(?=[A-Z]*[0-9])[A-Z0-9]{5}(?![A-Za-z0-9])'), rb'\1\2*****'),      # the end of the VIN in the car's and the hotspot's name
    (re.compile(rb'\b(?:WB|WM|SC|NM|4U|5U|5Y|3M)[A-HJ-NPR-Z0-9]{15}\b'), rb'***VIN***'),
]


def without_private(data):
    for pattern, instead in PRIVATE:
        data = pattern.sub(instead, data)
    return data


def save_logs(unit, report, target):
    """One zip with what our programs wrote."""
    report.progress(None, 'Collecting the logs')
    lines = ['Head unit software: ' + software(unit)]
    with zipfile.ZipFile(target, 'w', zipfile.ZIP_DEFLATED) as archive:
        saved = 0
        for name in LOGS:
            data = unit.read(RAM + '/' + name)
            if data is not None:
                archive.writestr(name, without_private(data))
                saved += 1
        for folder in FOLDERS:
            pages = unit.read('%s/%s/%s.xml' % (PLUGINS, folder, folder))
            lines += ['', '--- ' + folder, words(unit.run('ls -l ' + OMAP + PLUGINS + '/' + folder, check=False)[1]).rstrip() or 'not there']
            if folder == CONTROL and pages is not None:
                lines += ['Entries: ' + ', '.join(entries(pages)), 'test.passed: ' + (words(unit.read(PLUGINS + '/' + CONTROL + '/test.passed')).strip() or 'no')]
        for title, command in (('System', 'uname -a'), ('Space', 'on -f %s df -k' % OMAP), ('Programs', 'on -f %s pidin ar' % OMAP)):
            lines += ['', '--- ' + title, words(unit.run(command, check=False)[1]).rstrip()]
        if report.car and report.car.said:
            archive.writestr('engine-and-gearbox.txt', without_private(report.car.said.encode('utf-8')))
        archive.writestr('overview.txt', without_private('\n'.join(lines).encode('utf-8')))
    report.log('Saved %d logs: %s' % (saved, target))
    if not saved:
        report.log('Each app begins its log when iDrive starts with it. A restart of the head unit empties the logs.')
    report.log('Passwords, addresses and the VIN are taken out as far as the installer knows them. Look through the logs before you post '
               'them.')

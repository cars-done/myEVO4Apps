#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kordoff @ Cars Done
"""The installer's window, and the same without a window:

    python app.py                                                  the window
    python app.py check|logs|restart|uninstall [--host ADDRESS]    on the command line; it asks for the password
    python app.py install --apps info,flap,turbo                   the head unit then has these apps of ours, and no others

It installs the package that make_package.py made."""
import argparse
import getpass
import math
import os
import queue
import sys
import threading
import time
import webbrowser
from pathlib import Path

import finder
import headunit
from headunit import APPS, CHANGES, KEYS, Problem, titles

NAME = 'myEVO4Apps Installer'
HOST = finder.USUAL[0]                      # until the head unit is found, and if it is not
REST = 2                                    # seconds without a key: the password is complete
HERE = Path(getattr(sys, '_MEIPASS', Path(__file__).resolve().parent))      # _MEIPASS: inside the exe
PACKAGE = HERE / 'package' if hasattr(sys, '_MEIPASS') else HERE / 'out' / 'package'
KEPT = []                                   # the window, to the very end: tkinter dies if another thread clears it away
LICENCES = HERE / 'licences' if hasattr(sys, '_MEIPASS') else HERE.parent
WEBSITE = 'https://cars-done.com'
CONTACT = (('WhatsApp', 'https://wa.me/359895653175', '#25d366'), ('Viber', 'viber://chat?number=%2B359895653175', '#7360f2'),
           ('Telegram', 'https://t.me/+359895653175', '#229ed9'))       # a chat with Cars Done

PARKED = ('Restart the head unit%s?\n\nThe screen goes dark for about a minute, and there are no parking sensors and no reversing camera until it '
          'is back.\n\nOnly say Yes if the car is parked, with the gear in P.')
UNPROVEN = 'This is a beta. Earlier versions are car tested, what is new so far only on a PC. You can remove the apps again.'
CAREFUL = ('%s can change something in the car. Until the connection test has passed in your car, these apps only read. Do not use them if you '
           'cannot do without the car, or if you cannot read and clear its fault memory. Never use them while you drive yourself.')
WELCOME = '''Before you start:
  -  Park the car, gear in P, ignition on, with a battery charger if you have one.
  -  Connect the laptop to the car with an ENET cable.
  -  SSH has to be open on the head unit. This installer does not open it.

The installer finds the head unit's IP address by itself. Type the root password and press Enter or Connect, at any time: it connects as \
soon as the head unit is found, and shows which engine and gearbox the car has. Then switch on the apps you want and press Install / Update.'''
ABOUT = '''%s %s

New menu entries for the BMW NBT Evo with iDrive 4. Free, for noncommercial use.

Developed by Kordoff @ Cars Done, with work by nanaisu (NBT-AAD). The installer itself is under the GNU GPL version 3.

Without any warranty. Not affiliated with BMW, MHD, BM3 (bootmod3) or MGFlasher.

Open the folder with all licences?'''


def package_version():
    try:
        return headunit.load_package(PACKAGE)[0]
    except Problem:
        return ''


def can_open(link):
    """False: a link for an app that is not on this PC. Windows would then offer to look for one in its store."""
    scheme = link.split(':')[0]
    if sys.platform != 'win32' or scheme in ('http', 'https'):
        return True
    import winreg
    try:
        winreg.CloseKey(winreg.OpenKey(winreg.HKEY_CLASSES_ROOT, scheme + r'\shell\open\command'))
        return True
    except OSError:
        return False


def question(state, choice, car=None):
    """what is about to happen, before anything is changed"""
    there = state.on + state.hidden
    lines = (('New', [key for key in choice if key not in there]), ('Updated', [key for key in choice if key in there and key not in state.same]),
             ('Switched on again', [key for key in choice if key in state.hidden and key in state.same]),
             ('Gets a new try', [key for key in choice if key in state.on and key in state.same and key in state.crashed]),
             ('Stays as it is', [key for key in choice if key in state.on and key in state.same and key not in state.crashed]),
             ('REMOVED', [key for key in there if key not in choice]))
    text = '\n'.join('%s: %s' % (what, titles(keys)) for what, keys in lines if keys) + '\n\n' + UNPROVEN
    wrong = [key for key in choice if car and car.misfit(key)]
    if wrong:
        text += '\n\nProbably not for this car: %s. They would show nothing or do nothing here.' % titles(wrong)
    risky = [key for key in choice if key in CHANGES]
    if risky:
        text += '\n\n' + CAREFUL % titles(risky)
    return text + '\n\nGo on?'


def do(job, unit, report, choice=(), target=None, agree=lambda text: True):
    """Returns what is on the head unit afterwards, for the jobs that know it"""
    if job == 'logs':
        return headunit.save_logs(unit, report, target)
    if job == 'restart':
        return headunit.restart(unit, report)
    if job == 'uninstall':
        headunit.uninstall(unit, report)
        return headunit.State()
    package = headunit.load_package(PACKAGE)
    if job == 'install':
        def ready(state):
            return agree(question(state, choice, report.car or headunit.detect(unit, report, package[1], headunit.software(unit))))
        headunit.install(unit, report, package, choice, ready)
        return headunit.look(unit, package[1])
    version = headunit.check(unit, report)
    report.progress(None, 'Looking for installed apps')
    state = headunit.look(unit, package[1])
    report.log('On the head unit now: %s.' % (titles(state.on + state.hidden) or 'nothing of this project'))
    for note in state.notes:
        report.log(note)
    headunit.detect(unit, report, package[1], version)
    return state


def log_name():
    return 'myEVO4Apps-logs-%s.zip' % time.strftime('%Y%m%d-%H%M%S')


# ----------------------------------------------------------------------------------------------------------------------------------
class Switch:
    """An on / off switch with a text: its knob slides to the right for on, to the left for off. The text is bold for on and grey for off.
    Mouse, or Tab and the space bar"""
    STEPS, MS = 10, 14

    def __init__(self, window, parent, text, variable, back):
        tk, px, self.back = window.tk, window.px, back
        self.window, self.variable, self.on, self.waits = window, variable, True, None
        self.place = self.STEPS * variable.get()        # 0: off, STEPS: on, between: on its way
        self.pictures = [self.picture(step / self.STEPS, window.BLUE) for step in range(self.STEPS + 1)]
        self.pale = [self.picture(step, window.BLUE, 0.4) for step in (0, 1)]       # while a job runs
        self.frame = tk.Frame(parent, bg=back, highlightthickness=px(1), highlightbackground=back, highlightcolor=window.BLUE,
                              takefocus=1, padx=px(3), pady=px(3), cursor='hand2')
        self.knob = tk.Label(self.frame, bg=back, bd=0)
        self.word = tk.Label(self.frame, bg=back, font=window.font(13, 'bold'), width=3, anchor='w')
        self.text = tk.Label(self.frame, bg=back, text=text, anchor='w')
        self.knob.pack(side='left')
        self.word.pack(side='left', padx=(px(8), px(4)))
        self.text.pack(side='left')
        for part in (self.frame, self.knob, self.word, self.text):
            part.bind('<Button-1>', lambda _: self.invoke())
        self.frame.bind('<space>', lambda _: self.invoke())
        self.paint()

    def picture(self, way, blue, strength=1.0):
        """The switch with its knob at way (0 left, 1 right), with soft edges, which a canvas does not draw."""
        px, page = self.window.px, self.back
        width, height = px(42), px(24)
        rgb = lambda colour: [int(colour[place:place + 2], 16) for place in (1, 3, 5)]
        mix = lambda one, two, part: [a + (b - a) * part for a, b in zip(one, two)]
        middle, knob = height / 2, height / 2 - px(3)
        back, white = rgb(page), rgb('#ffffff')
        track = mix(back, mix(rgb('#aab2bf'), rgb(blue), way), strength)
        centre = middle + way * (width - height)
        inside = lambda distance: min(1.0, max(0.0, distance + 0.5))        # how much of a pixel is within the edge
        rows = []
        for y in range(height):
            row = []
            for x in range(width):
                across, down = x + 0.5, y + 0.5 - middle
                near = min(max(across, middle), width - middle)
                colour = mix(back, track, inside(middle - math.hypot(across - near, down)))
                colour = mix(colour, white, inside(knob - math.hypot(across - centre, down)))
                row.append('#%02x%02x%02x' % tuple(round(part) for part in colour))
            rows.append('{%s}' % ' '.join(row))
        image = self.window.tk.PhotoImage(master=self.window.root, width=width, height=height)
        image.put(' '.join(rows))
        return image

    def pack(self, **options):
        self.frame.pack(**options)

    def invoke(self):
        if self.on:
            self.variable.set(not self.variable.get())
            self.slide()

    def slide(self):
        if self.waits:
            self.frame.after_cancel(self.waits)
        goal = self.STEPS * self.variable.get()
        self.place += (goal > self.place) - (goal < self.place)
        self.waits = self.frame.after(self.MS, self.slide) if self.place != goal else None
        self.paint()

    def configure(self, state):
        self.on = state == 'normal'
        self.frame.configure(cursor='hand2' if self.on else 'arrow', takefocus=int(self.on))
        self.paint()

    def paint(self):
        window, chosen = self.window, self.variable.get()
        self.knob.configure(image=self.pictures[self.place] if self.on else self.pale[chosen])
        self.word.configure(text='On' if chosen else 'Off', fg='#a4abb7' if not self.on else window.BLUE if chosen else window.SOFT)
        self.text.configure(fg=window.INK if self.on and chosen else '#a4abb7', font=window.font(13, 'bold' if chosen else 'normal'))


class Window(headunit.Report):
    HEAD, PAGE, CARD, INK, SOFT = '#14171c', '#f3f5f8', '#ffffff', '#1b1f26', '#667080'
    BLUE, LINE, RED, GREEN = '#1668dc', '#d8dde5', '#c0362c', '#1a7f45'

    def __init__(self):
        import tkinter as tk
        from tkinter import filedialog, messagebox, ttk
        self.tk, self.ttk, self.boxes, self.files = tk, ttk, messagebox, filedialog
        if sys.platform == 'win32':
            import ctypes
            try:
                ctypes.windll.shcore.SetProcessDpiAwareness(1)      # sharp text on scaled screens
            except (AttributeError, OSError):
                pass
        self.root = root = tk.Tk()
        root.withdraw()
        self.scale = max(1.0, root.winfo_fpixels('1i') / 96)
        self.version = package_version()
        self.inbox = queue.Queue()          # the worker never touches the window: it puts functions in here
        self.busy = False
        self.halt = threading.Event()       # set: the search for the head unit that has it stops
        self.known = False                  # a head unit was found
        self.filled = HOST                  # the address that we put in, not the person
        self.waiting = False                # Connect was pressed, but nobody opened: then it connects by itself once it is found
        self.tried = None                   # (address, password) of the last try: the same is never tried again by itself
        self.typed = 0                      # when the password was last changed
        self.connected = False              # we have seen what is on the head unit
        width = min(self.px(1040), root.winfo_screenwidth() - 40)
        height = min(self.px(930), root.winfo_screenheight() - 90)
        self.low = height < self.px(893)    # a small screen: no logo, and only the names of the apps
        self.build()
        root.protocol('WM_DELETE_WINDOW', self.close)
        root.geometry('%dx%d+%d+%d' % (width, height, (root.winfo_screenwidth() - width) // 2,
                                       max(0, (root.winfo_screenheight() - height) // 2 - 20)))
        root.minsize(min(self.px(1000), width), min(self.px(760), height))
        root.deiconify()
        self.look()
        self.search()

    def px(self, size):
        return round(size * self.scale)

    def font(self, size, weight='normal', family='Segoe UI'):
        return (family, -self.px(size), weight)

    def build(self):
        tk, px = self.tk, self.px
        root = self.root
        root.title(NAME)
        root.configure(bg=self.PAGE)
        if sys.platform == 'win32':
            root.iconbitmap(str(HERE / 'assets' / 'installer.ico'))

        head = tk.Frame(root, bg=self.HEAD, padx=px(28), pady=px(8 if self.low else 18))
        head.pack(fill='x')
        size = min((200, 250, 300, 400), key=lambda width: abs(width - px(200)))
        self.logo = tk.PhotoImage(master=root, file=str(HERE / 'assets' / ('cars-done-%d.png' % size)))
        logo = tk.Label(head, image=self.logo, bg=self.HEAD, bd=0, cursor='hand2')
        if not self.low:
            logo.pack(side='left')
        logo.bind('<Button-1>', lambda _: webbrowser.open(WEBSITE))
        title = tk.Frame(head, bg=self.HEAD)
        title.pack(side='left', padx=(0 if self.low else px(28), 0))
        tk.Label(title, text='myEVO4Apps', bg=self.HEAD, fg='white', font=self.font(26, 'bold')).pack(anchor='w')
        tk.Label(title, text='New menu entries for the NBT Evo with iDrive 4', bg=self.HEAD, fg='#c3cad6', font=self.font(14)).pack(anchor='w')
        tk.Label(title, text='Version ' + self.version if self.version else 'No package: run make_package.py first', bg=self.HEAD,
                 fg='#8d97a8', font=self.font(12)).pack(anchor='w', pady=(px(4), 0))

        foot = tk.Frame(root, bg=self.PAGE, padx=px(28))
        foot.pack(side='bottom', fill='x', pady=(0, px(12)))
        about = tk.Frame(head, bg=self.HEAD)        # what the car says about itself, after Connect
        about.pack(side='right', anchor='n', pady=(px(4), 0))
        self.facts = {}
        for row, name in enumerate(('Head unit', 'Engine', 'Gearbox', 'Drive')):
            left = tk.Label(about, bg=self.HEAD, fg='#8d97a8', font=self.font(12), anchor='w')
            right = tk.Label(about, bg=self.HEAD, fg='white', font=self.font(12, 'bold'), anchor='w')
            left.grid(row=row, column=0, sticky='w', padx=(0, px(12)))
            right.grid(row=row, column=1, sticky='w')
            self.facts[name] = left, right

        self.link(foot, 'About and licences', self.about).pack(side='right')
        self.link(foot, 'cars-done.com', lambda: webbrowser.open(WEBSITE)).pack(side='left')
        tk.Label(foot, text='Questions? Write to us:', bg=self.PAGE, fg=self.SOFT, font=self.font(12)).pack(side='left', padx=(px(24), px(4)))
        self.contacts = {}
        for name, link, colour in CONTACT:
            self.contacts[name] = tk.Button(foot, text=name, command=lambda name=name, link=link: self.contact(name, link), bg=colour, fg='white',
                                            activebackground=colour, activeforeground='white', relief='flat', bd=0, padx=px(10), pady=px(3),
                                            font=self.font(12, 'bold'), cursor='hand2')
            self.contacts[name].pack(side='left', padx=(px(6), 0))

        page = tk.Frame(root, bg=self.PAGE, padx=px(28), pady=px(14))
        page.pack(fill='both', expand=True)
        entries = tk.Frame(page, bg=self.PAGE)
        entries.pack(fill='x')
        self.host = self.entry(entries, 'IP address of the head unit', 0)
        self.host.insert(0, HOST)
        self.hint = tk.Label(entries, bg=self.PAGE, fg=self.SOFT, font=self.font(12), anchor='w')
        self.hint.grid(row=2, column=0, columnspan=3, sticky='ew', pady=(px(4), 0))
        self.password = self.entry(entries, 'Root password', 1, show='\u2022')
        self.password.bind('<Return>', lambda _: self.start('connect'))
        self.word = tk.StringVar(root)
        self.word.trace_add('write', lambda *_: setattr(self, 'typed', time.monotonic()))
        self.password.configure(textvariable=self.word)
        self.password.focus_set()
        self.buttons = [self.button(entries, 'Connect', 'connect', self.CARD, self.BLUE, '#e8ecf2')]
        self.buttons[0].grid(row=1, column=2, sticky='nsew', padx=(px(12), 0), pady=(px(3), 0))

        box = tk.Frame(page, bg=self.CARD, highlightbackground=self.LINE, highlightthickness=1, padx=px(14), pady=px(8))
        box.pack(fill='x', pady=(px(10), 0))
        self.chosen, self.switches, self.states, self.icons = {}, {}, {}, {}
        size = min((100, 150, 200), key=lambda size: abs(size - 100 * self.scale))
        rows = (len(APPS) + 1) // 2             # two columns
        for side in (0, 1):
            box.columnconfigure(side, weight=1, uniform='apps')
        for number, app in enumerate(APPS):
            cell = tk.Frame(box, bg=self.CARD)
            cell.grid(row=number % rows, column=number // rows, sticky='ew', padx=(0, px(24)) if number < rows else 0)
            self.icons[app.key] = tk.PhotoImage(master=root, file=str(HERE / 'assets' / ('%s-%d.png' % (app.key, size))))
            if not self.low:
                tk.Label(cell, image=self.icons[app.key], bg=self.CARD, bd=0).pack(side='left', padx=(0, px(10)), pady=px(4))
            first = tk.Frame(cell, bg=self.CARD)
            first.pack(fill='x')
            self.chosen[app.key] = tk.BooleanVar(root, False)
            self.switches[app.key] = Switch(self, first, app.title, self.chosen[app.key], self.CARD)
            self.switches[app.key].pack(side='left')
            if not self.low:
                tk.Label(cell, text=app.text, bg=self.CARD, fg=self.SOFT, font=self.font(12), anchor='w').pack(fill='x', padx=(px(4), 0))
            self.states[app.key] = tk.Label(first, bg=self.CARD, fg=self.SOFT, font=self.font(12, 'bold'))
            self.states[app.key].pack(side='right')

        row = tk.Frame(page, bg=self.PAGE)
        row.pack(fill='x', pady=(px(12), px(10)))
        self.main = self.button(row, 'Install / Update', 'install', self.BLUE, 'white', '#0f56b8')
        self.main.pack(side='left')
        self.buttons.append(self.main)
        for text, job, colour in (('Remove all', 'uninstall', self.RED), ('Restart head unit', 'restart', self.INK), ('Save logs', 'logs', self.INK)):
            button = self.button(row, text, job, self.CARD, colour, '#e8ecf2')
            button.pack(side='right', padx=(px(8), 0))
            self.buttons.append(button)

        self.status = tk.Label(page, text='Ready', bg=self.PAGE, fg=self.INK, font=self.font(13), anchor='w')
        self.status.pack(fill='x')
        self.bar = tk.Canvas(page, height=px(6), bg=self.LINE, highlightthickness=0)
        self.bar.pack(fill='x', pady=(px(6), px(10)))
        self.part = self.bar.create_rectangle(0, 0, 0, 0, fill=self.BLUE, width=0)
        self.fraction = 0                   # None: a piece that moves to and fro

        box = tk.Frame(page, bg=self.CARD, highlightbackground=self.LINE, highlightthickness=1)
        box.pack(fill='both', expand=True)
        scroll = self.ttk.Scrollbar(box)
        scroll.pack(side='right', fill='y')
        self.text = tk.Text(box, height=6, bg=self.CARD, fg=self.INK, bd=0, padx=px(14), pady=px(10), wrap='word', font=self.font(13),
                            spacing1=px(2), yscrollcommand=scroll.set, state='disabled', cursor='arrow')
        self.text.pack(side='left', fill='both', expand=True)
        self.text.tag_configure('bad', foreground=self.RED)
        self.text.tag_configure('good', foreground=self.GREEN)
        scroll.configure(command=self.text.yview)
        self.write(WELCOME)
        self.text.see('1.0')
        self.free(True)

    def free(self, yes):
        """buttons and switches, as far as they can be used now"""
        for button in self.buttons:
            can = yes and (button is not self.main or self.connected and bool(self.version))
            button.configure(state='normal' if can else 'disabled')
        self.main.configure(bg=self.BLUE if self.main['state'] == 'normal' else self.LINE)
        for switch in self.switches.values():
            switch.configure(state='normal' if yes else 'disabled')

    def entry(self, parent, label, column, **options):
        tk, px = self.tk, self.px
        parent.columnconfigure(column, weight=1, uniform='entries')
        gap = (0, px(8)) if column == 0 else (px(8), 0)
        tk.Label(parent, text=label, bg=self.PAGE, fg=self.SOFT, font=self.font(12)).grid(row=0, column=column, sticky='w', padx=gap)
        frame = tk.Frame(parent, bg=self.CARD, highlightbackground=self.LINE, highlightcolor=self.BLUE, highlightthickness=1)
        frame.grid(row=1, column=column, sticky='ew', padx=gap, pady=(px(3), 0))
        entry = tk.Entry(frame, bd=0, bg=self.CARD, fg=self.INK, font=self.font(15), disabledbackground=self.PAGE, **options)
        entry.pack(fill='x', padx=px(10), pady=px(8))
        return entry

    def button(self, parent, text, job, back, ink, hover):
        button = self.tk.Button(parent, text=text, command=lambda: self.start(job), bg=back, fg=ink, activebackground=hover, activeforeground=ink,
                                disabledforeground='#a4abb7', relief='flat', bd=0, padx=self.px(18), pady=self.px(9),
                                font=self.font(14, 'bold' if job in ('install', 'connect') else 'normal'), cursor='hand2')
        button.bind('<Enter>', lambda _: button['state'] == 'normal' and button.configure(bg=hover))
        button.bind('<Leave>', lambda _: button['state'] == 'normal' and button.configure(bg=back))
        return button

    def link(self, parent, text, command):
        label = self.tk.Label(parent, text=text, bg=self.PAGE, fg=self.BLUE, font=self.font(12), cursor='hand2')
        label.bind('<Button-1>', lambda _: command())
        return label

    # what the worker calls
    def log(self, text):
        self.inbox.put(lambda: self.write(text))

    def progress(self, fraction, text):
        self.inbox.put(lambda: self.show(fraction, text))

    def ask(self, title, text, icon='warning', default='no'):
        """a yes / no question from the worker, which waits for the answer"""
        answer = queue.Queue()
        self.inbox.put(lambda: answer.put(self.boxes.askyesno(title, text, icon=icon, default=default, parent=self.root)))
        return answer.get()

    # what only the window's own thread calls
    def look(self):
        try:
            while True:
                self.inbox.get_nowait()()
        except queue.Empty:
            pass
        self.paint()
        self.next = self.root.after(30, self.look)

    def write(self, text, tag=''):
        self.text.configure(state='normal')
        self.text.insert('end', text + '\n', tag)
        self.text.configure(state='disabled')
        self.text.see('end')

    def show(self, fraction, text):
        self.status.configure(text=text)
        self.fraction = fraction

    def paint(self):
        width, height = self.bar.winfo_width(), self.bar.winfo_height()
        if self.fraction is None:
            place = abs(time.monotonic() % 3 / 1.5 - 1) * 0.75
            self.bar.coords(self.part, place * width, 0, (place + 0.25) * width, height)
        else:
            self.bar.coords(self.part, 0, 0, self.fraction * width, height)

    # the search for the head unit's address
    def search(self):
        self.halt.set()
        self.halt = halt = threading.Event()
        self.hint.configure(text='Looking for the head unit', fg=self.SOFT)
        threading.Thread(target=self.seek, args=(halt,), daemon=True).start()

    def seek(self, halt):
        """goes on until a head unit is found: the cable may come later, and Windows needs half a minute for its address on it.
        A quick look every few seconds; if that finds nothing, all addresses, and those again after a minute's rest"""
        def tell(text, address=''):
            self.inbox.put(lambda: halt.is_set() or self.found(text, address))

        def part(fraction):
            tell('Searching all addresses on the cable: %d %%' % (fraction * 100))

        looks, rested = 0, time.monotonic()
        try:
            while not halt.is_set():
                cables = finder.cables()
                looks = looks + 1 if cables else 0
                if not cables:
                    tell('No car on the cable yet. Is it plugged in, and the ignition on?')
                every = looks > 1 and time.monotonic() >= rested
                for cable in cables:
                    found = finder.near(cable, halt.is_set)
                    if every and not finder.head_units(found):
                        found += finder.everywhere(cable, halt.is_set, part)
                        rested = time.monotonic() + 60
                    address, text = finder.choose(found)
                    if address:
                        tell(text, address)
                        return
                    tell(text or 'No head unit found on the cable yet. Is SSH open on it?')
                halt.wait(3)
        except Exception as error:          # the address can still be typed
            tell('The search does not work on this PC (%s). Please type the address' % type(error).__name__)
            self.inbox.put(lambda: halt.is_set() or self.not_found())

    def found(self, text, address):
        self.known = bool(address)
        if address and self.host.get().strip() not in ('', self.filled):
            text, address = text + ', but you typed another address', ''
        if address:
            self.host.delete(0, 'end')
            self.host.insert(0, address)
            self.filled = address
        self.hint.configure(text=text, fg=self.GREEN if address else self.SOFT)
        if address and self.password.get() and (address, self.password.get()) != self.tried and (self.waiting or time.monotonic() - self.typed > REST):
            self.start('connect')           # it only reads. Not while the person is still typing: then Enter does it

    def not_found(self):
        self.known = None                   # there is no search: Connect takes the address as it stands
        if self.waiting:
            self.start('connect')

    def nobody(self, text):
        """Connect was pressed and nobody opens there. Is the address only our guess, then the search goes on and connects by itself"""
        if self.known is not False or self.host.get().strip() != self.filled:
            self.finish(False, text)
            return
        self.busy, self.waiting, self.tried = False, True, None         # nobody has seen the password: it may be tried there again
        self.free(True)
        self.write(text, 'bad')
        self.write('The installer goes on looking for the head unit and connects as soon as it has found it. To try this address again, press Connect.')
        self.show(None, 'Looking for the head unit. It connects by itself')
        self.search()

    def start(self, job):
        choice = [key for key in KEYS if self.chosen[key].get()]
        if self.busy or (job == 'install' and self.main['state'] != 'normal'):
            return
        host, password, target = self.host.get().strip(), self.password.get(), None
        if not host or not password:
            self.boxes.showinfo(NAME, 'Please type the IP address and the root password of the head unit.', parent=self.root)
            return
        if job == 'install' and not choice:
            self.boxes.showinfo(NAME, 'Please switch on at least one app. To take everything away, press Remove all.', parent=self.root)
            return
        if job == 'restart' and not self.boxes.askyesno('Is the car parked?', PARKED % '', icon='warning', default='no', parent=self.root):
            return
        if job == 'uninstall' and not self.boxes.askyesno(
                NAME, 'Remove all apps of this project from the head unit?\n\nFirst set the exhaust flap to automatic and the drive to all-wheel, '
                'if you changed them.', icon='warning', default='no', parent=self.root):
            return
        if job == 'logs':
            target = self.files.asksaveasfilename(parent=self.root, initialfile=log_name(), defaultextension='.zip', filetypes=[('Zip file', '*.zip')])
            if not target:
                return
        if job == 'connect' or not self.tried or self.tried[0] != host:
            self.car = None                 # it may be another one
            self.show_car()
        self.waiting, self.tried = False, (host, password)
        self.busy = True
        self.halt.set()
        if not self.known:
            self.hint.configure(text='')
        self.free(False)
        self.text.configure(state='normal')
        self.text.delete('1.0', 'end')
        self.text.configure(state='disabled')
        self.show(None, 'Connecting')
        threading.Thread(target=self.work, args=(job, host, password, choice, target), daemon=True).start()

    def work(self, job, host, password, choice, target):
        try:
            with headunit.HeadUnit(host, password) as unit:
                state = do(job, unit, self, choice, target, lambda text: self.ask('Please check', text))
                if state:
                    self.inbox.put(lambda: self.tell(state, job != 'uninstall'))
                if job in ('install', 'uninstall'):
                    if self.ask('Is the car parked?', PARKED % ' now, so that the menu changes'):
                        try:
                            headunit.restart(unit, self)
                        except Problem as problem:
                            raise Problem('%s, but the head unit was not restarted. Restart it the way you normally do.\n%s' % (
                                'It is installed' if job == 'install' else 'The apps are removed', problem)) from problem
                        if job == 'install':
                            self.log('Then: Vehicle information in the menu of iDrive.' + (
                                ' Start with the connection test: the first line of each page, or the button at the side.' if set(choice) - {'info', 'snow'} else ''))
                    else:
                        self.log('The menu changes after the next restart of the head unit. Restart it the way you normally do, never with /sbin/shutdown.')
            self.inbox.put(lambda: self.finish(True, 'Done'))
        except Problem as problem:
            text, end = str(problem), self.nobody if job == 'connect' and isinstance(problem, headunit.Nobody) else lambda text: self.finish(False, text)
            self.inbox.put(lambda: end(text))
        except Exception as error:          # a fault of this program: say so instead of standing still
            text = 'Unexpected fault: %s: %s' % (type(error).__name__, error)
            self.inbox.put(lambda: self.finish(False, text))

    def tell(self, state, choose):
        """beside each app: is it on the head unit? The switches then stand as it is there"""
        self.connected = True
        self.show_car()
        there = state.on + state.hidden
        for key in KEYS:
            text, colour = (('Not installed', self.SOFT) if key not in there else ('Switched off', self.SOFT) if key in state.hidden else
                            ('Switched itself off', self.RED) if key in state.crashed else ('Installed', self.GREEN) if key in state.same else ('Another version', self.BLUE))
            wrong = self.car.misfit(key) if self.car else ''
            if wrong and key not in there:
                text = wrong
            elif wrong and key in state.on and key not in state.crashed:
                text, colour = 'Installed, not for this car', self.RED
            self.states[key].configure(text=text, fg=colour)
            if choose and there and self.chosen[key].get() != (key in there):
                self.chosen[key].set(key in there)
                self.switches[key].slide()

    def show_car(self):
        car = self.car
        rows = {'Head unit': car.software, 'Engine': car.engine(), 'Gearbox': car.gearbox(), 'Drive': car.drive()} if car else {}
        for name, (left, right) in self.facts.items():
            left.configure(text=name if rows else '')
            text = rows.get(name, '')
            right.configure(text=text if text.startswith('xDrive') else text[:1].upper() + text[1:])

    def finish(self, good, text):
        self.busy = False
        self.show(1 if good else 0, 'Done' if good else 'Stopped')
        self.write(text, 'good' if good else 'bad')
        self.free(True)
        if not good and self.known is not None and (not self.known or self.host.get().strip() == self.filled):
            self.search()                   # another car may be on the cable by now, with another address

    def contact(self, name, link):
        if not can_open(link):
            self.boxes.showinfo(NAME, '%s is not on this PC. Please try one of the others.' % name, parent=self.root)
        elif sys.platform == 'win32':
            os.startfile(link)
        else:
            webbrowser.open(link)

    def about(self):
        if self.boxes.askyesno('About', ABOUT % (NAME, self.version), icon='info', default='no', parent=self.root):
            os.startfile(LICENCES) if sys.platform == 'win32' else webbrowser.open(LICENCES.as_uri())

    def close(self):
        if self.busy and not self.boxes.askyesno(NAME, 'The installer is still working. Close it anyway?', icon='warning', default='no',
                                                 parent=self.root):
            return
        self.halt.set()
        self.root.after_cancel(self.next)
        self.root.destroy()


# ----------------------------------------------------------------------------------------------------------------------------------
def find():
    """the head unit's address for the command line: a quick look on the cable, then all its addresses, else the usual one"""
    for cable in finder.cables():
        found = finder.near(cable)
        if not finder.head_units(found):
            print('Searching all addresses on the cable, about a minute')
            found += finder.everywhere(cable)
        address, text = finder.choose(found)
        if text:
            print(text)
        if address:
            return address
    return HOST


def command_line(options):
    def yes(text):
        return options.yes or input(text + ' [y/N] ').strip().lower() in ('y', 'yes')

    choice = [key for key in KEYS if key in (options.apps or '').split(',')]
    if options.job == 'install' and (not choice or len(choice) != len(options.apps.split(','))):
        raise Problem('install needs --apps with some of these: ' + ','.join(KEYS))
    if options.job == 'restart' and not yes(PARKED % ''):
        return
    host = options.host or find()
    password = getpass.getpass('Root password of %s: ' % host)
    with headunit.HeadUnit(host, password, options.port) as unit:
        do(options.job, unit, headunit.Report(), choice, log_name(), yes)
    if options.job in ('install', 'uninstall'):
        print('The menu changes after the next restart of the head unit: python app.py restart')


def main():
    parser = argparse.ArgumentParser(description=NAME)
    parser.add_argument('job', nargs='?', choices=['check', 'install', 'logs', 'restart', 'uninstall'], help='nothing: open the window')
    parser.add_argument('--apps', help='install: ' + ','.join(KEYS))
    parser.add_argument('--host', help='nothing: look for it on the cable, else %s' % HOST)
    parser.add_argument('--port', type=int, default=22)
    parser.add_argument('--yes', action='store_true', help='yes to all questions, also that the car is parked')
    options = parser.parse_args()
    if not options.job:
        KEPT.append(Window())
        KEPT[0].root.mainloop()
        return
    try:
        command_line(options)
    except Problem as problem:
        sys.exit(str(problem))


if __name__ == '__main__':
    main()

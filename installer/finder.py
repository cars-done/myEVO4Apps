# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kordoff @ Cars Done
"""Finds the head unit's IP address on the ENET cable. No window here: see app.py.

It only knocks on SSH's door and reads the line with which every SSH server says what it is. No login, so the password goes nowhere.
Only the car's cable is searched: a wired network where this PC gave itself an address 169.254.x.x, as Windows does without a router.
Home and office networks, Wi-Fi and VPNs are left alone."""
import asyncio
import ctypes
import socket
import struct
import sys

NET = '169.254.'
USUAL = (NET + '199.99', NET + '199.119', NET + '199.100', NET + '1.0')      # where head units were seen
PORT = 22
BATCH = 1000 if sys.platform == 'win32' else 200        # connections at the same time
NOT_WIRED = (53, 71, 131)                               # Windows' numbers for virtual adapters (VPN), Wi-Fi and tunnels


def windows_table(name):
    """the bytes of one of Windows' network tables, b'' if there is none"""
    size = ctypes.c_ulong(0)
    call = getattr(ctypes.windll.iphlpapi, name)
    call(None, ctypes.byref(size), 0)
    for _ in range(3):                                  # it may grow between the two calls
        room = ctypes.create_string_buffer(size.value + 1024)
        size.value = len(room)
        if call(room, ctypes.byref(size), 0) == 0:
            return room.raw
    return b''


def rows(table, form):
    count, size = struct.unpack_from('<I', table)[0] if table else 0, struct.calcsize(form)
    return [struct.unpack_from(form, table, 4 + number * size) for number in range(count)]


def adapter_type(index):
    row = ctypes.create_string_buffer(860)              # MIB_IFROW: a name of 512 bytes, the index, the type, ...
    struct.pack_into('<I', row, 512, index)
    return struct.unpack_from('<I', row, 516)[0] if ctypes.windll.iphlpapi.GetIfEntry(row) == 0 else 0


def on_cable(address):
    return address.startswith(NET)


def cables():
    """[(this PC's address, number of the adapter)] of the wired networks without a router: the car's is one of them"""
    if sys.platform != 'win32':
        return []
    found = []
    for address, index, _, _, _, _, state in rows(windows_table('GetIpAddrTable'), '<4sIIIIHH'):
        address = socket.inet_ntoa(address)
        if on_cable(address) and not state & 8 and adapter_type(index) not in NOT_WIRED:        # 8: the cable is not in
            found.append((address, index))
    return found


def neighbours(index):
    """the addresses that already answered this PC on that cable. The car's gateway is usually among them"""
    if sys.platform != 'win32':
        return []
    found = []
    for adapter, length, hardware, address, kind in rows(windows_table('GetIpNetTable'), '<II8s4sI'):
        address = socket.inet_ntoa(address)
        if adapter == index and kind == 3 and length == 6 and any(hardware[:6]) and on_cable(address) and not address.endswith('.255.255'):
            found.append(address)                       # 3: learnt, neither invalid nor fixed
    return found


async def knock(own, address, port, wait):
    """(address, what its SSH says it is), None if nobody opens"""
    try:                                                # from our address on the cable, so that no VPN catches it
        reader, writer = await asyncio.wait_for(asyncio.open_connection(address, port, local_addr=(own, 0)), wait)
    except (OSError, asyncio.TimeoutError):
        return None
    try:
        said = await asyncio.wait_for(reader.readline(), 8)
    except (OSError, ValueError, asyncio.TimeoutError):
        said = b''
    writer.transport.abort()
    return address, ''.join(c for c in said.decode('ascii', 'replace') if ' ' <= c <= '~')[:80]


def knock_all(own, addresses, wait, stopped=lambda: False, progress=lambda fraction: None):
    async def run():
        found = []
        for start in range(0, len(addresses), BATCH):
            if stopped():
                break
            progress(start / len(addresses))
            answers = await asyncio.gather(*(knock(own, address, PORT, wait) for address in addresses[start:start + BATCH]))
            found += [answer for answer in answers if answer]
            if any(is_head_unit(*answer) for answer in found):
                break
        return found
    return asyncio.run(run())


def is_head_unit(address, said):
    """BMW's SSH names QNX, the head unit's system. At the usual address anything that opens will do, as if it had been typed"""
    return 'QNX' in said or address == USUAL[0]


def near(cable, stopped=lambda: False):
    """The quick look, a few seconds: the usual addresses, who answered this PC before, then the usual address's neighbourhood"""
    own, index = cable
    first = [address for address in dict.fromkeys((*USUAL, *neighbours(index))) if address != own]
    found = knock_all(own, first, 1.5, stopped)
    if not any(is_head_unit(*answer) for answer in found):
        rest = ['%s199.%d' % (NET, number) for number in range(1, 255)]
        found += knock_all(own, [address for address in rest if address != own and address not in first], 1, stopped)
    return found


def everywhere(cable, stopped=lambda: False, progress=lambda fraction: None):
    """All 65534 addresses the cable can have, about a minute"""
    addresses = ['%s%d.%d' % (NET, *divmod(number, 256)) for number in range(1, 65535)]
    return knock_all(cable[0], [address for address in addresses if address != cable[0]], 0.5, stopped, progress)


def head_units(found):
    return [address for address, said in dict(found).items() if is_head_unit(address, said)]


def choose(found):
    """(the head unit's address, or '' if there is none or more than one; a sentence for the person at the laptop)"""
    units, others = head_units(found), list(dict(found))
    if len(units) == 1:
        return units[0], 'Head unit found at %s' % units[0]
    if units:
        return '', 'More than one answers: %s. Type the one you want' % ', '.join(units[:4])
    if others:
        return '', 'SSH answers at %s, but it does not look like a BMW head unit' % ', '.join(others[:3])
    return '', ''

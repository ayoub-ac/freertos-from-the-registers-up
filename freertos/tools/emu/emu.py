#!/usr/bin/env python3
"""emu.py - run one program in Renode and record what the board does.

    python3 tools/emu/emu.py ELF SECONDS [--repl FILE] [--at T CMD]...
                             [--uart-in T TEXT]...

Runs ELF on the STM32F407 Discovery model (discovery.repl) for SECONDS
of virtual time and prints one event per line, time in microseconds:

    125000 LED green 1        an LED changed state
    250311 UART 250 green     a line the program sent on USART2

--at T CMD runs a Renode monitor command at T seconds, for example
--at 1.5 "sysbus.gpioPortA.button Press". --uart-in T TEXT types TEXT
into USART2 at T seconds. --repl FILE adds devices to the board
(si7021.repl). Used by labs.py; also handy on its own.
"""
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))

PROBE = r'''
em = emulationManager.CurrentEmulation
m = list(em.Machines)[0]
out = open(%(events)r, 'w')
def now():
    return int(m.ElapsedVirtualTime.TimeElapsed.TotalMicroseconds)
def put(text):
    out.write('%%d %%s\n' %% (now(), text))
    out.flush()
def led_watch(name):
    def changed(led, state):
        put('LED %%s %%d' %% (name, 1 if state else 0))
    m['sysbus.gpioPortD.led' + name.capitalize()].StateChanged += changed
for n in ('green', 'orange', 'red', 'blue'):
    led_watch(n)
line = []
def char(b):
    c = chr(b)
    if c == '\n':
        put('UART ' + ''.join(line))
        del line[:]
    elif c != '\r':
        line.append(c)
m['sysbus.usart2'].CharReceived += char
'''


def run(elf, seconds, actions=(), repl=None, timeout=300):
    """Run ELF; actions is a list of (t_seconds, monitor_command);
    repl names an extra platform file. Returns the list of
    (time_us, kind, text) events."""
    with tempfile.TemporaryDirectory() as tmp:
        events = os.path.join(tmp, 'events.txt')
        probe = os.path.join(tmp, 'probe.py')
        with open(probe, 'w') as f:
            f.write(PROBE % {'events': events})
        lines = [
            'mach create "disco"',
            'machine LoadPlatformDescription @%s'
            % os.path.join(HERE, 'discovery.repl'),
        ]
        if repl:
            lines.append('machine LoadPlatformDescription @%s'
                         % os.path.join(HERE, repl))
        lines += [
            'sysbus LoadELF @%s' % os.path.abspath(elf),
            # A watchdog reset restarts the CPU from the vector table
            # in flash; RAM keeps its contents, as on the board.
            'macro reset',
            '"""',
            '    sysbus.cpu VectorTableOffset 0x08000000',
            '"""',
            'include @%s' % probe,
        ]
        t = 0.0
        for at, cmd in sorted(actions, key=lambda a: a[0]):
            if at > t:
                lines.append('emulation RunFor "%.6f"' % (at - t))
                t = at
            lines.append(cmd)
        if seconds > t:
            lines.append('emulation RunFor "%.6f"' % (seconds - t))
        lines.append('quit')
        resc = os.path.join(tmp, 'run.resc')
        with open(resc, 'w') as f:
            f.write('\n'.join(lines) + '\n')
        log = subprocess.run(
            ['renode', '--disable-gui', '--console', '--plain', resc],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            timeout=timeout, text=True).stdout
        for bad in ('There was an error', 'CPU abort', 'Fatal'):
            if bad in log:
                sys.stderr.write(log)
                raise RuntimeError('renode: ' + bad)
        result = []
        with open(events, encoding='latin-1') as f:
            for row in f:
                us, kind, *rest = row.rstrip('\n').split(' ', 2)
                result.append((int(us), kind, rest[0] if rest else ''))
        return result


def main(argv):
    if len(argv) < 3:
        sys.exit(__doc__)
    elf, seconds = argv[1], float(argv[2])
    actions, repl, i = [], None, 3
    while i < len(argv):
        if argv[i] == '--repl':
            repl = argv[i + 1]
            i += 2
            continue
        if argv[i] == '--at':
            actions.append((float(argv[i + 1]), argv[i + 2]))
        elif argv[i] == '--uart-in':
            for k, ch in enumerate(argv[i + 2]):
                actions.append((float(argv[i + 1]) + k * 0.0001,
                                'sysbus.usart2 WriteChar %d' % ord(ch)))
        else:
            sys.exit('unknown option ' + argv[i])
        i += 3
    for us, kind, text in run(elf, seconds, actions, repl):
        print(us, kind, text)


if __name__ == '__main__':
    main(sys.argv)

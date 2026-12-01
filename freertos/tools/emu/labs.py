#!/usr/bin/env python3
"""labs.py - run the book's labs in Renode and check what they do.

    python3 tools/emu/labs.py            every lab
    python3 tools/emu/labs.py two-tasks  one lab (its TARGET name)

Each lab builds nothing: run `make` first (check-all.sh does both).
A lab passes when every check holds; the script prints the events it
judged so the book's expected output can be compared with them.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from emu import run  # noqa: E402

CODE = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                    '..', '..', 'code')
LABS = {}


def lab(path, seconds, actions=(), repl=None, name=None):
    """Register a check for the program at code/<path>. A lab is
    named after its program unless name says otherwise (a program
    with two scenarios)."""
    def wrap(fn):
        LABS[name or os.path.basename(path)] = (path, seconds,
                                                 list(actions), repl, fn)
        return fn
    return wrap


def uart(events):
    return [(t, text) for t, kind, text in events if kind == 'UART']


def led(events, name):
    """(time_us, state) of every change of one LED."""
    out = []
    for t, kind, text in events:
        if kind == 'LED' and text.split()[0] == name:
            out.append((t, int(text.split()[1])))
    return out


def gaps(times):
    return [b - a for a, b in zip(times, times[1:])]


def typed(t, text):
    """Actions that type text into USART2 starting at t seconds."""
    return [(t + k * 0.0001, 'sysbus.usart2 WriteChar %d' % ord(c))
            for k, c in enumerate(text)]


class Fail(Exception):
    pass


def need(cond, what):
    if not cond:
        raise Fail(what)


def near(value, target, tol):
    return abs(value - target) <= tol


def lines_of(ev):
    return [text for t, text in uart(ev)]


def find(lines, prefix):
    """The first line that starts with prefix, with or without a tick
    column in front."""
    for line in lines:
        rest = line.strip().split(' ', 1)[-1].strip()
        if line.strip().startswith(prefix) or rest.startswith(prefix):
            return line
    raise Fail('no line starting with %r' % prefix)


def number_after(line, word):
    parts = line.replace(',', ' ').split()
    return int(parts[parts.index(word) + 1])


def press(t, hold=0.05):
    return [(t, 'sysbus.gpioPortA.button Press'),
            (t + hold, 'sysbus.gpioPortA.button Release')]


def enter(t, text):
    return typed(t, text) + [(t + 0.01, 'sysbus.usart2 WriteChar 13')]


# ---- Chapter 1 -------------------------------------------------------

@lab('ch01/superloop', 2.5, typed(1.0, 'c'))
def superloop(ev):
    lines = lines_of(ev)
    took = find(lines, 'checksum')
    ms = int(took.split()[-2])
    need(450 <= ms <= 550, 'checksum takes about 500 ms (%d)' % ms)
    late = [l for l in lines if 'LED late by' in l]
    need(late, 'the LED is late while the checksum runs')
    need(int(late[0].split()[-2]) >= 200, 'late by 200 ms or more')
    return lines


# ---- Chapter 2 -------------------------------------------------------

@lab('ch02/blink', 0.2)
def blink(ev):
    times = [t for t, s in led(ev, 'green')]
    need(len(times) >= 10, 'green LED toggles at least 10 times')
    g = gaps(times)[1:]
    need(max(g) - min(g) <= 200, 'toggles are evenly spaced')
    return ['green toggles: %d, every %d us' % (len(times), g[0])]


@lab('ch02/hello', 2.05)
def hello(ev):
    lines = lines_of(ev)
    need('PLL: 8 MHz / 8 * 336 / 2 = 168 MHz' in lines, 'PLL line')
    need('clock source: PLL' in lines, 'running on the PLL')
    need('flash wait states: 5' in lines, '5 wait states')
    up = [t for t, text in uart(ev) if text == 'uptime 1 s']
    need(up and near(up[0], 1000000, 1000), 'uptime 1 s at 1 s')
    return lines


# ---- Chapter 3 -------------------------------------------------------

@lab('ch03/two-tasks', 2.05)
def two_tasks(ev):
    lines = lines_of(ev)
    need(lines and lines[0] == 'two-tasks', 'banner first')
    g = gaps([t for t, s in led(ev, 'green')])
    r = gaps([t for t, s in led(ev, 'red')])
    need(all(near(x, 250000, 50) for x in g), 'green every 250 ms')
    need(all(near(x, 400000, 50) for x in r), 'red every 400 ms')
    need('250 green' in lines and '400 red' in lines,
         'tick counts printed')
    return lines[:7]


# ---- Chapter 4 -------------------------------------------------------

@lab('ch04/drift', 1.2)
def drift(ev):
    lines = lines_of(ev)
    until = [int(l.split()[-1]) for l in lines if l.startswith('until')]
    delay = [int(l.split()[-1]) for l in lines if l.startswith('delay')]
    need(until == [100 * i for i in range(1, 11)], 'until: every 100')
    need(delay == [106 + 103 * i for i in range(10)],
         'delay: 106, then every 103')
    return lines


@lab('ch04/preempt', 2.2, typed(1.0, 'c') + typed(2.0, 's'))
def preempt(ev):
    lines = lines_of(ev)
    need(not any('late' in l for l in lines), 'the LED is never late')
    g = gaps([t for t, s in led(ev, 'green')])
    need(all(near(x, 250000, 50) for x in g), 'green every 250 ms')
    took = find(lines, 'checksum')
    need(450 <= int(took.split()[-2]) <= 560, 'checksum about 500 ms')
    need(any(l.strip().startswith('IDLE') for l in lines),
         'stack report')
    return lines


# ---- Chapter 5 -------------------------------------------------------

@lab('ch05/switch-trace', 0.05)
def switch_trace(ev):
    lines = lines_of(ev)
    trace = [l.split() for l in lines
             if len(l.split()) == 2 and l.split()[0].isdigit()]
    names = [n for t, n in trace if n in ('A', 'B', 'C')]
    need(names[:6] == ['A', 'B', 'C', 'A', 'B', 'C'], 'A B C rotate')
    h = [int(t) for t, n in trace if n == 'H']
    need(h[:5] == [0, 5, 10, 15, 20], 'H every 5 ticks')
    need('fffffffd (basic frame)' in find(lines, 'A: saved'),
         'A: basic frame')
    need('ffffffed (FPU frame)' in find(lines, 'C: saved'),
         'C: FPU frame')
    for who in 'AC':
        words = find(lines, who + ': pc').replace(',', '').split()
        pc, code = int(words[2], 16), int(words[6], 16)
        need(0 <= pc - (code & ~1) < 0x40, who + ': pc in its code')
    return lines


# ---- Chapter 6 -------------------------------------------------------

@lab('ch06/pipeline', 1.2, typed(0.5, 'p') + typed(1.1, 'l'))
def pipeline(ev):
    lines = lines_of(ev)
    drops = [l for l in lines if 'queue full' in l]
    need(len(drops) == 7, '7 readings dropped (%d)' % len(drops))
    need('filter: back, raw_q holds 8' in lines, 'raw_q full')
    need(any(l.startswith('logger: nothing') for l in lines),
         'logger timed out')
    need(any(l.startswith('latest: seq') for l in lines), 'peek')
    return lines


# ---- Chapter 7 -------------------------------------------------------

@lab('ch07/button-isr', 1.5, press(0.5) + [
        (1.0, 'sysbus.gpioPortA.button Press'),
        (1.002, 'sysbus.gpioPortA.button Release'),
        (1.004, 'sysbus.gpioPortA.button Press'),
        (1.1, 'sysbus.gpioPortA.button Release')] + press(1.3))
def button_isr(ev):
    lines = lines_of(ev)
    p = [l for l in lines if l.startswith('press')]
    need(len(p) == 3, 'three presses counted (%d)' % len(p))
    need(p[2].endswith('(1 bounces ignored)'), 'one bounce ignored')
    need(len(led(ev, 'orange')) == 3, 'orange toggles per press')
    return lines


@lab('ch07/uart-rx', 0.5, enter(0.2, 'hello world'))
def uart_rx(ev):
    lines = lines_of(ev)
    need('got "hello world" (11 chars, 0 lost)' in lines, 'line')
    return lines


# ---- Chapter 8 -------------------------------------------------------

@lab('ch08/inversion', 0.8)
def inversion(ev):
    lines = lines_of(ev)
    s = [l for l in lines if 'for the semaphore' in l][0]
    m = [l for l in lines if 'for the mutex' in l][0]
    ws, wm = number_after(s, 'waited'), number_after(m, 'waited')
    need(110 <= ws <= 135, 'semaphore: about 125 ms (%d)' % ws)
    need(20 <= wm <= 30, 'mutex: about 25 ms (%d)' % wm)
    need(any('ran at priority 3' in l for l in lines), 'inheritance')
    return lines


@lab('ch08/lost-update', 1.0)
def lost_update(ev):
    lines = lines_of(ev)
    none = find(lines, 'with nothing')
    need(number_after(none, 'nothing:') < 400000, 'updates lost')
    need(' 0 lost' in find(lines, 'with a mutex'), 'mutex: none lost')
    need(' 0 lost' in find(lines, 'with a critical'),
         'critical section: none lost')
    return lines


# ---- Chapter 9 -------------------------------------------------------

@lab('ch09/notify', 0.6)
def notify(ev):
    lines = lines_of(ev)
    c = [(t, l) for t, l in uart(ev) if 'counter: 25 ' in l]
    need(c and near(c[0][0], 250000, 5000), '25 interrupts near 250 ms')
    sup = [l for l in lines if 'supervisor' in l]
    need(len(sup) == 2 and all(l.endswith('bits 7') for l in sup),
         'supervisor saw all three stages twice')
    need(len([l for l in lines if 'passed the sync' in l]) == 6,
         'six sync passes')
    return lines


@lab('ch09/stream-rx', 0.4, enter(0.1, 'the quick brown fox jumps')
     + enter(0.2, 'led on'))
def stream_rx(ev):
    lines = lines_of(ev)
    r = find(lines, 'reader: 26 bytes')
    need(number_after(r, 'in') < 26, 'fewer wake-ups than bytes')
    need('command: "led on" (6 bytes, one message)' in lines, 'msg')
    return lines


# ---- Chapter 10 ------------------------------------------------------

@lab('ch10/timers', 4.0, press(0.7) + press(1.7))
def timers(ev):
    o = led(ev, 'orange')
    need(len(o) == 2 and o[0][1] == 1 and o[1][1] == 0, 'on, then off')
    need(near(o[0][0], 700000, 1000), 'on at the first press')
    need(near(o[1][0], 3700000, 2000), 'off 2 s after the second')
    b = gaps([t for t, s in led(ev, 'blue')])
    need(all(near(x, 500000, 100) for x in b), 'blue every 500 ms')
    return lines_of(ev)


@lab('ch10/tickless', 2.1)
def tickless(ev):
    lines = lines_of(ev)
    rep = [l for l in lines if 'SysTick interrupts' in l]
    need(rep, 'report printed')
    for l in rep:
        need(number_after(l, 'ms:') < 50, 'far fewer than 1000 ticks')
    g = gaps([t for t, s in led(ev, 'green')])
    need(all(near(x, 200000, 100) for x in g), 'LED still every 200')
    return lines


# ---- Chapter 11 ------------------------------------------------------

@lab('ch11/heap', 0.1)
def heap(ev):
    lines = lines_of(ev)
    need(find(lines, 'freed 0, 2, 4').endswith('blocks 4'), 'holes')
    need(find(lines, 'freed 1, 3, 5').endswith('blocks 1'), 'merged')
    return lines


@lab('ch11/overflow', 1.0)
def overflow(ev):
    lines = lines_of(ev)
    marks = [int(l.split()[2]) for l in lines if l.startswith('depth')]
    need(marks == sorted(marks, reverse=True), 'mark shrinks')
    need(any(l.startswith('STACK OVERFLOW in deep') for l in lines),
         'overflow caught')
    return lines


@lab('ch11/static', 0.7)
def static(ev):
    lines = lines_of(ev)
    got = [(t, l) for t, l in uart(ev) if ' got ' in l]
    need([l.split()[-1] for t, l in got] == ['1', '2', '3', '4', '5'],
         'five numbers in order')
    need(all(near(t, 100000 * (i + 1), 1000)
             for i, (t, l) in enumerate(got)), 'one every 100 ms')
    return lines


# ---- Chapter 12 ------------------------------------------------------

@lab('ch12/dma-console', 1.1)
def dma_console(ev):
    lines = lines_of(ev)
    need('alpha   wrote 10 lines, 0 errors' in lines, 'alpha 10')
    need('bravo   wrote 6 lines, 0 errors' in lines, 'bravo 6')
    need('charlie wrote 4 lines, 0 errors' in lines, 'charlie 4')
    body = [l for l in lines if 'of a longer message' in l]
    need(body and all(l.split()[2] == 'line' and len(l.split()) == 8
                      for l in body), 'every line whole')
    return lines


@lab('ch12/sensor', 2.1, [(0.01, 'sysbus.i2c1.si7021 Temperature 23.5'),
                          (0.011, 'sysbus.i2c1.si7021 Humidity 45'),
                          (1.2, 'sysbus.i2c1.si7021 Temperature 30.25'),
                          (1.7, 'sysbus.i2c1.si7021 Temperature -5.25')],
     repl='si7021.repl')
def sensor(ev):
    lines = lines_of(ev)
    c = [l for l in lines if 'climate:' in l]
    need(c and c[0].endswith('climate: 23.50 C, 45.0 %RH'), '23.50')
    need(c[2].endswith('climate: 30.25 C, 45.0 %RH'), 'follows')
    need(c[-1].endswith('climate: -5.25 C, 45.0 %RH'), 'below zero')
    need(any('probe: 0x4A timeout' in l for l in lines), 'no DAC')
    return lines


# ---- Chapter 13 ------------------------------------------------------

@lab('ch13/fault', 0.2, typed(0.1, 'u'), name='fault-udf')
def fault_udf(ev):
    lines = lines_of(ev)
    need('HARD FAULT' in lines, 'handler ran')
    need('CFSR 00010000' in find(lines, 'CFSR'), 'UNDEFINSTR')
    need(find(lines, 'task').endswith('crash'), 'task named')
    return lines


@lab('ch13/fault', 0.2, typed(0.1, 'd'), name='fault-div')
def fault_div(ev):
    lines = lines_of(ev)
    need('CFSR 02000000' in find(lines, 'CFSR'), 'DIVBYZERO')
    return lines


@lab('ch13/top', 2.1, typed(1.0, 't') + typed(2.0, 't'))
def top(ev):
    lines = lines_of(ev)
    busy = [l for l in lines if l.startswith('busy')]
    idle = [l for l in lines if l.startswith('IDLE')]
    need(len(busy) == 2, 'two tables')
    need(all(28 <= int(l.split()[-1]) <= 32 for l in busy), 'busy 30%')
    need(all(68 <= int(l.split()[-1]) <= 72 for l in idle), 'idle 70%')
    return lines


# ---- Chapter 14 ------------------------------------------------------

@lab('ch14/logger', 9.0, [
        (0.01, 'sysbus.i2c1.si7021 Temperature 21.5'),
        (0.011, 'sysbus.i2c1.si7021 Humidity 40')]
     + enter(0.5, 'help') + enter(3.6, 'log 3') + enter(3.8, 'rate 250')
     + enter(4.95, 'tasks') + enter(5.1, 'stats') + enter(5.3, 'hang'),
     repl='si7021.repl')
def logger(ev):
    lines = lines_of(ev)
    boots = [t for t, l in uart(ev) if l == 'logger']
    need(len(boots) == 2, 'started twice: the watchdog reset it')
    need(lines.count(' 1023   21.50 C   40.0 %RH') == 1, 'log record')
    need('rate: 250 ms' in lines, 'rate changed')
    miss = find(lines, 'monitor: climate missed')
    need(miss.split()[0] == '7000', 'missed at 7000 ms')
    need(near(boots[1], 8000000, 50000), 'reset 2 s after last feed')
    need('last run: climate stopped checking in at 7000 ms' in lines,
         'crash record survived the reset')
    return lines

def main(argv):
    names = []
    for arg in argv[1:] or list(LABS):   # a program name runs all
        found = [n for n, l in LABS.items()  # of its scenarios
                 if n == arg or os.path.basename(l[0]) == arg]
        if not found:
            sys.exit('no lab named ' + arg)
        names += [n for n in found if n not in names]
    failed = 0
    for name in names:
        path, seconds, actions, repl, check = LABS[name]
        elf = os.path.join(CODE, path, 'build',
                           os.path.basename(path) + '.elf')
        try:
            ev = run(elf, seconds, actions, repl)
            shown = check(ev)
            print('PASS %s' % name)
            for line in shown or []:
                print('    ' + line)
        except (Fail, RuntimeError, OSError) as e:
            failed += 1
            print('FAIL %s: %s' % (name, e))
    print('%d of %d labs passed' % (len(names) - failed, len(names)))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))

#!/usr/bin/env python3
"""labs.py - run the book's labs on the NUCLEO-G431RB and check them.

    python3 tools/labs.py            every lab
    python3 tools/labs.py two-tasks  one lab (its TARGET name)

Each lab programs the board, records its console (tools/board.py)
and checks what it printed. Run `make` first (check-all.sh does both).
A lab passes when every check holds; the script prints the lines it
judged, which are the book's expected output. Each run also updates
research/lab-results.txt (one section per lab) and writes the whole
console with host times to research/runs/<lab>.log.
"""
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import board  # noqa: E402

CODE = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                    '..', 'code')
RESEARCH = os.path.join(CODE, '..', 'research')
RESULTS = os.path.join(RESEARCH, 'lab-results.txt')
LABS = {}


def lab(path, seconds, typed=(), presses=(), name=None):
    """Register a check for the program at code/<path>. A lab is
    named after its program unless name says otherwise."""
    def wrap(fn):
        LABS[name or os.path.basename(path)] = (path, seconds,
                                                 list(typed),
                                                 list(presses), fn)
        return fn
    return wrap


class Fail(Exception):
    pass


def need(cond, what):
    if not cond:
        raise Fail(what)


def texts(rec):
    return [t for _, t in rec]


def find(lines, prefix):
    """The first line that starts with prefix, with or without a tick
    column in front."""
    for line in lines:
        rest = line.strip().split(' ', 1)[-1].strip()
        if line.strip().startswith(prefix) or rest.startswith(prefix):
            return line
    raise Fail('no line starting with %r' % prefix)


def number_after(line, word):
    parts = line.replace(',', ' ').replace('(', ' ').split()
    return int(parts[parts.index(word) + 1])


def ticks(lines, word):
    """Leading tick of every line whose second word is word."""
    out = []
    for l in lines:
        p = l.split()
        if len(p) >= 2 and p[0].isdigit() and p[1].rstrip(':') == word:
            out.append(int(p[0]))
    return out


def gaps(xs):
    return [b - a for a, b in zip(xs, xs[1:])]


def enter(t, text):
    return [(t, text + '\r')]


# ---- Chapter 1 -------------------------------------------------------

@lab('ch01/superloop', 2.5, [(1.0, 'c')])
def superloop(rec):
    lines = texts(rec)
    ms = int(find(lines, 'checksum').split()[-2])
    need(400 <= ms <= 600, 'checksum takes about 500 ms (%d)' % ms)
    late = [l for l in lines if 'LED late by' in l]
    need(late and int(late[0].split()[-2]) >= 100,
         'the LED is late while the checksum runs')
    return lines


# ---- Chapter 2 -------------------------------------------------------

def odr_samples(n, every_ms):
    """Read GPIOA_ODR n times over the debug port, every_ms apart."""
    cmds = ['init']
    for _ in range(n):
        cmds += ['mdw 0x48000014', 'sleep %d' % every_ms]
    out = board.openocd(*(cmds + ['shutdown']))
    vals = [int(l.split(':')[1].split()[0], 16)
            for l in out.splitlines() if l.startswith('0x48000014:')]
    return [(v >> 5) & 1 for v in vals]


def blink_check():
    elf = os.path.join(CODE, 'ch02', 'blink', 'build', 'blink.elf')
    board.flash(elf)
    time.sleep(0.5)
    bits = odr_samples(40, 50)
    changes = sum(1 for a, b in zip(bits, bits[1:]) if a != b)
    need(len(bits) == 40, 'read ODR 40 times (%d)' % len(bits))
    need(changes >= 2, 'LD2 (PA5) toggles (%d changes in 2 s)' % changes)
    return ['ODR bit 5 over 2 s: ' + ''.join(map(str, bits)),
            '%d changes' % changes]


# ---- Chapter 2 -------------------------------------------------------

@lab('ch02/hello', 2.3)
def hello(rec):
    lines = texts(rec)
    need('PLL: 16 MHz / 4 * 85 / 2 = 170 MHz' in lines, 'PLL line')
    need('clock source: PLL' in lines, 'running on the PLL')
    need('flash wait states: 4' in lines, '4 wait states')
    up = [t for t, text in rec if text == 'uptime 2 s']
    one = [t for t, text in rec if text == 'uptime 1 s']
    need(up and one and 0.95 <= up[0] - one[0] <= 1.05,
         'one second between uptime lines')
    return lines


# ---- Chapter 3 -------------------------------------------------------

@lab('ch03/two-tasks', 2.2)
def two_tasks(rec):
    lines = texts(rec)
    need(lines and lines[0] == 'two-tasks', 'banner first')
    g, b = ticks(lines, 'green'), ticks(lines, 'beat')
    # vTaskDelay() counts from the tick it is called at: a line still
    # going out when the next tick comes moves the rest by one tick.
    need(len(g) >= 8 and g[0] == 0
         and all(d in (250, 251) for d in gaps(g)),
         'green every 250 ticks')
    need(len(b) >= 5 and b[0] == 0
         and all(d in (400, 401) for d in gaps(b)),
         'beat every 400 ticks')
    return lines[:8]


# ---- Chapter 4 -------------------------------------------------------

@lab('ch04/drift', 1.3)
def drift(rec):
    lines = texts(rec)
    until = [int(l.split()[-1]) for l in lines if l.startswith('until')]
    delay = [int(l.split()[-1]) for l in lines if l.startswith('delay')]
    need(until == [100 * i for i in range(1, 11)], 'until: every 100')
    need(len(delay) == 10 and all(g > 100 for g in gaps(delay)),
         'delay drifts every period')
    return lines


@lab('ch04/preempt', 2.4, [(1.0, 'c'), (2.0, 's')])
def preempt(rec):
    lines = texts(rec)
    need(not any('late' in l for l in lines), 'the LED is never late')
    ms = int(find(lines, 'checksum').split()[-2])
    need(400 <= ms <= 650, 'checksum about 500 ms (%d)' % ms)
    need(any(l.strip().startswith('IDLE') for l in lines),
         'stack report')
    return lines


# ---- Chapter 5 -------------------------------------------------------

@lab('ch05/switch-trace', 0.5)
def switch_trace(rec):
    lines = texts(rec)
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

@lab('ch06/pipeline', 1.3, [(0.5, 'p'), (1.1, 'l')])
def pipeline(rec):
    lines = texts(rec)
    drops = [l for l in lines if 'queue full' in l]
    need(len(drops) == 7, '7 readings dropped (%d)' % len(drops))
    need('filter: back, raw_q holds 8' in lines, 'raw_q full')
    need(any(l.startswith('logger: nothing') for l in lines),
         'logger timed out')
    need(any(l.startswith('latest: seq') for l in lines), 'peek')
    return lines


# ---- Chapter 7 -------------------------------------------------------

@lab('ch07/button-isr', 2.0,
     presses=[(0.5, [0]), (1.0, [0, 4]), (1.4, [0])])
def button_isr(rec):
    lines = texts(rec)
    p = [l for l in lines if l.startswith('press')]
    need(len(p) == 3, 'three presses counted (%d)' % len(p))
    need(p[2].endswith('(1 bounces ignored)'), 'one bounce ignored')
    return lines


@lab('ch07/uart-rx', 0.6, enter(0.2, 'hello world'))
def uart_rx(rec):
    lines = texts(rec)
    need('got "hello world" (11 chars, 0 lost)' in lines, 'line')
    return lines


# ---- Chapter 8 -------------------------------------------------------

@lab('ch08/inversion', 0.9)
def inversion(rec):
    lines = texts(rec)
    s = [l for l in lines if 'for the semaphore' in l][0]
    m = [l for l in lines if 'for the mutex' in l][0]
    ws, wm = number_after(s, 'waited'), number_after(m, 'waited')
    need(105 <= ws <= 140, 'semaphore: about 125 ms (%d)' % ws)
    need(18 <= wm <= 32, 'mutex: about 25 ms (%d)' % wm)
    need(any('ran at priority 3' in l for l in lines), 'inheritance')
    return lines


@lab('ch08/lost-update', 1.5)
def lost_update(rec):
    lines = texts(rec)
    need(number_after(find(lines, 'with nothing'), 'nothing:') < 400000,
         'updates lost')
    need(' 0 lost' in find(lines, 'with a mutex'), 'mutex: none lost')
    need(' 0 lost' in find(lines, 'with a critical'),
         'critical section: none lost')
    return lines


# ---- Chapter 9 -------------------------------------------------------

@lab('ch09/notify', 0.7)
def notify(rec):
    lines = texts(rec)
    c = [l for l in lines if 'counter: 25 ' in l]
    need(c and 245 <= int(c[0].split()[0]) <= 255,
         '25 interrupts near 250 ms')
    sup = [l for l in lines if 'supervisor' in l]
    need(len(sup) == 2 and all(l.endswith('bits 7') for l in sup),
         'supervisor saw all three stages twice')
    need(len([l for l in lines if 'passed the sync' in l]) == 6,
         'six sync passes')
    return lines


@lab('ch09/stream-rx', 0.6, enter(0.1, 'the quick brown fox jumps')
     + enter(0.3, 'led on'))
def stream_rx(rec):
    lines = texts(rec)
    r = find(lines, 'reader: 26 bytes')
    need(number_after(r, 'in') < 26, 'fewer wake-ups than bytes')
    need('command: "led on" (6 bytes, one message)' in lines, 'msg')
    return lines


# ---- Chapter 10 ------------------------------------------------------

@lab('ch10/timers', 4.5, presses=[(0.7, [0]), (1.7, [0])])
def timers(rec):
    lines = texts(rec)
    on = ticks(lines, 'button')
    off = ticks(lines, 'backlight')
    need(len(on) == 2, 'two presses reported (%d)' % len(on))
    # A callback reads the tick when it runs, after any callback
    # ahead of it in the timer task has printed: allow 2 ticks.
    need(len(off) == 1 and 2000 <= off[0] - on[1] <= 2002,
         'LD2 off 2 s after the second press')
    beats = ticks(lines, 'heartbeat')
    need(len(beats) >= 3 and all(998 <= g <= 1002 for g in gaps(beats)),
         'heartbeat every 1000 ticks')
    return lines


@lab('ch10/tickless', 2.2)
def tickless(rec):
    lines = texts(rec)
    rep = [l for l in lines if 'SysTick interrupts' in l]
    need(rep, 'report printed')
    for l in rep:
        need(number_after(l, 'ms:') < 50, 'far fewer than 1000 ticks')
    return lines


# ---- Chapter 11 ------------------------------------------------------

@lab('ch11/heap', 0.5)
def heap(rec):
    lines = texts(rec)
    need(find(lines, 'freed 0, 2, 4').endswith('blocks 4'), 'holes')
    need(find(lines, 'freed 1, 3, 5').endswith('blocks 1'), 'merged')
    return lines


@lab('ch11/overflow', 1.2)
def overflow(rec):
    lines = texts(rec)
    marks = [int(l.split()[2]) for l in lines if l.startswith('depth')]
    need(marks == sorted(marks, reverse=True), 'mark shrinks')
    need(any(l.startswith('STACK OVERFLOW in deep') for l in lines),
         'overflow caught')
    return lines


@lab('ch11/static', 0.8)
def static(rec):
    lines = texts(rec)
    got = [l.split() for l in lines if ' got ' in l]
    need([g[-1] for g in got] == ['1', '2', '3', '4', '5'],
         'five numbers in order')
    need([int(g[0]) for g in got] == [100, 200, 300, 400, 500],
         'one every 100 ticks')
    return lines


# ---- Chapter 12 ------------------------------------------------------

@lab('ch12/dma-console', 1.3)
def dma_console(rec):
    lines = texts(rec)
    need('alpha   wrote 10 lines, 0 errors' in lines, 'alpha 10')
    need('bravo   wrote 6 lines, 0 errors' in lines, 'bravo 6')
    need('charlie wrote 4 lines, 0 errors' in lines, 'charlie 4')
    body = [l for l in lines if 'of a longer message' in l]
    need(body and all(l.split()[2] == 'line' and len(l.split()) == 8
                      for l in body), 'every line whole')
    return lines


@lab('ch12/adc-share', 3.2)
def adc_share(rec):
    lines = texts(rec)
    temps = [l for l in lines if 'climate:' in l and ' C ' in l]
    need(len(temps) >= 3, 'temperature read every 500 ms')
    for l in temps:
        c = float(l.split()[2])
        need(10.0 <= c <= 70.0, 'plausible chip temperature (%s)' % c)
    vref = [number_after(l, 'VREF+') for l in lines if 'VREF+' in l]
    need(vref and all(3100 <= v <= 3450 for v in vref),
         'VREF+ near 3.25 V (JP8 1-2) or 3.3 V (JP8 2-3)')
    need(any('supply: timeout' in l for l in lines), 'the timeout path')
    need(any('VREF+' in l for l in lines[lines.index(
        [l for l in lines if 'supply: timeout' in l][0]):]),
         'the driver works again after the timeout')
    return lines


# ---- Chapter 13 ------------------------------------------------------

@lab('ch13/fault', 0.5, [(0.2, 'u')], name='fault-udf')
def fault_udf(rec):
    lines = texts(rec)
    need('HARD FAULT' in lines, 'handler ran')
    need('CFSR 00010000' in find(lines, 'CFSR'), 'UNDEFINSTR')
    need(find(lines, 'task').endswith('crash'), 'task named')
    return lines


@lab('ch13/fault', 0.5, [(0.2, 'd')], name='fault-div')
def fault_div(rec):
    lines = texts(rec)
    need('CFSR 02000000' in find(lines, 'CFSR'), 'DIVBYZERO')
    return lines


@lab('ch13/top', 2.3, [(1.0, 't'), (2.0, 't')])
def top(rec):
    lines = texts(rec)
    busy = [l for l in lines if l.startswith('busy')]
    idle = [l for l in lines if l.startswith('IDLE')]
    need(len(busy) == 2, 'two tables')
    need(all(27 <= int(l.split()[-1]) <= 33 for l in busy), 'busy 30%')
    need(all(64 <= int(l.split()[-1]) <= 73 for l in idle), 'idle 70%')
    return lines


# ---- Chapter 14 ------------------------------------------------------

@lab('ch14/logger', 9.5, enter(0.5, 'help') + enter(3.6, 'log 3')
     + enter(3.8, 'rate 250') + enter(4.95, 'tasks')
     + enter(5.1, 'stats') + enter(5.3, 'hang'))
def logger(rec):
    lines = texts(rec)
    boots = [t for t, l in rec if l == 'logger']
    need(len(boots) == 2, 'started twice: the watchdog reset it')
    need(any(l.startswith(' 1000 ') and ' C ' in l for l in lines),
         'log record at 1000 ms')
    need('rate: 250 ms' in lines, 'rate changed')
    miss = find(lines, 'monitor: climate missed')
    need(miss.split()[0] == '7000', 'missed at 7000 ms')
    # Last reload at 6.0 s; LSI 29.5-34 kHz makes the 2 s timeout
    # 1.88-2.17 s (DS12589 Table 44).
    need(1.8 <= boots[1] - 6.0 <= 2.3, 'reset about 2 s after the '
         'last reload (%.2f s)' % (boots[1] - 6.0))
    flags = [l for l in lines if l.startswith('reset flags')]
    need(len(flags) == 2 and 'watchdog' in flags[1],
         'the second start reports a watchdog reset')
    need('last run: climate stopped checking in at 7000 ms' in lines,
         'crash record survived the reset')
    return lines


def save(name, head, shown, rec):
    """Replace lab name's section in RESULTS; keep the others."""
    sections, cur = {}, None
    if os.path.exists(RESULTS):
        with open(RESULTS, encoding='utf-8') as f:
            for line in f.read().splitlines():
                if line.startswith(('PASS ', 'FAIL ')):
                    cur = line.split()[1].rstrip(':')
                    sections[cur] = []
                if cur:
                    sections[cur].append(line)
    sections[name] = [head] + ['    ' + l for l in shown or []]
    order = ['blink'] + list(LABS)
    os.makedirs(RESEARCH, exist_ok=True)
    with open(RESULTS, 'w', encoding='utf-8', newline='\n') as f:
        for n in sorted(sections, key=lambda n: order.index(n)
                        if n in order else len(order)):
            f.write('\n'.join(sections[n]) + '\n')
    if rec:
        os.makedirs(os.path.join(RESEARCH, 'runs'), exist_ok=True)
        with open(os.path.join(RESEARCH, 'runs', name + '.log'), 'w',
                  encoding='utf-8', newline='\n') as f:
            f.write(time.strftime('# %Y-%m-%d %H:%M\n'))
            for t, text in rec:
                f.write('%8.3f %s\n' % (t, text))


def main(argv):
    names = []
    for arg in argv[1:] or ['blink'] + list(LABS):
        found = [n for n, l in LABS.items()
                 if n == arg or os.path.basename(l[0]) == arg]
        if arg == 'blink':
            found = ['blink']
        if not found:
            sys.exit('no lab named ' + arg)
        names += [n for n in found if n not in names]
    failed = 0
    for name in names:
        rec = []
        try:
            if name == 'blink':
                shown = blink_check()
            else:
                path, seconds, typed, presses, check = LABS[name]
                elf = os.path.join(CODE, path, 'build',
                                   os.path.basename(path) + '.elf')
                rec = board.run(elf, seconds, typed, presses)
                shown = check(rec)
            head = 'PASS %s' % name
        except (Fail, RuntimeError, OSError, IndexError) as e:
            failed += 1
            head, shown = 'FAIL %s: %s' % (name, e), texts(rec)
        print(head)
        for line in shown or []:
            print('    ' + line)
        save(name, head, shown, rec)
    print('%d of %d labs passed' % (len(names) - failed, len(names)))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))

import re
import subprocess, sys, time
from pathlib import Path

import tempfile
scratch = tempfile.TemporaryDirectory(dir='/tmp')
log = Path(scratch.name) / 'debug.log'
sys.argv[-1] = 'file:' + str(log)
log.write_text('')
disk = Path(scratch.name) / 'disk.img'
disk.write_bytes(bytes(1024 * 1024))
sys.argv.extend(['-drive', f'file={disk},format=raw,if=ide,index=1'])
with subprocess.Popen(sys.argv[1:] + ['-display','none','-monitor','stdio'],
                      stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, text=True) as vm:
    def wait(message):
        for _ in range(150):
            if message in log.read_text():
                print('PASS', message)
                return
            time.sleep(.05)
        raise RuntimeError(log.read_text())
    try:
        wait('LWelcome to New Age OS\nKernel initialized successfully.')
        def monitor(command):
            print(command, file=vm.stdin, flush=True)
        video = Path(scratch.name) / 'video'
        monitor(f'pmemsave 0xb8000 320 "{video}"')
        for _ in range(60):
            if video.exists() and video.stat().st_size == 320:
                break
            time.sleep(.05)
        cells = video.read_bytes()[::2]
        assert cells.startswith(b'Welcome to New Age OS')
        assert cells[80:].startswith(b'Kernel initialized successfully.')
        print('PASS VGA text')
        def type_keys(text):
            for ch in text:
                name = {' ': 'spc', '\n': 'ret', '\b': 'backspace'}.get(ch, ch)
                monitor(f'sendkey {name} 15')
                time.sleep(.06)
        type_keys('hi\b')
        wait('hi\b')
        wait('Page reuse OK')
        wait('Tasks: keyboard terminal')
        wait('Disk ready')
        type_keys('\bwrite note hello\n')
        wait('Saved')
        type_keys('read note\n')
        wait('read note\nhello\n')
        assert disk.read_bytes()[:17] == b'note' + bytes(8) + b'hello'
        type_keys('inspect\n')
        wait('IDE requests: reads=3 writes=1')
        assert re.search(r'Keyboard IRQs: [1-9]\d*   Idle halts: [1-9]\d*   Dropped bytes: 0',
                         log.read_text())
        print('PASS shell IRQs and idle halts')
        for _ in range(2):
            type_keys('uptime\n')
        samples = re.findall(r'Ticks: (\d+)', log.read_text())
        assert len(samples) == 2 and int(samples[1]) > int(samples[0]) > 0
        print('PASS timer advances', samples)
        type_keys('bench\ntasks\n')
        wait('Workers running')
        type_keys('bench\n')
        wait('Already running')
        time.sleep(3)
        type_keys('tasks\n')
        wait('Workers idle')
        reports = re.findall(r'Worker (\d)   Slices: (\d+)   Iterations: (\d+)', log.read_text())
        assert len(reports) == 4, reports
        for before, after in zip(reports[:2], reports[2:]):
            assert int(after[1]) == 100 and int(after[2]) > int(before[2]) > 0, reports
        print('PASS preemptive scheduling', reports)
        type_keys('off\n')
        assert vm.wait(timeout=5) == 0
        log.write_text('')
        with subprocess.Popen(sys.argv[1:] + ['-display','none','-monitor','stdio'],
                              stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, text=True) as reboot:
            try:
                vm = reboot
                wait('Type help')
                type_keys('read note\n')
                wait('read note\nhello\n')
                print('PASS reboot persistence')
            finally:
                reboot.terminate()
    finally:
        vm.terminate()

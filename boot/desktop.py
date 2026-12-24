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
registers = Path(scratch.name) / 'monitor'
with registers.open('w') as output, subprocess.Popen(sys.argv[1:] + ['-display','none','-monitor','stdio'],
                      stdin=subprocess.PIPE, stdout=output, text=True) as vm:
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
        wait('Disk ready\n1')
        def check_idle():
            offset = registers.stat().st_size
            for _ in range(20):
                monitor('info registers')
                time.sleep(.05)
                if b'HLT=1' in registers.read_bytes()[offset:]:
                    print('PASS idle CPU halted')
                    return
            raise AssertionError('CPU did not halt')
        check_idle()
        monitor('sendkey 2')
        wait('Disk ready\n12')
        video = Path(scratch.name) / 'pixels'
        monitor(f'pmemsave 0xa0000 64000 "{video}"')
        for _ in range(60):
            if video.exists() and video.stat().st_size == 64000:
                break
            time.sleep(.05)
        data = video.read_bytes()
        assert data[63*320+16] == 1 and data[48*320+16] == 7
        print('PASS graphical selection')
        monitor('mouse_button 1')
        wait('Disk ready\n121')
        check_idle()
        monitor('mouse_move 0 15')
        wait('Disk ready\n1212')
        check_idle()
        monitor('sendkey q')
        assert vm.wait(timeout=5) == 0
    finally:
        vm.terminate()

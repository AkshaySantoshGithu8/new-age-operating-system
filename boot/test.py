import subprocess, sys, time
from pathlib import Path

log = Path('build/debug.log')
log.write_text('')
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
        wait('L')
    finally:
        vm.terminate()

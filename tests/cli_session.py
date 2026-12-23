"""Drive the actual RV32 shell over UART with a disposable block device."""
import os, select, subprocess, tempfile, time, struct
from pathlib import Path

commands = [
    'help',
    'about',
    'version',
    'prompt $',
    'print hello',
    'platform',
    'screenmode 0',
    'screenmode 1',
    'cls',
    'clear',
    'echo hello',
    'history',
    'date',
    'uptime',
    'ps',
    'tasks',
    'top',
    'cpuinfo',
    'memmap',
    'meminfo',
    'heapinfo',
    'stackinfo',
    'interrupts',
    'devices',
    'diskinfo',
    'syscalls',
    'ls',
    'cat note',
    'touch note',
    'write note Hello from SMKOS',
    'rm note',
    'df',
    'pwd',
    'cd /',
    'sleep 1',
    'scheduler stats',
    'uart',
    'virtio',
    'timer',
    'cp note copy',
    'mv copy moved',
    'format yes',
    'spawn spawn-a.elf',
    'priority 2 3',
    'kill 2',
    'regs',
    'csr',
    'pmp',
    'memdump 0x80000000',
    'decode 0x002081b3',
    'disasm 0x80000000',
    'benchmark',
    'theme on',
    'theme off',
    'settings',
    'run hello-c',
    'archlab help',
    'gui',
    'mkdir documents',
    'mem help',
    'mem stats',
    'mem blocks',
    'mem stack',
    'mem endian',
    'mem test',
    'hw stats',
    'hw atomic',
    'hw test',
    'sched help',
    'sched rr',
    'sched fcfs',
    'sched prio',
    'sched pprio',
    'sched rr',
    'hello-asm',
    'hello-c',
    'run date',
    'run ls',
    'ipc-demo',
    'sched-demo',
    'sched-lab',
    'fbdump',
    'snake',
    'tetris',
    'echo helloo\x7f',
    '\x1b[A',
]

def session(elf, disk, cases, prompt=b'> '):
    args = ['qemu-system-riscv32','-machine','virt','-bios','none','-cpu','rv32,pmp=true','-m','64','-nographic','-serial','stdio','-monitor','none','-drive','file=apps/disc.tar,format=raw,if=pflash,unit=1','-kernel',elf]
    if disk:
        args += ['-global','virtio-mmio.force-legacy=false','-drive',f'file={disk},format=raw,if=none,id=d','-device','virtio-blk-device,drive=d']
    with subprocess.Popen(args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT) as p:
        try:
            for case in [("",None),*cases,("shutdown",None)]:
                cmd, expected = case
                if cmd:
                    p.stdin.write(cmd.encode()+b'\n')
                    p.stdin.flush()
                data=b''
                deadline=time.monotonic()+6
                if cmd=="prompt $": prompt=b"$ "
                while time.monotonic()<deadline:
                    if not select.select([p.stdout],[],[],.1)[0]:continue
                    chunk=os.read(p.stdout.fileno(),65536)
                    if not chunk:break
                    data+=chunk
                    if (data.endswith(prompt) or (cmd.startswith('spawn ') and prompt in data)) and cmd!="shutdown" and not select.select([p.stdout],[],[],.035)[0]:break
                output=data.decode(errors='replace').replace('\r','')
                print(output,flush=True)
                if cmd=="shutdown":
                    assert p.wait(timeout=3)==0
                else:
                    assert (data.endswith(prompt) or (cmd.startswith('spawn ') and prompt in data)), (cmd,output[-300:])
                    if expected is not None: assert expected in output.split('\n',1)[-1],(cmd,expected,output)
        finally:
            if p.poll() is None:p.terminate()

def check():
    elf='build/rv32ima/virt-serial.elf'
    session(elf,None,[(c,None) for c in commands]+[('disk','No writable disk'),('format YES','Format failed')])
    with tempfile.TemporaryDirectory() as tmp:
        disk=Path(tmp)/'test.img'
        with disk.open('xb') as f:f.truncate(1048576)
        session(elf,disk,[
            ('reboot','SMKOS ready'),('disk','Unformatted'),('format','erases'),('format no','erases'),
            ('format Yes','mounted'),('disk','SFS2 mounted'),('mkdir documents',None),
            ('cd documents',None),('pwd','/documents\n'),('touch note.txt',None),
            ('write note.txt Hello from SMKOS',None),('touch note.txt',None),
            ('hw test','block test PASS'),('cat note.txt','Hello from SMKOS'),('mkdir projects',None),
            ('cp note.txt projects/copy.txt',None),('cat projects/copy.txt','Hello from SMKOS'),
            ('mv projects/copy.txt projects/example.txt',None),('ls -l projects','example.txt'),
            ('cd projects',None),('pwd','/documents/projects\n'),('cat example.txt','Hello from SMKOS'),
            ('rmdir .','active'),('cd ..',None),('rmdir projects','not empty'),
            ('cd /',None),('mkdir -p a/b/c',None),('ls a/b','DIR   c'),
            ('write "two words" "quoted text"',None),('cat "two words"','quoted text'),
            ('mkdir missing/sub','Missing parent'),('touch hello-c','read-only'),
            ('echo helo\x1b[Dl','hello\n'),('echo helxlo\x1b[D\x1b[D\x1b[D\x1b[3~','hello\n'),
            ('echo helloo\x08','hello\n'),('echo helloo\x7f','hello\n'),
            ('echo prior','prior\n'),('echo draft\x1b[A\x1b[B','draft\n'),
            ('\x1b[A\x01\x05!','draft!\n'),('bad\x15echo OK','OK\n'),
            ('echo textjunk\x1b[D\x1b[D\x1b[D\x1b[D\x0b','text\n'),
            ('bad\x03echo cancelled','cancelled\n'),('echo '+'z'*110,'z'*110),
            ('help mkdir','Create directory'),('write --help','replace text'),
            ('write documents/note.txt changed',None)])
        session(elf,disk,[('cat documents/projects/example.txt','Hello from SMKOS'),
                          ('cat documents/note.txt','changed'),('write documents/note.txt second',None)])
        session(elf,disk,[('cat documents/note.txt','second'),('rm documents/projects/example.txt',None),
                          ('rmdir documents/projects',None),('rm documents/note.txt',None),
                          ('rmdir documents',None),('cd documents','does not exist'),
                          ('format yes','mounted'),('write log first','OK /log'),('append log second','OK /log'),
                          ('cat log','firstsecond'),('stat log','bytes: 11'),('rm log','OK /log'),
                          ('echo '+'x'*125,'Command cancelled'),('shutdown extra','Unexpected argument'),
                          ('   echo    spaces','spaces'),('write bad "oops','Unclosed quote')]+[('touch f'+str(i),'OK /f') for i in range(16)]+
                          [('touch overflow','Check space'),('df','16/16'),('format YES','mounted')])
        # SFS1 fixture with one file. A read-only mount must leave every byte intact.
        old=bytearray(1048576)
        struct.pack_into("<III",old,0,0x31534653,1,16)
        struct.pack_into("<20sIII",old,512,b"legacy",5,1,0)
        old[1024:1029]=b"prior"
        disk.write_bytes(old)
        session(elf,disk,[("disk","SFS1 mounted read-only"),("cat legacy","prior"),
                          ("write legacy new","read-only")])
        assert disk.read_bytes()==old
        old[0]=0
        disk.write_bytes(old)
        session(elf,disk,[("disk","corrupt"),("touch bad","corrupt")])
        assert disk.read_bytes()==old
    print('CLI editing, disk, paths, capacity and three boots PASS')

if __name__=='__main__':
    check()

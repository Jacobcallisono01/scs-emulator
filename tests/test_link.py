"""Test the real native 65C02 link ROM; optional real SPS Python core."""
import os, pathlib, socket, subprocess, sys, time
root=pathlib.Path(__file__).resolve().parents[1]
probe=root/'tests/link_probe'
def start():
    p=subprocess.Popen([str(probe)],cwd=root,stdout=subprocess.PIPE,text=True)
    if p.stdout.readline().strip()!='READY':
        raise RuntimeError('Link probe failed: '+str(p.wait()))
    return p
p=None
try:
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock, socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as wrong:
        sock.bind(('127.0.0.1',40404));sock.settimeout(.5)
        p=start();dest=('127.0.0.1',40405)
        wrong.sendto(b'\x55',dest);sock.sendto(b'\x01\x02',dest)
        for value in (0,0xa5,255,0x3c):
            sock.sendto(bytes([value]),dest)
            assert sock.recvfrom(8)[0]==bytes([value^255]),'incorrect echo or packet filtering'
        print('PASS: real SCS 65C02 link ROM, input reservation, overlay, VRAM/CHR registers, source filtering')
        p.terminate();p.wait();p=None
    if len(sys.argv)>1:
        sps=pathlib.Path(sys.argv[1]).resolve();sys.path.insert(0,str(sps))
        from sps import SPS
        from spslink import Link
        p=start();m=SPS((sps/'examples/link.rom').read_bytes(),'E');m.link=Link()
        try:
            for _ in range(200):
                m.run(1000)
                if m.halt:break
                time.sleep(.002)
            assert m.halt and m.r[0]==5 and m.r[1]==10,(m.halt,m.r)
            print('PASS: unchanged SPS 0.3 4040 cartridge A5 -> SCS 0.5 -> 5A')
        finally:m.link.close()
finally:
    if p is not None:p.terminate();p.wait()

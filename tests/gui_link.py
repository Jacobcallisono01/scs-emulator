"""Run against ./scs examples/link_echo.scs on an isolated X11 display."""
from Xlib import X,display,XK
from Xlib.ext import xtest
import socket,time
D=display.Display();root=D.screen().root
windows=lambda:[(w,w.get_wm_name()) for w in root.query_tree().children if w.get_wm_name()]
def key(w,k):
 w.set_input_focus(X.RevertToParent,X.CurrentTime);D.sync();code=D.keysym_to_keycode(XK.string_to_keysym(k));xtest.fake_input(D,X.KeyPress,code);xtest.fake_input(D,X.KeyRelease,code);D.sync();time.sleep(.12)
def click(w,x,y):
 g=w.get_geometry();xtest.fake_input(D,X.MotionNotify,x=g.x+x,y=g.y+y);xtest.fake_input(D,X.ButtonPress,1);xtest.fake_input(D,X.ButtonRelease,1);D.sync();time.sleep(.15)
main=next(w for w,n in windows() if 'Mode' in n);key(main,'F8');sw=next(w for w,n in windows() if 'Settings' in n and 'Mode' not in n)
click(sw,120,479);click(sw,70,414);click(sw,475,414)
with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as s:
 s.bind(('127.0.0.1',40404));s.settimeout(1);s.sendto(b'\xa5',('127.0.0.1',40405));assert s.recv(8)==b'\x5a';key(main,'F8');click(sw,380,479);click(sw,475,414);s.sendto(b'\xa5',('127.0.0.1',40405));try_timeout=False
 try:s.recv(8)
 except TimeoutError:try_timeout=True
 assert try_timeout
key(main,'Escape');print('PASS: settings link connect, real cartridge echo, disconnect via left-click')

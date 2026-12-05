"""Run against ./scs examples/tiny2.scs on an isolated X11 display.
Requires python-xlib and XTEST. Do not run against a normal desktop.
"""
from Xlib import X, display, XK
from Xlib.ext import xtest
import time
D=display.Display(); root=D.screen().root
windows=lambda: [(w,w.get_wm_name()) for w in root.query_tree().children if w.get_wm_name()]
def key(w,k):
 w.set_input_focus(X.RevertToParent,X.CurrentTime);D.sync();code=D.keysym_to_keycode(XK.string_to_keysym(k));xtest.fake_input(D,X.KeyPress,code);xtest.fake_input(D,X.KeyRelease,code);D.sync();time.sleep(.15)
def click(w,x,y):
 g=w.get_geometry();xtest.fake_input(D,X.MotionNotify,x=g.x+x,y=g.y+y);xtest.fake_input(D,X.ButtonPress,1);xtest.fake_input(D,X.ButtonRelease,1);D.sync();time.sleep(.15)
main=next(w for w,n in windows() if 'Mode' in n);print(main.get_wm_name());assert 'CPU stopped' in main.get_wm_name()
key(main,'F8');sw=next(w for w,n in windows() if 'Settings' in n and 'Mode' not in n);assert sw.get_attributes().map_state==X.IsViewable;assert main.get_attributes().map_state==X.IsViewable;print('separate visible windows',main.id,sw.id)
for xy in [(70,75),(255,108),(375,145),(75,273),(195,273),(335,273),(475,273),(85,235)]:click(sw,*xy)
for c in 'examples/tiny4.scs': key(sw,{'/':'slash','.':'period'}.get(c,c))
click(sw,80,414);click(sw,475,414);assert sw.get_attributes().map_state==X.IsUnmapped;time.sleep(.4);print(main.get_wm_name());assert 'PC F0' in main.get_wm_name() and 'CPU stopped' in main.get_wm_name()
key(main,'F8');assert sw.get_attributes().map_state==X.IsViewable;key(sw,'Escape');assert sw.get_attributes().map_state==X.IsUnmapped;key(main,'Escape');print('PASS GUI settings open, pointer actions, cartridge path entry, close, reopen, keyboard close')

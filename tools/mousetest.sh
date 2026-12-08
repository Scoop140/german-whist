#!/bin/sh
# Real X11 mouse clicks at different window sizes: click virtual (300,204) = "4. LEARN TO PLAY"
NAME=$1; SCALE=$2; FS=$3
D=/tmp/gwm_$NAME; rm -rf $D; mkdir -p $D
printf "window_scale=$SCALE\nfullscreen=$FS\n" > $D/CONFIG.INI
DISPLAY=:99 SDL_AUDIODRIVER=dummy /home/claude/gw/build/germanwhist --datadir $D --screenshot /tmp/shots/m_$NAME.bmp 5000 &
sleep 2.5
WID=$(DISPLAY=:99 xdotool search --name "German Whist" | head -1)
GEO=$(DISPLAY=:99 xdotool getwindowgeometry $WID | tr '\n' ' ')
eval $(DISPLAY=:99 xdotool getwindowgeometry --shell $WID)
# compute letterboxed scale inside the window
python3 - "$WIDTH" "$HEIGHT" "$X" "$Y" > /tmp/clickpos <<'PY'
import sys
w,h,x,y=map(int,sys.argv[1:])
s=min(w/640,h/480); ox=(w-640*s)/2; oy=(h-480*s)/2
print(int(x+ox+300*s), int(y+oy+204*s), round(s,3))
PY
read PX PY S < /tmp/clickpos
DISPLAY=:99 xdotool mousemove $PX $PY click 1
wait
python3 -c "
from PIL import Image
im=Image.open('/tmp/shots/m_$NAME.bmp').convert('RGB'); im.save('/tmp/shots/m_$NAME.png')
# the tutorial lesson list has the title bar text 'LEARN TO PLAY' in blue bar at top
print('$NAME window', '$GEO', 'scale $S', 'click', $PX, $PY, 'top-bar pixel', im.getpixel((5,5)))"

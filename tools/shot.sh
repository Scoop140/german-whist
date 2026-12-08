#!/bin/sh
# usage: shot.sh NAME MS "SCRIPT"
rm -rf /tmp/gwdata_$1; mkdir -p /tmp/gwdata_$1
DISPLAY=:99 SDL_AUDIODRIVER=dummy timeout 60 /home/claude/gw/build/germanwhist --datadir /tmp/gwdata_$1 --screenshot /tmp/shots/$1.bmp $2 --script "$3" >/dev/null 2>&1
python3 -c "from PIL import Image; Image.open('/tmp/shots/$1.bmp').save('/tmp/shots/$1.png')"

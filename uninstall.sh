#!/bin/bash
# SPDX-License-Identifier: MIT
[ -x ~/.local/bin/surface-sound ] && ~/.local/bin/surface-sound off
rm -f ~/.local/bin/surface-sound ~/.config/systemd/user/surface-sound.service ~/.config/wireplumber/main.lua.d/51-surface-sound.lua \
  ~/.config/wireplumber/wireplumber.conf.d/51-surface-sound.conf ~/.local/state/surface-sound.active \
  ~/.local/lib/surface-sound/{surface_tuning.so,device.conf,surface-sound.conf}
rmdir ~/.local/lib/surface-sound 2>/dev/null
systemctl --user daemon-reload; echo "Removed. The default output order is back to normal after the next login."

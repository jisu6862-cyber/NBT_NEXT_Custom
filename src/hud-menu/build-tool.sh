# nbt_hudmenu for the car (own GCC 8.5), /h = hud264, /o = hudmenu-2701
export PATH=$PATH:/opt/qnx65/bin:/opt/qnxgcc/i386-pc-nto-qnx6.5.0/bin
qcc -V4.4.2,gcc_ntox86_cpp -O2 -Wall -Wc,-std=gnu++0x -I/h/main -I/h/jj -o /o/payload/app/nbt_hudmenu /o/src/nbt_hudmenu.cpp > /tmp/b.log 2>&1; echo "build $?"; grep -E 'error|warning|undefined' /tmp/b.log | head -20
/opt/qnxgcc/i386-pc-nto-qnx6.5.0/bin/strip /o/payload/app/nbt_hudmenu; qnx-check /o/payload/app/nbt_hudmenu; ls -l /o/payload/app/nbt_hudmenu
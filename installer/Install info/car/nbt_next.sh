#!/bin/sh
# NBT NEXT Custom, the head unit's side of the installer (nbt_next_installer.py sends it and the files, then runs it).
#   version | status | check aa | check apps | verify | install-aa hud|hudwb|nohud | install-apps App... | undo-aa | undo-apps
#   hudtest [hudwb] | settings | logs | reset
# hud: 6WA cluster and HUD (hud264 draws, no nbt_cluster); hudwb: 6WB cluster and HUD (nbt_cluster draws, hud264 --feed
# gives it the cameras: package file hud-6wb)
# Rules: every file is checked (cksum) before anything is moved; what was there is kept in $D/backup; the Android Auto /
# CarPlay slot that runs now is never touched; the choice of the slot comes last. No here-documents, printf, head or tr:
# the head unit's shell and tools do not have them. ("stop" is an alias of ksh: not used as a name.)
W=${NN_RW:-/var/opt/hmi/data/rw}
R=${NN_RAM:-/fs/ram3}
T=$W/NbtAndroidAutoRT
P=$W/Plugins
L=$P/NbtAndroidAuto
D=$W/NbtNext
N=$D/new
B=$D/backup
G=${NN_RULES:-/opt/hmi/data/ro/app/hmigenengine/hmigen_generationrules.pbg}
V=${NN_VERSION:-/opt/sys/etc/nbt_version.txt}
APPS="AccelerationTimer BoostSport GForce TripAndFuel BoostAndTorque DpfStatus FaultCodes"

sum() { set -- $(cksum "$1" 2>/dev/null); echo "$1 $2"; }
runs() { sed -n 's/^running=\([ab]\).*/\1/p' $R/nbt-aa-slot-info 2>/dev/null; }
want() { sed 1q $T/slot 2>/dev/null; }
refuse() { echo "STOP: $*"; exit 1; }
moving() {
    v=$(sed -n 's/.*"speedActual":\([0-9]*\).*/\1/p' $R/nbt-aa-trip 2>/dev/null | tail -1)
    test -n "$v" && test "$v" -gt 0
}
# The head unit's own version, e.g. NBT_D12505I (letter, year 12, week 50), decides the setup (2026-12-27). $src: the sound
# source written to the package file audio-source, empty = F3, the default.
#   to 2012   b8  refuses F3 and F6 ("ERROR 42", F10 with NBT_D12505I): music over the prompts' connection b8
#   2013      f6  plays nothing on F3 (F30 with NBT_B13322A)
#   from 2014     F3
# Not readable: by what the head unit offers, MOST interface below 4.4 = 2012. The older sizes and layouts themselves (MOST
# interface, position ring, menu, arrow files) are found by the programs.
idrive() {
    ver=$(sed -n '1s/^\([A-Za-z]*_[0-9A-Za-z]*\).*/\1/p' $V 2>/dev/null)
    year=$(echo "$ver" | sed -n 's/^NBT_[A-Z]\([0-9][0-9]\).*/\1/p')
    if test -z "$year" && grep '^ *[0-9][0-9]*  *[^ ][^ ]*  *<[0-9.]*>  *MOSTSubSystemIntel\.DSYSMOSTServer 4\.[0-3]' ${NN_BROKER:-/srv/servicebroker} >/dev/null 2>&1; then year=12; fi
    case $year in
        0?|10|11|12) setup=2012; src=b8 ;;
        13) setup=2013; src=f6 ;;
        *) setup=2014; src= ;;
    esac
}
ours() { for q in $APPS; do test "$q" = "$1" && return 0; done; return 1; }

show() {
    idrive; echo "iDrive: ${ver:-version not readable} (setup $setup)"
    if test -e $T/slot; then
        x=$(runs)
        echo "AA/CarPlay: slot running ${x:-unknown}, slot from the next start $(want)"
        for s in a b; do
            n=; test -e $T/slot-$s/proven && n=", ran well"; test -e $T/slot-$s/unproven && n=", not proven yet"
            v=$(cat $T/slot-$s/version 2>/dev/null)
            echo "  slot $s: ${v:-empty}$n"
        done
    else echo "AA/CarPlay: not installed"; fi
    if test -e $D/aa-state; then echo "  put in by this installer: $(cat $D/aa-state)"; fi
    if test -e $T/hud264/hud264; then
        echo "HUD program: installed"
        for f in cameras sections roads; do test -e $T/hud264/$f.bin && echo "  $f.bin: there" || echo "  $f.bin: none"; done
        test -e $T/hud264.off && echo "  switched off (hud264.off)"
        test -f $R/hud264/hud264-ctl.sh && sh $R/hud264/hud264-ctl.sh status
    else echo "HUD program: not installed"; fi
    for a in $APPS; do
        test -d $P/$a || continue
        f=; for x in proven displayed disabled; do test -e $P/$a/$x && f="$f $x"; done
        m=; test -e $D/apps/$a && m=", put in by this installer"
        echo "app $a: installed$f$m"
    done
    df -k $W 2>/dev/null | tail -1
}

check() {
    case $(uname -m) in x86*|i386|i486|i586|i686) ;; *) refuse "not an x86 NBT ($(uname -m)): NBT EVO is not supported" ;; esac
    test -d $W || refuse "$W is not there: not an NBT head unit"
    idrive; case $ver in NBT_*|'') ;; *) refuse "iDrive version $ver: only NBT is supported" ;; esac
    moving && refuse "the car is moving"
    if test "$1" = aa; then
        for q in $P/NbtAad /opt/hmi/ID5/data/ro/Plugins/NbtAad; do test -d $q && refuse "another Android Auto solution (NbtAad) is installed: remove it first"; done
        test -x /opt/mm/bin/NmeCmdLine -o -n "$NN_TEST" || refuse "Cinemo (NmeCmdLine) is not there: this head unit is not supported"
        if test -e $D/aa-state; then
            :                                                    # put in by this installer: update_aa
        elif test -e $T/slot; then
            x=$(runs); w=$(want)
            test -f $L/libNbtAndroidAuto.so || refuse "the loader of the installed AA/CarPlay is missing"
            test -n "$x" || refuse "AA/CarPlay has not started since the head unit came up: restart it, open it once"
            test "$x" = "$w" || refuse "slot $x runs but slot $w is chosen: restart the head unit first"
            test -f $T/slot-$x/libNbtAndroidAutoMain.so || refuse "slot $x is not complete"
        else
            test -e $L -o -e $T/libNbtAndroidAutoMain.so && refuse "an old AA/CarPlay without slots is installed: remove it with its own installer first"
        fi
    fi
    k=$(set -- $(df -k $W 2>/dev/null | tail -1); echo $4)
    case $k in
        ''|*[!0-9]*) echo "free space: not known" ;;
        *) echo "free space: $k KB"; test $k -ge ${2:-150000} || refuse "too little free space" ;;
    esac
    return 0
}

verify() {   # $N/sums: "crc size mode path"; every file must be there and the same as on the PC
    test -s $N/sums || refuse "no list of files arrived"
    bad=0; n=0
    while read c s m f; do
        test "$(sum $N/$f)" = "$c $s" || { echo "bad copy: $f"; bad=1; }
        chmod $m $N/$f || bad=1
        n=$((n + 1))
    done < $N/sums
    test $bad = 0 || refuse "files did not arrive right: nothing changed"
    echo "$n files arrived right"
}

old_idrive() { test -f $G && ! grep CarSharing $G >/dev/null 2>&1 && grep Multimedia $G >/dev/null 2>&1; }

menu_type() {   # an older iDrive (2012) does not know "CarSharing" and shows us under the vehicle's items: Multimedia there
    old_idrive || return 0
    sed 's/applicationType="CarSharing"/applicationType="Multimedia"/' $N/slot/NbtAndroidAuto.xml > $N/xml && grep 'applicationType="Multimedia"' $N/xml >/dev/null || return 1
    cat $N/xml > $N/slot/NbtAndroidAuto.xml && echo "menu: Multimedia (older iDrive)"
}

renew() {   # renew FROM TO: only files that differ; the old ones go to $B/aa/old. mv, never cp: a running file stays whole
    for q in $1/*; do                                            # not ls: the head unit's shows . and .. too
        q=${q##*/}
        test "$(sum $1/$q)" = "$(sum $2/$q)" && continue
        test ! -f $2/$q || mv -f $2/$q $B/aa/old/$q || return 1
        mv $1/$q $2/$q || { mv -f $B/aa/old/$q $2/$q; return 1; }
        echo "  new: $q"
    done
}

flag() {   # flag NAME [TEXT]: a settings file this car does not have yet; undo takes it away again
    test -e $T/$1 && return 0
    mkdir -p $B/aa && echo "$2" > $T/$1 && touch $B/aa/made-$1
}

flags() {
    idrive                                                       # ours from an earlier version of the iDrive goes first
    if test -e $B/aa/made-audio-source; then rm -f $T/audio-source $B/aa/made-audio-source || return 1; fi
    if test -n "$src"; then flag audio-source $src || return 1; fi
    if test $mode = hudwb; then
        flag cluster-6wb && flag hud-6wb || return 1
        if test -e $T/cluster-off; then mkdir -p $B/aa && mv $T/cluster-off $B/aa/cluster-off || return 1; fi
    fi
    if old_idrive; then flag option-settings || return 1; fi     # OPTION opens our settings page itself
}

put_hud() {   # the HUD folder: new files into ours, or ours in place of one from before this installer
    if test -e $B/aa/made-hud264 -a -d $T/hud264; then renew $N/hud264 $T/hud264; return $?; fi
    mkdir -p $B/aa || return 1
    if test -d $T/hud264; then mv $T/hud264 $B/aa/hud264 || return 1; fi
    touch $B/aa/made-hud264 && mv $N/hud264 $T/hud264
}

update_aa() {   # installed by this installer before: the same slot, settings and pairings stay
    y=$(sed -n 's/.* to=\([ab]\) .*/\1/p' $D/aa-state); m=$(sed -n 's/.* mode=\([a-z]*\).*/\1/p' $D/aa-state)
    test -n "$y" -a -f $T/slot-$y/boot.sh || refuse "$D/aa-state does not fit: undo first"
    test $m = $mode -o $m$mode = nohudhudwb || refuse "installed before with \"$m\", now \"$mode\": undo first"
    rm -rf $B/aa/old; mkdir -p $B/aa/old || refuse "no backup folder"
    renew $N/slot $T/slot-$y || refuse "a file was not written: run the installation once more"
    if test $m = hudwb -o $m = nohud -a $mode = hudwb; then
        put_hud && flags || refuse "a file was not written: run the installation once more"
        sed "s/mode=$m/mode=$mode/" $D/aa-state > $D/aa-state.tmp && mv -f $D/aa-state.tmp $D/aa-state || refuse "not written: run the installation once more"
    else
        test $mode = nohud || renew $N/hud264 $T/hud264 || refuse "a file was not written: run the installation once more"
        flags || refuse "a file was not written: run the installation once more"
    fi
    test -f $B/aa/old/libNbtAndroidAutoMain.so && rm -f $T/slot-$y/proven
    echo "AA/CarPlay in slot $y is up to date. Used from the next start of the head unit."
}

install_aa() {
    mode=$1
    test -f $N/slot/boot.sh -a -f $N/plugin/libNbtAndroidAuto.so || refuse "the AA/CarPlay files did not arrive"
    sh -n $N/slot/boot.sh || refuse "boot.sh is not right"
    test $mode = nohud || test -f $N/hud264/hud264 || refuse "the HUD files did not arrive"
    menu_type || refuse "the menu file could not be fitted"
    if test -e $D/aa-state; then update_aa; return 0; fi
    rm -rf $B/aa; mkdir -p $B/aa || refuse "no backup folder"
    if test ! -e $T/slot; then                                   # nothing there yet: slot a, the loader comes last
        echo "from=none to=a mode=$mode" > $D/aa-state
        ok=1
        mkdir -p $T $P && chmod 700 $T && mv $N/slot $T/slot-a || ok=0
        test $ok = 1 && test $mode = hud && { mv $N/hud264 $T/hud264 && touch $T/cluster-off || ok=0; }
        test $ok = 1 && test $mode = hudwb && { put_hud || ok=0; }
        test $ok = 1 && { flags || ok=0; }
        test $ok = 1 && { cp $N/rt/carplay.oem-icon.png $T/ && echo 100 > $T/vid.dpi && echo on > $T/car-gps-on && echo a > $T/slot || ok=0; }
        test $ok = 1 && { mv $N/plugin $L || ok=0; }
        test $ok = 1 || { echo "FAILED: run undo now"; exit 1; }
        echo "AA/CarPlay installed in slot a. Used from the next start of the head unit."
        return 0
    fi
    x=$(runs); y=b; test "$x" = b && y=a
    echo "from=$x to=$y mode=$mode" > $D/aa-state
    test -e $T/cluster-off || touch $B/aa/made-cluster-off
    test -e $T/car-gps-on || touch $B/aa/made-car-gps-on
    ok=1
    if test -d $T/slot-$y; then mv $T/slot-$y $B/aa/slot || ok=0; fi
    test $ok = 1 && { mv $N/slot $T/slot-$y || ok=0; }
    if test $ok = 1 -a $mode = hud; then
        if test -d $T/hud264; then mv $T/hud264 $B/aa/hud264 || ok=0; fi
        test $ok = 1 && { touch $B/aa/made-hud264; mv $N/hud264 $T/hud264 && touch $T/cluster-off || ok=0; }
    fi
    test $ok = 1 && test $mode = hudwb && { put_hud || ok=0; }
    test $ok = 1 && { flags || ok=0; }
    # the first loader with slots (2026-12-09) does not know "proven": the newer one takes its place
    if test "$(sum $L/libNbtAndroidAuto.so)" = "942356376 5031"; then
        cp $L/libNbtAndroidAuto.so $B/aa/loader.so && cp $N/plugin/libNbtAndroidAuto.so $L/libNbtAndroidAuto.so.tmp && chmod 755 $L/libNbtAndroidAuto.so.tmp && mv -f $L/libNbtAndroidAuto.so.tmp $L/libNbtAndroidAuto.so || echo "loader: left as it was"
    fi
    test $ok = 1 && { echo on > $T/car-gps-on; echo $y > $T/slot.tmp && mv -f $T/slot.tmp $T/slot || ok=0; }
    test $ok = 1 || { echo "FAILED: run undo now"; exit 1; }
    echo "AA/CarPlay installed in slot $y; slot $x stays as the fallback. Used from the next start of the head unit."
}

undo_aa() {
    test -e $D/aa-state || { echo "AA/CarPlay: not put in by this installer, nothing changed"; return 0; }
    x=$(sed -n 's/^from=\([a-z]*\) .*/\1/p' $D/aa-state); y=$(sed -n 's/.* to=\([ab]\) .*/\1/p' $D/aa-state)
    test -n "$x" -a -n "$y" || refuse "$D/aa-state is not readable: nothing changed"
    if test $x = none; then
        touch $T/disabled 2>/dev/null
        if test -z "$NN_TEST"; then
            test -f $R/hud264/hud264-ctl.sh && { touch $T/hud264-watch.off; sh $R/hud264/hud264-ctl.sh stop; }
            slay -f -Q -s TERM native_service; slay -f -Q -s TERM nbt_cluster; sleep 3
        fi
        rm -rf $L $T; rm -f $R/nbt-aa-slot $R/nbt-aa-slot-info
        test -e $L -o -e $T && refuse "AA/CarPlay could not be removed completely: restart the head unit, run undo once more"
        rm -rf $B/aa $D/aa-state
        echo "AA/CarPlay removed (with its settings and pairings). Gone after the next start of the head unit."
        return 0
    fi
    if test ! -e $B/aa/half; then
        echo $x > $T/slot.tmp && mv -f $T/slot.tmp $T/slot || exit 1
        test -e $B/aa/made-cluster-off && rm -f $T/cluster-off
        for q in car-gps-on cluster-6wb hud-6wb option-settings audio-source; do test -e $B/aa/made-$q && rm -f $T/$q; done
        test -e $B/aa/cluster-off && mv $B/aa/cluster-off $T/cluster-off
        test -e $B/aa/made-hud264 && rm -rf $T/hud264
        test -d $B/aa/hud264 && test ! -d $T/hud264 && mv $B/aa/hud264 $T/hud264
        test -e $B/aa/loader.so && cp $B/aa/loader.so $L/libNbtAndroidAuto.so.tmp && chmod 755 $L/libNbtAndroidAuto.so.tmp && mv -f $L/libNbtAndroidAuto.so.tmp $L/libNbtAndroidAuto.so
        touch $B/aa/half
    fi
    if test "$(runs)" = $y; then
        echo "AGAIN: slot $x is chosen for the next start. Restart the head unit, then run undo once more: it puts the old slot $y back."
        return 0
    fi
    rm -rf $T/slot-$y
    if test -d $B/aa/slot; then mv $B/aa/slot $T/slot-$y || exit 1; fi
    rm -rf $B/aa $D/aa-state
    echo "AA/CarPlay: all as before"
}

install_apps() {
    mkdir -p $P $D/apps $B/apps || refuse "cannot write"
    for a in "$@"; do ours $a || refuse "not one of the apps: $a"; test -f $N/apps/$a/$a.manifest || refuse "$a did not arrive"; done
    for a in "$@"; do
        test -L $P/$a && refuse "$P/$a is a link"
        echo 1 > $N/apps/$a/armed && chmod 644 $N/apps/$a/armed && chmod 755 $N/apps/$a || refuse "$a: cannot write"
        if test -d $P/$a; then                                   # kept once: what was there before this installer
            if test -e $D/apps/$a; then rm -rf $P/$a; else mv $P/$a $B/apps/$a || refuse "$a: backup failed"; fi
        fi
        touch $D/apps/$a
        mv $N/apps/$a $P/$a || refuse "$a: not written, run undo"
        echo "app $a installed"
    done
    echo "The apps are in the menu from the next start of the head unit."
}

undo_apps() {
    c=0
    for a in $APPS; do
        test -e $D/apps/$a || continue
        rm -rf $P/$a
        if test -d $B/apps/$a; then mv $B/apps/$a $P/$a || refuse "$a: not put back"; echo "app $a: as before"; else echo "app $a: removed"; fi
        rm -f $D/apps/$a; c=1
    done
    test $c = 1 && echo "The menu changes at the next start of the head unit." || echo "apps: none put in by this installer"
    return 0
}

action=$1; shift
case $action in
version) idrive; echo "${ver:-?} $setup" ;;
status) show ;;
check) check "$@" ;;
verify) verify ;;
install-aa) check aa 0 && install_aa $1 ;;
install-apps) check apps 0 && install_apps "$@" ;;
undo-aa) moving && refuse "the car is moving"; undo_aa ;;
undo-apps) undo_apps ;;
done)      # tidy up; $D goes when nothing is left to undo
    rm -rf $N
    rmdir $B/apps $B/aa $B $D/apps 2>/dev/null
    test -e $D/aa-state -o -d $D/apps -o -d $B || rm -rf $D ;;
hudtest)   # parked, about 100 s, nothing stays; hudwb: the new nbt_cluster in place of the running one
    moving && refuse "the car is moving"
    trap '' 1 13
    verify
    c=0; test -f $R/hud264/hud264-ctl.sh && { c=1; sh $R/hud264/hud264-ctl.sh stop; }
    export LD_LIBRARY_PATH=/opt/sys/lib:/lib:/usr/lib
    w=0; feed=; k=
    if test "$1" = hudwb; then
        for x in 0 1 2 3; do                                     # as boot.sh: which MOST interface this head unit has
            grep "^ *[0-9][0-9]*  *[^ ][^ ]*  *<[0-9.]*>  *MOSTSubSystemIntel\.DSYSMOSTServer 4\.$x" /srv/servicebroker >/dev/null 2>&1 && export NBT_MOST_MINOR=$x
        done
        feed="--feed $R/nbt-aa-hudfeed"
        test -z "$NN_TEST" && slay nbt_cluster 2>/dev/null && { w=1; sleep 2; }
        $N/slot/nbt_cluster --6wb </dev/null >$N/clog 2>&1 &
        k=$!
    fi
    $N/hud264/hud264 --env /nonexistent $feed --panel-test </dev/null >$N/log 2>&1 &
    p=$!
    sleep ${NN_TEST_S:-102}
    kill $p 2>/dev/null; sleep 3; kill -9 $p 2>/dev/null
    if test -n "$k"; then
        kill $k 2>/dev/null; sleep 2; kill -9 $k 2>/dev/null
        test $w = 1 && (cd $R/nbt-aa-native && ./nbt_cluster --6wb </dev/null >$R/nbt-cluster.log 2>&1 &)
        grep -v "^\[most" $N/clog | tail -60
    fi
    test $c = 1 && sh $R/hud264/hud264-ctl.sh start
    tail -40 $N/log
    echo "HUD test over: nothing was installed" ;;
settings)  # only what this car has not set yet
    test -e $T/slot || refuse "AA/CarPlay is not installed"
    for f in open-on-connect vid.dpi maintain-bt-on; do
        case $f in open-on-connect) v=always ;; vid.dpi) v=100 ;; *) v= ;; esac
        if test -e $T/$f; then echo "$f: this car's own is kept"; else echo $v > $T/$f; echo "$f: set"; fi
    done ;;
logs)
    show
    for f in $R/nbt-aa-boot.log $R/nbt-aa-plugin.log $R/nbt-aa-state $R/hud264-start.log $R/nbt-aa-native/native.log $R/nbt-aa-native/knob.log $R/nbt-cluster.log $R/nbt-aa-hudfeed $R/hud264/drive.log $R/hud264/watch.log $P/DpfStatus/regen-log.txt; do
        test -f $f && { echo "##### $f"; tail -400 $f; }
    done
    for k in carplay nbt_decoder capture; do
        f=$(ls -t $R/nbt-aa-native/$k-*.log $T/logs/$k-*.log 2>/dev/null | sed 1q)
        test -n "$f" && { echo "##### $f"; tail -400 $f; }
    done ;;
reset)
    moving && refuse "the car is moving"
    s=$(want); test -x $T/slot-$s/nbt_reset || refuse "no restart program on the head unit: hold the power button for about 30 s"
    LD_LIBRARY_PATH=/opt/sys/lib:/lib:/usr/lib $T/slot-$s/nbt_reset ;;
*) echo "unknown action $action"; exit 2 ;;
esac
exit $?

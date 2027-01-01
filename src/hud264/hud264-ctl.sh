#!/bin/sh
# hud264 switch (RAM only, /fs/ram3/hud264): sh hud264-ctl.sh start | stop | status | watch
# hud-text was removed from the car on 2026-12-10 (user); backup on the PC: nbt_aa\hud-text-removed-20261210.
# If it is ever put back: never kill hud-text.sh (Android Auto ended with it on 2026-12-10), pause it with hud-text.off.
# 2026-12-18 (user): after the phone dropped off during guidance and came back, the HUD stayed empty until the route was
# cancelled and started again. So "start" also starts one watcher, which restarts hud264 every time guidance starts
# (the session runs and nav.state says status 1 or 3, after at least two reads of no guidance). Watcher off:
# touch /var/opt/hmi/data/rw/NbtAndroidAutoRT/hud264-watch.off (takes effect within 2 s); its log: $H/watch.log.
# Before: hud264-ctl.1210.sh.
# 2026-12-25: on a 6WB (package file hud-6wb) nbt_cluster draws and this program only gives it the cameras (--feed); it needs
# no watcher there.
# 2027-01-01: iDrive's page HUD switches 6WA / 6WB. Where the slot's own nbt_cluster is off (cluster-off), the 6WB one kept
# beside hud264 (nbt_cluster-6wb) is started and stopped here; its log: /fs/ram3/nbt-cluster.log.
H=/fs/ram3/hud264
P=/var/opt/hmi/data/rw/NbtAndroidAutoRT
B=$P/hud264/nbt_cluster-6wb
FEED=; test -e $P/hud-6wb && FEED="--feed /fs/ram3/nbt-aa-hudfeed"
NAV=/fs/ram3/nbt-aa-native/nav.state
OFF=/var/opt/hmi/data/rw/NbtAndroidAutoRT/hud264-watch.off
export LD_LIBRARY_PATH=/opt/sys/lib:/lib:/usr/lib
h264() { pidin -f an | grep ' ./hud264 ' | grep -v grep >/dev/null; }
c6wb() { pidin -f an | grep ' ./nbt_cluster-6wb ' | grep -v grep >/dev/null; }
guiding() { grep -q 'state=running' /fs/ram3/nbt-aa-state 2>/dev/null && grep -q -e '^status=1$' -e '^status=3$' $NAV 2>/dev/null; }
case $1 in
start)
    if h264; then echo hud264 already running; else
        cd $H || exit 1
        test -f drive.log && mv drive.log drive.prev.log
        ./hud264 --env /nonexistent $FEED </dev/null >drive.log 2>&1 &
        sleep 3
        h264 && echo hud264 started || echo hud264 start FAILED
    fi
    if test -n "$FEED" -a -e $P/cluster-off -a -f $B && ! c6wb; then
        cp $B $H/nbt_cluster-6wb && chmod 700 $H/nbt_cluster-6wb && (cd $H && ./nbt_cluster-6wb --6wb </dev/null >/fs/ram3/nbt-cluster.log 2>&1 &)
        echo 6WB cluster started
    fi
    if test -z "$FEED" -a ! -e $OFF && mkdir $H/watch.lock 2>/dev/null; then
        (sh $H/hud264-ctl.sh watch </dev/null >>$H/watch.log 2>&1 &)
        echo watcher started
    fi ;;
stop)
    slay -s TERM hud264 2>/dev/null && sleep 3
    h264 && slay -s KILL hud264
    c6wb && slay nbt_cluster-6wb
    echo hud264 stopped ;;
watch)
    echo "$(date) watcher runs"
    was=0; guiding && was=1
    idle=0
    while test ! -e $OFF -a ! -e $P/hud-6wb; do
        if guiding; then
            if test $was = 0; then
                echo "$(date) guidance starts: hud264 restarted"
                sh $H/hud264-ctl.sh stop
                sh $H/hud264-ctl.sh start
                was=1
            fi
            idle=0
        else
            idle=$((idle + 1))
            test $idle -ge 2 && was=0
        fi
        sleep 2
    done
    echo "$(date) watcher off"
    rmdir $H/watch.lock ;;
status)
    h264 && echo hud264 running || echo hud264 not running
    c6wb && echo 6WB cluster running
    test -d $H/watch.lock && echo watcher on || echo watcher off
    grep -e SHOW -e REDRAW -e FAIL -e failed -e CLEAR $H/drive.log | tail -6
    tail -3 $H/watch.log 2>/dev/null ;;
*) echo "usage: sh hud264-ctl.sh start|stop|status|watch" ;;
esac

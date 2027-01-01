# hud264-ctl.sh with pretend programs: pidin lists them, slay ends them. In qnx65-x86, /o = hudmenu-2701
N=0; BAD=0; H=/fs/ram3/hud264; P=/var/opt/hmi/data/rw/NbtAndroidAutoRT; S=/tmp/run
ok() { N=$((N+1)); if eval "$2"; then echo "ok   $1"; else echo "FAIL $1"; BAD=$((BAD+1)); fi; }
mkdir -p /tmp/b $H $P/hud264 $S; export PATH=/tmp/b:$PATH
printf '#!/bin/sh\nfor f in /tmp/run/*; do test -e $f && cat $f; done; true\n' > /tmp/b/pidin
printf '#!/bin/sh\nfor n in "$@"; do :; done; test -e /tmp/run/$n || exit 1; rm /tmp/run/$n; echo $n >> /tmp/slain\n' > /tmp/b/slay
for n in hud264 nbt_cluster-6wb; do printf '#!/bin/sh\necho " 1 ./%s $* " > /tmp/run/%s\nwhile test -e /tmp/run/%s; do sleep 1; done\n' $n $n $n > /tmp/b.$n; chmod 755 /tmp/b.$n; done
chmod 755 /tmp/b/*; cp /tmp/b.hud264 $H/hud264; cp /tmp/b.nbt_cluster-6wb $P/hud264/nbt_cluster-6wb; cp /o/payload/hud264/hud264-ctl.sh $H/; C="sh $H/hud264-ctl.sh"
touch $P/cluster-off
$C start; sleep 1; ok "6WA: hud264 alone, with its watcher" '[ -e $S/hud264 ] && [ ! -e $S/nbt_cluster-6wb ] && [ -d $H/watch.lock ] && ! grep -q feed $S/hud264'
$C stop; ok "stopped" '[ ! -e $S/hud264 ]'
touch $P/hud-6wb; $C start; sleep 3; cat $S/*; ok "6WB: both, the feed given" 'grep -q -- "--feed /fs/ram3/nbt-aa-hudfeed" $S/hud264 && grep -q -- "--6wb" $S/nbt_cluster-6wb'
ok "the watcher ended" '[ ! -d $H/watch.lock ]'
$C start; ok "a second start: nothing twice" '[ $(ls $S | wc -l) = 2 ]'
$C status; $C stop; ok "both stopped" '[ ! -e $S/hud264 ] && [ ! -e $S/nbt_cluster-6wb ]'
rm $P/hud-6wb; $C start; sleep 1; ok "back to 6WA" '[ -e $S/hud264 ] && [ ! -e $S/nbt_cluster-6wb ] && [ -d $H/watch.lock ]'
$C stop; rm $P/cluster-off; touch $P/hud-6wb; : > /tmp/slain; $C start; sleep 1; ok "without cluster-off the slot draws 6WB itself: ours is not started" '[ ! -e $S/nbt_cluster-6wb ]'
$C stop; touch $P/../x; echo; echo "$N checks, $BAD failed"
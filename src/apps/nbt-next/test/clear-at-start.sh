cd /d
gcc -O1 -w -x c++ -o /tmp/nbt_codes reader/cardiag.c -x c test/fake_tunnel.c || exit 1
mkdir -p /fs/ram3 /tmp/home; export CARDIAG_HOME=/tmp/home CARDIAG_GEAR=/tmp/gear CARDIAG_LOCK=/tmp/lock FAKE_FAST=1
echo '{"gear":3}' > /tmp/gear
now() { awk '{printf "%d", $1*1000}' /proc/uptime; }
echo "== clear written once, nobody refreshes it (page not in front)"
echo "$(now) clear 7" > /fs/ram3/cardiag-codes-want
/tmp/nbt_codes 2>&1 | cut -d' ' -f2-
echo "record: $(head -1 /fs/ram3/cardiag-codes)"; ls /tmp/home/history
echo "== a plain read"
rm -rf /tmp/home/history
( sleep 1; echo "$(now) read 8" > /fs/ram3/cardiag-codes-want ) &
echo "$(now) read 8" > /fs/ram3/cardiag-codes-want
/tmp/nbt_codes 2>&1 | cut -d' ' -f2-
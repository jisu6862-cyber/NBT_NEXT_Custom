# the published nbt_carplay and ours, each with the same pretend iPhone
export PATH=$PATH:/opt/qnx65/bin
one() { d=/tmp/s-$1; rm -rf $d; mkdir -p $d/state; cd $d; timeout -s INT -k 3 ${3:-14} qnx-emu $2 --state $d/state --fifo $d/v.fifo --input $d/in --no-mic > $d/log 2>&1; echo "$1: exit $?, $(wc -l < $d/log) lines"; }
mkdir -p /tmp/p; cp /w/pub/* /tmp/p/ 2>/dev/null; chmod +x /tmp/p/*; rm -rf /tmp/qnxemu; python3 /w/ren.py /tmp/p/nbt_carplay /tmp/p/nbt_cluster /tmp/p/native_service
one pub /tmp/p/nbt_carplay; one our /tmp/out/programs/nbt_carplay
norm() { sed -E 's/^\[?[0-9:. ]+\]? ?//; s/[0-9]+ ms/N ms/g; s#/tmp/s-(pub|our)#D#g' $1; }
echo "== USB calls (FAKE lines)"; grep -a '^FAKE' /tmp/s-pub/log | sort > /tmp/a; grep -a '^FAKE' /tmp/s-our/log | sort > /tmp/b; wc -l /tmp/a /tmp/b | head -2; diff /tmp/a /tmp/b > /tmp/d && echo SAME || head -40 /tmp/d
echo "== first lines"; tail -4 /tmp/s-our/log | cut -c1-190
echo "== messages"; grep -av '^FAKE' /tmp/s-pub/log > /tmp/a1; grep -av '^FAKE' /tmp/s-our/log > /tmp/b1; norm /tmp/a1 | sort > /tmp/a2; norm /tmp/b1 | sort > /tmp/b2; diff /tmp/a2 /tmp/b2 | head -40
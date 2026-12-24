python3 /w/build_valinet.py /w/src /w/nbt-aad /w/dl /tmp/out > /tmp/b.txt 2>&1
grep -E "failed|stopped" /tmp/b.txt; grep -hE "error:|undefined reference" /tmp/b.txt /tmp/out/build.log | sort -u | head
rm -rf /w/programs-pos; mkdir -p /w/programs-pos; cp /tmp/out/programs/* /tmp/out/build.log /w/programs-pos/
sh /w/tests-nav/pos.sh
(sh /w/tests.sh; sh /w/tests-nav/run.sh 2; sh /w/sidebyside.sh) > /w/pos-regress.txt 2>&1; echo '== older tests'; cat /w/pos-regress.txt
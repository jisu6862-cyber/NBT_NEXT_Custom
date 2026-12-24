for f in /w/cphud/car-1215/*.sh; do tr -d '\r' < $f > /tmp/x.sh; sh -n /tmp/x.sh && echo "$f syntax ok"; done

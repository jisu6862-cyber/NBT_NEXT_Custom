#!/bin/sh
# PC tests of this car's changes (n47/) with myNBT's own host tests, in qnx65-x86-mynbt: /m myNBT (read only), /d mynbt-diag
rm -rf /w; mkdir /w; cp -r /m/. /w/; cp -r /d/n47/apps/. /w/apps/; cd /root
F="-I/w -Wall"
echo "== ours: boost F303"; g++ $F -I/d/n47 /d/n47/test_n47_host.cpp -o b && ./b
echo "== ours: trip units + tank"; g++ -std=c++03 $F -pthread /d/n47/test_trip_units_host.cpp -o u && ./u
echo "== myNBT trip test (its model range and 80 L checks are expected to differ)"
g++ -std=c++03 $F -pthread /w/apps/trip-and-fuel/page/test_trip_host.cpp -o t && ./t; echo "exit $?"
echo "== myNBT boost reader tests with our files"
for t in test_engine_profile_host test_read_schedule_host test_pending_request_host; do
  g++ -std=c++11 $F /w/apps/boost-and-torque/reader/$t.cpp -o $t && ./$t; echo "$t exit $?"
done
echo "== read_schedule with myNBT's files only"
g++ -std=c++11 -I/m -Wall /m/apps/boost-and-torque/reader/test_read_schedule_host.cpp -o rs && ./rs; echo "exit $?"

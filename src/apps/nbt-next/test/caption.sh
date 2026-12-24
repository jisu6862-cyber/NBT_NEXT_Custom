#!/bin/sh
# 12-24: the DPF page's state word from records. docker run -v <myNBT>:/m:ro -v <mynbt-diag>:/d:ro qnx65-x86 sh /d/test/caption.sh
mkdir -p /tmp/w && cp -r /m/platform /m/apps /tmp/w/ && cp -r /d/overlay/. /tmp/w/ && cp -r /d/apps/. /tmp/w/apps/ && cd /tmp/w || exit 1
# starting programs is QNX only and not part of this test
printf '#ifndef L\n#define L\nnamespace sport_page { inline int launch(const char*) { return 0; } }\n#endif\n' > platform/sport-page/launch.hpp
g++ -std=c++11 -w -I. -c /d/test/caption.cpp -o /tmp/c.o && g++ /tmp/c.o -Wl,--unresolved-symbols=ignore-all -o /tmp/c && /tmp/c; echo "caption exit $?"
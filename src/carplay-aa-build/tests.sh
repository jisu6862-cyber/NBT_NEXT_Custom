# tests.sh: valinet's own tests, built with our GCC and run through qnx-emu
W=/tmp/out/work; A=$W/src/android_auto; K=$A/knob; C=$W/src/carplay; D=$W/src/idrive; M=$W/mbedtls-3.6.7; O=/tmp/t; mkdir -p $O; cd $O
sh /w/certs.sh >/dev/null
CC="qcc -V4.4.2,gcc_ntox86 -O2 -w -Wc,-std=gnu99"; CX="qcc -V4.4.2,gcc_ntox86_cpp -O1 -w -Wc,-std=gnu++0x"; export PATH=$PATH:/opt/qnx65/bin
T="$M/library/libmbedtls.a $M/library/libmbedx509.a $M/library/libmbedcrypto.a"; AA="-I$M/include -I$W/reference/src -I$W/reference/include -I$A"
run() { n=$1; shift; if ! "$@" -o $O/$n > $O/$n.build 2>&1; then echo "BUILD FAILED $n"; grep -E 'error|undefined' $O/$n.build | head -4; return; fi
  timeout ${LIM:-120} qnx-emu $O/$n > $O/$n.out 2>&1; r=$?; echo "$([ $r = 0 ] && echo ok || echo "FAILED($r)")  $n: $(tail -1 $O/$n.out | cut -c1-110)"; [ $r = 0 ] || tail -5 $O/$n.out | cut -c1-200; }
for t in call_after_ring cluster_arrows cluster_detect cluster_text kombi_list log_stamp panel_keys; do run $t $CX -I$K $K/test_${t}_host.cpp -lm; done
run pdc_state $CX -I$D $D/test_pdc_state_host.cpp
run picture_stale $CC $A/decoder/test_picture_stale_host.c
# h264_annexb needs a video file: left out
run aa_audio $CX -I$A $A/test_aa_audio_host.cpp -lm
run cp_annexb $CC -I$C $C/test_annexb_host.c
run cp_bplist $CC -I$C $C/test_bplist_host.c $C/cp_bplist.c
run cp_callplan $CC -I$C $C/test_callplan_host.c $C/cp_callplan.c
run cp_input $CC -I$C $C/test_input_host.c
run cp_hq $CC -I$C $C/test_hq_resample_host.c -lm
run cp_rate $CC -I$C $C/test_audio_rate_host.c -lm
run tls_backend $CX $AA -DNBT_TLS_BACKEND_TEST $A/test_tls_memory.c $W/reference/src/aa_cryptor.cpp $T -lsocket -lm
run aa_protocol $CX $AA $A/test_session_protocol.cpp $W/libnbt_aa_core.a $T -lsocket -lm
run aa_tls_usb $CX $AA $A/test_tls_usb_probe.cpp $A/tls_usb_probe.cpp $W/reference/src/aa_cryptor.cpp $T -lsocket -lm
echo 'next: aa_capture fails the same way when built with the PC compiler (control.sh), not our fault'
run aa_capture $CX $AA $A/test_video_capture.cpp $A/aa_video_capture.cpp $A/aa_media_out.cpp $A/aa_mic.cpp $W/libnbt_aa_core.a $T -lsocket -lm
B=$W/carplay-obj; I="-I$C -I$C/lwip_port -I$W/lwip/src/include -I$W/monocypher/src -I$W/monocypher/src/optional -I$M/include"
NET="$(cd $B; for f in *.o; do case $f in cp-*|opus-*|faad-*|monocypher*) ;; *) echo $B/$f;; esac; done) $B/cp-cp_util.o $B/cp-cp_ncm.o $B/cp-cp_net_lwip.o $B/cp-sys_arch.o"
run ncm_lwip $CC $I $C/test_ncm_host.c $NET $T -lm
for p in /tmp/out/programs/oneplus_native; do timeout 20 qnx-emu $p --selftest > $O/self 2>&1; echo "oneplus_native --selftest -> $? $(tail -1 $O/self | cut -c1-120)"; done
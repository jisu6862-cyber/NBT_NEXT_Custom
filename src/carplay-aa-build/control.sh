# the same TLS / protocol tests with the PC's own compiler and C library (32 bit), to tell our faults from the tests'
W=/tmp/out/work; A=$W/src/android_auto; M=$W/mbedtls-3.6.7; O=/tmp/ctl; mkdir -p $O/o; cd $O; cp /tmp/t/*.pem .
F="-m32 -O1 -w -I$M/include -I$M/library -I$M/3rdparty/everest/include -I$M/3rdparty/everest/include/everest -I$M/3rdparty/everest/include/everest/kremlib -I$M/3rdparty/p256-m -I$M/3rdparty/p256-m/p256-m/include"
[ -f m.a ] || { for c in $M/library/*.c $M/3rdparty/everest/library/everest.c $M/3rdparty/everest/library/x25519.c $M/3rdparty/everest/library/Hacl_Curve25519_joined.c $M/3rdparty/p256-m/*.c $M/3rdparty/p256-m/p256-m/*.c; do echo $c; done | xargs -P 16 -I{} sh -c "gcc $F -c {} -o o/\$(basename {} .c).o"; ar rcs m.a o/*.o; }
G="g++ -m32 -std=gnu++11 -O1 -w -fpermissive -I$M/include -I$W/reference/src -I$W/reference/include -I$A"; R=$W/reference/src
ref="$R/aa_session.cpp $R/aa_cryptor.cpp $R/audio/audio_acks.cpp $R/sdr_builder.cpp $R/crash_handler.cpp"
t() { n=$1; shift; $G "$@" m.a -lpthread -lm -ldl -o $n 2> $n.b || { echo "control build failed $n"; grep -E "error|undefined" $n.b | head -3; return; }; timeout 120 ./$n > $n.out 2>&1; echo "control $n -> $? $(tail -1 $n.out | cut -c1-150)"; }
t tls_backend -DNBT_TLS_BACKEND_TEST $A/test_tls_memory.c $R/aa_cryptor.cpp
t aa_protocol $A/test_session_protocol.cpp $ref
t aa_tls_usb $A/test_tls_usb_probe.cpp $A/tls_usb_probe.cpp $R/aa_cryptor.cpp
t aa_capture $A/test_video_capture.cpp $A/aa_video_capture.cpp $A/aa_media_out.cpp $A/aa_mic.cpp $ref
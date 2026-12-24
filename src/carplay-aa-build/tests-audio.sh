# tests-audio.sh: the mixers' tests with our QNX GCC, run through qnx-emu, side by side (12-23)
S=/w/src/src; mkdir -p /tmp/t; cd /tmp/t; export PATH=$PATH:/opt/qnx65/bin
CC="qcc -V4.4.2,gcc_ntox86 -O2 -w -Wc,-std=gnu99 -I$S/carplay"; CX="qcc -V4.4.2,gcc_ntox86_cpp -O1 -w -Wc,-std=gnu++0x -I$S/android_auto"
run() { n=$1; shift; mkdir -p $n; cd $n; "$@" -lm -o t > build 2>&1 || { echo "BUILD FAILED $n"; grep -E 'error|undefined' build | head -5; return; }
  timeout 110 qnx-emu ./t > out 2>&1; r=$?; echo "[$r] $n: $(tail -1 out)"; grep -E 'FAIL' out | head; case $n in *nav*|sep*) grep -E '^ok|FAIL' out;; esac; }
# once alone first (warm): qnx-emu unpacks its libraries at its first start
echo 'int main(void){return 0;}' > w.c; $CC w.c -o warm && qnx-emu ./warm
run nav_cp $CC $S/carplay/test_nav_music_host.c &
run nav_aa $CX $S/android_auto/test_aa_nav_music_host.cpp &
# one after the other: both use the same files in /fs/ram3
K=$S/android_auto/knob
(run levels_nav $CX -I$K/ref -I$K $K/test_volume_levels_host.cpp $K/ref/dsi_client.cpp $K/ref/most/client.cpp $K/ref/car/ccs_input.cpp; run sep_cp $CC $S/carplay/test_nav_separate_host.c; run sep_aa $CX $S/android_auto/test_aa_nav_separate_host.cpp) &
run aa_audio $CX $S/android_auto/test_aa_audio_host.cpp &
run cp_rate $CC $S/carplay/test_audio_rate_host.c &
wait

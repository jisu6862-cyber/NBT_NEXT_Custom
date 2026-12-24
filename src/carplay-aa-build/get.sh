set -e
cd /w/dl
apt-get update -qq >/dev/null; DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends git ca-certificates curl bzip2 >/dev/null 2>&1
get() { [ -d /w/dl/$1 ] && { echo "have $1"; return; }; rm -rf /tmp/$1; git -c core.autocrlf=false -c advice.detachedHead=false clone -q --depth 1 --branch $2 $4 /tmp/$1
  c=$(git -C /tmp/$1 rev-parse HEAD); [ "$c" = "$3" ] || { echo "WRONG COMMIT $1 $c"; exit 1; }; rm -rf /tmp/$1/.git; cp -r /tmp/$1 /w/dl/$1; echo "ok $1 $2 $c"; }
get lwip STABLE-2_2_1_RELEASE 77dcd25a72509eb83f72b033d219b1d40cd8eb95 https://github.com/lwip-tcpip/lwip.git
get opus v1.5.2 ddbe48383984d56acd9e1ab6a090c54ca6b735a6 https://github.com/xiph/opus.git
get faad2 2.11.2 673a22a3c7c33e96e2ff7aae7c4d2bc190dfbf92 https://github.com/knik0/faad2.git
M=$(sed -n 's/.*"monocypher", *"4.0.2", *"\([0-9a-f]*\)".*/\1/p' /v/scripts/carplay_deps.py); echo "monocypher wants $M"
get monocypher 4.0.2 $M https://github.com/LoupVaillant/Monocypher.git
if [ ! -d mbedtls-3.6.7 ]; then curl -fsSL -o /tmp/m.tar.bz2 https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.7/mbedtls-3.6.7.tar.bz2
echo "a7e8bcbec0e6f761b4af24f25677626b35f762f68eef79c08677a363212d11f6  /tmp/m.tar.bz2" | sha256sum -c; tar xjf /tmp/m.tar.bz2 -C /w/dl; fi
ls /w/dl
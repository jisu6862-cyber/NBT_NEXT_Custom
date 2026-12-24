# qnx65-x86: cross build environment for the NBT head unit (QNX 6.5.0, x86) without the QNX SDP.
# Headers, start code and link stubs are our own; GCC 8.5.0 is built from the GNU sources. Nothing is taken from the SDP.
FROM qnx-xgcc AS base
COPY bin /opt/qnx65/bin
COPY sysroot /opt/qnx65
RUN sh /opt/qnx65/bin/setup-sysroot.sh

FROM base AS gccbuild
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      curl ca-certificates xz-utils libgmp-dev libmpfr-dev libmpc-dev
# kept on the PC; from https://ftp.gnu.org/gnu/gcc/gcc-8.5.0/
COPY src/gcc-8.5.0.tar.xz /b/
RUN cd /b && \
    echo "d308841a511bb830a6100397b0042db24ce11f642dab6ea6ee44842e5325ed50  gcc-8.5.0.tar.xz" | sha256sum -c && \
    tar xf gcc-8.5.0.tar.xz && rm gcc-8.5.0.tar.xz
COPY gcc /b/port
RUN sh /b/port/port.sh /b/gcc-8.5.0 && sh /b/port/build.sh /b/gcc-8.5.0 /b/obj /opt/qnxgcc

FROM base
# for valinet's build scripts and tests
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends python3 git openssl
COPY --from=gccbuild /opt/qnxgcc /opt/qnxgcc
COPY test /opt/qnx65/test
ENV PATH=/opt/qnxgcc/bin:/opt/qnx65/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
WORKDIR /src

FROM i386/debian:bookworm-slim
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      gcc g++ binutils make file xxd && rm -rf /var/lib/apt/lists/*
WORKDIR /w
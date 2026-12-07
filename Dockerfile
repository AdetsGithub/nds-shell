FROM skylyrac/blocksds@sha256:953f7df6790532bd4fd17eb9b6863ef9edff2e6beed254f6528163f586f2655f
RUN apt-get update && apt-get install -y --no-install-recommends \
    cmake ninja-build git build-essential python3 clang-format \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /work

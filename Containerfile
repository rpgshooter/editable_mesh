FROM ubuntu:22.04

RUN apt-get update -qq && \
    apt-get install -y -qq --no-install-recommends \
        ca-certificates \
        g++ \
        g++-mingw-w64-x86-64-posix \
        python3 \
        python3-pip \
        scons \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src

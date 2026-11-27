# There is no marshallasch/ns3 base image for ns-3.49, so ns-3 is built here
# from the official release tarball.
# Ubuntu 22.04: g++ 11.4 (ns-3.49 needs >= 11.1) and Python 3.10, which the
# pinned Python dependencies in requirements.txt have wheels for. Its CMake is
# too old for ns-3.49 (needs >= 3.25), so CMake comes from pip below.
FROM ubuntu:22.04

ARG NS3_VERSION=3.49
ARG BUILD_PROFILE=debug
ARG DEBIAN_FRONTEND=noninteractive

LABEL org.opencontainers.version="v1.0.0"

LABEL org.opencontainers.image.authors="Marshall Asch <masch@uoguelph.ca> (https://marshallasch.ca)"
LABEL org.opencontainers.image.url="https://github.com/MarshallAsch/rhpman.git"
LABEL org.opencontainers.image.source="https://github.com/MarshallAsch/rhpman.git"
LABEL org.opencontainers.image.vendor="Marshall Asch"
LABEL org.opencontainers.image.licenses="ISC"
LABEL org.opencontainers.image.title="RHPMAN Data Storage Scheme"
LABEL org.opencontainers.image.description="ns-3 simulation of the RHPMAN data storage scheme for Marshall Asch's Masters research"

ENV BUILD_PROFILE=$BUILD_PROFILE \
    NS3_VERSION=$NS3_VERSION \
    NS3_ROOT=/ns3/ns-${NS3_VERSION}

ENTRYPOINT [ "contrib/rhpman/entrypoint.sh" ]

VOLUME [ "/results" ]

ENV RESULTS_DIR=/results \
    NS3_EXPERIMENT=rhpman \
    NUM_THREADS=0

# ns-3 build dependencies + protobuf
RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ \
    ninja-build \
    make \
    pkg-config \
    python3 \
    python3-pip \
    python3-dev \
    git \
    wget \
    bzip2 \
    ca-certificates \
    libsqlite3-dev \
    libxml2-dev \
    protobuf-compiler \
    libprotobuf-dev \
    && rm -rf /var/lib/apt/lists/*

RUN pip3 install --no-cache-dir 'cmake>=3.25'

WORKDIR /ns3
RUN wget -q https://www.nsnam.org/releases/ns-${NS3_VERSION}.tar.bz2 && \
    tar xjf ns-${NS3_VERSION}.tar.bz2 && \
    rm ns-${NS3_VERSION}.tar.bz2

WORKDIR ${NS3_ROOT}

COPY requirements.txt contrib/rhpman/requirements.txt
RUN pip3 install --no-cache-dir -r contrib/rhpman/requirements.txt

COPY . contrib/rhpman/

RUN ./ns3 configure --enable-examples --enable-tests --build-profile=${BUILD_PROFILE} && ./ns3 build

# these two labels will change every time the container is built
# put them at the end because of layer caching
ARG VCS_REF
LABEL org.opencontainers.image.revision="${VCS_REF}"

ARG BUILD_DATE
LABEL org.opencontainers.image.created="${BUILD_DATE}"

FROM debian:trixie-slim

ARG TARGETARCH
ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
    mmdebstrap \
    ca-certificates \
    debian-archive-keyring \
    gcc \
    make \
    pkg-config \
    libsdl2-dev \
    libsdl2-ttf-dev \
    e2fsprogs \
    dosfstools \
    mtools \
    fdisk \
    gdisk \
    cpio \
    gzip \
    rsync \
    xz-utils \
    grub-common \
    grub-efi-${TARGETARCH}-bin \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /workspace

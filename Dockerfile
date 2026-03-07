# CafeOS Build Environment for macOS
# This Docker container provides a complete Buildroot environment

FROM ubuntu:22.04

# Prevent interactive prompts
ENV DEBIAN_FRONTEND=noninteractive

# Install Buildroot dependencies
RUN apt-get update && apt-get install -y \
    bash \
    bc \
    binutils \
    build-essential \
    bzip2 \
    cpio \
    curl \
    file \
    g++ \
    gcc \
    git \
    gzip \
    libncurses5-dev \
    libssl-dev \
    make \
    patch \
    perl \
    python3 \
    python3-dev \
    rsync \
    sed \
    tar \
    unzip \
    wget \
    debianutils \
    && apt-get clean \
    && rm -rf /var/lib/apt/lists/*

# Create build user (avoid building as root)
RUN useradd -m -s /bin/bash builder && \
    echo "builder ALL=(ALL) NOPASSWD:ALL" >> /etc/sudoers

# Set working directory
WORKDIR /home/builder

# Switch to builder user
USER builder

# Download and extract Buildroot
RUN wget https://buildroot.org/downloads/buildroot-2023.02.tar.gz && \
    tar xzf buildroot-2023.02.tar.gz && \
    rm buildroot-2023.02.tar.gz && \
    mv buildroot-2023.02 buildroot

WORKDIR /home/builder/buildroot

# Set up external tree mount point
ENV BR2_EXTERNAL=/home/builder/cafeos-external

# Default command
CMD ["/bin/bash"]

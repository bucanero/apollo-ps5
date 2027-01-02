# Toolchain image for Apollo PS5: LLVM, and the LibreSCE SDK with its libraries
FROM ubuntu:26.04

RUN apt-get update -qq && apt-get install -y -qq --no-install-recommends \
      pacman-package-manager ca-certificates curl git make cmake pkgconf \
      clang-21 lld-21 llvm-21 python3 python3-cryptography python3-pil \
    && rm -rf /var/lib/apt/lists/*

RUN printf '[options]\nArchitecture = auto\n[libresce-sdk]\nSigLevel = Optional TrustAll\nServer = https://github.com/LibreSCE/packages-sdk/releases/download/stable\n' > /etc/pacman.conf \
    && mkdir -p /var/lib/pacman

# ps5-libiconv: SDL3 links to it, but its package doesn't depend on it
RUN pacman --noconfirm -Sy libre-sce-sdk ps5-sdl2-compat ps5-sdl3 ps5-libiconv ps5-mesa \
      ps5-curl ps5-sqlite ps5-libzip ps5-freetype ps5-zlib ps5-openssl ps5-libcxx

ENV LIBRE_SCE_SDK=/opt/libre-sce-sdk LLVM_CONFIG=llvm-config-21
WORKDIR /src

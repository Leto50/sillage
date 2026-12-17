FROM archlinux:base-devel@sha256:77c25013573c376b92eb96021aa0e2920d7430c0cb81c44dcfe98838d4b05b4a AS arch-base

FROM arch-base AS arch-build
RUN pacman -Syu --noconfirm --needed sudo \
    && useradd --create-home builder \
    && printf '%s\n' 'builder ALL=(root) NOPASSWD: /usr/bin/pacman' > /etc/sudoers.d/sillage-builder
COPY --chown=builder:builder . /source
USER builder
WORKDIR /source/packaging/arch
ENV MAKEFLAGS=-j4 CMAKE_BUILD_PARALLEL_LEVEL=4
RUN makepkg --syncdeps --noconfirm --log \
    && cmake --version && c++ --version && qmake6 -query QT_VERSION && openssl version \
    && mkdir /tmp/packages && cp -- *.pkg.tar.zst /tmp/packages/

FROM arch-base AS arch-installed
COPY --from=arch-build /tmp/packages/ /packages/
COPY packaging/ci/check-installed.sh /check-installed.sh
RUN pacman -Syu --noconfirm --needed dbus desktop-file-utils gtk3 noto-fonts \
      xorg-server-xvfb xorg-xauth \
    && pacman -U --noconfirm /packages/*.pkg.tar.zst \
    && pacman -Qkk sillage \
    && desktop-file-validate /usr/share/applications/sillage.desktop \
    && useradd --create-home tester
USER tester
WORKDIR /tmp
ENV HOME=/home/tester PATH=/usr/bin:/bin
RUN /usr/lib/sillage/sendspin-cli --version \
    && xvfb-run -a dbus-run-session -- bash /check-installed.sh

FROM scratch AS arch-package
COPY --from=arch-installed /packages/ /

FROM debian:13-slim@sha256:8aa5a7bf5a1955bddbe7d74fcdd0b91ab30e74362a8b73af672b0481b35b44a0 AS debian-build
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
      build-essential cmake ninja-build ca-certificates openssl fonts-noto-core \
      qt6-base-dev qt6-declarative-dev qt6-websockets-dev qt6-svg-dev qt6-shadertools-dev \
      qt6-qpa-plugins qt6-wayland qt6-svg-plugins qt6-image-formats-plugins \
      qml6-module-qtqml-workerscript qml6-module-qtquick \
      qml6-module-qtquick-controls qml6-module-qtquick-effects \
      qml6-module-qtquick-layouts qml6-module-qtquick-templates qml6-module-qtquick-window \
      libsecret-tools libasound2t64 libportaudio2 libpulse0 libpipewire-0.3-0t64 \
      libavahi-compat-libdnssd1 xvfb xauth dbus \
    && rm -rf /var/lib/apt/lists/* \
    && useradd --create-home builder
COPY --chown=builder:builder . /source
USER builder
ENV HOME=/home/builder PATH=/usr/bin:/bin
WORKDIR /home/builder
RUN cmake --version && c++ --version && qmake6 -query QT_VERSION && openssl version \
    && cmake -S /source -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
    && cmake --build build --parallel 4 \
    && ctest --test-dir build --output-on-failure --verbose \
    && DESTDIR="$PWD/stage" cmake --install build \
    && QT_QPA_PLATFORM=xcb QT_QUICK_BACKEND=software xvfb-run -a stage/usr/bin/sillage --smoke

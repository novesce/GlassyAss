# SPDX-License-Identifier: GPL-3.0-only
ARG AZURE_MAJOR
FROM mcr.microsoft.com/azurelinux/core:${AZURE_MAJOR}
# The two cross compilers live in Microsoft's production builddeps repository.
# Check their RPM signatures against the keys shipped in the base image.
RUN set -eu; . /etc/os-release; test "$ID" = azurelinux; test "$RELEASE_TYPE" = stable; \
    printf '%s\n' '[azurelinux-builddeps]' 'name=Azure Linux cross compilers' \
      "baseurl=https://packages.microsoft.com/azurelinux/${VERSION_ID%%.*}/prod/builddeps/\$basearch" \
      'gpgcheck=1' 'gpgkey=file:///etc/pki/rpm-gpg/RPM-GPG-KEY-azurelinux-$releasever-$basearch' \
      >/etc/yum.repos.d/glassyass.repo; \
    dnf -y --refresh --setopt=install_weak_deps=False --repo=azurelinux-base --repo=azurelinux-builddeps \
      install gcc binutils gcc-aarch64-linux-gnu gcc-arm-linux-gnu binutils-aarch64-linux-gnu \
      binutils-arm-linux-gnu glibc-devel libasan libubsan msopenjdk-25 python3 tar findutils \
      diffutils gawk which make xz; \
    dnf clean all
# Microsoft's ARM cross package has only a hard-float libgcc. Extract
# the matching softfp arithmetic archive, without running the Debian tools.
RUN set -eu; cd /tmp; \
    curl -fsSL --retry 4 -o arm.deb https://deb.debian.org/debian/pool/main/g/gcc-arm-none-eabi/gcc-arm-none-eabi_14.2.rel1-1_amd64.deb; \
    echo '99252fdda02ad134e8c3c344d3c843f7aa5c0d006e92a5b3d53daf4bd935b5d3  arm.deb' | sha256sum -c -; \
    ar p arm.deb data.tar.xz | tar -xJO ./usr/lib/gcc/arm-none-eabi/14.2.1/thumb/v7+fp/softfp/libgcc.a >/opt/libgcc.a; \
    test -s /opt/libgcc.a; rm arm.deb
ENV GLASSYASS_HOST_TUNE=znver4 GLASSYASS_ARMV7_PREFIX=arm-linux-gnu- GLASSYASS_STRIP_STUB_DEBUG=1 \
    GLASSYASS_ARMV7_LIBGCC=/opt/libgcc.a LANG=C.UTF-8
RUN gcc --version && aarch64-linux-gnu-gcc --version && arm-linux-gnu-gcc --version && \
    arm-linux-gnu-ld -V | grep -w armelf_linux_eabi && javac -version && python3 --version

# Eptakode C/C++ extraction image: the GCC plugin built for one GCC version, plus the build
# tools most C/C++ projects need, plus the `eptakode-extract` CLI.
#   docker build -f docker/Dockerfile --build-arg GCC_VERSION=13.3.0 -t eptakode-extract:gcc13.3.0 .
ARG GCC_VERSION=13.3.0
FROM gcc:${GCC_VERSION}

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        bear cmake ninja-build meson autoconf automake libtool pkg-config bison flex gperf m4 gettext \
        python3 python3-msgpack git ca-certificates rsync file xz-utils unzip \
    && rm -rf /var/lib/apt/lists/*

# plugin
COPY Makefile build_plugin.sh /extractor_cxx/
COPY src /extractor_cxx/src
RUN cd /extractor_cxx && mkdir -p bin && make clean && make && make check \
    && mkdir -p /opt/eptakode && cp bin/eptakode_extractor_cxx.so /opt/eptakode/ \
    && echo "${GCC_VERSION}" > /opt/eptakode/gcc_version

# CLI + entrypoint
COPY extract/eptakode_extract /opt/eptakode/lib/eptakode_extract
COPY docker/entrypoint.sh /opt/eptakode/entrypoint.sh
# Host file permissions are copied as-is (often owner-only); the CLI runs as a non-root user.
RUN chmod -R a+rX /opt/eptakode && chmod a+rx /opt/eptakode/entrypoint.sh \
    && useradd -m -u 1000 extract \
    && mkdir -p /src /work /out && chown extract /work /out
ENV PYTHONPATH=/opt/eptakode/lib EPTAKODE_PLUGIN=/opt/eptakode/eptakode_extractor_cxx.so
WORKDIR /work
ENTRYPOINT ["/opt/eptakode/entrypoint.sh"]
CMD ["run"]

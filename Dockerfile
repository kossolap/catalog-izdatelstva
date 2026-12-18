FROM ubuntu:24.04 AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
    cmake g++ make qt6-base-dev && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY CMakeLists.txt *.cpp *.h ./
RUN cmake -S . -B /build -DCMAKE_BUILD_TYPE=Release && cmake --build /build --parallel

FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends \
    libqt6widgets6t64 libqt6network6t64 libqt6sql6-psql qt6-qpa-plugins qt6-translations-l10n fonts-dejavu-core \
    && rm -rf /var/lib/apt/lists/*
COPY --from=build /build/publisher-qt /usr/local/bin/publisher-qt
WORKDIR /data
ENV HOME=/data XDG_CONFIG_HOME=/data/.config
ENTRYPOINT ["/usr/local/bin/publisher-qt"]



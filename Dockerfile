FROM debian:bookworm-slim AS build
ARG MAX_FUTURE=10
RUN apt-get -o Acquire::Max-FutureTime=$MAX_FUTURE update && apt-get install -y --no-install-recommends g++ make pkg-config qtbase5-dev && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN make -j2 && make test

FROM debian:bookworm-slim AS desktop
ARG MAX_FUTURE=10
RUN apt-get -o Acquire::Max-FutureTime=$MAX_FUTURE update && apt-get install -y --no-install-recommends libqt5widgets5 libqt5gui5 fonts-dejavu-core qttranslations5-l10n && rm -rf /var/lib/apt/lists/* && mkdir /data && chmod 1777 /data
COPY --from=build /src/QuarantineDB /usr/local/bin/QuarantineDB
WORKDIR /data
ENV TRAINING_ONLY=1 QUARANTINE_DATA=/data HOME=/tmp
USER 65534:65534
ENTRYPOINT ["/usr/local/bin/QuarantineDB"]

# syntax=docker/dockerfile:1
# The journey test image (docs/JOURNEY-TEST.md): the KoG client with the test commands, the vanilla DDNet client and server from the
# pinned release source, and with --target journey-kog-server also the KoG server taken from its image.
# Build from the repository root:  docker build -f test/journey/Dockerfile -t kog-journey .
ARG KOG_SERVER_IMAGE=scratch
ARG DEBIAN=debian:trixie-slim@sha256:faa19aad47c2bab02ff384beff2e98af8a452d6a089015a639b502e123d48979

FROM ${DEBIAN} AS toolchain
COPY test/journey/image /image
RUN /image/build-deps.sh

FROM toolchain AS kog-client
COPY . /src
RUN /image/build-kog-client.sh /src /out/kog-client && mkdir -p /out/kog-client/data && cp -r /src/data/. /out/kog-client/data/ && cp /src/storage.cfg /out/kog-client/

FROM toolchain AS ddnet
RUN /image/build-ddnet.sh /out/ddnet

# The KoG server comes from the image of the kog-2.0-server repository (private: the build needs a login to ghcr.io). Only built
# with --target journey-kog-server --build-arg KOG_SERVER_IMAGE=ghcr.io/kog-teeworlds/kog-2.0-server@sha256:...
FROM ${KOG_SERVER_IMAGE} AS kog-server
USER root
RUN mkdir -p /out/lib && cp /opt/teeworlds/DDNet-Server /opt/teeworlds/libantibot.so /out/ && cp -r /opt/teeworlds/data /out/data && \
    ldd /opt/teeworlds/DDNet-Server | awk '/=> \// {print $3}' | grep -v -E 'libc\.so|libm\.so|ld-linux' | xargs -I{} cp -L {} /out/lib/

FROM ${DEBIAN} AS journey-base
COPY test/journey/image /image
RUN /image/run-deps.sh && useradd -m -u 1000 journey
COPY --from=kog-client /out/kog-client /opt/kog-client
COPY --from=ddnet /out/ddnet /opt/ddnet
COPY test/journey /opt/journey
RUN python3 /opt/journey/maps/make_map.py /opt/journey/maps/journey.map && \
    install -D /opt/journey/maps/journey.map /opt/ddnet/data/maps/journey.map && \
    install -D /opt/journey/maps/journey.map /opt/ddnet/data/maps7/journey.map && \
    chown -R journey /opt/journey
ENV LIBGL_ALWAYS_SOFTWARE=1 SDL_AUDIODRIVER=dummy
USER journey
WORKDIR /opt/journey
ENTRYPOINT ["python3", "-I", "/opt/journey/main.py"]

FROM journey-base AS journey-kog-server
COPY --from=kog-server --chown=journey /out/ /opt/kog-server/
COPY --from=journey-base --chown=journey /opt/journey/maps/journey.map /opt/kog-server/data/maps/journey.map
COPY --from=journey-base --chown=journey /opt/journey/maps/journey.map /opt/kog-server/data/maps7/journey.map

FROM journey-base AS journey

FROM gcc:15-bookworm AS deps
RUN sed -i 's|http://deb|https://deb|g' /etc/apt/sources.list.d/debian.sources && \
    apt-get -o Acquire::Retries=3 update && apt-get install -y --no-install-recommends \
    cmake ninja-build libprotobuf-dev protobuf-compiler libboost-dev libssl-dev \
    nlohmann-json3-dev libspdlog-dev libgtest-dev libbenchmark-dev libpcg-cpp-dev libcereal-dev && \
    rm -rf /var/lib/apt/lists/*
WORKDIR /src
FROM deps AS build
COPY . .
RUN cmake -S server -B /build -G Ninja -DCMAKE_BUILD_TYPE=Release -DEMBER_SYSTEM=ON && cmake --build /build -j 3
RUN ctest --test-dir /build --output-on-failure
RUN mkdir /runtime /replays && ldd /build/ember_server | awk '/=> \// {print $3}' | xargs -I '{}' cp -L '{}' /runtime/ && \
    cp -L /lib64/ld-linux-x86-64.so.2 /loader
FROM scratch AS server
WORKDIR /game
COPY --from=build /loader /lib64/ld-linux-x86-64.so.2
COPY --from=build /runtime/ /game/lib/
ENV LD_LIBRARY_PATH=/game/lib
COPY --from=build /build/ember_server .
COPY content/config/*.json ./config/
COPY content/scripts ./scripts
COPY --from=build --chown=65534:65534 /replays/ ./replays/
USER 65534:65534
EXPOSE 9071 9072
ENTRYPOINT ["./ember_server", "--bind", "0.0.0.0"]

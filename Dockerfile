FROM gcc:14-bookworm AS build
WORKDIR /src
COPY server/ ./server/
RUN g++ -std=c++17 -O2 -Wall -Wextra -pedantic -pthread \
    -Iserver/include \
    server/main.cpp server/Graph.cpp server/PathFinder.cpp server/Traffic.cpp \
    server/Search.cpp server/MST.cpp server/FileManager.cpp \
    -static-libstdc++ -static-libgcc \
    -o /city-sim-server

FROM debian:bookworm-slim
WORKDIR /app
COPY --from=build /city-sim-server ./server
COPY data/ ./data/
COPY web/ ./web/
ENV HOST=0.0.0.0
ENV PORT=80
EXPOSE 80
CMD ["./server"]

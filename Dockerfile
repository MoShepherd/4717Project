FROM alpine:latest AS build

RUN apk update \
	&& apk upgrade \
	&& apk add --no-cache alpine-sdk clang clang-dev samurai cmake libsodium-dev libsodium-static

RUN wget https://github.com/nanomsg/nng/archive/refs/tags/v2.0.0-beta.2.tar.gz
RUN tar -xf v2.0.0-beta.2.tar.gz
RUN mkdir -p /nng-2.0.0-beta.2/build
WORKDIR /nng-2.0.0-beta.2/build
RUN cmake -DBUILD_SHARED_LIBS=OFF ..
RUN make install

WORKDIR /app

COPY head.c .
COPY worker.c .
COPY common.h .

RUN clang -o head head.c -static -lsodium -lnng -g -std=c23
RUN clang -o worker worker.c -static -lsodium -lnng -g -std=c23

# FROM alpine:latest AS head
FROM scratch AS head

# RUN apk update && apk add gdb

COPY --from=build /app/head /head
# COPY .gdbinit /.gdbinit

EXPOSE 4770
EXPOSE 4771

# CMD ["gdb", "-x", "/.gdbinit", "/head"]
CMD ["/head"]

FROM scratch AS worker

COPY --from=build /app/worker /worker

CMD ["/worker"]
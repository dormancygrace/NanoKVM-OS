# The other member of the network ZeroTier's profile is recorded with (pgo/README.md, "The ZeroTier add-on"): the
# pinned release with its network controller (ZT_NONFREE=1: a local test peer, never distributed). The context holds
# the archive scripts/build-zerotier-addon.py downloads, work/zerotier-dist/zerotier-one-VERSION.tar.gz.
FROM alpine:3
RUN apk add --no-cache build-base linux-headers libstdc++
COPY zerotier-one-*.tar.gz /src.tgz
RUN mkdir /src && tar -xzf /src.tgz -C /src --strip-components=1 && cd /src \
    && make -j"$(nproc)" one ZT_NONFREE=1 ZT_SSO_SUPPORTED=0 && cp zerotier-one /usr/sbin/ && cd / && rm -rf /src /src.tgz

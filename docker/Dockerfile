# Build from a staged linux-${TARGETARCH}/ bundle. Optional API v1 CLI: include noctwadectl alongside the client.
FROM ubuntu:24.04
ARG TARGETARCH
ARG DEBIAN_FRONTEND=noninteractive
LABEL org.opencontainers.image.title="NoctWadePC" \
      org.opencontainers.image.description="NoctWadePC proxy manager, headless; managed with noctwadectl" \
      org.opencontainers.image.source="https://github.com/nockwade/NoctWadePC" \
      org.opencontainers.image.licenses="GPL-3.0-or-later"
# --headless runs the desktop binary, so the libraries Qt's GUI modules link must load even though no window ever opens.
# No libssl: the bundled Qt's TLS plugin links OpenSSL statically, and NoctWadePCCore and noctwadectl bring their own TLS.
# No machine-id in the image: each container then generates its own HWID into the data dir instead of every pull sharing one.
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
        ca-certificates tini \
        libegl1 libgl1 libopengl0 libglx0 libfontconfig1 libfreetype6 libxkbcommon0 libx11-6 libx11-xcb1 libxcb1 \
        libdbus-1-3 libglib2.0-0t64 \
 && rm -rf /var/lib/apt/lists/* /etc/machine-id /var/lib/dbus/machine-id \
 && install -d -m 0700 /var/lib/noctwade
COPY linux-${TARGETARCH}/ /opt/NoctWadePC/
ENV PATH="/opt/NoctWadePC:${PATH}"
# A missing library fails the build here rather than in the first container's dynamic loader.
RUN missing=$(ldd /opt/NoctWadePC/NoctWadePC /opt/NoctWadePC/NoctWadePCCore 2>&1 | grep -F 'not found'); \
    if [ -n "$missing" ]; then echo "$missing" >&2; exit 1; fi
# With NOCTWADE_WEB_LISTEN set, noctwadectl web runs beside NoctWadePC in this container, so it shares NoctWadePC's network and
# restarts with it; it starts once --print-connection finds the API, and again whenever it exits.
RUN printf '%s\n' '#!/bin/sh' \
        'if [ -n "${NOCTWADE_WEB_LISTEN:-}" ] && command -v noctwadectl >/dev/null; then' \
        '    (' \
        '        while :; do' \
        '            if conn=$(/opt/NoctWadePC/NoctWadePC --print-connection 2>/dev/null); then' \
        '                (eval "$conn" && exec noctwadectl web)' \
        '            fi' \
        '            sleep 3' \
        '        done' \
        '    ) &' \
        'fi' \
        'exec /opt/NoctWadePC/NoctWadePC --headless "$@"' >/usr/local/bin/noctwade-entrypoint \
 && chmod 0755 /usr/local/bin/noctwade-entrypoint

# Change the data dir with NOCTWADE_DATA_DIR, not --data-dir: the health check finds the instance through it.
ENV NOCTWADE_DATA_DIR=/var/lib/noctwade \
    NOCTWADE_RESTART_MODE=exit \
    NOCTWADE_WEB_STATE_DIR=/var/lib/noctwade/web \
    HOME=/var/lib/noctwade
VOLUME /var/lib/noctwade
# --health exits 0 healthy, 1 unhealthy or starting, 2 no instance; Docker counts any non-zero as a failed probe.
HEALTHCHECK --interval=30s --timeout=10s --start-period=60s CMD ["/opt/NoctWadePC/NoctWadePC", "--health"]
STOPSIGNAL SIGTERM
# tini without -g: SIGTERM reaches NoctWadePC alone (the entrypoint execs it), which then stops the core and the kill switch
# in order.
ENTRYPOINT ["/usr/bin/tini", "--", "/usr/local/bin/noctwade-entrypoint"]

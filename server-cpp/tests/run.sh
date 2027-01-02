#!/bin/bash
# run.sh [BUILD_DIR]: builds the security-boundary tests with the host g++ against the real server-cpp sources and
# runs them. glaze, rapidyaml, libwebsockets, xz and zstd are the versions pinned in platform/sources.lock, downloaded
# once into BUILD_DIR and checked against their sha256; libwebsockets is configured as
# server-cpp/build-libwebsockets.sh does, for the host. Each test links only the units it reaches (--gc-sections), no device library.
# Needs g++ with C++23, cmake, ninja, OpenSSL 3.2 or later (headers), libcrypt, zlib (headers), curl, patch,
# openssl, ssh-keygen, gzip, xz, zstd and python3 (the agent's stand-in).
set -euo pipefail
tests=$(cd "$(dirname "$0")" && pwd)
src=$tests/../src
lock=$tests/../../platform/sources.lock
b=${1:-${TMPDIR:-/tmp}/nkos-server-tests}
mkdir -p "$b/dl" "$b/obj" "$b/inc"

# The pinned download of name, checked.
fetch() {
	local url sum file
	read -r url sum < <(awk -v n="$1" '$1 == n { print $2, $3 }' "$lock")
	[ -n "$sum" ] || { echo "$1: not in sources.lock" >&2; return 1; }
	file=$b/dl/$1-${url##*/}
	[ -f "$file" ] || { curl -fsSL --retry 3 -o "$file.part" "$url" && mv "$file.part" "$file"; } || return 1
	echo "$sum  $file" | sha256sum -c --quiet - >&2 || return 1
	echo "$file"
}

glaze=$(fetch glaze)
lws=$(fetch libwebsockets)
ryml=$(fetch rapidyaml)
cp "$ryml" "$b/inc/ryml_all.hpp"
if [ ! -f "$b/glaze.stamp" ] || [ "$(cat "$b/glaze.stamp")" != "$glaze" ]; then
	rm -rf "$b/glaze" && mkdir "$b/glaze" && tar -xzf "$glaze" -C "$b/glaze" --strip-components=1
	echo "$glaze" > "$b/glaze.stamp"
fi
lws_patches=("$tests"/../patches/libwebsockets/*.patch)
lws_stamp="$lws $(cat "${lws_patches[@]}" "$tests/../generate-lws-header-table.sh" | sha256sum)"
if [ ! -f "$b/lws.stamp" ] || [ "$(cat "$b/lws.stamp")" != "$lws_stamp" ]; then
	rm -rf "$b/lws-src" "$b/lws-build" "$b/lws" && mkdir "$b/lws-src"
	tar -xzf "$lws" -C "$b/lws-src" --strip-components=1
	for patch_file in "${lws_patches[@]}"; do patch -d "$b/lws-src" -p1 < "$patch_file"; done
	bash "$tests/../generate-lws-header-table.sh" "$b/lws-src" "$b/lws-build"
	cmake -S "$b/lws-src" -B "$b/lws-build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$b/lws" \
		-DLWS_WITH_SSL=ON -DLWS_WITH_HTTP2=ON -DLWS_WITH_HTTP3=OFF -DLWS_WITH_RANGES=ON -DLWS_WITH_SHARED=OFF \
		-DLWS_WITH_STATIC=ON -DLWS_WITHOUT_TESTAPPS=ON -DLWS_WITHOUT_TEST_SERVER=ON -DLWS_WITHOUT_TEST_CLIENT=ON \
		-DLWS_WITH_MINIMAL_EXAMPLES=OFF -DLWS_WITH_ZLIB=OFF -DLWS_WITHOUT_EXTENSIONS=ON -DLWS_IPV6=ON \
		-DLWS_WITH_LIBUV=OFF -DLWS_WITH_LIBEVENT=OFF -DLWS_WITH_GLIB=OFF -DDISABLE_WERROR=ON > "$b/lws.log" 2>&1 \
		&& ninja -C "$b/lws-build" install >> "$b/lws.log" 2>&1 || { tail -30 "$b/lws.log" >&2; exit 1; }
	echo "$lws_stamp" > "$b/lws.stamp"
fi
xz=$(fetch xz)
zstd=$(fetch zstd)
unpack_stamp="$xz $zstd $(sha256sum < "$tests/../build-unpack.sh")"
if [ ! -f "$b/unpack.stamp" ] || [ "$(cat "$b/unpack.stamp")" != "$unpack_stamp" ]; then
	rm -rf "$b/xz-src" "$b/zstd-src" && mkdir "$b/xz-src" "$b/zstd-src"
	tar -xzf "$xz" -C "$b/xz-src" --strip-components=1
	tar -xzf "$zstd" -C "$b/zstd-src" --strip-components=1
	bash "$tests/../build-unpack.sh" "$b/xz-src" "$b/zstd-src" "$b/unpack" "-O2"
	echo "$unpack_stamp" > "$b/unpack.stamp"
fi

# The server units the tests reach, as one archive.
units="ai/agent_acp ai/agent_store ai/files ai/json ai/keys ai/mcp ai/tools api/multipart auth/api_tokens auth/brute_force auth/external auth/jwt auth/ldap auth/oidc auth/password auth/session auth/sign_ins auth/store auth/totp bmc/config bmc/ipmi bmc/ipmi_sensors bmc/ipmi_sol
	bmc/redfish bmc/redfish_manager bmc/redfish_tasks bmc/ssdp common/fs common/log common/loop common/oserr common/path common/process common/text config/config config/yaml http/multipart http/router input/control input/hid input/code_input input/keyboard_routes input/media_keys network/util network/wifi osupdate/osupdate osupdate/offline osupdate/godecode osupdate/apkrun
	recovery/archive recovery/engine recovery/filesystem recovery/store recovery/yaml_edit
	common/tz input/jiggler_schedule
	input/ch9329 input/ch9329_proto input/hid_setup kvmswitch/button kvmswitch/hotkey kvmswitch/kvmswitch kvmswitch/tesmart kvmswitch/xh_hk4401 kvmswitch/xh_hk4401_proto storage/download storage/go storage/unpack storage/userdisk system/serial_exchange system/serial_ports system/serial_terminal system/ssh_keys system/tls_x509 usb/agent_session usb/gotext usb/host_sensors_core usb/usbinternet video/clip_store
	extensions/common extensions/openvpn extensions/tailscale extensions/tailscale_cert extensions/vpn http/named_certificate network/discovery network/lan_scan
	video/edid_profiles video/frame video/mp4 video/parameter_sets video/saved_recordings video/screen_watch_core video/srtp_frame video/videogate"
units+=" storage/gadget system/computer_log_core system/computer_log_saved system/log_archive system/log_sanitize system/log_store vnc/rfb"
# The chip of the tests has no hardware; the parts of the others only have to answer everything (src/device/soc.hpp).
soc=$tests/../../soc
flags=(-std=c++23 -O1 -pthread -ffunction-sections -fdata-sections -I"$src" -I"$b/glaze/include" -I"$b/inc"
	-I"$b/lws/include" -I"$b/unpack/include" -I"$tests" -I"$soc/../parts/capture" -I"$soc/../parts/aic8800" -I"$soc/../parts/panel")
python3 "$soc/../scripts/device-boards.py" virtual > /dev/null
for chip in "$soc"/*/server; do
	boards=$b/boards/$(basename "${chip%/server}")
	mkdir -p "$boards"
	python3 "$soc/../scripts/device-boards.py" "${boards##*/}" "$boards/boards.inc"
	g++ "${flags[@]}" -I"$chip" -I"$boards" -Wall -Wextra -Werror -fsyntax-only "$chip/chip.cpp" "$src/device/board.cpp"
done
flags+=(-I"$soc/virtual/server" -I"$b/boards/virtual")
units+=" osupdate/trial system/storage_health storage/card storage/card_copies storage/card_image storage/data_files storage/file_jobs"
export b src
printf '%s\n' $units | xargs -P "$(nproc)" -I{} sh -c 'o="$b/obj/$(echo {} | tr / _).o"; g++ "$@" -c "$src/{}.cpp" -o "$o"' _ "${flags[@]}"
rm -f "$b/libserver.a" && ar rcs "$b/libserver.a" "$b"/obj/*.o

# Keys and certificates from independent tools.
f=$b/fixtures
rm -rf "$f" && mkdir "$f"
for k in ed25519:256 ecdsa:256 ecdsa:384 ecdsa:521 rsa:1024 rsa:2048; do
	ssh-keygen -q -N '' -t "${k%:*}" -b "${k#*:}" -C "laptop" -f "$f/${k/:/}"
	ssh-keygen -l -E sha256 -f "$f/${k/:/}.pub" | awk '{ print $2 }' > "$f/${k/:/}.fp"
done
ssh-keygen -q -N '' -t ed25519 -C "second" -f "$f/other"
for name in leaf issuer other; do
	openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -subj "/CN=$name.example" -days 365 \
		-keyout "$f/$name.key" -out "$f/$name.crt" 2> /dev/null
done
openssl ecparam -name prime256v1 -genkey -param_enc explicit -noout -out "$f/explicit.key" 2>/dev/null
openssl ec -in "$f/explicit.key" -param_enc named_curve -out "$f/named.key" 2>/dev/null
for form in explicit named; do
	openssl req -new -x509 -key "$f/$form.key" -subj "/CN=EC example" -days 1 -out "$f/$form.crt" 2>/dev/null
done

# Packed images for unpack_test: 3 MiB that pack a little, and one whose window does not fit the memory given to it.
{ head -c 1M /dev/urandom; head -c 1M /dev/zero; head -c 1M /dev/urandom; } > "$f/image"
gzip -c "$f/image" > "$f/image.gz"
xz -T1 -c "$f/image" > "$f/image.xz"
zstd -q -19 -c "$f/image" > "$f/image.zst"
xz -T1 --lzma2=dict=256MiB -c "$f/image" > "$f/wide.xz"
xz -T1 --lzma2=dict=64MiB -c "$f/image" > "$f/usual.xz"
zstd -q --ultra -22 --long=28 -c < "$f/image" > "$f/wide.zst"

# The agent's stand-in for agent_lifecycle_test.
install -m 0755 "$tests/agent_peer.py" "$f/zeroclaw"

status=0
for t in "$tests"/*_test.cpp; do
	t=$(basename "$t" .cpp)
	g++ "${flags[@]}" "$tests/$t.cpp" -o "$b/$t" -Wl,--gc-sections "$b/libserver.a" "$b/lws/lib/libwebsockets.a" \
		"$b/unpack/lib/liblzma.a" "$b/unpack/lib/libzstd.a" -lssl -lcrypto -lcrypt -lutil -lz
	"$b/$t" "$f" || status=1
done
exit $status

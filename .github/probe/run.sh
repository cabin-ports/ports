#!/bin/sh
# PROBE, removed before merge.  Builds OpenSSL 4.1.0 as the openssl port's
# build script does under the feature `vendored`, then measures what the
# static libraries do by default.  Usage: run.sh <work directory>
set -eu
here=$(cd "$(dirname "$0")" && pwd)
work="$1"
mkdir -p "$work/src" "$work/build" "$work/dest" "$work/out"
curl -sSL --proto '=https' --proto-redir '=https' -o "$work/openssl.tar.gz" \
  https://github.com/openssl/openssl/releases/download/openssl-4.1.0/openssl-4.1.0.tar.gz
echo "50c17baf54cb008f6ce42d50deb4b28050a1aad711636cabd4b241c7e90cc2fd  $work/openssl.tar.gz" | sha256sum -c -
tar -xzf "$work/openssl.tar.gz" -C "$work/src" --strip-components 1
cd "$work/build"
perl "$work/src/Configure" linux-x86_64 no-shared no-module no-tests no-docs --prefix=/usr/local --libdir=lib >configure.log
make -j"$(nproc)" build_libs >make.log 2>&1
make install_dev DESTDIR="$work/dest" >install.log 2>&1
lib="$work/dest/usr/local/lib"
cc -std=gnu11 -Wall -Wno-deprecated-declarations -I "$work/dest/usr/local/include" "$here/measure.c" \
  "$lib/libssl.a" "$lib/libcrypto.a" -ldl -lpthread -o "$work/out/measure"
cc -shared -fPIC -I "$work/dest/usr/local/include" "$here/marker.c" -o "$work/out/marker.so"
echo "== paths"
"$work/out/measure" paths
echo "== verify"
"$work/out/measure" verify "$work/out/ca.pem"
echo "== config: none named"
"$work/out/measure" config
cat >"$work/out/openssl.cnf" <<CNF
openssl_conf = init
[init]
providers = provs
ssl_conf = ssl
[provs]
default = def
marker = mark
[def]
activate = 1
[mark]
module = $work/out/marker.so
activate = 1
[ssl]
system_default = sd
[sd]
MinProtocol = TLSv1.3
CNF
echo "== config: OPENSSL_CONF names one that loads a module"
OPENSSL_CONF="$work/out/openssl.cnf" "$work/out/measure" config
echo "== config: OPENSSL_CONF names the distribution's /etc/ssl/openssl.cnf"
OPENSSL_CONF=/etc/ssl/openssl.cnf "$work/out/measure" config || echo "exit status $?"
echo "== verify with the distribution's store (SSL_CERT_DIR=/etc/ssl/certs): still a chain it does not hold"
SSL_CERT_DIR=/etc/ssl/certs "$work/out/measure" verify "$work/out/ca2.pem"
echo "== the build directory inside the libraries (count)"
strings -a "$lib/libcrypto.a" | grep -c "$work" || true
echo "== what the machine has at the default places and under /etc/ssl"
ls -ld /usr/local /usr/local/ssl /usr/local/lib/ossl-modules /etc/ssl /etc/ssl/openssl.cnf /etc/ssl/cert.pem /etc/ssl/certs 2>&1 || true

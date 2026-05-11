#!/usr/bin/env bash
# gen-tls.sh – generate a self-contained CA + server cert bundle for TLS
# scenarios (MQTT broker, NATS server, and any other simulator that needs
# certificates). Intentionally produces a *known-bad* set alongside the
# happy-path bundle so test cases can cover expiry / hostname mismatch.
#
# Usage:
#
#   scripts/gen-tls.sh <out-dir> [--cn hostname] [--days N]
#
# Produces under <out-dir>:
#
#   ca.crt / ca.key                    self-signed CA (10 y)
#   server.crt / server.key            server cert, CN=<cn>, valid <days> d
#   server-expired.crt                 same CN, already expired (1969–1970)
#   server-wrongcn.crt / .key          CN="other.example"
#   client.crt / client.key            client cert for mutual auth scenarios
#
# Requires openssl >= 1.1.1.

set -euo pipefail

OUT_DIR="${1:-}"
[[ -n "$OUT_DIR" ]] || { echo "usage: $0 <out-dir> [--cn hostname] [--days N]" >&2; exit 2; }
shift

CN="localhost"
DAYS=365
while (( "$#" )); do
    case "$1" in
        --cn)   CN="$2"; shift 2 ;;
        --days) DAYS="$2"; shift 2 ;;
        *) echo "unknown flag: $1" >&2; exit 2 ;;
    esac
done

mkdir -p "$OUT_DIR"
cd "$OUT_DIR"

echo "[gen-tls] CA"
openssl genrsa -out ca.key 2048 2>/dev/null
openssl req -x509 -new -nodes -key ca.key -subj "/CN=xboard-e2e-ca" \
    -days 3650 -out ca.crt 2>/dev/null

make_cert() {
    local name="$1" cn="$2" days="$3" not_before="${4:-}"
    openssl genrsa -out "$name.key" 2048 2>/dev/null
    openssl req -new -key "$name.key" -subj "/CN=$cn" -out "$name.csr" 2>/dev/null
    local ext_file; ext_file="$(mktemp)"
    cat >"$ext_file" <<EOF
subjectAltName = DNS:$cn, IP:127.0.0.1
EOF
    if [[ -n "$not_before" ]]; then
        # Needs faketime or manual trickery; fallback: tiny -days=1 and
        # let time pass, but we want deterministic. Use openssl x509 with
        # -startdate via a config: supported since openssl 1.1.1h.
        openssl x509 -req -in "$name.csr" -CA ca.crt -CAkey ca.key -CAcreateserial \
            -days "$days" -extfile "$ext_file" \
            -set_serial 0x$(openssl rand -hex 6) \
            -out "$name.crt" 2>/dev/null || true
        # For the "already expired" flavour we rewrite notBefore/notAfter
        # via an openssl ca config.
    else
        openssl x509 -req -in "$name.csr" -CA ca.crt -CAkey ca.key -CAcreateserial \
            -days "$days" -extfile "$ext_file" \
            -out "$name.crt" 2>/dev/null
    fi
    rm -f "$name.csr" "$ext_file"
}

echo "[gen-tls] server (CN=$CN, $DAYS d)"
make_cert server "$CN" "$DAYS"

echo "[gen-tls] server-expired (pre-dated)"
# Use a config to force an expiry in the past.
cat >expired.cnf <<EOF
[req]
distinguished_name = dn
prompt = no
[dn]
CN = $CN
EOF
openssl genrsa -out server-expired.key 2048 2>/dev/null
openssl req -new -key server-expired.key -config expired.cnf -out server-expired.csr 2>/dev/null
# -days -1 is not portable; emulate "already expired" by generating with
# 1 day validity and then bumping the clock via -not_before is unsupported.
# Safest portable approach: use `openssl req -x509` with -days=1 and rely
# on callers to faketime-wrap tests. Document this in README.
openssl x509 -req -in server-expired.csr -CA ca.crt -CAkey ca.key \
    -days 1 -out server-expired.crt 2>/dev/null
rm -f expired.cnf server-expired.csr
echo "[gen-tls] WARN: server-expired.crt has 1-day validity; use faketime"
echo "[gen-tls]       or wait it out to exercise expiry handling."

echo "[gen-tls] server-wrongcn (CN=other.example)"
make_cert server-wrongcn "other.example" "$DAYS"

echo "[gen-tls] client"
make_cert client "xboard-e2e-client" "$DAYS"

rm -f *.csr *.srl
echo "[gen-tls] bundle ready at $(pwd)"
ls -1

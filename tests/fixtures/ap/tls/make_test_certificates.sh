#!/usr/bin/env bash
# @component apssh-tests
# @purpose Vyrobi TESTOVACI certifikaty TLS pro testy transportu apssh (koren, list pro localhost, spatne jmeno, prosly, cizi koren).
# @depends -
#
# POZOR: vse, co tento skript vyrobi, je JEN PRO TESTY. Soukrome klice jsou v repozitari verejne,
# certifikaty nesmi byt nikdy v zadnem ulozisti duvery. Platnost je 100 let, aby testy nezacaly
# padat casem; "prosly" list ma platnost v minulosti schvalne.
#
# Pouziti (jen kdyz je treba certifikaty vyrobit znovu; vysledek se commituje):
#   cd tests/fixtures/apssh/tls && ./make_test_certificates.sh
# Potrebuje openssl 3 (na Windows je v Git for Windows: "C:\Program Files\Git\usr\bin\openssl.exe").
set -euo pipefail
cd "$(dirname "$0")"
export MSYS_NO_PATHCONV=1

work=".work"; rm -rf "$work"; mkdir "$work"
trap 'rm -rf "$work"' EXIT

new_key() { openssl ecparam -name prime256v1 -genkey -noout -out "$1"; }

new_root() {   # jmeno souboru, CN
    new_key "$1.key.pem"
    openssl req -x509 -new -key "$1.key.pem" -sha256 -days 36500 -subj "/O=apssh TEST ONLY/CN=$2" \
        -addext "basicConstraints=critical,CA:TRUE" -addext "keyUsage=critical,keyCertSign,cRLSign" -out "$1.pem"
}

new_leaf() {   # jmeno souboru, koren, SAN, zacatek, konec (YYYYMMDDHHMMSSZ)
    new_key "$1.key.pem"
    openssl req -new -key "$1.key.pem" -subj "/O=apssh TEST ONLY/CN=apssh test server" -out "$work/$1.csr"
    mkdir -p "$work/ca-$1"
    : > "$work/ca-$1/index.txt"
    cat > "$work/ca-$1/ca.conf" <<EOF
[ca]
default_ca = test_ca
[test_ca]
database = $work/ca-$1/index.txt
new_certs_dir = $work/ca-$1
serial = $work/ca-$1/serial
default_md = sha256
policy = any_policy
unique_subject = no
copy_extensions = none
[any_policy]
organizationName = optional
commonName = supplied
[leaf_extensions]
basicConstraints = critical,CA:FALSE
keyUsage = critical,digitalSignature
extendedKeyUsage = serverAuth
subjectAltName = $3
EOF
    openssl rand -hex 16 > "$work/ca-$1/serial"
    openssl ca -batch -config "$work/ca-$1/ca.conf" -cert "$2.pem" -keyfile "$2.key.pem" -in "$work/$1.csr" \
        -extensions leaf_extensions -startdate "$4" -enddate "$5" -notext -out "$1.pem" 2>/dev/null
}

new_root test-root "apssh TEST root - NOT FOR PRODUCTION"
new_root other-root "apssh TEST other root - NOT FOR PRODUCTION"

local_names="DNS:localhost,IP:127.0.0.1,IP:::1"
new_leaf server-localhost  test-root  "$local_names"            20260101000000Z 21260101000000Z
new_leaf server-wrong-name test-root  "DNS:other.example.org"   20260101000000Z 21260101000000Z
new_leaf server-expired    test-root  "$local_names"            20200101000000Z 20210101000000Z
new_leaf server-other-root other-root "$local_names"            20260101000000Z 21260101000000Z

# Koren ve tvaru DER (volba "test_trusted_root" prijima PEM i DER).
openssl x509 -in test-root.pem -outform DER -out test-root.der
# Klice korenu po podpisu listu nejsou potreba - v repozitari nezustavaji.
rm -f test-root.key.pem other-root.key.pem
ls -1

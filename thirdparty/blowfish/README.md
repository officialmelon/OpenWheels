# Blowfish compatibility subset

This directory contains the Blowfish implementation subset from **OpenSSL 1.1.1w**
for the Xbox/XSDK PowerPC target. It is built as a private static library; it is
not a general-purpose OpenSSL port and exports only the Blowfish key setup,
block encryption/decryption, and CBC functions needed by OpenWheels' existing
online-level protocol.

The implementation source files `src/bf_enc.c`, `src/bf_skey.c`,
`src/bf_local.h`, and `src/bf_pi.h` are from OpenSSL 1.1.1w
(`crypto/bf/`). The small public compatibility header declares only the
subset used here. See [LICENSE](LICENSE) for the applicable OpenSSL and
Original SSLeay terms.

Required acknowledgements:

- This product includes software developed by the OpenSSL Project for use in
  the OpenSSL Toolkit (http://www.openssl.org/).
- This product includes cryptographic software written by Eric Young
  (eay@cryptsoft.com).

Blowfish is retained solely for interoperability with the existing online
level record format; this library is not intended for new cryptographic
protocols.

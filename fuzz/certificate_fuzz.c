#include <zlang/compiler/certificate.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ZLANG_FUZZ_CERTIFICATE_CAPACITY 4096U

int LLVMFuzzerTestOneInput(const uint8_t *const data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *const data, size_t size) {
    char _certificate_k[ZLANG_FUZZ_CERTIFICATE_CAPACITY];
    char _message_k[256];
    const size_t _certificate_k_size_k =
        size < ZLANG_FUZZ_CERTIFICATE_CAPACITY - 1U ? size : ZLANG_FUZZ_CERTIFICATE_CAPACITY - 1U;

    if (_certificate_k_size_k != 0U && data != NULL) {
        memcpy(_certificate_k, data, _certificate_k_size_k);
    }
    _certificate_k[_certificate_k_size_k] = '\0';

    /* The verifier must reject any mutated certificate without reading out of bounds. */
    (void)zlang_certificate_verify_buffers(_certificate_k, _certificate_k_size_k, "", 0U, "", 0U,
                                           _message_k, sizeof(_message_k));

    /* A certificate that matches its own inputs must still verify, so mutations that keep
       both hashes consistent exercise the structural checks instead of stopping at the hash. */
    char _document_k[ZLANG_FUZZ_CERTIFICATE_CAPACITY];
    const int _written_k = snprintf(
        _document_k, sizeof(_document_k),
        "{\n  \"schema\": 1,\n  \"algorithm\": \"zlang-rot64\",\n"
        "  \"source_hash\": \"%016llx\",\n  \"c_hash\": \"%016llx\",\n"
        "  \"owners\": [\n%s\n  ], \"releases\": [\n%s\n  ], \"summaries\": [\n%s\n  ],\n"
        "  \"specializations\": [\n%s\n  ],\n"
        "  \"cfg\": {\"nodes\": 1, \"edges\": 1, \"postdominators\": 1, \"exits\": 0}\n}\n",
        (unsigned long long)zlang_certificate_hash("", 0U),
        (unsigned long long)zlang_certificate_hash("", 0U), _certificate_k, _certificate_k,
        _certificate_k, _certificate_k);
    if (_written_k > 0 && (size_t)_written_k < sizeof(_document_k)) {
        (void)zlang_certificate_verify_buffers(_document_k, (size_t)_written_k, "", 0U, "", 0U,
                                               _message_k, sizeof(_message_k));
    }
    return 0;
}

/** @file
 * @brief Standalone lifecycle certificate verifier.
 */

#include "zlang/compiler/certificate.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static void usage(void) {
    (void)fprintf(stderr, "usage: zlang_verify --certificate FILE --source FILE --c FILE\n");
}

int main(int argc, char **argv) {
    const char *_certificate_k = NULL;
    const char *_source_k = NULL;
    const char *_c_k = NULL;
    for (int _index_k = 1; _index_k < argc; ++_index_k) {
        const char *const _argument_k = argv[_index_k];
        if (strcmp(_argument_k, "--certificate") == 0) {
            ++_index_k;
            if (_index_k >= argc) {
                usage();
                return 1;
            }
            _certificate_k = argv[_index_k];
        } else if (strcmp(_argument_k, "--source") == 0) {
            ++_index_k;
            if (_index_k >= argc) {
                usage();
                return 1;
            }
            _source_k = argv[_index_k];
        } else if (strcmp(_argument_k, "--c") == 0) {
            ++_index_k;
            if (_index_k >= argc) {
                usage();
                return 1;
            }
            _c_k = argv[_index_k];
        } else {
            usage();
            return 1;
        }
    }
    if (_certificate_k == NULL || _source_k == NULL || _c_k == NULL) {
        usage();
        return 1;
    }
    char _message_k[256];
    const bool _valid_k =
        zlang_certificate_verify(_certificate_k, _source_k, _c_k, _message_k, sizeof(_message_k));
    (void)fprintf(_valid_k ? stdout : stderr, "%s\n", _message_k);
    return _valid_k ? 0 : 2;
}

/** @file
 * @brief Command line driver that emits C or builds a native binary.
 */

#include "zlang/compiler/ast_dump.h"
#include "zlang/compiler/certificate.h"
#include "zlang/compiler/diagnostics.h"
#include "zlang/compiler/emitter.h"
#include "zlang/compiler/lifetime.h"
#include "zlang/compiler/optimizer.h"
#include "zlang/compiler/parser.h"
#include "zlang/compiler/planner.h"
#include "zlang/compiler/semantics.h"

#include "modules.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <direct.h>
#include <windows.h>
#define ZLANG_CLI_MKDIR(path) _mkdir(path)
#else
#include <sys/stat.h>
#include <unistd.h>
#define ZLANG_CLI_MKDIR(path) mkdir(path, 0777)
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif
#endif

#define ZLANG_CLI_SOURCE_CAPACITY 4194304U
#define ZLANG_CLI_OUTPUT_CAPACITY 16777216U
#define ZLANG_CLI_PATH_CAPACITY 4096U
#define ZLANG_CLI_COMMAND_CAPACITY 8192U
#define ZLANG_CLI_TOKEN_CAPACITY 16384U
#define ZLANG_CLI_COMMENT_CAPACITY 1024U
#define ZLANG_CLI_EXPRESSION_CAPACITY 8192U
#define ZLANG_CLI_STATEMENT_CAPACITY 4096U
#define ZLANG_CLI_PARAMETER_CAPACITY 512U
#define ZLANG_CLI_SYMBOL_CAPACITY 1024U
#define ZLANG_CLI_DIAGNOSTIC_CAPACITY 256U
#define ZLANG_CLI_PLAN_CAPACITY 2048U

#ifndef ZLANG_RUNTIME_INCLUDE_DIR
#define ZLANG_RUNTIME_INCLUDE_DIR "include"
#endif

#if defined(_WIN32)
#define ZLANG_EXECUTABLE_SUFFIX ".exe"
#else
#define ZLANG_EXECUTABLE_SUFFIX ""
#endif

static bool zlang_cli_path_join(const char *root, const char *name, char *output, size_t capacity);
static bool zlang_cli_dirname(const char *path, char *output, size_t capacity);
static bool zlang_cli_basename(const char *path, char *output, size_t capacity);
static bool zlang_cli_file_exists(const char *path);
static bool zlang_cli_self_path(const char *argv0, char *output, size_t capacity);
static bool zlang_cli_runtime_include_dir(const char *self_path, char *output, size_t capacity);

static void zlang_cli_usage(void) {
    (void)fprintf(stderr, "usage: zlang <source.zlang> [--emit-c] [--c-output PATH] "
                          "[--output PATH] [--certificate PATH] [--disable-comments] [--tto] "
                          "[--timing] [--dump] [--emit-ast] [--dump-lifetime[=json]]\n"
                          "       zlang check <source.zlang>\n"
                          "       zlang explain <ZLANGnnnn>\n"
                          "       zlang init [path]\n");
}

static size_t zlang_cli_stem_length(const char *path) {
    const char *const _slash_k = strrchr(path, '/');
    const char *const _backslash_k = strrchr(path, '\\');
    const char *_base_k = path;
    if (_slash_k != NULL && _base_k < _slash_k) {
        _base_k = _slash_k;
    }
    if (_backslash_k != NULL && _base_k < _backslash_k) {
        _base_k = _backslash_k;
    }
    const char *const _dot_k = strrchr(path, '.');
    if (_dot_k != NULL && _dot_k > _base_k) {
        return (size_t)(_dot_k - path);
    }
    return strlen(path);
}

static bool zlang_cli_copy(char *output, size_t capacity, const char *value);

static bool zlang_cli_append(char *buffer, size_t capacity, size_t *length, const char *text) {
    const size_t _text_k = strlen(text);
    if (*length + _text_k >= capacity) {
        return false;
    }
    memcpy(buffer + *length, text, _text_k);
    *length += _text_k;
    buffer[*length] = '\0';
    return true;
}

static bool zlang_cli_copy(char *output, size_t capacity, const char *value) {
    if (output == NULL || capacity == 0U || value == NULL || strlen(value) >= capacity) {
        return false;
    }
    memcpy(output, value, strlen(value) + 1U);
    return true;
}

static bool zlang_cli_make_output_path(const char *source_path, const char *suffix, char *buffer,
                                       size_t capacity) {
    const size_t _stem_k = zlang_cli_stem_length(source_path);
    const size_t _suffix_k = strlen(suffix);
    if (_stem_k + _suffix_k >= capacity) {
        return false;
    }
    memcpy(buffer, source_path, _stem_k);
    memcpy(buffer + _stem_k, suffix, _suffix_k);
    buffer[_stem_k + _suffix_k] = '\0';
    return true;
}

static bool zlang_cli_write_output(const char *path, const char *content) {
    FILE *const _stream_k = fopen(path, "wb");
    if (_stream_k == NULL) {
        (void)fprintf(stderr, "error: cannot open '%s' for writing\n", path);
        return false;
    }
    const bool _written_k = fputs(content, _stream_k) != EOF;
    const bool _closed_k = fclose(_stream_k) == 0;
    if (!_written_k || !_closed_k) {
        (void)fprintf(stderr, "error: cannot write '%s'\n", path);
        return false;
    }
    return true;
}

static bool zlang_cli_overwrite_file(const char *path, const char *content) {
    FILE *const _stream_k = fopen(path, "wb");
    if (_stream_k == NULL) {
        (void)fprintf(stderr, "error: cannot open '%s' for writing\n", path);
        return false;
    }
    const bool _written_k = fputs(content, _stream_k) != EOF;
    const bool _closed_k = fclose(_stream_k) == 0;
    if (!_written_k || !_closed_k) {
        (void)fprintf(stderr, "error: cannot write '%s'\n", path);
        return false;
    }
    return true;
}

static bool zlang_cli_report_diagnostics(const zlang_diagnostics_t *diagnostics,
                                         const char *source_path) {
    bool _reported_k = false;
    for (size_t _index = 0U; _index < diagnostics->count_; ++_index) {
        const zlang_diagnostic_t *const _item_k = &diagnostics->items_[_index];
        (void)fprintf(stderr, "%s:%u:%u: %s[ZLANG%04u]: %s\n", source_path, _item_k->line_,
                      _item_k->column_, _item_k->is_warning_ ? "warning" : "error",
                      (unsigned int)_item_k->code_,
                      _item_k->message_ != NULL ? _item_k->message_ : "diagnostic");
        if (!_item_k->is_warning_) {
            _reported_k = true;
        }
    }
    return _reported_k;
}

/* Every non-zero exit passes through here. A failure without a diagnostic is a compiler bug, so the
   driver reports one instead of returning an unexplained status. */
static int zlang_cli_fail(const zlang_diagnostics_t *diagnostics, const char *source_path,
                          const int reported_exit, const char *stage) {
    if (zlang_cli_report_diagnostics(diagnostics, source_path)) {
        return reported_exit;
    }
    (void)fprintf(stderr, "%s:0:0: error[ZLANG%04u]: internal compiler failure in %s\n",
                  source_path, (unsigned int)ZLANG_DIAGNOSTIC_INTERNAL_FAILURE, stage);
    return 5;
}

static bool zlang_cli_equals_ignore_case(const char *left, const char *right) {
    for (;; ++left, ++right) {
        unsigned char _left_k = (unsigned char)*left;
        unsigned char _right_k = (unsigned char)*right;
        if (_left_k >= (unsigned char)'A' && _left_k <= (unsigned char)'Z') {
            _left_k = (unsigned char)(_left_k - (unsigned char)'A' + (unsigned char)'a');
        }
        if (_right_k >= (unsigned char)'A' && _right_k <= (unsigned char)'Z') {
            _right_k = (unsigned char)(_right_k - (unsigned char)'A' + (unsigned char)'a');
        }
        if (_left_k != _right_k) {
            return false;
        }
        if (_left_k == '\0') {
            return true;
        }
    }
}

static const char *zlang_cli_base_name(const char *path) {
    const char *_base_k = path;
    for (const char *_cursor_k = path; *_cursor_k != '\0'; ++_cursor_k) {
        if (*_cursor_k == '/' || *_cursor_k == '\\') {
            _base_k = _cursor_k + 1;
        }
    }
    return _base_k;
}

static bool zlang_cli_compiler_uses_msvc_style(const char *compiler) {
    const char *const _style_k = getenv("ZLANG_CC_STYLE");
    if (_style_k != NULL && _style_k[0] != '\0') {
        return zlang_cli_equals_ignore_case(_style_k, "MSVC");
    }
    const char *const _base_k = zlang_cli_base_name(compiler);
    return zlang_cli_equals_ignore_case(_base_k, "cl") ||
           zlang_cli_equals_ignore_case(_base_k, "cl.exe") ||
           zlang_cli_equals_ignore_case(_base_k, "clang-cl") ||
           zlang_cli_equals_ignore_case(_base_k, "clang-cl.exe");
}

static bool zlang_cli_quote(const char *path, char *buffer, size_t capacity) {
    const size_t _length_k = strlen(path);
    if (strchr(path, '"') != NULL || _length_k + 3U > capacity) {
        return false;
    }
    buffer[0] = '"';
    memcpy(buffer + 1U, path, _length_k);
    buffer[_length_k + 1U] = '"';
    buffer[_length_k + 2U] = '\0';
    return true;
}

#if defined(_WIN32)
static int zlang_cli_run_compiler(char *command) {
    STARTUPINFOA _startup_info;
    PROCESS_INFORMATION _process_info;
    memset(&_startup_info, 0, sizeof(_startup_info));
    memset(&_process_info, 0, sizeof(_process_info));
    _startup_info.cb = (DWORD)sizeof(_startup_info);
    if (!CreateProcessA(NULL, command, NULL, NULL, FALSE, 0U, NULL, NULL, &_startup_info,
                        &_process_info)) {
        (void)fprintf(stderr, "error: cannot start C compiler (%lu)\n",
                      (unsigned long)GetLastError());
        return -1;
    }
    if (WaitForSingleObject(_process_info.hProcess, INFINITE) != WAIT_OBJECT_0) {
        (void)CloseHandle(_process_info.hThread);
        (void)CloseHandle(_process_info.hProcess);
        (void)fprintf(stderr, "error: cannot wait for C compiler (%lu)\n",
                      (unsigned long)GetLastError());
        return -1;
    }
    DWORD _exit_code_k = 0U;
    const bool _exit_read_k = GetExitCodeProcess(_process_info.hProcess, &_exit_code_k) != FALSE;
    (void)CloseHandle(_process_info.hThread);
    (void)CloseHandle(_process_info.hProcess);
    if (!_exit_read_k) {
        (void)fprintf(stderr, "error: cannot read C compiler status (%lu)\n",
                      (unsigned long)GetLastError());
        return -1;
    }
    return _exit_code_k == 0U ? 0 : 1;
}
#else
// cppcheck-suppress constParameterPointer
static int zlang_cli_run_compiler(char *command) { return system(command); }
#endif

static bool zlang_cli_add_unique(char seen[16][ZLANG_MODULE_PATH_CAPACITY], size_t *count,
                                 const char *value) {
    if (value == NULL || *count >= 16U || strlen(value) + 1U > ZLANG_MODULE_PATH_CAPACITY) {
        return false;
    }
    for (size_t _index = 0U; _index < *count; ++_index) {
        if (strcmp(seen[_index], value) == 0) {
            return true;
        }
    }
    memcpy(seen[*count], value, strlen(value) + 1U);
    ++*count;
    return true;
}

static bool zlang_cli_add_native_flags(char *command, size_t capacity, size_t *length,
                                       const zlang_modules_t *modules, bool msvc) {
    char _path_k[ZLANG_CLI_PATH_CAPACITY];
    char _quoted_k[ZLANG_CLI_PATH_CAPACITY + 2U];
    char _seen_includes[16][ZLANG_MODULE_PATH_CAPACITY];
    char _seen_sources[16][ZLANG_MODULE_PATH_CAPACITY];
    char _seen_libraries[16][ZLANG_MODULE_PATH_CAPACITY];
    char _seen_flags[16][ZLANG_MODULE_PATH_CAPACITY];
    size_t _include_count_k = 0U;
    size_t _source_count_k = 0U;
    size_t _library_count_k = 0U;
    size_t _flag_count_k = 0U;
    memset(_seen_includes, 0, sizeof(_seen_includes));
    memset(_seen_sources, 0, sizeof(_seen_sources));
    memset(_seen_libraries, 0, sizeof(_seen_libraries));
    memset(_seen_flags, 0, sizeof(_seen_flags));
    for (size_t _include = 0U; _include < modules->include_dir_count_; ++_include) {
        if (!zlang_modules_compiler_include_dir(modules, _include, _path_k, sizeof(_path_k)) ||
            (_path_k[0] == '\0' && snprintf(_path_k, sizeof(_path_k), ".") < 0) ||
            !zlang_cli_add_unique(_seen_includes, &_include_count_k, _path_k) ||
            !zlang_cli_quote(_path_k, _quoted_k, sizeof(_quoted_k)) ||
            !zlang_cli_append(command, capacity, length, msvc ? " /I " : " -I ") ||
            !zlang_cli_append(command, capacity, length, _quoted_k)) {
            return false;
        }
    }
    for (size_t _source = 0U; _source < modules->source_count_; ++_source) {
        if (!zlang_modules_compiler_source(modules, _source, _path_k, sizeof(_path_k)) ||
            !zlang_cli_add_unique(_seen_sources, &_source_count_k, _path_k) ||
            !zlang_cli_quote(_path_k, _quoted_k, sizeof(_quoted_k)) ||
            !zlang_cli_append(command, capacity, length, " ") ||
            !zlang_cli_append(command, capacity, length, _quoted_k)) {
            return false;
        }
    }
    for (size_t _library = 0U; _library < modules->library_count_; ++_library) {
        if (!zlang_modules_compiler_library(modules, _library, _path_k, sizeof(_path_k)) ||
            !zlang_cli_add_unique(_seen_libraries, &_library_count_k, _path_k) ||
            !zlang_cli_append(command, capacity, length, msvc ? " " : " -l") ||
            !zlang_cli_append(command, capacity, length, _path_k)) {
            return false;
        }
    }
    for (size_t _flag = 0U; _flag < modules->link_flag_count_; ++_flag) {
        if (!zlang_modules_compiler_link_flag(modules, _flag, _path_k, sizeof(_path_k)) ||
            !zlang_cli_add_unique(_seen_flags, &_flag_count_k, _path_k) ||
            !zlang_cli_append(command, capacity, length, " ") ||
            !zlang_cli_append(command, capacity, length, _path_k)) {
            return false;
        }
    }
    for (size_t _native = 0U; _native < zlang_modules_native_count(modules); ++_native) {
        const zlang_native_t *const _entry_k = zlang_modules_native_at(modules, _native);
        if (_entry_k == NULL || !_entry_k->used_) {
            continue;
        }
        for (size_t _include = 0U; _include < _entry_k->include_dir_count_; ++_include) {
            if (!zlang_modules_native_include_dir(modules, _entry_k, _include, _path_k,
                                                  sizeof(_path_k)) ||
                (_path_k[0] == '\0' && snprintf(_path_k, sizeof(_path_k), ".") < 0) ||
                !zlang_cli_add_unique(_seen_includes, &_include_count_k, _path_k) ||
                !zlang_cli_quote(_path_k, _quoted_k, sizeof(_quoted_k)) ||
                !zlang_cli_append(command, capacity, length, msvc ? " /I " : " -I ") ||
                !zlang_cli_append(command, capacity, length, _quoted_k)) {
                return false;
            }
        }
        for (size_t _source = 0U; _source < _entry_k->source_count_; ++_source) {
            if (!zlang_modules_native_source(modules, _entry_k, _source, _path_k,
                                             sizeof(_path_k)) ||
                !zlang_cli_add_unique(_seen_sources, &_source_count_k, _path_k) ||
                !zlang_cli_quote(_path_k, _quoted_k, sizeof(_quoted_k)) ||
                !zlang_cli_append(command, capacity, length, " ") ||
                !zlang_cli_append(command, capacity, length, _quoted_k)) {
                return false;
            }
        }
        if (_entry_k->bridge_output_[0] != '\0') {
            if (!zlang_modules_native_bridge_output(modules, _entry_k, _path_k, sizeof(_path_k)) ||
                !zlang_cli_add_unique(_seen_sources, &_source_count_k, _path_k) ||
                !zlang_cli_quote(_path_k, _quoted_k, sizeof(_quoted_k)) ||
                !zlang_cli_append(command, capacity, length, " ") ||
                !zlang_cli_append(command, capacity, length, _quoted_k)) {
                return false;
            }
        }
        for (size_t _library = 0U; _library < _entry_k->library_count_; ++_library) {
            if (!zlang_modules_native_library(_entry_k, _library, _path_k, sizeof(_path_k)) ||
                !zlang_cli_add_unique(_seen_libraries, &_library_count_k, _path_k) ||
                !zlang_cli_append(command, capacity, length, msvc ? " " : " -l") ||
                !zlang_cli_append(command, capacity, length, _path_k)) {
                return false;
            }
        }
        for (size_t _flag = 0U; _flag < _entry_k->link_flag_count_; ++_flag) {
            if (!zlang_modules_native_link_flag(_entry_k, _flag, _path_k, sizeof(_path_k)) ||
                !zlang_cli_add_unique(_seen_flags, &_flag_count_k, _path_k) ||
                !zlang_cli_append(command, capacity, length, " ") ||
                !zlang_cli_append(command, capacity, length, _path_k)) {
                return false;
            }
        }
    }
    return true;
}

static bool zlang_cli_compile_c(const char *c_path, const char *executable_path,
                                const char *self_path, const zlang_modules_t *modules) {
    const char *_compiler_k = getenv("ZLANG_CC");
    if (_compiler_k == NULL || _compiler_k[0] == '\0') {
#if defined(_WIN32)
        _compiler_k = "cl";
#else
        _compiler_k = "cc";
#endif
    }
    char _compiler_arg[ZLANG_CLI_PATH_CAPACITY];
    char _c_arg[ZLANG_CLI_PATH_CAPACITY];
    char _executable_arg[ZLANG_CLI_PATH_CAPACITY];
    char _command[ZLANG_CLI_COMMAND_CAPACITY];
    if (!zlang_cli_quote(_compiler_k, _compiler_arg, sizeof(_compiler_arg)) ||
        !zlang_cli_quote(c_path, _c_arg, sizeof(_c_arg)) ||
        !zlang_cli_quote(executable_path, _executable_arg, sizeof(_executable_arg))) {
        (void)fprintf(stderr, "error: a path contains an unsupported character\n");
        return false;
    }
    size_t _command_length_k = 0U;
    _command[0] = '\0';
    const bool _msvc_k = zlang_cli_compiler_uses_msvc_style(_compiler_k);
    char _native_include_k[ZLANG_CLI_PATH_CAPACITY];
    char _native_quoted_k[ZLANG_CLI_PATH_CAPACITY + 2U];
    char _project_runtime_k[ZLANG_CLI_PATH_CAPACITY];
    char _runtime_include_k[ZLANG_CLI_PATH_CAPACITY];
    if (!zlang_cli_path_join(modules->root_, "native", _native_include_k,
                             sizeof(_native_include_k)) ||
        !zlang_cli_quote(_native_include_k, _native_quoted_k, sizeof(_native_quoted_k)) ||
        !zlang_cli_path_join(modules->root_, "build/include", _project_runtime_k,
                             sizeof(_project_runtime_k))) {
        return false;
    }
    char _runtime_k[ZLANG_CLI_PATH_CAPACITY];
    char _runtime_probe_k[ZLANG_CLI_PATH_CAPACITY];
    if (zlang_cli_path_join(_project_runtime_k, "zlang/runtime/runtime.h", _runtime_probe_k,
                            sizeof(_runtime_probe_k)) &&
        zlang_cli_file_exists(_runtime_probe_k)) {
        if (!zlang_cli_copy(_runtime_k, sizeof(_runtime_k), _project_runtime_k)) {
            return false;
        }
    } else if (!zlang_cli_runtime_include_dir(self_path, _runtime_k, sizeof(_runtime_k))) {
        return false;
    }
    if (!zlang_cli_quote(_runtime_k, _runtime_include_k, sizeof(_runtime_include_k))) {
        return false;
    }
    bool _built_k = zlang_cli_append(_command, sizeof(_command), &_command_length_k, _compiler_arg);
    if (_msvc_k) {
        _built_k =
            _built_k &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k, " /nologo /I \"") &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k, _runtime_include_k) &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k, "\" /I ") &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k, _native_quoted_k) &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k, " /Fe") &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k, _executable_arg) &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k, " ") &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k, _c_arg);
    } else {
        _built_k =
            _built_k &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k,
                             " -std=c11 -O2 -I \"") &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k, _runtime_include_k) &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k, "\" -I ") &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k, _native_quoted_k) &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k, " ") &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k, _c_arg) &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k, " -o ") &&
            zlang_cli_append(_command, sizeof(_command), &_command_length_k, _executable_arg);
    }
    if (!_msvc_k) {
        FILE *const _source_k = fopen(c_path, "rb");
        bool _uses_threads_k = false;
        if (_source_k != NULL) {
            char _line_k[512];
            while (fgets(_line_k, sizeof(_line_k), _source_k) != NULL) {
                if (strstr(_line_k, "zlang_thread_") != NULL ||
                    strstr(_line_k, "zlang_executor_") != NULL ||
                    strstr(_line_k, "zlang_strand_") != NULL ||
                    strstr(_line_k, "zlang_timer_") != NULL ||
                    strstr(_line_k, "zlang_work_guard_") != NULL ||
                    strstr(_line_k, "zlang_async_") != NULL) {
                    _uses_threads_k = true;
                    break;
                }
            }
            (void)fclose(_source_k);
        }
        if (_uses_threads_k) {
            _built_k = _built_k && zlang_cli_append(_command, sizeof(_command), &_command_length_k,
                                                    " -pthread");
        }
    }
    if (!_built_k || !zlang_cli_add_native_flags(_command, sizeof(_command), &_command_length_k,
                                                 modules, _msvc_k)) {
        (void)fprintf(stderr, "error: compile command is too long\n");
        return false;
    }
    const int _status_k = zlang_cli_run_compiler(_command);
    if (_status_k != 0) {
        (void)fprintf(stderr, "error: C compiler failed with status %d\n", _status_k);
        return false;
    }
    return true;
}

static bool zlang_cli_path_join(const char *root, const char *name, char *output, size_t capacity) {
    /* Documented behavior: relative paths resolve from the project root, absolute paths do not. */
    const bool _absolute_k =
        name[0] == '/' || name[0] == '\\' ||
        (name[0] != '\0' && name[1] == ':' && (name[2] == '/' || name[2] == '\\'));
    if (_absolute_k) {
        return zlang_cli_append(output, capacity, &(size_t){0U}, name);
    }
    const size_t _root_k = strlen(root);
    const bool _separator_k =
        _root_k > 0U && root[_root_k - 1U] != '/' && root[_root_k - 1U] != '\\';
    size_t _length_k = 0U;
    output[0] = '\0';
    return zlang_cli_append(output, capacity, &_length_k, root) &&
           (!_separator_k || zlang_cli_append(output, capacity, &_length_k, "/")) &&
           zlang_cli_append(output, capacity, &_length_k, name);
}

static bool zlang_cli_dirname(const char *path, char *output, size_t capacity) {
    const char *const _slash_k = strrchr(path, '/');
    const char *const _backslash_k = strrchr(path, '\\');
    const char *const _last_k = _slash_k > _backslash_k ? _slash_k : _backslash_k;
    if (_last_k == NULL) {
        return zlang_cli_append(output, capacity, &(size_t){0U}, ".");
    }
    if (_last_k == path) {
        return zlang_cli_append(output, capacity, &(size_t){0U}, "/");
    }
    const size_t _length_k = (size_t)(_last_k - path);
    if (_length_k >= capacity) {
        return false;
    }
    memcpy(output, path, _length_k);
    output[_length_k] = '\0';
    return true;
}

static bool zlang_cli_basename(const char *path, char *output, size_t capacity) {
    const char *const _slash_k = strrchr(path, '/');
    const char *const _backslash_k = strrchr(path, '\\');
    const char *const _last_k = _slash_k > _backslash_k ? _slash_k : _backslash_k;
    const char *const _name_k = _last_k == NULL ? path : _last_k + 1U;
    const size_t _length_k = strlen(_name_k);
    if (_length_k >= capacity) {
        return false;
    }
    memcpy(output, _name_k, _length_k + 1U);
    return true;
}

static void zlang_cli_ensure_dir(const char *path) {
    char _prefix_k[ZLANG_CLI_PATH_CAPACITY];
    const size_t _length_k = strlen(path);
    if (_length_k == 0U || _length_k >= sizeof(_prefix_k)) {
        return;
    }
    for (size_t _index = 0U; _index < _length_k; ++_index) {
        if (path[_index] != '/' && path[_index] != '\\') {
            continue;
        }
        if (_index == 0U) {
            continue;
        }
        memcpy(_prefix_k, path, _index);
        _prefix_k[_index] = '\0';
        (void)ZLANG_CLI_MKDIR(_prefix_k);
    }
    (void)ZLANG_CLI_MKDIR(path);
}

static bool zlang_cli_file_exists(const char *path) {
    FILE *const _file_k = fopen(path, "rb");
    if (_file_k == NULL) {
        return false;
    }
    (void)fclose(_file_k);
    return true;
}

static bool zlang_cli_self_path(const char *argv0, char *output, size_t capacity) {
    (void)argv0;
    if (output == NULL || capacity == 0U) {
        return false;
    }
    output[0] = '\0';
#if defined(_WIN32)
    const DWORD _length_k = GetModuleFileNameA(NULL, output, (DWORD)capacity);
    return _length_k > 0U && _length_k < capacity;
#elif defined(__APPLE__)
    uint32_t _length_k = (uint32_t)capacity;
    return _NSGetExecutablePath(output, &_length_k) == 0;
#elif defined(__linux__)
    FILE *const _stream_k = fopen("/proc/self/cmdline", "rb");
    if (_stream_k == NULL) {
        return false;
    }
    char _command_k[ZLANG_CLI_PATH_CAPACITY];
    const size_t _length_k = fread(_command_k, 1U, sizeof(_command_k) - 1U, _stream_k);
    (void)fclose(_stream_k);
    if (_length_k == 0U || _length_k >= sizeof(_command_k) || _command_k[0] == '\0') {
        return false;
    }
    const size_t _argument_k = strlen(_command_k) + 1U;
    if (_argument_k >= _length_k || strlen(_command_k + _argument_k) >= capacity) {
        return false;
    }
    return zlang_cli_copy(output, capacity, _command_k + _argument_k);
#else
    if (argv0 == NULL || argv0[0] == '\0' || strchr(argv0, '/') == NULL) {
        return false;
    }
    const size_t _length_k = strlen(argv0);
    if (_length_k >= capacity) {
        return false;
    }
    memcpy(output, argv0, _length_k + 1U);
    return true;
#endif
}

static bool zlang_cli_runtime_include_dir(const char *self_path, char *output, size_t capacity) {
    const char *const _env_k = getenv("ZLANG_INCLUDE_DIR");
    if (_env_k != NULL && _env_k[0] != '\0') {
        return zlang_cli_copy(output, capacity, _env_k);
    }
    char _executable_k[ZLANG_CLI_PATH_CAPACITY];
    char _bin_dir_k[ZLANG_CLI_PATH_CAPACITY];
    char _prefix_k[ZLANG_CLI_PATH_CAPACITY];
    char _candidate_k[ZLANG_CLI_PATH_CAPACITY];
    char _probe_k[ZLANG_CLI_PATH_CAPACITY];
    if (self_path != NULL && zlang_cli_self_path(self_path, _executable_k, sizeof(_executable_k)) &&
        zlang_cli_dirname(_executable_k, _bin_dir_k, sizeof(_bin_dir_k)) &&
        zlang_cli_dirname(_bin_dir_k, _prefix_k, sizeof(_prefix_k)) &&
        zlang_cli_path_join(_prefix_k, "include", _candidate_k, sizeof(_candidate_k)) &&
        zlang_cli_path_join(_candidate_k, "zlang/runtime/runtime.h", _probe_k, sizeof(_probe_k)) &&
        zlang_cli_file_exists(_probe_k)) {
        return zlang_cli_copy(output, capacity, _candidate_k);
    }
    return zlang_cli_copy(output, capacity, ZLANG_RUNTIME_INCLUDE_DIR);
}

static void zlang_cli_remove_file(const char *path) {
    if (zlang_cli_file_exists(path)) {
        (void)remove(path);
    }
}

static bool zlang_cli_write_file(const char *path, const char *content) {
    if (zlang_cli_file_exists(path)) {
        return true;
    }
    FILE *const _file_k = fopen(path, "wb");
    if (_file_k == NULL) {
        return false;
    }
    const bool _written_k = fputs(content, _file_k) != EOF;
    const bool _closed_k = fclose(_file_k) == 0;
    return _written_k && _closed_k;
}

static const char *zlang_cli_c_type(const zlang_program_t *program, const char *type_name) {
    if (type_name == NULL) {
        return NULL;
    }
    if (strcmp(type_name, "void") == 0) {
        return "void";
    }
    if (strcmp(type_name, "boolean") == 0) {
        return "bool";
    }
    if (strcmp(type_name, "int32") == 0) {
        return "int32_t";
    }
    if (strcmp(type_name, "uint32") == 0) {
        return "uint32_t";
    }
    if (strcmp(type_name, "int64") == 0) {
        return "int64_t";
    }
    if (strcmp(type_name, "uint64") == 0) {
        return "uint64_t";
    }
    if (strcmp(type_name, "float") == 0) {
        return "float";
    }
    if (strcmp(type_name, "double") == 0) {
        return "double";
    }
    if (strcmp(type_name, "string") == 0) {
        return "zlang_string_t";
    }
    if (program != NULL) {
        for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
            const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
            const bool _user_type_k = _statement_k->kind_ == zlang_statement_struct_ ||
                                      _statement_k->kind_ == zlang_statement_enum_ ||
                                      _statement_k->kind_ == zlang_statement_variant_;
            if (_user_type_k && _statement_k->name_ != NULL &&
                strcmp(_statement_k->name_, type_name) == 0) {
                return type_name;
            }
        }
    }
    return NULL;
}

static bool zlang_cli_bridge_prototype(const zlang_program_t *program,
                                       const zlang_ast_statement_t *statement, char *output,
                                       size_t capacity) {
    const char *const _return_k = zlang_cli_c_type(program, statement->type_name_);
    if (_return_k == NULL) {
        return false;
    }
    size_t _length_k = 0U;
    output[0] = '\0';
    if (!zlang_cli_append(output, capacity, &_length_k, _return_k) ||
        !zlang_cli_append(output, capacity, &_length_k,
                          statement->result_category_ == zlang_result_category_reference_ ? " *"
                                                                                          : " ") ||
        !zlang_cli_append(output, capacity, &_length_k,
                          statement->export_name_ != NULL ? statement->export_name_
                                                          : statement->name_) ||
        !zlang_cli_append(output, capacity, &_length_k, "(")) {
        return false;
    }
    if (statement->parameter_count_ == 0U &&
        !zlang_cli_append(output, capacity, &_length_k, "void")) {
        return false;
    }
    for (size_t _index = 0U; _index < statement->parameter_count_; ++_index) {
        const zlang_parameter_t *const _parameter_k =
            &program->parameters_[statement->parameter_start_ + _index];
        const char *const _type_k = zlang_cli_c_type(program, _parameter_k->type_name_);
        if (_type_k == NULL) {
            return false;
        }
        if (_index > 0U && !zlang_cli_append(output, capacity, &_length_k, ", ")) {
            return false;
        }
        if (!zlang_cli_append(output, capacity, &_length_k, _type_k) ||
            (_parameter_k->is_reference_ &&
             !zlang_cli_append(output, capacity, &_length_k, " *")) ||
            !zlang_cli_append(output, capacity, &_length_k, " ") ||
            !zlang_cli_append(output, capacity, &_length_k, _parameter_k->name_)) {
            return false;
        }
    }
    return zlang_cli_append(output, capacity, &_length_k, ");\n");
}

static bool zlang_cli_bridge_types(const zlang_program_t *program, char *content, size_t capacity,
                                   size_t *length) {
    for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
        const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
        if (_statement_k->kind_ != zlang_statement_struct_ || _statement_k->name_ == NULL) {
            continue;
        }
        if (!zlang_cli_append(content, capacity, length, "typedef struct ") ||
            !zlang_cli_append(content, capacity, length, _statement_k->name_) ||
            !zlang_cli_append(content, capacity, length, " {\n")) {
            return false;
        }
        const size_t _end_k = _statement_k->body_start_ + _statement_k->body_count_;
        for (size_t _field = _statement_k->body_start_;
             _field < _end_k && _field < program->statement_count_; ++_field) {
            const zlang_ast_statement_t *const _field_k = &program->statements_[_field];
            if ((_field_k->kind_ != zlang_statement_declaration_ &&
                 _field_k->kind_ != zlang_statement_array_declaration_) ||
                _field_k->name_ == NULL) {
                continue;
            }
            const char *const _type_k = zlang_cli_c_type(program, _field_k->type_name_);
            if (_type_k == NULL || !zlang_cli_append(content, capacity, length, "    ") ||
                !zlang_cli_append(content, capacity, length, _type_k) ||
                !zlang_cli_append(content, capacity, length, " ") ||
                !zlang_cli_append(content, capacity, length, _field_k->name_)) {
                return false;
            }
            if (_field_k->kind_ == zlang_statement_array_declaration_) {
                char _extent_k[32];
                (void)snprintf(_extent_k, sizeof(_extent_k), "%u",
                               (unsigned int)_field_k->capacity_);
                if (!zlang_cli_append(content, capacity, length, "[") ||
                    !zlang_cli_append(content, capacity, length, _extent_k) ||
                    !zlang_cli_append(content, capacity, length, "]")) {
                    return false;
                }
            }
            if (!zlang_cli_append(content, capacity, length, ";\n")) {
                return false;
            }
        }
        if (!zlang_cli_append(content, capacity, length, "} ") ||
            !zlang_cli_append(content, capacity, length, _statement_k->name_) ||
            !zlang_cli_append(content, capacity, length, ";\n\n")) {
            return false;
        }
    }
    return true;
}

static bool zlang_cli_bind_native_exports(const zlang_modules_t *modules,
                                          zlang_program_t *program) {
    for (size_t _statement = 0U; _statement < program->statement_count_; ++_statement) {
        zlang_ast_statement_t *const _statement_k = &program->statements_[_statement];
        if (_statement_k->kind_ != zlang_statement_function_ || !_statement_k->is_extern_ ||
            _statement_k->name_ == NULL) {
            continue;
        }
        for (size_t _native = 0U; _native < zlang_modules_native_count(modules); ++_native) {
            const zlang_native_t *const _native_k = zlang_modules_native_at(modules, _native);
            if (_native_k == NULL) {
                continue;
            }
            for (size_t _export = 0U; _export < _native_k->export_count_; ++_export) {
                if (strcmp(_native_k->export_canonicals_[_export], _statement_k->name_) != 0) {
                    continue;
                }
                const char *_header_k = _native_k->bridge_header_[0] != '\0'
                                            ? _native_k->bridge_header_
                                            : _native_k->header_;
                if (_header_k[0] == '.' && _header_k[1] == '/') {
                    _header_k += 2U;
                }
                _statement_k->header_name_ = _header_k;
                _statement_k->export_name_ = _native_k->export_names_[_export];
                break;
            }
        }
    }
    return true;
}

static bool zlang_cli_bridge_move_prototypes(const zlang_program_t *program,
                                             const zlang_ast_statement_t *statement, char *output,
                                             size_t capacity, size_t *length) {
    if (statement->export_name_ == NULL || statement->parameter_count_ == 0U ||
        statement->parameter_count_ > 8U) {
        return true;
    }
    const char *const _return_k = zlang_cli_c_type(program, statement->type_name_);
    if (_return_k == NULL) {
        return false;
    }
    const uint32_t _variant_count_k = (uint32_t)1U << (uint32_t)statement->parameter_count_;
    for (uint32_t _mask = 1U; _mask < _variant_count_k; ++_mask) {
        char _suffix_k[16];
        const int _written_k = snprintf(_suffix_k, sizeof(_suffix_k), "%u", (unsigned int)_mask);
        if (_written_k < 0 || (size_t)_written_k >= sizeof(_suffix_k) ||
            !zlang_cli_append(output, capacity, length, _return_k) ||
            !zlang_cli_append(output, capacity, length, " ") ||
            !zlang_cli_append(output, capacity, length, statement->export_name_) ||
            !zlang_cli_append(output, capacity, length, "_m") ||
            !zlang_cli_append(output, capacity, length, _suffix_k) ||
            !zlang_cli_append(output, capacity, length, "(")) {
            return false;
        }
        for (size_t _argument = 0U; _argument < statement->parameter_count_; ++_argument) {
            const zlang_parameter_t *const _parameter_k =
                &program->parameters_[statement->parameter_start_ + _argument];
            const char *const _type_k = zlang_cli_c_type(program, _parameter_k->type_name_);
            if (_type_k == NULL ||
                (_argument > 0U && !zlang_cli_append(output, capacity, length, ", ")) ||
                !zlang_cli_append(output, capacity, length, _type_k) ||
                ((_mask & ((uint32_t)1U << (uint32_t)_argument)) != 0U &&
                 !zlang_cli_append(output, capacity, length, " *"))) {
                return false;
            }
        }
        if (!zlang_cli_append(output, capacity, length, ");\n")) {
            return false;
        }
    }
    return true;
}

static bool zlang_cli_write_bridges(const zlang_modules_t *modules,
                                    const zlang_program_t *program) {
    for (size_t _native = 0U; _native < zlang_modules_native_count(modules); ++_native) {
        const zlang_native_t *const _entry_k = zlang_modules_native_at(modules, _native);
        if (_entry_k == NULL || !_entry_k->used_ || _entry_k->bridge_header_[0] == '\0' ||
            _entry_k->bridge_output_[0] == '\0') {
            continue;
        }
        char _header_k[ZLANG_CLI_PATH_CAPACITY];
        char _output_k[ZLANG_CLI_PATH_CAPACITY];
        char _header_text_k[ZLANG_MODULE_PATH_CAPACITY];
        char _header_name_k[ZLANG_MODULE_PATH_CAPACITY];
        if (!zlang_modules_native_bridge_header(modules, _entry_k, _header_k, sizeof(_header_k)) ||
            !zlang_modules_native_bridge_output(modules, _entry_k, _output_k, sizeof(_output_k)) ||
            !zlang_modules_native_bridge_header_text(_entry_k, _header_text_k,
                                                     sizeof(_header_text_k)) ||
            !zlang_cli_basename(_header_k, _header_name_k, sizeof(_header_name_k))) {
            return false;
        }
        char _bridge_dir_k[ZLANG_CLI_PATH_CAPACITY];
        char _header_dir_k[ZLANG_CLI_PATH_CAPACITY];
        if (!zlang_cli_dirname(_header_k, _header_dir_k, sizeof(_header_dir_k)) ||
            // NOLINTNEXTLINE(readability-suspicious-call-argument)
            !zlang_cli_dirname(_output_k, _bridge_dir_k, sizeof(_bridge_dir_k)) ||
            _bridge_dir_k[0] == '\0') {
            return false;
        }
        zlang_cli_ensure_dir(_header_dir_k);
        zlang_cli_ensure_dir(_bridge_dir_k);
        char _content_k[65536U];
        char _source_k[4096U];
        size_t _length_k = 0U;
        size_t _source_length_k = 0U;
        char _guard_k[ZLANG_MODULE_NAME_CAPACITY];
        size_t _guard_length_k = 0U;
        _content_k[0] = '\0';
        _source_k[0] = '\0';
        for (size_t _index = 0U; _index < strlen(_entry_k->alias_); ++_index) {
            const unsigned char _character_k = (unsigned char)_entry_k->alias_[_index];
            const unsigned char _upper_k =
                _character_k >= (unsigned char)'a' && _character_k <= (unsigned char)'z'
                    ? _character_k - (unsigned char)'a' + (unsigned char)'A'
                    : _character_k;
            _guard_k[_guard_length_k++] = (char)_upper_k;
        }
        _guard_k[_guard_length_k] = '\0';
        if (!zlang_cli_append(_content_k, sizeof(_content_k), &_length_k,
                              "/* Generated Zlang bridge declarations. */\n"
                              "#include <stdbool.h>\n"
                              "#include <stdint.h>\n"
                              "#include <zlang/runtime/runtime.h>\n\n"
                              "#ifndef ZLANG_BRIDGE_") ||
            !zlang_cli_append(_content_k, sizeof(_content_k), &_length_k, _guard_k) ||
            !zlang_cli_append(_content_k, sizeof(_content_k), &_length_k,
                              "_H\n#define ZLANG_BRIDGE_") ||
            !zlang_cli_append(_content_k, sizeof(_content_k), &_length_k, _guard_k) ||
            !zlang_cli_append(_content_k, sizeof(_content_k), &_length_k,
                              "_H\n\n#ifndef ZLANG_BRIDGE_SCAFFOLDING_DISABLED\n")) {
            return false;
        }
        if (!zlang_cli_bridge_types(program, _content_k, sizeof(_content_k), &_length_k) ||
            !zlang_cli_append(_content_k, sizeof(_content_k), &_length_k, "#endif\n\n")) {
            return false;
        }
        if (!zlang_cli_append(_source_k, sizeof(_source_k), &_source_length_k,
                              "/* Generated Zlang bridge. Implement these declarations in "
                              "configured native sources. */\n#include \"") ||
            !zlang_cli_append(_source_k, sizeof(_source_k), &_source_length_k, _header_name_k) ||
            !zlang_cli_append(_source_k, sizeof(_source_k), &_source_length_k, "\"\n")) {
            return false;
        }
        for (size_t _index = 0U; _index < program->statement_count_; ++_index) {
            const zlang_ast_statement_t *const _statement_k = &program->statements_[_index];
            if (_statement_k->kind_ != zlang_statement_function_ || !_statement_k->is_extern_ ||
                _statement_k->export_name_ == NULL) {
                continue;
            }
            bool _exported_k = false;
            for (size_t _export = 0U; _export < _entry_k->export_count_; ++_export) {
                if (strcmp(_entry_k->export_names_[_export], _statement_k->export_name_) == 0) {
                    _exported_k = true;
                    break;
                }
            }
            if (!_exported_k) {
                continue;
            }
            char _prototype_k[ZLANG_CLI_PATH_CAPACITY];
            if (!zlang_cli_bridge_prototype(program, _statement_k, _prototype_k,
                                            sizeof(_prototype_k)) ||
                !zlang_cli_append(_content_k, sizeof(_content_k), &_length_k, _prototype_k) ||
                !zlang_cli_bridge_move_prototypes(program, _statement_k, _content_k,
                                                  sizeof(_content_k), &_length_k)) {
                return false;
            }
        }
        if (!zlang_cli_append(_content_k, sizeof(_content_k), &_length_k, "\n")) {
            return false;
        }
        for (size_t _index = 0U; _index < _entry_k->export_count_; ++_index) {
            if (_entry_k->export_names_[_index][0] == '\0') {
                continue;
            }
            char _release_k[ZLANG_MODULE_NAME_CAPACITY * 2U];
            const int _written_k =
                snprintf(_release_k, sizeof(_release_k), "void zlang_%s_release(void *handle);\n",
                         _entry_k->alias_);
            if (_written_k < 0 || (size_t)_written_k >= sizeof(_release_k) ||
                !zlang_cli_append(_content_k, sizeof(_content_k), &_length_k, _release_k)) {
                return false;
            }
            break;
        }
        if (!zlang_cli_append(_content_k, sizeof(_content_k), &_length_k, "#endif\n") ||
            !zlang_cli_overwrite_file(_header_k, _content_k)) {
            return false;
        }
        FILE *const _existing_k = fopen(_output_k, "rb");
        if (_existing_k != NULL) {
            (void)fclose(_existing_k);
        } else if (!zlang_cli_overwrite_file(_output_k, _source_k)) {
            return false;
        }
    }
    return true;
}

static bool zlang_cli_read_source(const char *path, char *buffer, size_t capacity) {
    FILE *const _stream_k = fopen(path, "rb");
    if (_stream_k == NULL || buffer == NULL || capacity == 0U) {
        return false;
    }
    const size_t _length_k = fread(buffer, 1U, capacity - 1U, _stream_k);
    const bool _failed_k = ferror(_stream_k) != 0 || _length_k >= capacity - 1U;
    (void)fclose(_stream_k);
    if (_failed_k) {
        return false;
    }
    buffer[_length_k] = '\0';
    return true;
}

static bool zlang_cli_copy_file(const char *source, const char *destination) {
    FILE *const _input_k = fopen(source, "rb");
    if (_input_k == NULL) {
        return false;
    }
    char _buffer_k[65536];
    const size_t _length_k = fread(_buffer_k, 1U, sizeof(_buffer_k) - 1U, _input_k);
    const bool _failed_k = ferror(_input_k) != 0;
    (void)fclose(_input_k);
    if (_failed_k) {
        return false;
    }
    _buffer_k[_length_k] = '\0';
    return zlang_cli_write_output(destination, _buffer_k);
}

static bool zlang_cli_embed_runtime(const char *root, const char *source_root) {
    static const char *const headers_k[] = {"detail/inline.h",
                                            "runtime/context.h",
                                            "runtime/contract.h",
                                            "runtime/runtime.h",
                                            "standard/concurrent/concurrent.h",
                                            "standard/io/io.h",
                                            "standard/io/stream.h",
                                            "standard/math/math.h",
                                            "standard/program/options.h",
                                            "standard/random/generate_float32.h",
                                            "standard/random/generate_float64.h",
                                            "standard/random/generate_int32.h",
                                            "standard/random/generate_int64.h",
                                            "standard/random/generate_uint32.h",
                                            "standard/random/generate_uint64.h",
                                            "standard/random/state.h",
                                            "standard/result/result.h",
                                            "standard/status/status.h",
                                            "standard/strings/strings.h",
                                            "zlang.h"};
    const char *const _source_k = source_root;
    for (size_t _index = 0U; _index < sizeof(headers_k) / sizeof(headers_k[0]); ++_index) {
        char _source_header_k[ZLANG_CLI_PATH_CAPACITY];
        char _source_path_k[ZLANG_CLI_PATH_CAPACITY];
        char _destination_path_k[ZLANG_CLI_PATH_CAPACITY];
        char _directory_k[ZLANG_CLI_PATH_CAPACITY];
        if (!zlang_cli_path_join("zlang", headers_k[_index], _source_header_k,
                                 sizeof(_source_header_k)) ||
            !zlang_cli_path_join(_source_k, _source_header_k, _source_path_k,
                                 sizeof(_source_path_k)) ||
            !zlang_cli_path_join(root, headers_k[_index], _destination_path_k,
                                 sizeof(_destination_path_k)) ||
            !zlang_cli_dirname(_destination_path_k, _directory_k, sizeof(_directory_k))) {
            return false;
        }
        zlang_cli_ensure_dir(_directory_k);
        if (!zlang_cli_copy_file(_source_path_k, _destination_path_k)) {
            return false;
        }
    }
    return true;
}

typedef struct zlang_cli_explanation_t {
    uint16_t code_;
    const char *message_;
    const char *advice_;
} zlang_cli_explanation_t;

static const zlang_cli_explanation_t explanations_k[] = {
    {ZLANG_DIAGNOSTIC_INTERNAL_FAILURE, "internal compiler failure",
     "Report this with the source file; the compiler failed without describing the input."},
    {ZLANG_DIAGNOSTIC_UNEXPECTED_TOKEN, "unexpected token",
     "Check the grammar for the construct at that position."},
    {ZLANG_DIAGNOSTIC_UNTERMINATED_STRING, "unterminated string literal",
     "Close the string with a double quote on the same line."},
    {ZLANG_DIAGNOSTIC_INVALID_CHARACTER, "invalid character",
     "Remove the byte or escape it inside a string literal."},
    {ZLANG_DIAGNOSTIC_UNSUPPORTED_CONSTRUCT, "unsupported construct",
     "The construct is not part of the current language level."},
    {ZLANG_DIAGNOSTIC_LITERAL_OUT_OF_RANGE, "literal out of range",
     "Use a wider suffix such as i64 or u64, or a smaller literal."},
    {ZLANG_DIAGNOSTIC_DUPLICATE_DECLARATION, "duplicate declaration",
     "Rename one of the declarations; shadowing needs a nested scope."},
    {ZLANG_DIAGNOSTIC_UNDEFINED_IDENTIFIER, "undefined identifier",
     "Declare the name first or import it from its module."},
    {ZLANG_DIAGNOSTIC_TYPE_MISMATCH, "type mismatch",
     "Zlang has no implicit numeric conversion; convert explicitly."},
    {ZLANG_DIAGNOSTIC_SHADOWED_DECLARATION, "shadowed declaration",
     "Pick a distinct name to keep every binding readable."},
    {ZLANG_DIAGNOSTIC_STRING_CAPACITY_REQUIRED, "string capacity required",
     "Declare the destination as string[N] with an explicit capacity."},
    {ZLANG_DIAGNOSTIC_NON_EXHAUSTIVE_MATCH, "non-exhaustive match",
     "Cover every variant constructor or add a default arm."},
    {ZLANG_DIAGNOSTIC_DEFAULT_HIDES_VARIANTS, "default hides unhandled variants",
     "List the constructors you meant to handle before the default arm."},
    {ZLANG_DIAGNOSTIC_UNBOUNDED_SEQUENCE, "unbounded array",
     "Give the array an explicit extent such as array[8] int32."},
    {ZLANG_DIAGNOSTIC_UNUSED_CAPACITY, "explicit array capacity is never mutated",
     "Drop the extent or write to the sequence."},
    {ZLANG_DIAGNOSTIC_INITIALIZER_TOO_LONG, "initializer too long",
     "Grow the declared capacity or shorten the initializer."},
    {ZLANG_DIAGNOSTIC_UNNECESSARY_REFERENCE, "reference parameter is never mutated",
     "Use clone for read-only parameters."},
    {ZLANG_DIAGNOSTIC_STATIC_CONTAINER_CONFLICT, "static container conflict",
     "Give each static container a distinct name or an exact matching type."},
    {ZLANG_DIAGNOSTIC_STACK_OVERFLOW, "stack declaration exceeds the stack limit",
     "Use heap or static storage for the value."},
    {ZLANG_DIAGNOSTIC_MOVE_DOWNGRADE, "move requested but storage change requires a copy",
     "Use clone for a copy or move between heap handles."},
    {ZLANG_DIAGNOSTIC_VIEW_ESCAPE, "view would escape the storage it borrows",
     "Keep the view inside the lifetime of its source storage."},
    {ZLANG_DIAGNOSTIC_SHARED_STATIC_NESTING, "nested call reuses shared static storage",
     "Split the nested call into separate statements."},
    {ZLANG_DIAGNOSTIC_ILLEGAL_MOVE, "move argument must be a heap handle",
     "Move a heap handle, or pass a clone instead."},
    {ZLANG_DIAGNOSTIC_HEAP_CONTROL_FLOW, "control flow re-enters heap storage lifetime",
     "Declare the heap value outside the loop or jump target."},
    {ZLANG_DIAGNOSTIC_UNJOINED_THREAD, "thread is never joined",
     "Join every thread handle in the declaring function."},
    {ZLANG_DIAGNOSTIC_UNSUPPORTED_SPAWN, "spawn arguments must be owned scalar values",
     "Pack the data into scalars or move a heap handle."},
    {ZLANG_DIAGNOSTIC_OWNERSHIP_LEAK, "heap owner would leak on this return",
     "Move the handle out or let the compiler release it before returning."},
    {ZLANG_DIAGNOSTIC_OWNERSHIP_DOUBLE_RELEASE, "heap owner would be released twice",
     "Remove the extra release path; only one path may release an owner."},
    {ZLANG_DIAGNOSTIC_OWNERSHIP_ESCAPE, "borrowed owner crosses into spawned domain",
     "Move the handle into the task instead of borrowing it."},
    {ZLANG_DIAGNOSTIC_INVALID_NATIVE_MOVE, "move into native code requires an owned handle",
     "Pass a heap handle with move, or a borrow with reference."},
    {ZLANG_DIAGNOSTIC_INVALID_LOCK_ORDER, "nested lock order is not strictly increasing",
     "Acquire mutexes in declaration order on every path."},
    {ZLANG_DIAGNOSTIC_SPECIALIZATION_LIMIT, "specialization capacity exceeded",
     "Raise compiler.max_specializations or enable specialization_growth."},
    {ZLANG_DIAGNOSTIC_SHARED_CYCLE, "shared heap ownership cycle",
     "Break the cycle with a weak heap field."},
    {ZLANG_DIAGNOSTIC_HEAP_OWNERSHIP_REQUIRED, "heap requires unique or shared ownership",
     "Declare the handle as unique heap or shared heap."},
    {ZLANG_DIAGNOSTIC_RECURSIVE_REQUIRED, "recursion requires the recursive annotation",
     "Annotate the function with recursive."},
    {ZLANG_DIAGNOSTIC_WEAK_DANGLING, "weak heap handle is used after its shared owner",
     "Use the weak handle while its owner is still live."},
    {ZLANG_DIAGNOSTIC_VALUE_CYCLE, "a struct contains itself by value",
     "Use a heap handle field such as shared heap Node to break the cycle."},
    {ZLANG_DIAGNOSTIC_EMISSION_LIMIT, "the compiler ran out of emission capacity",
     "Split the unit into smaller modules; the limit is on generated literals and helpers per "
     "unit."}};

static bool zlang_cli_explain(const char *argument) {
    const char *const _digits_k = strncmp(argument, "ZLANG", 5U) == 0 ? argument + 5U : argument;
    unsigned long _code_k = 0U;
    size_t _digit_count_k = 0U;
    while (_digits_k[_digit_count_k] >= '0' && _digits_k[_digit_count_k] <= '9') {
        _code_k = _code_k * 10U + (unsigned long)(_digits_k[_digit_count_k] - '0');
        ++_digit_count_k;
    }
    if (_digit_count_k == 0U || _digits_k[_digit_count_k] != '\0' || _code_k > UINT16_MAX) {
        (void)fprintf(stderr, "error: expected a diagnostic code such as ZLANG3014\n");
        return false;
    }
    for (size_t _index_k = 0U; _index_k < sizeof(explanations_k) / sizeof(explanations_k[0]);
         ++_index_k) {
        if ((unsigned long)explanations_k[_index_k].code_ != _code_k) {
            continue;
        }
        (void)printf("ZLANG%04u %s\n  %s\n", (unsigned int)explanations_k[_index_k].code_,
                     explanations_k[_index_k].message_, explanations_k[_index_k].advice_);
        return true;
    }
    (void)fprintf(stderr, "error: unknown diagnostic code ZLANG%04lu\n", _code_k);
    return false;
}

static bool zlang_cli_init(const char *root, const char *self_path) {
    static const char app_k[] = "import { write } from \"@std/io\";\n\n"
                                "function main(): clone int32 {\n"
                                "    write(\"Hello, Zlang!\\n\");\n"
                                "    return 0;\n"
                                "}\n";
    static const char bootstrap_header_k[] =
        "#ifndef ZLANG_PROJECT_BOOTSTRAP_H\n"
        "#define ZLANG_PROJECT_BOOTSTRAP_H\n\n"
        "#include <stddef.h>\n\n"
        "void *zlang_project_acquire(size_t size);\n"
        "void zlang_project_release(void *pointer);\n\n"
        "#define ZLANG_ALLOCATE(size) zlang_project_acquire(size)\n"
        "#define ZLANG_RELEASE(pointer) zlang_project_release(pointer)\n\n"
        "#endif\n";
    static const char bootstrap_source_k[] =
        "#include \"bootstrap/bootstrap.h\"\n\n"
        "#include <stdlib.h>\n\n"
        "/* Replace these hooks with mmap, a pool, or any custom allocator. */\n"
        "void *zlang_project_acquire(const size_t size) {\n"
        "    return malloc(size);\n"
        "}\n\n"
        "void zlang_project_release(void *const pointer) {\n"
        "    free(pointer);\n"
        "}\n";
    static const char yaml_k[] = "# Zlang project configuration.\n"
                                 "compiler:\n"
                                 "  c_output: \"build/app.c\"\n"
                                 "  executable_output: \"bin/app\"\n"
                                 "  bootstrap_header: \"bootstrap/bootstrap.h\"\n"
                                 "  include_dirs:\n"
                                 "    - \"build/include\"\n"
                                 "    - \".\"\n"
                                 "  sources:\n"
                                 "    - \"bootstrap/bootstrap.c\"\n"
                                 "  link_libraries:\n"
                                 "    - \"m\"\n"
                                 "modules:\n  app:\n    base_path: \"./app\"\n";
    static const char cmake_k[] =
        "cmake_minimum_required(VERSION 3.16)\n"
        "project(zlang_project C)\n\n"
        "if(NOT ZLANG_EXECUTABLE)\n"
        "    find_program(ZLANG_EXECUTABLE zlang REQUIRED)\n"
        "endif()\n"
        "add_custom_target(zlang_app ALL\n"
        "    COMMAND \"${ZLANG_EXECUTABLE}\" \"${CMAKE_CURRENT_SOURCE_DIR}/app/app.zlang\"\n"
        "    WORKING_DIRECTORY \"${CMAKE_CURRENT_SOURCE_DIR}\"\n"
        "    COMMENT \"Compiling Zlang project\" VERBATIM\n"
        "    SOURCES app/app.zlang bootstrap/bootstrap.h bootstrap/bootstrap.c zlang.yaml)\n"
        "file(GLOB_RECURSE ZLANG_RUNTIME_HEADERS CONFIGURE_DEPENDS\n"
        "     \"${CMAKE_CURRENT_SOURCE_DIR}/build/include/zlang/*.h\")\n"
        "add_library(zlang_project_ide INTERFACE)\n"
        "target_include_directories(zlang_project_ide INTERFACE\n"
        "    \"${CMAKE_CURRENT_SOURCE_DIR}\"\n"
        "    \"${CMAKE_CURRENT_SOURCE_DIR}/build/include\")\n"
        "target_sources(zlang_project_ide INTERFACE ${ZLANG_RUNTIME_HEADERS})\n";
    static const char ignore_k[] = "*\n!.gitignore\n";
    static const char build_ignore_k[] = "*\n!.gitignore\n!include/\n!include/**\n";
    char _path_k[ZLANG_CLI_PATH_CAPACITY];
    char _directory_k[ZLANG_CLI_PATH_CAPACITY];
    const char *const _dirs_k[] = {"app", "bootstrap", "bin", "build", "build/include/zlang"};
    for (size_t _index = 0U; _index < sizeof(_dirs_k) / sizeof(_dirs_k[0]); ++_index) {
        if (!zlang_cli_path_join(root, _dirs_k[_index], _directory_k, sizeof(_directory_k))) {
            return false;
        }
        zlang_cli_ensure_dir(_directory_k);
    }

    const char *const _files_k[] = {
        "app/app.zlang",  "bootstrap/bootstrap.h", "bootstrap/bootstrap.c", "zlang.yaml",
        "CMakeLists.txt", "bin/.gitignore",        "build/.gitignore",
    };
    const char *const _contents_k[] = {app_k,   bootstrap_header_k, bootstrap_source_k, yaml_k,
                                       cmake_k, ignore_k,           build_ignore_k};
    for (size_t _index = 0U; _index < sizeof(_files_k) / sizeof(_files_k[0]); ++_index) {
        if (!zlang_cli_path_join(root, _files_k[_index], _path_k, sizeof(_path_k)) ||
            !zlang_cli_write_file(_path_k, _contents_k[_index])) {
            (void)fprintf(stderr, "error: cannot write '%s'\n", _path_k);
            return false;
        }
    }
    if (!zlang_cli_path_join(root, "z.yaml", _path_k, sizeof(_path_k))) {
        return false;
    }
    zlang_cli_remove_file(_path_k);
    char _runtime_source_k[ZLANG_CLI_PATH_CAPACITY];
    if (!zlang_cli_path_join(root, "build/include/zlang", _directory_k, sizeof(_directory_k)) ||
        !zlang_cli_runtime_include_dir(self_path, _runtime_source_k, sizeof(_runtime_source_k)) ||
        !zlang_cli_embed_runtime(_directory_k, _runtime_source_k)) {
        (void)fprintf(stderr, "error: cannot embed the Zlang runtime\n");
        return false;
    }
    (void)printf("Project configured at %s\n", root);
    return true;
}

int main(int argc, char **argv) {
    static char _source[ZLANG_CLI_SOURCE_CAPACITY];
    static char _scratch[ZLANG_CLI_SOURCE_CAPACITY];
    static char _output[ZLANG_CLI_OUTPUT_CAPACITY];
    static char _c_path[ZLANG_CLI_PATH_CAPACITY];
    static char _executable_path[ZLANG_CLI_PATH_CAPACITY];
    static zlang_token_t _tokens[ZLANG_CLI_TOKEN_CAPACITY];
    static zlang_comment_t _comments[ZLANG_CLI_COMMENT_CAPACITY];
    static zlang_ast_expression_t _expressions[ZLANG_CLI_EXPRESSION_CAPACITY];
    static zlang_ast_statement_t _statements[ZLANG_CLI_STATEMENT_CAPACITY];
    static zlang_parameter_t _parameters[ZLANG_CLI_PARAMETER_CAPACITY];
    static zlang_symbol_t _symbols[ZLANG_CLI_SYMBOL_CAPACITY];
    static zlang_memory_plan_entry_t _plan_entries[ZLANG_CLI_PLAN_CAPACITY];
    static zlang_diagnostic_t _diagnostics[ZLANG_CLI_DIAGNOSTIC_CAPACITY];
    static zlang_optimizer_context_t _optimizer;
    static zlang_modules_t _modules;

    if (argc < 2 || strcmp(argv[1], "--help") == 0) {
        zlang_cli_usage();
        return argc < 2 ? 1 : 0;
    }
    bool _check_only_k = false;
    if (strcmp(argv[1], "explain") == 0) {
        if (argc != 3) {
            zlang_cli_usage();
            return 1;
        }
        return zlang_cli_explain(argv[2]) ? 0 : 1;
    }
    if (strcmp(argv[1], "check") == 0) {
        if (argc > 4 || (argc == 4 && strcmp(argv[3], "--tto") != 0)) {
            zlang_cli_usage();
            return 1;
        }
        _check_only_k = true;
        if (argc == 3) {
            argv[1] = argv[2];
            argc = 2;
        } else {
            argv[1] = argv[2];
            argv[2] = argv[3];
            argc = 3;
        }
    }
    if (strcmp(argv[1], "init") == 0) {
        if (argc > 3) {
            zlang_cli_usage();
            return 1;
        }
        const char *const _root_k = argc == 3 ? argv[2] : ".";
        return zlang_cli_init(_root_k, argv[0]) ? 0 : 1;
    }
    bool _emit_only_k = false;
    bool _disable_comments_k = false;
    bool _tto_k = false;
    bool _timing_k = false;
    bool _dump_k = false;
    bool _dump_lifetime_k = false;
    bool _emit_ast_k = false;
    bool _dump_lifetime_json_k = false;
    const char *_c_output_k = NULL;
    const char *_executable_output_k = NULL;
    const char *_certificate_k = NULL;
    for (int _argument = 2; _argument < argc; ++_argument) {
        if (strcmp(argv[_argument], "--emit-c") == 0) {
            _emit_only_k = true;
        } else if (strcmp(argv[_argument], "--check") == 0) {
            _check_only_k = true;
        } else if (strcmp(argv[_argument], "--c-output") == 0) {
            if (++_argument >= argc) {
                zlang_cli_usage();
                return 1;
            }
            _c_output_k = argv[_argument];
        } else if (strcmp(argv[_argument], "--output") == 0) {
            if (++_argument >= argc) {
                zlang_cli_usage();
                return 1;
            }
            _executable_output_k = argv[_argument];
        } else if (strcmp(argv[_argument], "--certificate") == 0) {
            if (++_argument >= argc) {
                zlang_cli_usage();
                return 1;
            }
            _certificate_k = argv[_argument];
        } else if (strcmp(argv[_argument], "--disable-comments") == 0) {
            _disable_comments_k = true;
        } else if (strcmp(argv[_argument], "--tto") == 0) {
            _tto_k = true;
        } else if (strcmp(argv[_argument], "--timing") == 0) {
            _timing_k = true;
        } else if (strcmp(argv[_argument], "--dump") == 0) {
            _dump_k = true;
        } else if (strcmp(argv[_argument], "--emit-ast") == 0) {
            _emit_ast_k = true;
        } else if (strcmp(argv[_argument], "--dump-lifetime") == 0) {
            _dump_lifetime_k = true;
        } else if (strcmp(argv[_argument], "--dump-lifetime=json") == 0) {
            _dump_lifetime_k = true;
            _dump_lifetime_json_k = true;
        } else {
            zlang_cli_usage();
            return 1;
        }
    }

    const char *const _source_path_k = argv[1];
    zlang_diagnostics_t _diagnostic_state;
    zlang_diagnostics_init(&_diagnostic_state, _diagnostics,
                           sizeof(_diagnostics) / sizeof(_diagnostics[0]));
    zlang_modules_init(&_modules);
    if (!zlang_modules_assemble(&_modules, _source_path_k, &_diagnostic_state, _source,
                                sizeof(_source))) {
        return zlang_cli_fail(&_diagnostic_state, _source_path_k, 3, "module assembly");
    }
    zlang_parser_t _parser;
    zlang_parse_result_t _result;
    zlang_semantic_context_t _semantic;
    zlang_memory_plan_t _plan;
    zlang_lifetime_plan_t _lifetime;
    zlang_emitter_t _emitter;
    zlang_parser_init(&_parser, _tokens, sizeof(_tokens) / sizeof(_tokens[0]), _expressions,
                      sizeof(_expressions) / sizeof(_expressions[0]), _statements,
                      sizeof(_statements) / sizeof(_statements[0]), _parameters,
                      sizeof(_parameters) / sizeof(_parameters[0]), _comments,
                      sizeof(_comments) / sizeof(_comments[0]), &_diagnostic_state);

    if (!zlang_parse(&_parser, _source, _scratch, sizeof(_scratch), &_result)) {
        return zlang_cli_fail(&_diagnostic_state, _source_path_k, 3, "parser");
    }
    zlang_semantic_context_init(&_semantic, _symbols, sizeof(_symbols) / sizeof(_symbols[0]),
                                &_diagnostic_state, &_result.program_);
    if (!zlang_analyze_program(&_result.program_, &_semantic)) {
        return zlang_cli_fail(&_diagnostic_state, _source_path_k, 4, "semantics");
    }

    if (!zlang_cli_bind_native_exports(&_modules, &_result.program_) ||
        !zlang_cli_write_bridges(&_modules, &_result.program_)) {
        return zlang_cli_fail(&_diagnostic_state, _source_path_k, 4, "native bridge");
    }
    if (_tto_k) {
        zlang_optimizer_context_init(&_optimizer);
        if (!zlang_optimize_program(&_result.program_, &_optimizer)) {
            return zlang_cli_fail(&_diagnostic_state, _source_path_k, 4, "optimizer");
        }
    }

    if (_emit_ast_k) {
        if (!zlang_ast_dump_json(&_result.program_, stdout)) {
            return zlang_cli_fail(&_diagnostic_state, _source_path_k, 4, "ast dump");
        }
        return 0;
    }
    zlang_memory_plan_init(&_plan, _plan_entries, sizeof(_plan_entries) / sizeof(_plan_entries[0]),
                           ZLANG_DEFAULT_STACK_LIMIT, &_diagnostic_state);
    zlang_lifetime_plan_init(&_lifetime);
    if (!zlang_plan_lifetime(&_result.program_, &_lifetime, &_diagnostic_state)) {
        return zlang_cli_fail(&_diagnostic_state, _source_path_k, 5, "lifetime plan");
    }
    if (_dump_lifetime_k) {
        if (_dump_lifetime_json_k) {
            zlang_lifetime_dump_json(&_lifetime, stdout);
        } else {
            zlang_lifetime_dump(&_lifetime, stdout);
        }
        return 0;
    }
    if (!zlang_plan_memory(&_result.program_, &_plan)) {
        return zlang_cli_fail(&_diagnostic_state, _source_path_k, 5, "memory plan");
    }
    zlang_emitter_init(&_emitter, _output, sizeof(_output), &_diagnostic_state, &_plan);
    zlang_emitter_set_lifetime(&_emitter, &_lifetime);
    zlang_emitter_set_specialization_limit(&_emitter, _modules.max_specializations_,
                                           _modules.specialization_growth_);
    zlang_emitter_set_bootstrap_header(&_emitter,
                                       zlang_modules_compiler_bootstrap_header(&_modules));
    _emitter.emit_comments_ = !_disable_comments_k;
    _emitter.force_timing_ = _timing_k;
    _emitter.force_dump_ = _dump_k;
    if (!zlang_emit_program(&_result.program_, &_emitter)) {
        return zlang_cli_fail(&_diagnostic_state, _source_path_k, 5, "emitter");
    }
    const bool _wrote_entry_point_k = _emitter.wrote_entry_point_;
    const bool _emitted_errors_k = zlang_cli_report_diagnostics(&_diagnostic_state, _source_path_k);

    zlang_emitter_destroy(&_emitter);
    if (_check_only_k) {
        /* `check` runs every stage the emitter depends on, so it accepts exactly what --emit-c
           accepts. */
        return _emitted_errors_k ? 4 : 0;
    }
    const char *const _configured_c_k =
        _c_output_k != NULL ? _c_output_k : zlang_modules_compiler_c_output(&_modules);
    if (_configured_c_k != NULL) {
        if (!zlang_cli_path_join(_modules.root_, _configured_c_k, _c_path, sizeof(_c_path))) {
            (void)fprintf(stderr, "error: output path is too long\n");
            return 2;
        }
    } else if (!zlang_cli_make_output_path(_source_path_k, ".c", _c_path, sizeof(_c_path))) {
        (void)fprintf(stderr, "error: output path is too long\n");
        return 2;
    }
    char _c_dir_k[ZLANG_CLI_PATH_CAPACITY];
    if (!zlang_cli_dirname(_c_path, _c_dir_k, sizeof(_c_dir_k))) {
        (void)fprintf(stderr, "error: cannot derive the output directory for %s\n", _c_path);
        return 2;
    }
    zlang_cli_ensure_dir(_c_dir_k);
    if (!zlang_cli_write_output(_c_path, _output)) {
        (void)fprintf(stderr, "error: cannot write %s\n", _c_path);
        return 2;
    }
    const char *const _configured_certificate_k =
        _certificate_k != NULL ? _certificate_k : zlang_modules_compiler_certificate(&_modules);
    if (_configured_certificate_k != NULL) {
        char _certificate_path_k[ZLANG_CLI_PATH_CAPACITY];
        char _certificate_dir_k[ZLANG_CLI_PATH_CAPACITY];
        if (!zlang_cli_path_join(_modules.root_, _configured_certificate_k, _certificate_path_k,
                                 sizeof(_certificate_path_k)) ||
            !zlang_cli_dirname(_certificate_path_k, _certificate_dir_k,
                               sizeof(_certificate_dir_k))) {
            (void)fprintf(stderr, "error: cannot derive the certificate directory\n");
            return 2;
        }
        zlang_cli_ensure_dir(_certificate_dir_k);
        static char _source_file_k[ZLANG_CLI_SOURCE_CAPACITY];
        if (!zlang_cli_read_source(_source_path_k, _source_file_k, sizeof(_source_file_k))) {
            (void)fprintf(stderr, "error: cannot read the source file for the certificate\n");
            return 2;
        }
        static char _certificate_message_k[256];
        if (!zlang_certificate_write(_certificate_path_k, _source_file_k, _output, &_lifetime,
                                     _certificate_message_k, sizeof(_certificate_message_k))) {
            (void)fprintf(
                stderr, "error: cannot write the certificate %s: %s\n", _certificate_path_k,
                _certificate_message_k[0] != '\0' ? _certificate_message_k : "unknown reason");
            return 2;
        }
    }
    if (_emit_only_k) {
        return 0;
    }
    if (!_wrote_entry_point_k) {
        (void)fprintf(stderr, "note: no main function; wrote library unit %s\n", _c_path);
        return 0;
    }
    const char *const _configured_executable_k =
        _executable_output_k != NULL ? _executable_output_k
                                     : zlang_modules_compiler_executable_output(&_modules);
    if (_configured_executable_k != NULL) {
        if (!zlang_cli_path_join(_modules.root_, _configured_executable_k, _executable_path,
                                 sizeof(_executable_path))) {
            (void)fprintf(stderr, "error: executable path is too long\n");
            return 2;
        }
    } else if (!zlang_cli_make_output_path(_source_path_k, ZLANG_EXECUTABLE_SUFFIX,
                                           _executable_path, sizeof(_executable_path))) {
        (void)fprintf(stderr, "error: executable path is too long\n");
        return 2;
    }
    char _executable_dir_k[ZLANG_CLI_PATH_CAPACITY];
    if (!zlang_cli_dirname(_executable_path, _executable_dir_k, sizeof(_executable_dir_k))) {
        (void)fprintf(stderr, "error: cannot derive the executable directory\n");
        return 2;
    }
    zlang_cli_ensure_dir(_executable_dir_k);
    return zlang_cli_compile_c(_c_path, _executable_path, argv[0], &_modules) ? 0 : 6;
}

// Don't define LOK_USE_UNSTABLE_API here (CMake already defines it)
#include "wrapper.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>

#ifndef LOK_USE_UNSTABLE_API
#define LOK_USE_UNSTABLE_API
#endif
#include <LibreOfficeKit/LibreOfficeKit.h>

// Function pointer types
typedef void (*lok_init_pre_t)(int, const char*[]);
typedef LibreOfficeKit* (*libreofficekit_hook_t)(const char*, const char*);

// Global handles
static void* g_lok_lib_handle = NULL;
static lok_init_pre_t g_lok_init_pre_func = NULL;
static libreofficekit_hook_t g_libreofficekit_hook_func = NULL;

// Forward declarations for helpers used before their definitions
static int is_valid_office(LokOffice office);
static int is_valid_document(LokDocument document);

// Optional: expose a helper to call lok_preinit(--headless) if available
void lok_pre_init_headless(void) {
    if (!g_lok_init_pre_func) {
        fprintf(stderr, "[WRAPPER] lok_pre_init_headless: lok_preinit symbol not available\n");
        return;
    }
    const char* argv[] = { "--headless" };
    g_lok_init_pre_func(1, argv);
}

// -----------------------------------------------------------------------------
// Path/URL helpers: accept raw path, file://, or vnd.sun.star.pathname: and
// normalize to filesystem path (for dlopen) and vnd URL (for LOK hook/env).
// -----------------------------------------------------------------------------
static int has_prefix(const char* s, const char* pfx) {
    return s && pfx && strncmp(s, pfx, strlen(pfx)) == 0;
}

// 新增：将原始文件系统路径转为百分号转义的 file:// URL
static char* to_file_url_encoded(const char* path) {
    if (!path) return NULL;
    const char* hex = "0123456789ABCDEF";
    // 预估长度：每字节最坏转义为3字符，加前缀
    size_t inlen = strlen(path);
    size_t cap = 8 + inlen * 3 + 1; // "file://" + enc + NUL
    char* out = (char*)malloc(cap);
    if (!out) return NULL;
    size_t oi = 0;

    // 前缀："file://" + 绝对路径会形成 "file:///..."
    const char* pfx = "file://";
    size_t pfxlen = strlen(pfx);
    memcpy(out, pfx, pfxlen);
    oi += pfxlen;

    for (const unsigned char* s = (const unsigned char*)path; *s; ++s) {
        unsigned char c = *s;
        int unreserved =
            (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' ||
            c == '.' || c == '/' || c == '~';
        if (unreserved) {
            out[oi++] = (char)c;
        } else {
            out[oi++] = '%';
            out[oi++] = hex[(c >> 4) & 0xF];
            out[oi++] = hex[c & 0xF];
        }
    }
    out[oi] = '\0';
    return out;
}

static const char* strip_known_url_prefix(const char* s) {
    if (!s) return s;
    if (has_prefix(s, "file://")) return s + 7;
    if (has_prefix(s, "vnd.sun.star.pathname:")) return s + 22;
    return s; // assume raw filesystem path
}

static char* to_filesystem_path(const char* path_or_url) {
    // Caller must free
    if (!path_or_url) return NULL;
    const char* fs = strip_known_url_prefix(path_or_url);
    return strdup(fs);
}

static char* to_vnd_pathname_url(const char* path_or_url) {
    // Caller must free
    if (!path_or_url) return NULL;
    if (has_prefix(path_or_url, "vnd.sun.star.pathname:")) {
        return strdup(path_or_url);
    }
    const char* fs = strip_known_url_prefix(path_or_url);
    size_t len = 22 + strlen(fs) + 1;
    char* out = (char*)malloc(len);
    if (!out) return NULL;
    snprintf(out, len, "vnd.sun.star.pathname:%s", fs);
    return out;
}

// Load libsofficeapp.so using the filesystem path derived from install URL
static int load_libreofficekit(const char* install_path_url) {
    fprintf(stderr, "\n[LOK] === load_libreofficekit called ===\n");

    if (g_lok_lib_handle != NULL) {
        fprintf(stderr, "[LOK] Library already loaded\n");
        return 1;
    }

    char* install_fs = to_filesystem_path(install_path_url);
    if (!install_fs) {
        fprintf(stderr, "[LOK] ❌ Invalid install path\n");
        return 0;
    }
    fprintf(stderr, "[LOK] Filesystem install path: %s\n", install_fs);

    char lib_path[1024];
    snprintf(lib_path, sizeof(lib_path), "%s/program/libsofficeapp.so", install_fs);

    fprintf(stderr, "[LOK] Library path: %s\n", lib_path);

    FILE* test = fopen(lib_path, "r");
    if (!test) {
        fprintf(stderr, "[LOK] ❌ File not accessible: %s\n", lib_path);
        perror("[LOK] fopen");
        free(install_fs);
        return 0;
    }
    fclose(test);
    fprintf(stderr, "[LOK] ✓ File exists and is readable\n");

    fprintf(stderr, "[LOK] Calling dlopen with RTLD_NOW | RTLD_GLOBAL...\n");
    fflush(stderr);

    g_lok_lib_handle = dlopen(lib_path, RTLD_NOW | RTLD_GLOBAL);
    if (!g_lok_lib_handle) {
        fprintf(stderr, "[LOK] ❌ dlopen failed: %s\n", dlerror());
        free(install_fs);
        return 0;
    }
    fprintf(stderr, "[LOK] ✓ dlopen succeeded: %p\n", g_lok_lib_handle);

    dlerror(); // clear
    fprintf(stderr, "[LOK] Looking for symbol 'libreofficekit_hook'...\n");
    fflush(stderr);

    g_libreofficekit_hook_func =
        (libreofficekit_hook_t)dlsym(g_lok_lib_handle, "libreofficekit_hook");
    const char* dlsym_error = dlerror();
    if (dlsym_error || !g_libreofficekit_hook_func) {
        fprintf(stderr, "[LOK] ❌ dlsym failed: %s\n", dlsym_error ? dlsym_error : "unknown");
        dlclose(g_lok_lib_handle);
        g_lok_lib_handle = NULL;
        free(install_fs);
        return 0;
    }
    fprintf(stderr, "[LOK] ✓ Symbol found: %p\n", (void*)g_libreofficekit_hook_func);

    // Lookup optional lok_preinit (ignore failure if symbol is missing)
    dlerror();
    g_lok_init_pre_func = (lok_init_pre_t)dlsym(g_lok_lib_handle, "lok_preinit");
    (void)dlerror();

    free(install_fs);
    return 1;
}

LokOffice lok_init(const char* install_path, const char* user_profile_url) {
    fprintf(stderr, "\n[LOK] === lok_init called ===\n");
    fprintf(stderr, "[LOK] install_path: %s\n", install_path ? install_path : "(null)");
    fprintf(stderr, "[LOK] user_profile_url: %s\n", user_profile_url ? user_profile_url : "(null)");
    fflush(stderr);

    if (!install_path || !user_profile_url) {
        fprintf(stderr, "[LOK] ❌ Invalid parameters\n");
        return NULL;
    }

    // Normalize both forms
    char* install_fs  = to_filesystem_path(install_path);
    char* install_vnd = to_vnd_pathname_url(install_path);
    char* profile_vnd = to_vnd_pathname_url(user_profile_url);

    if (!install_fs || !install_vnd || !profile_vnd) {
        fprintf(stderr, "[LOK] ❌ URL normalization failed\n");
        free(install_fs); free(install_vnd); free(profile_vnd);
        return NULL;
    }

    // URE_BOOTSTRAP must be a vnd.sun.star.pathname: URL
    char ure_bootstrap[2048];
    snprintf(ure_bootstrap, sizeof(ure_bootstrap),
             "vnd.sun.star.pathname:%s/program/fundamentalrc", install_fs);
    setenv("URE_BOOTSTRAP", ure_bootstrap, 1);
    fprintf(stderr, "[LOK] URE_BOOTSTRAP: %s\n", ure_bootstrap);

    // Optional: keep GUI hidden in non-headless plugins
    setenv("VCL_HIDE_WINDOWS", "1", 0);
    // Optional: avoid locale-dependent numeric parsing
    setenv("LC_NUMERIC", "C", 0);

    if (!load_libreofficekit(install_path)) {
        fprintf(stderr, "[LOK] ❌ Failed to load library\n");
        free(install_fs); free(install_vnd); free(profile_vnd);
        return NULL;
    }

    fprintf(stderr, "[LOK] About to call libreofficekit_hook...\n");
    fprintf(stderr, "[LOK] install (vnd): %s\n", install_vnd);
    fprintf(stderr, "[LOK] profile (vnd): %s\n", profile_vnd);
    fflush(stderr);

    LibreOfficeKit* office = g_libreofficekit_hook_func(install_vnd, profile_vnd);
    fprintf(stderr, "[LOK] libreofficekit_hook returned: %p\n", (void*)office);

    free(install_fs); free(install_vnd); free(profile_vnd);

    if (!office || !office->pClass) {
        fprintf(stderr, "[LOK] ❌ Initialization failed (NULL or missing vtable)\n");
        return NULL;
    }

    fprintf(stderr, "[LOK] ✓ Initialization complete\n");
    fprintf(stderr, "[LOK] office = %p, pClass = %p\n", (void*)office, (void*)office->pClass);
    return (LokOffice)office;
}

void lok_destroy(LokOffice office) {
    fprintf(stderr, "[LOK] lok_destroy called\n");
    if (!is_valid_office(office)) {
        fprintf(stderr, "[LOK] ⚠ Invalid office handle\n");
        return;
    }

    LibreOfficeKit* lok = (LibreOfficeKit*)office;
    lok->pClass->destroy(lok);
    fprintf(stderr, "[LOK] ✓ Destroyed\n");
}

const char* lok_get_error(LokOffice office) {
    if (!is_valid_office(office)) {
        return "Invalid office handle";
    }

    LibreOfficeKit* lok = (LibreOfficeKit*)office;
    return lok->pClass->getError(lok);
}

const char* lok_get_version_info(LokOffice office) {
    if (!is_valid_office(office)) return NULL;

    LibreOfficeKit* lok = (LibreOfficeKit*)office;

    if (LIBREOFFICEKIT_HAS_MEMBER(LibreOfficeKitClass, getVersionInfo, lok->pClass->nSize)) {
        return lok->pClass->getVersionInfo(lok);
    }

    return "Unknown";
}

LokDocument lok_document_load(LokOffice office, const char* url) {
    if (!office || !url) return NULL;
    LibreOfficeKit* lok = (LibreOfficeKit*)office;

    const char* final_url = url;
    char* tmp_alloc = NULL;
    // 已是 file:// 或 vnd: 则原样透传；否则视为原始路径 -> 转为 file://
    if (!(has_prefix(url, "file://") || has_prefix(url, "vnd.sun.star.pathname:"))) {
        tmp_alloc = to_file_url_encoded(url);
        if (!tmp_alloc) return NULL;
        final_url = tmp_alloc;
    }

    LibreOfficeKitDocument* doc = NULL;
    if (lok->pClass && lok->pClass->documentLoad) {
        doc = lok->pClass->documentLoad(lok, final_url);
    }
    if (tmp_alloc) free(tmp_alloc);
    return (LokDocument)doc;
}

void lok_document_destroy(LokDocument document) {
    if (!is_valid_document(document)) return;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    doc->pClass->destroy(doc);
}

int lok_document_save(LokDocument document, const char* url, const char* format) {
    if (!is_valid_document(document) || !url) return 0;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    if (LIBREOFFICEKIT_HAS_MEMBER(LibreOfficeKitDocumentClass, saveAs, doc->pClass->nSize)) {
        return doc->pClass->saveAs(doc, url, format, NULL) ? 1 : 0;
    }
    return 0;
}

int lok_document_get_type(LokDocument document) {
    if (!is_valid_document(document)) return -1;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    return doc->pClass->getDocumentType(doc);
}

int lok_document_get_parts(LokDocument document) {
    if (!is_valid_document(document)) return 0;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    if (LIBREOFFICEKIT_HAS_MEMBER(LibreOfficeKitDocumentClass, getParts, doc->pClass->nSize)) {
        return doc->pClass->getParts(doc);
    }
    return 1;
}

int lok_document_get_part(LokDocument document) {
    if (!is_valid_document(document)) return 0;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    if (LIBREOFFICEKIT_HAS_MEMBER(LibreOfficeKitDocumentClass, getPart, doc->pClass->nSize)) {
        return doc->pClass->getPart(doc);
    }
    return 0;
}

void lok_document_set_part(LokDocument document, int part) {
    if (!is_valid_document(document)) return;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    if (LIBREOFFICEKIT_HAS_MEMBER(LibreOfficeKitDocumentClass, setPart, doc->pClass->nSize)) {
        doc->pClass->setPart(doc, part);
    }
}

char* lok_document_get_part_name(LokDocument document, int part) {
    if (!is_valid_document(document)) return NULL;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    if (LIBREOFFICEKIT_HAS_MEMBER(LibreOfficeKitDocumentClass, getPartName, doc->pClass->nSize)) {
        const char* src = doc->pClass->getPartName(doc, part);
        return src ? strdup(src) : NULL;
    }
    char* name = (char*)malloc(32);
    if (name) snprintf(name, 32, "Page %d", part + 1);
    return name;
}

void lok_document_get_document_size(LokDocument document,
                                    int64_t* width,
                                    int64_t* height)
{
    if (!is_valid_document(document) || !width || !height)
        return;

    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    long w = 0;
    long h = 0;

    if (doc->pClass && doc->pClass->getDocumentSize) {
        doc->pClass->getDocumentSize(doc, &w, &h);
    }

    *width = (int64_t)w;
    *height = (int64_t)h;
}

/** Get tile mode: 0=RGBA,1=BGRA. */
int lok_document_get_tile_mode(LokDocument document)
{
    if (!is_valid_document(document))
        return 0; // 默认 0=RGBA

    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;

    // LibreOfficeKit 有 tileMode 成员（不一定所有版本都有宏），这里简单直接取：
    return doc->pClass->getTileMode
               ? doc->pClass->getTileMode(doc)
               : 0;
}

void lok_document_paint_tile(LokDocument document,
                             uint8_t* buffer,
                             int canvas_width,
                             int canvas_height,
                             int tile_pos_x,
                             int tile_pos_y,
                             int tile_width,
                             int tile_height)
{
    if (!is_valid_document(document) || !buffer)
        return;

    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    doc->pClass->paintTile(doc,
                           buffer,
                           canvas_width,
                           canvas_height,
                           tile_pos_x,
                           tile_pos_y,
                           tile_width,
                           tile_height);
}

/* ========================================================================== */
/* Client View / Zoom wrappers                                                */
/* ========================================================================== */

void lok_document_set_client_zoom(LokDocument document,
                                  int tile_pixel_width,
                                  int tile_pixel_height,
                                  int tile_twip_width,
                                  int tile_twip_height)
{
    if (!is_valid_document(document))
        return;

    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;

    if (doc->pClass &&
        LIBREOFFICEKIT_DOCUMENT_HAS(doc, setClientZoom) &&
        doc->pClass->setClientZoom)
    {
        doc->pClass->setClientZoom(doc,
                                   tile_pixel_width,
                                   tile_pixel_height,
                                   tile_twip_width,
                                   tile_twip_height);
    }
}

void lok_document_set_client_visible_area(LokDocument document,
                                          int x,
                                          int y,
                                          int width,
                                          int height)
{
    if (!is_valid_document(document))
        return;

    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;

    if (doc->pClass &&
        LIBREOFFICEKIT_DOCUMENT_HAS(doc, setClientVisibleArea) &&
        doc->pClass->setClientVisibleArea)
    {
        doc->pClass->setClientVisibleArea(doc, x, y, width, height);
    }
}

void lok_document_post_mouse_event(LokDocument document, int type, int x, int y,
                                  int count, int buttons, int modifier) {
    if (!is_valid_document(document)) return;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    doc->pClass->postMouseEvent(doc, type, x, y, count, buttons, modifier);
}

void lok_document_post_key_event(LokDocument document, int type, int char_code, int key_code) {
    if (!is_valid_document(document)) return;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    doc->pClass->postKeyEvent(doc, type, char_code, key_code);
}

void lok_document_post_uno_command(LokDocument document, const char* command,
                                  const char* arguments, int notify_when_finished) {
    if (!is_valid_document(document) || !command) return;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    doc->pClass->postUnoCommand(doc, command, arguments, notify_when_finished != 0);
}

char* lok_document_get_command_values(LokDocument document,
                                      const char* command)
{
    if (!is_valid_document(document) || !command)
        return NULL;

    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;

    if (doc->pClass &&
        LIBREOFFICEKIT_DOCUMENT_HAS(doc, getCommandValues) &&
        doc->pClass->getCommandValues)
    {
        char* raw = doc->pClass->getCommandValues(doc, command);

        // 调试日志：直接把返回值打印到 stderr
        if (raw) {
            fprintf(stderr, "[wrapper] getCommandValues(%s) -> %s\n",
                    command, raw);
            fflush(stderr);
        } else {
            fprintf(stderr, "[wrapper] getCommandValues(%s) -> NULL\n",
                    command);
            fflush(stderr);
        }

        // 注意：这里直接把 raw 原样返回（不再 strdup），
        // 因为 LOK 要求调用者用 free() 释放它。
        return raw;
    }

    fprintf(stderr, "[wrapper] getCommandValues not available for command %s\n",
            command);
    fflush(stderr);

    return NULL;
}

void lok_document_register_callback(LokDocument document, lok_callback_t callback, void* data) {
    if (!is_valid_document(document)) return;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    doc->pClass->registerCallback(doc, (LibreOfficeKitCallback)callback, data);
}

char* lok_document_get_text_selection(LokDocument document, const char* mime_type, char** used_mime_type) {
    if (!is_valid_document(document) || !mime_type) return NULL;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    if (LIBREOFFICEKIT_HAS_MEMBER(LibreOfficeKitDocumentClass, getTextSelection, doc->pClass->nSize)) {
        char* used_from_lok = NULL;
        const char* src = doc->pClass->getTextSelection(
            doc, mime_type, used_mime_type ? &used_from_lok : NULL);
        // Duplicate both outputs so caller can free with lok_free_string()
        char* sel_dup = src ? strdup(src) : NULL;
        if (used_mime_type) {
            *used_mime_type = used_from_lok ? strdup(used_from_lok) : NULL;
        }
        return sel_dup;
    }
    return NULL;
}

int lok_document_paste(LokDocument document, const char* mime_type, const char* data, int size) {
    if (!is_valid_document(document) || !mime_type || !data) return 0;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    if (LIBREOFFICEKIT_HAS_MEMBER(LibreOfficeKitDocumentClass, paste, doc->pClass->nSize)) {
        return doc->pClass->paste(doc, mime_type, data, size) ? 1 : 0;
    }
    return 0;
}

void lok_document_set_text_selection(LokDocument document, int type, int x, int y) {
    if (!is_valid_document(document)) return;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    doc->pClass->setTextSelection(doc, type, x, y);
}

void lok_document_reset_selection(LokDocument document) {
    if (!is_valid_document(document)) return;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    doc->pClass->resetSelection(doc);
}

void lok_document_set_view_language(LokDocument document, const char* language) {
    if (!is_valid_document(document) || !language) return;
    LibreOfficeKitDocument* doc = (LibreOfficeKitDocument*)document;
    if (LIBREOFFICEKIT_HAS_MEMBER(LibreOfficeKitDocumentClass, setViewLanguage, doc->pClass->nSize)) {
        doc->pClass->setViewLanguage(doc, 0, language);
    }
}

void lok_free_string(char* str) {
    if (str) free(str);
}

static int is_valid_office(LokOffice office) {
    if (!office) return 0;
    LibreOfficeKit* lok = (LibreOfficeKit*)office;
    return lok && lok->pClass;
}

static int is_valid_document(LokDocument document) {
    return document != NULL;
}

void lok_office_register_callback(LokOffice office, lok_callback_t callback, void* data) {
    if (!is_valid_office(office) || !callback) return;
    LibreOfficeKit* lok = (LibreOfficeKit*)office;
    if (LIBREOFFICEKIT_HAS_MEMBER(LibreOfficeKitClass, registerCallback, lok->pClass->nSize)) {
        lok->pClass->registerCallback(lok, (LibreOfficeKitCallback)callback, data);
    }
}
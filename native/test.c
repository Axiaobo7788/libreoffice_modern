#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <stdint.h>
#include "wrapper.h"

static void ensure_dir(const char* path) {
    struct stat st;
    if (stat(path, &st) != 0) mkdir(path, 0755);
}

static int has_prefix(const char* s, const char* pfx) {
    return s && pfx && strncmp(s, pfx, strlen(pfx)) == 0;
}

static const char* strip_known_url_prefix(const char* s) {
    if (!s) return s;
    if (has_prefix(s, "file://")) return s + 7;
    if (has_prefix(s, "vnd.sun.star.pathname:")) return s + 22;
    return s;
}

static void to_vnd_pathname_url(const char* path_or_url, char* out, size_t outsz) {
    const char* fs = strip_known_url_prefix(path_or_url);
    snprintf(out, outsz, "vnd.sun.star.pathname:%s", fs);
}

// Percent-encode for file:// URL (encode all non-unreserved bytes)
static void to_file_url(const char* path, char* out, size_t outsz) {
    static const char* hex = "0123456789ABCDEF";
    size_t oi = 0;
    // Correct prefix: "file://" + "/abs/path" -> "file:///abs/path"
    const char* pfx = "file://";
    size_t pfxlen = strlen(pfx);
    if (outsz > pfxlen) {
        memcpy(out, pfx, pfxlen);
        oi = pfxlen;
    }
    for (const unsigned char* s = (const unsigned char*)path; *s && oi + 4 < outsz; ++s) {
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
    if (oi < outsz) out[oi] = '\0';
}

// Write buffer to a simple PPM file (RGB). LOK tile is RGBA(0) or BGRA(1).
static int write_ppm_rgb(const char* path, const uint8_t* buf, int w, int h, int tile_mode /*0=RGBA,1=BGRA*/) {
    FILE* f = fopen(path, "wb");
    if (!f) return 0;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int i = (y * w + x) * 4;
            uint8_t r, g, b;
            if (tile_mode == 1) { // BGRA
                b = buf[i + 0]; g = buf[i + 1]; r = buf[i + 2];
            } else { // RGBA
                r = buf[i + 0]; g = buf[i + 1]; b = buf[i + 2];
            }
            fputc(r, f); fputc(g, f); fputc(b, f);
        }
    }
    fclose(f);
    return 1;
}

static int file_exists(const char* p) { return access(p, R_OK) == 0; }

static const char* pick_vcl_plugin(const char* inst_fs) {
    static char p_svpl[1024], p_genl[1024], p_gtk3[1024];
    snprintf(p_svpl, sizeof(p_svpl),  "%s/program/libvclplug_svplo.so",  inst_fs);
    snprintf(p_genl, sizeof(p_genl),  "%s/program/libvclplug_genlo.so",  inst_fs);
    snprintf(p_gtk3, sizeof(p_gtk3),  "%s/program/libvclplug_gtk3lo.so", inst_fs);
    if (file_exists(p_svpl))  return "svp";
    if (file_exists(p_genl))  return "gen";
    if (file_exists(p_gtk3))  return "gtk3";
    return NULL;
}

int main() {
    printf("=== Wrapper Test (Unified Env Folder) ===\n\n");

    const char* env_root   = "/home/axiaobo/lo_env";
    const char* inst_fs    = "/home/axiaobo/lo_env/loinst";   // symlink
    const char* profile_fs = "/home/axiaobo/lo_env/profile";  // real dir
    ensure_dir(env_root);
    ensure_dir(profile_fs);

    if (access(inst_fs, F_OK) != 0) {
        fprintf(stderr, "ERROR: symlink missing: %s\n", inst_fs);
        fprintf(stderr, "Create with:\nln -sf \"/home/axiaobo/文档/flutter projects/libre_office_modern/assets/libreoffice/instdir\" %s\n", inst_fs);
        return 1;
    }

    // Env vars
    char ld_path[1024];
    snprintf(ld_path, sizeof(ld_path), "%s/program", inst_fs);
    setenv("LD_LIBRARY_PATH", ld_path, 1);

    char ure_bootstrap[1024];
    snprintf(ure_bootstrap, sizeof(ure_bootstrap),
             "vnd.sun.star.pathname:%s/program/fundamentalrc", inst_fs);
    setenv("URE_BOOTSTRAP", ure_bootstrap, 1);

    const char* vcl = pick_vcl_plugin(inst_fs);
    if (!vcl) {
        fprintf(stderr, "ERROR: no VCL plugin found under %s/program (svp/gen/gtk3)\n", inst_fs);
        return 1;
    }
    setenv("SAL_USE_VCLPLUGIN", vcl, 1);
    printf("Using VCL plugin: %s\n", vcl);

    setenv("OOO_DISABLE_RECOVERY", "1", 1);
    setenv("VCL_HIDE_WINDOWS", "1", 1);
    setenv("LC_NUMERIC", "C", 1);
    setenv("LANG", "en_US.UTF-8", 0);
    setenv("LC_ALL", "en_US.UTF-8", 0);

    // Build URLs
    char install_url[1024];
    snprintf(install_url, sizeof(install_url), "vnd.sun.star.pathname:%s", inst_fs);
    char profile_url[1024];
    snprintf(profile_url, sizeof(profile_url), "vnd.sun.star.pathname:%s", profile_fs);

    printf("Install URL : %s\n", install_url);
    printf("Profile URL : %s\n", profile_url);
    printf("LD_LIBRARY_PATH: %s\n", ld_path);
    printf("URE_BOOTSTRAP  : %s\n\n", ure_bootstrap);

    // Init
    LokOffice office = lok_init(install_url, profile_url);
    if (!office) {
        printf("Init failed.\n");
        return 1;
    }
    printf("Init OK. Office=%p\n", office);

    // Version
    const char* ver = lok_get_version_info(office);
    printf("Version: %s\n", ver ? ver : "(null)");

    // Document test
    printf("\n=== Document Test ===\n");
    const char* doc_hint = getenv("LOK_DOC");
    if (doc_hint && strlen(doc_hint) > 0) {
        // Basic file existence/size check
        FILE* fchk = fopen(doc_hint, "rb");
        if (!fchk) {
            perror("Failed to open DOC (fs path)");
        } else {
            fseek(fchk, 0, SEEK_END);
            long fsz = ftell(fchk);
            fclose(fchk);
            printf("DOC exists. Size: %ld bytes\n", fsz);
        }

        // Try vnd first
        char doc_vnd[2048];
        to_vnd_pathname_url(doc_hint, doc_vnd, sizeof(doc_vnd));
        printf("Loading (vnd): %s\n", doc_vnd);
        LokDocument doc = lok_document_load(office, doc_vnd);

        if (!doc) {
            // Fallback to file:// with percent-encoding
            char doc_file[4096];
            to_file_url(doc_hint, doc_file, sizeof(doc_file));
            printf("vnd failed. Loading (file://): %s\n", doc_file);
            doc = lok_document_load(office, doc_file);
        }

        if (!doc) {
            const char* err = lok_get_error(office);
            printf("Load failed. Error: %s\n", err ? err : "(null)");
        } else {
            printf("Load OK. Doc=%p\n", doc);

            int dtype = lok_document_get_type(doc);
            printf("Type: %d (0=text,1=spreadsheet,2=presentation,3=drawing)\n", dtype);

            int64_t wTwips = 0, hTwips = 0;
            lok_document_get_document_size(doc, &wTwips, &hTwips);
            printf("DOC SIZE TWIPS: %lld x %lld (ratio=%.4f)\n",
                   (long long)wTwips, (long long)hTwips,
                   wTwips > 0 ? (double)hTwips / (double)wTwips : 0.0);

            int parts = lok_document_get_parts(doc);
            int part  = lok_document_get_part(doc);
            printf("Parts: %d, Current: %d\n", parts, part);

            int mode = lok_document_get_tile_mode(doc);
            printf("Tile mode: %d (0=RGBA,1=BGRA)\n", mode);

            const int canvasW = 1024, canvasH = 1024;
            uint8_t* buffer = (uint8_t*)calloc(canvasW * canvasH * 4, 1);
            if (buffer) {
                int tilePosX = 0, tilePosY = 0;

                // 用 twips 文档尺寸决定 tile 的尺寸（简单 clamp）
                int tileW = (wTwips > 12000 ? 12000 : (int)wTwips);
                int tileH = (hTwips > 12000 ? 12000 : (int)hTwips);

                lok_document_paint_tile(doc, buffer, canvasW, canvasH,
                                        tilePosX, tilePosY, tileW, tileH);

                int hasContent = 0;
                for (size_t i = 0; i < (size_t)canvasW * canvasH * 4; ++i) {
                    if (buffer[i] != 0) { hasContent = 1; break; }
                }
                printf("Tile rendered: %s\n", hasContent ? "non-empty" : "blank");

                char out_path[1024];
                snprintf(out_path, sizeof(out_path), "%s/out_tile.ppm", env_root);
                if (write_ppm_rgb(out_path, buffer, canvasW, canvasH, mode)) {
                    printf("Saved tile to: %s\n", out_path);
                } else {
                    printf("Failed to save tile.\n");
                }
                free(buffer);
            }

            // Export to PDF
            char out_pdf[1024];
            snprintf(out_pdf, sizeof(out_pdf), "file:///home/axiaobo/lo_env/out.pdf");
            if (lok_document_save(doc, out_pdf, "pdf")) {
                printf("Saved PDF: %s\n", out_pdf);
            } else {
                printf("Save PDF failed.\n");
            }

            lok_document_destroy(doc);
            printf("Doc destroyed.\n");
        }
    } else {
        printf("Hint: set env LOK_DOC to a document path to test load/render.\n");
        printf("Example: LOK_DOC=\"/path/to/sample.odt\" ./test_wrapper\n");
    }

    // Cleanup
    lok_destroy(office);
    printf("Destroyed.\n");
    return 0;
}
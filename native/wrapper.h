#ifndef LOK_WRAPPER_H
#define LOK_WRAPPER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stddef.h>

/*
 * Opaque handle types to avoid exposing LibreOfficeKit internals.
 * These are FFI-friendly pointers used by higher layers.
 */
typedef void* LokOffice;
typedef void* LokDocument;

/*
 * Callback type for document events.
 * - type: see LibreOfficeKitCallbackType
 * - payload: JSON string (owned by LOK, do not free)
 * - data: user data passed during registration
 */
typedef void (*lok_callback_t)(int type, const char* payload, void* data);

/* ========================================================================== */
/* Initialization                                                             */
/* ========================================================================== */

/*
 * Initialize LibreOfficeKit.
 *
 * install_path:
 *   - Recommended: "vnd.sun.star.pathname:/path/to/instdir"
 *   - Also accepted: "file:///path/to/instdir" or raw filesystem path
 *
 * user_profile_url:
 *   - Same rules as install_path; must point to a writable directory
 *
 * Returns: office handle or NULL on failure.
 */
LokOffice lok_init(const char* install_path, const char* user_profile_url);

/*
 * Destroy LibreOfficeKit instance.
 */
void lok_destroy(LokOffice office);

/*
 * Get last error string from the LOK instance.
 * The returned string is owned by LOK; do not free.
 */
const char* lok_get_error(LokOffice office);

/*
 * Get LOK version information (e.g., "7.6.x").
 * The returned string is owned by LOK; do not free.
 */
const char* lok_get_version_info(LokOffice office);

/* Optional: pre-init headless mode (no-op if symbol missing). */
void lok_pre_init_headless(void);

/* ========================================================================== */
/* Document Operations                                                        */
/* ========================================================================== */

/*
 * Load a document.
 *
 * url:
 *   - Recommended: "vnd.sun.star.pathname:/path/to/file"
 *   - Also accepted: "file:///path/to/file" or raw filesystem path
 *
 * Returns: document handle or NULL on failure.
 */
LokDocument lok_document_load(LokOffice office, const char* url);

/*
 * Destroy a document.
 */
void lok_document_destroy(LokDocument document);

/*
 * Save document to the given URL with specified format (e.g., "odt", "pdf", "docx").
 * Returns 1 on success, 0 on failure.
 */
int lok_document_save(LokDocument document, const char* url, const char* format);

/*
 * Get document type:
 *   0 = text, 1 = spreadsheet, 2 = presentation, 3 = drawing
 */
int lok_document_get_type(LokDocument document);

/*
 * Get number of parts (pages/sheets/slides).
 */
int lok_document_get_parts(LokDocument document);

/*
 * Get current part (0-based).
 */
int lok_document_get_part(LokDocument document);

/*
 * Set current part (0-based).
 */
void lok_document_set_part(LokDocument document, int part);

/*
 * Get part name. Caller must free with lok_free_string().
 */
char* lok_document_get_part_name(LokDocument document, int part);

/*
 * Get document size in twips.
 */
void lok_document_get_document_size(LokDocument document, int64_t* width, int64_t* height);

/* ========================================================================== */
/* Rendering                                                                  */
/* ========================================================================== */

/*
 * Paint a tile into BGRA buffer.
 * - buffer size must be canvas_width * canvas_height * 4 bytes.
 * - tile_pos/tile_size are in twips.
 */
void lok_document_paint_tile(LokDocument document,
                             uint8_t* buffer,
                             int canvas_width,
                             int canvas_height,
                             int tile_pos_x,
                             int tile_pos_y,
                             int tile_width,
                             int tile_height);

/*
 * Get tile rendering mode.
 *   0 = RGBA, 1 = BGRA (depends on LO version/build)
 */
int lok_document_get_tile_mode(LokDocument document);

/* ========================================================================== */
/* Input Events                                                               */
/* ========================================================================== */

/*
 * Post mouse event:
 *   type: 0=DOWN, 1=UP, 2=MOVE
 *   x,y: coordinates in twips
 *   count: click count
 *   buttons/modifier: bitmasks
 */
void lok_document_post_mouse_event(LokDocument document,
                                   int type, int x, int y,
                                   int count, int buttons, int modifier);

/*
 * Post key event:
 *   type: 0=PRESS, 1=RELEASE
 *   char_code/key_code: platform-dependent codes
 */
void lok_document_post_key_event(LokDocument document,
                                 int type, int char_code, int key_code);

/* ========================================================================== */
/* UNO Commands                                                               */
/* ========================================================================== */

/*
 * Post UNO command.
 * - command: e.g., ".uno:Bold"
 * - arguments: JSON or NULL
 * - notify_when_finished: non-zero to receive completion callback
 */
void lok_document_post_uno_command(LokDocument document,
                                   const char* command,
                                   const char* arguments,
                                   int notify_when_finished);

/*
 * Get command values (JSON). Caller must free with lok_free_string().
 */
char* lok_document_get_command_values(LokDocument document, const char* command);

/* ========================================================================== */
/* Callbacks                                                                  */
/* ========================================================================== */

/*
 * Register document event callback.
 */
void lok_document_register_callback(LokDocument document, lok_callback_t callback, void* data);

/*
 * Register a global callback on the LibreOfficeKit instance.
 */
void lok_office_register_callback(LokOffice office, lok_callback_t callback, void* data);

/* ========================================================================== */
/* Text Selection                                                             */
/* ========================================================================== */

/*
 * Get text selection in the requested MIME type.
 * Returns allocated string; caller must free with lok_free_string().
 * If used_mime_type is not NULL, it may receive the actual MIME type used.
 */
char* lok_document_get_text_selection(LokDocument document,
                                      const char* mime_type,
                                      char** used_mime_type);

/*
 * Paste data into document. Returns 1 on success, 0 on failure.
 */
int lok_document_paste(LokDocument document,
                       const char* mime_type,
                       const char* data,
                       size_t data_size);

/*
 * Set text selection by position/type.
 */
void lok_document_set_text_selection(LokDocument document, int type, int x, int y);

/*
 * Reset current selection.
 */
void lok_document_reset_selection(LokDocument document);

/* ========================================================================== */
/* Language                                                                   */
/* ========================================================================== */

/*
 * Set UI/view language (e.g., "en-US", "zh-CN").
 */
void lok_document_set_view_language(LokDocument document, const char* language);

/* ========================================================================== */
/* Utility                                                                    */
/* ========================================================================== */

/*
 * Free strings returned by functions in this wrapper (not LOK-owned strings).
 */
void lok_free_string(char* str);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LOK_WRAPPER_H */
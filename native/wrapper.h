#ifndef LOK_WRAPPER_H
#define LOK_WRAPPER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void* LokOffice;
typedef void* LokDocument;

/** callback type for office/document events */
typedef void (*lok_callback_t)(int type, const char* payload, void* data);

/**
 * Initialize LibreOfficeKit.
 * install_path/profile_url are vnd.sun.star.pathname: URLs.
 */
LokOffice lok_init(const char* install_path, const char* user_profile_url);
/** Destroy office. */
void lok_destroy(LokOffice office);
/** Get version info JSON string. */
const char* lok_get_version_info(LokOffice office);
/** Get last error string (if any). */
const char* lok_get_error(LokOffice office);

/** Load a document from URL/path. */
LokDocument lok_document_load(LokOffice office, const char* url);
/** Destroy/unload a document. */
void lok_document_destroy(LokDocument document);

/** Document type: 0=text,1=spreadsheet,2=presentation,3=drawing. */
int lok_document_get_type(LokDocument document);

/** Get number of parts (pages/sheets). */
int lok_document_get_parts(LokDocument document);
/** Get current part index. */
int lok_document_get_part(LokDocument document);
/** Set current part index. */
void lok_document_set_part(LokDocument document, int part);
/** Get part name. Caller must free with lok_free_string. */
char* lok_document_get_part_name(LokDocument document, int part);

/** Get document size in twips (width/height). */
void lok_document_get_document_size(LokDocument document,
                                    int64_t* width,
                                    int64_t* height);

/** Get tile mode: 0=RGBA,1=BGRA. */
int lok_document_get_tile_mode(LokDocument document);

/**
 * Paint a tile into BGRA/RGBA buffer.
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

/** Save document to URL with given format (e.g. "pdf"). */
int lok_document_save(LokDocument document,
                      const char* url,
                      const char* format);

/** Post mouse event (twips coordinates). */
void lok_document_post_mouse_event(LokDocument document,
                                   int type,
                                   int x,
                                   int y,
                                   int count,
                                   int buttons,
                                   int modifier);

/** Post key event. */
void lok_document_post_key_event(LokDocument document,
                                 int type,
                                 int charCode,
                                 int keyCode);

/** Post UNO command (JSON arguments). */
void lok_document_post_uno_command(LokDocument document,
                                   const char* command,
                                   const char* arguments,
                                   int notifyWhenFinished);

/** Get UNO command values as JSON string (e.g. ".uno:AllPageSize").
 *  Caller must free with lok_free_string.
 */
char* lok_document_get_command_values(LokDocument document,
                                      const char* command);

/** Get text selection with given MIME. Caller must free with lok_free_string. */
char* lok_document_get_text_selection(LokDocument document,
                                      const char* mime_type,
                                      char** used_mime_type);

/** Paste into document. Data is UTF-8 string, size is bytes (incl. terminator). */
int lok_document_paste(LokDocument document,
                       const char* mime_type,
                       const char* data,
                       int size);

/** Register a callback for document events. */
void lok_document_register_callback(LokDocument document,
                                    lok_callback_t callback,
                                    void* data);

/** Register a callback for office-wide events. */
void lok_office_register_callback(LokOffice office,
                                  lok_callback_t callback,
                                  void* data);

/** Free strings returned by wrapper (get_part_name/get_text_selection/... ). */
void lok_free_string(char* str);

/* ========================================================================== */
/* Client View / Zoom                                                         */
/* ========================================================================== */

/** Thin wrapper over LibreOfficeKitDocument::setClientZoom(). */
void lok_document_set_client_zoom(LokDocument document,
                                  int tile_pixel_width,
                                  int tile_pixel_height,
                                  int tile_twip_width,
                                  int tile_twip_height);

/** Thin wrapper over LibreOfficeKitDocument::setClientVisibleArea(). */
void lok_document_set_client_visible_area(LokDocument document,
                                          int x,
                                          int y,
                                          int width,
                                          int height);

#ifdef __cplusplus
}
#endif

#endif // LOK_WRAPPER_H
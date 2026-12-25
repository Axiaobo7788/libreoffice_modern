#pragma once

#include <LibreOfficeKit/LibreOfficeKit.h>
#include <LibreOfficeKit/LibreOfficeKitEnums.h>

// Unstable ABI. A slot existing at an offset does not identify the function.
namespace lm {
#ifdef LM_STOCK_LOK26
static_assert(sizeof(LibreOfficeKitClass) == 216);
static_assert(sizeof(LibreOfficeKitDocumentClass) == 672);
static_assert(offsetof(LibreOfficeKitDocumentClass, setAccessibilityState) == 552);
static_assert(offsetof(LibreOfficeKitDocumentClass, getA11yFocusedParagraph) == 560);
static_assert(offsetof(LibreOfficeKitDocumentClass, getA11yCaretPosition) == 568);
static_assert(offsetof(LibreOfficeKitDocumentClass, applyWriterCharacterFormat) == 632);
static_assert(offsetof(LibreOfficeKitDocumentClass, getWriterCharacterState) == 640);
static_assert(offsetof(LibreOfficeKitDocumentClass, getWriterCurrentFieldState) == 648);
static_assert(offsetof(LibreOfficeKitDocumentClass, updateWriterCurrentField) == 656);
static_assert(offsetof(LibreOfficeKitDocumentClass, getWriterVisiblePageGeometry) == 664);
inline constexpr bool lokSupportsJsDialog(const LibreOfficeKitDocument *) {
  return false;
}
inline constexpr bool lokIsJsDialog(int) { return false; }
#else
static_assert(sizeof(LibreOfficeKitClass) == 208);
static_assert(sizeof(LibreOfficeKitDocumentClass) == 640);
static_assert(offsetof(LibreOfficeKitDocumentClass, setAccessibilityState) == 560);
static_assert(offsetof(LibreOfficeKitDocumentClass, getA11yFocusedParagraph) == 568);
static_assert(offsetof(LibreOfficeKitDocumentClass, getA11yCaretPosition) == 576);
inline bool lokSupportsJsDialog(const LibreOfficeKitDocument *doc) {
  return doc && doc->pClass && LIBREOFFICEKIT_DOCUMENT_HAS(doc, sendDialogEvent)
         && doc->pClass->sendDialogEvent;
}
inline constexpr bool lokIsJsDialog(int type) { return type == LOK_CALLBACK_JSDIALOG; }
#endif

// Only the legacy oracle has a transport. Reject before opening a dialog;
// this last check also protects asynchronous close/response paths.
inline void lokSendDialogEvent(LibreOfficeKitDocument *doc,
                               unsigned long long window, const char *event) {
#ifndef LM_STOCK_LOK26
  if (lokSupportsJsDialog(doc))
    doc->pClass->sendDialogEvent(doc, window, event);
#else
  (void)doc;
  (void)window;
  (void)event;
#endif
}
} // namespace lm

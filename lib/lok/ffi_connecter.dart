// Dart
import 'dart:ffi';
import 'package:ffi/ffi.dart';

typedef LokOffice = Pointer<Void>;
typedef LokDocument = Pointer<Void>;

// ===== C (native) signatures =====
typedef _LokInitC =
    Pointer<Void> Function(
      Pointer<Utf8> installUrl,
      Pointer<Utf8> userProfileUrl,
    );
typedef _LokDestroyC = Void Function(Pointer<Void> office);
typedef _LokGetErrorC = Pointer<Utf8> Function(Pointer<Void> office);
typedef _LokGetVersionInfoC = Pointer<Utf8> Function(Pointer<Void> office);
typedef _LokPreInitHeadlessC = Void Function();

typedef _DocLoadC =
    Pointer<Void> Function(Pointer<Void> office, Pointer<Utf8> urlOrPath);
typedef _DocDestroyC = Void Function(Pointer<Void> doc);
typedef _DocSaveC =
    Int32 Function(Pointer<Void> doc, Pointer<Utf8> url, Pointer<Utf8> format);
typedef _DocGetTypeC = Int32 Function(Pointer<Void> doc);
typedef _DocGetPartsC = Int32 Function(Pointer<Void> doc);
typedef _DocGetPartC = Int32 Function(Pointer<Void> doc);
typedef _DocSetPartC = Void Function(Pointer<Void> doc, Int32 part);
typedef _DocGetPartNameC =
    Pointer<Utf8> Function(Pointer<Void> doc, Int32 part);
typedef _DocGetSizeC =
    Void Function(
      Pointer<Void> doc,
      Pointer<Int64> wTwips,
      Pointer<Int64> hTwips,
    );
typedef _DocGetTileModeC = Int32 Function(Pointer<Void> doc);
typedef _DocPaintTileC =
    Void Function(
      Pointer<Void> doc,
      Pointer<Uint8> buffer,
      Int32 canvasW,
      Int32 canvasH,
      Int32 tilePosX,
      Int32 tilePosY,
      Int32 tileW,
      Int32 tileH,
    );

typedef _DocPostMouseEventC =
    Void Function(
      Pointer<Void> doc,
      Int32 type,
      Int32 xTwips,
      Int32 yTwips,
      Int32 count,
      Int32 buttons,
      Int32 modifier,
    );
typedef _DocPostKeyEventC =
    Void Function(Pointer<Void> doc, Int32 type, Int32 charCode, Int32 keyCode);

typedef _DocPostUnoCommandC =
    Void Function(
      Pointer<Void> doc,
      Pointer<Utf8> command,
      Pointer<Utf8> argsJson,
      Int32 notify,
    );
typedef _DocGetCommandValuesC =
    Pointer<Utf8> Function(Pointer<Void> doc, Pointer<Utf8> command);

// callback
typedef CallbackFunctionC =
    Void Function(Int32 type, Pointer<Utf8> payload, Pointer<Void> data);
typedef _DocRegisterCallbackC =
    Void Function(
      Pointer<Void> doc,
      Pointer<NativeFunction<CallbackFunctionC>> cb,
      Pointer<Void> data,
    );
typedef _OfficeRegisterCallbackC =
    Void Function(
      Pointer<Void> office,
      Pointer<NativeFunction<CallbackFunctionC>> cb,
      Pointer<Void> data,
    );

// clipboard/selection
typedef _DocGetTextSelectionC =
    Pointer<Utf8> Function(
      Pointer<Void> doc,
      Pointer<Utf8> mime,
      Pointer<Pointer<Utf8>> usedMimeOut,
    );
typedef _DocPasteC =
    Int32 Function(
      Pointer<Void> doc,
      Pointer<Utf8> mime,
      Pointer<Utf8> data,
      Uint64 size,
    );
typedef _DocSetTextSelectionC =
    Void Function(Pointer<Void> doc, Int32 type, Int32 xTwips, Int32 yTwips);
typedef _DocResetSelectionC = Void Function(Pointer<Void> doc);
typedef _DocSetViewLanguageC =
    Void Function(Pointer<Void> doc, Pointer<Utf8> lang);

// memory helpers
typedef _LokFreeStringC = Void Function(Pointer<Utf8> str);

// ===== Dart (managed) signatures =====
typedef _LokInitDart = Pointer<Void> Function(Pointer<Utf8>, Pointer<Utf8>);
typedef _LokDestroyDart = void Function(Pointer<Void>);
typedef _LokGetErrorDart = Pointer<Utf8> Function(Pointer<Void>);
typedef _LokGetVersionInfoDart = Pointer<Utf8> Function(Pointer<Void>);
typedef _LokPreInitHeadlessDart = void Function();

typedef _DocLoadDart = Pointer<Void> Function(Pointer<Void>, Pointer<Utf8>);
typedef _DocDestroyDart = void Function(Pointer<Void>);
typedef _DocSaveDart =
    int Function(Pointer<Void>, Pointer<Utf8>, Pointer<Utf8>);
typedef _DocGetTypeDart = int Function(Pointer<Void>);
typedef _DocGetPartsDart = int Function(Pointer<Void>);
typedef _DocGetPartDart = int Function(Pointer<Void>);
typedef _DocSetPartDart = void Function(Pointer<Void>, int);
typedef _DocGetPartNameDart = Pointer<Utf8> Function(Pointer<Void>, int);
typedef _DocGetSizeDart =
    void Function(Pointer<Void>, Pointer<Int64>, Pointer<Int64>);
typedef _DocGetTileModeDart = int Function(Pointer<Void>);
typedef _DocPaintTileDart =
    void Function(Pointer<Void>, Pointer<Uint8>, int, int, int, int, int, int);

typedef _DocPostMouseEventDart =
    void Function(Pointer<Void>, int, int, int, int, int, int);
typedef _DocPostKeyEventDart = void Function(Pointer<Void>, int, int, int);

typedef _DocPostUnoCommandDart =
    void Function(Pointer<Void>, Pointer<Utf8>, Pointer<Utf8>, int);
typedef _DocGetCommandValuesDart =
    Pointer<Utf8> Function(Pointer<Void>, Pointer<Utf8>);

typedef _DocRegisterCallbackDart =
    void Function(
      Pointer<Void>,
      Pointer<NativeFunction<CallbackFunctionC>>,
      Pointer<Void>,
    );
typedef _OfficeRegisterCallbackDart =
    void Function(
      Pointer<Void>,
      Pointer<NativeFunction<CallbackFunctionC>>,
      Pointer<Void>,
    );

typedef _DocGetTextSelectionDart =
    Pointer<Utf8> Function(
      Pointer<Void>,
      Pointer<Utf8>,
      Pointer<Pointer<Utf8>>,
    );
typedef _DocPasteDart =
    int Function(Pointer<Void>, Pointer<Utf8>, Pointer<Utf8>, int);
typedef _DocSetTextSelectionDart = void Function(Pointer<Void>, int, int, int);
typedef _DocResetSelectionDart = void Function(Pointer<Void>);
typedef _DocSetViewLanguageDart = void Function(Pointer<Void>, Pointer<Utf8>);

typedef _LokFreeStringDart = void Function(Pointer<Utf8>);

class LokFFI {
  LokFFI._();

  static DynamicLibrary? _lib;
  static bool _inited = false;

  // function pointers
  static late final _LokInitDart lokInit;
  static late final _LokDestroyDart lokDestroy;
  static late final _LokGetErrorDart lokGetError;
  static late final _LokGetVersionInfoDart lokGetVersionInfo;
  static late final _LokPreInitHeadlessDart lokPreInitHeadless;

  static late final _DocLoadDart docLoad;
  static late final _DocDestroyDart docDestroy;
  static late final _DocSaveDart docSave;
  static late final _DocGetTypeDart docGetType;
  static late final _DocGetPartsDart docGetParts;
  static late final _DocGetPartDart docGetPart;
  static late final _DocSetPartDart docSetPart;
  static late final _DocGetPartNameDart docGetPartName;
  static late final _DocGetSizeDart docGetSize;
  static late final _DocGetTileModeDart docGetTileMode;
  static late final _DocPaintTileDart docPaintTile;

  static late final _DocPostMouseEventDart docPostMouseEvent;
  static late final _DocPostKeyEventDart docPostKeyEvent;

  static late final _DocPostUnoCommandDart docPostUnoCommand;
  static late final _DocGetCommandValuesDart docGetCommandValues;

  static late final _DocRegisterCallbackDart docRegisterCallback;
  static late final _OfficeRegisterCallbackDart officeRegisterCallback;

  static late final _DocGetTextSelectionDart docGetTextSelection;
  static late final _DocPasteDart docPaste;
  static late final _DocSetTextSelectionDart docSetTextSelection;
  static late final _DocResetSelectionDart docResetSelection;
  static late final _DocSetViewLanguageDart docSetViewLanguage;

  static late final _LokFreeStringDart lokFreeString;

  static void initFrom(DynamicLibrary lib) {
    if (_inited) return;
    _lib = lib;

    // Office lifecycle
    lokInit = lib.lookupFunction<_LokInitC, _LokInitDart>('lok_init');
    lokDestroy = lib.lookupFunction<_LokDestroyC, _LokDestroyDart>(
      'lok_destroy',
    );
    lokGetError = lib.lookupFunction<_LokGetErrorC, _LokGetErrorDart>(
      'lok_get_error',
    );
    lokGetVersionInfo = lib
        .lookupFunction<_LokGetVersionInfoC, _LokGetVersionInfoDart>(
          'lok_get_version_info',
        );

    // Optional pre-init (safe if missing handled by wrapper logging)
    try {
      lokPreInitHeadless = lib
          .lookupFunction<_LokPreInitHeadlessC, _LokPreInitHeadlessDart>(
            'lok_pre_init_headless',
          );
    } catch (_) {
      // provide a no-op if symbol absent
      lokPreInitHeadless = () {};
    }

    // Document ops
    docLoad = lib.lookupFunction<_DocLoadC, _DocLoadDart>('lok_document_load');
    docDestroy = lib.lookupFunction<_DocDestroyC, _DocDestroyDart>(
      'lok_document_destroy',
    );
    docSave = lib.lookupFunction<_DocSaveC, _DocSaveDart>('lok_document_save');
    docGetType = lib.lookupFunction<_DocGetTypeC, _DocGetTypeDart>(
      'lok_document_get_type',
    );
    docGetParts = lib.lookupFunction<_DocGetPartsC, _DocGetPartsDart>(
      'lok_document_get_parts',
    );
    docGetPart = lib.lookupFunction<_DocGetPartC, _DocGetPartDart>(
      'lok_document_get_part',
    );
    docSetPart = lib.lookupFunction<_DocSetPartC, _DocSetPartDart>(
      'lok_document_set_part',
    );
    docGetPartName = lib.lookupFunction<_DocGetPartNameC, _DocGetPartNameDart>(
      'lok_document_get_part_name',
    );
    docGetSize = lib.lookupFunction<_DocGetSizeC, _DocGetSizeDart>(
      'lok_document_get_document_size',
    );
    docGetTileMode = lib.lookupFunction<_DocGetTileModeC, _DocGetTileModeDart>(
      'lok_document_get_tile_mode',
    );
    docPaintTile = lib.lookupFunction<_DocPaintTileC, _DocPaintTileDart>(
      'lok_document_paint_tile',
    );

    // Events
    docPostMouseEvent = lib
        .lookupFunction<_DocPostMouseEventC, _DocPostMouseEventDart>(
          'lok_document_post_mouse_event',
        );
    docPostKeyEvent = lib
        .lookupFunction<_DocPostKeyEventC, _DocPostKeyEventDart>(
          'lok_document_post_key_event',
        );

    // UNO
    docPostUnoCommand = lib
        .lookupFunction<_DocPostUnoCommandC, _DocPostUnoCommandDart>(
          'lok_document_post_uno_command',
        );
    docGetCommandValues = lib
        .lookupFunction<_DocGetCommandValuesC, _DocGetCommandValuesDart>(
          'lok_document_get_command_values',
        );

    // Callbacks
    docRegisterCallback = lib
        .lookupFunction<_DocRegisterCallbackC, _DocRegisterCallbackDart>(
          'lok_document_register_callback',
        );
    officeRegisterCallback = lib
        .lookupFunction<_OfficeRegisterCallbackC, _OfficeRegisterCallbackDart>(
          'lok_office_register_callback',
        );

    // Selection/clipboard
    docGetTextSelection = lib
        .lookupFunction<_DocGetTextSelectionC, _DocGetTextSelectionDart>(
          'lok_document_get_text_selection',
        );
    docPaste = lib.lookupFunction<_DocPasteC, _DocPasteDart>(
      'lok_document_paste',
    );
    docSetTextSelection = lib
        .lookupFunction<_DocSetTextSelectionC, _DocSetTextSelectionDart>(
          'lok_document_set_text_selection',
        );
    docResetSelection = lib
        .lookupFunction<_DocResetSelectionC, _DocResetSelectionDart>(
          'lok_document_reset_selection',
        );
    docSetViewLanguage = lib
        .lookupFunction<_DocSetViewLanguageC, _DocSetViewLanguageDart>(
          'lok_document_set_view_language',
        );

    // memory
    lokFreeString = lib.lookupFunction<_LokFreeStringC, _LokFreeStringDart>(
      'lok_free_string',
    );

    _inited = true;
  }

  static DynamicLibrary openWrapper([String? path]) {
    if (path != null && path.isNotEmpty) {
      return DynamicLibrary.open(path);
    }
    return DynamicLibrary.open('liblok_wrapper.so');
  }

  static bool get isInitialized => _inited;
}

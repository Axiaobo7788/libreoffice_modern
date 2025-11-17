// Dart
// filepath: /home/axiaobo/文档/flutter projects/libre_office_modern/lib/lok/ffi_connecter.dart

import 'dart:ffi';
import 'dart:io';
import 'package:ffi/ffi.dart';

typedef LokOffice = Pointer<Void>;
typedef LokDocument = Pointer<Void>;

// C typedefs
typedef _LokInitC = LokOffice Function(Pointer<Utf8>, Pointer<Utf8>);
typedef _LokDestroyC = Void Function(LokOffice);
typedef _LokGetVersionInfoC = Pointer<Utf8> Function(LokOffice);
typedef _LokGetErrorC = Pointer<Utf8> Function(LokOffice);

typedef _DocLoadC = LokDocument Function(LokOffice, Pointer<Utf8>);
typedef _DocDestroyC = Void Function(LokDocument);
typedef _DocGetTypeC = Int32 Function(LokDocument);
typedef _DocGetPartsC = Int32 Function(LokDocument);
typedef _DocGetPartC = Int32 Function(LokDocument);
typedef _DocSetPartC = Void Function(LokDocument, Int32);
typedef _DocGetPartNameC = Pointer<Utf8> Function(LokDocument, Int32);

typedef _DocGetSizeC =
    Void Function(LokDocument, Pointer<Int64>, Pointer<Int64>);
typedef _DocGetTileModeC = Int32 Function(LokDocument);

typedef _DocPaintTileC =
    Void Function(
      LokDocument,
      Pointer<Uint8>,
      Int32,
      Int32,
      Int32,
      Int32,
      Int32,
      Int32,
    );

typedef _DocPostMouseEventC =
    Void Function(LokDocument, Int32, Int32, Int32, Int32, Int32, Int32);
typedef _DocPostKeyEventC = Void Function(LokDocument, Int32, Int32, Int32);

typedef _DocPostUnoCommandC =
    Void Function(LokDocument, Pointer<Utf8>, Pointer<Utf8>, Int32);

// 新增：getCommandValues
typedef _DocGetCommandValuesC =
    Pointer<Utf8> Function(LokDocument, Pointer<Utf8>);

typedef _DocGetTextSelectionC =
    Pointer<Utf8> Function(LokDocument, Pointer<Utf8>, Pointer<Pointer<Utf8>>);

typedef _DocPasteC =
    Int32 Function(LokDocument, Pointer<Utf8>, Pointer<Utf8>, Int32);

typedef _DocSaveC = Int32 Function(LokDocument, Pointer<Utf8>, Pointer<Utf8>);

typedef _LokFreeStringC = Void Function(Pointer<Utf8>);

// 新增：client zoom / visible area
typedef _DocSetClientZoomC =
    Void Function(LokDocument, Int32, Int32, Int32, Int32);
typedef _DocSetClientVisibleAreaC =
    Void Function(LokDocument, Int32, Int32, Int32, Int32);

// Dart typedefs
typedef _LokInitDart = LokOffice Function(Pointer<Utf8>, Pointer<Utf8>);
typedef _LokDestroyDart = void Function(LokOffice);
typedef _LokGetVersionInfoDart = Pointer<Utf8> Function(LokOffice);
typedef _LokGetErrorDart = Pointer<Utf8> Function(LokOffice);

typedef _DocLoadDart = LokDocument Function(LokOffice, Pointer<Utf8>);
typedef _DocDestroyDart = void Function(LokDocument);
typedef _DocGetTypeDart = int Function(LokDocument);
typedef _DocGetPartsDart = int Function(LokDocument);
typedef _DocGetPartDart = int Function(LokDocument);
typedef _DocSetPartDart = void Function(LokDocument, int);
typedef _DocGetPartNameDart = Pointer<Utf8> Function(LokDocument, int);

typedef _DocGetSizeDart =
    void Function(LokDocument, Pointer<Int64>, Pointer<Int64>);
typedef _DocGetTileModeDart = int Function(LokDocument);

typedef _DocPaintTileDart =
    void Function(LokDocument, Pointer<Uint8>, int, int, int, int, int, int);

typedef _DocPostMouseEventDart =
    void Function(LokDocument, int, int, int, int, int, int);
typedef _DocPostKeyEventDart = void Function(LokDocument, int, int, int);

typedef _DocPostUnoCommandDart =
    void Function(LokDocument, Pointer<Utf8>, Pointer<Utf8>, int);

// 新增 Dart typedef
typedef _DocGetCommandValuesDart =
    Pointer<Utf8> Function(LokDocument, Pointer<Utf8>);

typedef _DocGetTextSelectionDart =
    Pointer<Utf8> Function(LokDocument, Pointer<Utf8>, Pointer<Pointer<Utf8>>);

typedef _DocPasteDart =
    int Function(LokDocument, Pointer<Utf8>, Pointer<Utf8>, int);

typedef _DocSaveDart = int Function(LokDocument, Pointer<Utf8>, Pointer<Utf8>);

typedef _LokFreeStringDart = void Function(Pointer<Utf8>);

// 新增 Dart typedefs
typedef _DocSetClientZoomDart = void Function(LokDocument, int, int, int, int);
typedef _DocSetClientVisibleAreaDart =
    void Function(LokDocument, int, int, int, int);

class LokFFI {
  LokFFI._();

  // dynamic lib open
  static DynamicLibrary openWrapper([String? path]) {
    final libPath =
        path ??
        (Platform.isLinux
            ? 'liblok_wrapper.so'
            : Platform.isMacOS
            ? 'liblok_wrapper.dylib'
            : 'lok_wrapper.dll');
    return DynamicLibrary.open(libPath);
  }

  // function pointers
  static late final _LokInitDart lokInit;
  static late final _LokDestroyDart lokDestroy;
  static late final _LokGetVersionInfoDart lokGetVersionInfo;
  static late final _LokGetErrorDart lokGetError;

  static late final _DocLoadDart docLoad;
  static late final _DocDestroyDart docDestroy;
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

  // 新增：getCommandValues
  static late final _DocGetCommandValuesDart docGetCommandValues;

  static late final _DocGetTextSelectionDart docGetTextSelection;

  static late final _DocPasteDart docPaste;
  static late final _DocSaveDart docSave;
  static late final _LokFreeStringDart lokFreeString;

  // 新增
  static late final _DocSetClientZoomDart docSetClientZoom;
  static late final _DocSetClientVisibleAreaDart docSetClientVisibleArea;

  static void initFrom(DynamicLibrary lib) {
    lokInit = lib.lookupFunction<_LokInitC, _LokInitDart>('lok_init');
    lokDestroy = lib.lookupFunction<_LokDestroyC, _LokDestroyDart>(
      'lok_destroy',
    );
    lokGetVersionInfo = lib
        .lookupFunction<_LokGetVersionInfoC, _LokGetVersionInfoDart>(
          'lok_get_version_info',
        );
    lokGetError = lib.lookupFunction<_LokGetErrorC, _LokGetErrorDart>(
      'lok_get_error',
    );

    docLoad = lib.lookupFunction<_DocLoadC, _DocLoadDart>('lok_document_load');
    docDestroy = lib.lookupFunction<_DocDestroyC, _DocDestroyDart>(
      'lok_document_destroy',
    );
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

    docPostMouseEvent = lib
        .lookupFunction<_DocPostMouseEventC, _DocPostMouseEventDart>(
          'lok_document_post_mouse_event',
        );
    docPostKeyEvent = lib
        .lookupFunction<_DocPostKeyEventC, _DocPostKeyEventDart>(
          'lok_document_post_key_event',
        );
    docPostUnoCommand = lib
        .lookupFunction<_DocPostUnoCommandC, _DocPostUnoCommandDart>(
          'lok_document_post_uno_command',
        );

    // 新增：getCommandValues
    docGetCommandValues = lib
        .lookupFunction<_DocGetCommandValuesC, _DocGetCommandValuesDart>(
          'lok_document_get_command_values',
        );
    docGetTextSelection = lib
        .lookupFunction<_DocGetTextSelectionC, _DocGetTextSelectionDart>(
          'lok_document_get_text_selection',
        );
    docPaste = lib.lookupFunction<_DocPasteC, _DocPasteDart>(
      'lok_document_paste',
    );
    docSave = lib.lookupFunction<_DocSaveC, _DocSaveDart>('lok_document_save');
    lokFreeString = lib.lookupFunction<_LokFreeStringC, _LokFreeStringDart>(
      'lok_free_string',
    );

    // 新增
    docSetClientZoom = lib
        .lookupFunction<_DocSetClientZoomC, _DocSetClientZoomDart>(
          'lok_document_set_client_zoom',
        );
    docSetClientVisibleArea = lib
        .lookupFunction<
          _DocSetClientVisibleAreaC,
          _DocSetClientVisibleAreaDart
        >('lok_document_set_client_visible_area');
  }
}

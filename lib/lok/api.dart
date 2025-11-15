import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';
import 'dart:convert' show utf8;
import 'package:ffi/ffi.dart';
import 'package:flutter/foundation.dart';
import 'ffi_connecter.dart';
import 'loader.dart';

typedef DocumentCallback = void Function(int type, String payload);

class LibreOfficeKit {
  LibreOfficeKit._();

  static LokOffice? _office;
  static bool _initialized = false;

  // keep native callback pointer alive
  static final Pointer<NativeFunction<CallbackFunctionC>> _docCbPtr =
      Pointer.fromFunction<CallbackFunctionC>(_docCallbackTrampoline);
  static final Pointer<NativeFunction<CallbackFunctionC>> _officeCbPtr =
      Pointer.fromFunction<CallbackFunctionC>(_officeCallbackTrampoline);

  // doc callback registry
  static final Map<int, DocumentCallback> _docCallbacks = {};
  static DocumentCallback? _officeCallback;

  static Future<void> initialize({
    required String instdirPath,
    String? wrapperLibPath,
    String? userProfilePath,
  }) async {
    if (_initialized) return;
    await LibreOfficeLoader.setupEnvironment(instdirPath);

    final lib = LokFFI.openWrapper(wrapperLibPath);
    LokFFI.initFrom(lib);

    try {
      LokFFI.lokPreInitHeadless();
    } catch (_) {}

    final installUrl = 'vnd.sun.star.pathname:$instdirPath'.toNativeUtf8();
    final profileFs =
        userProfilePath ??
        Directory.systemTemp.createTempSync('lo_profile_').path;
    final profileUrl = 'vnd.sun.star.pathname:$profileFs'.toNativeUtf8();

    _office = LokFFI.lokInit(installUrl, profileUrl);
    malloc.free(installUrl);
    malloc.free(profileUrl);

    if (_office == nullptr) {
      final errPtr = LokFFI.lokGetError(_office ?? Pointer.fromAddress(0));
      final err = (errPtr == nullptr)
          ? 'LOK init failed'
          : errPtr.toDartString();
      debugPrint('[LOK] ❌ $err');
      throw Exception(err);
    }

    // Do NOT register native→Dart callbacks directly.
    // LOK triggers callbacks from worker threads, which crashes Dart VM.
    // We'll reintroduce callbacks via native event queue + Dart polling.
    // LokFFI.officeRegisterCallback(_office!, _officeCbPtr, nullptr);

    final verPtr = LokFFI.lokGetVersionInfo(_office!);
    final ver = verPtr == nullptr ? 'Unknown' : verPtr.toDartString();
    debugPrint('[LOK] ✓ Initialized. Version: $ver');
    _initialized = true;
  }

  static String getVersionInfo() {
    if (!_initialized || _office == null || _office == nullptr) return '';
    final p = LokFFI.lokGetVersionInfo(_office!);
    return p == nullptr ? '' : p.toDartString();
  }

  static bool exportPdf(Document doc, String outputUrl) {
    return doc.save(outputUrl, format: 'pdf');
  }

  static void dispose() {
    if (_office != null && _office != nullptr) {
      LokFFI.lokDestroy(_office!);
    }
    _office = null;
    _initialized = false;
  }

  static bool get isInitialized => _initialized;

  static void registerOfficeCallback(DocumentCallback cb) {
    // Store for future polling-based callback delivery.
    _officeCallback = cb;
  }

  // Document API
  static Document openDocument(String urlOrPath) {
    if (!_initialized || _office == null || _office == nullptr) {
      throw Exception('LibreOfficeKit is not initialized');
    }
    final cUrl = urlOrPath.toNativeUtf8();
    final docPtr = LokFFI.docLoad(_office!, cUrl);
    malloc.free(cUrl);
    if (docPtr == nullptr) {
      throw Exception('Failed to load document: $urlOrPath');
    }
    // Do NOT register document callback for now (see note above).
    return Document._(docPtr);
  }

  // Trampolines
  static void _docCallbackTrampoline(
    int type,
    Pointer<Utf8> payload,
    Pointer<Void> data,
  ) {
    try {
      final key = data.address;
      final cb = _docCallbacks[key];
      if (cb != null) {
        final msg = payload == nullptr ? '' : payload.toDartString();
        cb(type, msg);
      }
    } catch (_) {}
  }

  static void _officeCallbackTrampoline(
    int type,
    Pointer<Utf8> payload,
    Pointer<Void> data,
  ) {
    try {
      final msg = payload == nullptr ? '' : payload.toDartString();
      _officeCallback?.call(type, msg);
    } catch (_) {}
  }
}

class Document {
  final LokDocument handle;
  Document._(this.handle);

  void registerCallback(DocumentCallback cb) {
    // Store for future polling-based callback delivery.
    LibreOfficeKit._docCallbacks[handle.address] = cb;
  }

  void close() {
    LibreOfficeKit._docCallbacks.remove(handle.address);
    LokFFI.docDestroy(handle);
  }

  int get type => LokFFI.docGetType(handle);
  int get parts => LokFFI.docGetParts(handle);
  int get part => LokFFI.docGetPart(handle);
  set part(int p) => LokFFI.docSetPart(handle, p);

  String getPartName(int p) {
    final ptr = LokFFI.docGetPartName(handle, p);
    if (ptr == nullptr) return '';
    final s = ptr.toDartString();
    // wrapper文档说明：使用 lok_free_string 释放我们返回的字符串
    LokFFI.lokFreeString(ptr);
    return s;
  }

  ({int wTwips, int hTwips}) getSizeTwips() {
    final pw = malloc<Int64>();
    final ph = malloc<Int64>();
    try {
      LokFFI.docGetSize(handle, pw, ph);
      return (wTwips: pw.value, hTwips: ph.value);
    } finally {
      malloc.free(pw);
      malloc.free(ph);
    }
  }

  int get tileMode => LokFFI.docGetTileMode(handle); // 0=RGBA,1=BGRA

  void postMouseEvent({
    required int type,
    required int xTwips,
    required int yTwips,
    int count = 1,
    int buttons = 1,
    int modifier = 0,
  }) {
    LokFFI.docPostMouseEvent(
      handle,
      type,
      xTwips,
      yTwips,
      count,
      buttons,
      modifier,
    );
  }

  void postKeyEvent({
    required int type,
    required int charCode,
    required int keyCode,
  }) {
    LokFFI.docPostKeyEvent(handle, type, charCode, keyCode);
  }

  void postUnoCommand(
    String command, {
    String? arguments,
    bool notifyWhenFinished = false,
  }) {
    final cCmd = command.toNativeUtf8();
    Pointer<Utf8> cArgs = nullptr;
    if (arguments != null && arguments.isNotEmpty) {
      cArgs = arguments.toNativeUtf8();
    }
    try {
      LokFFI.docPostUnoCommand(
        handle,
        cCmd,
        cArgs == nullptr ? nullptr : cArgs,
        notifyWhenFinished ? 1 : 0,
      );
    } finally {
      malloc.free(cCmd);
      if (cArgs != nullptr) malloc.free(cArgs);
    }
  }

  String getTextSelection(String mime) {
    final cMime = mime.toNativeUtf8();
    final usedMimePtr = malloc<Pointer<Utf8>>();
    try {
      final p = LokFFI.docGetTextSelection(handle, cMime, usedMimePtr);
      if (p == nullptr) return '';
      final s = p.toDartString();
      LokFFI.lokFreeString(p);
      // Free duplicated used MIME type if provided by wrapper
      final usedMime = usedMimePtr.value;
      if (usedMime != nullptr) {
        LokFFI.lokFreeString(usedMime);
      }
      return s;
    } finally {
      malloc.free(cMime);
      malloc.free(usedMimePtr);
    }
  }

  bool paste(String mime, String data) {
    final cMime = mime.toNativeUtf8();
    final cData = data.toNativeUtf8();
    // Accurate UTF-8 byte length (+1 for NUL terminator expected by some C APIs)
    final dataSize = utf8.encode(data).length + 1;
    try {
      final ok = LokFFI.docPaste(handle, cMime, cData, dataSize);
      return ok != 0;
    } finally {
      malloc.free(cMime);
      malloc.free(cData);
    }
  }

  // High-performance tile rendering: caller provides an external Pointer<Uint8>.
  // Buffer must be at least canvasWidth*canvasHeight*4 bytes.
  void paintTileRaw({
    required Pointer<Uint8> bufferPtr,
    required int canvasWidth,
    required int canvasHeight,
    required int tilePosX,
    required int tilePosY,
    required int tileWidth,
    required int tileHeight,
  }) {
    LokFFI.docPaintTile(
      handle,
      bufferPtr,
      canvasWidth,
      canvasHeight,
      tilePosX,
      tilePosY,
      tileWidth,
      tileHeight,
    );
  }

  void paintTile({
    required Uint8List buffer,
    required int canvasWidth,
    required int canvasHeight,
    required int tilePosX,
    required int tilePosY,
    required int tileWidth,
    required int tileHeight,
  }) {
    if (buffer.lengthInBytes < canvasWidth * canvasHeight * 4) {
      throw ArgumentError('buffer too small');
    }
    final ptr = malloc<Uint8>(buffer.lengthInBytes);
    try {
      // No need to initialize ptr from buffer (we overwrite fully)
      LokFFI.docPaintTile(
        handle,
        ptr,
        canvasWidth,
        canvasHeight,
        tilePosX,
        tilePosY,
        tileWidth,
        tileHeight,
      );
      buffer.setAll(0, ptr.asTypedList(buffer.lengthInBytes));
    } finally {
      malloc.free(ptr);
    }
  }

  bool saveAsPdf(String url) => save(url, format: 'pdf');

  bool save(String url, {required String format}) {
    final cUrl = url.toNativeUtf8();
    final cFmt = format.toNativeUtf8();
    try {
      final ok = LokFFI.docSave(handle, cUrl, cFmt);
      return ok != 0;
    } finally {
      malloc.free(cUrl);
      malloc.free(cFmt);
    }
  }
}

import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';
import 'dart:convert' show utf8;
import 'package:ffi/ffi.dart';
import 'package:flutter/foundation.dart';

import 'ffi_connecter.dart';
import 'loader.dart';

class LibreOfficeKit {
  LibreOfficeKit._();

  static LokOffice? _office;
  static bool _initialized = false;

  static Future<void> initialize({
    required String instdirPath,
    String? wrapperLibPath,
    String? userProfilePath,
  }) async {
    if (_initialized) return;

    await LibreOfficeLoader.setupEnvironment(instdirPath);

    final lib = LokFFI.openWrapper(wrapperLibPath);
    LokFFI.initFrom(lib);

    final installUrl = 'vnd.sun.star.pathname:$instdirPath'.toNativeUtf8();
    final profileFs =
        userProfilePath ??
        Directory.systemTemp.createTempSync('lo_profile_').path;
    final profileUrl = 'vnd.sun.star.pathname:$profileFs'.toNativeUtf8();

    _office = LokFFI.lokInit(installUrl, profileUrl);
    malloc.free(installUrl);
    malloc.free(profileUrl);

    if (_office == null || _office == nullptr) {
      final errPtr = LokFFI.lokGetError(_office ?? Pointer.fromAddress(0));
      final err = (errPtr == nullptr)
          ? 'LOK init failed'
          : errPtr.toDartString();
      debugPrint('[LOK] ❌ $err');
      throw Exception(err);
    }

    final verPtr = LokFFI.lokGetVersionInfo(_office!);
    final ver = verPtr == nullptr ? 'Unknown' : verPtr.toDartString();
    debugPrint('[LOK] ✓ Initialized. Version: $ver');

    _initialized = true;
  }

  static bool get isInitialized => _initialized;

  static String getVersionInfo() {
    if (!_initialized || _office == null || _office == nullptr) return '';
    final p = LokFFI.lokGetVersionInfo(_office!);
    return p == nullptr ? '' : p.toDartString();
  }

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
    return Document._(docPtr);
  }

  static void dispose() {
    if (_office != null && _office != nullptr) {
      LokFFI.lokDestroy(_office!);
    }
    _office = null;
    _initialized = false;
  }
}

class Document {
  final LokDocument handle;
  Document._(this.handle);

  void close() {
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

  void paintTile({
    required Uint8List buffer,
    required int canvasWidth,
    required int canvasHeight,
    required int tilePosX,
    required int tilePosY,
    required int tileWidth,
    required int tileHeight,
  }) {
    final needed = canvasWidth * canvasHeight * 4;
    if (buffer.lengthInBytes < needed) {
      throw ArgumentError('buffer too small: $needed bytes required');
    }
    final ptr = malloc<Uint8>(needed);
    try {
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
      buffer.setAll(0, ptr.asTypedList(needed));
    } finally {
      malloc.free(ptr);
    }
  }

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
    final dataSize = utf8.encode(data).length + 1;
    try {
      final ok = LokFFI.docPaste(handle, cMime, cData, dataSize);
      return ok != 0;
    } finally {
      malloc.free(cMime);
      malloc.free(cData);
    }
  }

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

  bool saveAsPdf(String url) => save(url, format: "pdf");

  /// 告知核心当前的 tile 像素尺寸和对应的 twips 尺寸。
  void setClientZoom({
    required int tilePixelWidth,
    required int tilePixelHeight,
    required int tileTwipWidth,
    required int tileTwipHeight,
  }) {
    LokFFI.docSetClientZoom(
      handle,
      tilePixelWidth,
      tilePixelHeight,
      tileTwipWidth,
      tileTwipHeight,
    );
  }

  /// 告知核心当前可见区域（文档坐标，单位 twips）。
  void setClientVisibleArea({
    required int x,
    required int y,
    required int width,
    required int height,
  }) {
    LokFFI.docSetClientVisibleArea(handle, x, y, width, height);
  }

  String getCommandValues(String command) {
    final cCmd = command.toNativeUtf8();
    try {
      final ptr = LokFFI.docGetCommandValues(handle, cCmd);
      if (ptr == nullptr) {
        return '';
      }
      final s = ptr.toDartString();
      // C 侧返回的是 malloc 出来的字符串，必须用 lok_free_string 释放
      LokFFI.lokFreeString(ptr);
      return s;
    } finally {
      malloc.free(cCmd);
    }
  }
}

import 'dart:typed_data';
import 'dart:ui' as ui;
import 'dart:async';
import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';

import '../../lok/api.dart';
import 'document_state.dart';

class WriterRenderer {
  Future<ui.Image> renderFirstPage({
    required String path,
    required double viewportWidth,
    required DocumentState state,
  }) async {
    final stamp = state.nextRenderStamp();
    debugPrint('[RENDER] start#$stamp path=$path viewportW=$viewportWidth');

    final doc = LibreOfficeKit.openDocument(path);
    try {
      final parts = doc.parts;
      final sizeTwips = doc.getSizeTwips();
      state.setPagesCount(parts);
      state.setDocSizeTwips(sizeTwips.wTwips, sizeTwips.hTwips);
      state.setTileMode(doc.tileMode);

      // 实验版：使用固定像素大小，不用 twips 推导，先验证比例与黑边
      // 你可以试着改这些数，例如 1024x1440, 1200x1600 等
      final canvasPxW = 1024;
      final canvasPxH = 1440;

      debugPrint(
        '[RENDER]#$stamp fixed canvas=${canvasPxW}x$canvasPxH, twips=${sizeTwips.wTwips}x${sizeTwips.hTwips}',
      );

      final buffer = Uint8List(canvasPxW * canvasPxH * 4);

      // 关键：这里 tileWidth/Height 使用 sizeTwips（整页），看 LOK 如何绘制
      doc.paintTile(
        buffer: buffer,
        canvasWidth: canvasPxW,
        canvasHeight: canvasPxH,
        tilePosX: 0,
        tilePosY: 0,
        tileWidth: sizeTwips.wTwips,
        tileHeight: sizeTwips.hTwips,
      );

      final pf = (doc.tileMode == 1)
          ? ui.PixelFormat.bgra8888
          : ui.PixelFormat.rgba8888;

      // 强制不透明
      for (int i = 0; i < buffer.length; i += 4) {
        buffer[i + 3] = 0xFF;
      }

      final completer = Completer<ui.Image>();
      ui.decodeImageFromPixels(
        buffer,
        canvasPxW,
        canvasPxH,
        pf,
        (img) => completer.complete(img),
        rowBytes: canvasPxW * 4,
      );
      final img = await completer.future;

      if (state.renderStamp != stamp) {
        debugPrint(
          '[RENDER]#$stamp outdated (current=${state.renderStamp}), dropping image',
        );
      }

      return img;
    } catch (e, st) {
      debugPrint('[RENDER] error: $e\n$st');
      state.setError('$e');
      rethrow;
    } finally {
      doc.close();
    }
  }
}
